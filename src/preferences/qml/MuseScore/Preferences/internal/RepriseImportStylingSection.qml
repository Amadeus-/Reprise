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

    //! Tighten the heading->first-control gap (override BaseSection's 18px Column spacing app-side; no muse-base edit).
    //! ⚠ SAME VALUE in RepriseRecognitionSection + RepriseTextRecognitionSection.
    spacing: 12

    property var model: null

    //! Slim sizing for the in-page Reprise-Prefs action buttons (here: Clear remembered instrument names) -- a tighter
    //! height + horizontal padding than the muse FlatButton default (30px tall, 16px side margins) so the whole Reprise
    //! preferences page reads dense/consistent. Applied app-side only (muse FlatButton untouched). ⚠ SAME VALUES as
    //! RepriseTextRecognitionSection + RepriseRecognitionSection (24 / 10) so every in-page button matches.
    readonly property int tightButtonHeight: 24
    readonly property int tightButtonMargins: 10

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

    //! Shared label-column width for the two lyrics rows (font family + font size). Both labels sit in a column this
    //! wide so their dropdowns line up at the same x right after a single standard gap -- a proper 2-column form rather
    //! than the old wide 208px title column that stranded the font-family dropdown far to the right. Measured from the
    //! longer of the two translated labels (+ 4px pad) once the fonts are available.
    property int labelColumnWidth: 0

    //! Width that fits the widest {text, value} option plus the fixed StyledDropdown chrome (26px + the chevron glyph).
    function dropdownContentWidth(options) {
        var textWidth = 0
        for (var i = 0; i < options.length; ++i) {
            optionMetrics.text = options[i].text
            textWidth = Math.max(textWidth, optionMetrics.advanceWidth)
        }
        return Math.ceil(textWidth) + Math.ceil(chevronMetrics.advanceWidth) + 26
    }

    //! Width that fits the widest of the given label strings (measured in the body font).
    function measureLabelWidth(texts) {
        var w = 0
        for (var i = 0; i < texts.length; ++i) {
            optionMetrics.text = texts[i]
            w = Math.max(w, Math.ceil(optionMetrics.advanceWidth))
        }
        return w
    }

    //! The listed sizes + label texts are static, so the widths are measured once the fonts are available.
    Component.onCompleted: {
        root.lyricsFontSizeDropdownWidth = root.dropdownContentWidth(root.lyricsFontSizeOptions)
        root.labelColumnWidth = root.measureLabelWidth([lyricsFontLabel.text, lyricsFontSizeLabel.text]) + 4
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
            //! Slim to match the other in-page Reprise-Prefs buttons (not the muse 30px default). In a plain Column
            //! (not a Layout), so set height directly rather than Layout.preferredHeight.
            minWidth: 0
            margins: root.tightButtonMargins
            height: root.tightButtonHeight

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

    //! Lyrics font (family): a FontDropdown of the curated font-family list. The label sits in the shared
    //! labelColumnWidth column so its dropdown lines up with the font-size dropdown below (one 2-column form, a single
    //! standard gap -- no stranded far-right control). Replaces the former ComboBoxWithTitle, whose wide 208px title
    //! column pushed this dropdown far to the right and out of line with its sibling row.
    Row {
        spacing: root.columnSpacing

        StyledTextLabel {
            id: lyricsFontLabel

            anchors.verticalCenter: parent.verticalCenter
            width: root.labelColumnWidth

            text: qsTrc("preferences", "Lyrics font")
            horizontalAlignment: Text.AlignLeft
        }

        FontDropdown {
            id: lyricsFontDropdown

            anchors.verticalCenter: parent.verticalCenter
            //! The family list holds font names, so keep this ~208 wide (unlike the short, measured size dropdown).
            width: root.columnWidth
            //! Slim to match the in-page h:24 buttons. FontDropdown derives from the muse StyledDropdown, whose height is
            //! an overridable root property (default 30px), so this needs no muse edit.
            height: root.tightButtonHeight

            //! Show blank (not the "--" indeterminate placeholder) when the stored face is not in the list, as the
            //! former ComboBoxWithTitle did.
            indeterminateText: ""

            model: root.fontFamilies
            currentIndex: root.fontFamilies.indexOf(Boolean(root.model) ? root.model.lyricsFontFace : "")

            navigation.name: "LyricsFontFaceBox"
            navigation.panel: root.navigation
            navigation.row: 1
            navigation.column: 0

            onActivated: function(index, value) {
                if (Boolean(root.model) && index >= 0 && index < root.fontFamilies.length) {
                    root.model.lyricsFontFace = root.fontFamilies[index]
                }
            }
        }
    }

    //! Lyrics font size: a dropdown of standard (Word-style) point sizes (default 10), not a free-form spinbox. Its label
    //! sits in the same shared labelColumnWidth column as the font-family row above, so the two dropdowns align (a proper
    //! 2-column form). A legacy / non-listed stored size displays as its nearest listed entry via snapLyricsFontSize(); a
    //! user pick writes the chosen size back through model.lyricsFontSize (whose setter keeps the default-10 no-op gate).
    Row {
        spacing: root.columnSpacing

        StyledTextLabel {
            id: lyricsFontSizeLabel

            anchors.verticalCenter: parent.verticalCenter
            width: root.labelColumnWidth

            text: qsTrc("preferences", "Lyrics font size")
            horizontalAlignment: Text.AlignLeft
        }

        StyledDropdown {
            id: lyricsFontSizeDropdown

            anchors.verticalCenter: parent.verticalCenter
            width: root.lyricsFontSizeDropdownWidth
            //! Slim to match the in-page h:24 buttons (see note on lyricsFontDropdown).
            height: root.tightButtonHeight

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
