/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2026 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "feedbacksubmitservice.h"

#include <cstdint>

#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QHttpMultiPart>
#include <QHttpPart>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStringList>
#include <QSysInfo>
#include <QUrl>

#include "global/translation.h"
#include "global/log.h"

using namespace muse;
using namespace mu::reprise;

//! The Reprise feedback tracker intake. A plain multipart/form-data POST; the reply is JSON {ok, issueId} / {ok, error}.
static const char* const FEEDBACK_ENDPOINT = "https://forge.isxgames.com/reprise-feedback/submit.php";

//! Abort a stalled submit after this long so a user-initiated send can never hang the UI (matches the language-pack download
//! timeout). Phase 1 is online-only: a timeout is simply reported as a failure with the form kept.
static constexpr int32_t SUBMIT_TIMEOUT_MS = 30000;

//! The recent log tail cap sent with a bug report: the last ~150 KB of the newest session log, enough to carry the run's
//! context without shipping a multi-megabyte file.
static constexpr int64_t LOG_TAIL_MAX_BYTES = 150 * 1024;

//! Add one text form-data field to the multipart under `name`. A plain Content-Disposition part (no filename).
static void addTextPart(QHttpMultiPart* multiPart, const QString& name, const QString& value)
{
    QHttpPart part;
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QVariant(QString("form-data; name=\"%1\"").arg(name)));
    part.setBody(value.toUtf8());
    multiPart->append(part);

    return;
}

//! Add one file form-data field under files[] with a filename + content-type, from raw bytes.
static void addFilePart(QHttpMultiPart* multiPart, const FeedbackAttachment& file)
{
    QHttpPart part;
    const QString ctype = file.contentType.empty() ? QString("application/octet-stream")
                          : QString::fromStdString(file.contentType);
    part.setHeader(QNetworkRequest::ContentTypeHeader, QVariant(ctype));
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QVariant(QString("form-data; name=\"files[]\"; filename=\"%1\"")
                            .arg(QString::fromStdString(file.fileName))));
    part.setBody(file.data);
    multiPart->append(part);

    return;
}

QString FeedbackSubmitService::buildUserAgent() const
{
    //! OS pretty name + " or later" on Windows 10/11 (mirrors aboutmodel.cpp's revision clipboard string), then the CPU
    //! architecture in parentheses. A description of the platform only -- never the user's name or any private detail.
    QString osName = QSysInfo::prettyProductName();
    if (QSysInfo::productType() == "windows" && (QSysInfo::productVersion() == "10" || QSysInfo::productVersion() == "11"))
    {
        osName += " or later";
    }

    return QString("%1 (%2)").arg(osName, QSysInfo::currentCpuArchitecture());
}

bool FeedbackSubmitService::buildLogTailAttachment(FeedbackAttachment& out) const
{
    //! Reprise's session logs live in <userAppDataPath>/logs as "<AppName>_yyMMdd_HHmmss.log" (globalmodule.cpp). Pick the
    //! NEWEST *.log by last-modified, excluding the separate audio-plugin-registration log, so a bug report carries the
    //! current run's log.
    const QString logsDir = globalConfiguration()->userAppDataPath().toQString() + "/logs";
    QDir dir(logsDir);
    if (!dir.exists())
    {
        LOGW() << "Reprise feedback: no logs dir at " << logsDir << "; sending without a log tail.";
        return false;
    }

    const QFileInfoList entries = dir.entryInfoList(QStringList() << "*.log", QDir::Files, QDir::Time);
    QString chosen;
    for (const QFileInfo& fi : entries)
    {
        if (fi.fileName().startsWith("audiopluginregistration", Qt::CaseInsensitive))
        {
            continue;
        }
        chosen = fi.absoluteFilePath();
        break;
    }

    if (chosen.isEmpty())
    {
        LOGW() << "Reprise feedback: no session log found in " << logsDir << "; sending without a log tail.";
        return false;
    }

    QFile f(chosen);
    if (!f.open(QIODevice::ReadOnly))
    {
        LOGW() << "Reprise feedback: could not open log " << chosen << "; sending without a log tail.";
        return false;
    }

    const int64_t size = f.size();
    if (size > LOG_TAIL_MAX_BYTES)
    {
        f.seek(size - LOG_TAIL_MAX_BYTES);
    }
    QByteArray raw = f.readAll();
    f.close();

    //! Strip NUL/control bytes to genuine text (keep TAB/CR/LF). A log should already be text, but a truncated tail can clip a
    //! multibyte char or carry stray control bytes -- sanitize so the attachment is a clean *.txt-grade file.
    QByteArray clean;
    clean.reserve(raw.size());
    for (char c : raw)
    {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u == '\n' || u == '\r' || u == '\t' || u >= 0x20)
        {
            clean.append(c);
        }
    }

    if (clean.isEmpty())
    {
        return false;
    }

    out.fileName = QFileInfo(chosen).fileName().toStdString();
    out.data = clean;
    out.contentType = "text/plain";

    return true;
}

