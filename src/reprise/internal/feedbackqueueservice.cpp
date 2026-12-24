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

#include "feedbackqueueservice.h"

#include <cstdint>

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRandomGenerator>
#include <QStringList>

#include "global/log.h"

using namespace muse;
using namespace mu::reprise;

//! Backoff bounds for the retry poll: first retry ~30s after a report is queued, doubling up to a 5-minute ceiling while the
//! machine stays offline. The timer is single-shot and only re-armed while items remain, so an empty queue costs nothing.
static constexpr int32_t BACKOFF_FLOOR_MS = 30000;
static constexpr int32_t BACKOFF_CEIL_MS = 300000;

//! A short, launch-time delay so the launch drain runs just after the window is up, never on the GuiApp-init critical path.
static constexpr int32_t KICK_DELAY_MS = 1500;

//! Guess the MIME content-type from a file suffix (lower-cased, no dot). Only used as a fallback -- a queued file's real
//! content-type is restored from the saved manifest; this just covers an older/edited payload with no stored contentType.
static std::string contentTypeForSuffix(const QString& suffix)
{
    const QString s = suffix.toLower();
    if (s == "pdf")
    {
        return "application/pdf";
    }
    if (s == "png")
    {
        return "image/png";
    }
    if (s == "jpg" || s == "jpeg")
    {
        return "image/jpeg";
    }
    if (s == "log" || s == "txt")
    {
        return "text/plain";
    }

    return "application/octet-stream";
}

//! Write raw bytes to a file, creating nothing else. Returns false on an open/write failure.
static bool writeBytes(const QString& path, const QByteArray& data)
{
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        return false;
    }

    const int64_t written = f.write(data);
    f.close();

    return written == static_cast<int64_t>(data.size());
}

FeedbackQueueService::FeedbackQueueService(QObject* parent)
    : QObject(parent)
{
    //! Single-shot timer, re-armed by onRetryTick for as long as items remain queued.
    m_timer.setSingleShot(true);
    QObject::connect(&m_timer, &QTimer::timeout, this, [this]() { onRetryTick(); });
}

FeedbackQueueService::~FeedbackQueueService() = default;

QString FeedbackQueueService::queueDirPath() const
{
    return globalConfiguration()->userAppDataPath().toQString() + "/feedback_queue";
}

void FeedbackQueueService::scheduleNext(int32_t ms)
{
    m_timer.start(ms);

    return;
}

