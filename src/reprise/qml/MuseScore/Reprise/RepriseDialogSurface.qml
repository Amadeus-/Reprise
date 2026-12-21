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

//! NOTE: 0.21.10 Reprise FLOATING-SURFACE CHROME. The shared card host for Reprise's four frameless dialogs (Confirm / Feedback
//! / Progress / Error). Each of those is a frameless StyledDialogView whose cream card used to fill the whole translucent window
//! edge-to-edge, so it bled into the same-colored Reprise shell behind it (no elevation, no edge). This component gives the card
//! a Material-style elevation DROP SHADOW + a rounded 1px HAIRLINE stroke so it reads as a floating surface.
//!
//! HOW IT WORKS WITH THE BASE DIALOG (muse untouched): the dialog sets StyledDialogView.margins to ~20 so the frameless window
//! grows a transparent GUTTER around the content (the window is per-pixel-alpha), and neutralizes the base contentBackground to
//! transparent + border 0 (via a Binding on the exposed `background` alias) so that gutter is actually see-through. This surface
//! fills the inset contentBody; its shadow (muse's StyledRectangularShadow, already in the Muse.UiComponents import) draws into
//! that gutter, and its card clips the dialog's header/body/footer to the rounded corners. The base's own StyledRectangularShadow
//! stays clipped (it is anchored to the full-window contentBackground, so its ring lands at/outside the window edge -> invisible),
//! which is exactly why the dialogs showed no shadow before. The shadow is SHADER-based, so it is verified only in the real GUI.
//!
//! The shadow + card are assigned to this Item's own `data` list EXPLICITLY, so they are NOT routed through the default-property
//! alias (which targets the inner cardContent) -- user content (the dialog's ColumnLayout) goes into cardContent and is clipped
//! to the card; the shadow + card themselves are real children of the root. REPRISE DIVERGENCE (src\reprise).
Item {
    id: root

    //! Default slot: the dialog's header/body/footer column goes here, inside (and clipped by) the rounded card.
    default property alias content: cardContent.data

    //! Shared brand palette (folded out of the individual dialogs; all four use the same cream card + hairline).
    property color cardColor: "#FBF9F3"
    property color strokeColor: "#E4DCC8"
    property real cardRadius: 8

    data: [
        //! 0.21.14 #3: a TIGHT, DIRECTIONAL (below-weighted) OS-style drop shadow, NOT an all-around halo. 0.21.13's blur 6 /
        //! offset.y 3 still read as a soft glow wrapping the card on every side (user-reported), because the 6px blur reached
        //! ~3px ABOVE the top edge. Now offset.y (4) EXCEEDS the blur (3), so the shadow's top tucks UNDER the card (no top
        //! halo) and the weight falls DOWNWARD: it extends ~offset.y+blur = ~7px below, only ~blur = ~3px to the sides, and ~0
        //! above -- a contained vertical drop like a standard window shadow. spread 0 keeps RectangularShadow's rect equal to
        //! the card (RectangularShadow's spread is symmetric, so directionality comes from offset.y > blur, not spread). Alpha
        //! nudged 0.22 -> 0.30 so the slimmer shadow still separates the card from the same-coloured shell. INSTANCE overrides
        //! of the inherited RectangularShadow params (muse\ StyledRectangularShadow stays byte-pristine). Shader-based, so the
        //! weight is confirmed in the real GUI, never from a headless grab. REPRISE DIVERGENCE (src\reprise).
        StyledRectangularShadow {
            anchors.fill: card
            radius: card.radius

            offset.x: 0
            offset.y: 4
            blur: 3
            spread: 0
            color: Qt.rgba(0.0, 0.0, 0.0, 0.30)
        },

        Rectangle {
            id: card

            anchors.fill: parent

            radius: root.cardRadius
            clip: true
            color: root.cardColor
            border.width: 1
            border.color: root.strokeColor

            Item {
                id: cardContent
                anchors.fill: parent
            }
        }
    ]
}
