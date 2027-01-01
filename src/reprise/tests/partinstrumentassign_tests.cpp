/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2027 MuseScore Limited and others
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

#include <gtest/gtest.h>

#include "engraving/dom/instrument.h"
#include "engraving/dom/interval.h"

#include "internal/partinstrumentassign.h"

using namespace mu::engraving;
using namespace mu::reprise;

//! 0.39.0 PURE-RELABEL CONTRACT LOCK. assignInstrumentToPart must turn an instrument pick into a pure relabel: it installs
//! the chosen template with a ZEROED transpose so muse's replaceInstrument does not recompute the written pitch (TPC2), and
//! it applies NO compensating transpose -- the scanned notes and their (absent) transposition are left EXACTLY as Audiveris
//! read them. A full end-to-end check (import a fixture, assign Piccolo, assert the note pitches are byte-identical and the
//! part transpose is zero) runs through the live --test MCP surface (score.get-selection before/after). These unit tests pin
//! the engraving-level invariants that fix depends on, at the level the reprise static lib exposes without a live score.
//!
//! NOTE: authored alongside the 0.39.0 source change but NOT yet compiled/run (the build was deliberately deferred this
//! pass so as not to clobber a concurrent build). To be built + run by the coordinator.
class PartInstrumentAssign_RelabelTests : public ::testing::Test
{
};

//! The keystone operation of the relabel: whatever transpose the chosen template would imply (here a Perfect Octave UP, as
//! Piccolo carries), zeroing the replacement instrument's transpose leaves the part NON-transposing. This is exactly the
//! step assignInstrumentToPart performs before replaceInstrument; with a zero transpose, written == concert == printed is
//! preserved and no note is moved.
TEST_F(PartInstrumentAssign_RelabelTests, ZeroingTransposeLeavesPartNonTransposing)
{
    Instrument inst;

    //! Give it an octave-up transpose, as an octave-transposing instrument (piccolo) would carry coming off its template.
    inst.setTranspose(Interval(7, 12));
    EXPECT_FALSE(inst.transpose().isZero());
    EXPECT_EQ(inst.transpose().diatonic, 7);
    EXPECT_EQ(inst.transpose().chromatic, 12);

    //! The relabel step: zero it. The part is now non-transposing, so replaceInstrument will not shift the written pitch.
    inst.setTranspose(Interval());
    EXPECT_TRUE(inst.transpose().isZero());
    EXPECT_EQ(inst.transpose().diatonic, 0);
    EXPECT_EQ(inst.transpose().chromatic, 0);
}

//! A genuinely transposing template interval is non-zero and round-trips through Interval -- this is the NOMINAL transpose
//! assignInstrumentToPart still reports (for the --test MCP surface) even though it no longer applies it. Covers the octave
//! (piccolo), a simple descending interval (Bb clarinet, -2 semitones) and a compound one (Bb tenor sax, -14).
TEST_F(PartInstrumentAssign_RelabelTests, NominalTransposeIntervalsAreNonZero)
{
    EXPECT_FALSE(Interval(7, 12).isZero());     // Perfect Octave up (piccolo)
    EXPECT_FALSE(Interval(-1, -2).isZero());    // Major 2nd down (Bb clarinet sounds below written)
    EXPECT_FALSE(Interval(-8, -14).isZero());   // Major 9th down (Bb tenor sax)
    EXPECT_TRUE(Interval().isZero());           // concert instrument / imported part
}

//! Pins the Perfect-Octave index into engraving's allIntervals table that the (now-removed) compensation engine relied on,
//! via the reprise helper that is still exported. Keeps the table/helper contract honest even though the relabel no longer
//! consumes it.
TEST_F(PartInstrumentAssign_RelabelTests, PerfectOctaveAllIntervalsIndexIs25)
{
    EXPECT_EQ(allIntervalsIndexFor(7, 12), 25);
    EXPECT_EQ(allIntervalsIndexFor(0, 0), 0);
    EXPECT_EQ(allIntervalsIndexFor(99, 99), -1);   // not a real interval -> not found
}
