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

//! NOTE: Reprise CORRECTION KEYPAD (0.31.0) -- a Sibelius/PhotoScore-style on-screen pad of clickable buttons that CORRECT the
//! current score selection against the original scan, sitting in the right proofing column beneath the "Full detail view"
//! magnifier + bad-timing navigator. Each button dispatches an EXISTING muse note-entry command id onto the live selection
//! (the navigator already selects the problem measure; the user clicks the wrong note, then the correct duration/dot/accidental
//! here). It adds NO editing logic and NEVER enters note-input mode: APPLY-TO-SELECTION only, one undo step per click, so it
//! stays faithful-to-Audiveris -- there is deliberately NO "auto-fix / re-bar measure" button. Styling matches
//! BadTimingNavigator: the neutral interactive backgroundSecondaryColor surface (NOT the magnifier's read-only cream), a 1px
//! strokeColor border, the compact FlatButton recipe (isNarrow, minWidth 0, soft 30%-alpha theme border overlay), and a
//! StyledIconLabel + bold StyledTextLabel header. The whole button area is gated on keypadModel.canEdit so a click can never
//! auto-start note-input when nothing is selected. REPRISE DIVERGENCE (src\reprise).
Item {
    id: root

    //! Reprise (0.31.1): addressable for the --test MCP (invoke-method by objectName), so testDispatch() below can be reached.
    objectName: "correctionKeypad"

    //! Supplied by the host DockPanel (NotationPage.qml), mirroring BadTimingNavigator/ProofingMagnifier. The pad is reached
    //! by mouse, not keyboard navigation, so it just holds the section; declared so the host binds it without a missing-property
    //! error.
    property NavigationSection navigationSection: null

    CorrectionKeypadModel {
        id: keypadModel
    }

    //! Reprise (0.31.2): the QML-readable mirror of the REPRISE_TEST_MODE process flag (set in src\app\main.cpp from --test).
    //! Used ONLY to gate the test-only testDispatch() forwarder below so it is a no-op in a release build. Same lightweight
    //! element every reprise fork dialog instantiates (see reprisetestmode.h).
    RepriseTestMode {
        id: repriseTest
    }

    Component.onCompleted: {
        keypadModel.init()
    }

    //! Reprise (0.31.1) --test hook ONLY: fire a pad command (e.g. "command://notation/toggle-dots/1") through the EXACT path a
    //! pad-button click takes (keypadModel.dispatch -> ICommandDispatcher). The offscreen --test harness does not deliver
    //! synthetic mouse clicks into KDDock-nested dock QML, and a non-visual model is not reachable by objectName, so this
    //! thin invokable forwarder on the (visual, findable) root is how an automated test exercises a keypad button.
    //! GATED (0.31.2): this is a TEST-ONLY backdoor into the live command dispatcher, so it is guarded on REPRISE_TEST_MODE
    //! (repriseTest.active) -- present and fully working in a --test build, but an inert no-op in a release build (where
    //! REPRISE_TEST_MODE is unset), so a shipped product never exposes a working automation forwarder here.
    function testDispatch(commandId: string) {
        if (!repriseTest.active) {
            return
        }
        keypadModel.dispatch(commandId)
        return
    }

    //! Reprise (0.32.0) --test hook ONLY: drive the "Remove beats" button through its EXACT path
    //! (keypadModel.removeSelectedBeats -> the whole-measure/barline guard -> command://notation/remove-selected-range),
    //! so an automated test can exercise the guarded button (including the whole-measure decline) without synthetic mouse
    //! input into KDDock-nested dock QML. GATED on REPRISE_TEST_MODE like testDispatch: working in a --test build, an inert
    //! no-op in a release build, so a shipped product never exposes a working automation forwarder here.
    function testRemoveBeats() {
        if (!repriseTest.active) {
            return
        }
        keypadModel.removeSelectedBeats()
        return
    }

    //! NON-CREAM, theme-aware surface (same rationale as BadTimingNavigator): cream == a READ-ONLY reference surface; this
    //! keypad is INTERACTIVE, so it uses the theme's standard neutral panel tone instead.
    Rectangle {
        anchors.fill: parent
        color: ui.theme.backgroundSecondaryColor
    }

    //! Compact pad button: the BadTimingNavigator compact-button recipe (short height + small padding + a soft theme-aware
    //! 30%-alpha border overlay so it reads clearly as a button in both light and dark themes). accentButton lights the active
    //! duration/dot/rest/accidental/voice. enabled is inherited from the gated buttons container (keypadModel.canEdit), so no
    //! per-button gate is needed. radius matches FlatButton's 3px.
    component PadButton: FlatButton {
        isNarrow: true
        margins: 6
        minWidth: 0
        Layout.fillWidth: true
        Layout.preferredHeight: 30

        Rectangle {
            anchors.fill: parent
            radius: 3
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(ui.theme.fontPrimaryColor.r, ui.theme.fontPrimaryColor.g,
                                  ui.theme.fontPrimaryColor.b, 0.3)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 6
        spacing: 6

        //! Header -- StyledIconLabel + bold StyledTextLabel, exactly as BadTimingNavigator.
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            StyledIconLabel {
                iconCode: IconCode.EDIT
                Layout.alignment: Qt.AlignVCenter
            }

            StyledTextLabel {
                text: qsTrc("reprise", "Correction keypad")
                font: ui.theme.bodyBoldFont
                color: ui.theme.fontPrimaryColor
                Layout.alignment: Qt.AlignVCenter
                Layout.fillWidth: true
            }
        }

        //! Gate hint: when nothing editable is selected the pad is disabled (greyed); this one line tells the user what to do.
        StyledTextLabel {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignLeft
            wrapMode: Text.WordWrap
            text: qsTrc("reprise", "Select a note or rest to correct it")
            color: ui.theme.fontSecondaryColor
            visible: !keypadModel.canEdit
        }

        //! THE GATE: the entire button area is disabled (so a click can never auto-start note-input) unless a note or rest is
        //! selected. Disabling the parent disables + dims every child button, which IS the selection-gate mitigation.
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 8
            enabled: keypadModel.canEdit

            //! DURATIONS -- whole/half/quarter/eighth/16th/32nd (set-duration aliases). accentButton lights the active value.
            GridLayout {
                Layout.fillWidth: true
                columns: 3
                columnSpacing: 4
                rowSpacing: 4

                PadButton {
                    icon: IconCode.NOTE_WHOLE
                    accentButton: keypadModel.currentDuration === 1
                    toolTipTitle: qsTrc("reprise", "Whole note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/whole")
                }
                PadButton {
                    icon: IconCode.NOTE_HALF
                    accentButton: keypadModel.currentDuration === 2
                    toolTipTitle: qsTrc("reprise", "Half note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/half")
                }
                PadButton {
                    icon: IconCode.NOTE_QUARTER
                    accentButton: keypadModel.currentDuration === 4
                    toolTipTitle: qsTrc("reprise", "Quarter note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/quarter")
                }
                PadButton {
                    icon: IconCode.NOTE_8TH
                    accentButton: keypadModel.currentDuration === 8
                    toolTipTitle: qsTrc("reprise", "Eighth note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/eighth")
                }
                PadButton {
                    icon: IconCode.NOTE_16TH
                    accentButton: keypadModel.currentDuration === 16
                    toolTipTitle: qsTrc("reprise", "16th note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/16th")
                }
                PadButton {
                    icon: IconCode.NOTE_32ND
                    accentButton: keypadModel.currentDuration === 32
                    toolTipTitle: qsTrc("reprise", "32nd note")
                    onClicked: keypadModel.dispatch("command://notation/set-duration/32nd")
                }
            }

            //! MODIFIERS -- augmentation dot (single), rest, tie. The dot lights when the selection has any dots; rest lights
            //! when the selection is a rest.
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                //! AUGMENTATION DOT (single). command://notation/toggle-dots/1 toggles ONE dot on whatever note OR rest is
                //! selected, of ANY duration (half, eighth, etc.) -- it is NOT quarter-only. We deliberately do NOT use the
                //! NOTE_DOTTED glyph: it is a dotted-QUARTER note, which reads as "quarter-only" and misled users. The muse
                //! IconCode enum has no STANDALONE augmentation-dot glyph (DOT_ABOVE_LINE/DOT_BELOW_LINE are staccato
                //! articulation dots, LINE_DOTTED a dotted line, NOTE_DOTTED/_2/_3/_4 all dotted-NOTE glyphs), so instead the
                //! button shows a bold centered middle-dot as its text -- a plain "." dot like PhotoScore's dot key, which
                //! unmistakably means "add/remove a dot" and carries no note-value. Rendered via FlatButton's StyledTextLabel
                //! (bodyBoldFont, fontPrimaryColor) so it stays legible and theme-correct in BOTH light and dark. The command,
                //! accent, and tooltip are unchanged. TASTE DEFAULT (adjustable): bold "•"; a drawn filled circle or a dot+label
                //! are the obvious alternatives. Single dot only in v1 (no double-dot button).
                PadButton {
                    text: "•"
                    textFont: ui.theme.bodyBoldFont
                    accentButton: keypadModel.currentDotCount > 0
                    toolTipTitle: qsTrc("reprise", "Augmentation dot")
                    toolTipDescription: qsTrc("reprise", "Toggle a single dot on the selected note or rest (works on any duration)")
                    onClicked: keypadModel.dispatch("command://notation/toggle-dots/1")
                }
                PadButton {
                    icon: IconCode.REST
                    accentButton: keypadModel.currentIsRest
                    toolTipTitle: qsTrc("reprise", "Rest")
                    toolTipDescription: qsTrc("reprise", "Replace the selected note(s) with rests")
                    onClicked: keypadModel.dispatch("command://notation/toggle-rest")
                }
                PadButton {
                    icon: IconCode.NOTE_TIE
                    toolTipTitle: qsTrc("reprise", "Tie")
                    onClicked: keypadModel.dispatch("command://notation/toggle-tie")
                }
            }

            //! ACCIDENTALS -- flat/natural/sharp (primary), double-flat/double-sharp (secondary). accentButton lights the
            //! accidental currently on the selected note.
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                PadButton {
                    icon: IconCode.FLAT
                    accentButton: keypadModel.currentAccidental === 1
                    toolTipTitle: qsTrc("reprise", "Flat")
                    onClicked: keypadModel.dispatch("command://notation/toggle-flat")
                }
                PadButton {
                    icon: IconCode.NATURAL
                    accentButton: keypadModel.currentAccidental === 2
                    toolTipTitle: qsTrc("reprise", "Natural")
                    onClicked: keypadModel.dispatch("command://notation/toggle-natural")
                }
                PadButton {
                    icon: IconCode.SHARP
                    accentButton: keypadModel.currentAccidental === 3
                    toolTipTitle: qsTrc("reprise", "Sharp")
                    onClicked: keypadModel.dispatch("command://notation/toggle-sharp")
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                PadButton {
                    icon: IconCode.FLAT_DOUBLE
                    accentButton: keypadModel.currentAccidental === 4
                    toolTipTitle: qsTrc("reprise", "Double flat")
                    onClicked: keypadModel.dispatch("command://notation/toggle-flat2")
                }
                PadButton {
                    icon: IconCode.SHARP_DOUBLE
                    accentButton: keypadModel.currentAccidental === 5
                    toolTipTitle: qsTrc("reprise", "Double sharp")
                    onClicked: keypadModel.dispatch("command://notation/toggle-sharp2")
                }
            }

            //! TUPLET -- triplet (primary) + "Other..." which opens muse's existing tuplet configure dialog for any other ratio.
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                PadButton {
                    icon: IconCode.NOTE_TUPLET
                    accentButton: keypadModel.tupletActive
                    text: qsTrc("reprise", "Triplet")
                    orientation: Qt.Horizontal
                    toolTipTitle: qsTrc("reprise", "Triplet")
                    onClicked: keypadModel.dispatch("command://notation/add-tuplet/triplet")
                }
                PadButton {
                    Layout.fillWidth: false
                    Layout.preferredWidth: 36
                    text: "…"
                    toolTipTitle: qsTrc("reprise", "Other tuplet…")
                    toolTipDescription: qsTrc("reprise", "Open the tuplet dialog to choose any ratio")
                    onClicked: keypadModel.dispatch("command://notation/open-tuplet-configure")
                }
            }

            //! VOICES 1-4 -- move the selected note(s) to a voice. accentButton lights the selection's current voice.
            RowLayout {
                Layout.fillWidth: true
                spacing: 4

                PadButton {
                    icon: IconCode.VOICE_1
                    accentButton: keypadModel.currentVoice === 1
                    toolTipTitle: qsTrc("reprise", "Voice 1")
                    onClicked: keypadModel.dispatch("command://notation/use-voice/1")
                }
                PadButton {
                    icon: IconCode.VOICE_2
                    accentButton: keypadModel.currentVoice === 2
                    toolTipTitle: qsTrc("reprise", "Voice 2")
                    onClicked: keypadModel.dispatch("command://notation/use-voice/2")
                }
                PadButton {
                    icon: IconCode.VOICE_3
                    accentButton: keypadModel.currentVoice === 3
                    toolTipTitle: qsTrc("reprise", "Voice 3")
                    onClicked: keypadModel.dispatch("command://notation/use-voice/3")
                }
                PadButton {
                    icon: IconCode.VOICE_4
                    accentButton: keypadModel.currentVoice === 4
                    toolTipTitle: qsTrc("reprise", "Voice 4")
                    onClicked: keypadModel.dispatch("command://notation/use-voice/4")
                }
            }

            //! Reprise (0.32.0): REMOVE BEATS -- cut the selected beats out of a measure that has too many, shortening that
            //! measure (command://notation/remove-selected-range). The counterpart of the navigator's per-row "Trim", but
            //! for whatever the user has selected: pick the wrong/extra beats inside a bar and remove them. Sits inside the
            //! canEdit-gated area so it inherits the note/rest selection gate, AND its own enabled binds to canRemoveBeats,
            //! which is false for a whole-measure selection or a range crossing a barline -- so this per-note tool can never
            //! delete a whole measure or merge two bars (the chosen whole-measure-edge behaviour: decline, stay greyed out).
            //! Full-width labelled row (like the Triplet row), separated from the duration/accidental pad above.
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 4

                PadButton {
                    icon: IconCode.CUT
                    text: qsTrc("reprise", "Remove beats")
                    orientation: Qt.Horizontal
                    enabled: keypadModel.canRemoveBeats
                    toolTipTitle: qsTrc("reprise", "Remove the selected beats")
                    toolTipDescription: qsTrc("reprise", "Shortens the measure by removing the selected beats. Select within a single measure (not a whole measure).")
                    onClicked: keypadModel.removeSelectedBeats()
                }
            }
        }

        //! Push the pad to the top of the dock; the remaining space stays empty rather than stretching the buttons.
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }
}
