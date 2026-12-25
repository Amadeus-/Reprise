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

#include "reprisestatusbarexportmodel.h"

#include "project/projectcommands.h"

using namespace mu::reprise;
using namespace muse;

RepriseStatusBarExportModel::RepriseStatusBarExportModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: Nothing that resolves the IoC context may run here -- iocCtxForQmlObject(this) is lazy and the QQmlContext is
    //! attached only after this ctor returns. Touching a ContextInject (projectSession() / commandDispatcher()) now trips
    //! the "QQmlContext is not set" assert and resolves to a null service. All context-dependent setup is deferred to
    //! init(), driven by the button's Component.onCompleted (mirrors RepriseEditImportDetailsModel).
}

void RepriseStatusBarExportModel::init()
{
    if (m_inited)
    {
        return;
    }

    m_inited = true;

    //! Mirror ExportCommand's HasProject enable rule: recompute whenever a project opens / closes / switches. The onNotify
    //! receiver is this (Asyncable), so the connection auto-disconnects on destruction.
    projectSession()->projectChanged().onNotify(this, [this]()
    {
        recompute();
    });

    recompute();

    return;
}

void RepriseStatusBarExportModel::recompute()
{
    //! Visible exactly while a project is open (the status-bar analogue of ExportCommand greying out with nothing loaded).
    const bool hasProject = projectSession() && projectSession()->project() != nullptr;
    if (hasProject == m_available)
    {
        return;
    }

    m_available = hasProject;
    emit availableChanged();

    return;
}

void RepriseStatusBarExportModel::openExport()
{
    if (!commandDispatcher())
    {
        return;
    }

    //! The same bare command the File-menu Export item fires -- ProjectActionsController::exportScore() opens the
    //! musescore://project/export dialog (the 0.25.0 Export to file / Send to notation software selector). Promise ignored.
    commandDispatcher()->dispatch(mu::project::ExportCommand::id);

    return;
}