std::string FeedbackQueueService::enqueue(const FeedbackSubmission& submission)
{
    //! Resolve the auto-context (userAgent/appVersion + the recent-log tail) from the submit service and persist it WITH the
    //! submission: a queued copy must carry exactly what would have been sent at the moment of failure, since the originals
    //! (and the live log) may move/rotate before a later retry.
    FeedbackResolvedContext ctx;
    if (feedbackSubmitService())
    {
        ctx = feedbackSubmitService()->resolveContext(submission);
    }

    //! One folder per submission, named by a sortable timestamp + a random suffix (so two reports in the same ms never clash).
    const QString id = QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmsszzz")
                       + "-" + QString::number(QRandomGenerator::global()->generate(), 16);
    const QString folder = queueDirPath() + "/" + id;
    const QString filesDir = folder + "/files";

    QDir dir;
    if (!dir.mkpath(filesDir))
    {
        LOGE() << "Reprise feedback queue: could not create queue folder " << folder << "; the report was not saved.";
        return std::string();
    }

    //! Copy the chosen attachments + the captured log tail into files/, and record each in a manifest so a drain restores the
    //! exact filename + content-type the server expects.
    QJsonArray filesArr;
    int32_t idx = 0;
    for (const FeedbackAttachment& a : submission.files)
    {
        const QString name = QFileInfo(QString::fromStdString(a.fileName)).fileName();
        const QString stored = QString("files/%1_%2").arg(idx).arg(name);
        if (writeBytes(folder + "/" + stored, a.data))
        {
            QJsonObject fo;
            fo["name"] = name;
            fo["stored"] = stored;
            fo["contentType"] = QString::fromStdString(a.contentType);
            fo["isLog"] = false;
            filesArr.append(fo);
        }
        ++idx;
    }

    if (ctx.hasLogTail)
    {
        const QString name = QFileInfo(QString::fromStdString(ctx.logTail.fileName)).fileName();
        const QString stored = QString("files/log_%1").arg(name);
        if (writeBytes(folder + "/" + stored, ctx.logTail.data))
        {
            QJsonObject fo;
            fo["name"] = name;
            fo["stored"] = stored;
            fo["contentType"] = QString::fromStdString(ctx.logTail.contentType);
            fo["isLog"] = true;
            filesArr.append(fo);
        }
    }

    //! payload.json: the user + context fields a drain re-sends. Numbers are stored as JSON numbers; ts (epoch ms) fits a
    //! double exactly (< 2^53).
    QJsonObject payload;
    payload["type"] = QString::fromStdString(submission.type);
    payload["subject"] = QString::fromStdString(submission.subject);
    payload["description"] = QString::fromStdString(submission.description);
    payload["severity"] = QString::fromStdString(submission.severity);
    payload["pageUrl"] = QString::fromStdString(submission.pageUrl);
    payload["ts"] = static_cast<double>(submission.tsMs);
    payload["userAgent"] = QString::fromStdString(ctx.userAgent);
    payload["appVersion"] = QString::fromStdString(ctx.appVersion);
    //! The DETECTED OMR engine versions captured at report time, so a later drain re-sends these, not a fresh re-probe.
    payload["audiverisVersion"] = QString::fromStdString(ctx.audiverisVersion);
    payload["tesseractVersion"] = QString::fromStdString(ctx.tesseractVersion);
    payload["files"] = filesArr;

    const QByteArray payloadBytes = QJsonDocument(payload).toJson(QJsonDocument::Indented);
    if (!writeBytes(folder + "/payload.json", payloadBytes))
    {
        LOGE() << "Reprise feedback queue: could not write payload.json in " << folder << "; removing the partial folder.";
        QDir(folder).removeRecursively();
        return std::string();
    }

    LOGI() << "Reprise feedback queue: saved a report offline as " << id << " (" << filesArr.size()
           << " file(s)); will retry when back online.";

    //! Start the backoff loop if it is not already running (fresh enqueue -> first retry at the floor).
    if (!m_timer.isActive())
    {
        m_backoffMs = BACKOFF_FLOOR_MS;
        scheduleNext(BACKOFF_FLOOR_MS);
    }

    return id.toStdString();
}

int FeedbackQueueService::drain()
{
    const QString root = queueDirPath();
    QDir rootDir(root);
    if (!rootDir.exists())
    {
        return 0;
    }

    if (!feedbackSubmitService())
    {
        return pendingCount();
    }

    //! Process oldest-first (folder names are sortable timestamps). A network failure stops the pass (still offline -- the
    //! rest wait for the next retry); a permanent server rejection drops that one folder so the queue can never get stuck.
    const QStringList ids = rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString& id : ids)
    {
        const QString folder = root + "/" + id;

        QFile pf(folder + "/payload.json");
        if (!pf.open(QIODevice::ReadOnly))
        {
            LOGW() << "Reprise feedback queue: " << id << " has no readable payload.json; dropping it.";
            QDir(folder).removeRecursively();
            continue;
        }
        const QByteArray payloadBytes = pf.readAll();
        pf.close();

        //! Qt's QJsonDocument/QJsonValue default safely on a missing/wrong-typed key (toString()->"", toArray()->empty,
        //! toDouble(0)->0), so guarding the reads is just these defaults -- no deref of a missing key (unlike muse's JsonValue).
        const QJsonDocument doc = QJsonDocument::fromJson(payloadBytes);
        if (!doc.isObject())
        {
            LOGW() << "Reprise feedback queue: " << id << " payload.json is not a JSON object; dropping it.";
            QDir(folder).removeRecursively();
            continue;
        }
        const QJsonObject o = doc.object();

        FeedbackSubmission sub;
        sub.type = o.value("type").toString().toStdString();
        sub.subject = o.value("subject").toString().toStdString();
        sub.description = o.value("description").toString().toStdString();
        sub.severity = o.value("severity").toString().toStdString();
        sub.pageUrl = o.value("pageUrl").toString().toStdString();
        sub.tsMs = static_cast<int64_t>(o.value("ts").toDouble(0));
        //! The saved log tail rides in files[] below, so no fresh tail is built on the re-send.
        sub.attachLog = false;
        //! Re-send the context captured at enqueue, not this machine's current values.
        sub.userAgentOverride = o.value("userAgent").toString().toStdString();
        sub.appVersionOverride = o.value("appVersion").toString().toStdString();
        //! The DETECTED OMR engine versions captured at report time ride through as overrides, so submit() re-sends them
        //! verbatim rather than re-probing Audiveris on whatever machine/state happens to drain the queue.
        sub.audiverisVersionOverride = o.value("audiverisVersion").toString().toStdString();
        sub.tesseractVersionOverride = o.value("tesseractVersion").toString().toStdString();

        const QJsonArray filesArr = o.value("files").toArray();
        for (const QJsonValue& fv : filesArr)
        {
            const QJsonObject fo = fv.toObject();
            const QString stored = fo.value("stored").toString();
            if (stored.isEmpty())
            {
                continue;
            }

            QFile ff(folder + "/" + stored);
            if (!ff.open(QIODevice::ReadOnly))
            {
                continue;
            }
            const QByteArray data = ff.readAll();
            ff.close();

            FeedbackAttachment a;
            a.fileName = fo.value("name").toString().toStdString();
            a.data = data;
            const QString ctype = fo.value("contentType").toString();
            a.contentType = ctype.isEmpty()
                            ? contentTypeForSuffix(QFileInfo(fo.value("name").toString()).suffix())
                            : ctype.toStdString();
            sub.files.push_back(a);
        }

        const FeedbackResult res = feedbackSubmitService()->submit(sub);
        if (res.ok)
        {
            LOGI() << "Reprise feedback queue: drained " << id << " -> issue #" << res.issueId << "; removing it.";
            QDir(folder).removeRecursively();
            continue;
        }

        if (res.networkFailure)
        {
            //! Still offline -- keep this and everything after it for the next retry.
            LOGI() << "Reprise feedback queue: still offline draining " << id << "; will retry later.";
            break;
        }

        //! A well-formed server rejection: this report will never be accepted. Drop it so the queue does not loop forever.
        LOGW() << "Reprise feedback queue: " << id << " was rejected by the server (" << QString::fromStdString(res.error)
               << "); dropping it.";
        QDir(folder).removeRecursively();
    }

    return pendingCount();
}

