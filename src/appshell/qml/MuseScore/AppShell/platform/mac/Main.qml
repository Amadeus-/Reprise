/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
 
import QtQuick

import MuseScore.AppShell
import MuseScore.Reprise

AppWindow {
    id: root

    PlatformMenuBar {
        id: menuBar
    }

    //! Reprise dev test mode: clears the just-restored maximized state + parks the window off-screen BEFORE muse's first
    //! setVisible(true), so a headless --test capture instance never flashes the main window on screen (no-op otherwise).
    //! REPRISE DIVERGENCE (src\appshell).
    StartupWindowModel {
        id: startupWindowGuard
    }

    Component.onCompleted: {
        menuBar.load();
        window.init()

        //! Reprise test mode only: suppress the window BEFORE muse maps it (see startupWindowGuard above).
        startupWindowGuard.hideForTestModeBeforeShow(root)
    }

    WindowContent {
        id: window

        anchors.fill: parent
    }
}