FeedbackResolvedContext FeedbackSubmitService::resolveContext(const FeedbackSubmission& submission) const
{
    FeedbackResolvedContext ctx;

    //! userAgent / appVersion: the submission's override (a report drained from the offline queue carries the values it was
    //! captured with) else freshly resolved for this machine. appVersion is the real app version (never empty).
    ctx.userAgent = submission.userAgentOverride.empty()
                    ? buildUserAgent().toStdString()
                    : submission.userAgentOverride;
    ctx.appVersion = submission.appVersionOverride.empty()
                     ? application()->version().toString().toQString().toStdString()
                     : submission.appVersionOverride;

    //! audiverisVersion / tesseractVersion: the submission's override (a report drained from the offline queue carries the
    //! versions captured when it was first reported) else freshly probed from the detected Audiveris install via IAudiverisInfo
    //! (a cheap local jar/manifest read, no JVM launch). EMPTY when Audiveris is not installed/located -- the server treats
    //! empty as "unknown", the same convention appVersion uses. The probe runs only when a version is not already carried by an
    //! override, so a drain never re-probes a value it already captured.
    ctx.audiverisVersion = submission.audiverisVersionOverride;
    ctx.tesseractVersion = submission.tesseractVersionOverride;
    if ((ctx.audiverisVersion.empty() || ctx.tesseractVersion.empty()) && audiverisInfo())
    {
        audiverisInfo()->requestVersionProbe();
        if (ctx.audiverisVersion.empty())
        {
            ctx.audiverisVersion = audiverisInfo()->audiverisVersion();
        }
        if (ctx.tesseractVersion.empty())
        {
            ctx.tesseractVersion = audiverisInfo()->tesseractVersion();
        }
    }

    //! The recent log tail (bug reports only). A drain sets attachLog=false and carries the saved tail in files[] instead, so
    //! no fresh tail is built then.
    if (submission.attachLog)
    {
        FeedbackAttachment logTail;
        if (buildLogTailAttachment(logTail))
        {
            ctx.logTail = logTail;
            ctx.hasLogTail = true;
        }
    }

    return ctx;
}

