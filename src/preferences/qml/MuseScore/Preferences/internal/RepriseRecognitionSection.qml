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

BaseSection {
    id: root

    title: qsTrc("preferences", "Recognition")

    navigation.direction: NavigationPanel.Both

    //! Tighten the heading->first-control gap (override BaseSection's 18px Column spacing app-side; no muse-base edit).
    //! ⚠ SAME VALUE in RepriseTextRecognitionSection + RepriseImportStylingSection.
    spacing: 12

    property string audiverisPath: ""
    property string audiverisDir: ""
    property string audiverisStatus: ""

    property int scanResolution: 300

    //! Slim sizing for the in-page Reprise-Prefs action buttons (here: Detect) -- a tighter height + horizontal padding
    //! than the muse FlatButton default (30px tall, 16px side margins) so the whole Reprise preferences page reads
    //! dense/consistent. Applied app-side only (muse FlatButton untouched). ⚠ SAME VALUES as RepriseTextRecognitionSection
    //! + RepriseImportStylingSection (24 / 10). (The FilePicker's own folder-chooser button is NOT slimmed -- muse's
    //! FilePicker exposes only buttonWidth, not height/margins, so it isn't overridable app-side; left muse-standard.)
    readonly property int tightButtonHeight: 24
    readonly property int tightButtonMargins: 10

    readonly property var executableFilter: [qsTrc("preferences", "Executable files") + " (*.exe)"]

    signal audiverisPathChangeRequested(string path)
    signal scanResolutionChangeRequested(int dpi)
    signal detectAudiverisRequested()

    //! Show a transient recognition status. A success ("Found: ...") message fades out after 2s; a
    //! "Not detected" message stays persistent. The detected path itself lives in the FilePicker, not here,
    //! so fading the status never clears the path. The row owns its own timer + animation.
    function showAudiverisStatus(text, isSuccess) {
        audiverisFadeTimer.stop()
        audiverisFadeAnimation.stop()
        root.audiverisStatus = text
        audiverisStatusLabel.opacity = Boolean(text) ? audiverisStatusLabel.baseOpacity : 0.0
        if (Boolean(text) && isSuccess) {
            audiverisFadeTimer.restart()
        }
    }

    //! Supported scan-resolution tiers (dpi). These mirror the Import-Scan dialog's Faster/Standard/Best tiers and the
    //! C++ snapToTier() set -- the recognition pipeline rasterizes PDFs at exactly these three resolutions (default 300).
    readonly property var scanResolutionOptions: [
        { text: qsTrc("preferences", "200 dpi"), value: 200 },
        { text: qsTrc("preferences", "300 dpi"), value: 300 },
        { text: qsTrc("preferences", "400 dpi"), value: 400 }
    ]

    //! Clamp a stored (possibly legacy / free-form) scan resolution to the nearest supported tier {200, 300, 400}, so a
    //! non-listed stored value displays as its closest dropdown entry rather than leaving the control blank. The stored
    //! preference key keeps its raw int value until the user explicitly picks a tier; this only affects what is shown.
    function snapScanResolution(value) {
        var best = root.scanResolutionOptions[0].value
        var bestDist = Math.abs(value - best)
        for (var i = 1; i < root.scanResolutionOptions.length; ++i) {
            var dist = Math.abs(value - root.scanResolutionOptions[i].value)
            if (dist < bestDist) {
                bestDist = dist
                best = root.scanResolutionOptions[i].value
            }
        }
        return best
    }

    //! Shared measuring helpers used to size the short value dropdown(s) on this page to their content rather than an
    //! arbitrary fixed width: the widest listed option (measured in the body font) plus the StyledDropdown chrome --
    //! its 12px left margin, 6px icon spacing, the chevron glyph, and 8px right margin (26px fixed). This mirrors how
    //! muse sizes its own compact preference controls, so the control is only as wide as its content needs.
    TextMetrics {
        id: optionMetrics
        font.family: ui.theme.bodyFont.family
        font.pixelSize: ui.theme.bodyFont.pixelSize
    }

    TextMetrics {
        id: chevronMetrics
        font.family: ui.theme.iconsFont.family
        font.pixelSize: ui.theme.iconsFont.pixelSize
        text: String.fromCharCode(IconCode.SMALL_ARROW_DOWN)
    }

    property int scanResolutionDropdownWidth: 0

    //! Width that fits the widest {text, value} option plus the fixed StyledDropdown chrome (26px + the chevron glyph).
    function dropdownContentWidth(options) {
        var textWidth = 0
        for (var i = 0; i < options.length; ++i) {
            optionMetrics.text = options[i].text
            textWidth = Math.max(textWidth, optionMetrics.advanceWidth)
        }
        return Math.ceil(textWidth) + Math.ceil(chevronMetrics.advanceWidth) + 26
    }

    //! The listed tiers are static, so the width is measured once the fonts are available.
    Component.onCompleted: {
        root.scanResolutionDropdownWidth = root.dropdownContentWidth(root.scanResolutionOptions)
    }

    Column {
        width: parent.width
        spacing: 6

        StyledTextLabel {
            text: qsTrc("preferences", "Audiveris program (Audiveris.exe)")
            horizontalAlignment: Text.AlignLeft
        }

        //! The text entry fills all free width (Layout.fillWidth) so it stretches to the right; the FilePicker's own
        //! folder-chooser button therefore sits at the right edge, and the Detect button follows it -- both pushed
        //! flush right. The gap between the (now-wider) text box and the folder button is the FilePicker's internal
        //! spacing (12 px), unchanged from before; the gap between the folder button and Detect is this row's spacing.
        RowLayout {
            width: parent.width
            spacing: root.columnSpacing

            FilePicker {
                id: audiverisPicker

                Layout.fillWidth: true
                Layout.minimumWidth: root.columnWidth
                Layout.alignment: Qt.AlignVCenter

                dialogTitle: qsTrc("preferences", "Choose the Audiveris program")
                filter: root.executableFilter
                dir: root.audiverisDir

                path: root.audiverisPath

                navigation: root.navigation
                navigationRowOrderStart: 0
                navigationColumnOrderStart: 0

                onPathEdited: function(newPath) {
                    root.audiverisPathChangeRequested(newPath)
                }
            }

            FlatButton {
                Layout.alignment: Qt.AlignVCenter
                Layout.preferredHeight: root.tightButtonHeight

                text: qsTrc("preferences", "Detect")
                //! Slim to match the other in-page Reprise-Prefs buttons (not the muse 30px default / 132px text floor).
                minWidth: 0
                margins: root.tightButtonMargins

                navigation.name: "DetectAudiverisButton"
                navigation.panel: root.navigation
                navigation.row: 0
                navigation.column: 2

                onClicked: {
                    root.detectAudiverisRequested()
                }
            }
        }

        StyledTextLabel {
            id: audiverisStatusLabel

            readonly property real baseOpacity: 0.6

            width: parent.width
            text: root.audiverisStatus
            //! An empty status is hidden; a Column excludes an invisible child from layout AND spacing,
            //! so the row collapses to zero height and everything below shifts up.
            visible: root.audiverisStatus !== ""
            opacity: baseOpacity
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap

            Timer {
                id: audiverisFadeTimer
                interval: 2000
                repeat: false
                onTriggered: audiverisFadeAnimation.start()
            }

            NumberAnimation {
                id: audiverisFadeAnimation
                target: audiverisStatusLabel
                property: "opacity"
                to: 0.0
                duration: 600

                //! Fade THEN collapse: only once the opacity fade completes naturally do we clear the text,
                //! which flips visible to false and collapses the row. onFinished fires only on natural
                //! completion, not on stop(), so a re-detect that interrupts the fade never clears spuriously.
                onFinished: root.showAudiverisStatus("", false)
            }
        }
    }

    //! Scan resolution: the label and its dropdown are left-grouped (the label sizes to its text and the dropdown sits
    //! right beside it), rather than pushing the control to a far-right column. The control is a dropdown of the three
    //! supported DPI tiers (default 300), not a free-form spinbox.
    Row {
        spacing: root.columnSpacing

        StyledTextLabel {
            anchors.verticalCenter: parent.verticalCenter

            text: qsTrc("preferences", "Scan resolution")
            horizontalAlignment: Text.AlignLeft
        }

        StyledDropdown {
            id: scanResolutionDropdown

            anchors.verticalCenter: parent.verticalCenter
            width: root.scanResolutionDropdownWidth
            //! Slim to match the in-page h:24 buttons (StyledDropdown default is 30px; height is an overridable root
            //! property on the muse component whose content fills it, so this needs no muse edit).
            height: root.tightButtonHeight

            model: root.scanResolutionOptions

            currentIndex: indexOfValue(root.snapScanResolution(root.scanResolution))

            navigation.name: "ScanResolutionControl"
            navigation.panel: root.navigation
            navigation.row: 2
            navigation.column: 0

            onActivated: function(index, value) {
                root.scanResolutionChangeRequested(value)
            }
        }
    }
}
