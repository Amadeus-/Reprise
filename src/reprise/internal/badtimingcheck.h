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
    FinalBar,          //! the completing FINAL bar -- last measure, where pickup + final == one full nominal bar
    SectionFinalBar    //! the completing bar that ENDS a section -- its short length completes that section's opening anacrusis
};

//! The exclusion reason for a measure whose actual length differs from its nominal time signature (an irregular bar).
//! Returns None for a bar that must still be flagged. Call only for an irregular measure (ticks != timesig); for a
//! nominal-length bar the return is not meaningful. See badtimingcheck.cpp for the per-branch rationale + safety.
IrregularExclusion irregularExclusionReason(const mu::engraving::Measure* measure);

//! Does the measure IMMEDIATELY AFTER `measure` begin a new section? True when a next measure exists and it opens with a
//! RESTATED (non-initial) time signature -- the signature a new section re-announces. This is the primary section-boundary
//! signal behind the SectionFinalBar exclusion; the reprise.timing-problems dump exposes it per row as nextRestatesTimeSig so
//! the boundary that drives the exclusion is observable. Does NOT apply the exclusion's extra conservatism (the section-ending
//! barline / break on `measure` itself).
bool nextMeasureStartsNewSection(const mu::engraving::Measure* measure);

//! The measure number the EDITOR displays for this bar (MuseScore's layout-assigned number, which excludes a leading
//! pickup from the count), as a user-facing 1-based value. A measure excluded from numbering (the leading pickup) returns
//! 0 -- a deliberately non-colliding label so it never duplicates bar 1's "1". For every other bar it is measureNumber()
//! + 1. Reprise (0.32.2): the Reprise proofing surfaces (navigator, follow band, magnifier) show this so the number a user
//! reads lines up with the open editor, instead of the POSITIONAL index (which counts the pickup as m.1). The POSITIONAL
//! index stays the stable navigation/geometry key -- only the DISPLAYED number uses this.
int32_t editorDisplayNumber(const mu::engraving::Measure* measure);

//! editorDisplayNumber for the Nth measure resolved POSITIONALLY (pickup = 0), the convention the proofing map's
//! globalMeasureIndex / the navigator's measureIndex0 use. Returns 0 on a null score or an out-of-range index.
int32_t editorDisplayNumberForIndex(const mu::engraving::Score* score, int32_t measureIndex0);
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
//! map's globalMeasureIndex, so it is the STABLE key for all navigation/keying (jumpTo, regularize, trim, performWarp,
//! recordKey). measureNumber1 is the EDITOR's DISPLAYED number (Reprise 0.32.2: editorDisplayNumber -- excludes a leading
//! pickup from the count, pickup = 0), the user-facing label the navigator row shows; it is NOT a navigation key and can
//! collide (a pickup and bar 1 can share a displayed number), so never key off it. found / expected are the measured vs.
//! expected durations (rendered as fraction strings by the navigator model). staffIdx == -1 marks a MEASURE-LEVEL entry
//! (the WrongLength kind, since a measure's length is a measure property, not per-staff): the row shows the staff as "—"
//! and the click jumps to the measure's first chord/rest on staff 0.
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
