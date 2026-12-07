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
    //! POST it to the feedback endpoint, and parse the JSON reply. Blocking. Never throws; every failure is an ok=false result.
    virtual FeedbackResult submit(const FeedbackSubmission& submission) = 0;
};
}
