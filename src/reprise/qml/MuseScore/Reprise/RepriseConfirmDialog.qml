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

//! NOTE: Reprise's 0.35.1 REUSABLE branded confirmation dialog. GENERIC -- it knows nothing about any particular use; a consumer
//! configures it (title + message + a list of buttons, each with a bound C++ action) via RepriseConfirmDialogModel's pending-config
//! handoff and opens musescore://reprise/confirm-dialog. Its first consumer is the re-import name-collision prompt (Save as new copy
//! / Replace / Cancel). Branded chrome (navy header with the Reprise mark + REPRISE wordmark + a GOLD accent band, over a cream
//! card) on the shared RepriseDialogSurface, matching the "Confirm import details" dialog. Each button is a FlatButton styled accent
//! when isDefault and destructive when isDestructive, calling model.invoke(id). The --test offscreen-pin / NoActivateFocus /
//! content-hide safeties mirror ImportConfirmDialog.qml exactly. REPRISE DIVERGENCE (src\reprise).
StyledDialogView {
    id: root

    objectName: "RepriseConfirmDialog"

    //! Brand palette. Fixed LIGHT card independent of the app theme; the accent is GOLD (same tokens the Confirm dialog uses).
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

    contentWidth: 460
    contentHeight: root.kHeaderHeight + bodyColumn.implicitHeight + root.kBodyPadding + root.kFooterHeight

    readonly property real kHeaderHeight: 60
    readonly property real kFooterHeight: footerRow.implicitHeight + 28
    readonly property real kBodyPadding: 40   // 20 top + 20 bottom

    //! FLOATING-SURFACE CHROME: a transparent gutter for the shared RepriseDialogSurface's drop shadow; the base background is
    //! neutralized below so the gutter is see-through (the same 4px gutter the Confirm dialog uses with the lightened shadow).
    margins: 4

    //! Neutralize the muse base dialog background so ONLY the RepriseDialogSurface card paints (transparent fill + no border),
    //! leaving the margins gutter see-through for the shadow.
    Binding { target: root.background; property: "color"; value: "transparent" }
    Binding { target: root.background; property: "border.width"; value: 0 }

    //! A confirmation BLOCKS by design (the caller is waiting on the user's choice), so this stays modal (unlike the modeless
    //! Confirm dialog). Frameless branded window; Escape closes (= dismiss with no button chosen; the caller's default/safe path
    //! never runs, so the opener should treat "closed with no invoke" the same as its safe button where it matters).
    modal: true
    frameless: true
    closeOnEscape: true

    //! REPRISE_TEST_MODE: open with NO focus activation (WindowView::showView then sets Qt::WindowDoesNotAcceptFocus before the
    //! first show + skips forceActiveFocus), so a headless --test instance never raises this dialog or steals the foreground.
    openPolicies: repriseTest.active ? WindowView.NoActivateFocus : WindowView.Default

    //! The view-model: TAKES the pending config (title + message + buttons incl. their bound C++ actions) in load() and owns it
    //! for the dialog's life. invoke(id) runs the chosen button's bound action.
    RepriseConfirmDialogModel {
        id: confirmDialogModel
    }

    //! Headless-capture window-suppression flag (see reprisetestmode.h + the Component.onCompleted below).
    RepriseTestMode {
        id: repriseTest
    }

    Component.onCompleted: {
        //! REPRISE_TEST_MODE (headless MCP): render this top-level fork window FULLY TRANSPARENT + offscreen + content-hidden so it
        //! never appears on screen or steals focus, yet stays logically shown so it is drivable via MCP. Mirrors ImportConfirmDialog.
        if (repriseTest.active && root.window) {
            root.window.opacity = 0
            root.window.x = -32000
            root.window.y = -32000

            if (root.contentItem) {
                root.contentItem.visible = false
            }
        }

        //! LIFETIME DECOUPLE (0.35.1): re-anchor this dialog to the app MAIN window on BOTH parent links (QObject ownership +
        //! transient parent) BEFORE it shows. muse's InteractiveProvider parents a freshly-opened dialog to the top window; this
        //! prompt is raised from inside the import-confirm dialog's applyAndContinue(), so without this it would be parented to that
        //! import-confirm window and destroyed when the window is HIDDEN (the GUI Save path's root.hide()) or DESTROYED (the MCP
        //! dismiss teardown's forceCloseAndSettle) -- which also nulls the registered model, so confirm-dialog-get-state/-invoke
        //! report "no confirm dialog is open". Parented to the main window it survives both. Must run before load()/show() so
        //! WindowView::resolveParentWindow() already sees parentWindow set and skips its top-window fallback (== the opener).
        confirmDialogModel.anchorDialogToMainWindow(root)

        confirmDialogModel.load()
    }

    //! REPRISE_TEST_MODE: pin this dialog's window off any physical screen for its whole life (WindowView::showView centres + shows
    //! on the same synchronous call stack, so clamp on the window's OWN x/y change -- the instant showView moves it on-screen it is
    //! yanked back to -32000, never left centred). The CONTENT stays logically shown so the dialog remains drivable via MCP.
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

    RepriseDialogSurface {
        id: container

        anchors.fill: parent

        cardColor: root.cardBody
        strokeColor: root.cardStroke

        ColumnLayout {
            id: mainColumn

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
                            text: confirmDialogModel.title
                            color: "#FFFFFF"
                            font.pixelSize: 16
                            font.bold: true
                            horizontalAlignment: Text.AlignLeft
                            elide: Text.ElideRight
                        }
                    }

                    Item { Layout.fillWidth: true }

                    // Header close X (= dismiss with no button chosen)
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
                id: bodyColumn

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 24
                Layout.rightMargin: 24
                Layout.topMargin: 20
                Layout.bottomMargin: 20
                spacing: 0

                StyledTextLabel {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    text: confirmDialogModel.message

                    //! GENERIC rich-text: render the message as RichText (Qt's QTextDocument HTML subset) so a consumer's config
                    //! string may carry <b>…</b> bold runs, <i>…</i> italics, <br> line breaks AND a real <ul><li> bulleted list
                    //! with a proper hanging indent (wrapped list lines align under the text, not the bullet). RichText is a
                    //! SUPERSET of the former StyledText, so earlier plain / <b> / <br> messages still render identically. Safe for
                    //! a plain no-markup message too. Benefits every future confirm dialog, not just the re-import collision prompt
                    //! (its first consumer, whose action-words are bolded to match the buttons and whose options are a bullet list).
                    textFormat: Text.RichText

                    color: root.inkStep
                    font: ui.theme.largeBodyFont
                    horizontalAlignment: Text.AlignLeft
                    wrapMode: Text.Wrap
                }
            }

            // ===== Footer (cream) -- buttons RIGHT-aligned per the Reprise custom-window convention =====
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

                    //! Slack-eating spacer pushes the whole button group to the footer's right edge (the Reprise footer convention).
                    Item { Layout.fillWidth: true }

                    Repeater {
                        model: confirmDialogModel.buttons

                        //! One button. Default = GOLD accent (the primary action); destructive = RED; everything else = NAVY. The
                        //! text color follows: navy-ink on gold, white on navy/red. modelData is captured into id-addressable
                        //! properties so the deferred contentItem Component (and onClicked) reference them via `btn.` reliably,
                        //! never the delegate-scoped modelData directly.
                        FlatButton {
                            id: btn

                            readonly property string btnLabel: modelData.label
                            readonly property string btnId: modelData.id
                            readonly property bool btnIsDefault: modelData.isDefault
                            readonly property bool btnIsDestructive: modelData.isDestructive

                            text: btn.btnLabel

                            normalColor: btn.btnIsDefault ? root.brandGold
                                         : (btn.btnIsDestructive ? "#B5443B" : root.brandNavy)
                            hoverHitColor: btn.btnIsDefault ? root.brandGoldLight
                                           : (btn.btnIsDestructive ? "#9A392F" : root.brandNavyDeep)

                            contentItem: Component {
                                StyledTextLabel {
                                    text: btn.btnLabel
                                    color: btn.btnIsDefault ? root.brandNavyDeep : "#FFFFFF"
                                    font: ui.theme.bodyFont
                                }
                            }

                            onClicked: {
                                confirmDialogModel.invoke(btn.btnId)
                                root.hide()
                            }
                        }
                    }
                }
            }
        }
    }
}