FeedbackResult FeedbackSubmitService::submit(const FeedbackSubmission& submission)
{
    FeedbackResult result;

    //! Fill the auto-context the service owns (userAgent / appVersion + the recent-log tail for a bug report), then append the
    //! resolved tail to the chosen files. The honeypot `website` is always sent empty.
    const FeedbackResolvedContext ctx = resolveContext(submission);
    const QString appVersion = QString::fromStdString(ctx.appVersion);
    const QString userAgent = QString::fromStdString(ctx.userAgent);
    const QString audiverisVersion = QString::fromStdString(ctx.audiverisVersion);
    const QString tesseractVersion = QString::fromStdString(ctx.tesseractVersion);

    std::vector<FeedbackAttachment> files = submission.files;
    if (ctx.hasLogTail)
    {
        files.push_back(ctx.logTail);
    }

    //! Field-by-field DIAG dump of the EXACT multipart about to POST (also returned in result.diag), so a headless --test run
    //! can verify the assembled field names/values without reading the live log file.
    QString diag;
    diag += "Reprise feedback submit -- multipart form-data:\n";
    diag += QString("  type=%1\n").arg(QString::fromStdString(submission.type));
    diag += QString("  subject=%1\n").arg(QString::fromStdString(submission.subject));
    diag += QString("  description=%1\n").arg(QString::fromStdString(submission.description));
    diag += QString("  severity=%1\n").arg(QString::fromStdString(submission.severity));
    diag += QString("  website=%1\n").arg(QString("(empty)"));
    diag += QString("  ts=%1\n").arg(QString::number(submission.tsMs));
    diag += QString("  pageUrl=%1\n").arg(QString::fromStdString(submission.pageUrl));
    diag += QString("  userAgent=%1\n").arg(userAgent);
    diag += QString("  appVersion=%1\n").arg(appVersion);
    diag += QString("  audiverisVersion=%1\n").arg(audiverisVersion);
    diag += QString("  tesseractVersion=%1\n").arg(tesseractVersion);
    for (const FeedbackAttachment& f : files)
    {
        diag += QString("  files[]=%1 (%2 bytes, %3)\n")
                .arg(QString::fromStdString(f.fileName))
                .arg(QString::number(f.data.size()))
                .arg(QString::fromStdString(f.contentType));
    }
    result.diag = diag.toStdString();
    LOGI() << "\n" << diag;

    //! Assemble the multipart. QHttpMultiPart::FormDataType sets the correct multipart/form-data content-type + boundary.
    QHttpMultiPart* multiPart = new QHttpMultiPart(QHttpMultiPart::FormDataType);

    addTextPart(multiPart, "type", QString::fromStdString(submission.type));
    addTextPart(multiPart, "subject", QString::fromStdString(submission.subject));
    addTextPart(multiPart, "description", QString::fromStdString(submission.description));
    addTextPart(multiPart, "severity", QString::fromStdString(submission.severity));
    //! Honeypot: a real client always leaves it empty; a bot that fills it is rejected server-side. MUST be sent (empty).
    addTextPart(multiPart, "website", QString());
    addTextPart(multiPart, "ts", QString::number(submission.tsMs));
    addTextPart(multiPart, "pageUrl", QString::fromStdString(submission.pageUrl));
    addTextPart(multiPart, "userAgent", userAgent);
    addTextPart(multiPart, "appVersion", appVersion);
    //! The DETECTED OMR engine versions (empty when Audiveris is not installed/located; the server treats empty as unknown).
    addTextPart(multiPart, "audiverisVersion", audiverisVersion);
    addTextPart(multiPart, "tesseractVersion", tesseractVersion);

    for (const FeedbackAttachment& f : files)
    {
        addFilePart(multiPart, f);
    }

    //! The endpoint is the real tracker intake, unless a dev/test caller overrode it (the gated --test hook points it at an
    //! unreachable URL to force a transient network failure and exercise the offline-queue path).
    const QString endpoint = submission.endpointOverride.empty()
                             ? QString::fromLatin1(FEEDBACK_ENDPOINT)
                             : QString::fromStdString(submission.endpointOverride);

    QNetworkAccessManager manager;
    QNetworkRequest request((QUrl(endpoint)));
    request.setTransferTimeout(SUBMIT_TIMEOUT_MS);

    QNetworkReply* reply = manager.post(request, multiPart);
    //! Free the multipart with the reply (Qt's documented ownership idiom).
    multiPart->setParent(reply);

    //! Block (pumping the event loop so the UI stays painted / a busy state shows) until the round-trip finishes or the
    //! transfer timeout aborts it -- the same synchronous idiom LanguagePackService::addOrUpdatePack uses.
    QEventLoop loop;
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    const QNetworkReply::NetworkError netError = reply->error();
    const QString netErrorString = reply->errorString();
    const QByteArray body = reply->readAll();
    reply->deleteLater();

    if (netError != QNetworkReply::NoError)
    {
        LOGE() << "Reprise feedback: submit failed: " << netErrorString << " (body: " << QString::fromUtf8(body) << ")";
        result.ok = false;
        //! A transport-level failure (offline, DNS, refused, or the transfer timeout) -- transient. The caller queues it.
        result.networkFailure = true;
        result.error = muse::trc("reprise", "Could not send your feedback. Check your internet connection and try again.");
        return result;
    }

    //! Parse the JSON reply: {"ok":true,"issueId":N} on success, {"ok":false,"error":"..."} on a server-side rejection.
    const QJsonDocument doc = QJsonDocument::fromJson(body);
    if (!doc.isObject())
    {
        LOGE() << "Reprise feedback: unparseable reply: " << QString::fromUtf8(body);
        result.ok = false;
        result.error = muse::trc("reprise", "The feedback server sent an unexpected response. Please try again later.");
        return result;
    }

    const QJsonObject obj = doc.object();
    const bool ok = obj.value("ok").toBool(false);
    if (!ok)
    {
        const QString serverError = obj.value("error").toString();
        LOGE() << "Reprise feedback: server rejected the submit: " << serverError;
        result.ok = false;
        result.error = serverError.isEmpty()
                       ? muse::trc("reprise", "The feedback server could not accept your report. Please try again later.")
                       : serverError.toStdString();
        return result;
    }

    result.ok = true;
    result.issueId = static_cast<int64_t>(obj.value("issueId").toDouble(0));
    LOGI() << "Reprise feedback: submitted OK, issue #" << result.issueId;

    return result;
}
