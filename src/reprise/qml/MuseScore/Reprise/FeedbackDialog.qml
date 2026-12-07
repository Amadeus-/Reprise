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

//! NOTE: Reprise's 0.20.0 "Feedback" dialog (Phase 1, online-only). Opened from Help ▸ "Report a bug" / "Send feedback" by
//! FeedbackController, which passes a `mode` query param (bug / suggestion) that presets the Bug/Suggestion toggle. One dialog
//! for both: a subject + description, with bug mode adding a severity dropdown, a "Steps to reproduce" field, and a notice that
//! the recent log is attached. Attachments (images/PDFs, capped in the model) ride along. Send posts through the globally-
//! exported IFeedbackSubmitService; success shows the tracker reference, a failure/offline shows the inline error and KEEPS the
//! form (no offline queue in Phase 1). Branded chrome + REPRISE_TEST_MODE window suppression mirror ImportConfirmDialog.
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
    contentHeight: mainColumn.implicitHeight
    margins: 0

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

    //! One NavigationPanel per text field so Tab moves field -> field (the muse-native idiom; see ImportConfirmDialog A4).
    NavigationPanel { id: navSubject;     name: "FeedbackSubject";     section: root.navigationSection; order: 1; direction: NavigationPanel.Both }
    NavigationPanel { id: navDescription; name: "FeedbackDescription"; section: root.navigationSection; order: 2; direction: NavigationPanel.Both }
    NavigationPanel { id: navSteps;       name: "FeedbackSteps";       section: root.navigationSection; order: 3; direction: NavigationPanel.Both }

    //! Severity dropdown model (index MUST stay in sync with FeedbackModel::severityCode).
    readonly property var severityModel: [
        { "text": qsTrc("reprise", "Low"), "value": 0 },
        { "text": qsTrc("reprise", "Medium"), "value": 1 },
        { "text": qsTrc("reprise", "High"), "value": 2 },
        { "text": qsTrc("reprise", "Critical"), "value": 3 }
    ]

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
                            text: feedbackModel.isBug ? qsTrc("reprise", "Report a bug") : qsTrc("reprise", "Send feedback")
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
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
                        }

                        MultiLineConfirmField {
                            id: descriptionField
                            width: parent.width
                            label: feedbackModel.isBug ? qsTrc("reprise", "What happened") : qsTrc("reprise", "Description")
                            value: feedbackModel.description
                            onEdited: feedbackModel.description = text
                            navigation.panel: navDescription
                            navigation.order: 0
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
                            text: qsTrc("reprise", "Add files")
                            icon: IconCode.OPEN_FILE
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

                    //! Cancel / Close = NAVY. Reads "Close" once a report was sent.
                    FlatButton {
                        text: feedbackModel.submitted ? qsTrc("global", "Close") : qsTrc("global", "Cancel")

                        normalColor: root.brandNavy
                        hoverHitColor: root.brandNavyDeep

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
                        text: feedbackModel.busy ? qsTrc("reprise", "Sending…") : qsTrc("reprise", "Send")
                        enabled: !feedbackModel.busy && !feedbackModel.submitted

                        normalColor: root.brandGold
                        hoverHitColor: root.brandGoldLight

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
