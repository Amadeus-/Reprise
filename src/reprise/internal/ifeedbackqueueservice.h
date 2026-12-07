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

#include <string>

#include "modularity/imoduleinterface.h"

#include "ifeedbacksubmitservice.h"

namespace mu::reprise {
//! NOTE: Reprise 0.20.1 Feedback Client (Phase 2) OFFLINE QUEUE. The single owner of the on-disk feedback queue: when a
//! live submit fails because the machine is offline (or the transfer times out), the dialog view-model hands the submission
//! here instead of discarding it. enqueue() persists ONE folder per submission under <userAppDataPath>/feedback_queue --
//! payload.json (the user + context fields, including the userAgent/appVersion the submit service resolved and the open ts)
//! plus COPIES of the chosen attachment files and the captured recent-log tail (copied at enqueue, since the originals may
//! move/rotate before a later retry). drain() re-POSTs each queued submission through IFeedbackSubmitService and deletes the
//! folder on success. The service runs a LIGHT backoff QTimer (~30s, backing off to a few minutes) only WHILE items remain
//! queued -- no timer, and so no background network, once the queue is empty. Exported globally so the QML dialog view-model,
//! the reprise module's launch drain, and the gated --test hook all share the one queue. There is NO live connectivity
//! listener (retry is launch + after-a-successful-send + the backoff poll only).
class IFeedbackQueueService : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IFeedbackQueueService)

public:
    virtual ~IFeedbackQueueService() = default;

    //! Persist a submission that failed to send because the machine was offline/the transfer timed out. Resolves + copies
    //! the auto-context (userAgent/appVersion + the recent-log tail) and the chosen attachments into one folder under
    //! feedback_queue, and arms the backoff retry timer. Returns the new submission's queue id (the folder name), or an
    //! empty string if the folder could not be written.
    virtual std::string enqueue(const FeedbackSubmission& submission) = 0;

    //! Best-effort: re-POST every queued submission through IFeedbackSubmitService, deleting each folder on success. A
    //! network failure stops the pass (the machine is offline; the rest wait for the next retry); a permanent server
    //! rejection drops that one folder so the queue can never get stuck on a bad item. Returns how many submissions remain
    //! queued afterward. Does NOT itself (re)arm the timer -- callers that want the backoff loop use kickRetry()/enqueue().
    virtual int drain() = 0;

    //! How many submissions are queued on disk right now.
    virtual int pendingCount() const = 0;

    //! The absolute queue directory path (<userAppDataPath>/feedback_queue). For diagnostics + the --test hook.
    virtual std::string queueDir() const = 0;

    //! A human, multi-line listing of the whole queue (each folder, its files + sizes). For the --test hook's DIAG, so the
    //! queued-while-offline state is headless-verifiable without reading the live disk.
    virtual std::string describeQueue() const = 0;

    //! Launch / wake-up entry: if anything is queued, schedule a drain soon (and keep the backoff loop running until the
    //! queue empties). A no-op when the queue is empty. Called from the reprise module's GuiApp init.
    virtual void kickRetry() = 0;
};
}
