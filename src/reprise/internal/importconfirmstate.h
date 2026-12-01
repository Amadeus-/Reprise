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

struct ImportConfirmState {
    int version = 1;
    ImportConfirmFields confirmed;   //! what the user confirmed (applied to the score)
    ImportConfirmFields detected;    //! what Audiveris produced (the baseline)
};
}
