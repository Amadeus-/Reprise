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

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/commandable.h"
#include "global/types/ret.h"

#include "ifeedbacksubmitservice.h"
#include "ifeedbackqueueservice.h"

#include "reprise/reprisecommands.h"

namespace mu::reprise {
//! Reprise 0.20.0 Feedback Client (Phase 1) controller. Owns the two Help-menu command handlers that open the single
//! reprise-owned Feedback dialog -- "Report a bug" (bug mode) and "Send feedback" (suggestion mode) -- plus the dev-only,
//! --test-gated hook that submits a canned report through IFeedbackSubmitService END-TO-END for headless verification. Kept
//! isolated in the reprise module (like ImportPdfController) so upstream merges stay clean. Context-scoped (per-project) so
//! it has the context command dispatcher + interactive.
class FeedbackController : public muse::Contextable, public muse::async::Asyncable, public muse::rcommand::Commandable
{
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::GlobalInject<mu::reprise::IFeedbackSubmitService> feedbackSubmitService;
    muse::GlobalInject<mu::reprise::IFeedbackQueueService> feedbackQueueService;

public:
    explicit FeedbackController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void init();

private:
    //! Open the Feedback dialog in a given mode by opening "musescore://reprise/feedback?mode=<mode>" on the interactive
    //! stack (the dialog's view-model reads `mode` to preset its Bug/Suggestion toggle). Both menu handlers delegate here.
    muse::Ret openFeedback(const std::string& mode);

    //! Dev-only MCP/API hook (REPRISE_TEST_MODE gated): build a FeedbackSubmission from the canned args + auto-read pageUrl,
    //! set ts to `openedMsAgo` in the past (so the >=3s-since-open server guard passes), submit it through the live service,
    //! and return the parsed issueId + the pre-send DIAG. Refuses with ok=false when not in --test mode. 0.20.1 Phase 2: the
    //! `forceQueue` lever POSTs to an unreachable URL so the submit fails transiently and is ENQUEUED (proving the offline
    //! path headlessly); the `drain` lever re-POSTs every queued report to the real endpoint; both report the queue state.
    muse::RetVal<FeedbackTestSubmitCommand::Output> feedbackTestSubmit(const FeedbackTestSubmitCommand& cmd);
};
}
