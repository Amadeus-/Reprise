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

#include "startupwindowmodel.h"

#include <QWindow>
#include <QQuickWindow>

#include "log.h"

using namespace mu::reprise;

StartupWindowModel::StartupWindowModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: nothing that resolves the IoC context may run here -- iocCtxForQmlObject(this) is lazy (it reads qmlContext(this),
    //! attached only AFTER this ctor returns). All context access is deferred to maximizeOnFirstLaunchIfNeeded().
}

StartupWindowModel::~StartupWindowModel() = default;

void StartupWindowModel::maximizeOnFirstLaunchIfNeeded()
{
    if (m_handled)
    {
        return;
    }
    m_handled = true;

    QWindow* window = mainWindow() ? mainWindow()->qWindow() : nullptr;

    //! Reprise dev test mode (the --test / --headless-capture flag, signalled via REPRISE_TEST_MODE in src\app\main.cpp): make the
    //! main window NON-DISRUPTIVE -- parked off any physical screen, no-activate, and then fully hidden -- so an MCP/capture session
    //! never pops a window over the user's work or steals focus. This is now the BELT: hideForTestModeBeforeShow() (called from the
    //! platform Main.qml right after window.init()) already cleared the maximized state + parked the window off-screen BEFORE muse's
    //! single setVisible(true), so nothing ever maps on-screen (the launch-flash fix). By this FIRST onPageLoaded that show has run,
    //! so here we re-assert off-screen + no-activate and fully hide the window. The on-demand fork dialogs open their OWN windows
    //! (shown), and under the software Quick backend the flag also sets, those dialog windows still rasterize + grab while the Windows
    //! session is locked. This lives in reprise-owned src\ precisely so muse\ is never edited for it. REPRISE DIVERGENCE (src\appshell + src\reprise).
    if (qEnvironmentVariableIsSet("REPRISE_TEST_MODE"))
    {
        if (window)
        {
            window->setFlag(Qt::WindowDoesNotAcceptFocus, true);
            window->setPosition(-32000, -32000);
            window->setVisible(false);
        }
        else
        {
            LOGW() << "REPRISE_TEST_MODE: no main window to hide on first launch";
        }

        return;
    }

    //! Ground truth for "no geometry was restored": the persisted "window" state (read by DockWindow::restoreGeometry) is
    //! empty on a fresh profile. We deliberately maximize ONLY in that case, so a launch that DID restore saved geometry is
    //! never force-maximized over the user's chosen size/position.
    if (!uiState()->windowGeometry().isEmpty())
    {
        return;
    }

    if (!window)
    {
        LOGW() << "no main window to maximize on first launch";
        return;
    }

    window->showMaximized();

    return;
}

void StartupWindowModel::hideForTestModeBeforeShow(QQuickWindow* window)
{
    //! Reprise dev test mode PRE-SHOW suppression (the --test / --headless-capture flag, REPRISE_TEST_MODE, set in src\app\main.cpp).
    //! Runs from the platform Main.qml's Component.onCompleted immediately AFTER window.init() -- i.e. after DockWindow::init ->
    //! restoreGeometry has restored the user's persisted layout (which, for a window last closed maximized, puts the window into a
    //! MAXIMIZED state/geometry) onto the main ApplicationWindow while it is still visible:false (the AppWindow.qml default) and NOT
    //! yet mapped. muse GuiApplication::loadMainWindow then maps it with a single window->setVisible(true) (guiapplication.cpp ~:206,
    //! kept PRISTINE; its own comment confirms it is that explicit show -- not the restore -- that first puts the window on screen).
    //! WITHOUT this, that first show paints a full-screen blank-white MAXIMIZED frame for one compositor frame before the too-late
    //! onPageLoaded hide runs: the on-screen launch flash. HERE, while the window is still hidden, we clear the restored
    //! maximized/fullscreen state (so the pending show is windowed and therefore honours an explicit position) and park the window far
    //! off every physical screen, plus drop focus acceptance. A frameless window ignores window opacity, so OFFSCREEN + NON-MAXIMIZED
    //! -- not opacity -- is what guarantees muse's show maps nothing visible. The onPageLoaded belt above then fully hides it. muse\ is
    //! never touched. REPRISE DIVERGENCE (src\appshell Main.qml + src\reprise).
    if (!qEnvironmentVariableIsSet("REPRISE_TEST_MODE"))
    {
        return;
    }

    if (!window)
    {
        LOGW() << "REPRISE_TEST_MODE: no main window to suppress before first show";
        return;
    }

    window->setFlag(Qt::WindowDoesNotAcceptFocus, true);
    window->setWindowStates(Qt::WindowNoState);
    window->setPosition(-32000, -32000);

    return;
}
