/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) MuseScore Limited and others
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

#include "global/modularity/imoduleinterface.h"

#include "global/async/channel.h"
#include "global/async/notification.h"

#include "../appshelltypes.h"

namespace mu::appshell {
class IAppshellCommandsController : MODULE_CONTEXT_INTERFACE
{
    INTERFACE_ID(IAppshellCommandsController)
public:
    virtual ~IAppshellCommandsController() = default;

    virtual muse::async::Channel<DockName> dockToggleRequested() const = 0;

    //! NOTE: True only when the user explicitly entered full screen (via the Full screen command).
    //! Distinct from IMainWindow::isFullScreen(), which is tripped by Qt misreporting a maximized
    //! frameless window (covering the whole screen) as full screen.
    virtual bool isRequestedFullScreen() const = 0;
    virtual muse::async::Notification isRequestedFullScreenChanged() const = 0;
};
}
