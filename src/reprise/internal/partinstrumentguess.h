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

namespace mu::reprise {
//! Reprise "instrument selection S1" AUTO-GUESS (F1). Audiveris OMR only ever labels a part "Voice" / "Piano" and emits no
//! <transpose>, but the scanned <part-name> often carries the TRUE instrument ("Clarinet in B-flat", "Alto Sax"). This
//! reprise-side normalizer takes the part's recognized name (+ the importer's trackName / musicXmlId as weaker aids),
//! normalizes it (lowercase; strip transposition tokens like "in B-flat"; strip trailing instance numbers; map common & OCR
//! short-forms, e.g. "Alto Sax" -> "Alto Saxophone"), then resolves it to an instruments.xml template with the engine's EXACT-
//! match scorer searchTemplateForInstrNameList (instrtemplate.cpp). The scorer is EXACT only (4x trackName + 2x longName +
//! 1x shortName), so the normalizer is the fuzzy front end. Pure logic, no IoC; the compensation engine
//! (partinstrumentassign) does the actual assignment -- this only picks the template id. muse\ untouched.

//! The outcome of one guess. `confident` is the F1 confidence gate: TRUE only when a normalized candidate EXACTLY matched the
//! matched template's trackName or longName (the strong signal) -> the caller PRE-FILLS the chosen template and marks the row
//! "guessed". FALSE means either no match, or only a regex/short-name fallback hit -> the caller KEEPS the importer-detected
//! instrument and marks the row "please assign". templateId / instrumentName are filled only when a template was resolved
//! (even for a non-confident regex fallback, so a caller may still surface it), empty otherwise.
struct InstrumentGuess
{
    bool confident = false;
    QString templateId;         // the resolved instruments.xml template id (e.g. "bb-clarinet"); empty when nothing resolved
    QString instrumentName;     // the resolved template's trackName, for display; empty when nothing resolved
};

//! Guess an instrument template for a part from its recognized <part-name> plus the importer's current trackName and
//! musicXmlId. Returns an InstrumentGuess (see above); never throws. An empty/garbage name yields a non-confident empty guess.
InstrumentGuess guessInstrumentForPart(const QString& recognizedName, const QString& trackName, const QString& musicXmlId);

//! The F1 CLASSIFICATION, shared by the Confirm dialog (part-based) and the dev guess-instrument-for-name oracle (name-based) so
//! both run ONE rule. `confident` here is the final row state: guessInstrumentForPart().confident AND a resolved template id
//! (-> Confident, badge "guessed", pre-filled); otherwise Unmatched ("please assign"; templateId/instrumentName/transposeLabel
//! cleared because the caller keeps the importer-detected instrument). transposeLabel is the chosen template's key ("B♭"...),
//! empty for a concert instrument; isTransposing mirrors a non-zero template interval.
struct InstrumentClassification
{
    bool confident = false;
    QString templateId;
    QString instrumentName;
    QString transposeLabel;
    bool isTransposing = false;
    InstrumentGuess raw;        // the unfiltered guess (a non-confident regex fallback may still carry a template here)
};

InstrumentClassification classifyInstrumentForPart(const QString& recognizedName, const QString& trackName, const QString& musicXmlId);

//! Short key label for a transpose interval's chromatic offset (flat-preferring spelling); empty for a zero interval.
QString instrumentTransposeLabel(int32_t chromatic, bool isZero);

//! Normalize a raw instrument/part name to a canonical form the exact scorer can hit: trimmed, lowercased, transposition
//! tokens ("in B-flat" / "in Eb" / "in F" ...) removed, trailing instance numbers/roman numerals dropped, and common OCR /
//! colloquial short-forms expanded ("alto sax" -> "alto saxophone"). Exposed for the guess + for unit-style reuse.
QString normalizeInstrumentName(const QString& raw);

//! 0.21.10 TWO-FIELD STAFF NAMES. Is a raw scanned part/staff name a generic placeholder ("Voice", "Grand Piano", "MusicXML
//! Part", empty ...) rather than a real name the user clearly wrote? Normalizes then checks the same placeholder set the guess
//! uses. Used to decide the "Name in score" LONG default: a real scanned name is kept; a placeholder defers to the instrument.
bool isScannedNamePlaceholder(const QString& rawName);

//! 0.21.10 TWO-FIELD STAFF NAMES. Extract a leading or trailing instance marker (an Arabic number or a Roman numeral) from a
//! scanned long name, e.g. "I Soprano" -> "I", "Soprano II" -> "II", "Violin 2" -> "2". Roman numerals are upper-cased; empty
//! when the name carries no numeral. Appended to an instrument's template short to build a numbered short ("S." + "I" = "S. I").
QString instrumentNumberSuffix(const QString& name);

//! 0.21.10 TWO-FIELD STAFF NAMES. A fallback short-name abbreviation of a long name when no instrument template short is
//! available: each word -> its leading letter + ".", a numeral word kept whole ("I Soprano" -> "I S.", "Tenor" -> "T.").
QString abbreviateInstrumentName(const QString& name);

//! 0.21.10 TWO-FIELD STAFF NAMES. Compute the DEFAULT "Name in score" (long) and "Short name" for a row from the scanned long
//! name + the chosen/guessed instrument template's base long/short names (both may be empty for an Unmatched row with no
//! template). LONG = the scanned long when it is a real non-placeholder name, else the template long (else the scanned text).
//! SHORT = the template short + any scanned number suffix ("S." + "I" = "S. I"), else an abbreviation of the long -- NEVER the
//! raw, often-poor scanned short. Pure logic, no IoC; the caller sets the row fields (respecting the user-edited dirty flags).
void defaultNamesInScore(const QString& scannedLong, const QString& templateLong, const QString& templateShort,
                         QString& outLong, QString& outShort);

//! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY. Remove a leading OR trailing instance marker (an Arabic number or Roman numeral)
//! from a name, preserving the rest and its case, e.g. "I Soprano" -> "Soprano", "Soprano II" -> "Soprano", "Sop. I" -> "Sop.",
//! "Piano" -> "Piano". The inverse-ish of instrumentNumberSuffix (which EXTRACTS the marker). Used to derive the number-stripped
//! name/short STEM that is remembered per instrument template. A name that is ONLY a numeral is returned unchanged (never blank).
QString stripInstrumentNumber(const QString& name);

//! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY. Is `trackName` a GENERIC placeholder instrument template name (Audiveris's default
//! "Voice" / "MusicXML Part" / "Part" / "Unknown" / "Instrument", or empty) rather than a concrete instrument worth remembering a
//! preference for? NOTE: unlike isScannedNamePlaceholder, this does NOT treat "Piano" / "Grand Piano" as generic -- those ARE
//! concrete instruments (the scanned-name placeholder set folds them in only because Audiveris labels unknown parts "Piano").
bool isGenericInstrumentTemplateName(const QString& trackName);

//! 0.26.2 DON'T-POISON-THE-MEMORY GATE. Is `name` a non-rememberable GENERIC/NUMBER label rather than a real instrument name --
//! a bare instance number or a "No. N" / "Nr. N" / "#N" part label ("No. 4", "4"), a lone "number" marker with no digit ("No.",
//! "Nr."), or a lone Roman-numeral instance marker ("IV", "iii")? Used alongside isScannedNamePlaceholder to stop an unrecognized
//! scan (whose only label was e.g. "No. 4") from being remembered against -- or re-seeded from -- an instrument template. The
//! Roman branch is DELIBERATELY restricted to the I/V/X letters (instance numbers 1..39) so a real instrument abbreviation built
//! from the larger Roman letters -- "Cl" (clarinet), "Vc" (cello) -- is never mis-caught.
bool isGenericOrNumberLabel(const QString& name);

//! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY. Overlay a REMEMBERED preference (prefLong + prefShortStem, both number-stripped)
//! onto already-computed auto-fill defaults (outLong/outShort, usually from defaultNamesInScore). SHORT becomes the remembered
//! stem + the part's OWN re-derived scan number suffix (short-then-numeral: "Sop." + scan "II" -> "Sop. II"; non-numbered ->
//! just "Sop."), applied only when the stem is non-empty. LONG becomes the remembered long for a NON-numbered part, but a
//! NUMBERED part KEEPS its scanned numbered long (preserving the validated keep-scanned-numbered-long behaviour). Pure logic;
//! the caller still honours the user-edited dirty flags when it writes the fields.
void applyNamePrefToDefaults(const QString& scannedLong, const QString& prefLong, const QString& prefShortStem,
                             QString& outLong, QString& outShort);
}
