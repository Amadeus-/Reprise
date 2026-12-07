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

#include "feedbackcontroller.h"

#include <cstdint>
#include <functional>

#include <QDateTime>
#include <QtGlobal>

#include "global/types/uri.h"
#include "global/types/val.h"
#include "global/log.h"

using namespace mu;
using namespace mu::reprise;
using namespace muse;

void FeedbackController::init()
{
    //! The two Help-menu actions. Bare Commands (no input, no structured output): each opens the Feedback dialog in its mode.
    commandDispatcher()->onRequest(this, REPRISE_REPORT_BUG_COMMAND,
                                   [this](const muse::rcommand::Params&) { return openFeedback("bug"); });
    commandDispatcher()->onRequest(this, REPRISE_SEND_FEEDBACK_COMMAND,
                                   [this](const muse::rcommand::Params&) { return openFeedback("suggestion"); });

    //! Dev-only (--test gated) end-to-end submit hook.
    commandDispatcher()->onRequest<FeedbackTestSubmitCommand>(this, std::function<muse::RetVal<FeedbackTestSubmitCommand::Output>(const FeedbackTestSubmitCommand&)>(
                                                                  [this](const FeedbackTestSubmitCommand& c) { return feedbackTestSubmit(c); }));

    return;
}

muse::Ret FeedbackController::openFeedback(const std::string& mode)
{
    //! The dialog's view-model reads the `mode` query param to preset its Bug/Suggestion toggle. No payload beyond that -- the
    //! dialog gathers the rest of its auto-context itself (page URL, version, OS), and the submit service fills the log tail.
    UriQuery query("musescore://reprise/feedback");
    query.addParam("mode", Val(mode));
    interactive()->open(query);

    LOGI() << "Reprise feedback: opened the Feedback dialog (mode=" << mode << ")";

    return make_ok();
}

muse::RetVal<FeedbackTestSubmitCommand::Output> FeedbackController::feedbackTestSubmit(const FeedbackTestSubmitCommand& cmd)
{
    using RV = muse::RetVal<FeedbackTestSubmitCommand::Output>;

    FeedbackTestSubmitCommand::Output out;

    //! Dev-only: never usable in a normal user session. Only a headless --test instance sets REPRISE_TEST_MODE.
    if (!qEnvironmentVariableIsSet("REPRISE_TEST_MODE"))
    {
        out.ok = false;
        out.error = "dev-only hook: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (!feedbackSubmitService())
    {
        out.ok = false;
        out.error = "feedback submit service unavailable";
        return RV::make_ok(out);
    }

    FeedbackSubmission sub;
    sub.type = cmd.type.empty() ? std::string("bug") : cmd.type;
    sub.subject = cmd.subject;
    sub.description = cmd.descriptionText;
    sub.severity = (sub.type == "bug") ? cmd.severity : std::string();

    //! Fold the steps-to-reproduce into the description under a heading for a bug report (there is no separate wire field) --
    //! the SAME shaping the dialog does on submit, so the test exercises the real description payload.
    if (sub.type == "bug" && !cmd.steps.empty())
    {
        if (!sub.description.empty())
        {
            sub.description += "\n\n";
        }
        sub.description += "Steps to reproduce:\n";
        sub.description += cmd.steps;
    }

    //! pageUrl: the arg override, else the current view's URI.
    sub.pageUrl = cmd.pageUrl.empty() ? interactive()->currentUri().val.toString() : cmd.pageUrl;

    //! ts at "open": `openedMsAgo` in the past so the server's >=3s-since-open guard passes without a real wait. Clamp the
    //! floor to 3000 so a careless arg can never trip the guard.
    const int msAgo = cmd.openedMsAgo < 3000 ? 3000 : cmd.openedMsAgo;
    sub.tsMs = QDateTime::currentMSecsSinceEpoch() - static_cast<int64_t>(msAgo);

    sub.attachLog = cmd.attachLog;

    //! Snapshot the queue before we touch it, for the before/after DIAG.
    if (feedbackQueueService())
    {
        out.queueDir = feedbackQueueService()->queueDir();
        out.pendingBefore = feedbackQueueService()->pendingCount();
    }

    if (cmd.forceQueue)
    {
        //! Phase 2 OFFLINE path: POST to an unreachable URL so submit() returns a transport-level failure (networkFailure),
        //! then ENQUEUE the report exactly as the live dialog does when offline. The unreachable override is NOT persisted --
        //! the queued copy re-POSTs to the real endpoint on drain.
        sub.endpointOverride = "http://127.0.0.1:1/reprise-feedback-unreachable";

        const FeedbackResult res = feedbackSubmitService()->submit(sub);
        out.submitted = res.ok;
        out.issueId = static_cast<int>(res.issueId);
        out.diag = res.diag;
        out.error = res.error;
        out.networkFailure = res.networkFailure;

        if (res.networkFailure && feedbackQueueService())
        {
            out.queuedId = feedbackQueueService()->enqueue(sub);
            out.queued = !out.queuedId.empty();
        }
    }
    else if (!cmd.drain)
    {
        //! The original end-to-end submit to the REAL endpoint (no offline test levers set).
        const FeedbackResult res = feedbackSubmitService()->submit(sub);
        out.submitted = res.ok;
        out.issueId = static_cast<int>(res.issueId);
        out.diag = res.diag;
        out.error = res.error;
        out.networkFailure = res.networkFailure;
    }

    if (cmd.drain && feedbackQueueService())
    {
        //! Phase 2 RETRY: re-POST every queued report to the real endpoint; each is deleted on a successful send.
        feedbackQueueService()->drain();
    }

    //! Report the queue state after whatever we did (count + a folder-contents listing), so the queued-while-offline ->
    //! drained-on-retry transition is headless-verifiable without reading the live disk.
    if (feedbackQueueService())
    {
        out.pendingAfter = feedbackQueueService()->pendingCount();
        out.queueDiag = feedbackQueueService()->describeQueue();
    }

    out.ok = true;

    return RV::make_ok(out);
}
