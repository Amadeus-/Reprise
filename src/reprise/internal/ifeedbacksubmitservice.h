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
#include <string>
#include <vector>

#include <QByteArray>

#include "modularity/imoduleinterface.h"

namespace mu::reprise {
//! NOTE: Reprise 0.20.0 Feedback Client (Phase 1, online-only). One attachment the user chose (or the auto-attached recent
//! log tail on a bug report): the raw bytes, the filename sent as the multipart file name, and the MIME content-type.
struct FeedbackAttachment
{
    std::string fileName;
    QByteArray data;
    std::string contentType;
};

//! The user-entered + context fields the CALLER (the dialog view-model, or the gated --test hook) fills before a submit. The
//! service fills the remaining AUTO-CONTEXT itself in submit(): appVersion (application version), userAgent (the OS string),
//! the honeypot `website` (always sent empty), and -- when attachLog is set (bug reports) -- the recent log tail appended to
//! files[]. `description` already has the "Steps to reproduce:" section folded in by the caller for a bug report (there is no
//! separate wire field). `tsMs` is the epoch-millisecond timestamp captured when the dialog OPENED: the server rejects a
//! submit made less than 3 seconds after open, so the caller carries the open-time ts through to here.
struct FeedbackSubmission
{
    std::string type;          // "bug" | "suggestion"
    std::string subject;
    std::string description;   // bug: the steps-to-reproduce section is already folded in under its heading
    std::string severity;      // bug only: "low" | "medium" | "high" | "critical" (empty for a suggestion)
    std::string pageUrl;       // the current view's URI string (interactive()->currentUri())
    int64_t tsMs = 0;          // epoch ms captured at DIALOG OPEN (the >=3s-since-open server guard)
    bool attachLog = false;    // bug: append the recent log tail as a files[] part
    std::vector<FeedbackAttachment> files;   // the user-chosen attachments (already read + capped by the caller)

    //! Phase 2 (0.20.1) offline-queue DRAIN overrides: when non-empty, submit() sends THESE verbatim instead of re-resolving
    //! them, so a report drained from the offline queue carries the SAME userAgent/appVersion it was captured with (the queue
    //! saved them at enqueue). Empty on the normal live path (submit() resolves them fresh). On a drain the saved log tail
    //! rides in files[] with attachLog=false, so no fresh tail is built.
    std::string userAgentOverride;
    std::string appVersionOverride;

    //! Same offline-queue DRAIN-override role for the DETECTED OMR engine versions (Audiveris + the bundled Tesseract),
    //! stamped from IAudiverisInfo at report time: non-empty sends THESE verbatim so a drained report carries the versions
    //! captured when it was first reported, not whatever Audiveris looks like on the machine/state that happens to drain it.
    //! Empty on the normal live path (submit() probes them fresh), and legitimately empty when Audiveris is not detected.
    std::string audiverisVersionOverride;
    std::string tesseractVersionOverride;

    //! Dev/test only: when non-empty, POST to THIS URL instead of the real feedback endpoint. The gated --test hook points it
    //! at an unreachable URL to force a transient network failure, so the offline-queue path is headless-verifiable without
    //! physically disconnecting. Empty in every normal path.
    std::string endpointOverride;
};

//! The result of a submit: issueId carries the forge tracker's new issue number on success; error carries a plain-English
//! message on failure (a network failure, an offline machine, or a server-reported rejection). `diag` is the field-by-field
//! dump of the exact multipart the service assembled right before POST (also LOGI'd), returned so a headless --test run can
//! verify the assembled field names/values without reading the live log file.
struct FeedbackResult
{
    bool ok = false;
    int64_t issueId = 0;
    std::string error;
    std::string diag;

    //! Phase 2 (0.20.1): true when the failure was a NETWORK/offline/transient error (a QNetworkReply error or the transfer
    //! timeout) rather than a well-formed server rejection or an unparseable reply. The caller queues ONLY on networkFailure;
    //! a server {"ok":false} (networkFailure=false) is a permanent/validation rejection that keeps the form + shows the inline
    //! error. Always false on ok=true.
    bool networkFailure = false;
};

//! The auto-context the service resolves for a submission -- the userAgent + appVersion it would POST (honoring the
//! submission's overrides), plus the recent-log tail attachment when attachLog is set. Exposed via resolveContext() so the
//! offline queue (Phase 2) can PERSIST this at enqueue time: a queued copy must carry the context + the log tail captured at
//! the moment of the failed send, not whatever the machine looks like whenever a later retry happens to run.
struct FeedbackResolvedContext
{
    std::string userAgent;
    std::string appVersion;
    //! The DETECTED Audiveris + bundled-Tesseract versions this submission would POST (honoring the submission's overrides),
    //! probed from IAudiverisInfo. EMPTY when Audiveris is not installed/located -- the server treats empty as "unknown",
    //! the same convention appVersion uses. Persisted by the offline queue at enqueue so a later drain re-sends these.
    std::string audiverisVersion;
    std::string tesseractVersion;
    bool hasLogTail = false;
    FeedbackAttachment logTail;
};

//! NOTE: Reprise-own, app-lifetime service that submits a feedback report (a bug report or a suggestion) to the Reprise
//! feedback tracker as a multipart/form-data POST. Phase 1 is ONLINE-ONLY: a failed/offline submit returns ok=false with a
//! plain-English error and keeps no queue (the offline queue is Phase 2 / 0.20.1). submit() BLOCKS (pumping the event loop,
//! the same idiom LanguagePackService::addOrUpdatePack uses) until the round-trip finishes or the transfer times out, so the
//! user-initiated dialog can show the result inline. Exported globally so the transient QML dialog view-model (a different
//! module's QML) and the gated --test hook both drive the one submit path. The service fills the auto-context fields
//! (appVersion / userAgent / the recent-log tail) itself; see FeedbackSubmission.
class IFeedbackSubmitService : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IFeedbackSubmitService)

public:
    virtual ~IFeedbackSubmitService() = default;

    //! Assemble the multipart (the caller's fields + the auto-context the service fills), LOGI a field-by-field DIAG dump,
    //! POST it to the feedback endpoint, and parse the JSON reply. Blocking. Never throws; every failure is an ok=false result
    //! (networkFailure distinguishes an offline/transient failure, which the caller queues, from a server rejection).
    virtual FeedbackResult submit(const FeedbackSubmission& submission) = 0;

    //! Resolve the auto-context the service WOULD attach to this submission (userAgent + appVersion, honoring the submission's
    //! overrides, and the recent-log tail when attachLog is set). Does NOT POST. Used by the offline queue to persist the
    //! context + log tail at the moment of a failed send.
    virtual FeedbackResolvedContext resolveContext(const FeedbackSubmission& submission) const = 0;
};
}
