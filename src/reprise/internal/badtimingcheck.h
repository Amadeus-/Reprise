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

#include <cstdint>
#include <vector>

#include "engraving/types/fraction.h"

namespace mu::engraving {
class Score;
class Measure;
}

namespace mu::reprise {
//! Why an irregular (ticks != timesig) measure is NOT flagged as a wrong-length error -- or None when it IS flagged.
//! This is the SINGLE source of truth shared by the navigator walk (scanScoreForBadTiming, via isExcludedIrregularMeasure)
//! and the reprise.timing-problems MCP read tool, so the dump's `flagged` / `exclusionReason` can never disagree with what
//! the navigator actually surfaces.
enum class IrregularExclusion : int32_t
{
    None = 0,          //! a genuine wrong-length bar -- IS flagged
    LeadingPickup,     //! Measure::isAnacrusis() -- a leading pickup / section anacrusis
    CompletionPair,    //! paired with an immediately-adjacent short bar that together completes one full nominal bar
    FinalBar           //! the completing FINAL bar -- last measure, where pickup + final == one full nominal bar
};

//! The exclusion reason for a measure whose actual length differs from its nominal time signature (an irregular bar).
//! Returns None for a bar that must still be flagged. Call only for an irregular measure (ticks != timesig); for a
//! nominal-length bar the return is not meaningful. See badtimingcheck.cpp for the per-branch rationale + safety.
IrregularExclusion irregularExclusionReason(const mu::engraving::Measure* measure);
//! The kind of timing problem a measure x staff exhibits. Mirrors the branches of Score::sanityCheckLocal
//! (src/engraving/dom/check.cpp) that the Reprise read-only bad-timing walk replicates.
enum class BadTimingKind : int32_t
{
    Incomplete = 0,     //! voice 1 (voices[0]) does not fill the measure length
    VoiceTooLong,       //! a voice > 1 holds more than the measure length
    CorruptedRepeat,    //! a measure-repeat group whose repeat element is missing
    WrongLength         //! the measure's actual length (ticks) != its time-signature nominal (an "irregular" bar)
};

//! One problem measure x staff. measureIndex0 is the POSITIONAL 0-based index (pickup = 0), matching the proofing
//! map's globalMeasureIndex and the magnifier header, so a click lines the whole proofing view up. found / expected
//! are the measured vs. expected durations (rendered as fraction strings by the navigator model). staffIdx == -1 marks
//! a MEASURE-LEVEL entry (the WrongLength kind, since a measure's length is a measure property, not per-staff): the row
//! shows the staff as "—" and the click jumps to the measure's first chord/rest on staff 0.
struct BadTimingProblem
{
    int32_t measureIndex0 = 0;
    int32_t measureNumber1 = 0;
    int32_t staffIdx = 0;
    BadTimingKind kind = BadTimingKind::Incomplete;
    int32_t voice = 0;
    mu::engraving::Fraction found;
    mu::engraving::Fraction expected;
};

//! THE single source of truth for "which measures have bad timing". A READ-ONLY walk of the whole score that
//! replicates Score::sanityCheckLocal (check.cpp) WITHOUT mutation (the real sanity check rewrites full-measure-rest
//! ticks + per-measure corrupted flags, so it must never be called for this). Safe with a null score (returns empty).
//!
//! Consumed by the navigator model (BadTimingNavigatorModel): it renders one worklist row per entry, and the row count
//! drives whether the host magnifier panel shows or collapses the "Timing problems" section. Driving both the rows and
//! the section's visibility from ONE walk means they can never disagree (no "section shown but empty").
std::vector<BadTimingProblem> scanScoreForBadTiming(const mu::engraving::Score* score);
}
