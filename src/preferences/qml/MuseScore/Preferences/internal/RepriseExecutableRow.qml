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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

//! One "program path" row of the Reprise Preferences page: a caption label, a FilePicker (text field + folder button), a slim
//! Detect button, and a status line whose success message fades out after 2s (a "not found" message stays). Same look/behaviour as
//! the Audiveris row in RepriseRecognitionSection; used for the four Notation Software rows so the status timer is not copied 4x.
Column {
    id: root

    property string label: ""
    property string path: ""
    property string dir: ""
    property string status: ""
    property string dialogTitle: ""
    property var filter: []

    //! The owning section's NavigationPanel, and this row's index within it (FilePicker = col 0/1, Detect = col 2).
    property NavigationPanel navigationPanel: null
    property int navigationRow: 0

    //! Slim Detect button sizing -- SAME VALUES as the Reprise sections (24 / 10).
    property int tightButtonHeight: 24
    property int tightButtonMargins: 10

    //! Width the text entry never shrinks below (the section's columnWidth).
    property int minimumPickerWidth: 208
    property int rowSpacing: 12

    signal pathChangeRequested(string path)
    signal detectRequested()

    width: parent ? parent.width : implicitWidth
    spacing: 6

    //! Show a transient status. A success ("Found: ...") message fades out after 2s; a "not found" message stays persistent. The
    //! detected path itself lives in the FilePicker, not here, so fading the status never clears the path.
    function showStatus(text, isSuccess) {
        fadeTimer.stop()
        fadeAnimation.stop()
        root.status = text
        statusLabel.opacity = Boolean(text) ? statusLabel.baseOpacity : 0.0
        if (Boolean(text) && isSuccess) {
            fadeTimer.restart()
        }
    }

    StyledTextLabel {
        text: root.label
        horizontalAlignment: Text.AlignLeft
    }

    RowLayout {
        width: parent.width
        spacing: root.rowSpacing

        FilePicker {
            Layout.fillWidth: true
            Layout.minimumWidth: root.minimumPickerWidth
            Layout.alignment: Qt.AlignVCenter

            dialogTitle: root.dialogTitle
            filter: root.filter
            dir: root.dir

            path: root.path

            navigation: root.navigationPanel
            navigationRowOrderStart: root.navigationRow
            navigationColumnOrderStart: 0

            onPathEdited: function(newPath) {
                root.pathChangeRequested(newPath)
            }
        }

        FlatButton {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: root.tightButtonHeight

            text: qsTrc("preferences", "Detect")
            minWidth: 0
            margins: root.tightButtonMargins

            navigation.name: "Detect" + root.label + "Button"
            navigation.panel: root.navigationPanel
            navigation.row: root.navigationRow
            navigation.column: 2

            onClicked: {
                root.detectRequested()
            }
        }
    }

    StyledTextLabel {
        id: statusLabel

        readonly property real baseOpacity: 0.6

        width: parent.width
        text: root.status
        //! An empty status is hidden; a Column excludes an invisible child from layout AND spacing, so the row collapses.
        visible: root.status !== ""
        opacity: baseOpacity
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap

        Timer {
            id: fadeTimer
            interval: 2000
            repeat: false
            onTriggered: fadeAnimation.start()
        }

        NumberAnimation {
            id: fadeAnimation
            target: statusLabel
            property: "opacity"
            to: 0.0
            duration: 600

            //! Fade THEN collapse (onFinished fires only on natural completion, not on stop()).
            onFinished: root.showStatus("", false)
        }
    }
}
