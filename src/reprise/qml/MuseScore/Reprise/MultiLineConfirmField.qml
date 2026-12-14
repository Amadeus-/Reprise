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

    //>>> 0.21.3 TAB FIX (feedback dialog, MULTI-LINE) -- opt-in Tab navigation. This is the multi-line counterpart of the
    //! ConfirmField fix, but the mechanism differs because of the inner editor's nesting (traced by a headless MCP self-test,
    //! 2026-12-10). ConfirmField's inner TextInputField sits in a plain RowLayout, so its declined forward-Tab ShortcutOverride
    //! bubbles out to the wrapper, where a Keys handler drives nav. Here the inner muse TextInputArea nests its TextArea inside a
    //! ScrollView/Flickable, and that layer EATS the bubbling event: a Keys handler on this RowLayout wrapper -- OR on the
    //! TextInputArea FocusScope root -- NEVER fires for forward Tab (verified: log-only probes there stayed silent). Two more
    //! findings from the trace: (1) on this TextArea BOTH forward Tab AND backward Shift+Tab are DISALLOWED shortcut-overrides
    //! (its ShortcutOverrideModel.directionKeysForOverride = All), so the inner field declines and defocuses itself for BOTH, and
    //! BOTH surface as ShortcutOverride (not as an onPressed KeyPress like single-line backward); (2) Keys.forwardTo does NOT
    //! forward ShortcutOverride at all (only KeyPress/KeyRelease), so it can't catch forward Tab either. The ONLY point that
    //! reliably sees both directions is the inner TextArea's OWN Keys.shortcutOverride signal -- so we connect an extra slot to it
    //! imperatively (a second Keys.onShortcutOverride can't be declared on muse's object from here). That slot drives BOTH
    //! directions and accepts the event (to suppress muse's nav-next/prev-panel shortcut). A connected Keys.pressed slot swallows
    //! any landed Tab/Backtab KeyPress (when a Tab LANDS on this field from a sibling's nav) so it never inserts a tab char or
    //! re-advances. DEFAULT FALSE so any other user of this field is UNAFFECTED. REPRISE DIVERGENCE (src\reprise).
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
        //! Connect extra slots to the inner TextArea's OWN Keys signals -- the one item guaranteed to see both the forward and
        //! backward Tab first (the wrapper/FocusScope-root handlers are dead here; see the note above).
        area.inputField.Keys.shortcutOverride.connect(root._innerShortcutOverride)
        area.inputField.Keys.pressed.connect(root._innerPressed)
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
