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

import Muse.Ui
import Muse.UiComponents

//! NOTE: Reprise's OCR language-pack manager, shown on the Reprise Preferences page below the Audiveris recognition
//! settings. It replaces the old standalone-Tesseract UI (the Tesseract OCR engine ships bundled inside Audiveris;
//! Reprise ships + manages its training data). Lets the user pick the default OCR language, see which language packs
//! are installed in Reprise's own tessdata folder, update or remove them, and add new ones -- each add/update is an
//! explicit, on-demand download (no background fetch). Everything delegates to the ReprisePreferencesModel, which in
//! turn drives the shared ILanguagePackService (the same code path the MCP helpers use).
BaseSection {
    id: root

    title: qsTrc("preferences", "Text recognition")

    navigation.direction: NavigationPanel.Both

    //! Tighten the heading->first-control gap. BaseSection (the shared prefs base) is a Column whose spacing (18px) is
    //! the only gap between the section title and its content; overriding spacing HERE on the instance tightens that gap
    //! app-side without touching the shared muse/appshell BaseSection. 12px matches the dense feel of the slimmed h:24
    //! controls on this page. ⚠ SAME VALUE in RepriseRecognitionSection + RepriseImportStylingSection.
    spacing: 12

    //! The ReprisePreferencesModel instance, supplied by the page.
    property var model: null

    //! Parsed [{code, name}] arrays, (re)built by reload() from the model's JSON. installed drives the default-language
    //! dropdown + the installed list; available drives the "Add language..." picker.
    property var installedPacks: []
    property var availablePacks: []

    //! The code currently selected in the "Add language..." picker (empty until one is chosen / when none are left).
    property string pendingAddCode: ""

    //! A transient status line under the controls (e.g. "Downloading French...", or an error). busy disables the
    //! action buttons + shows the in-progress note while a (blocking) download runs.
    property string statusText: ""
    property bool statusIsError: false
    property bool busy: false

    //! Slim sizing for the in-page Reprise-Prefs action buttons: a tighter height + horizontal padding than the muse
    //! FlatButton default (30px tall, 16px side margins) so the whole Reprise preferences page reads dense/consistent.
    //! Applied app-side only -- muse's FlatButton stays untouched (the footer OK/Cancel/Reset keep the muse-standard
    //! size). ⚠ SAME VALUES must be kept in RepriseRecognitionSection.qml + RepriseImportStylingSection.qml (24 / 10) so
    //! every in-page button matches -- these Reprise sections already each redeclare their own helpers (TextMetrics etc.)
    //! rather than share via the common BaseSection, so this follows that existing per-section-duplication convention.
    readonly property int tightButtonHeight: 24
    readonly property int tightButtonMargins: 10

    //! {text, value} model for the default-language dropdown: only INSTALLED packs can be the default. Never empty --
    //! falls back to English so the control always has a selection.
    readonly property var defaultLanguageModel: {
        var out = []
        for (var i = 0; i < root.installedPacks.length; ++i) {
            out.push({ "text": root.installedPacks[i].name, "value": root.installedPacks[i].code })
        }
        if (out.length === 0) {
            out.push({ "text": qsTrc("preferences", "English"), "value": "eng" })
        }
        return out
    }

    //! {text, value} model for the "Add language..." picker (available, not-yet-installed packs).
    readonly property var availableLanguageModel: {
        var out = []
        for (var i = 0; i < root.availablePacks.length; ++i) {
            out.push({ "text": root.availablePacks[i].name, "value": root.availablePacks[i].code })
        }
        return out
    }

    //! (Re)read the installed + available packs from the model and refresh the derived lists + the add-picker default.
    function reload() {
        if (!root.model) {
            return
        }

        try {
            root.installedPacks = JSON.parse(root.model.installedPacksJson())
        } catch (e) {
            root.installedPacks = []
        }

        try {
            root.availablePacks = JSON.parse(root.model.availablePacksJson())
        } catch (e2) {
            root.availablePacks = []
        }

        root.pendingAddCode = root.availablePacks.length > 0 ? root.availablePacks[0].code : ""
    }

    //! Set the transient status line. A non-empty status shows immediately and (re)starts the auto-dismiss timer so it
    //! clears after ~4s; a new status before then restarts the timer, giving each message its full window. Clearing to
    //! empty (hides the line) also stops the pending timer.
    function setStatus(text, isError) {
        root.statusText = text
        root.statusIsError = isError

        statusClearTimer.stop()
        if (Boolean(text)) {
            statusClearTimer.restart()
        }
    }

    //! Auto-dismiss for the transient status line: clears it ~4s after the last setStatus(), hiding the line.
    Timer {
        id: statusClearTimer
        interval: 4000
        repeat: false
        onTriggered: {
            root.statusText = ""
            root.statusIsError = false
        }
    }

    //! Shared add/update entry point: run the blocking download, then refresh. An empty return means success.
    function runAddOrUpdate(code, friendlyName) {
        if (!root.model || !Boolean(code)) {
            return
        }

        root.busy = true
        root.setStatus(qsTrc("preferences", "Downloading %1...").arg(friendlyName), false)

        var err = root.model.addOrUpdateLanguage(code)

        root.busy = false
        if (Boolean(err)) {
            root.setStatus(err, true)
        } else {
            root.setStatus(qsTrc("preferences", "%1 is ready.").arg(friendlyName), false)
        }

        root.reload()
    }

    function runRemove(code, friendlyName) {
        if (!root.model || !Boolean(code)) {
            return
        }

        var err = root.model.removeLanguage(code)
        if (Boolean(err)) {
            root.setStatus(err, true)
        } else {
            root.setStatus(qsTrc("preferences", "%1 removed.").arg(friendlyName), false)
        }

        root.reload()
    }

    //! Shared measuring helpers used to size the language dropdowns to their content rather than an arbitrary fixed
    //! width: the widest listed option (measured in the body font) plus the StyledDropdown chrome -- its 12px left
    //! margin, 6px icon spacing, the chevron glyph, and 8px right margin (26px fixed). This mirrors how muse sizes its
    //! own compact preference controls. The language lists change as packs are added/removed, so the widths are
    //! recomputed whenever the derived models change (an installed font-family-style arbitrary list is NOT measured --
    //! these are short language names, so measuring keeps the control exactly as wide as the longest one needs).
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

    property int defaultLanguageDropdownWidth: 0
    property int addLanguageDropdownWidth: 0

    //! Width that fits the widest {text, value} option plus the fixed StyledDropdown chrome (26px + the chevron glyph).
    function dropdownContentWidth(options) {
        var textWidth = 0
        for (var i = 0; i < options.length; ++i) {
            optionMetrics.text = options[i].text
            textWidth = Math.max(textWidth, optionMetrics.advanceWidth)
        }
        return Math.ceil(textWidth) + Math.ceil(chevronMetrics.advanceWidth) + 26
    }

    function recomputeDropdownWidths() {
        root.defaultLanguageDropdownWidth = root.dropdownContentWidth(root.defaultLanguageModel)
        root.addLanguageDropdownWidth = root.dropdownContentWidth(root.availableLanguageModel)
    }

    onDefaultLanguageModelChanged: root.recomputeDropdownWidths()
    onAvailableLanguageModelChanged: root.recomputeDropdownWidths()
    Component.onCompleted: root.recomputeDropdownWidths()

    //! ===== Default language =====
    //! Label + dropdown + hint inline on one row (there is plenty of horizontal room), matching muse's native inline
    //! label+control+hint form rows rather than stacking the label above the dropdown.
    Row {
        width: parent.width
        spacing: root.columnSpacing

        StyledTextLabel {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTrc("preferences", "Default language")
            horizontalAlignment: Text.AlignLeft
        }

        StyledDropdown {
            id: defaultLanguageDropdown

            width: root.defaultLanguageDropdownWidth
            //! Slim to match the in-page h:24 buttons (StyledDropdown's default is 30px tall). height is a plain root
            //! property on the muse StyledDropdown whose content fills it, so this is overridable app-side (no muse edit).
            height: root.tightButtonHeight
            anchors.verticalCenter: parent.verticalCenter

            enabled: !root.busy

            model: root.defaultLanguageModel
            currentIndex: {
                var idx = indexOfValue(root.model ? root.model.ocrLanguage : "eng")
                return idx >= 0 ? idx : 0
            }

            navigation.name: "DefaultLanguageDropdown"
            navigation.panel: root.navigation
            navigation.row: 0
            navigation.column: 0

            onActivated: function(index, value) {
                if (root.model) {
                    root.model.ocrLanguage = value
                }
            }
        }

        StyledTextLabel {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTrc("preferences", "Used by default when you import a scan")
            opacity: 0.6
            horizontalAlignment: Text.AlignLeft
        }
    }

    //! Within-section SUB-divider between "Default language" and the installed-packs management below. Deliberately
    //! distinct from the full-width top-level section separators (SeparatorLine, between Recognition | Text recognition |
    //! Imported scores): SHORTER (half the pane width, left-aligned) AND lighter (lower opacity), so it reads as a gentle
    //! within-section divider rather than a section boundary. Kept because it usefully groups the default-picker apart
    //! from the installed-packs table. A plain Rectangle rather than SeparatorLine, which force-anchors to full width.
    Rectangle {
        width: Math.round(parent.width * 0.5)
        height: 1
        color: ui.theme.strokeColor
        opacity: 0.45
    }

    //! ===== Installed packs =====
    Column {
        width: parent.width
        spacing: 8

        StyledTextLabel {
            text: qsTrc("preferences", "Installed languages")
            horizontalAlignment: Text.AlignLeft
        }

        //! Aligned installed-languages table. A GridLayout (4 columns: name | status | Update | Remove) sizes each
        //! column to its widest cell and keeps every row aligned regardless of how many languages are installed -- the
        //! previous per-row Row{} delegates sized to their own content, so with many languages the status + buttons went
        //! ragged. One Repeater per column drives the rows via explicit Layout.row/Layout.column (index = row), so the
        //! cells of a given language line up across all four columns. The English (baseline/default) row's Remove cell
        //! is simply left empty (the button is hidden) -- the other rows' Remove buttons still define column 4's width,
        //! so the empty cell does not break alignment.
        GridLayout {
            id: installedGrid

            //! Inset the whole grid under its "Installed languages" heading so the language rows read as a CHILD of the
            //! heading rather than starting flush with it. 16px is muse's native sub-content indent (ExtensionsApiDump,
            //! CommandListPanel, ThemeSample all inset a sub-block by 16). The parent is a QtQuick Column positioner, which
            //! drives only the y of its children and leaves x free, so a plain x offset shifts the ENTIRE grid right while
            //! the internal 4-column alignment is untouched (Layout.leftMargin would be inert here -- the parent is a
            //! Column, not a Layout). The "Installed languages" / "Add a language" HEADING labels are left un-indented.
            x: 16

            columns: 4
            columnSpacing: root.columnSpacing
            rowSpacing: 8

            //! Column 1 -- language name.
            Repeater {
                model: root.installedPacks

                delegate: StyledTextLabel {
                    required property var modelData
                    required property int index

                    Layout.row: index
                    Layout.column: 0
                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter

                    text: modelData.name
                    horizontalAlignment: Text.AlignLeft
                }
            }

            //! Column 2 -- installed status ("Installed" / "Installed (default)").
            Repeater {
                model: root.installedPacks

                delegate: StyledTextLabel {
                    required property var modelData
                    required property int index

                    readonly property bool isDefault: Boolean(root.model) && modelData.code === root.model.ocrLanguage

                    Layout.row: index
                    Layout.column: 1
                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter

                    text: isDefault ? qsTrc("preferences", "Installed (default)") : qsTrc("preferences", "Installed")
                    opacity: 0.6
                    horizontalAlignment: Text.AlignLeft
                }
            }

            //! Column 3 -- Update.
            Repeater {
                model: root.installedPacks

                delegate: FlatButton {
                    required property var modelData
                    required property int index

                    Layout.row: index
                    Layout.column: 2
                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                    Layout.preferredHeight: root.tightButtonHeight

                    text: qsTrc("preferences", "Update")
                    //! Size to the label + slim padding, not the FlatButton 132px text-button floor / 30px default size.
                    minWidth: 0
                    margins: root.tightButtonMargins
                    enabled: !root.busy

                    navigation.name: "UpdateLanguage_" + modelData.code
                    navigation.panel: root.navigation
                    navigation.row: 1 + index
                    navigation.column: 1

                    onClicked: root.runAddOrUpdate(modelData.code, modelData.name)
                }
            }

            //! Column 4 -- Remove (hidden for the bundled English baseline and the current default language; the cell
            //! stays empty so the remaining rows keep column 4 aligned).
            Repeater {
                model: root.installedPacks

                delegate: FlatButton {
                    required property var modelData
                    required property int index

                    readonly property bool isBaseline: modelData.code === "eng"
                    readonly property bool isDefault: Boolean(root.model) && modelData.code === root.model.ocrLanguage

                    Layout.row: index
                    Layout.column: 3
                    Layout.alignment: Qt.AlignLeft | Qt.AlignVCenter
                    Layout.preferredHeight: root.tightButtonHeight

                    text: qsTrc("preferences", "Remove")
                    //! Size to the label + slim padding, not the FlatButton 132px text-button floor / 30px default size.
                    minWidth: 0
                    margins: root.tightButtonMargins

                    //! English is the bundled baseline and the current default language cannot be removed.
                    visible: !isBaseline && !isDefault
                    enabled: !root.busy

                    navigation.name: "RemoveLanguage_" + modelData.code
                    navigation.panel: root.navigation
                    navigation.row: 1 + index
                    navigation.column: 2

                    onClicked: root.runRemove(modelData.code, modelData.name)
                }
            }
        }
    }

    //! ===== Add a language =====
    Column {
        width: parent.width
        spacing: 6

        StyledTextLabel {
            text: qsTrc("preferences", "Add a language")
            horizontalAlignment: Text.AlignLeft
        }

        //! Inset the picker+Add row under the "Add a language" heading by the SAME 16px as the installed-languages grid,
        //! so this sub-section's content reads as a child of its heading too (heading label stays at the margin). These
        //! are Column children, so a plain x offset shifts them; width is trimmed by the same 16 to keep the right edge
        //! aligned with the un-indented content above (a clean indented block, not a right-bleeding one).
        Row {
            x: 16
            width: parent.width - 16
            spacing: root.columnSpacing

            visible: root.availablePacks.length > 0

            StyledDropdown {
                id: addLanguageDropdown

                width: root.addLanguageDropdownWidth
                //! Slim to match the in-page h:24 buttons (see note on defaultLanguageDropdown).
                height: root.tightButtonHeight
                anchors.verticalCenter: parent.verticalCenter

                enabled: !root.busy

                model: root.availableLanguageModel
                currentIndex: {
                    var idx = indexOfValue(root.pendingAddCode)
                    return idx >= 0 ? idx : 0
                }

                navigation.name: "AddLanguageDropdown"
                navigation.panel: root.navigation
                navigation.row: 100
                navigation.column: 0

                onActivated: function(index, value) {
                    root.pendingAddCode = value
                }
            }

            FlatButton {
                anchors.verticalCenter: parent.verticalCenter

                text: qsTrc("preferences", "Add")
                accentButton: true
                //! Size to the label + slim padding, not the FlatButton 132px text-button floor / 30px default size --
                //! kept consistent with the Update/Remove buttons in the installed-languages table above.
                minWidth: 0
                margins: root.tightButtonMargins
                height: root.tightButtonHeight
                enabled: !root.busy && Boolean(root.pendingAddCode)

                navigation.name: "AddLanguageButton"
                navigation.panel: root.navigation
                navigation.row: 100
                navigation.column: 1

                onClicked: {
                    var name = addLanguageDropdown.currentText
                    root.runAddOrUpdate(root.pendingAddCode, name)
                }
            }
        }

        StyledTextLabel {
            x: 16
            width: parent.width - 16
            visible: root.availablePacks.length === 0
            text: qsTrc("preferences", "All available languages are installed.")
            opacity: 0.6
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
        }
    }

    //! Transient status / progress line (downloading, ready, or an error). Indented +16 like the rest of the "Add a
    //! language" sub-section content it reports on, so it sits under that heading rather than flush at the margin.
    StyledTextLabel {
        x: 16
        width: parent.width - 16
        visible: Boolean(root.statusText)
        text: root.statusText
        color: ui.theme.fontColor
        opacity: root.statusIsError ? 1.0 : 0.7
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
    }

    //! Info line: packs use the legacy OCR model Reprise needs; adding or updating needs an internet connection.
    //! Indented +16 like the rest of the "Add a language" sub-section content, so it sits under that heading.
    StyledTextLabel {
        x: 16
        width: parent.width - 16
        text: qsTrc("preferences", "Language packs are downloaded from the Tesseract project. Adding or updating a language needs an internet connection; English works offline out of the box.")
        opacity: 0.6
        horizontalAlignment: Text.AlignLeft
        wrapMode: Text.WordWrap
    }
}