int FeedbackQueueService::pendingCount() const
{
    QDir rootDir(queueDirPath());
    if (!rootDir.exists())
    {
        return 0;
    }

    return static_cast<int>(rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot).size());
}

std::string FeedbackQueueService::queueDir() const
{
    return queueDirPath().toStdString();
}

std::string FeedbackQueueService::describeQueue() const
{
    const QString root = queueDirPath();
    QString out;
    out += "Reprise feedback queue at " + root + "\n";

    QDir rootDir(root);
    if (!rootDir.exists())
    {
        out += "  (no queue directory)\n";
        return out.toStdString();
    }

    const QStringList ids = rootDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    out += QString("  %1 submission(s) queued:\n").arg(ids.size());
    for (const QString& id : ids)
    {
        const QString folder = root + "/" + id;
        out += "  - " + id + "\n";

        const QFileInfo pj(folder + "/payload.json");
        out += QString("      payload.json: %1\n").arg(pj.exists() ? QString("%1 bytes").arg(pj.size()) : QString("MISSING"));

        QDir filesDir(folder + "/files");
        const QFileInfoList fl = filesDir.entryInfoList(QDir::Files, QDir::Name);
        for (const QFileInfo& fi : fl)
        {
            out += QString("      files/%1 (%2 bytes)\n").arg(fi.fileName()).arg(fi.size());
        }
    }

    return out.toStdString();
}

void FeedbackQueueService::kickRetry()
{
    //! Launch / wake-up: if anything is queued, run a drain just after the window is up (not on the init critical path), and
    //! reset the backoff so the following retries start from the floor. A no-op when the queue is empty (no timer, no network).
    if (pendingCount() <= 0)
    {
        return;
    }

    m_backoffMs = BACKOFF_FLOOR_MS;
    scheduleNext(KICK_DELAY_MS);

    return;
}

void FeedbackQueueService::onRetryTick()
{
    const int remaining = drain();
    if (remaining > 0)
    {
        //! Re-arm at the current backoff, then advance it (doubling, capped) for the next miss.
        scheduleNext(m_backoffMs);
        m_backoffMs = qMin(m_backoffMs * 2, BACKOFF_CEIL_MS);
    }
    else
    {
        //! Queue empty -> stop (single-shot timer stays idle) and reset the backoff for the next offline spell.
        m_backoffMs = BACKOFF_FLOOR_MS;
    }

    return;
}
