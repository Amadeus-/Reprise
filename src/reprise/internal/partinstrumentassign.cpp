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

    //! (a) Replace the instrument -- a PURE RELABEL (0.39.0). We install the template with a ZEROED transpose (see below), so
    //! muse's replaceInstrument finds no transposition change and does NOT recompute the written pitch (TPC2): the scanned
    //! notes, their concert/written/sounding pitches, and the (absent) transposition are all left EXACTLY as Audiveris read
    //! them. No compensating transpose, no display transposition; the Concert-pitch toggle is a no-op and playback sounds the
    //! printed pitches. Accepted trade-off (user 2027-01-01): a genuinely transposed printed part then plays at written pitch
    //! and exports no <transpose>.
    mu::notation::InstrumentKey key;
    key.partId = pid;
    key.instrumentId = part->instrumentId();
    key.tick = Part::MAIN_INSTRUMENT_TICK;

    //! 0.21.9 STAFF-NAME PRESERVATION. Capture the part's CURRENT long/short staff names (stored as xml text) BEFORE the
    //! replace. muse's replaceInstrument would otherwise install the template's names, clobbering the scanned labels. The
    //! names to display are set on the replacement Instrument BEFORE install (replacePartInstrument copies the passed
    //! Instrument via ChangePart, so these names persist through the replace, and the staff label re-renders from them).
    //! Override when non-null (plain text -> xml-escaped), else restore the captured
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

    //! 0.39.0 PURE RELABEL: zero the replacement instrument's transpose. Assigning an instrument must change ONLY the label
    //! (name) and the sound/MIDI (channels / soundId carried from the template), never the recognized pitches or their
    //! transposition. With a zero transpose the part stays non-transposing (as Audiveris imported it), so written == concert
    //! == printed is preserved and the relabel-return below fires -- no note / key / chord transpose is ever applied.
    instrument.setTranspose(mu::engraving::Interval());

    const StaffType* staffType = templ->staffTypePreset;
    if (!staffType)
    {
        staffType = StaffType::getDefaultPreset(templ->staffGroup);
    }

    parts->replaceInstrument(key, instrument, staffType);

    //! (a2) 0.39.0 PURE RELABEL: the SCANNED clef is deliberately left UNTOUCHED. Earlier versions re-stamped the template's
    //! clef here (e.g. a clarinet assigned over a bass-clef scan was forced to treble), but a relabel must not alter what the
    //! page shows -- and several transposing templates carry an octave clef (piccolo = "treble 8va") that must NOT be stamped
    //! onto a plain-treble scan. replaceInstrument updates only the staff's DEFAULT clef; the explicit measure-1 header Clef
    //! element that Audiveris emitted stays exactly as read, so the displayed clef is unchanged.

    //! (b) 0.39.0 PURE RELABEL: report the template's NOMINAL transpose (for the --test MCP surface) and return. Because the
    //! installed instrument was zeroed above, there is NO compensation -- compensated=false and octavesDown /
    //! reducedIntervalIndex stay at their no-op defaults (0 / -1). The scanned notes, key signatures, chord symbols and
    //! (absent) transposition are left EXACTLY as Audiveris read them; the relabel is name + sound/MIDI only. (The former
    //! compensating DOWN-transpose engine -- whole-octave + reduced-interval BY_INTERVAL steps with key/chord tracking -- was
    //! removed here: a relabel must not move a single note.)
    const Interval tr = templ->transpose;
    r.transposeDiatonic = tr.diatonic;
    r.transposeChromatic = tr.chromatic;
    r.compensated = false;
    r.ok = true;

    LOGI() << "Reprise assignInstrumentToPart (relabel): part=" << partId << " templ=" << r.templateId
           << " nominalTranspose(d=" << r.transposeDiatonic << ",c=" << r.transposeChromatic << ") compensated=false";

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
