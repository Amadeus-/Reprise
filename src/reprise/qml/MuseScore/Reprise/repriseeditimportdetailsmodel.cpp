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

#include "repriseeditimportdetailsmodel.h"

#include "reprise/reprisecommands.h"
#include "project/inotationproject.h"
#include "global/io/path.h"

using namespace mu::reprise;
using namespace muse;

RepriseEditImportDetailsModel::RepriseEditImportDetailsModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: Nothing that resolves the IoC context may run here -- iocCtxForQmlObject(this) is lazy and the QQmlContext is
    //! attached only after this ctor returns. Touching a ContextInject (projectSession() / commandDispatcher()) now trips
    //! the "QQmlContext is not set" assert and resolves to a null service. All context-dependent setup is deferred to
    //! init(), driven by the button's Component.onCompleted (mirrors ImportProgressModel's load()).
}

void RepriseEditImportDetailsModel::init()
{
    if (m_inited)
    {
        return;
    }

    m_inited = true;

    //! Mirror RepriseCommandsState's enable rule for REPRISE_EDIT_IMPORT_DETAILS_COMMAND: recompute on projectChanged
    //! (open / close / switch) AND on the CURRENT project's pathChanged + reprBundleInfoChanged, re-hooking the latter two
    //! each time the project object changes. A fresh 0.35.1 import opens as an unsaved working document (projectChanged ->
    //! not a .repr and no scan path yet) and recordReprBundleInfo runs AFTER projectChanged with no pathChanged firing pre-
    //! save, so reprBundleInfoChanged is what re-exposes the button the instant provenance is recorded; pathChanged still
    //! covers the later save-as to the .repr (setPath fires pathChanged, NOT projectChanged). The onNotify receiver is this
    //! (Asyncable), so the connections auto-disconnect when a project is destroyed; projectChanged fires once per project
    //! object, so there is no duplicate connection on the same object (mirrors reprisecommandsstate.cpp's own hookup).
    projectSession()->projectChanged().onNotify(this, [this]()
    {
        recompute();

        const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
        if (project)
        {
            project->pathChanged().onNotify(this, [this]()
            {
                recompute();
            });

            project->reprBundleInfoChanged().onNotify(this, [this]()
            {
                recompute();
            });
        }
    });

    recompute();

    return;
}

void RepriseEditImportDetailsModel::recompute()
{
    //! Enabled on ANY open imported scan -- either a SAVED .repr (file suffix "repr", REPRISE_PROJECT_SUFFIX) OR a still-
    //! unsaved fresh import (reprOriginalScanPath() non-empty, recorded at recognition by recordReprBundleInfo BEFORE any
    //! save). 0.35.1 made an import open as an unsaved working document, so the suffix alone would hide the button during a
    //! normal import (esp. after a cancelled save-collision); the scan-path signal re-exposes it for the whole import. On any
    //! other document (a plain .mscz / New) or with nothing open it is false, so the button hides (the status-bar analogue of
    //! the Tools item greying out). The exact test RepriseCommandsState::commandState applies to the same command.
    const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
    const bool isScan = project && (muse::io::suffix(project->path()) == "repr" || !project->reprOriginalScanPath().empty());
    if (isScan == m_available)
    {
        return;
    }

    m_available = isScan;
    emit availableChanged();

    return;
}

void RepriseEditImportDetailsModel::edit()
{
    if (!commandDispatcher())
    {
        return;
    }

    //! The same bare command the Tools-menu item fires -- the handler (ImportPdfController::editImportDetails) re-opens the
    //! Confirm import details dialog, which self-seeds from the current score. The returned promise is intentionally ignored.
    commandDispatcher()->dispatch(REPRISE_EDIT_IMPORT_DETAILS_COMMAND);

    return;
}
