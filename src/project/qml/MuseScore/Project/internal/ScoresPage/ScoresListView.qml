/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
import QtQuick.Controls
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents
import MuseScore.Project

Item {
    id: root

    property AbstractScoresModel model
    property list<ColumnItem> columns
    property alias showNewScoreItem: newScoreItem.visible
    property string searchText
    property bool allowRemoveFromRecentFiles: false

    property color backgroundColor: ui.theme.backgroundSecondaryColor
    property real sideMargin: 46

    property alias view: view

    property alias navigation: navPanel

    signal createNewScoreRequested()
    signal openScoreRequested(var scorePath, var displayName)
    signal revealInFileBrowserRequested(var scorePath)
    signal viewOnlineRequested(var scoreId)
    signal removeFromRecentFilesRequested(var scorePath)
    signal deleteScoreRequested(var scoreId, var scoreName)
    signal retryRequested()
    signal cancelConversionRequested(int convertType, int convertId)
    signal cancelUploadRequested(int uploadId)

    component ColumnItem : QtObject {
        property string header

        property var width: function (parentWidth) {
            return parentWidth / 5
        }

        property Component delegate

        // Reprise 0.36.0: model role this column sorts on when its header is clicked (empty = header not sortable).
        property string sortRole: ""
    }

    // Reprise 0.36.0: Scans list sort state. Default is Modified DESCENDING (most-recently-modified at the top),
    // which replaces the former MRU (most-recently-opened) order. Bound into the proxy's SorterValue below.
    property string sortRoleName: "mtimeMs"
    property bool sortAscending: false

    // Reprise 0.36.0: toggle sort for a header click. Same column -> flip direction; new column -> switch to it with a
    // sensible initial direction (names A->Z ascending; modified/size most-recent/largest first, i.e. descending).
    function toggleSort(role) {
        if (!role) {
            return
        }

        if (root.sortRoleName === role) {
            root.sortAscending = !root.sortAscending
        } else {
            root.sortRoleName = role
            root.sortAscending = (role === "nameSortKey")
        }
    }

    // Reprise 0.36.0: a clickable column header that shows an asc/desc arrow when it is the active sort column.
    component SortHeader : Item {
        id: sortHeader

        property string headerText
        property string role

        readonly property bool active: Boolean(sortHeader.role) && root.sortRoleName === sortHeader.role

        implicitHeight: headerRow.implicitHeight

        RowLayout {
            id: headerRow

            anchors.fill: parent
            spacing: 4

            StyledTextLabel {
                id: headerLabel

                text: sortHeader.headerText

                font: Qt.font(Object.assign({}, ui.theme.bodyBoldFont, { capitalization: Font.AllUppercase }))
                horizontalAlignment: Text.AlignLeft
            }

            StyledIconLabel {
                id: sortArrow

                visible: sortHeader.active
                iconCode: root.sortAscending ? IconCode.SMALL_ARROW_UP : IconCode.SMALL_ARROW_DOWN
                font.pixelSize: 12

                Layout.alignment: Qt.AlignVCenter
            }

            // Spacer so the clickable area spans the full column width while text + arrow stay left-packed.
            Item {
                Layout.fillWidth: true
            }
        }

        MouseArea {
            anchors.fill: parent

            enabled: Boolean(sortHeader.role)
            cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor

            onClicked: root.toggleSort(sortHeader.role)
        }
    }

    SortFilterProxyModel {
        id: searchFilterModel
        sourceModel: root.model

        alwaysExcludeIndices: root.model.nonScoreItemIndices

        filters: [
            FilterValue {
                roleName: "name"
                roleValue: root.searchText
                compareType: CompareType.Contains
            }
        ]

        // Reprise 0.36.0: single active role-sorter driven by the header sort state. SorterValue compares via
        // QVariant::compare, so the numeric roles (mtimeMs / fileSizeBytes) sort numerically and the name key
        // (nameSortKey, case-folded) sorts alphabetically. Changing roleName/sortOrder live re-sorts the list.
        sorters: [
            SorterValue {
                roleName: root.sortRoleName
                sortOrder: root.sortAscending ? Qt.AscendingOrder : Qt.DescendingOrder
                enabled: true
            }
        ]
    }

    NavigationPanel {
        id: navPanel
        name: "ScoresListView"
        direction: NavigationPanel.Both
        accessible.name: qsTrc("project", "Scans list")
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: sideMargin
        anchors.rightMargin: sideMargin

        spacing: 12

        ScoreListItem {
            id: newScoreItem

            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop | Qt.AlignHCenter
            implicitHeight: view.rowHeight

            visible: false
            itemInset: view.itemInset
            showBottomBorder: false

            navigation.panel: navPanel
            navigation.row: 0
            navigation.column: 0

            score: {
                "name": qsTrc("project", "New Scan"),
                "isCreateNew": true
            }

            thumbnailComponent: Rectangle {
                anchors.fill: parent
                color: "white"

                StyledIconLabel {
                    anchors.centerIn: parent

                    iconCode: IconCode.PLUS

                    font.pixelSize: 16
                    color: "black"
                }
            }

            onClicked: root.createNewScoreRequested()
        }

        Item {
            id: listViewContainer

            Layout.fillWidth: true
            Layout.fillHeight: true

            visible: view.count > 0 || view.header || view.footer

            ColumnLayout {
                id: listViewColumn

                anchors.fill: parent
                spacing: 0

                // Column headers
                RowLayout {
                    Layout.preferredHeight: 44
                    Layout.leftMargin: view.itemInset
                    Layout.rightMargin: view.itemInset

                    spacing: view.columnSpacing

                    // Reprise 0.36.0: the Name header is sortable (role "nameSortKey").
                    SortHeader {
                        Layout.fillWidth: true

                        headerText: qsTrc("project", "Name")
                        role: "nameSortKey"
                    }

                    Repeater {
                        model: root.columns

                        // Reprise 0.36.0: each data column's header is clickable when its ColumnItem declares a sortRole.
                        delegate: SortHeader {
                            Layout.preferredWidth: modelData.width(parent.width)

                            headerText: modelData.header
                            role: modelData.sortRole
                        }
                    }
                }

                SeparatorLine {}

                StyledListView {
                    id: view

                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    bottomMargin: bottomGradient.height

                    readonly property real itemInset: 12
                    readonly property real rowHeight: 64
                    readonly property real columnSpacing: 44

                    ScrollBar.vertical: StyledScrollBar {
                        parent: root

                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        anchors.right: parent.right

                        visible: view.contentHeight > view.height
                        z: 2
                    }

                    model: searchFilterModel

                    delegate: ScoreListItem {
                        id: item

                        required property int index

                        columns: root.columns

                        itemInset: view.itemInset
                        implicitHeight: view.rowHeight
                        columnSpacing: view.columnSpacing
                        showRemoveFromRecentFiles: root.allowRemoveFromRecentFiles

                        mouseArea.enabled: !item.isProcessing

                        navigation.panel: navPanel
                        navigation.row: index + 1
                        navigation.column: 0

                        onClicked: {
                            if (!item.isProcessing) {
                                root.openScoreRequested(score.path, score.name)
                            }
                        }

                        onRevealInFileBrowserRequested: function(scorePath) {
                            root.revealInFileBrowserRequested(scorePath)
                        }

                        onViewOnlineRequested: function(scoreId) {
                            root.viewOnlineRequested(scoreId)
                        }

                        onRemoveFromRecentFilesRequested: function(scorePath) {
                            root.removeFromRecentFilesRequested(scorePath)
                        }

                        onDeleteScoreRequested: function(scoreId, scoreName) {
                            root.deleteScoreRequested(scoreId, scoreName)
                        }

                        onRetryRequested: root.retryRequested()

                        onCancelUploadRequested: function(uploadId) {
                            root.cancelUploadRequested(uploadId)
                        }

                        onCancelConversionRequested: function(convertType, convertId) {
                            root.cancelConversionRequested(convertType, convertId)
                        }
                    }
                }
            }

            Rectangle {
                id: bottomGradient
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom

                visible: listViewColumn.visible

                height: 8
                z: 1

                gradient: Gradient {
                    GradientStop {
                        position: 0.0
                        color: "transparent"
                    }

                    GradientStop {
                        position: 1.0
                        color: root.backgroundColor
                    }
                }
            }
        }

        Item {
            id: noResultsMessage

            Layout.fillWidth: true
            Layout.fillHeight: true

            visible: Boolean(root.searchText) && !listViewContainer.visible

            Message {
                anchors.top: parent.top
                anchors.topMargin: Math.max(parent.height / 3 - height / 2, 0)
                anchors.left: parent.left
                anchors.leftMargin: root.sideMargin
                anchors.right: parent.right
                anchors.rightMargin: root.sideMargin

                title: qsTrc("global", "No results found")
            }
        }
    }
}
