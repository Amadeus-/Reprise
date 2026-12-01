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

//! NOTE: B1 (0.19.0) -- the MULTI-LINE sibling of ConfirmField for the Confirm-the-basics dialog. A scanned subtitle is often
//! two lines ("for Baritone voice and Piano, / With optional Flute and Cello"); a single-line field flattened it and dropped
//! line 2 on edit. This uses a TextInputArea (TextArea-backed) so a multi-line value SHOWS and EDITS without flattening. Same
//! fixed-light styling as ConfirmField (white field + dark ink + light-gray "unset" placeholder) so it reads on the cream card
//! in both themes. Two-way contract: bind `value` to a model string (newlines preserved) and handle `edited(text)`.
RowLayout {
    id: root

    property string label: ""
    property alias value: area.currentText

    //! Same "unset" placeholder wording as ConfirmField; never written as data on Save.
    property string placeholder: qsTrc("reprise", "unset")

    //! Expose the inner area's NavigationControl so the dialog can give it a Tab order (A4).
    property alias navigation: area.navigation

    //! A4 (R2): expose the inner TextArea so the dialog can chain Qt-native KeyNavigation.tab/.backtab between fields.
    property alias textField: area.inputField

    //! Emitted on text change (the model short-circuits a same-value write, so a programmatic set can't loop).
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

    TextInputArea {
        id: area

        Layout.fillWidth: true

        //! Starts ~2 lines tall and grows with content so a 2-3 line subtitle is fully visible; Enter inserts a newline.
        initialHeight: 58
        resizeVerticallyWithText: true
        allowNewLineByEnter: true

        hint: root.placeholder

        onTextChanged: function(newTextValue) {
            root.edited(newTextValue)
        }

        //! Fixed-light styling to match the cream card (same overrides as ConfirmField), independent of the app theme.
        Binding { target: area.background; property: "color"; value: "#FFFFFF" }
        Binding { target: area.inputField; property: "color"; value: "#2A2E3F" }
        Binding { target: area.inputField; property: "placeholderTextColor"; value: "#B9B2A0" }
    }
}
