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

#include <QObject>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "rcommand/icommanddispatcher.h"
#include "project/iprojectsession.h"

namespace mu::reprise {
//! View-model behind the notation status-bar "Edit import details" button (0.19.17). `available` is true only while the
//! open document is a Reprise scan (its file suffix is "repr"), mirroring the enable rule the Tools-menu item uses
//! (RepriseCommandsState for REPRISE_EDIT_IMPORT_DETAILS_COMMAND); `edit()` dispatches that same command, which re-opens the
//! "Confirm import details" dialog on the current scan. Recomputes + re-notifies on projectChanged AND the current
//! project's pathChanged, so the button appears the instant a fresh import is saved as .repr and tracks document switches.
class RepriseEditImportDetailsModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

    QML_ELEMENT

    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };

public:
    explicit RepriseEditImportDetailsModel(QObject* parent = nullptr);

    bool available() const { return m_available; }

    //! Wire up the IoC context + the projectChanged / pathChanged subscriptions. Deferred to a QML Component.onCompleted
    //! call (NOT the ctor): iocCtxForQmlObject(this) is lazy and reads qmlContext(this), which QML attaches only AFTER
    //! this C++ ctor returns -- touching a ContextInject any earlier trips the "QQmlContext is not set" assert.
    Q_INVOKABLE void init();

    //! Dispatch REPRISE_EDIT_IMPORT_DETAILS_COMMAND -- re-opens the "Confirm import details" dialog on the current scan
    //! (the exact command the Tools-menu item fires). A no-op off a .repr (the command's own enable rule greys it there).
    Q_INVOKABLE void edit();

signals:
    void availableChanged();

private:
    //! Recompute m_available from the current project's path suffix ("repr") and emit availableChanged when it flips.
    void recompute();

    bool m_inited = false;
    bool m_available = false;
};
}
