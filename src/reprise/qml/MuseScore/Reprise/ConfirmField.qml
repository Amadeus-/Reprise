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

    //>>> 0.21.3 TAB FIX (feedback dialog, SINGLE-LINE) -- opt-in Tab navigation, now MIRRORING the MultiLineConfirmField approach.
    //! Earlier (0.20.9-0.21.0) this drove Tab from the RowLayout WRAPPER's own Keys handlers (forward from onShortcutOverride,
    //! backward from onPressed). That lets Subject ORIGINATE a Tab, but the real GUI showed it CANNOT HOLD focus as a Tab
    //! DESTINATION: when a Tab lands here, the inner muse TextInputField's OWN Keys.onShortcutOverride runs FIRST and sets
    //! root.focus=false (defocuses ITSELF) BEFORE the wrapper's onPressed swallow can run, so focus bounces onto the first
    //! multi-line field -> Subject (and Description) get skipped and the backward cycle collapses. The multi-line sibling never
    //! had this problem because it hooks the inner editor's OWN shortcutOverride/pressed signals directly. FIX (same mechanism):
    //! connect extra slots to the inner TextField's OWN Keys.shortcutOverride + Keys.pressed imperatively in Component.onCompleted
    //! (a 2nd Keys.onShortcutOverride can't be declared on muse's object from here; the .connect() form is valid QML and runs
    //! AFTER muse's declared handler, so it can override event.accepted). The shortcutOverride slot drives BOTH directions and
    //! accepts (suppressing muse's nav-next/prev-panel); the pressed slot swallows any landed Tab/Backtab so Subject can both
    //! ORIGINATE a Tab and HOLD focus as a Tab destination. DEFAULT FALSE so ImportConfirmDialog -- the other ConfirmField user,
    //! which never sets tabNavigates -- is COMPLETELY UNAFFECTED (the slots no-op when false). REPRISE DIVERGENCE (src\reprise).
    property bool tabNavigates: false
    signal tabNext()
    signal tabPrev()

    function _innerShortcutOverride(event) {
        if (!root.tabNavigates) {
            return
        }

        if (event.key === Qt.Key_Tab && !(event.modifiers & Qt.ShiftModifier)) {
            root.tabNext()
            event.accepted = true
        } else if (event.key === Qt.Key_Backtab || (event.key === Qt.Key_Tab && (event.modifiers & Qt.ShiftModifier))) {
            root.tabPrev()
            event.accepted = true
        }
    }

    function _innerPressed(event) {
        if (!root.tabNavigates) {
            return
        }

        //! Swallow a landed Tab/Backtab KeyPress (a Tab that moved focus INTO this field from a sibling's nav, delivered as a
        //! normal KeyPress once the originating control accepted its ShortcutOverride) so it neither types a tab char nor advances.
        if (event.key === Qt.Key_Tab || event.key === Qt.Key_Backtab) {
            event.accepted = true
        }
    }

    Component.onCompleted: {
        //! Connect extra slots to the inner TextField's OWN Keys signals -- the one item guaranteed to see the Tab FIRST (focus
        //! item), so we can both drive nav AND keep focus when a Tab LANDS here. The wrapper's declared Keys handlers are dead as
        //! a destination (the inner field self-defocuses first); see the note above.
        field.inputField.Keys.shortcutOverride.connect(root._innerShortcutOverride)
        field.inputField.Keys.pressed.connect(root._innerPressed)
    }
    //<<< 0.21.3 TAB FIX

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
