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
import QtQuick

import Muse.Ui
import Muse.UiComponents

//! "Notation Software": the four OPTIONAL third-party notation apps (Sibelius, Finale, MuseScore, Dorico) whose program paths Reprise
//! remembers. Windows picks the program .exe; macOS picks the .app bundle. Unlike Audiveris none of these is required.
BaseSection {
    id: root

    title: qsTrc("preferences", "Notation Software")

    navigation.direction: NavigationPanel.Both

    //! Tighten the heading->first-control gap (override BaseSection's 18px Column spacing app-side; no muse-base edit).
    //! SAME VALUE in the other Reprise sections.
    spacing: 12

    property string sibeliusPath: ""
    property string sibeliusDir: ""
    property string finalePath: ""
    property string finaleDir: ""
    property string musescorePath: ""
    property string musescoreDir: ""
    property string doricoPath: ""
    property string doricoDir: ""

    //! Slim Detect-button sizing, SAME VALUES as the other Reprise sections (24 / 10).
    readonly property int tightButtonHeight: 24
    readonly property int tightButtonMargins: 10

    //! Windows picks an .exe; macOS picks an .app bundle (a directory, so no file-type filter applies there).
    readonly property var executableFilter: Qt.platform.os === "windows" ? [qsTrc("preferences", "Executable files") + " (*.exe)"] : []

    signal sibeliusPathChangeRequested(string path)
    signal finalePathChangeRequested(string path)
    signal musescorePathChangeRequested(string path)
    signal doricoPathChangeRequested(string path)

    signal detectSibeliusRequested()
    signal detectFinaleRequested()
    signal detectMuseScoreRequested()
    signal detectDoricoRequested()

    //! Flash a status on one app's row. appId: "sibelius" | "finale" | "musescore" | "dorico".
    function showStatus(appId, text, isSuccess) {
        var row = appId === "sibelius" ? sibeliusRow
                : appId === "finale" ? finaleRow
                : appId === "musescore" ? musescoreRow
                : doricoRow
        row.showStatus(text, isSuccess)
    }

    Column {
        width: parent.width
        spacing: 12

        RepriseExecutableRow {
            id: sibeliusRow

            label: qsTrc("preferences", "Sibelius executable")
            dialogTitle: qsTrc("preferences", "Choose the Sibelius executable")
            path: root.sibeliusPath
            dir: root.sibeliusDir
            filter: root.executableFilter
            minimumPickerWidth: root.columnWidth
            rowSpacing: root.columnSpacing
            tightButtonHeight: root.tightButtonHeight
            tightButtonMargins: root.tightButtonMargins
            navigationPanel: root.navigation
            navigationRow: 0

            onPathChangeRequested: function(path) {
                root.sibeliusPathChangeRequested(path)
                sibeliusRow.showStatus("", false)
            }
            onDetectRequested: root.detectSibeliusRequested()
        }

        RepriseExecutableRow {
            id: finaleRow

            label: qsTrc("preferences", "Finale executable")
            dialogTitle: qsTrc("preferences", "Choose the Finale executable")
            path: root.finalePath
            dir: root.finaleDir
            filter: root.executableFilter
            minimumPickerWidth: root.columnWidth
            rowSpacing: root.columnSpacing
            tightButtonHeight: root.tightButtonHeight
            tightButtonMargins: root.tightButtonMargins
            navigationPanel: root.navigation
            navigationRow: 1

            onPathChangeRequested: function(path) {
                root.finalePathChangeRequested(path)
                finaleRow.showStatus("", false)
            }
            onDetectRequested: root.detectFinaleRequested()
        }

        RepriseExecutableRow {
            id: musescoreRow

            label: qsTrc("preferences", "MuseScore executable")
            dialogTitle: qsTrc("preferences", "Choose the MuseScore executable")
            path: root.musescorePath
            dir: root.musescoreDir
            filter: root.executableFilter
            minimumPickerWidth: root.columnWidth
            rowSpacing: root.columnSpacing
            tightButtonHeight: root.tightButtonHeight
            tightButtonMargins: root.tightButtonMargins
            navigationPanel: root.navigation
            navigationRow: 2

            onPathChangeRequested: function(path) {
                root.musescorePathChangeRequested(path)
                musescoreRow.showStatus("", false)
            }
            onDetectRequested: root.detectMuseScoreRequested()
        }

        RepriseExecutableRow {
            id: doricoRow

            label: qsTrc("preferences", "Dorico executable")
            dialogTitle: qsTrc("preferences", "Choose the Dorico executable")
            path: root.doricoPath
            dir: root.doricoDir
            filter: root.executableFilter
            minimumPickerWidth: root.columnWidth
            rowSpacing: root.columnSpacing
            tightButtonHeight: root.tightButtonHeight
            tightButtonMargins: root.tightButtonMargins
            navigationPanel: root.navigation
            navigationRow: 3

            onPathChangeRequested: function(path) {
                root.doricoPathChangeRequested(path)
                doricoRow.showStatus("", false)
            }
            onDetectRequested: root.detectDoricoRequested()
        }
    }
}
