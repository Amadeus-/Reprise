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

#pragma once

#include <string>
#include <vector>

namespace mu::reprise {
//! NOTE: 0.19.0 "Confirm the basics" persisted record (the .repr importconfirm.json entry). One POD shared by the reprise
//! ImportConfirmModel (which fills it on Save and Continue) and the project reprfile/NotationProject (which serializes it into,
//! and parses it out of, the bundle). It is a PROVENANCE record: the user's CONFIRMED basics plus what Audiveris originally
//! DETECTED. The confirmed values are already applied to the embedded score; this entry just records them + the detected
//! baseline, so the two can be compared later. Not re-applied on reopen (the score already carries the confirmed values).
struct ImportConfirmFields {
    std::string title;
    std::string subtitle;
    std::string composer;
    std::string arranger;
    std::string lyricist;
    std::string translator;
    std::string copyright;
    std::string timeSig;        //! "N/D"
    int keyFifths = 0;          //! signed accidental count (-7..+7)
    std::string tempoWord;
    int tempoBpm = 0;           //! 0 == no metronome
    int tempoNoteIndex = 0;     //! 0=quarter,1=dotted quarter,2=eighth,3=dotted eighth,4=half,5=dotted half
    bool pickup = false;
    std::string pickupBeats;    //! "N/D"
};

//! 0.21.10 BUG-5 REOPEN-PERSISTENCE. One per-part instrument confirmation, so a reopen can faithfully restore "you picked" /
//! the chosen instrument / both staff names instead of rebuilding from the score + re-classifying. partId keys the overlay on
//! reopen (stable across reorders). chosenTemplateId is the FINAL chosen template (empty == kept the importer-detected one).
//! nameInScore / shortName are the applied long / short staff names. guessState is PartInstrumentListModel::GuessState as int.
struct PartInstrumentConfirm {
    std::string partId;
    std::string chosenTemplateId;
    std::string nameInScore;
    std::string shortName;
    int guessState = 0;         //! 0=Confident 1=Unmatched 2=UserPicked

    //! 0.29.0 BRACKET GROUP/SPLIT: the deferred grand-staff intent the user confirmed on this row, persisted for provenance.
    //! groupKey (0 == not grouped; >0 == a group id shared by its members) and splitRequested are ALREADY applied to the
    //! embedded score on Save (the structure changed), so load() does NOT re-apply them -- the reopened score reflects them
    //! directly (a grand staff reads back as nstaves > 1). Kept so the record round-trips and a future reopen can show intent.
    int groupKey = 0;
    bool splitRequested = false;
};

struct ImportConfirmState {
    int version = 1;
    ImportConfirmFields confirmed;   //! what the user confirmed (applied to the score)
    ImportConfirmFields detected;    //! what Audiveris produced (the baseline)

    //! 0.21.10 BUG-5: the per-part instrument selection the user confirmed, persisted so reopen restores it (see the struct
    //! note). Empty on a pre-0.21.10 bundle (and on a plain import with no instrument changes); overlaid by partId on load.
    std::vector<PartInstrumentConfirm> parts;
};
}
