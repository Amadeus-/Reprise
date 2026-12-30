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
#include <QQuickWindow>
#include <qqmlintegration.h>

#include "modularity/ioc.h"

#include "ui/iuistate.h"
#include "ui/imainwindow.h"

namespace mu::reprise {
//! Reprise FIRST-LAUNCH / RESTORE WINDOW helper. On a fresh profile (no persisted window geometry -- nothing yet written
//! into the "window" key of the workspace state, which is only serialised on a graceful shutdown) Reprise's main
//! ApplicationWindow would otherwise open at its hardcoded QML default (1150x800, see AppWindow.qml) instead of maximized.
//! muse's own "show maximized when no geometry was restored" fallback IS active (dockwindow.cpp loadPage ~255-265, re-enabled
//! by a +Update: setWindowState(Maximized) when !m_hasGeometryBeenRestored || window()->isFullScreen()), but it does NOT cover
//! Reprise's frameless main window: Qt misreports that window's MAXIMIZED state as FullScreen, and on restore KDDockWidgets'
//! LayoutSaver applies the smaller normalGeometry for any non-Normal saved state -- so a window last left maximized reopens
//! windowed and its opening size compound-shrinks per build, with both of muse's safeguards bailing. muse\ is kept pristine,
//! so this non-muse helper works around it from the appshell side: WindowContent.qml calls maximizeOnFirstLaunchIfNeeded() on
//! the first DockWindow::pageLoaded. It parses the persisted "window" blob and re-maximizes when geometry is empty (fresh
//! profile) OR the saved mainWindows[0].windowState was Maximized/FullScreen; a deliberately-windowed window (Normal/None) is
//! left untouched, so the user's saved size/position is always honoured.
class StartupWindowModel : public QObject, public muse::Contextable
{
    Q_OBJECT

    QML_ELEMENT

    muse::ContextInject<muse::ui::IUiState> uiState = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };

public:
    explicit StartupWindowModel(QObject* parent = nullptr);
    ~StartupWindowModel() override;

    //! Called from WindowContent.qml on the first DockWindow::pageLoaded. Idempotent (runs its decision at most once): show the
    //! main window maximized when no geometry was persisted (first launch) OR the saved window state was Maximized/FullScreen;
    //! leave a deliberately-windowed (Normal/None) restored geometry alone. In REPRISE_TEST_MODE it instead hides the window
    //! and registers an aboutToQuit guard that re-writes the restored geometry so a --test session never pollutes the persisted
    //! "window" state. Safe to call on every pageLoaded -- it no-ops after the first decision.
    Q_INVOKABLE void maximizeOnFirstLaunchIfNeeded();

    //! Reprise dev test mode PRE-SHOW suppression. Called from the platform Main.qml Component.onCompleted immediately AFTER
    //! window.init() (DockWindow::restoreGeometry), while the main window is still hidden and BEFORE muse maps it with its
    //! single setVisible(true). In REPRISE_TEST_MODE it clears any restored maximized/fullscreen state and parks the window
    //! off every physical screen, so muse's first show never maps a visible frame -- the launch-flash fix. No-op otherwise.
    Q_INVOKABLE void hideForTestModeBeforeShow(QQuickWindow* window);

private:
    bool m_handled = false;
};
}
