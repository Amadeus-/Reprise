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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.Project
import MuseScore.Reprise

import "internal/Export"

StyledDialogView {
    id: root

    objectName: "ExportDialog"

    title: qsTrc("project/export", "Export")

    contentWidth: 756
    // Reprise §8 divergence (re-check on +Update): this upstream Export dialog diverges — a mode selector (Export to file /
    // Send to notation software), the Send-to app-button group, the taller contentHeight below, and the ExportOptionsView
    // Layout.fillHeight relocation. Taller than muse's 420 so the format options and the added "Send to notation software" group both fit
    // without the (non-clipping) ExportOptionsView column overflowing into the group below it.
    contentHeight: 620
    margins: 24

    // Reprise: which half of the right "Export settings" panel is active. exportModeToFile (default) shows the native
    // file-format export + Export… button; exportModeSendTo shows the four "send to app" buttons as the direct action. The
    // mode radios at the top of the right column set it, and every show/hide binding in that column keys off it.
    readonly property int exportModeToFile: 0
    readonly property int exportModeSendTo: 1
    property int exportMode: exportModeToFile

    ExportDialogModel {
        id: exportModel

        onExportStarted: {
            root.hide()
        }
    }

    // Reprise: view-model behind the "Send to notation software" group below. load() refreshes the per-app gray-out
    // from the current Preferences > Reprise > Notation Software paths each time the dialog is (re)created.
    RepriseExportModel {
        id: repriseExportModel
    }

    Component.onCompleted: {
        repriseExportModel.load()
    }

    onNavigationActivateRequested: {
        exportScoresListView.focusOnFirst()
    }

    onClosed: {
        exportModel.updateExportInfo()
    }

    RowLayout {
        anchors.fill: parent
        spacing: 2 * root.margins

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: (parent.width - parent.spacing) / 2
            spacing: 18

            StyledTextLabel {
                text: qsTrc("project/export", "Select parts to export")
                font: ui.theme.bodyBoldFont
            }

            ExportScoresListView {
                id: exportScoresListView
                Layout.fillWidth: true
                Layout.fillHeight: true

                scoresModel: exportModel
                navigation.section: root.navigationSection
                navigation.order: 1
            }

            RowLayout {
                spacing: 12

                NavigationPanel {
                    id: leftButtonsNavPanel
                    name: "Export dialog left buttons"
                    section: root.navigationSection
                    order: 2
                    direction: NavigationPanel.Horizontal
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Select all")

                    navigation.name: "Select all"
                    navigation.panel: leftButtonsNavPanel
                    navigation.column: 1

                    onClicked: {
                        exportModel.setAllSelected(true)
                    }
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Clear selection")

                    navigation.name: "Clear selection"
                    navigation.panel: leftButtonsNavPanel
                    navigation.order: 2

                    onClicked: {
                        exportModel.setAllSelected(false)
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: parent.width / 2 - parent.spacing / 2
            spacing: 18

            StyledTextLabel {
                text: qsTrc("project/export", "Export settings")
                font: ui.theme.bodyBoldFont
            }

            // Reprise: mode selector — gates the panel so it reads as EITHER "export to file" OR "send to an app", never both
            // at once. File mode is the default (native flow unchanged). The single exportMode prop on root drives every
            // show/hide below; mutual exclusion is just the two checked bindings keying off that one prop.
            Column {
                Layout.fillWidth: true
                spacing: 8

                NavigationPanel {
                    id: exportModeNavPanel
                    name: "Export dialog mode"
                    section: root.navigationSection
                    order: 3
                    direction: NavigationPanel.Vertical
                }

                RoundedRadioButton {
                    width: parent.width

                    text: qsTrc("project/export", "Export to file")
                    checked: root.exportMode === root.exportModeToFile

                    navigation.name: "ExportModeToFile"
                    navigation.panel: exportModeNavPanel
                    navigation.row: 0

                    onToggled: {
                        root.exportMode = root.exportModeToFile
                    }
                }

                RoundedRadioButton {
                    width: parent.width

                    text: qsTrc("project/export", "Send to notation software")
                    checked: root.exportMode === root.exportModeSendTo

                    navigation.name: "ExportModeSendTo"
                    navigation.panel: exportModeNavPanel
                    navigation.row: 1

                    onToggled: {
                        root.exportMode = root.exportModeSendTo
                    }
                }
            }

            // Reprise: persistent divider setting the mode selector off from the mode-specific content below (shown in both
            // modes).
            SeparatorLine {
                Layout.fillWidth: true
            }

            // Reprise: natural height (NOT fillHeight) so this non-clipping Column always reserves its real content height
            // and never overflows onto the content below. The flexible slack lives in the spacer above the action row.
            // File mode only: the native file-format export UI (format dropdown + options + layout radios + open-folder).
            ExportOptionsView {
                id: exportOptionsView

                Layout.fillWidth: true
                visible: root.exportMode === root.exportModeToFile

                exportModel: exportModel
                navigation.section: root.navigationSection
                navigation.order: 4
            }

            // Reprise: send mode only. Hand the proofed, in-memory score straight to an installed desktop notation app as
            // uncompressed MusicXML (NOT the native file-format export above). Each button is grayed unless its app path is
            // set in Preferences and present on disk (repriseExportModel.*Available). A click sends and then closes the dialog
            // (see each onClicked) — the auto-close is adjustable if multi-send from one open dialog is later wanted.
            GridLayout {
                Layout.fillWidth: true
                visible: root.exportMode === root.exportModeSendTo
                columns: 2
                columnSpacing: 12
                rowSpacing: 12

                NavigationPanel {
                    id: sendToNavPanel
                    name: "Export dialog send to"
                    section: root.navigationSection
                    order: 5
                    direction: NavigationPanel.Horizontal
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Send to Sibelius")
                    enabled: repriseExportModel.sibeliusAvailable

                    navigation.name: "Send to Sibelius"
                    navigation.panel: sendToNavPanel
                    navigation.column: 1

                    onClicked: {
                        repriseExportModel.sendTo("sibelius")
                        root.hide()
                    }
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Send to Finale")
                    enabled: repriseExportModel.finaleAvailable

                    navigation.name: "Send to Finale"
                    navigation.panel: sendToNavPanel
                    navigation.column: 2

                    onClicked: {
                        repriseExportModel.sendTo("finale")
                        root.hide()
                    }
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Send to MuseScore")
                    enabled: repriseExportModel.musescoreAvailable

                    navigation.name: "Send to MuseScore"
                    navigation.panel: sendToNavPanel
                    navigation.column: 3

                    onClicked: {
                        repriseExportModel.sendTo("musescore")
                        root.hide()
                    }
                }

                FlatButton {
                    Layout.fillWidth: true

                    text: qsTrc("project/export", "Send to Dorico")
                    enabled: repriseExportModel.doricoAvailable

                    navigation.name: "Send to Dorico"
                    navigation.panel: sendToNavPanel
                    navigation.column: 4

                    onClicked: {
                        repriseExportModel.sendTo("dorico")
                        root.hide()
                    }
                }
            }

            // Reprise: flexible spacer collects all vertical slack HERE (not inside ExportOptionsView), so the options and
            // the Send-to group stay tightly stacked at the top and the action row stays pinned to the bottom.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
            }

            RowLayout {
                Layout.alignment: Qt.AlignRight
                spacing: 12

                ButtonBox {
                    Layout.fillWidth: true

                    buttons: [ ButtonBoxModel.Cancel ]

                    navigationPanel.section: root.navigationSection
                    navigationPanel.order: 6

                    FlatButton {
                        // Reprise: file mode only — send mode's four app buttons are the direct action (and auto-close), so no
                        // Export… button there. Cancel (the standard button above) stays in both modes.
                        text: qsTrc("project/export", "Export…")
                        navigation.name: "Export"
                        buttonRole: ButtonBoxModel.AcceptRole
                        buttonId: ButtonBoxModel.Done
                        visible: root.exportMode === root.exportModeToFile
                        enabled: exportModel.selectionLength > 0 && exportOptionsView.isExportAvailable
                        accentButton: true

                        onClicked: {
                            exportModel.exportScores()
                        }
                    }

                    onStandardButtonClicked: function(buttonId) {
                        if (buttonId === ButtonBoxModel.Cancel) {
                            root.hide()
                        }
                    }
                }
            }
        }
    }
}
