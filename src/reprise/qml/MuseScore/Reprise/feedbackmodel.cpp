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

#include "feedbackmodel.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>

#include "global/translation.h"
#include "global/log.h"

using namespace mu::reprise;
using namespace muse;

//! Attachment caps (Phase 1): at most 5 files, at most 10 MB each, at most 30 MB in total.
static constexpr int MAX_FILES = 5;
static constexpr int64_t MAX_FILE_BYTES = 10LL * 1024 * 1024;
static constexpr int64_t MAX_TOTAL_BYTES = 30LL * 1024 * 1024;

//! Guess the MIME content-type from the file suffix (lower-cased, no dot) -- the image/PDF set the picker's filter allows.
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
    if (s == "gif")
    {
        return "image/gif";
    }
    if (s == "bmp")
    {
        return "image/bmp";
    }
    if (s == "tif" || s == "tiff")
    {
        return "image/tiff";
    }

    return "application/octet-stream";
}

//! A short human size label for an attachment row: KB (whole) under a MB, else MB with one decimal.
static QString humanSize(int64_t bytes)
{
    if (bytes < 1024 * 1024)
    {
        return QString("%1 KB").arg((bytes + 1023) / 1024);
    }

    return QString("%1 MB").arg(QString::number(static_cast<double>(bytes) / (1024.0 * 1024.0), 'f', 1));
}

FeedbackModel::FeedbackModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: nothing that resolves the IoC context may run here. iocCtxForQmlObject(this) is lazy (it reads qmlContext(this),
    //! attached only AFTER this ctor returns); touching interactive() now trips the "QQmlContext is not set" assert. All
    //! context-dependent setup is deferred to load(). Mirrors ImportConfirmModel's ctor.
}

FeedbackModel::~FeedbackModel() = default;

void FeedbackModel::load()
{
    //! Capture the dialog-open timestamp the server's >=3s-since-open guard reads at submit. Safe here (the QQmlContext is
    //! attached by the time Component.onCompleted fires).
    m_openedMs = QDateTime::currentMSecsSinceEpoch();

    return;
}

void FeedbackModel::setMode(const QString& mode)
{
    const bool bug = (mode.compare("bug", Qt::CaseInsensitive) == 0);
    if (m_isBug != bug)
    {
        m_isBug = bug;
        emit isBugChanged();
    }

    return;
}

std::string FeedbackModel::severityCode() const
{
    switch (m_severityIndex)
    {
    case 0:  return "low";
    case 1:  return "medium";
    case 2:  return "high";
    case 3:  return "critical";
    default: return "medium";
    }
}

QStringList FeedbackModel::attachmentLabels() const
{
    QStringList out;
    for (const FeedbackAttachment& a : m_attachments)
    {
        out << QString("%1 (%2)").arg(QString::fromStdString(a.fileName), humanSize(a.data.size()));
    }

    return out;
}

void FeedbackModel::addFiles()
{
    if (!interactive())
    {
        return;
    }

    const std::vector<std::string> filter = {
        muse::trc("reprise", "Images and PDFs") + " (*.pdf *.png *.jpg *.jpeg *.tif *.tiff *.bmp *.gif)"
    };

    interactive()->selectOpeningFiles(muse::trc("reprise", "Add files"), io::path_t(), filter)
    .onResolve(this, [this](const io::paths_t& paths)
    {
        m_attachError.clear();

        int64_t total = 0;
        for (const FeedbackAttachment& a : m_attachments)
        {
            total += a.data.size();
        }

        for (const io::path_t& p : paths)
        {
            if (static_cast<int>(m_attachments.size()) >= MAX_FILES)
            {
                m_attachError = muse::qtrc("reprise", "You can attach up to %1 files.").arg(MAX_FILES);
                break;
            }

            const QString qpath = p.toQString();
            QFileInfo fi(qpath);
            if (!fi.exists())
            {
                continue;
            }

            if (fi.size() > MAX_FILE_BYTES)
            {
                m_attachError = muse::qtrc("reprise", "\"%1\" is larger than 10 MB and was not attached.").arg(fi.fileName());
                continue;
            }

            if (total + fi.size() > MAX_TOTAL_BYTES)
            {
                m_attachError = muse::qtrc("reprise", "The attachments would exceed 30 MB in total; some were not attached.");
                break;
            }

            QFile f(qpath);
            if (!f.open(QIODevice::ReadOnly))
            {
                m_attachError = muse::qtrc("reprise", "\"%1\" could not be read.").arg(fi.fileName());
                continue;
            }
            const QByteArray data = f.readAll();
            f.close();

            FeedbackAttachment a;
            a.fileName = fi.fileName().toStdString();
            a.data = data;
            a.contentType = contentTypeForSuffix(fi.suffix());
            m_attachments.push_back(a);
            total += a.data.size();
        }

        emit attachmentsChanged();
    });

    return;
}

