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

#include "badtimingcheck.h"

#include "engraving/types/constants.h"
#include "engraving/types/types.h"

#include "engraving/dom/chordrest.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"

namespace mu::reprise {
//! Does this measure BEGIN with a RESTATED (non-initial) time signature? A SegmentType::TimeSig segment at the measure's
//! very start (rtick 0) marks a time-signature statement there; the SCORE'S OPENING time signature also sits at the first
//! measure's start, so we exclude the first measure -- any later measure carrying an opening TimeSig segment is a genuine
//! mid-score restatement (the signature that a fresh section re-announces). This is the primary signal that the measure
//! starts a new section.
static bool startsWithRestatedTimeSig(const mu::engraving::Measure* measure)
{
    if (!measure || measure == measure->score()->firstMeasure())
    {
        return false;
    }

    return measure->findSegmentR(mu::engraving::SegmentType::TimeSig, mu::engraving::Fraction(0, 1)) != nullptr;
}

//! Does the measure IMMEDIATELY AFTER `measure` begin a new section? True when a next measure exists and it opens with a
//! restated (non-initial) time signature -- the signature a new section re-announces. The exclusion's extra conservatism
//! (a section-ending barline / section break on `measure` itself) is applied by the caller, not here. Public (declared in
//! the header) so the reprise.timing-problems dump can report nextRestatesTimeSig from the SAME test the exclusion uses.
bool nextMeasureStartsNewSection(const mu::engraving::Measure* measure)
{
    return measure && measure->nextMeasure() && startsWithRestatedTimeSig(measure->nextMeasure());
}

//! The FIRST measure of the section that `measure` belongs to. Walk backwards via prevMeasure() until a section boundary is
//! crossed: a boundary sits immediately before a measure that opens a new section (restated time signature) and immediately
//! after a measure carrying a section break. Stop at the measure right after that boundary (the section's opening bar). If no
//! boundary is crossed, the section opens at the score's first measure. Never returns null for a measure belonging to a score.
static const mu::engraving::Measure* sectionFirstMeasure(const mu::engraving::Measure* measure)
{
    const mu::engraving::Measure* cur = measure;
    while (const mu::engraving::Measure* prev = cur->prevMeasure())
    {
        //! `cur` opens a new section (its own start restates the time signature), or `prev` ends one (a section break): either
        //! way the boundary is between prev and cur, so `cur` is the section's first measure.
        if (startsWithRestatedTimeSig(cur) || prev->sectionBreak())
        {
            break;
        }

        cur = prev;
    }

    return cur;
}

//! Why is this irregular (ticks != timesig) measure a LEGIT short bar that must NOT be flagged as "wrong length" -- or
//! None if it IS a genuine wrong-length error? Three cases, all using MuseScore's own semantics so a real pickup is never
//! surfaced. Branches are tested IN ORDER, and the FIRST that matches wins, so the reported reason is stable:
//!   1. LeadingPickup -- a leading pickup / section anacrusis. Measure::isAnacrusis() is true for a short measure that
//!      opens the score or follows a frame/break. This is MuseScore's definition of a pickup, so it covers the title-frame
//!      case and multi-section pickups too.
//!   2. FinalBar -- a cleanly-paired completing FINAL bar: the last measure of the score, shortened so that pickup + final
//!      == one full bar (the classic anacrusis completion). Only excluded when that pairing is trivially provable, so a
//!      stray irregular last bar is still flagged.
//!   3. CompletionPair -- a MID-PIECE phrase boundary split across two bars: an UNDER-full bar sitting immediately beside
//!      another UNDER-full bar of the SAME nominal, where the two lengths add up to exactly one full nominal bar. That is
//!      the signature of a deliberate completion-then-pickup split (the first bar completes the current phrase, the second
//!      is the pickup into the next), which Audiveris and engravers both emit at a phrase boundary -- so NEITHER bar is an
//!      error. Checked in BOTH directions (the complementary neighbour may be the PREVIOUS or the NEXT bar), so whichever
//!      of the pair we are scanning is excused; the exclusion is inherently multi-point (every phrase boundary is its own
//!      local adjacent pair). SAFETY: both bars must be UNDER-full, so an OVER-full bar (e.g. a 138/128 overflow) is never
//!      paired away; and a LONE short bar with no complementary neighbour stays flagged (a real dropped-beat error).
IrregularExclusion irregularExclusionReason(const mu::engraving::Measure* measure)
{
    if (measure->isAnacrusis())
    {
        return IrregularExclusion::LeadingPickup;
    }

    if (measure->nextMeasure() == nullptr)
    {
        const mu::engraving::Measure* first = measure->score()->firstMeasure();
        if (first && first != measure && first->isAnacrusis()
            && (measure->ticks() + first->ticks() == measure->timesig()))
        {
            return IrregularExclusion::FinalBar;
        }
    }

    //! 2b. SectionFinalBar -- the FinalBar bet, scoped to a SECTION that ends mid-piece. An under-full bar M that ENDS a
    //! section (the next measure re-announces the time signature AND M itself carries a section-ending barline or break) and
    //! whose short length exactly completes ITS section's opening anacrusis (sectionFirst->ticks() + M->ticks() == one full
    //! nominal bar) is the classic section-close-then-restart completion, not a dropped-beat error. SAFETY preserved: gated on
    //! ticks() < timesig() so an OVER-full bar is never excluded; the next-measure restatement + the barline/break + the exact
    //! anacrusis-completion arithmetic together keep a lone short bar (no following section marker) and a short bar that does
    //! NOT complete its own section's opening anacrusis still flagged.
    if (measure->ticks() < measure->timesig() && nextMeasureStartsNewSection(measure))
    {
        const mu::engraving::BarLineType blt = measure->endBarLineType();
        const bool sectionEndMark = (blt == mu::engraving::BarLineType::DOUBLE)
                                    || (blt == mu::engraving::BarLineType::END)
                                    || measure->sectionBreak();
        if (sectionEndMark)
        {
            const mu::engraving::Measure* sectionFirst = sectionFirstMeasure(measure);
            if (sectionFirst && sectionFirst != measure && sectionFirst->isAnacrusis()
                && (measure->ticks() + sectionFirst->ticks() == measure->timesig()))
            {
                return IrregularExclusion::SectionFinalBar;
            }
        }
    }

    //! 3. Mid-piece completion+pickup pair. Only an UNDER-full bar can be half of such a pair (an over-full bar is a real
    //! error), so gate on that first -- this is the safety property that keeps m.37's 138/128 overflow flagged.
    if (measure->ticks() < measure->timesig())
    {
        const mu::engraving::Measure* neighbours[2] = { measure->prevMeasure(), measure->nextMeasure() };
        for (const mu::engraving::Measure* n : neighbours)
        {
            if (n && n->ticks() < n->timesig()
                && n->timesig() == measure->timesig()
                && (measure->ticks() + n->ticks() == measure->timesig()))
            {
                return IrregularExclusion::CompletionPair;
            }
        }
    }

    return IrregularExclusion::None;
}

//! Thin predicate over irregularExclusionReason -- the navigator's WrongLength walk only needs the yes/no, while the
//! reprise.timing-problems read tool needs the specific reason. Sharing one function guarantees they never disagree.
static bool isExcludedIrregularMeasure(const mu::engraving::Measure* measure)
{
    return irregularExclusionReason(measure) != IrregularExclusion::None;
}

int32_t editorDisplayNumber(const mu::engraving::Measure* measure)
{
    if (!measure)
    {
        return 0;
    }

    //! A measure excluded from numbering (the leading pickup) returns 0 -- a non-colliding label, so it never duplicates the
    //! "1" the first real bar shows. Every other bar uses MuseScore's layout-assigned 0-based measureNumber() + 1, which already
    //! excludes a leading pickup from the count (so the editor and these Reprise surfaces agree).
    if (measure->excludeFromNumbering())
    {
        return 0;
    }

    return static_cast<int32_t>(measure->measureNumber()) + 1;
}

int32_t editorDisplayNumberForIndex(const mu::engraving::Score* score, int32_t measureIndex0)
{
    if (!score || measureIndex0 < 0)
    {
        return 0;
    }

    const mu::engraving::Measure* measure = score->firstMeasure();
    for (int32_t i = 0; i < measureIndex0 && measure; ++i)
    {
        measure = measure->nextMeasure();
    }

    return editorDisplayNumber(measure);
}

//! Append the problem rows for one measure (replicates the sanityCheckLocal per-staff branches, NO mutation, PLUS a
//! Reprise-only measure-level WRONG-LENGTH check).
//!
//! The per-staff branches MUST match Score::sanityCheckLocal, because the navigator stands in for the corruption dialog
//! it suppresses (Part F): anything sanityCheck flags, the dialog would have reported, so the navigator has to surface
//! it too or information is lost. Those branches do NOT exclude pickups/irregular bars, and a correctly-filled pickup
//! passes them naturally (voices[0] == its own short ticks, so the Incomplete test does not fire).
//!
//! The ADDED measure-level WrongLength check (ticks != timesig) is the signal that actually catches Audiveris rhythm
//! mis-reads: those come out as INTERNALLY-CONSISTENT irregular measures (each voice fills the bar's own odd length), so
//! the per-staff checks show 0 on a fresh import even though the bar is wrong. We exclude a legit pickup/completing final
//! bar (isExcludedIrregularMeasure) so a real anacrusis is never flagged. DEDUPE: a wrong-length measure is also, by
//! definition, internally irregular (e.g. hardtimes-a4 m.37: ticks 138/128 AND a voice overflowing 1104/1024), so when
//! the WrongLength row fires we SKIP the per-staff voice rows for that same bar -- one coherent entry per measure, not a
//! confusing WrongLength + VoiceTooLong pair pointing at the same place.
static void scanMeasure(const mu::engraving::Measure* measure, int32_t measureIndex0, std::vector<BadTimingProblem>& out)
{
    const mu::engraving::Fraction mLen = measure->ticks();
    const mu::engraving::Fraction mSig = measure->timesig();
    //! Reprise (0.32.2): the DISPLAYED number is the editor's layout-assigned number (excludes a leading pickup from the
    //! count), so a navigator row reads the same bar number the user sees in the open editor -- NOT the positional index
    //! (measureIndex0), which counts the pickup as m.1. measureIndex0 stays the stable navigation/geometry key below.
    const int32_t measureNumber1 = editorDisplayNumber(measure);

    //! Measure-level WRONG LENGTH: actual length != time-signature nominal. One per-measure entry (staff "—"), and it
    //! absorbs the per-staff voice rows for this bar (dedupe) so a single coherent row stands for the whole measure.
    if (mLen != mSig && !isExcludedIrregularMeasure(measure))
    {
        BadTimingProblem e;
        e.measureIndex0 = measureIndex0;
        e.measureNumber1 = measureNumber1;
        e.staffIdx = -1;
        e.kind = BadTimingKind::WrongLength;
        e.found = mLen;
        e.expected = mSig;
        out.push_back(e);

        return;
    }

    const size_t endStaff = measure->score()->staves().size();

    for (size_t staffIdx = 0; staffIdx < endStaff; ++staffIdx)
    {
        mu::engraving::Fraction voices[mu::engraving::VOICES];

        for (const mu::engraving::Segment* s = measure->first(mu::engraving::SegmentType::ChordRest); s;
             s = s->next(mu::engraving::SegmentType::ChordRest))
        {
            for (mu::engraving::voice_idx_t v = 0; v < mu::engraving::VOICES; ++v)
            {
                mu::engraving::EngravingItem* element = s->element(staffIdx * mu::engraving::VOICES + v);
                if (!element)
                {
                    continue;
                }

                voices[v] += mu::engraving::toChordRest(element)->actualTicks();
            }
        }

        //! Corrupted measure-repeat group (the repeat element went missing) -- a genuine corruption worth surfacing.
        if (measure->isMeasureRepeatGroup(staffIdx) && measure->measureRepeatElement(staffIdx) == nullptr)
        {
            BadTimingProblem e;
            e.measureIndex0 = measureIndex0;
            e.measureNumber1 = measureNumber1;
            e.staffIdx = static_cast<int32_t>(staffIdx);
            e.kind = BadTimingKind::CorruptedRepeat;
            e.found = voices[0];
            e.expected = mLen;
            out.push_back(e);
        }

        //! Incomplete: voice 1 does not fill the measure.
        if (voices[0] != mLen)
        {
            BadTimingProblem e;
            e.measureIndex0 = measureIndex0;
            e.measureNumber1 = measureNumber1;
            e.staffIdx = static_cast<int32_t>(staffIdx);
            e.kind = BadTimingKind::Incomplete;
            e.found = voices[0];
            e.expected = mLen;
            out.push_back(e);
        }

        //! Voice too long: a voice beyond the first holds more than the measure length.
        for (mu::engraving::voice_idx_t v = 1; v < mu::engraving::VOICES; ++v)
        {
            if (voices[v] > mLen)
            {
                BadTimingProblem e;
                e.measureIndex0 = measureIndex0;
                e.measureNumber1 = measureNumber1;
                e.staffIdx = static_cast<int32_t>(staffIdx);
                e.kind = BadTimingKind::VoiceTooLong;
                e.voice = static_cast<int32_t>(v);
                e.found = voices[v];
                e.expected = mLen;
                out.push_back(e);
            }
        }
    }

    return;
}

std::vector<BadTimingProblem> scanScoreForBadTiming(const mu::engraving::Score* score)
{
    std::vector<BadTimingProblem> out;

    if (!score)
    {
        return out;
    }

    int32_t measureIndex0 = 0;
    for (const mu::engraving::Measure* m = score->firstMeasure(); m; m = m->nextMeasure())
    {
        scanMeasure(m, measureIndex0, out);
        ++measureIndex0;
    }

    return out;
}
}
