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

import Muse.Ui
import Muse.UiComponents

//! 0.22.8 Reprise import-styling preferences: a destructive "Clear remembered instrument names" button, and the
//! font family + size Reprise applies to the lyrics of a freshly imported scan (import-only -- it never touches the
//! global default style or any other score). Both read/write the shared ReprisePreferencesModel.
BaseSection {
    id: root

    title: qsTrc("preferences", "Imported scores")

    navigation.direction: NavigationPanel.Both

    property var model: null

    //! The curated font-family list the lyrics-font combo builds its model from (muse's possibleFontFamilies()).
    readonly property var fontFamilies: Boolean(root.model) ? root.model.allFonts() : []

    Column {
        width: parent.width
        spacing: 6

        StyledTextLabel {
            text: qsTrc("preferences", "Remembered instrument names")
            horizontalAlignment: Text.AlignLeft
        }

        FlatButton {
            text: qsTrc("preferences", "Clear remembered instrument names")

            navigation.name: "ClearInstrumentNamesButton"
            navigation.panel: root.navigation
            navigation.row: 0
            navigation.column: 0

            onClicked: {
                if (Boolean(root.model)) {
                    root.model.requestClearInstrumentNames()
                }
            }
        }

        StyledTextLabel {
            width: parent.width
            text: qsTrc("preferences", "Reprise auto-fills instrument (staff) and short names on future imports from the names you confirm "
                        + "on your scans. Clearing them only affects future imports -- it does not change any score you have already opened or saved.")
            opacity: 0.6
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }

    ComboBoxWithTitle {
        id: lyricsFontControl

        title: qsTrc("preferences", "Lyrics font")
        columnWidth: root.columnWidth

        model: root.fontFamilies
        currentIndex: root.fontFamilies.indexOf(Boolean(root.model) ? root.model.lyricsFontFace : "")

        navigationName: "LyricsFontFaceBox"
        navigationPanel: root.navigation
        navigationRow: 1
        navigationColumn: 0

        dropdownComp: Component {
            FontDropdown { }
        }

        onValueEdited: function(newIndex, newValue) {
            if (Boolean(root.model) && newIndex >= 0 && newIndex < root.fontFamilies.length) {
                root.model.lyricsFontFace = root.fontFamilies[newIndex]
            }
        }
    }

    IncrementalPropertyControlWithTitle {
        id: lyricsFontSizeControl

        title: qsTrc("preferences", "Lyrics font size")
        columnWidth: root.columnWidth
        control.width: 112

        control.decimals: 1
        control.step: 0.5
        minValue: 4
        maxValue: 50
        currentValue: Boolean(root.model) ? root.model.lyricsFontSize : 10

        //: Abbreviation of "points", used to specify a font size
        measureUnitsSymbol: qsTrc("global", "pt")

        navigation.name: "LyricsFontSizeControl"
        navigation.panel: root.navigation
        navigation.row: 2
        navigation.column: 0

        onValueEdited: function(newValue) {
            if (Boolean(root.model)) {
                root.model.lyricsFontSize = newValue
            }
        }
    }
}
