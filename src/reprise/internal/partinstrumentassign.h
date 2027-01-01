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

#include <QString>

#include "notation/inotation.h"

namespace mu::engraving {
struct InstrumentTemplate;
}

namespace mu::reprise {
//! NOTE Reprise "instrument selection S1" PURE RELABEL (keystone, 0.39.0). Audiveris OMR emits MusicXML with AS-WRITTEN
//! pitches and NO <transpose>, so muse imports every part NON-transposing (concert == written == printed). Assigning an
//! instrument in the Confirm-import dialog is therefore a PURE RELABEL: it changes ONLY the displayed name and the
//! sound/MIDI (the template's channels / soundId), and leaves the recognized notes AND their (absent) transposition
//! EXACTLY as read -- no pitch shift, no display transposition. The mechanism: before replaceInstrument we ZERO the
//! replacement instrument's transpose (instrument.setTranspose(Interval())), so muse's transpositionChanged sees no change
//! and does not recompute TPC2 -- written == concert == printed is preserved, the Concert-pitch toggle is a no-op, and
//! playback sounds the printed pitches. The scanned clef is likewise left untouched. Fork-side; muse\ untouched.
//!
//! HISTORY: through 0.38.x this was a COMPENSATION ENGINE that, after replaceInstrument, transposed the part's notes/keys/
//! chords DOWN by the instrument interval so a transposing part printed at written pitch and exported a <transpose>. That
//! was reversed here per user decision (2027-01-01): assigning e.g. Piccolo was dropping every note two octaves. Accepted
//! trade-off: a genuinely transposed PRINTED part now plays at written pitch and exports no <transpose>.

//! The outcome of one assignInstrumentToPart call -- carries enough detail for the --test MCP handler to report what it
//! did (the split interval, the staff range, the template transpose) without re-deriving it.
struct AssignResult
{
    bool ok = false;
    QString error;
    QString partId;
    QString templateId;
    QString instrumentName;

    //! The instrument template's NOMINAL transpose interval (written -> sounding), as read off instruments.xml -- reported
    //! for the --test MCP surface only. 0.39.0: this is NOT applied to the part (the relabel installs a zeroed transpose);
    //! it just tells a caller what transposition the picked instrument nominally implies.
    int32_t transposeDiatonic = 0;
    int32_t transposeChromatic = 0;

    //! 0.39.0: DEAD for the pure relabel -- kept for the stable MCP result shape. They always stay at their no-op defaults
    //! (octavesDown=0, reducedIntervalIndex=-1) because no compensating transpose is ever applied.
    int32_t octavesDown = 0;
    int32_t reducedIntervalIndex = -1;
    bool compensated = false;   // 0.39.0: ALWAYS false -- assignment is a pure relabel, never a compensating transpose

    int32_t staffStart = 0;     // first staff index of the part (inclusive)
    int32_t staffEnd = 0;       // one past the last staff index of the part (exclusive)
};

//! Find the index into engraving::Interval::allIntervals whose (diatonic, chromatic) matches exactly; -1 if none. The
//! BY_INTERVAL transpose mode takes exactly this index (the same index the Transpose dialog's interval combo produces).
int32_t allIntervalsIndexFor(int32_t diatonic, int32_t chromatic);

//! Resolve an instrument template by its EXACT instruments.xml id (e.g. "bb-clarinet", "alto-saxophone", "horn",
//! "tenor-saxophone"); nullptr when no template has that id. Thin wrapper over engraving::searchTemplate.
const engraving::InstrumentTemplate* findInstrumentTemplateById(const QString& templateId);

//! Assign `templ` to the part `partId` of `notation` (its master) as a PURE RELABEL (0.39.0): change only the displayed
//! name and the sound/MIDI, leaving the recognized notes, key signatures, chord symbols, clef and (absent) transposition
//! EXACTLY as Audiveris read them. Steps:
//!  (a) build the replacement Instrument from `templ` and ZERO its transpose (instrument.setTranspose(Interval()));
//!  (a1) replaceInstrument -- with a zero transpose muse's transpositionChanged sees no change, so it does NOT recompute
//!       TPC2: written == concert == printed is preserved;
//!  (a2) leave the SCANNED clef untouched (no template-clef re-stamp -- a relabel must not move an 8va onto a plain scan);
//!  (b) report the template's nominal transpose and return (compensated is ALWAYS false; no note/key/chord transpose runs).
//! Returns a fully-populated AssignResult (ok=false + error on failure). Accepted trade-off (user 2027-01-01): a genuinely
//! transposed printed part then plays at written pitch and exports no <transpose>.
//!
//! 0.21.9 STAFF-NAME PRESERVATION: muse's replaceInstrument installs the TEMPLATE's long/short instrument names, clobbering
//! the scanned staff labels (e.g. the scanned "I Soprano" would become the Soprano template's "S."). To keep the printed
//! labels, the names to display are set on the replacement Instrument BEFORE it is installed (ChangePart copies the passed
//! Instrument, so its names persist through the replace + the compensating transpose, and the staff label re-renders from
//! them). `nameInScore` / `shortNameInScore`: when NON-NULL, the exact long / short name to apply (plain text, xml-escaped
//! here). When NULL (the default), the part's CURRENT long / short name is captured before the replace and restored after,
//! so the default behaviour with no override leaves the displayed staff names EXACTLY as they were -- only sound /
//! transposition / clef / range change. (A null QString is "not provided"; an explicitly empty QString("") means "apply an
//! empty name".)
AssignResult assignInstrumentToPart(mu::notation::INotationPtr notation, const QString& partId,
                                    const engraving::InstrumentTemplate* templ,
                                    const QString& nameInScore = QString(),
                                    const QString& shortNameInScore = QString());

//! 0.21.9 NAME-ONLY apply: set the part's displayed LONG (and SHORT) staff name WITHOUT changing its instrument -- the path
//! for a row whose instrument the user did NOT reassign but whose "Name in score" they edited (e.g. fixing a garbled OCR
//! label "Voice Oohs" -> "Voice"). Undo-wrapped via EditPart::setInstrumentName/setInstrumentAbbreviature (plain text
//! xml-escaped here). 0.22.5: an EXPLICITLY EMPTY (non-null) `shortNameInScore` CLEARS the short name (so muse shows no
//! label on subsequent systems -- how a blank Confirm-dialog "Short name" is honored); a NULL `shortNameInScore` (not
//! provided) leaves the current short untouched. Returns false on any missing link.
bool setPartNamesInScore(mu::notation::INotationPtr notation, const QString& partId, const QString& nameInScore,
                         const QString& shortNameInScore);
}
