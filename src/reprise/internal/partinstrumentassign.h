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
//! NOTE Reprise "instrument selection S1" COMPENSATION ENGINE (keystone). Audiveris OMR emits MusicXML with AS-WRITTEN
//! pitches and NO <transpose>, so muse imports every part NON-transposing (concert == written == printed). When we then
//! assign a real transposing instrument, muse's replaceInstrument -> Transpose::transpositionChanged recomputes only TPC2
//! (the WRITTEN pitch) from TPC1 (concert), preserving pitch/tpc1. That leaves concert == printed and written == printed
//! shifted UP by the instrument interval -- WRONG for us: the printed note on the page IS the written note, and the
//! sounding note must be the printed note transposed by the instrument interval. So AFTER replaceInstrument we apply a
//! COMPENSATING real transpose of the part's notes DOWN by the instrument's transpose interval: written returns to the
//! printed note and concert/sounding drops by the interval. Fork-side; muse\ untouched.

//! The outcome of one assignInstrumentToPart call -- carries enough detail for the --test MCP handler to report what it
//! did (the split interval, the staff range, the template transpose) without re-deriving it.
struct AssignResult
{
    bool ok = false;
    QString error;
    QString partId;
    QString templateId;
    QString instrumentName;

    //! The instrument template's transpose interval (written -> sounding), as read off instruments.xml. Negative = the
    //! sounding pitch is below the written pitch (every ordinary transposing wind is).
    int32_t transposeDiatonic = 0;
    int32_t transposeChromatic = 0;

    //! The compensating transpose we applied DOWN: `octavesDown` Perfect-Octave steps (allIntervals index 25) plus, when
    //! non-zero, the REDUCED interval `reducedIntervalIndex` (an allIntervals index, DOWN). -1 means no reduced component.
    int32_t octavesDown = 0;
    int32_t reducedIntervalIndex = -1;
    bool compensated = false;   // false for a non-transposing template (replace only)

    int32_t staffStart = 0;     // first staff index of the part (inclusive)
    int32_t staffEnd = 0;       // one past the last staff index of the part (exclusive)
};

//! Find the index into engraving::Interval::allIntervals whose (diatonic, chromatic) matches exactly; -1 if none. The
//! BY_INTERVAL transpose mode takes exactly this index (the same index the Transpose dialog's interval combo produces).
int32_t allIntervalsIndexFor(int32_t diatonic, int32_t chromatic);

//! Resolve an instrument template by its EXACT instruments.xml id (e.g. "bb-clarinet", "alto-saxophone", "horn",
//! "tenor-saxophone"); nullptr when no template has that id. Thin wrapper over engraving::searchTemplate.
const engraving::InstrumentTemplate* findInstrumentTemplateById(const QString& templateId);

//! Assign `templ` to the part `partId` of `notation` (its master) and, for a transposing template, apply the compensating
//! DOWN transpose so WRITTEN pitches stay equal to the printed scan and the SOUNDING pitch becomes correct. Steps:
//!  (a) replaceInstrument (muse recomputes written/TPC2, preserves concert/TPC1);
//!  (b) compute the compensation interval = |templ->transpose|, split into whole octaves + a reduced interval;
//!  (c) range-select the part's staves across the whole score;
//!  (d) transpose BY_INTERVAL DOWN: one Perfect-Octave step per octave, then the reduced interval (needTransposeKeys =
//!      false -- we do NOT re-shift the written key signature; it must stay the printed key);
//!  (e) clear the selection.
//! A non-transposing template (zero interval) does only step (a). Each facade transpose opens its OWN transaction, so the
//! part range is re-selected before every transpose. Returns a fully-populated AssignResult (ok=false + error on failure).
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
