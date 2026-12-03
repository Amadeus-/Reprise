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

#include "rcommand/imodulecommandsstate.h"
#include "rcommand/icommandsregister.h"

#include "global/modularity/ioc.h"
#include "global/async/asyncable.h"

#include "project/iprojectsession.h"

#include "iimportprogresstracker.h"

namespace mu::reprise {
//! NOTE: Reprise command enable-states. Every reprise command is ALWAYS enabled EXCEPT the New-Scan / Import command
//! (REPRISE_IMPORT_PDF_COMMAND), which is DISABLED while a recognition is already active (snapshot().active) -- this is
//! the single-import guard's primary prevention: the New-Scan tile + File->New entry grey out so a second import cannot
//! be launched. It re-enables the instant the active run finishes / errors / is cancelled (driven by the tracker's
//! activeChanged notification). "Import" otherwise creates a score, so it must be clickable with no score/notation open
//! (mirrors the project module's PCondition::Any). Without a registered IModuleCommandsState, muse::rcommand::CommandsState
//! falls back to the default CommandState() whose enabled==false, so every menu item would be grayed out.
class RepriseCommandsState : public muse::rcommand::IModuleCommandsState, public muse::Contextable, public muse::async::Asyncable
{
    muse::GlobalInject<muse::rcommand::ICommandsRegister> commandsRegister;
    muse::GlobalInject<mu::reprise::IImportProgressTracker> importProgressTracker;
    //! 0.19.9: context-scoped handle to the current project, so the Edit-import-details command can grey out unless the open
    //! document is a .repr scan (its enable rule reads the current project's file suffix). Same inject the autosaver uses.
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

public:
    explicit RepriseCommandsState(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    std::string moduleName() const override;

    void init() override;
    void deinit() override;

    muse::rcommand::CommandState commandState(const muse::rcommand::Command& command) const override;
    muse::async::Channel<muse::rcommand::Command, muse::rcommand::CommandState> commandStateChanged() const override;

private:
    muse::async::Channel<muse::rcommand::Command, muse::rcommand::CommandState> m_commandStateChanged;
};
}
