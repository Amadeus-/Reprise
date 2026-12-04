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

#include "reprisecommandsstate.h"

#include "reprise/reprisecommands.h"

#include "project/inotationproject.h"
#include "global/io/path.h"

using namespace muse;
using namespace muse::rcommand;
using namespace mu::reprise;

std::string RepriseCommandsState::moduleName() const
{
    return "reprise";
}

void RepriseCommandsState::init()
{
    //! NOTE: All reprise commands are always enabled. Seed the cache so the UI reflects the enabled state immediately.
    IModuleCommandsRegisterPtr moduleRegister = commandsRegister()->moduleRegister(moduleName());
    IF_ASSERT_FAILED(moduleRegister) {
        return;
    }

    for (const Command& command : moduleRegister->commandList())
    {
        m_commandStateChanged.send(command, commandState(command));
    }

    //! When a recognition starts / finishes / is cancelled the active flag flips; re-send the New-Scan command's state
    //! so its menu item + tile grey out while one import runs and re-enable the instant it is over. All on the UI thread.
    importProgressTracker()->activeChanged().onNotify(this, [this]()
    {
        m_commandStateChanged.send(REPRISE_IMPORT_PDF_COMMAND, commandState(REPRISE_IMPORT_PDF_COMMAND));
    });

    //! 0.19.9: the Edit-import-details command is enabled ONLY on a .repr scan, so re-send its state whenever the current
    //! project changes (open / close / switch), to grey/un-grey the Tools menu item live. Same projectChanged signal the
    //! autosaver observes. All on the UI thread.
    //! 0.19.12: a fresh import first OPENS the stripped temp .xml (projectChanged fires -> state recomputed DISABLED, suffix
    //! != repr) and only THEN save-as's it to the .repr -- NotationProject::setPath fires pathChanged, NOT projectChanged --
    //! so the stale DISABLED state used to persist and the Tools item stayed greyed until a close/reopen. Fix: ALSO re-send
    //! the state on the CURRENT project's pathChanged, re-connecting it each time the project object changes, so the item
    //! enables the instant the scan is saved as .repr. The onNotify(this, ...) receiver is this (Asyncable), so connections
    //! auto-disconnect when a project is destroyed; projectChanged fires once per project object, so there is no duplicate
    //! connection on the same object (mirrors projectsession.cpp's own per-setProject pathChanged hookup).
    projectSession()->projectChanged().onNotify(this, [this]()
    {
        m_commandStateChanged.send(REPRISE_EDIT_IMPORT_DETAILS_COMMAND, commandState(REPRISE_EDIT_IMPORT_DETAILS_COMMAND));

        const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
        if (project)
        {
            project->pathChanged().onNotify(this, [this]()
            {
                m_commandStateChanged.send(REPRISE_EDIT_IMPORT_DETAILS_COMMAND, commandState(REPRISE_EDIT_IMPORT_DETAILS_COMMAND));
            });
        }
    });

    return;
}

void RepriseCommandsState::deinit()
{
    return;
}

CommandState RepriseCommandsState::commandState(const Command& command) const
{
    //! NOTE: The New-Scan / Import command is DISABLED while a recognition is already active -- this greys the New-Scan
    //! tile + File->New entry so a second import cannot be launched concurrently (the single-import guard). It re-enables
    //! the moment the active run ends (activeChanged re-sends this state). Every OTHER reprise command is always available
    //! -- "Import" creates a score, so with no active run it must be clickable even when no score/notation is open
    //! (equivalent to the project module's PCondition::Any).
    if (command == REPRISE_IMPORT_PDF_COMMAND)
    {
        //! 0.19.0: also disabled while the post-import "Confirm the basics" dialog is up (confirmActive) -- the import is not
        //! finished until the user dismisses it, so a second import must not start underneath it. activeChanged re-sends this.
        const ImportProgressSnapshot snap = importProgressTracker()->snapshot();
        const bool busy = snap.active || snap.confirmActive;
        return CommandState(!busy, false);
    }

    //! 0.19.9: Edit-import-details is enabled ONLY when the open document is a Reprise scan -- i.e. the current project's file
    //! suffix is "repr" (the REPRISE_PROJECT_SUFFIX, reprfile.h). On any other doc (a plain .mscz) or with nothing open, it is
    //! DISABLED (greyed, not hidden), so the Tools item greys out off a scan. projectChanged re-sends this (see init()).
    if (command == REPRISE_EDIT_IMPORT_DETAILS_COMMAND)
    {
        const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
        const bool isScan = project && muse::io::suffix(project->path()) == "repr";
        return CommandState(isScan, false);
    }

    return CommandState(true, false);
}

async::Channel<Command, CommandState> RepriseCommandsState::commandStateChanged() const
{
    return m_commandStateChanged;
}
