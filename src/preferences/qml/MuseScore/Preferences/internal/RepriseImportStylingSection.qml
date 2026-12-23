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

    //! Standard (Word-style) point sizes the lyrics-font-size dropdown offers (default 10). The stored key
    //! reprise/import/lyricsFontSize is a double (pt); these whole-number values map cleanly to/from it (JS has a single
    //! number type, so 10 === 10.0). A user pick writes the chosen size straight back through model.lyricsFontSize.
    readonly property var lyricsFontSizeOptions: [
        { text: "8", value: 8 },
        { text: "9", value: 9 },
        { text: "10", value: 10 },
        { text: "11", value: 11 },
        { text: "12", value: 12 },
        { text: "14", value: 14 },
        { text: "16", value: 16 },
        { text: "18", value: 18 },
        { text: "20", value: 20 },
        { text: "22", value: 22 },
        { text: "24", value: 24 },
        { text: "26", value: 26 },
        { text: "28", value: 28 },
        { text: "36", value: 36 },
        { text: "48", value: 48 },
        { text: "72", value: 72 }
    ]

    //! Clamp a stored (possibly legacy / free-form) lyrics font size to the nearest listed point size, so a non-listed
    //! stored value displays as its closest dropdown entry rather than leaving the control blank. The stored preference
    //! key keeps its raw double value until the user explicitly picks a size; this only affects what is shown.
    function snapLyricsFontSize(value) {
        var best = root.lyricsFontSizeOptions[0].value
        var bestDist = Math.abs(value - best)
        for (var i = 1; i < root.lyricsFontSizeOptions.length; ++i) {
            var dist = Math.abs(value - root.lyricsFontSizeOptions[i].value)
            if (dist < bestDist) {
                bestDist = dist
                best = root.lyricsFontSizeOptions[i].value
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

    property int lyricsFontSizeDropdownWidth: 0

    //! Width that fits the widest {text, value} option plus the fixed StyledDropdown chrome (26px + the chevron glyph).
    function dropdownContentWidth(options) {
        var textWidth = 0
        for (var i = 0; i < options.length; ++i) {
            optionMetrics.text = options[i].text
            textWidth = Math.max(textWidth, optionMetrics.advanceWidth)
        }
        return Math.ceil(textWidth) + Math.ceil(chevronMetrics.advanceWidth) + 26
    }

    //! The listed sizes are static, so the width is measured once the fonts are available.
    Component.onCompleted: {
        root.lyricsFontSizeDropdownWidth = root.dropdownContentWidth(root.lyricsFontSizeOptions)
    }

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

    //! Lyrics font size: a dropdown of standard (Word-style) point sizes (default 10), not a free-form spinbox. The label
    //! and its dropdown are left-grouped (the label sizes to its text and the dropdown sits right beside it). A legacy /
    //! non-listed stored size displays as its nearest listed entry via snapLyricsFontSize(); a user pick writes the chosen
    //! size back through model.lyricsFontSize (whose setter keeps the existing default-10 no-op gate).
    Row {
        spacing: root.columnSpacing

        StyledTextLabel {
            anchors.verticalCenter: parent.verticalCenter

            text: qsTrc("preferences", "Lyrics font size")
            horizontalAlignment: Text.AlignLeft
        }

        StyledDropdown {
            id: lyricsFontSizeDropdown

            anchors.verticalCenter: parent.verticalCenter
            width: root.lyricsFontSizeDropdownWidth

            model: root.lyricsFontSizeOptions

            currentIndex: indexOfValue(root.snapLyricsFontSize(Boolean(root.model) ? root.model.lyricsFontSize : 10))

            navigation.name: "LyricsFontSizeControl"
            navigation.panel: root.navigation
            navigation.row: 2
            navigation.column: 0

            onActivated: function(index, value) {
                if (Boolean(root.model)) {
                    root.model.lyricsFontSize = value
                }
            }
        }
    }
}