void FeedbackModel::removeFile(int index)
{
    if (index < 0 || index >= static_cast<int>(m_attachments.size()))
    {
        return;
    }

    m_attachments.erase(m_attachments.begin() + index);
    m_attachError.clear();
    emit attachmentsChanged();

    return;
}

void FeedbackModel::submit()
{
    if (m_busy)
    {
        return;
    }

    //! Minimal Phase-1 validation: a subject + description are required. Surface it inline and keep the form.
    if (m_subject.trimmed().isEmpty() || m_description.trimmed().isEmpty())
    {
        m_submitted = false;
        m_resultMessage.clear();
        m_errorMessage = muse::qtrc("reprise", "Please add a subject and a description before sending.");
        emit resultChanged();
        return;
    }

    FeedbackSubmission sub;
    sub.type = m_isBug ? "bug" : "suggestion";
    sub.subject = m_subject.trimmed().toStdString();
    sub.description = m_description.trimmed().toStdString();
    sub.severity = m_isBug ? severityCode() : std::string();

    //! Bug: fold the steps-to-reproduce into the description under a heading (there is no separate wire field).
    if (m_isBug)
    {
        const QString steps = m_steps.trimmed();
        if (!steps.isEmpty())
        {
            sub.description += "\n\nSteps to reproduce:\n";
            sub.description += steps.toStdString();
        }
    }

    sub.pageUrl = interactive() ? interactive()->currentUri().val.toString() : std::string();
    sub.tsMs = m_openedMs;
    //! Bug reports auto-attach the recent log tail (the service builds + appends it).
    sub.attachLog = m_isBug;
    sub.files = m_attachments;

    m_busy = true;
    emit busyChanged();

    FeedbackResult res;
    if (feedbackSubmitService())
    {
        res = feedbackSubmitService()->submit(sub);
    }
    else
    {
        res.ok = false;
        res.error = muse::trc("reprise", "The feedback service is unavailable.");
    }

    m_busy = false;
    emit busyChanged();

    if (res.ok)
    {
        m_submitted = true;
        m_errorMessage.clear();
        m_resultMessage = muse::qtrc("reprise", "Thanks! Reference: #%1").arg(static_cast<qlonglong>(res.issueId));

        //! A successful foreground send proves we are online -- opportunistically drain any reports queued while offline.
        if (feedbackQueueService())
        {
            feedbackQueueService()->drain();
        }
    }
    else if (res.networkFailure && feedbackQueueService())
    {
        //! Offline / transient: SAVE the report instead of losing it, and present it like a success (the form closes to the
        //! "Saved" state, Send disabled, Cancel reads Close). The queue sends it automatically once the machine is back online.
        const std::string id = feedbackQueueService()->enqueue(sub);
        if (!id.empty())
        {
            m_submitted = true;
            m_errorMessage.clear();
            m_resultMessage = muse::qtrc("reprise", "Saved — will send when you're back online.");
        }
        else
        {
            //! Could not even write the queue folder -- fall back to the plain inline error, keeping the form.
            m_submitted = false;
            m_resultMessage.clear();
            m_errorMessage = QString::fromStdString(res.error);
        }
    }
    else
    {
        //! A permanent / validation rejection from the server (or no queue service): keep the form, show the inline error.
        m_submitted = false;
        m_resultMessage.clear();
        m_errorMessage = QString::fromStdString(res.error);
    }

    emit resultChanged();

    return;
}
