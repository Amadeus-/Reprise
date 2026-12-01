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

//! NOTE: Reusable labeled, FIXED-LIGHT text input for the 0.19.0 "Confirm the basics" dialog's cream card. The dialog is a
//! theme-independent light card, so this overrides TextInputField's theme-driven colours (which would otherwise render a dark
//! box with light text on the cream surface in dark mode) to a white field + card-stroke border + dark ink text in BOTH themes.
//! Two-way binding contract: bind `value` to a model Q_PROPERTY and handle `edited(text)` to write it straight back (e.g.
//! value: confirmModel.title; onEdited: confirmModel.title = text). Edits emit on every keystroke (onTextEdited), so the model
//! stays the live source of truth for what the user confirmed.
RowLayout {
    id: root

    property string label: ""
    property alias value: field.currentText

    //! A4: expose the inner input's muse NavigationControl so the dialog can give each field a Tab order (navigation.panel +
    //! navigation.order), making Tab move focus between the text fields.
    property alias navigation: field.navigation

    //! A4 (R2): expose the inner TextField so the dialog can chain Qt-native KeyNavigation.tab/.backtab between fields (the
    //! muse NavigationPanel alone only re-highlighted the current field). activeFocusOnTab is enabled so Tab reaches it.
    property alias textField: field.inputField

    //! Consistent light-gray "unset" placeholder for EVERY empty text field (the user's wording), visibly distinct from a real
    //! typed value and NEVER written as data on Save. One wording for all fields; callers do not override it.
    property string placeholder: qsTrc("reprise", "unset")

    //! Emitted on a USER edit only (not on a programmatic value change), so writing back can never feed a binding loop.
    signal edited(string text)

    spacing: 12

    StyledTextLabel {
        Layout.preferredWidth: 150
        Layout.alignment: Qt.AlignTop
        Layout.topMargin: 6

        text: root.label
        color: "#8A8370"   // inkMuted
        font: ui.theme.bodyFont
        horizontalAlignment: Text.AlignLeft
    }

    TextInputField {
        id: field

        Layout.fillWidth: true

        hint: root.placeholder

        onTextEdited: function(newTextValue) {
            root.edited(newTextValue)
        }

        //! Fixed-light styling to match the cream card, independent of the app theme: a white field with dark ink text, and a
        //! light-gray placeholder so the "unset" hint reads as obviously-not-a-value in both themes. The subtle stroke border
        //! reads fine on white, so it is left as-is.
        Binding { target: field.background; property: "color"; value: "#FFFFFF" }
        Binding { target: field.inputField; property: "color"; value: "#2A2E3F" }
        Binding { target: field.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
    }
}
