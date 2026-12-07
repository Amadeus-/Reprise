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

#pragma once

#include <cstdint>
#include <vector>

#include <QObject>
#include <QString>
#include <QStringList>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"

#include "internal/ifeedbacksubmitservice.h"
#include "internal/ifeedbackqueueservice.h"

namespace mu::reprise {
//! View-model behind the Reprise 0.20.0 "Feedback" dialog (FeedbackDialog.qml), Phase 1 (online-only). Holds the user-entered
//! fields (subject/description + bug-only severity/steps) and the chosen attachments, and submits the report through the
//! globally-exported IFeedbackSubmitService. load() (from the dialog's Component.onCompleted) captures the OPEN timestamp used
//! for the server's >=3s-since-open guard. Lazy-IoC idiom per ImportConfirmModel: iocCtxForQmlObject is lazy (reads
//! qmlContext(this), attached only AFTER the ctor), so nothing context-dependent runs in the ctor -- it is all deferred to
//! load(). Phase 2 (0.20.1) adds the OFFLINE QUEUE: an offline/transient submit failure is SAVED via IFeedbackQueueService
//! (and shown as "Saved -- will send when you're back online.") instead of only erroring; a permanent server rejection still
//! shows the inline error and keeps the form. A successful foreground send also drains any backlog.
class FeedbackModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    //! Bug vs Suggestion. Preset from the dialog's `mode` param (setMode) and driven two-way by the dialog's toggle. Bug mode
    //! reveals Severity + Steps-to-reproduce + the "recent log attached" notice.
    Q_PROPERTY(bool isBug MEMBER m_isBug NOTIFY isBugChanged)

    //! The user-entered fields. Two-way: the dialog binds its control and writes the edit straight back.
    Q_PROPERTY(QString subject MEMBER m_subject NOTIFY subjectChanged)
    Q_PROPERTY(QString description MEMBER m_description NOTIFY descriptionChanged)
    //! Bug only: 0=low, 1=medium, 2=high, 3=critical (MUST stay in sync with the QML severity dropdown + severityCode()).
    Q_PROPERTY(int severityIndex MEMBER m_severityIndex NOTIFY severityIndexChanged)
    //! Bug only: a separate "Steps to reproduce" field, folded into the description under a heading on submit (no wire field).
    Q_PROPERTY(QString steps MEMBER m_steps NOTIFY stepsChanged)

    //! Read-only to QML: the chosen attachments' display names ("name (123 KB)"), the submit-in-flight flag, the success
    //! reference line, a submit error, and a cap-violation message for the attachments row.
    Q_PROPERTY(QStringList attachmentLabels READ attachmentLabels NOTIFY attachmentsChanged)
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY busyChanged)
    Q_PROPERTY(bool submitted MEMBER m_submitted NOTIFY resultChanged)
    Q_PROPERTY(QString resultMessage MEMBER m_resultMessage NOTIFY resultChanged)
    Q_PROPERTY(QString errorMessage MEMBER m_errorMessage NOTIFY resultChanged)
    Q_PROPERTY(QString attachError MEMBER m_attachError NOTIFY attachmentsChanged)

    QML_ELEMENT

    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::GlobalInject<mu::reprise::IFeedbackSubmitService> feedbackSubmitService;
    muse::GlobalInject<mu::reprise::IFeedbackQueueService> feedbackQueueService;

public:
    explicit FeedbackModel(QObject* parent = nullptr);
    ~FeedbackModel() override;

    //! Called from the dialog's Component.onCompleted: resolve the IoC context (safe here, not in the ctor) and capture the
    //! dialog-open timestamp (the server's >=3s-since-open guard reads this).
    Q_INVOKABLE void load();

    //! Preset the Bug/Suggestion toggle from the dialog's `mode` param ("bug" -> bug, anything else -> suggestion).
    Q_INVOKABLE void setMode(const QString& mode);

    //! Open the native file picker (image/PDF filter) and append the chosen files to the attachments, enforcing the caps
    //! (<=5 files, <=10 MB each, <=30 MB total). A cap violation sets attachError with a clear message and skips that file.
    Q_INVOKABLE void addFiles();

    //! Remove one chosen attachment by its row index.
    Q_INVOKABLE void removeFile(int index);

    //! Submit the report through IFeedbackSubmitService: validate (subject + description required), build the submission
    //! (fields + folded steps + pageUrl + open ts + the attachments; attachLog on a bug report), call submit(), and publish
    //! the result (submitted + resultMessage, or errorMessage). Phase 2: an offline/transient failure is queued (shown as a
    //! success-style "Saved..." state); a permanent server rejection keeps the form with the inline error.
    Q_INVOKABLE void submit();

    QStringList attachmentLabels() const;

signals:
    void isBugChanged();
    void subjectChanged();
    void descriptionChanged();
    void severityIndexChanged();
    void stepsChanged();
    void attachmentsChanged();
    void busyChanged();
    void resultChanged();

private:
    //! Map severityIndex (0..3) to the wire code sent as `severity`.
    std::string severityCode() const;

    bool m_isBug = true;
    QString m_subject;
    QString m_description;
    int m_severityIndex = 1;   // medium
    QString m_steps;

    bool m_busy = false;
    bool m_submitted = false;
    QString m_resultMessage;
    QString m_errorMessage;
    QString m_attachError;

    //! The dialog-open epoch-ms timestamp (the >=3s-since-open server guard reads this at submit).
    int64_t m_openedMs = 0;

    //! The chosen attachments, read into memory (bytes + name + content-type) as the user adds them.
    std::vector<FeedbackAttachment> m_attachments;
};
}
