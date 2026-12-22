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

import MuseScore.Reprise

//! NOTE: Reprise's recognition PROGRESS popup. Shown after the intake dialog's OK; drives the async Audiveris run
//! via ImportProgressModel. Branded navy header (Reprise mark + REPRISE wordmark + title + X), a gold progress bar,
//! a gold success check on the Done state, and an error state that keeps the window up with Audiveris' output tail.
StyledDialogView {
    id: root

    //! Set from the opening UriQuery params (see ImportPdfController::importPdf).
    property string pdfPath: ""
    property string pages: "all"
    property int dpi: 300

    //! Recognition options collected by the intake dialog's "Options" panel (defaults mirror Audiveris's own, so the
    //! default run passes no text constants). Forwarded verbatim to the runner via ImportProgressModel.load().
    property bool recognizeText: true
    property string language: "eng"
    property bool chordSymbols: false
    property bool lyricsAboveStaff: false

    objectName: "ImportProgressDialog"

    //! Brand palette (from the Reprise mark SVG). The popup is a fixed LIGHT card (cream body/footer under the navy
    //! header), independent of the app theme, so its text/track colours are hard-set rather than theme-bound.
    readonly property color brandNavy: "#23264A"
    readonly property color brandNavyDeep: "#191C38"
    readonly property color brandGold: "#C9A24B"
    readonly property color brandGoldLight: "#DCB95F"
    readonly property color brandGoldDark: "#B0862C"
    readonly property color brandCream: "#EFE7D6"          // header "REPRISE" wordmark
    readonly property color cardBody: "#FBF9F3"            // cream body
    readonly property color cardFooter: "#F3EFE2"          // cream footer
    readonly property color cardStroke: "#E4DCC8"          // hairlines / log border on the cream card
    readonly property color inkStep: "#2A2E3F"             // dark body/step text
    readonly property color inkSub: "#8A8D96"              // gray sub-line
    readonly property color inkCaption: "#5A5E6B"          // progress caption row
    readonly property color inkCheck: "#3C4049"            // checkbox label
    readonly property color trackTan: "#E8DFC9"            // progress-bar track

    contentWidth: 468
    contentHeight: mainColumn.implicitHeight

    //! 0.21.10/0.21.14/0.21.17 FLOATING-SURFACE CHROME: a ~4px transparent gutter so the shared RepriseDialogSurface's drop shadow
    //! has room to draw around the card (the window grows by 2*margins each dimension). The base contentBackground is neutralized to
    //! transparent below so the gutter is actually see-through; the base shadow stays clipped (see RepriseDialogSurface). 0.21.17
    //! #2 TIGHTENED the gutter 6 -> 4 to match the now-lightened directional shared shadow (blur 1.3 / offset.y 2, reaches ~3px below).
    margins: 4

    //! Neutralize the muse base dialog background so ONLY the RepriseDialogSurface card paints -- transparent fill + no border,
    //! leaving the margins gutter see-through for the shadow. (muse StyledDialogView exposes `background` as contentBackground.)
    Binding { target: root.background; property: "color"; value: "transparent" }
    Binding { target: root.background; property: "border.width"; value: 0 }

    //! MODELESS (0.12.13): recognition can take MINUTES, so the popup must NOT block the main window -- the user can keep
    //! working in / move / minimize Reprise while Audiveris runs. It is deliberately NOT globally topmost: the base
    //! DialogView already makes it a window OWNED by (transient-parented to) the Reprise main window, so it floats above
    //! the MAIN WINDOW ONLY -- it follows normal z-order (goes behind when the user switches to another app) and minimizes
    //! / restores together with Reprise. Re-centre on every open with NO position memory is inherent: each open is a fresh
    //! instance that DialogView::updateGeometry() centres over the main window, and nothing persists the dragged geometry.
    modal: false
    frameless: true
    //! A run is only ended by Cancel / Close / the header X -- never by a stray Escape that would orphan Audiveris.
    closeOnEscape: false

    //! REPRISE_TEST_MODE: open with NO focus activation -- WindowView::showView() (windowview.cpp) then sets
    //! Qt::WindowDoesNotAcceptFocus BEFORE the first show and skips its post-show forceActiveFocus(), so a headless --test
    //! instance never raises this popup or steals the user's foreground. Default (activate as normal) outside test mode.
    //! REPRISE DIVERGENCE (src\reprise).
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    ImportProgressModel {
        id: progressModel

        onCloseRequested: {
            root.hide()
        }
    }

    //! FIX 2: clipboard helper for the "Details" recognition-log Copy (QtQuick has no clipboard binding, so copying the
    //! whole log must go through C++). Reuses ImportErrorModel::copyToClipboard -- the SAME helper the error window uses --
    //! so the progress view-model needs no clipboard plumbing of its own.
    ImportErrorModel {
        id: clipboard
    }

    //! Headless-capture window-suppression flag (see reprisetestmode.h + the Component.onCompleted below).
    RepriseTestMode {
        id: repriseTest
    }

    //! REPRISE_TEST_MODE: pin this popup's window off any physical screen for its whole life. WindowView::showView()
    //! (windowview.cpp doOpen) sets the centred geometry and shows the window on the SAME synchronous call stack, emitting
    //! opened() only AFTER the show -- so moving it offscreen in onOpened alone lands too late (a one-frame centre flash,
    //! which was the bug). Clamping on the window's OWN x/y change instead fires the instant showView's setGeometry moves it
    //! on-screen and yanks it straight back to -32000, so it is never left centred. (Content is also hidden outright in
    //! Component.onCompleted -- this popup is never captured -- so not even that instant paints anything.) Pinned for the
    //! process lifetime (test mode is constant). REPRISE DIVERGENCE (src\reprise).
    Connections {
        target: root.window
        enabled: repriseTest.active
        function onXChanged() {
            if (root.window.x !== -32000) {
                root.window.x = -32000
            }
        }
        function onYChanged() {
            if (root.window.y !== -32000) {
                root.window.y = -32000
            }
        }
    }

    Component.onCompleted: {
        //! REPRISE_TEST_MODE (headless MCP capture / --test): this popup must put NOTHING on the user's screen, yet it still
        //! hosts ImportProgressModel -- the SOLE driver of the whole recognition + import (ImportProgressModel::load below) --
        //! so the window can be neither skipped nor setVisible(false)'d (isOpened()==isVisible(), which the close/settle path
        //! relies on). Instead: hide the content item outright so not a single frame is ever painted (this popup has no capture
        //! tool, so blank is fine), and park the window off-screen (the x/y clamp above keeps it there). Opacity 0 is kept as a
        //! harmless belt. Mirrors the hidden main window (startupwindowmodel.cpp). REPRISE DIVERGENCE (src\reprise).
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }

        //! Hand the view-model this popup's own window, so the app-lifetime controller can close + settle it safely on
        //! the success auto-close path (avoids a bare root.hide() racing the project-open churn -> onClose double-call).
        progressModel.registerPopupWindow(root.window)

        progressModel.load(root.pdfPath, root.pages, root.dpi,
                           root.recognizeText, root.language, root.chordSymbols, root.lyricsAboveStaff)
    }

    //! Header X: during a run it cancels (kills Audiveris, aborts import); otherwise it just closes.
    function headerClose() {
        if (progressModel.status === "running") {
            progressModel.cancel()
        } else {
            root.hide()
        }
    }

    RepriseDialogSurface {
        id: container

        anchors.fill: parent

        cardColor: root.cardBody
        strokeColor: root.cardStroke

        ColumnLayout {
            id: mainColumn

            width: parent.width
            spacing: 0

            // ===== Branded navy header =====
            Rectangle {
                id: header

                Layout.fillWidth: true
                Layout.preferredHeight: 60

                //! Subtle navy gradient (lighter top -> deeper bottom) for a little depth.
                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2A2E54" }
                    GradientStop { position: 1.0; color: root.brandNavyDeep }
                }

                //! TITLE-BAR DRAG (0.12.13): the dark header strip is the ONLY drag handle. This fills the header but is
                //! declared FIRST, so it sits at the bottom of the header's z-order -- the close/cancel X (its own MouseArea,
                //! declared later in the RowLayout) stays clickable, and a press on the logo / wordmark / empty header (none
                //! of which has a MouseArea) falls through to here and moves the frameless top-level window. All body controls
                //! (Details / log / checkbox / Cancel / Close) live OUTSIDE the header, so they can never be dragged.
                //! onPositionChanged fires only while a button is held (hoverEnabled stays false), so a hover never moves it.
                MouseArea {
                    id: headerDrag

                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton

                    property int pressX: 0
                    property int pressY: 0

                    onPressed: function(mouse) {
                        headerDrag.pressX = mouse.x
                        headerDrag.pressY = mouse.y
                    }

                    //! Manual move (delta from the press point): the window is frameless, so there is no OS title bar to grab.
                    //! The MouseArea moves with the window, so the next event's mouse.x/y is re-measured in the moved frame --
                    //! the standard frameless-window drag idiom.
                    onPositionChanged: function(mouse) {
                        if (!root.window) {
                            return
                        }

                        root.window.x += mouse.x - headerDrag.pressX
                        root.window.y += mouse.y - headerDrag.pressY
                    }
                }

                //! Subtle deeper band at the very bottom of the header for a little depth.
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.brandGold
                    opacity: 0.85
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    spacing: 12

                    Image {
                        Layout.preferredWidth: 52
                        Layout.preferredHeight: 52
                        Layout.alignment: Qt.AlignVCenter

                        //! The full cream-R + gold-blade + two-notes mark, sized to match the approved mockup's
                        //! 52px header slot. sourceSize is rasterised at 2x so the SVG stays crisp when scaled down.
                        source: "resources/titlebar-mark.svg"
                        sourceSize.width: 104
                        sourceSize.height: 104
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 1

                        StyledTextLabel {
                            text: "REPRISE"
                            color: root.brandGold
                            font.family: "Georgia"
                            font.pixelSize: 13
                            font.bold: true
                            font.letterSpacing: 2.5
                            horizontalAlignment: Text.AlignLeft
                        }

                        StyledTextLabel {
                            text: qsTrc("reprise", "Recognizing sheet music")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    //! 0.22.3 slack-eating spacer: pushes the badge + close-X group to the header's right edge. A plain Item
                    //! honors Layout.fillWidth reliably where the nested title ColumnLayout (with Layout.alignment) did NOT --
                    //! the same fix already proven in FeedbackDialog's header and in the footer rows. (Removed the title
                    //! ColumnLayout's own Layout.fillWidth above, which was silently ignored, in favour of this explicit spacer.)
                    Item { Layout.fillWidth: true }

                    //! Gold circular success badge, shown immediately left of the X once recognition has finished.
                    Rectangle {
                        id: doneBadge

                        visible: progressModel.status === "done"

                        Layout.preferredWidth: 26
                        Layout.preferredHeight: 26
                        Layout.alignment: Qt.AlignVCenter

                        radius: width / 2
                        color: root.brandGold

                        StyledIconLabel {
                            anchors.centerIn: parent
                            iconCode: IconCode.TICK_RIGHT_ANGLE
                            color: root.brandNavyDeep
                            font.pixelSize: 14
                        }
                    }

                    // Header close / cancel X
                    Rectangle {
                        id: closeButton

                        Layout.preferredWidth: 32
                        Layout.preferredHeight: 32
                        Layout.alignment: Qt.AlignVCenter

                        radius: 4
                        color: closeMouse.containsMouse ? Qt.rgba(1, 1, 1, 0.14) : "transparent"

                        StyledIconLabel {
                            anchors.centerIn: parent
                            iconCode: IconCode.CLOSE_X_ROUNDED
                            color: root.brandCream
                            font.pixelSize: 16
                        }

                        MouseArea {
                            id: closeMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.headerClose()
                        }
                    }
                }
            }

            // ===== Body (cream) =====
            ColumnLayout {
                Layout.fillWidth: true
                Layout.leftMargin: 20
                Layout.rightMargin: 20
                Layout.topMargin: 16
                Layout.bottomMargin: 14
                spacing: 12

                //! Gray sub-line: "<filename>  ·  pages 1-3  ·  300 dpi", with gold middot separators.
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 7

                    StyledTextLabel {
                        text: progressModel.title
                        color: root.inkSub
                        horizontalAlignment: Text.AlignLeft
                        elide: Text.ElideMiddle
                        Layout.maximumWidth: 280
                        visible: progressModel.title.length > 0
                    }

                    StyledTextLabel {
                        text: "·"
                        color: root.brandGold
                        font.bold: true
                        visible: progressModel.title.length > 0
                    }

                    StyledTextLabel {
                        text: progressModel.pagesLabel
                        color: root.inkSub
                        horizontalAlignment: Text.AlignLeft
                    }

                    StyledTextLabel {
                        text: "·"
                        color: root.brandGold
                        font.bold: true
                    }

                    StyledTextLabel {
                        text: progressModel.dpi + " " + qsTrc("reprise", "dpi")
                        color: root.inkSub
                        horizontalAlignment: Text.AlignLeft
                    }

                    Item { Layout.fillWidth: true }
                }

                //! Step line (large, dark): running stage / Done-with-counts. Failure is no longer shown here -- it is
                //! routed to the dedicated "Recognition failed" window (ImportErrorDialog), so this popup is never an
                //! error view.
                StyledTextLabel {
                    Layout.fillWidth: true
                    text: progressModel.stageText
                    color: root.inkStep
                    font: ui.theme.largeBodyBoldFont
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                //! ===== Recovery banner (FIX 1) =====
                //! Shown only when AudiverisRunner hit the #711 edge-probe crash and is re-running on a padded copy (a full
                //! SECOND recognition pass). A distinct gold-tinted band -- separate from the dark "Analyzing page..." step
                //! line above -- so the progress bar restarting reads as a recovery step, not a silent duplicate run. Set
                //! once by the model (onRunnerRetrying) and persists for the rest of the run.
                Rectangle {
                    id: retryBanner

                    Layout.fillWidth: true
                    Layout.preferredHeight: retryBannerLabel.implicitHeight + 16

                    visible: progressModel.retryNotice.length > 0

                    radius: 4
                    color: "#FBF3DE"
                    border.width: 1
                    border.color: root.brandGold

                    //! Gold left accent bar.
                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 3
                        radius: parent.radius
                        color: root.brandGold
                    }

                    StyledTextLabel {
                        id: retryBannerLabel

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 10

                        text: progressModel.retryNotice
                        color: root.brandGoldDark
                        font.bold: true
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                    }
                }

                // ===== Gold progress bar + caption =====
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    Rectangle {
                        id: track

                        Layout.fillWidth: true
                        Layout.preferredHeight: 8

                        radius: height / 2
                        clip: true
                        color: root.trackTan

                        // Determinate gold-gradient fill
                        Rectangle {
                            id: fill
                            anchors.left: parent.left
                            anchors.top: parent.top
                            anchors.bottom: parent.bottom
                            radius: parent.radius
                            visible: !progressModel.indeterminate
                            width: parent.width * Math.max(0, Math.min(100, progressModel.percent)) / 100

                            gradient: Gradient {
                                orientation: Gradient.Horizontal
                                GradientStop { position: 0.0; color: root.brandGoldLight }
                                GradientStop { position: 1.0; color: root.brandGoldDark }
                            }

                            Behavior on width {
                                NumberAnimation { duration: 240; easing.type: Easing.OutCubic }
                            }
                        }

                        // Indeterminate sweeping segment
                        Rectangle {
                            id: sweep
                            height: parent.height
                            radius: parent.radius
                            color: root.brandGold
                            visible: progressModel.indeterminate
                            width: parent.width * 0.35

                            SequentialAnimation on x {
                                running: track.visible && progressModel.indeterminate
                                loops: Animation.Infinite
                                NumberAnimation { from: -sweep.width; to: track.width; duration: 1100; easing.type: Easing.InOutQuad }
                            }
                        }
                    }

                    //! Caption row: "Page X of N" (left) + "<pct>%" (right).
                    RowLayout {
                        Layout.fillWidth: true

                        StyledTextLabel {
                            text: progressModel.progressCaption
                            color: root.inkCaption
                            horizontalAlignment: Text.AlignLeft
                            visible: progressModel.progressCaption.length > 0
                        }

                        Item { Layout.fillWidth: true }

                        StyledTextLabel {
                            text: progressModel.percent >= 0 ? (progressModel.percent + "%") : ""
                            color: root.inkCaption
                            horizontalAlignment: Text.AlignRight
                            visible: progressModel.percent >= 0
                        }
                    }
                }

                // ===== "Details" expander -> the streamed recognition log =====
                ColumnLayout {
                    id: detailsBlock

                    Layout.fillWidth: true
                    Layout.topMargin: 2
                    spacing: 8

                    property bool expanded: false

                    RowLayout {
                        id: detailsRow

                        Layout.fillWidth: true
                        spacing: 6

                        StyledIconLabel {
                            id: detailsDiscIcon

                            iconCode: IconCode.SMALL_ARROW_DOWN
                            //! Points right when collapsed, down when expanded; the rotation animates for a smooth
                            //! disclosure. Matches the intake "Options" chevron (ImportPdfOptionsDialog.qml).
                            rotation: detailsBlock.expanded ? 0 : -90
                            color: root.brandGold
                            font.pixelSize: 12

                            Behavior on rotation {
                                NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
                            }
                        }

                        StyledTextLabel {
                            text: qsTrc("reprise", "Details")
                            color: root.brandGold
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }

                        Item { Layout.fillWidth: true }

                        MouseArea {
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: detailsBlock.expanded = !detailsBlock.expanded
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 130

                        visible: detailsBlock.expanded

                        radius: 4
                        color: "#FFFFFF"
                        border.width: 1
                        border.color: root.cardStroke

                        //! FIX 2: themed scrollbars + a read-only SELECTABLE log, mirroring ImportErrorDialog's log tail so
                        //! the progress window reaches parity with the error window (drag-select, Ctrl+A select-all, Ctrl+C
                        //! copy; Ctrl+C with no selection copies the whole log).
                        StyledFlickable {
                            id: logFlick

                            anchors.fill: parent
                            anchors.margins: 8
                            contentWidth: width
                            contentHeight: logLabel.implicitHeight

                            //! Keep the newest streamed output in view, but never yank the view while the user is selecting.
                            onContentHeightChanged: {
                                if (!logLabel.selectionActive) {
                                    contentY = Math.max(0, contentHeight - height)
                                }
                            }

                            //! Read-only but SELECTABLE (mouse AND keyboard). Same pattern as ImportErrorDialog's tailLabel.
                            TextEdit {
                                id: logLabel
                                width: parent.width
                                text: progressModel.logText
                                color: root.inkStep
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: TextEdit.Wrap
                                readOnly: true
                                selectByMouse: true
                                selectByKeyboard: true
                                activeFocusOnPress: true
                                persistentSelection: true
                                selectionColor: root.brandGold
                                opacity: 0.85

                                readonly property bool selectionActive: selectionStart !== selectionEnd

                                Keys.onPressed: function(event) {
                                    if (event.modifiers & Qt.ControlModifier) {
                                        if (event.key === Qt.Key_A) {
                                            logLabel.selectAll()
                                            event.accepted = true
                                        } else if (event.key === Qt.Key_C) {
                                            if (logLabel.selectionStart === logLabel.selectionEnd) {
                                                clipboard.copyToClipboard(progressModel.logText)
                                            } else {
                                                logLabel.copy()
                                            }
                                            event.accepted = true
                                        }
                                    }
                                }
                            }
                        }
                    }

                    //! FIX 2: a Copy affordance that copies the WHOLE recognition log (parity with the error window's Copy).
                    Row {
                        Layout.fillWidth: true

                        visible: detailsBlock.expanded

                        FlatButton {
                            text: qsTrc("global", "Copy")

                            normalColor: root.brandGold
                            hoverHitColor: root.brandGoldLight

                            contentItem: Component {
                                StyledTextLabel {
                                    text: qsTrc("global", "Copy")
                                    color: root.brandNavyDeep
                                    font: ui.theme.bodyFont
                                }
                            }

                            onClicked: clipboard.copyToClipboard(progressModel.logText)
                        }
                    }
                }

            }

            // ===== Footer (cream) =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: footerRow.implicitHeight + 28

                color: root.cardFooter

                //! Hairline separating the footer from the body.
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    height: 1
                    color: root.cardStroke
                }

                RowLayout {
                    id: footerRow

                    anchors.fill: parent
                    anchors.leftMargin: 20
                    anchors.rightMargin: 20
                    anchors.topMargin: 14
                    anchors.bottomMargin: 14
                    spacing: 12

                    //! 0.19.0: the old "Close this window after importing" checkbox was removed -- the Confirm-the-basics dialog
                    //! now always takes over on a successful import and dismisses this popup itself, so the toggle was moot. This
                    //! flexible spacer keeps the Cancel/Close buttons right-aligned in the footer.
                    Item {
                        Layout.fillWidth: true
                    }

                    //! Cancel = GOLD (while running).
                    FlatButton {
                        text: qsTrc("global", "Cancel")
                        visible: progressModel.status === "running"

                        normalColor: root.brandGold
                        hoverHitColor: root.brandGoldLight

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("global", "Cancel")
                                color: root.brandNavyDeep
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: progressModel.cancel()
                    }

                    //! Close = NAVY (when finished / error).
                    FlatButton {
                        text: qsTrc("global", "Close")
                        visible: progressModel.status !== "running"

                        normalColor: root.brandNavy
                        hoverHitColor: root.brandNavyDeep

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("global", "Close")
                                color: "#FFFFFF"
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: root.hide()
                    }
                }
            }
        }
    }
}
