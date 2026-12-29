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

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

import Muse.Ui
import Muse.UiComponents

import MuseScore.Reprise

//! NOTE: Reprise PROOFING CORRECTION PANEL (0.31.1) -- the single right-column proofing dock that unifies what used to be
//! TWO KDDockWidgets-tabbed panels ("Full detail view" + "Correction keypad"). The user wanted the tab control to toggle
//! ONLY the TOP region (the magnifier <-> the keypad) while the "Timing problems" list stays PINNED below BOTH. So the
//! "tab" is now an IN-QML state toggle (root.topMode) driving a StackLayout, not a dock tab-group:
//!   [ toggle header: Full detail view | Correction keypad ]
//!   [ StackLayout top region: ProofingMagnifier (0)  /  CorrectionKeypad (1) ]
//!   [ persistent bottom: BadTimingNavigator -- identical and always visible under both toggle states ]
//! This keeps everything in Reprise QML: NO muse DockPanel-framework change, NO KDDock tab-group, and the old
//! second DockPanel (correctionKeypadPanel) is retired in NotationPage.qml. LIFETIME is still airtight: this panel is the
//! always-open proofingMagnifierPanel, so its StackLayout (which instantiates BOTH the magnifier and the keypad and only
//! shows one at a time) and the BadTimingNavigator below are never destroyed -- the navigator's model therefore stays
//! subscribed and re-walking the LIVE score across every cross-switch, exactly as when it was embedded in the magnifier.
//! REPRISE DIVERGENCE (src\reprise).
Item {
    id: root

    //! Reprise (0.31.1): addressable for the --test MCP so topMode (the top-region toggle) can be read/driven by objectName.
    objectName: "proofingCorrectionPanel"

    //! Supplied by the host DockPanel (NotationPage.qml). Forwarded down to all three children (magnifier, keypad, navigator).
    property NavigationSection navigationSection: null

    //! Which view occupies the TOP region: 0 = Full detail view (magnifier), 1 = Correction keypad. The toggle header sets
    //! it; the StackLayout reads it. The bottom Timing-problems list is independent of this and always shown.
    property int topMode: 0

    //! Panel backdrop behind the toggle header gap/margins (the magnifier, keypad and navigator paint their own surfaces).
    Rectangle {
        anchors.fill: parent
        color: ui.theme.backgroundPrimaryColor
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        //! TOP-REGION TOGGLE -- the in-QML replacement for the old dock tab-group. Two segmented FlatButtons; the active one
        //! lights via accentButton. Switching only changes which top view the StackLayout shows; the navigator below is
        //! untouched, so the Timing-problems list is identical under both states (the whole point of this refactor).
        RowLayout {
            Layout.fillWidth: true
            //! MUST be explicit: a nested layout type (RowLayout/StackLayout/...) defaults Layout.fillHeight to TRUE inside a
            //! ColumnLayout, so without this the toggle header would SHARE the fill space with the StackLayout below and grow
            //! to hundreds of px tall. Pinned false so it hugs its 30px preferred height and the StackLayout takes the rest.
            Layout.fillHeight: false
            Layout.leftMargin: 6
            Layout.rightMargin: 6
            Layout.topMargin: 6
            Layout.preferredHeight: 30
            spacing: 4

            FlatButton {
                Layout.fillWidth: true
                Layout.fillHeight: true
                minWidth: 0
                text: qsTrc("reprise", "Full detail view")
                accentButton: root.topMode === 0
                toolTipTitle: qsTrc("reprise", "Full detail view")
                toolTipDescription: qsTrc("reprise", "Show the magnified original scan of the selected note")
                onClicked: root.topMode = 0
            }

            FlatButton {
                Layout.fillWidth: true
                Layout.fillHeight: true
                minWidth: 0
                text: qsTrc("reprise", "Correction keypad")
                accentButton: root.topMode === 1
                toolTipTitle: qsTrc("reprise", "Correction keypad")
                toolTipDescription: qsTrc("reprise", "Show the pad of durations, dot, rest, tie, accidentals, tuplet and voices")
                onClicked: root.topMode = 1
            }
        }

        //! TOP REGION. StackLayout keeps BOTH children instantiated (their C++ models stay alive) and shows exactly one,
        //! so toggling is instant and nothing is re-created. Fills the space above the pinned navigator.
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.topMode

            ProofingMagnifier {
                navigationSection: root.navigationSection
            }

            CorrectionKeypad {
                navigationSection: root.navigationSection
            }
        }

        //! Hairline divider between the toggled top region and the pinned navigator -- shown only while the navigator is.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: ui.theme.strokeColor
            visible: timingSection.problemCount > 0
        }

        //! PERSISTENT BOTTOM: the Timing-problems worklist, pinned under BOTH toggle states. Same state-aware height as when
        //! it lived in the magnifier (line-1 always + line-2 when a row is expanded), capped at ~45% of the panel so the top
        //! region keeps the majority. Collapses to zero height (excluded from the layout) when the live score is clean.
        BadTimingNavigator {
            id: timingSection

            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: visible
                                    ? Math.round(Math.min(root.height * 0.45, Math.max(120, 44 + timingSection.contentHeight)))
                                    : 0
            visible: problemCount > 0

            navigationSection: root.navigationSection

            //! Reprise (0.31.1) #3: activating a problem row (click / double-click / chevron) ALSO flips the top region to
            //! the Correction keypad -- so the moment the user picks a timing problem (which selects its measure), the fix
            //! tools are right above it. The row's own select/navigate still happens; this only adds the top-region switch.
            onRowActivated: root.topMode = 1
        }
    }
}
