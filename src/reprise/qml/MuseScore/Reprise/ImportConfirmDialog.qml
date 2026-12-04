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
import QtQuick.Controls

import Muse.Ui
import Muse.UiComponents

import MuseScore.Reprise

//! NOTE: Reprise's 0.19.0 "Confirm the basics" post-import dialog. Opened by ImportPdfController::showImportConfirm AFTER
//! EVERY successful import (clean or not) -- it REPLACES the clean-import auto-close and the old "Import finished" notice.
//! Branded chrome (navy header with the Reprise mark + REPRISE wordmark + a GOLD accent band + gold success badge, over a
//! cream card). Editable COMMON/UNCOMMON/RARE tabs of the detected basics (Title/Composer/Subtitle/credits + time/key/tempo/
//! pickup), filled by ImportConfirmModel from the just-opened score; Save and Continue applies them + persists the record.
StyledDialogView {
    id: root

    objectName: "ImportConfirmDialog"

    //! Brand palette. Fixed LIGHT card independent of the app theme; the accent is GOLD.
    readonly property color brandNavy: "#23264A"
    readonly property color brandNavyDeep: "#191C38"
    readonly property color brandGold: "#C9A24B"
    readonly property color brandGoldLight: "#DCB95F"
    readonly property color brandCream: "#EFE7D6"
    readonly property color cardBody: "#FBF9F3"
    readonly property color cardFooter: "#F3EFE2"
    readonly property color cardStroke: "#E4DCC8"
    readonly property color inkStep: "#2A2E3F"
    readonly property color inkMuted: "#8A8370"
    //! Conditional skipped-pages banner tint + an inactive-tab pill fill.
    readonly property color bannerBg: "#FBF1DA"
    readonly property color bannerStroke: "#E4CE93"
    readonly property color tabInactive: "#E9E2D0"

    //! Set from the opening UriQuery param by the dev capture-confirm-dialog tool so a capture can render any tab click-free.
    //! The normal import flow opens with no param -> 0 (Basic Settings).
    property int initialTab: 0

    //! The active tab: 0 = Basic Settings, 1 = Uncommon Settings, 2 = Instrument Names. Seeded from initialTab; a pill click
    //! reassigns it (breaks the bind). Mirrored two-way with confirmModel.currentTab so the dev reprise.confirm-set-field tool
    //! can switch tabs on a LIVE dialog (model -> display via the Connections below) and confirm-get-state can read it
    //! (display -> model via onCurrentTabChanged).
    property int currentTab: root.initialTab

    onCurrentTabChanged: {
        if (confirmModel.currentTab !== root.currentTab) {
            confirmModel.currentTab = root.currentTab
        }
    }

    contentWidth: 520
    contentHeight: mainColumn.implicitHeight
    margins: 0

    //! 0.19.0 (inc 3, user decision): TRULY MODAL -- the import is not finished until the user resolves the dialog, so it blocks
    //! the main window (navigating away is not possible); the only exits are Save and Continue / Cancel / the header X / Escape.
    //! The import-busy guard (confirmActive) stays engaged too as a belt-and-suspenders safety net, but modality is the primary
    //! block now. A plain root.hide() close is safe here.
    modal: true
    frameless: true
    closeOnEscape: true

    //! REPRISE_TEST_MODE: open with NO focus activation -- WindowView::showView() (windowview.cpp) then sets
    //! Qt::WindowDoesNotAcceptFocus BEFORE the first show and skips its post-show forceActiveFocus(), so a headless --test
    //! instance never raises this dialog or steals the user's foreground. Default (activate as normal) outside test mode.
    //! REPRISE DIVERGENCE (src\reprise).
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    //! The view-model: reads the detected basics off the now-current, just-opened score on load(), and holds the user's EDITED
    //! values via two-way-bound properties. applyAndContinue()/cancel() release the modal guard + close (score-apply = inc 4).
    ImportConfirmModel {
        id: confirmModel
    }

    //! Drive the display tab from the model when a C++ caller (reprise.confirm-set-field) sets confirmModel.currentTab, so a
    //! tab switch on a LIVE dialog needs no synthetic pill click. The onCurrentTabChanged handler above pushes the reverse
    //! (pill clicks -> model), so the two stay in sync without a binding loop (each guards on inequality before assigning).
    Connections {
        target: confirmModel
        function onCurrentTabChanged() {
            if (root.currentTab !== confirmModel.currentTab) {
                root.currentTab = confirmModel.currentTab
            }
        }
    }

    Component.onCompleted: {
        //! REPRISE_TEST_MODE (headless MCP capture): render this top-level fork window FULLY TRANSPARENT (window opacity 0) so
        //! it NEVER appears on screen or flashes during a capture session, yet stays logically shown + exposed so the software-
        //! backend QQuickWindow grab (capture-confirm-dialog) still renders it. Opacity is set BEFORE the first show
        //! (WindowView::showView never touches it) -> zero visible frame; an offscreen move would be overwritten by showView's
        //! setGeometry, and setVisible(false) would fail the capture path's isVisible() && isExposed() wait. Mirrors the hidden
        //! main window (startupwindowmodel.cpp) for the window class that hook does not cover. REPRISE DIVERGENCE (src\reprise).
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            //! Frameless/per-pixel-alpha: window opacity is a no-op, so hide the content item outright (never paints a frame).
            //! The capture-confirm-dialog grab re-enables it for the grab only (importpdfcontroller.cpp).
            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }

        confirmModel.load()
        //! REPRISE 0.19.10: pick the pickup dropdown entry that matches the just-seeded pickupBeats (an exotic value -> "Other..."
        //! with the free-text pre-filled). Runs once per dialog open, after load() -> never stomps a live user selection.
        root.pickupNoteIndex = root.pickupIndexFor(confirmModel.pickupBeats)
        //! Seed the model's mirror from the (possibly initialTab-driven) display tab, so confirm-get-state reads the right
        //! tab even before any switch.
        confirmModel.currentTab = root.currentTab
    }

    //! Reused only for its Copy-to-clipboard helper on the skipped-pages banner (QtQuick has no clipboard binding).
    ImportErrorModel {
        id: copyModel
    }

    //! Headless-capture window-suppression flag (see reprisetestmode.h + the Component.onCompleted above).
    RepriseTestMode {
        id: repriseTest
    }

    //! REPRISE_TEST_MODE: pin this dialog's window off any physical screen for its whole life. WindowView::showView()
    //! (windowview.cpp doOpen) sets the centred geometry and shows the window on the SAME synchronous call stack, emitting
    //! opened() only AFTER the show -- so moving it offscreen in onOpened alone lands too late (a one-frame centre flash).
    //! Clamping on the window's OWN x/y change instead fires the instant showView's setGeometry moves it on-screen and yanks
    //! it straight back to -32000, so it is never left centred. The CONTENT stays visible (unlike the progress popup): this
    //! dialog MUST render for the software-backend grab (capture-confirm-dialog) and stay drivable (confirm-set-field /
    //! get-state / dismiss). Pinned for the process lifetime (test mode is constant). REPRISE DIVERGENCE (src\reprise).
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

    //! A4 (R2 real fix): the muse nav framework binds Tab to "next PANEL" (arrow keys move between controls WITHIN one panel),
    //! so putting every field in a SINGLE panel made Tab a no-op (it only re-highlighted the current field) and the global Tab
    //! shortcut consumed it before Qt KeyNavigation could fire. The muse-native fix is ONE panel PER field in the dialog's
    //! section, so Tab = next-panel advances field -> field (and Shift+Tab = prev-panel reverses). Hidden-tab fields' panels are
    //! disabled with their fields, so Tab cycles only the VISIBLE tab's fields. (Still needs a live Tab check -- not drivable
    //! headlessly.) Orders: Basic Settings 1-4, Uncommon Settings 10-14 (Instrument Names has no text fields).
    NavigationPanel { id: navTitle;      name: "ConfirmTitle";      section: root.navigationSection; order: 1;  direction: NavigationPanel.Both }
    NavigationPanel { id: navComposer;   name: "ConfirmComposer";   section: root.navigationSection; order: 2;  direction: NavigationPanel.Both }
    NavigationPanel { id: navTempoWord;  name: "ConfirmTempoWord";  section: root.navigationSection; order: 3;  direction: NavigationPanel.Both }
    NavigationPanel { id: navBpm;        name: "ConfirmBpm";        section: root.navigationSection; order: 4;  direction: NavigationPanel.Both }
    NavigationPanel { id: navSubtitle;   name: "ConfirmSubtitle";   section: root.navigationSection; order: 10; direction: NavigationPanel.Both }
    NavigationPanel { id: navArranger;   name: "ConfirmArranger";   section: root.navigationSection; order: 11; direction: NavigationPanel.Both }
    NavigationPanel { id: navLyricist;   name: "ConfirmLyricist";   section: root.navigationSection; order: 12; direction: NavigationPanel.Both }
    NavigationPanel { id: navTranslator; name: "ConfirmTranslator"; section: root.navigationSection; order: 13; direction: NavigationPanel.Both }
    NavigationPanel { id: navCopyright;  name: "ConfirmCopyright";  section: root.navigationSection; order: 14; direction: NavigationPanel.Both }

    //! Common time-signature choices for the picker, pre-set to the detected meter. If the detected value is not one of these,
    //! it is prepended so the picker always shows (and preserves) what Audiveris read.
    readonly property var timeSigModel: {
        var base = ["2/4", "3/4", "4/4", "2/2", "3/8", "6/8", "9/8", "12/8", "3/2", "5/4", "6/4", "7/8"]
        var det = confirmModel.timeSignature
        var out = []
        if (det && det.length > 0 && base.indexOf(det) === -1) {
            out.push({ "text": det, "value": det })
        }
        for (var i = 0; i < base.length; ++i) {
            out.push({ "text": base[i], "value": base[i] })
        }
        return out
    }

    //! Human key-signature label from the signed accidental count (the slider value): "None (C major)", "3 flats (E-flat major)",
    //! "2 sharps (D major)". The major tonic walks the circle of fifths; minor/relative is intentionally not asserted (the key
    //! alone does not determine mode), so only the major name is shown as a familiar anchor.
    function keyLabel(n) {
        var sharpMajors = ["C", "G", "D", "A", "E", "B", "F-sharp", "C-sharp"]
        var flatMajors = ["C", "F", "B-flat", "E-flat", "A-flat", "D-flat", "G-flat", "C-flat"]
        if (n === 0) {
            return qsTrc("reprise", "None (C major)")
        }
        if (n > 0) {
            var sName = sharpMajors[n]
            return (n === 1 ? qsTrc("reprise", "1 sharp") : qsTrc("reprise", "%1 sharps").arg(n)) + " (" + sName + " " + qsTrc("reprise", "major") + ")"
        }
        var f = -n
        var fName = flatMajors[f]
        return (f === 1 ? qsTrc("reprise", "1 flat") : qsTrc("reprise", "%1 flats").arg(f)) + " (" + fName + " " + qsTrc("reprise", "major") + ")"
    }

    //! Metronome note-value options (index MUST stay in sync with the model's tempoNoteIndex doc + the C++ metNoteSymForIndex /
    //! noteIndexIsDotted maps): name for the dropdown, the real IconCode note glyph for the live preview, and dotted flag.
    readonly property var noteOptions: [
        { name: qsTrc("reprise", "Quarter"),        icon: IconCode.NOTE_QUARTER, dotted: false },
        { name: qsTrc("reprise", "Dotted quarter"), icon: IconCode.NOTE_QUARTER, dotted: true },
        { name: qsTrc("reprise", "Eighth"),         icon: IconCode.NOTE_8TH,     dotted: false },
        { name: qsTrc("reprise", "Dotted eighth"),  icon: IconCode.NOTE_8TH,     dotted: true },
        { name: qsTrc("reprise", "Half"),           icon: IconCode.NOTE_HALF,    dotted: false },
        { name: qsTrc("reprise", "Dotted half"),    icon: IconCode.NOTE_HALF,    dotted: true }
    ]
    readonly property var noteModel: {
        var out = []
        for (var i = 0; i < noteOptions.length; ++i) {
            out.push({ "text": noteOptions[i].name, "value": i })
        }
        return out
    }
    //! The currently-selected note option (guarded against an out-of-range index).
    readonly property var curNote: noteOptions[Math.max(0, Math.min(confirmModel.tempoNoteIndex, noteOptions.length - 1))]

    //! REPRISE 0.19.10 pickup picker. Index-aligned with noteOptions (0..5): each note value maps to its duration as an N/D
    //! fraction written straight to confirmModel.pickupBeats (fed unchanged to parseTimeSigStr -> adjustToLen). A 7th dropdown
    //! entry "Other..." (index 6 = noteOptions.length) reveals the kept free-text field for exotic/compound pickups (e.g. 5/8).
    readonly property var pickupFractionTable: ["1/4", "3/8", "1/8", "3/16", "1/2", "3/4"]

    //! Pickup dropdown model: the 6 note values (same names as noteOptions) + a trailing "Other..." escape hatch.
    readonly property var pickupNoteModel: {
        var out = []
        for (var i = 0; i < noteOptions.length; ++i) {
            out.push({ "text": noteOptions[i].name, "value": i })
        }
        out.push({ "text": qsTrc("reprise", "Other…"), "value": noteOptions.length })
        return out
    }

    //! QML-ONLY selection state (NOT a model property): which pickup entry is shown. 0..5 drive pickupBeats + show the glyph;
    //! noteOptions.length (6, "Other...") reveals the free-text field and leaves pickupBeats for the user to edit.
    property int pickupNoteIndex: 0

    //! Parse an "N/D" (or plain) fraction string to a decimal; NaN if unparseable.
    function pickupParseFrac(s) {
        if (!s) {
            return NaN
        }
        var parts = String(s).split("/")
        if (parts.length === 2) {
            var n = parseFloat(parts[0])
            var d = parseFloat(parts[1])
            if (d !== 0 && !isNaN(n) && !isNaN(d)) {
                return n / d
            }
        }
        var v = parseFloat(s)
        return isNaN(v) ? NaN : v
    }

    //! Map a pickupBeats string to a dropdown index: the matching note value (0..5) by numeric equality (so "2/8" matches
    //! "1/4"), else noteOptions.length ("Other..."). Called at load from pickupBeats; never re-run over a live user choice.
    function pickupIndexFor(beats) {
        var target = root.pickupParseFrac(beats)
        if (!isNaN(target)) {
            for (var i = 0; i < pickupFractionTable.length; ++i) {
                if (Math.abs(root.pickupParseFrac(pickupFractionTable[i]) - target) < 1e-6) {
                    return i
                }
            }
        }
        return noteOptions.length
    }

    //! The skipped-pages banner lines, derived from the newline-joined report. Empty on a clean import (banner hidden).
    readonly property var skippedLines: confirmModel.skippedReport.length > 0 ? confirmModel.skippedReport.split("\n") : []

    Rectangle {
        id: container

        anchors.fill: parent

        radius: 6
        clip: true
        color: root.cardBody

        ColumnLayout {
            id: mainColumn

            width: parent.width
            spacing: 0

            // ===== Branded navy header =====
            Rectangle {
                id: header

                Layout.fillWidth: true
                Layout.preferredHeight: 60

                gradient: Gradient {
                    GradientStop { position: 0.0; color: "#2A2E54" }
                    GradientStop { position: 1.0; color: root.brandNavyDeep }
                }

                //! Title-bar drag handle (frameless window): declared first so it sits below the X in z-order.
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

                    onPositionChanged: function(mouse) {
                        if (!root.window) {
                            return
                        }

                        root.window.x += mouse.x - headerDrag.pressX
                        root.window.y += mouse.y - headerDrag.pressY
                    }
                }

                //! Gold accent band at the very bottom of the header.
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    height: 2
                    color: root.brandGold
                    opacity: 0.9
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

                        source: "resources/titlebar-mark.svg"
                        sourceSize.width: 104
                        sourceSize.height: 104
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }

                    ColumnLayout {
                        Layout.alignment: Qt.AlignVCenter
                        Layout.fillWidth: true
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
                            text: qsTrc("reprise", "Confirm import details")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    //! Gold circular success badge (a check), left of the X.
                    Rectangle {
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

                    // Header close X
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
                            onClicked: root.hide()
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

                //! LEAD: a calm prompt to glance over what was recognised.
                StyledTextLabel {
                    Layout.fillWidth: true
                    text: qsTrc("reprise", "Here's what Reprise read from your scan. Check these before you continue.")
                    color: root.inkStep
                    font: ui.theme.largeBodyFont
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                //! CONDITIONAL TOP BANNER: shown ONLY when pages were skipped (absorbs the old import-notice skipped-page report).
                //! Lists each "Page N: <reason>" line + a Copy button; hidden on a clean import.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: bannerColumn.implicitHeight + 20

                    visible: root.skippedLines.length > 0

                    radius: 4
                    color: root.bannerBg
                    border.width: 1
                    border.color: root.bannerStroke

                    Column {
                        id: bannerColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10
                        spacing: 6

                        RowLayout {
                            width: bannerColumn.width
                            spacing: 8

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: qsTrc("reprise", "Some pages were skipped, but the rest of your music was imported.")
                                color: root.inkStep
                                font.bold: true
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.Wrap
                            }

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

                                onClicked: copyModel.copyToClipboard(confirmModel.skippedReport)
                            }
                        }

                        Repeater {
                            model: root.skippedLines

                            StyledTextLabel {
                                width: bannerColumn.width
                                text: modelData
                                color: root.inkStep
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }

                //! 0.19.4 import edge-case notices: the three notices the old "Import finished" window used to show, re-surfaced
                //! here so they are not lost now the Confirm dialog replaces it. Each appears ONLY when its snapshot flag is set
                //! and reuses the skipped-pages banner's tint/stroke, stacking directly under it. A small model keeps their order:
                //! (1) multi-movement split warning, (2) notes-only "couldn't read the text", (3) generic-instrument best-guess nudge.
                //! Driven by the read-only multiMovement / textDropped / genericParts model flags (read from the import snapshot).
                Repeater {
                    model: [
                        { show: confirmModel.multiMovement, text: qsTrc("reprise", "Some pages in the middle could not be combined into one score yet, so only part of the music was imported. Importing each section separately is coming in a later version.") },
                        { show: confirmModel.textDropped, text: qsTrc("reprise", "The text and lyrics couldn't be read on this scan, so only the notes were imported.") },
                        { show: confirmModel.genericParts, text: qsTrc("reprise", "The instruments are a best guess - open the Layout panel (press F7) to correct any that look wrong.") }
                    ]

                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: noticeLabel.implicitHeight + 20

                        visible: modelData.show

                        radius: 4
                        color: root.bannerBg
                        border.width: 1
                        border.color: root.bannerStroke

                        StyledTextLabel {
                            id: noticeLabel

                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12

                            text: modelData.text
                            color: root.inkStep
                            font: ui.theme.bodyFont
                            horizontalAlignment: Text.AlignLeft
                            wrapMode: Text.Wrap
                        }
                    }
                }

                //! Tab strip: BASIC SETTINGS / UNCOMMON SETTINGS / INSTRUMENT NAMES pills. The active pill is navy-filled; the others are a muted cream chip.
                Row {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { label: qsTrc("reprise", "Basic Settings"), idx: 0 },
                            { label: qsTrc("reprise", "Uncommon Settings"), idx: 1 },
                            { label: qsTrc("reprise", "Instrument Names"), idx: 2 }
                        ]

                        Rectangle {
                            width: pillLabel.implicitWidth + 24
                            height: 28
                            radius: 4
                            color: root.currentTab === modelData.idx ? root.brandNavy : root.tabInactive

                            StyledTextLabel {
                                id: pillLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: root.currentTab === modelData.idx ? "#FFFFFF" : root.inkStep
                                font: ui.theme.bodyFont
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.currentTab = modelData.idx
                            }
                        }
                    }
                }

                //! The active tab's fields, grouped in a subtle card. Only the current tab's sub-column is visible; a Column
                //! positioner skips invisible children, so the card sizes to just the active tab.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: tabCardColumn.implicitHeight + 20

                    radius: 4
                    color: "#FFFFFF"
                    border.width: 1
                    border.color: root.cardStroke

                    Column {
                        id: tabCardColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10

                        //! BASIC SETTINGS: Title / Composer / time-sig picker / key slider / tempo / pickup (+ revealed beats).
                        //! All two-way bound to the model (edits write straight back; applied on Save and Continue).
                        Column {
                            width: tabCardColumn.width
                            spacing: 10
                            visible: root.currentTab === 0

                            ConfirmField {
                                id: titleField
                                width: parent.width
                                label: qsTrc("reprise", "Title")
                                value: confirmModel.title
                                onEdited: confirmModel.title = text
                                navigation.panel: navTitle
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: composerField
                                width: parent.width
                                label: qsTrc("reprise", "Composer")
                                value: confirmModel.composer
                                onEdited: confirmModel.composer = text
                                navigation.panel: navComposer
                                navigation.order: 0
                            }

                            //! Initial time signature: a picker pre-set to the detected meter (a no-op unless the user picks a
                            //! different value; the real re-bar is inc 4).
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Initial time signature")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                StyledDropdown {
                                    id: timeSigDropdown
                                    Layout.preferredWidth: 110
                                    Layout.alignment: Qt.AlignVCenter

                                    model: root.timeSigModel
                                    currentIndex: {
                                        var idx = indexOfValue(confirmModel.timeSignature)
                                        return idx >= 0 ? idx : 0
                                    }

                                    onActivated: function(index, value) {
                                        confirmModel.timeSignature = value
                                    }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! Initial key signature: a C-centred -7..+7 slider with a live human label.
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Initial key signature")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                StyledSlider {
                                    id: keySlider
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter

                                    from: -7
                                    to: 7
                                    stepSize: 1
                                    snapMode: Slider.SnapAlways
                                    value: confirmModel.keyAccidentals

                                    onMoved: confirmModel.keyAccidentals = Math.round(value)
                                }

                                StyledTextLabel {
                                    Layout.fillWidth: true
                                    Layout.alignment: Qt.AlignVCenter
                                    text: root.keyLabel(Math.round(keySlider.value))
                                    color: root.inkStep
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                    elide: Text.ElideRight
                                }
                            }

                            //! Initial tempo WORD (free text; e.g. "Moderato").
                            ConfirmField {
                                id: tempoWordField
                                width: parent.width
                                label: qsTrc("reprise", "Initial tempo")
                                value: confirmModel.tempo
                                onEdited: confirmModel.tempo = text
                                navigation.panel: navTempoWord
                                navigation.order: 0
                            }

                            //! Metronome: the selected note's REAL glyph + a note-value dropdown + a BPM field. BPM blank/0 = no
                            //! metronome applied (word-only is fine; metronome-only is fine).
                            RowLayout {
                                width: parent.width
                                spacing: 10

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Metronome")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                //! Live glyph of the selected note value (real music-icon-font glyph), with a dot for dotted values.
                                Row {
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 1

                                    StyledIconLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        iconCode: root.curNote.icon
                                        color: root.inkStep
                                        font.pixelSize: 22
                                    }

                                    StyledTextLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: root.curNote.dotted
                                        text: "."
                                        color: root.inkStep
                                        font.pixelSize: 22
                                        font.bold: true
                                    }
                                }

                                StyledDropdown {
                                    id: noteDropdown
                                    Layout.preferredWidth: 140
                                    Layout.alignment: Qt.AlignVCenter

                                    model: root.noteModel
                                    currentIndex: confirmModel.tempoNoteIndex

                                    onActivated: function(index, value) {
                                        confirmModel.tempoNoteIndex = value
                                    }
                                }

                                StyledTextLabel {
                                    Layout.alignment: Qt.AlignVCenter
                                    text: "="
                                    color: root.inkStep
                                    font: ui.theme.bodyFont
                                }

                                TextInputField {
                                    id: bpmField
                                    Layout.preferredWidth: 64
                                    Layout.alignment: Qt.AlignVCenter

                                    currentText: confirmModel.tempoBpm > 0 ? String(confirmModel.tempoBpm) : ""
                                    hint: qsTrc("reprise", "bpm")
                                    validator: IntInputValidator { top: 999; bottom: 0 }

                                    navigation.panel: navBpm
                                    navigation.order: 0

                                    onTextEdited: function(newTextValue) {
                                        confirmModel.tempoBpm = parseInt(newTextValue, 10) || 0
                                    }

                                    //! Fixed-light styling to match the cream card (same as ConfirmField).
                                    Binding { target: bpmField.background; property: "color"; value: "#FFFFFF" }
                                    Binding { target: bpmField.inputField; property: "color"; value: "#2A2E3F" }
                                    Binding { target: bpmField.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! Pickup toggle; reveals the beats field below when checked.
                            RowLayout {
                                width: parent.width
                                spacing: 12

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "First measure is a pickup")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                CheckBox {
                                    Layout.alignment: Qt.AlignVCenter
                                    checked: confirmModel.pickup
                                    onClicked: confirmModel.pickup = !confirmModel.pickup
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! REPRISE 0.19.10: pickup length as a note-GLYPH + note-value dropdown (the Metronome control's look,
                            //! WITHOUT a BPM box), plus an "Other..." entry that reveals the kept free-text field for exotic pickups.
                            RowLayout {
                                width: parent.width
                                spacing: 10
                                visible: confirmModel.pickup

                                StyledTextLabel {
                                    Layout.preferredWidth: 150
                                    Layout.alignment: Qt.AlignVCenter
                                    text: qsTrc("reprise", "Pickup length")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                }

                                //! Live glyph of the selected note value; hidden for "Other..." (a custom fraction has no single glyph).
                                Row {
                                    Layout.alignment: Qt.AlignVCenter
                                    spacing: 1
                                    visible: root.pickupNoteIndex < root.noteOptions.length

                                    StyledIconLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        iconCode: root.noteOptions[Math.max(0, Math.min(root.pickupNoteIndex, root.noteOptions.length - 1))].icon
                                        color: root.inkStep
                                        font.pixelSize: 22
                                    }

                                    StyledTextLabel {
                                        anchors.verticalCenter: parent.verticalCenter
                                        visible: root.noteOptions[Math.max(0, Math.min(root.pickupNoteIndex, root.noteOptions.length - 1))].dotted
                                        text: "."
                                        color: root.inkStep
                                        font.pixelSize: 22
                                        font.bold: true
                                    }
                                }

                                StyledDropdown {
                                    id: pickupNoteDropdown
                                    Layout.preferredWidth: 140
                                    Layout.alignment: Qt.AlignVCenter

                                    model: root.pickupNoteModel
                                    currentIndex: root.pickupNoteIndex

                                    onActivated: function(index, value) {
                                        root.pickupNoteIndex = value
                                        //! A real note value -> write its fraction to the model (feeds adjustToLen). "Other..." leaves
                                        //! pickupBeats untouched so the revealed free-text field keeps the current value to edit.
                                        if (value < root.pickupFractionTable.length) {
                                            confirmModel.pickupBeats = root.pickupFractionTable[value]
                                        }
                                    }
                                }

                                Item { Layout.fillWidth: true }
                            }

                            //! The kept free-text escape hatch, shown ONLY for the "Other..." entry; still two-way bound to
                            //! pickupBeats so an exotic/compound fraction (e.g. "5/8") round-trips to adjustToLen unchanged.
                            ConfirmField {
                                width: parent.width
                                visible: confirmModel.pickup && root.pickupNoteIndex === root.noteOptions.length
                                label: qsTrc("reprise", "Pickup length (N / D)")
                                value: confirmModel.pickupBeats
                                placeholder: "1/4"
                                onEdited: confirmModel.pickupBeats = text
                            }
                        }

                        //! UNCOMMON: Subtitle / Arranger / Lyricist (all editable, two-way).
                        Column {
                            width: tabCardColumn.width
                            spacing: 10
                            visible: root.currentTab === 1

                            //! B1: multi-line so a 2-line scanned subtitle shows + edits without flattening/dropping line 2.
                            MultiLineConfirmField {
                                id: subtitleField
                                width: parent.width
                                label: qsTrc("reprise", "Subtitle")
                                value: confirmModel.subtitle
                                onEdited: confirmModel.subtitle = text
                                navigation.panel: navSubtitle
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: arrangerField
                                width: parent.width
                                label: qsTrc("reprise", "Arranger")
                                value: confirmModel.arranger
                                onEdited: confirmModel.arranger = text
                                navigation.panel: navArranger
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: lyricistField
                                width: parent.width
                                label: qsTrc("reprise", "Lyricist")
                                value: confirmModel.lyricist
                                onEdited: confirmModel.lyricist = text
                                navigation.panel: navLyricist
                                navigation.order: 0
                            }

                            //! 0.19.3: Translator + Copyright moved here (directly under Lyricist) from the removed Rare tab, so
                            //! the Uncommon Settings tab now holds all five text credits. The Tab chain continues across them via
                            //! the per-field NavigationPanels (navTranslator/navCopyright orders 13/14, after Lyricist's 12).
                            ConfirmField {
                                id: translatorField
                                width: parent.width
                                label: qsTrc("reprise", "Translator")
                                value: confirmModel.translator
                                onEdited: confirmModel.translator = text
                                navigation.panel: navTranslator
                                navigation.order: 0
                            }

                            ConfirmField {
                                id: copyrightField
                                width: parent.width
                                label: qsTrc("reprise", "Copyright")
                                value: confirmModel.copyright
                                onEdited: confirmModel.copyright = text
                                navigation.panel: navCopyright
                                navigation.order: 0
                            }
                        }

                        //! INSTRUMENT NAMES (0.19.3): its own, LARGER tab space for the instruments stub (full instrument
                        //! editing lands later). No text fields, so no Tab chain here.
                        Column {
                            width: tabCardColumn.width
                            spacing: 10
                            visible: root.currentTab === 2

                            Item {
                                width: parent.width
                                implicitHeight: 220   //! deliberately taller than the field tabs -- a roomier space for instrument editing to come

                                StyledTextLabel {
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.top: parent.top
                                    topPadding: 6
                                    text: qsTrc("reprise", "Instruments are a best guess. Open the layout panel (F7) to correct. Full editing (here) coming soon.")
                                    color: root.inkMuted
                                    font: ui.theme.bodyFont
                                    horizontalAlignment: Text.AlignLeft
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }

            // ===== Footer (cream) =====
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: footerRow.implicitHeight + 28

                color: root.cardFooter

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

                    Item { Layout.fillWidth: true }

                    //! Cancel = NAVY (increment-1 stub: dismiss without applying).
                    FlatButton {
                        text: qsTrc("global", "Cancel")

                        normalColor: root.brandNavy
                        hoverHitColor: root.brandNavyDeep

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("global", "Cancel")
                                color: "#FFFFFF"
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: {
                            confirmModel.cancel()
                            root.hide()
                        }
                    }

                    //! Save and Continue = GOLD (the spec's primary action; apply is still a stub this increment, then close).
                    FlatButton {
                        text: qsTrc("reprise", "Save and Continue")

                        normalColor: root.brandGold
                        hoverHitColor: root.brandGoldLight

                        contentItem: Component {
                            StyledTextLabel {
                                text: qsTrc("reprise", "Save and Continue")
                                color: root.brandNavyDeep
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: {
                            confirmModel.applyAndContinue()
                            root.hide()
                        }
                    }
                }
            }
        }
    }
}
