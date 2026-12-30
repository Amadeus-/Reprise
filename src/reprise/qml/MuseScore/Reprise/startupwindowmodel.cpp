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
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonValue>
#include <QJsonParseError>

#include "log.h"

using namespace mu::reprise;

namespace {
//! Reprise WINDOW-STATE RESTORE WORKAROUND (Fix A helper). The persisted "window" state (uiState()->windowGeometry()) is the
//! serialized KDDockWidgets layout -- a JSON document. The main window's restore state lives at mainWindows[0].windowState
//! (KDDockWidgets::WindowState: None=0, Minimized=1, Maximized=2, FullScreen=4). Returns -1 when the blob is empty,
//! unparseable, or carries no main window, so the caller leaves the restored geometry alone in that ambiguous case.
static int32_t savedMainWindowState(const QByteArray& windowBlob)
{
    QJsonParseError err;
    const QJsonDocument doc = QJsonDocument::fromJson(windowBlob, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
    {
        return -1;
    }

    const QJsonArray mainWindows = doc.object().value("mainWindows").toArray();
    if (mainWindows.isEmpty())
    {
        return -1;
    }

    const QJsonValue stateVal = mainWindows.first().toObject().value("windowState");
    if (!stateVal.isDouble())
    {
        return -1;
    }

    return static_cast<int32_t>(stateVal.toInt());
}
}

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
        //! Reprise --test PERSISTED-GEOMETRY GUARD (Fix B). A --test/REPRISE_TEST_MODE session clears the window's maximized
        //! state and parks it off-screen (above + in hideForTestModeBeforeShow). muse's DockWindow::onQuit -> saveWindowGeometry
        //! (dockwindow.cpp, PRISTINE-LOCKED, no test-mode guard) then serialises that test-mangled live window (WindowNoState,
        //! off-screen) into the SHARED workspace on a graceful shutdown -- which is why new builds, after their --test capture
        //! runs, reopen windowed and compound-shrink. Here we capture the already-restored "window" blob NOW (the user's real
        //! last-saved geometry: nothing has re-serialised it yet this session) and, on aboutToQuit, re-write it back so a
        //! --test session is a no-op on persisted geometry. ORDERING is the crux: this handler is connected on the FIRST
        //! pageLoaded, AFTER DockWindow connected its own onQuit in componentComplete, so Qt invokes ours LAST during
        //! aboutToQuit -- our good blob is what sits in the in-memory workspace when WorkspaceManager::deinit() later flushes
        //! it to Default.mws. We capture the IUiState shared_ptr + blob BY VALUE (never `this`): this model is destroyed with
        //! the page, but the service outlives aboutToQuit. REPRISE DIVERGENCE (src\reprise): a workaround for a muse-owned
        //! onQuit->saveWindowGeometry that has no --test guard and we keep muse\ pristine.
        const QByteArray savedWindowBlob = uiState()->windowGeometry();
        const std::shared_ptr<muse::ui::IUiState> uiStatePtr = uiState();
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, qApp, [uiStatePtr, savedWindowBlob]() {
            uiStatePtr->setWindowGeometry(savedWindowBlob);
        });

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

    //! Reprise WINDOW-STATE RESTORE WORKAROUND (Fix A). We re-maximize the main window on first launch when NO geometry was
    //! persisted (fresh profile) OR the saved window state was Maximized/FullScreen. This works around a muse/KDDockWidgets
    //! defect: the frameless main window's MAXIMIZED state is misreported by Qt as FullScreen, and on restore KDDockWidgets'
    //! LayoutSaver applies the smaller normalGeometry for any non-Normal saved state, so a window last left maximized reopens
    //! windowed (and the opening size compound-shrinks per build). muse's own two re-maximize safeguards (dockwindow.cpp
    //! loadPage, now ACTIVE: !m_hasGeometryBeenRestored || isFullScreen()) both bail here -- geometry WAS restored, and the
    //! live window does not read back as FullScreen in time. We parse mainWindows[0].windowState out of the persisted blob
    //! and re-maximize for empty/Maximized(2)/FullScreen(4); FullScreen is the frameless-maximized misreport and this app's
    //! users maximize rather than true-fullscreen, so we treat it as maximize. A Normal(0)/None window -- a deliberately
    //! windowed window -- is PRESERVED untouched, as is an unparseable blob (old behaviour). REPRISE DIVERGENCE (src\appshell
    //! + src\reprise): a workaround of a muse/KDDockWidgets-owned restore defect, with muse\ kept pristine.
    const QByteArray windowBlob = uiState()->windowGeometry();

    if (!window)
    {
        LOGW() << "no main window to maximize on first launch";
        return;
    }

    bool shouldMaximize = false;
    if (windowBlob.isEmpty())
    {
        shouldMaximize = true;
    }
    else
    {
        const int32_t windowState = savedMainWindowState(windowBlob);
        shouldMaximize = (windowState == 2 || windowState == 4);
    }

    if (shouldMaximize)
    {
        window->showMaximized();
    }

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
