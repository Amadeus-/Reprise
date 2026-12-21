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

//! NOTE: Reprise's "Feedback" dialog. Opened from Help ▸ "Report a bug" / "Send feedback" by
//! FeedbackController, which passes a `mode` query param (bug / suggestion) that presets the Bug/Suggestion toggle. One dialog
//! for both: a subject + description, with bug mode adding a severity dropdown, a "Steps to reproduce" field, and a notice that
//! the recent log is attached. Attachments (images/PDFs, capped in the model) ride along. Send posts through the globally-
//! exported IFeedbackSubmitService; success shows the tracker reference. 0.20.1 (Phase 2): an offline/transient failure is SAVED
//! to the IFeedbackQueueService offline queue and shown as "Saved -- will send when you're back online." (success-style); only a
//! permanent server rejection shows the inline error and keeps the form (the "Saved"/error state is driven entirely through
//! FeedbackModel's result properties -- no offline-specific QML here). Branded chrome + REPRISE_TEST_MODE window suppression
//! mirror ImportConfirmDialog.
StyledDialogView {
    id: root

    objectName: "FeedbackDialog"

    //! Brand palette (fixed LIGHT card independent of the app theme; the accent is GOLD). Mirrors ImportConfirmDialog.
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
    readonly property color noticeBg: "#FBF1DA"
    readonly property color noticeStroke: "#E4CE93"
    readonly property color tabInactive: "#E9E2D0"
    readonly property color errorInk: "#9A3B2E"
    readonly property color successInk: "#2F6B3A"

    //! Set from the opening UriQuery `mode` param by FeedbackController ("bug" or "suggestion"); the normal default is bug.
    property string mode: "bug"

    contentWidth: 540

    //! 0.21.10/0.21.13/0.21.14/0.21.16 FLOATING-SURFACE CHROME: a transparent gutter for the shared RepriseDialogSurface's drop
    //! shadow (the window grows by 2*margins each dimension); the base background is neutralized below so the gutter is see-through.
    //! 0.21.17 #2 TIGHTENED the gutter 6 -> 4 to match the now-lightened directional shadow (blur 1.3 / offset.y 2) so the window
    //! no longer carries the old heavier-shadow empty border.
    margins: 4

    Binding { target: root.background; property: "color"; value: "transparent" }
    Binding { target: root.background; property: "border.width"; value: 0 }

    //! 0.21.10/0.21.13 HEIGHT CLAMP + INTERNAL SCROLL (now POSITION-AWARE). The fields column can overflow a short display (bug
    //! mode adds Severity + Steps + the log notice + attachments), and the 0.21.10 clamp fit the DISPLAY height but ignored WHERE
    //! the window sits -- a low window could push the Send/Cancel footer off the bottom. 0.21.13 makes the cap POSITION-AWARE: the
    //! effective max = (work-area bottom - window top - a gap), recomputed on open and when the Bug/Suggestion toggle changes the
    //! content height (reclampToScreen); the StyledFlickable scrolls any overflow with the header + footer pinned. If the window
    //! sits too low for even a minimum height, it is NUDGED UP so the footer lands on-screen. In --test the window is parked
    //! offscreen so reclampToScreen BAILS (display-height-only cap, never repositions). Mirrors ImportConfirmDialog. REPRISE DIVERGENCE.
    readonly property real kHeaderHeight: 60
    readonly property real kFooterHeight: footerRow.implicitHeight + 28
    readonly property real kBodyPadding: 30   // 16 top + 14 bottom (matches the former body column margins)
    readonly property real bodyContentHeight: bodyColumn.implicitHeight + root.kBodyPadding
    readonly property real naturalContentHeight: root.kHeaderHeight + root.bodyContentHeight + root.kFooterHeight

    //! The minimum the dialog may shrink to before it must scroll, and the gap kept clear of the work-area edges.
    readonly property real kMinContentHeight: 360
    readonly property real kScreenGap: 24

    //! Imperative clamp result (NOT a live binding on window.y, to avoid a resize<->reposition loop): reclampToScreen() writes it
    //! on open + when the Bug/Suggestion toggle changes the height. Initial value = the display-height-only cap so a short form
    //! centres normally pre-open.
    property real effectiveMaxContent: Math.max(root.kMinContentHeight, Screen.desktopAvailableHeight - 2 * root.margins - 40)
    contentHeight: Math.min(root.naturalContentHeight, root.effectiveMaxContent)

    //! Re-entrancy guard: the nudge writes window.y, which emits yChanged -- this keeps a stray re-entry from recomputing mid-flight.
    property bool _reclamping: false

    //! Position-aware height clamp + low-window nudge. Gated to the real (shown) window: in --test the window is pinned offscreen,
    //! so keep the display-height-only cap and NEVER move it (the x/y pin below owns the position). Called from onOpened (after
    //! WindowView::showView has centred the window, so window.y is real) and when feedbackModel.isBug toggles (the form height changes).
    function reclampToScreen() {
        if (root._reclamping) {
            return
        }

        if (repriseTest.active || !root.window) {
            root.effectiveMaxContent = Math.max(root.kMinContentHeight, Screen.desktopAvailableHeight - 2 * root.margins - 40)
            return
        }

        root._reclamping = true

        var gutter = 2 * root.margins
        var workTop = Screen.virtualY
        var workBottom = Screen.virtualY + Screen.desktopAvailableHeight

        //! Tallest a window may be on this screen's work area, and the content that fits inside it.
        var maxWindowH = (workBottom - workTop) - 2 * root.kScreenGap
        var maxContentByScreen = Math.max(root.kMinContentHeight, maxWindowH - gutter)

        //! What the content wants (capped to the screen's absolute max), and the window height that implies.
        var wantContent = Math.min(root.naturalContentHeight, maxContentByScreen)
        var wantWindowH = wantContent + gutter

        //! If the window sits too low for that to fit below its current top, nudge it up so the footer lands on-screen.
        var top = root.window.y
        if (top + wantWindowH > workBottom - root.kScreenGap) {
            var newTop = workBottom - root.kScreenGap - wantWindowH
            if (newTop < workTop + root.kScreenGap) {
                newTop = workTop + root.kScreenGap
            }
            root.window.y = newTop
            top = newTop
        }

        //! Position-aware cap from the (possibly nudged) top -> the StyledFlickable scrolls anything beyond it.
        var availBelow = (workBottom - root.kScreenGap) - top - gutter
        root.effectiveMaxContent = Math.max(root.kMinContentHeight, availBelow)

        root._reclamping = false
    }

    //! TRULY MODAL (blocks the main window); exits are Send / Cancel / the header X / Escape. A plain root.hide() close is safe.
    modal: true
    frameless: true
    closeOnEscape: true

    //! REPRISE_TEST_MODE: open with NO focus activation so a headless --test instance never raises this dialog or steals the
    //! user's foreground. Default (activate as normal) outside test mode. REPRISE DIVERGENCE (src\reprise).
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    //! The view-model: holds the user-entered fields + attachments, and submits through IFeedbackSubmitService.
    FeedbackModel {
        id: feedbackModel
    }

    //! Headless-capture window-suppression flag (see reprisetestmode.h).
    RepriseTestMode {
        id: repriseTest
    }

    Component.onCompleted: {
        //! REPRISE_TEST_MODE (headless MCP capture): render this top-level fork window FULLY TRANSPARENT + offscreen + content
        //! hidden so it NEVER appears on screen, yet stays logically shown + exposed so the software-backend QQuickWindow grab
        //! (reprise.capture-screenshot target=dialog) still renders it (its CaptureContentVisibleGuard re-shows the content for
        //! the grab only). Mirrors ImportConfirmDialog. REPRISE DIVERGENCE (src\reprise).
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }

        feedbackModel.setMode(root.mode)
        feedbackModel.load()
    }

    //! 0.21.13: run the position-aware clamp the moment the dialog finishes opening -- WindowView::showView centres the window
    //! and emits opened() only AFTER that, so window.y holds the REAL on-screen top here (not yet set in Component.onCompleted).
    //! A Connections (not an instance onOpened:) stays additive to the base StyledDialogView onOpened. Bails in --test.
    Connections {
        target: root
        function onOpened() {
            root.reclampToScreen()
        }
    }

    //! 0.21.13: the Bug/Suggestion toggle changes the form height (bug mode adds Severity + Steps + the log notice), so recompute
    //! the position-aware clamp after the layout settles (callLater) when it flips.
    Connections {
        target: feedbackModel
        function onIsBugChanged() {
            Qt.callLater(root.reclampToScreen)
        }
    }

    //>>> 0.21.3 TAB FIX -- the dialog drives Tab order itself. The keyboard Tab CYCLE is the text fields + Send only: Subject ->
    //! What-happened/Description -> (bug: Steps) -> Send -> (wraps back to Subject). Each ConfirmField/MultiLineConfirmField
    //! (tabNavigates:true) and the Send button drive FORWARD Tab from onShortcutOverride and BACKWARD from onPressed (see
    //! ConfirmField.qml for why), calling moveTab(), which walks tabOrder() modularly so it WRAPS (Send.Tab -> Subject,
    //! Subject.Shift+Tab -> Send). focusControl() lights the muse a11y highlight (navigation.requestActive) and puts Qt active
    //! focus on the inner text field (or the control itself). The Severity dropdown, Add files and Cancel are deliberately NOT
    //! in the cycle -- they stay MOUSE-usable (and keep their nav panels for the a11y highlight), so they carry no Tab-claiming
    //! Keys handlers and a Tab landing on one falls through to muse's default nav rather than a dead swallow. Escape still cancels
    //! (closeOnEscape). REPRISE DIVERGENCE (src\reprise).
    function tabOrder() {
        return feedbackModel.isBug
                ? [subjectField, descriptionField, stepsField, sendButton]
                : [subjectField, descriptionField, sendButton]
    }

    //! 0.21.3: single-physical-key re-entrancy guard. A multi-line field drives nav from its inner TextArea's ShortcutOverride and
    //! ACCEPTS the event, which makes Qt deliver a landed Tab/Backtab KeyPress to the DESTINATION control -- and a single-line
    //! destination's onPressed would navigate AGAIN in the SAME key delivery (double step). This flag swallows that same-cycle
    //! second moveTab; Qt.callLater clears it only after control returns to the event loop, so the NEXT physical Tab is unaffected.
    property bool _navBusy: false

    function moveTab(from, dir) {
        if (root._navBusy) {
            //! Same physical key already navigated this cycle (landed-key echo); ignore the second call.
            return
        }

        var a = tabOrder()
        var i = a.indexOf(from)

        if (i < 0) {
            return
        }

        root._navBusy = true
        Qt.callLater(function() { root._navBusy = false })

        var n = a[(i + dir + a.length) % a.length]
        focusControl(n)
    }

    function focusControl(c) {
        if (c.navigation) {
            c.navigation.requestActive()
        }

        if (c.textField) {
            c.textField.forceActiveFocus()
        } else {
            c.forceActiveFocus()
        }
    }
    //<<< 0.21.3 TAB FIX

    //! REPRISE_TEST_MODE: pin this dialog's window off any physical screen for its whole life (WindowView::showView centres +
    //! shows on the same call stack, so clamping on the window's own x/y change is what prevents a one-frame centre flash).
    //! Mirrors ImportConfirmDialog. REPRISE DIVERGENCE (src\reprise).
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

    //>>> 0.21.3 TAB FIX -- the 7 per-control NavigationPanels (one control each, order 1..7). These are NOT the Tab driver (the
    //! handlers above are): muse's nav-next-panel shortcut mis-walks this one-control-per-panel layout, so each control claims Tab
    //! itself and calls moveTab(). The panels are KEPT because they carry the a11y focus highlight (NavigationFocusBorder) and the
    //! Enter/Space nav-trigger activation that focusControl()'s requestActive() lights up. REPRISE DIVERGENCE (src\reprise).
    NavigationPanel { id: navSubject;     name: "FeedbackSubject";     section: root.navigationSection; order: 1; direction: NavigationPanel.Both }
    NavigationPanel { id: navDescription; name: "FeedbackDescription"; section: root.navigationSection; order: 2; direction: NavigationPanel.Both }
    NavigationPanel { id: navSeverity;    name: "FeedbackSeverity";    section: root.navigationSection; order: 3; direction: NavigationPanel.Both; enabled: feedbackModel.isBug }
    NavigationPanel { id: navSteps;       name: "FeedbackSteps";       section: root.navigationSection; order: 4; direction: NavigationPanel.Both; enabled: feedbackModel.isBug }
    NavigationPanel { id: navAddFiles;    name: "FeedbackAddFiles";    section: root.navigationSection; order: 5; direction: NavigationPanel.Both }
    NavigationPanel { id: navCancel;      name: "FeedbackCancel";      section: root.navigationSection; order: 6; direction: NavigationPanel.Both }
    NavigationPanel { id: navSend;        name: "FeedbackSend";        section: root.navigationSection; order: 7; direction: NavigationPanel.Both }
    //<<< 0.21.3 TAB FIX

    //! Severity dropdown model (index MUST stay in sync with FeedbackModel::severityCode).
    readonly property var severityModel: [
        { "text": qsTrc("reprise", "Low"), "value": 0 },
        { "text": qsTrc("reprise", "Medium"), "value": 1 },
        { "text": qsTrc("reprise", "High"), "value": 2 },
        { "text": qsTrc("reprise", "Critical"), "value": 3 }
    ]

    RepriseDialogSurface {
        id: container

        anchors.fill: parent

        cardColor: root.cardBody
        strokeColor: root.cardStroke

        ColumnLayout {
            id: mainColumn

            //! 0.21.10: fill the card so the header + footer pin and the scrollable middle (fillHeight) absorbs the clamp.
            anchors.fill: parent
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

                //! Title-bar drag handle (frameless window).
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
                            text: feedbackModel.isBug ? qsTrc("reprise", "Report a bug") : qsTrc("reprise", "Send feedback")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    //! Slack-eating spacer: pushes the close-X to the header's right edge. A plain Item honors Layout.fillWidth
                    //! reliably here where the nested title ColumnLayout (with Layout.alignment) did not -- mirrors the footer row.
                    Item { Layout.fillWidth: true }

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

            // ===== Body (cream) -- 0.21.10: scrollable middle; header + footer stay fixed =====
            StyledFlickable {
                id: bodyFlick

                Layout.fillWidth: true
                Layout.fillHeight: true

                contentWidth: width
                contentHeight: bodyColumn.implicitHeight + root.kBodyPadding

                //! 0.21.14 #4a SCROLLBAR DISCOVERABILITY: show the vertical scrollbar WHENEVER the body overflows the viewport
                //! (not only once the user mouse-wheels), so the scroll affordance is visible the moment a tall form opens;
                //! AsNeeded (fades when idle) when everything fits. Overrides StyledFlickable's idle-hidden default scrollbar on
                //! THIS instance (same idiom as PartsView / MixerPanel). Slim/muted StyledScrollBar, consistent with the dialog.
                ScrollBar.vertical: StyledScrollBar {
                    policy: bodyFlick.contentHeight > bodyFlick.height ? ScrollBar.AlwaysOn : ScrollBar.AsNeeded
                }

                ColumnLayout {
                id: bodyColumn

                x: 20
                y: 16
                width: bodyFlick.width - 40
                spacing: 12

                //! LEAD: a calm prompt.
                StyledTextLabel {
                    Layout.fillWidth: true
                    text: feedbackModel.isBug
                          ? qsTrc("reprise", "Tell us what went wrong. Your report goes straight to the Reprise tracker.")
                          : qsTrc("reprise", "Share a suggestion or feedback. It goes straight to the Reprise tracker.")
                    color: root.inkStep
                    font: ui.theme.largeBodyFont
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }

                //! Bug / Suggestion toggle: two pills, the active one navy-filled.
                Row {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: [
                            { label: qsTrc("reprise", "Report a bug"), bug: true },
                            { label: qsTrc("reprise", "Suggestion"), bug: false }
                        ]

                        Rectangle {
                            width: toggleLabel.implicitWidth + 28
                            height: 28
                            radius: 4
                            color: feedbackModel.isBug === modelData.bug ? root.brandNavy : root.tabInactive

                            StyledTextLabel {
                                id: toggleLabel
                                anchors.centerIn: parent
                                text: modelData.label
                                color: feedbackModel.isBug === modelData.bug ? "#FFFFFF" : root.inkStep
                                font: ui.theme.bodyFont
                            }

                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: feedbackModel.isBug = modelData.bug
                            }
                        }
                    }
                }

                //! The fields card.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: fieldsColumn.implicitHeight + 20

                    radius: 4
                    color: "#FFFFFF"
                    border.width: 1
                    border.color: root.cardStroke

                    Column {
                        id: fieldsColumn

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12
                        anchors.topMargin: 10
                        spacing: 10

                        ConfirmField {
                            id: subjectField
                            width: parent.width
                            label: qsTrc("reprise", "Subject")
                            value: feedbackModel.subject
                            onEdited: feedbackModel.subject = text
                            navigation.panel: navSubject
                            navigation.order: 0

                            // 0.21.3 tab fix: claim Tab and let the dialog drive focus order.
                            tabNavigates: true
                            onTabNext: root.moveTab(subjectField, 1)
                            onTabPrev: root.moveTab(subjectField, -1)
                        }

                        MultiLineConfirmField {
                            id: descriptionField
                            width: parent.width
                            label: feedbackModel.isBug ? qsTrc("reprise", "What happened") : qsTrc("reprise", "Description")
                            value: feedbackModel.description
                            onEdited: feedbackModel.description = text
                            navigation.panel: navDescription
                            navigation.order: 0

                            // 0.21.3 tab fix: claim Tab and let the dialog drive focus order.
                            tabNavigates: true
                            onTabNext: root.moveTab(descriptionField, 1)
                            onTabPrev: root.moveTab(descriptionField, -1)
                        }

                        //! Bug-only: severity dropdown.
                        RowLayout {
                            width: parent.width
                            spacing: 12
                            visible: feedbackModel.isBug

                            StyledTextLabel {
                                Layout.preferredWidth: 150
                                Layout.alignment: Qt.AlignVCenter
                                text: qsTrc("reprise", "Severity")
                                color: root.inkMuted
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                            }

                            StyledDropdown {
                                id: severityDropdown
                                Layout.preferredWidth: 140
                                Layout.alignment: Qt.AlignVCenter

                                model: root.severityModel
                                currentIndex: feedbackModel.severityIndex

                                // 0.21.2 tab-scope trim: mouse-only, NOT in the Tab cycle -- no Tab-claiming Keys handlers (a Tab here
                                // falls through to muse's default nav instead of being dead-swallowed). Enter/Space still OPEN the dropdown.

                                navigation.panel: navSeverity
                                navigation.order: 0

                                onActivated: function(index, value) {
                                    feedbackModel.severityIndex = value
                                }
                            }

                            Item { Layout.fillWidth: true }
                        }

                        //! Bug-only: steps to reproduce (folded into the description on submit).
                        MultiLineConfirmField {
                            id: stepsField
                            width: parent.width
                            visible: feedbackModel.isBug
                            label: qsTrc("reprise", "Steps to reproduce")
                            value: feedbackModel.steps
                            onEdited: feedbackModel.steps = text
                            navigation.panel: navSteps
                            navigation.order: 0

                            // 0.21.3 tab fix: claim Tab and let the dialog drive focus order.
                            tabNavigates: true
                            onTabNext: root.moveTab(stepsField, 1)
                            onTabPrev: root.moveTab(stepsField, -1)
                        }
                    }
                }

                //! Bug-only: the recent-log notice.
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: logNoticeLabel.implicitHeight + 18
                    visible: feedbackModel.isBug

                    radius: 4
                    color: root.noticeBg
                    border.width: 1
                    border.color: root.noticeStroke

                    StyledTextLabel {
                        id: logNoticeLabel

                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.verticalCenter: parent.verticalCenter
                        anchors.leftMargin: 12
                        anchors.rightMargin: 12

                        text: qsTrc("reprise", "Your recent log will be attached.")
                        color: root.inkStep
                        font: ui.theme.bodyFont
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                    }
                }

                //! Attachments row: Add files + the chosen files list (each with a remove X) + a cap-violation message.
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        FlatButton {
                            id: addFilesButton
                            text: qsTrc("reprise", "Add files")
                            icon: IconCode.OPEN_FILE

                            // 0.21.2 tab-scope trim: mouse-only, NOT in the Tab cycle -- no Tab-claiming Keys handlers (a Tab here falls
                            // through to muse's default nav instead of being dead-swallowed). Enter/Space still ACTIVATE it via muse nav.

                            navigation.panel: navAddFiles
                            navigation.order: 0

                            onClicked: feedbackModel.addFiles()
                        }

                        StyledTextLabel {
                            Layout.fillWidth: true
                            text: qsTrc("reprise", "Optional: screenshots or a PDF (up to 5 files, 10 MB each).")
                            color: root.inkMuted
                            font: ui.theme.bodyFont
                            horizontalAlignment: Text.AlignLeft
                        }
                    }

                    Repeater {
                        model: feedbackModel.attachmentLabels

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 8

                            StyledTextLabel {
                                Layout.fillWidth: true
                                text: modelData
                                color: root.inkStep
                                font: ui.theme.bodyFont
                                horizontalAlignment: Text.AlignLeft
                                elide: Text.ElideMiddle
                            }

                            FlatButton {
                                icon: IconCode.DELETE_TANK
                                transparent: true
                                onClicked: feedbackModel.removeFile(index)
                            }
                        }
                    }

                    StyledTextLabel {
                        Layout.fillWidth: true
                        visible: feedbackModel.attachError.length > 0
                        text: feedbackModel.attachError
                        color: root.errorInk
                        font: ui.theme.bodyFont
                        horizontalAlignment: Text.AlignLeft
                        wrapMode: Text.Wrap
                    }
                }

                //! Result / error line: success reference, or an inline error (the form is kept on failure in Phase 1).
                StyledTextLabel {
                    Layout.fillWidth: true
                    visible: feedbackModel.resultMessage.length > 0 || feedbackModel.errorMessage.length > 0
                    text: feedbackModel.submitted ? feedbackModel.resultMessage : feedbackModel.errorMessage
                    color: feedbackModel.submitted ? root.successInk : root.errorInk
                    font.bold: true
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }
                }   // bodyColumn
            }       // bodyFlick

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

                    //! Cancel / Close = NAVY. Reads "Close" once a report was sent.
                    FlatButton {
                        id: cancelButton
                        text: feedbackModel.submitted ? qsTrc("global", "Close") : qsTrc("global", "Cancel")

                        normalColor: root.brandNavy
                        hoverHitColor: root.brandNavyDeep

                        // 0.21.2 tab-scope trim: mouse-only, NOT in the Tab cycle -- no Tab-claiming Keys handlers (a Tab here falls
                        // through to muse's default nav instead of being dead-swallowed). Escape still cancels via closeOnEscape.

                        navigation.panel: navCancel
                        navigation.order: 0

                        contentItem: Component {
                            StyledTextLabel {
                                text: feedbackModel.submitted ? qsTrc("global", "Close") : qsTrc("global", "Cancel")
                                color: "#FFFFFF"
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: root.hide()
                    }

                    //! Send = GOLD. Disabled while a submit is in flight or after a successful send.
                    FlatButton {
                        id: sendButton
                        text: feedbackModel.busy ? qsTrc("reprise", "Sending…") : qsTrc("reprise", "Send")
                        enabled: !feedbackModel.busy && !feedbackModel.submitted

                        normalColor: root.brandGold
                        hoverHitColor: root.brandGoldLight

                        // 0.21.3 tab fix: drive BOTH directions from onShortcutOverride (forward wraps Send.Tab -> Subject; backward
                        // also arrives here as a DECLINED override). onPressed still drives backward for the allowed-override (real-GUI)
                        // case and swallows the landed forward Tab. Mutually exclusive per key; moveTab's _navBusy guard absorbs the
                        // landed-Backtab echo. Enter/Space are NOT accepted here, so Send still ACTIVATES on Enter/Space via muse nav.
                        Keys.onShortcutOverride: function(event) {
                            if (event.key === Qt.Key_Tab && !(event.modifiers & Qt.ShiftModifier)) {
                                root.moveTab(sendButton, 1)
                                event.accepted = true
                            } else if (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && (event.modifiers & Qt.ShiftModifier))) {
                                root.moveTab(sendButton, -1)
                                event.accepted = true
                            }
                        }
                        Keys.onPressed: function(event) {
                            if (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && (event.modifiers & Qt.ShiftModifier))) {
                                root.moveTab(sendButton, -1)
                                event.accepted = true
                            } else if (event.key === Qt.Key_Tab && !(event.modifiers & Qt.ShiftModifier)) {
                                event.accepted = true
                            }
                        }

                        navigation.panel: navSend
                        navigation.order: 0

                        //! 0.21.3 FOCUS RING -- a visible, standard focus outline so the user can see Send is the Tab-focused control
                        //! (and that Enter will submit). muse's built-in FlatButton NavigationFocusBorder is gated on navigation.HIGHLIGHT,
                        //! which focusControl() never turns on (it calls requestActive() with the default enableHighlight=false), so no ring
                        //! drew; its colour is also the theme fontPrimaryColor, not the field accent. This reprise-side ring instead binds to
                        //! navigation.active (which focusControl DOES set) OR Qt activeFocus, and uses ui.theme.accentColor -- the SAME blue the
                        //! text fields show on focus (TextInputField activeFocus border) -- so it reads clearly against the gold button and stays
                        //! visually consistent. Send-focused ONLY (the one Tab-reachable button); invisible otherwise. REPRISE DIVERGENCE (src\reprise).
                        Rectangle {
                            anchors.fill: parent
                            anchors.margins: -2
                            radius: sendButton.backgroundRadius + 2
                            color: "transparent"
                            border.width: 2
                            border.color: ui.theme.accentColor
                            visible: sendButton.navigation.active || sendButton.activeFocus
                        }

                        contentItem: Component {
                            StyledTextLabel {
                                text: feedbackModel.busy ? qsTrc("reprise", "Sending…") : qsTrc("reprise", "Send")
                                color: root.brandNavyDeep
                                font: ui.theme.bodyFont
                            }
                        }

                        onClicked: feedbackModel.submit()
                    }
                }
            }
        }
    }
}
