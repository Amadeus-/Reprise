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

#include "partinstrumentassign.h"

#include "global/types/id.h"
#include "global/types/translatablestring.h"

#include "notation/inotationundostack.h"

#include "notation/imasternotation.h"
#include "notation/inotationparts.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationelements.h"
#include "notation/notationtypes.h"
#include "notation/types/instrumentstypes.h"

#include "engraving/dom/clef.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/interval.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/select.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/stafftype.h"

#include "engraving/editing/editclef.h"
#include "engraving/editing/editpart.h"

#include "engraving/rw/xmlwriter.h"

#include "global/log.h"

using namespace mu::engraving;

namespace mu::reprise {
int32_t allIntervalsIndexFor(int32_t diatonic, int32_t chromatic)
{
    for (size_t i = 0; i < Interval::allIntervals.size(); ++i)
    {
        const Interval& iv = Interval::allIntervals.at(i);
        if (iv.diatonic == diatonic && iv.chromatic == chromatic)
        {
            return static_cast<int32_t>(i);
        }
    }

    return -1;
}

const InstrumentTemplate* findInstrumentTemplateById(const QString& templateId)
{
    return searchTemplate(muse::String::fromQString(templateId));
}

AssignResult assignInstrumentToPart(mu::notation::INotationPtr notation, const QString& partId,
                                    const InstrumentTemplate* templ, const QString& nameInScore,
                                    const QString& shortNameInScore)
{
    using namespace mu::notation;

    AssignResult r;
    r.partId = partId;

    if (!notation)
    {
        r.error = "no notation";
        return r;
    }
    if (!templ)
    {
        r.error = "null instrument template";
        return r;
    }

    r.templateId = templ->id.toQString();
    r.instrumentName = templ->trackName.toQString();

    IMasterNotationPtr master = notation->masterNotation();
    if (!master)
    {
        r.error = "no master notation";
        return r;
    }

    INotationPartsPtr parts = master->parts();
    INotationPtr masterNot = master->notation();
    MasterScore* score = master->masterScore();
    if (!parts || !masterNot || !score)
    {
        r.error = "no parts / master notation / master score";
        return r;
    }

    const muse::ID pid(partId);
    const Part* part = parts->part(pid);
    if (!part)
    {
        r.error = "part not found: " + partId;
        return r;
    }

    if (part->staves().empty())
    {
        r.error = "part has no staves";
        return r;
    }

    const staff_idx_t staffStart = part->staves().front()->idx();
    const staff_idx_t staffEnd = staffStart + part->staves().size();   // exclusive
    r.staffStart = static_cast<int32_t>(staffStart);
    r.staffEnd = static_cast<int32_t>(staffEnd);

    //! (a) Replace the instrument. muse recomputes the WRITTEN pitch (TPC2) from the preserved concert pitch (TPC1); the
    //! concert pitch and sounding pitch are left unchanged (the S0 spike traced this). The compensation below fixes it.
    mu::notation::InstrumentKey key;
    key.partId = pid;
    key.instrumentId = part->instrumentId();
    key.tick = Part::MAIN_INSTRUMENT_TICK;

    //! 0.21.9 STAFF-NAME PRESERVATION. Capture the part's CURRENT long/short staff names (stored as xml text) BEFORE the
    //! replace. muse's replaceInstrument would otherwise install the template's names, clobbering the scanned labels. The
    //! names to display are set on the replacement Instrument BEFORE install (replacePartInstrument copies the passed
    //! Instrument via ChangePart, so these names persist through the replace + the later compensating transpose, and the
    //! staff label re-renders from them). Override when non-null (plain text -> xml-escaped), else restore the captured
    //! originals so the default (no-override) path leaves the displayed names EXACTLY as they were.
    const mu::engraving::String origLong = part->longName();
    const mu::engraving::String origShort = part->shortName();

    Instrument instrument = Instrument::fromTemplate(templ);

    const mu::engraving::String applyLong = nameInScore.isNull()
                                            ? origLong
                                            : XmlWriter::xmlString(mu::engraving::String::fromQString(nameInScore));
    const mu::engraving::String applyShort = shortNameInScore.isNull()
                                             ? origShort
                                             : XmlWriter::xmlString(mu::engraving::String::fromQString(shortNameInScore));
    instrument.setLongName(applyLong);
    instrument.setShortName(applyShort);

    const StaffType* staffType = templ->staffTypePreset;
    if (!staffType)
    {
        staffType = StaffType::getDefaultPreset(templ->staffGroup);
    }

    parts->replaceInstrument(key, instrument, staffType);

    //! (a2) Apply the TEMPLATE clef. Audiveris stamps whatever clef it detected on the source page (e.g. bass clef for a
    //! bass-clef etude); replaceInstrument updates the staff's default clef but does NOT rewrite the explicit measure-1
    //! header Clef element, so without this a clarinet assigned over a bass-clef scan would stay in bass clef. Mirror
    //! muse's own instrument-change clef path (instrchange.cpp:107-119): per staff, pick the template clef for the current
    //! concert-pitch mode and -- only when its symbol differs from the clef currently shown -- replace the header clef via
    //! EditClef::undoChangeClef, anchored on the first measure (forInstrumentChange=true). undoChangeClef iterates the
    //! linked staff list, so parts/linked staves are covered. Runs in its OWN undo transaction (the facade idiom), since
    //! replaceInstrument's transaction has already committed.
    Measure* firstMeasure = score->firstMeasure();
    if (firstMeasure)
    {
        const bool concertPitch = score->style().styleB(Sid::concertPitch);
        masterNot->undoStack()->transaction(muse::TranslatableString("reprise", "Apply instrument clef"),
                                            [&](mu::engraving::Transaction& tx)
        {
            staff_idx_t staffOffset = 0;
            for (Staff* staff : part->staves())
            {
                const ClefTypeList ctl = templ->clefType(staffOffset);
                const ClefType newClef = concertPitch ? ctl.concertClef : ctl.transposingClef;
                const ClefType curClef = staff->clef(Fraction(0, 1));
                if (ClefInfo::symId(curClef) != ClefInfo::symId(newClef))
                {
                    EditClef::undoChangeClef(tx, score, staff, firstMeasure, newClef, true);
                }

                ++staffOffset;
            }
        });
    }

    //! (b) Compensation interval = the MAGNITUDE of the template transpose, applied DOWN. Split into whole octaves (each a
    //! Perfect Octave = allIntervals[25], spelling-preserving) plus a reduced simple interval. allIntervals only spans up
    //! to a Perfect Octave, so a COMPOUND interval (e.g. tenor sax's major 9th) MUST be split or it has no table index.
    const Interval tr = templ->transpose;
    r.transposeDiatonic = tr.diatonic;
    r.transposeChromatic = tr.chromatic;

    if (tr.isZero())
    {
        //! Non-transposing template (concert instrument): the replace is all that is needed.
        r.compensated = false;
        r.ok = true;
        return r;
    }

    const int32_t d = tr.diatonic < 0 ? -tr.diatonic : tr.diatonic;
    const int32_t c = tr.chromatic < 0 ? -tr.chromatic : tr.chromatic;

    const int32_t octaves = c / 12;
    const int32_t remChromatic = c - octaves * 12;
    const int32_t remDiatonic = d - octaves * 7;
    r.octavesDown = octaves;

    int32_t reducedIdx = -1;
    if (remChromatic != 0 || remDiatonic != 0)
    {
        reducedIdx = allIntervalsIndexFor(remDiatonic, remChromatic);
        if (reducedIdx < 0)
        {
            r.error = QString("could not map reduced interval (diatonic=%1 chromatic=%2) to allIntervals")
                      .arg(remDiatonic).arg(remChromatic);
            return r;   // honest failure: the instrument was replaced but the compensation could not be computed
        }
    }
    r.reducedIntervalIndex = reducedIdx;

    INotationInteractionPtr interaction = masterNot->interaction();
    if (!interaction)
    {
        r.error = "no master interaction";
        return r;
    }

    //! (c) Select the part's staves across the whole score. endSegment = nullptr is the documented "to the last segment of
    //! the final measure" case (select.cpp rangeIsValid). We re-select before EACH transpose because the facade transpose
    //! opens its own transaction + layout, which can reset the live selection.
    auto selectPartRange = [&]() -> bool
    {
        Measure* firstM = score->firstMeasure();
        if (!firstM)
        {
            return false;
        }

        Segment* s1 = firstM->first(SegmentType::ChordRest);
        if (!s1)
        {
            return false;
        }

        score->deselectAll();
        score->selection().setRange(s1, nullptr, staffStart, staffEnd);
        score->selection().updateSelectedElements();

        return score->selection().isRange();
    };

    //! (d) BY_INTERVAL DOWN. needTransposeKeys=TRUE: Audiveris stores the printed WRITTEN key as CONCERT (no <transpose>),
    //! so after replaceInstrument the displayed key drifts UP by the instrument interval (replaceInstrument re-derives
    //! displayed = concertKey + transpose) while concertKey stays = the printed key. To preserve the PAGE (written key ==
    //! printed), the concert key must drop by the interval along with the notes; transpose() then re-derives the displayed
    //! key back to the printed value. With trKeys=TRUE, transpose() drops each keysig's concertKey by the interval
    //! (transpose.cpp ChangeKeySig path, via EditKeySig::undoChangeKeySig which re-derives the displayed key from the new
    //! concertKey + the now-active instrument transpose). NO double-shift: undoChangeKeySig's needsUpdate guard is false
    //! because the instrument transpose already equals the staff transpose (no transpositionChanged re-fire). The Perfect-
    //! Octave steps are auto-neutralised for keys by transpose()'s fullOctave guard (an octave shift leaves the key sig
    //! unchanged), so only the reduced simple-interval step actually moves the key -- correct, since keys are octave-
    //! invariant. needTransposeChordNames=TRUE: chord symbols (harmony/fretboard) are compensated ALONGSIDE the notes and
    //! key, so a transposing part's WRITTEN chord root is PRESERVED (== the printed page) while the sounding/concert root
    //! drops by the interval -- exactly mirroring the note/key compensation. replaceInstrument drifts the stored (written)
    //! root UP by the instrument interval (it has no concert-root reference to recompute from, so it is left shifted); the
    //! compensating DOWN transpose via transpose.cpp transposeHarmony brings it back to the printed root. WITHOUT this flag
    //! the chord root is left drifted (a Bb clarinet's printed C chord becomes a written D -- inconsistent with the F# notes
    //! it sits over). PROVEN by MCP export-diff A/B: flag OFF -> written <root> 16 (D); flag ON -> written <root> 14 (C),
    //! notes/key byte-identical either way (concert <root> drops C->Bb). So the chord tracks the notes in both views.
    auto transposeByIndex = [&](int32_t idx) -> bool
    {
        if (!selectPartRange())
        {
            return false;
        }

        mu::notation::TransposeOptions opts;
        opts.mode = mu::engraving::TransposeMode::BY_INTERVAL;
        opts.direction = mu::engraving::TransposeDirection::DOWN;
        opts.key = mu::engraving::Key::C;
        opts.interval = static_cast<int>(idx);
        opts.needTransposeKeys = true;
        opts.needTransposeChordNames = true;
        opts.needTransposeDoubleSharpsFlats = false;

        return interaction->transpose(opts);
    };

    const int32_t kPerfectOctaveIdx = 25;   // allIntervals[25] = Interval(7, 12) = Perfect Octave
    bool okAll = true;

    for (int32_t i = 0; i < octaves; ++i)
    {
        okAll = transposeByIndex(kPerfectOctaveIdx) && okAll;
    }

    if (reducedIdx >= 0)
    {
        okAll = transposeByIndex(reducedIdx) && okAll;
    }

    interaction->clearSelection();

    r.compensated = true;
    r.ok = okAll;
    if (!okAll)
    {
        r.error = "one or more compensating transposes returned false";
    }

    LOGI() << "Reprise assignInstrumentToPart: part=" << partId << " templ=" << r.templateId
           << " transpose(d=" << r.transposeDiatonic << ",c=" << r.transposeChromatic << ")"
           << " octavesDown=" << octaves << " reducedIdx=" << reducedIdx << " ok=" << r.ok;

    return r;
}

bool setPartNamesInScore(mu::notation::INotationPtr notation, const QString& partId, const QString& nameInScore,
                         const QString& shortNameInScore)
{
    using namespace mu::notation;

    if (!notation)
    {
        return false;
    }

    IMasterNotationPtr master = notation->masterNotation();
    if (!master)
    {
        return false;
    }

    INotationPtr masterNot = master->notation();
    MasterScore* score = master->masterScore();
    if (!masterNot || !score || !masterNot->undoStack())
    {
        return false;
    }

    const muse::ID pid(partId);
    Part* part = score->partById(pid);
    if (!part)
    {
        return false;
    }

    //! Name-only apply (no instrument change). Set the displayed LONG (always) and SHORT (only when provided) staff names on
    //! the main instrument via the native undo commands (plain text -> xml-escaped). Runs in its OWN transaction (the facade
    //! idiom), mirroring assignInstrumentToPart's clef transaction.
    masterNot->undoStack()->transaction(muse::TranslatableString("reprise", "Set instrument name"),
                                        [&](mu::engraving::Transaction& tx)
    {
        EditPart::setInstrumentName(tx, score, part, Part::MAIN_INSTRUMENT_TICK,
                                    XmlWriter::xmlString(mu::engraving::String::fromQString(nameInScore)));
        //! 0.22.5 FIX: set the SHORT whenever a value is PROVIDED (non-null). An explicitly EMPTY short CLEARS the
        //! abbreviature (sets an empty StaffName), which muse honors by rendering NO label on subsequent systems -- this is
        //! how a blank "Short name" in the Confirm dialog is now applied. A NULL short (not provided) is still skipped,
        //! leaving the current short untouched. (Was: empty == skip, which dropped the blank-means-no-label intent and left
        //! the scanned/long short in place, so later systems wrongly repeated the staff name.)
        if (!shortNameInScore.isNull())
        {
            EditPart::setInstrumentAbbreviature(tx, score, part, Part::MAIN_INSTRUMENT_TICK,
                                                XmlWriter::xmlString(mu::engraving::String::fromQString(shortNameInScore)));
        }
    });

    LOGI() << "Reprise setPartNamesInScore: part=" << partId << " long='" << nameInScore << "' short='" << shortNameInScore << "'";

    return true;
}
}
