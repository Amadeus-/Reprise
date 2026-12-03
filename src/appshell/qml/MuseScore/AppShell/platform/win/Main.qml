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
import QtQuick.Window

import Muse.Ui
import Muse.UiComponents
import MuseScore.AppShell
import MuseScore.Reprise

AppWindow {
    id: root

    //! Reprise dev test mode: clears the just-restored maximized state + parks the window off-screen BEFORE muse's first
    //! setVisible(true), so a headless --test capture instance never flashes the main window on screen (no-op otherwise).
    //! REPRISE DIVERGENCE (src\appshell).
    StartupWindowModel {
        id: startupWindowGuard
    }

    function toggleMaximized() {
        if (root.visibility === Window.Maximized) {
            root.showNormal()
        } else {
            root.showMaximized()
        }
    }

    WindowsModel {
        id: windowsModel

        mainWindowTitleBarMoveArea: appTitleBar.titleMoveAreaRect
    }

    Component.onCompleted: {
        window.init()

        //! Reprise test mode only: suppress the window BEFORE muse maps it (see startupWindowGuard above).
        startupWindowGuard.hideForTestModeBeforeShow(root)
    }

    AppTitleBar {
        id: appTitleBar

        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right

        height: 32
        title: root.title

        windowVisibility: root.visibility
        isFullScreen: root.requestedFullScreen

        appWindow: root

        onShowWindowMinimizedRequested: {
            root.showMinimizedWithSavePreviousState()
        }

        onToggleWindowMaximizedRequested: {
            root.toggleMaximized()
        }

        onCloseWindowRequested: {
            Qt.callLater(root.close)
        }
    }

    WindowContent {
        id: window

        anchors.top: appTitleBar.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
    }
}
