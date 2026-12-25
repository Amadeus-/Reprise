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
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.Playback
import MuseScore.Reprise

Item {
    id: root

    property bool viewOnly: false

    NotationStatusBarModel {
        id: model
    }

    property NavigationSection navigationSection: NavigationSection {
        id: navSec
        name: "NotationStatusBar"
        enabled: root.enabled && root.visible
        order: 8
    }

    NavigationPanel {
        id: navPanel
        name: "NotationStatusBar"
        enabled: root.enabled && root.visible
        order: 0
        direction: NavigationPanel.Horizontal
        section: navSec
    }

    RowLayout {
        id: statusBarRow

        //! TODO: hiding of controls is disabled because there is a bug
        // Determination of the size of the window content works incorrectly
        readonly property int eps: 100
        //property int remainingSpace: Window.window ? Window.window.width - (viewModeControl.width + zoomControl.width + eps) : 0
        property int remainingSpace: 999999

        anchors.left: parent.left
        anchors.leftMargin: 12
        anchors.right: parent.right
        anchors.rightMargin: 4

        height: parent.height

        spacing: 4

        PlaybackLoadingInfo {
            id: playbackLoadingInfo
            Layout.fillWidth: false

            enabled: !root.viewOnly

            onStarted: {
                visible = true
            }

            onFinished: {
                visible = false
            }
        }

        SeparatorLine { 
            Layout.leftMargin: 2
            Layout.rightMargin: 2
            orientation: Qt.Vertical
            visible: playbackLoadingInfo.visible 
        }

        StyledTextLabel {
            id: accessibiityInfo
            Layout.alignment: Qt.AlignVCenter
            Layout.fillWidth: true

            text: model.accessibilityInfo
            horizontalAlignment: Text.AlignLeft

            enabled: !root.viewOnly
            visible: !hiddenControlsMenuButton.visible
        }

        OnlineSoundsStatusView {
            id: onlineSoundsStatusView

            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            enabled: !root.viewOnly

            navigationPanel: navPanel
            navigationOrder: 1
        }

        // Reprise (0.26.0): persistent in-score path to File > Export (the 0.25.0 Export to file / Send to notation software
        // dialog) -- the left-nav Export entry is unreachable once a score is open. Sits immediately LEFT of "Edit import
        // details…" as a peer; visible whenever a project is open (mirrors ExportCommand's HasProject rule); clicking fires the
        // same command://project/export the File-menu Export item does.
        SeparatorLine { orientation: Qt.Vertical; visible: exportButton.visible }

        RepriseStatusBarExportModel { id: exportModel; Component.onCompleted: init() }

        FlatButton {
            id: exportButton
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: qsTrc("notation", "Export to file or notation software")
            icon: IconCode.SHARE_FILE
            orientation: Qt.Horizontal
            transparent: true
            enabled: !root.viewOnly
            visible: exportModel.available

            navigation.panel: navPanel
            navigation.order: 2

            onClicked: exportModel.openExport()
        }

        // Reprise (0.19.17, relocated 0.19.18): re-open the "Confirm import details" dialog on the current scan. Sits as the
        // first item of the right-hand control cluster (just left of the workspace control) so it is easy to find. Visible only
        // on a .repr scan (the model mirrors the Tools-menu command's enable rule); clicking fires the same command the menu does.
        SeparatorLine { orientation: Qt.Vertical; visible: editImportDetailsButton.visible }

        RepriseEditImportDetailsModel { id: editImportDetailsModel; Component.onCompleted: init() }

        FlatButton {
            id: editImportDetailsButton
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: qsTrc("notation", "Edit import details…")
            icon: IconCode.EDIT
            orientation: Qt.Horizontal
            transparent: true
            enabled: !root.viewOnly
            visible: editImportDetailsModel.available

            navigation.panel: navPanel
            navigation.order: 3

            onClicked: editImportDetailsModel.edit()
        }

        SeparatorLine { orientation: Qt.Vertical; visible: workspaceControl.visible }

        FlatButton {
            id: workspaceControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: model.currentWorkspaceItem.title
            icon: IconCode.WORKSPACE
            orientation: Qt.Horizontal

            transparent: true
            enabled: !root.viewOnly
            visible: model.isWorkspaceAvailable && statusBarRow.remainingSpace > width + concertPitchControl.width

            navigation.panel: navPanel
            navigation.order: 4

            onClicked: {
                menuLoader.toggleOpened(model.currentWorkspaceItem.subitems)
            }

            StyledMenuLoader {
                id: menuLoader

                menuAnchorItem: root.Window.window ? root.Window.window.contentItem : null

                onHandleMenuItem: function(itemId) {
                    Qt.callLater(model.handleWorkspacesMenuItem, itemId)
                }
            }
        }

        SeparatorLine { orientation: Qt.Vertical; visible: concertPitchControl.visible }

        ConcertPitchControl {
            id: concertPitchControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            text: model.concertPitchItem.title
            icon: model.concertPitchItem.icon
            checked: model.concertPitchItem.checked
            enabled: model.concertPitchItem.enabled && !root.viewOnly
            visible: statusBarRow.remainingSpace > width

            navigation.panel: navPanel
            navigation.order: 5

            onToggleConcertPitchRequested: {
                model.toggleConcertPitch()
            }
        }

        SeparatorLine { orientation: Qt.Vertical }

        ViewModeControl {
            id: viewModeControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            currentViewMode: model.currentViewMode
            availableViewModeList: model.availableViewModeList

            navigation.panel: navPanel
            navigation.order: 6

            onChangeCurrentViewModeRequested: function(newViewMode) {
                model.setCurrentViewMode(newViewMode)
            }
        }

        ZoomControl {
            id: zoomControl
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredHeight: 28

            enabled: model.zoomEnabled
            currentZoomPercentage: model.currentZoomPercentage
            minZoomPercentage: model.minZoomPercentage()
            maxZoomPercentage: model.maxZoomPercentage()
            availableZoomList: model.availableZoomList

            navigationPanel: navPanel
            navigationOrderMin: 7

            onChangeZoomPercentageRequested: function(newZoomPercentage) {
                model.currentZoomPercentage = newZoomPercentage
            }

            onChangeZoomRequested: function(zoomId) {
                model.setCurrentZoom(zoomId)
            }

            onZoomInRequested: {
                model.zoomIn()
            }

            onZoomOutRequested: {
                model.zoomOut()
            }
        }

        SeparatorLine { orientation: Qt.Vertical; visible: hiddenControlsMenuButton.visible }

        MenuButton {
            id: hiddenControlsMenuButton

            Layout.alignment: Qt.AlignVCenter

            enabled: !root.viewOnly
            visible: !concertPitchControl.visible ||
                     (model.isWorkspaceAvailable && !workspaceControl.visible)

            navigation.panel: navPanel
            navigation.order: zoomControl.navigationOrderMax + 1

            menuModel: {
                var result = []

                if (!concertPitchControl.visible) {
                    result.push(model.concertPitchItem)
                }

                if (model.isWorkspaceAvailable && !workspaceControl.visible) {
                    result.push(model.currentWorkspaceItem)
                }

                return result
            }

            onHandleMenuItem: function(itemId) {
                model.handleMenuItem(itemId)
            }
        }
    }
}
