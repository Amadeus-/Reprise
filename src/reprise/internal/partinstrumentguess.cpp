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

#include "partinstrumentguess.h"

#include <vector>

#include <QRegularExpression>
#include <QStringList>

#include "global/types/string.h"

#include "engraving/dom/instrtemplate.h"

#include "partinstrumentassign.h"

using namespace mu::engraving;
using muse::String;

namespace mu::reprise {
//! Common OCR / colloquial short-forms -> the canonical instruments.xml longName the exact scorer hits. Kept small and
//! high-precision: each entry is a WHOLE-STRING replacement applied after the transposition token + trailing number are
//! stripped. (A wrong expansion is harmless -- the F1 confidence gate keeps the importer-detected instrument when the final
//! exact match fails.) The canonical targets are MuseScore trackName/longName spellings ("Alto Saxophone", "Violoncello"...).
struct NameAlias
{
    const char* from;
    const char* to;
};

static const NameAlias kNameAliases[] = {
    { "alto sax", "alto saxophone" },
    { "tenor sax", "tenor saxophone" },
    { "soprano sax", "soprano saxophone" },
    { "baritone sax", "baritone saxophone" },
    { "bari sax", "baritone saxophone" },
    { "sax", "saxophone" },
    { "french horn", "horn" },
    { "cello", "violoncello" },
    { "double bass", "contrabass" },
    { "string bass", "contrabass" },
    { "upright bass", "contrabass" },
    { "vln", "violin" },
    { "vn", "violin" },
    { "vla", "viola" },
    { "vc", "violoncello" },
    { "vcl", "violoncello" },
    { "cb", "contrabass" },
    { "picc", "piccolo" },
    { "fl", "flute" },
    { "ob", "oboe" },
    { "cl", "clarinet" },
    { "bsn", "bassoon" },
    { "tpt", "trumpet" },
    { "tbn", "trombone" },
    { "euph", "euphonium" },
    { "timp", "timpani" },
    { "clarinetto", "clarinet" },
    { "flauto", "flute" },
    { "fagotto", "bassoon" },
    { "corno", "horn" },
    { "tromba", "trumpet" },
    { "violino", "violin" },
    { "contrabbasso", "contrabass" }
};

//! Canonical key spelling from a regex's letter + accidental captures ("b"+"b"/"flat"/"♭" -> "B♭").
static QString canonicalKey(const QString& letter, const QString& wordAcc, const QString& symAcc)
{
    QString key = letter.toUpper();
    const QString acc = (wordAcc.isEmpty() ? symAcc : wordAcc).toLower();
    if (acc == "flat" || acc == "b" || acc == QString::fromUtf8("♭"))
    {
        key += QString::fromUtf8("♭");
    }
    else if (acc == "sharp" || acc == "#" || acc == QString::fromUtf8("♯"))
    {
        key += QString::fromUtf8("♯");
    }

    return key;
}

//! The normalizer proper; `keyOut` (optional) receives the transposition key found in the raw name ("B♭", "E♭", "F"...) or empty.
static QString normalizeWithKey(const QString& raw, QString* keyOut)
{
    if (keyOut)
    {
        keyOut->clear();
    }

    QString s = raw.trimmed().toLower();
    if (s.isEmpty())
    {
        return s;
    }

    //! OCR often leaves abbreviation periods ("Cl. 1", "Alto Sax."): they carry no information here.
    s.replace('.', ' ');

    //! Transposition token as a SUFFIX: " in b-flat", " in bb", " in eb", " in f" ... (clarinet/trumpet/horn names). The
    //! boundary is a not-followed-by-letter/digit lookahead (NOT \b: a trailing flat glyph is non-word, so \b fails at end).
    //! The key is CAPTURED (it picks between same-named templates later) and the token removed so the name can match.
    static const QRegularExpression transposeRe(
        "\\s+in\\s+([a-g])(?:[-\\s]*(flat|sharp)|(♭|♯|b|#))?(?![\\p{L}\\p{N}])",
        QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatch m = transposeRe.match(s);
    if (m.hasMatch())
    {
        if (keyOut)
        {
            *keyOut = canonicalKey(m.captured(1), m.captured(2), m.captured(3));
        }
        s.remove(m.capturedStart(0), m.capturedLength(0));
    }
    else
    {
        //! Transposition token as a PREFIX: "Bb Clarinet", "B flat Clarinet", "F Horn", "E♭ Alto Sax".
        static const QRegularExpression prefixRe(
            "^([a-g])(?:[-\\s]*(flat|sharp)|(♭|♯|b|#))?\\s+(?=\\S)",
            QRegularExpression::CaseInsensitiveOption);
        QRegularExpressionMatch pm = prefixRe.match(s);
        if (pm.hasMatch())
        {
            if (keyOut)
            {
                *keyOut = canonicalKey(pm.captured(1), pm.captured(2), pm.captured(3));
            }
            s.remove(0, pm.capturedLength(0));
        }
    }

    //! Strip a trailing instance marker: a number ("violin 2"), a roman numeral ("flute ii"), or a "no. 2" / "#2" tail -- the
    //! template name never carries it, and leaving it defeats the exact match.
    static const QRegularExpression trailingNumRe(
        "\\s+(?:no\\.?\\s*)?(?:#\\s*)?(?:\\d+|[ivx]+)\\s*$",
        QRegularExpression::CaseInsensitiveOption);
    s.remove(trailingNumRe);

    //! Collapse any doubled whitespace the removals left, then trim.
    static const QRegularExpression wsRe("\\s+");
    s.replace(wsRe, " ");
    s = s.trimmed();

    //! Whole-string alias expansion (first exact hit wins).
    for (const NameAlias& a : kNameAliases)
    {
        if (s == QString::fromUtf8(a.from))
        {
            s = QString::fromUtf8(a.to);
            break;
        }
    }

    return s;
}

QString normalizeInstrumentName(const QString& raw)
{
    return normalizeWithKey(raw, nullptr);
}

//! Generic placeholder names Audiveris / MusicXML importers emit when no real instrument was read. They must NEVER be treated as
//! a recognized instrument (neither as the part name, nor as the importer's detected trackName, nor as a generic musicXmlId hit).
static bool isPlaceholderName(const QString& normalizedLower)
{
    //! The trailing three are Audiveris's arbitrary GM synth-voice-family DEFAULT track-names (General MIDI programs 53/54/55:
    //! Choir Aahs / Voice Oohs / Synth Voice). Audiveris emits one of these when it recognised staves but no real instrument --
    //! e.g. an organ PEDAL part -- so they must NOT be trusted as a confident guess (they drop the part to amber "please assign"
    //! instead of a confident-wrong green). Compared against the trimmed/lowercased normalized form (normalizeWithKey toLower).
    static const char* kPlaceholders[] = { "", "voice", "piano", "grand piano", "musicxml part", "part", "unknown", "instrument",
                                           "voice oohs", "choir aahs", "synth voice" };
    for (const char* p : kPlaceholders)
    {
        if (normalizedLower == QString::fromUtf8(p))
        {
            return true;
        }
    }

    return false;
}

//! Among templates that share the winner's trackName + longName (clarinet in B-flat / E-flat / A ...; horn in F / E-flat ...),
//! pick the one matching the transposition key parsed from the scanned name; with no key, the template flagged default ('*').
//! `keyMismatch` is set when a key WAS given but no sibling carries it (-> the caller must not call that confident).
static const InstrumentTemplate* pickTransposeVariant(const InstrumentTemplate* winner, const QString& key, bool& keyMismatch)
{
    keyMismatch = false;
    if (!winner || winner->trackName.isEmpty())
    {
        return winner;
    }

    std::vector<const InstrumentTemplate*> siblings;
    for (const InstrumentGroup* g : instrumentGroups)
    {
        for (const InstrumentTemplate* it : g->instrumentTemplates)
        {
            if (it->useDrumset == winner->useDrumset && it->trackName.isEqualIgnoreCase(winner->trackName)
                && it->instrumentName.longName().isEqualIgnoreCase(winner->instrumentName.longName()))
            {
                siblings.push_back(it);
            }
        }
    }

    if (siblings.size() < 2)
    {
        return winner;
    }

    if (!key.isEmpty())
    {
        for (const InstrumentTemplate* it : siblings)
        {
            QString tn = it->trait.name.toQString().trimmed();
            if (tn.startsWith('*'))
            {
                tn.remove(0, 1);
            }

            if (it->trait.type == TraitType::Transposition && tn.compare(key, Qt::CaseInsensitive) == 0)
            {
                return it;
            }
        }

        keyMismatch = true;
    }

    for (const InstrumentTemplate* it : siblings)
    {
        if (it->trait.isDefault)
        {
            return it;
        }
    }

    return winner;
}

//! Does any candidate name EXACTLY (case-insensitively) equal the matched template's trackName or longName? This is the F1
//! confidence signal: a trackName/longName hit is strong (an instrument the user clearly named), whereas a shortName-only or
//! regex-fallback (drum/piano) result is NOT confident, so the caller keeps the importer-detected instrument.
static bool isConfidentHit(const InstrumentTemplate* templ, const std::vector<String>& candidates)
{
    if (!templ)
    {
        return false;
    }

    for (const String& c : candidates)
    {
        if (c.isEmpty())
        {
            continue;
        }

        if (c.isEqualIgnoreCase(templ->trackName) || c.isEqualIgnoreCase(templ->instrumentName.longName()))
        {
            return true;
        }
    }

    return false;
}

InstrumentGuess guessInstrumentForPart(const QString& recognizedName, const QString& trackName, const QString& musicXmlId)
{
    InstrumentGuess g;

    //! The candidate name list, strongest first: the normalized recognized <part-name>, then the raw recognized name, then the
    //! importer's own trackName. The exact scorer ORs across the whole list, so adding the raw forms only helps.
    //! Generic placeholders ("Voice", "Grand Piano", "MusicXML Part", empty ...) are never candidates: otherwise the importer's
    //! own detected trackName ("Grand Piano") would exact-match its own template and masquerade as a confident guess.
    QString key;
    const QString normalized = normalizeWithKey(recognizedName, &key);

    std::vector<String> candidates;
    if (!isPlaceholderName(normalized))
    {
        candidates.push_back(String::fromQString(normalized));
        if (recognizedName.trimmed().toLower() != normalized)
        {
            candidates.push_back(String::fromQString(recognizedName.trimmed()));
        }
    }
    const QString normTrack = normalizeInstrumentName(trackName);
    if (!isPlaceholderName(normTrack))
    {
        candidates.push_back(String::fromQString(normTrack));
    }

    //! A valid, specific musicXmlId is the single strongest signal (an exact instruments.xml id). Audiveris usually emits a
    //! generic one, but when it is specific it wins outright and is treated as confident.
    if (!musicXmlId.trimmed().isEmpty())
    {
        const InstrumentTemplate* byMxml = searchTemplateForMusicXmlId(String::fromQString(musicXmlId.trimmed()));
        if (byMxml && !isPlaceholderName(byMxml->trackName.toQString().trimmed().toLower()))
        {
            g.confident = true;
            g.templateId = byMxml->id.toQString();
            g.instrumentName = byMxml->trackName.toQString();
            return g;
        }
    }

    if (candidates.empty())
    {
        return g;
    }

    //! EXACT-match scorer (case-insensitive). Non-null means a trackName/longName/shortName hit; null triggers its internal
    //! regex fallback (drum/percussion/piano) which we classify as NOT confident below.
    const InstrumentTemplate* match = searchTemplateForInstrNameList(candidates, /*useDrumset*/ false, /*caseSensitive*/ false);
    if (match)
    {
        //! Same-named siblings (Clarinet in B-flat / E-flat / A; Horn in F / E-flat) tie in the scorer, which just returns the first
        //! in file order -- pick the one matching the parsed transposition key (or the default flagged one).
        bool keyMismatch = false;
        match = pickTransposeVariant(match, key, keyMismatch);

        g.templateId = match->id.toQString();
        g.instrumentName = match->trackName.toQString();
        g.confident = isConfidentHit(match, candidates) && !keyMismatch && !isPlaceholderName(match->trackName.toQString().trimmed().toLower());
    }

    return g;
}

QString instrumentTransposeLabel(int32_t chromatic, bool isZero)
{
    if (isZero)
    {
        return QString();
    }

    static const char* kFlatNames[12] = {
        "C", "D♭", "D", "E♭", "E", "F", "G♭", "G", "A♭", "A", "B♭", "B"
    };

    const int32_t pc = (((chromatic % 12) + 12) % 12);

    return QString::fromUtf8(kFlatNames[pc]);
}

bool isScannedNamePlaceholder(const QString& rawName)
{
    //! normalizeInstrumentName already returns a trimmed, lowercased form -- exactly what the file-local isPlaceholderName wants.
    return isPlaceholderName(normalizeInstrumentName(rawName));
}

QString instrumentNumberSuffix(const QString& name)
{
    const QString s = name.trimmed();
    if (s.isEmpty())
    {
        return QString();
    }

    //! A trailing Arabic number or Roman numeral ("Soprano II", "Violin 2"); the token must be preceded by whitespace or the
    //! string start so a real word that happens to end in these letters is not clipped.
    static const QRegularExpression trailRe("(?:^|\\s)(\\d+|[ivxlcm]+)\\s*$", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch tm = trailRe.match(s);
    if (tm.hasMatch())
    {
        return tm.captured(1).toUpper();
    }

    //! A leading Arabic number or Roman numeral followed by a space ("I Soprano", "2 Violin"); the trailing space requirement
    //! keeps a single-word name (e.g. "Viola") from matching its own leading letters.
    static const QRegularExpression leadRe("^(\\d+|[ivxlcm]+)(?=\\s)", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch lm = leadRe.match(s);
    if (lm.hasMatch())
    {
        return lm.captured(1).toUpper();
    }

    return QString();
}

QString abbreviateInstrumentName(const QString& name)
{
    const QString s = name.trimmed();
    if (s.isEmpty())
    {
        return QString();
    }

    static const QRegularExpression wsRe("\\s+");
    static const QRegularExpression numRe("^(?:\\d+|[ivxlcm]+)$", QRegularExpression::CaseInsensitiveOption);
    const QStringList toks = s.split(wsRe, Qt::SkipEmptyParts);

    QStringList out;
    for (const QString& t : toks)
    {
        if (numRe.match(t).hasMatch())
        {
            out << t.toUpper();
        }
        else
        {
            out << (t.left(1).toUpper() + ".");
        }
    }

    return out.join(" ");
}

void defaultNamesInScore(const QString& scannedLong, const QString& templateLong, const QString& templateShort,
                         QString& outLong, QString& outShort)
{
    const QString scanned = scannedLong.trimmed();
    const QString tLong = templateLong.trimmed();
    const QString tShort = templateShort.trimmed();

    //! LONG: keep a real scanned name ("I Soprano", "Tenor"); defer to the template long only when the scan is a placeholder
    //! ("Voice") or empty; last resort is the scanned text itself (so the field is never blank).
    const bool scannedReal = !scanned.isEmpty() && !isScannedNamePlaceholder(scanned);
    outLong = scannedReal ? scanned : (!tLong.isEmpty() ? tLong : scanned);

    //! SHORT: the template short plus any scanned instance suffix ("S." + "I" = "S. I"); with no template short, abbreviate the
    //! long name. Never the raw scanned short (OMR shorts are poor / identical across like parts, the BUG-4 root cause).
    const QString suffix = instrumentNumberSuffix(scanned);
    if (!tShort.isEmpty())
    {
        outShort = suffix.isEmpty() ? tShort : (tShort + " " + suffix);
    }
    else
    {
        //! No template short: abbreviate the long name's NON-numeral words, then append the scanned instance suffix so the result
        //! uses the SAME short-then-numeral form as the template-short branch ("I Soprano" -> "S. I", not the raw word-order "I S.").
        //! A name with no numeral is unaffected ("Tenor" -> "T.").
        static const QRegularExpression shortWsRe("\\s+");
        static const QRegularExpression shortNumRe("^(?:\\d+|[ivxlcm]+)$", QRegularExpression::CaseInsensitiveOption);
        QStringList baseToks;
        for (const QString& t : outLong.split(shortWsRe, Qt::SkipEmptyParts))
        {
            if (!shortNumRe.match(t).hasMatch())
            {
                baseToks << t;
            }
        }

        const QString abbrev = abbreviateInstrumentName(baseToks.join(" "));
        outShort = suffix.isEmpty() ? abbrev : (abbrev + " " + suffix);
    }
}

InstrumentClassification classifyInstrumentForPart(const QString& recognizedName, const QString& trackName, const QString& musicXmlId)
{
    InstrumentClassification c;
    c.raw = guessInstrumentForPart(recognizedName, trackName, musicXmlId);

    if (c.raw.confident && !c.raw.templateId.isEmpty())
    {
        c.confident = true;
        c.templateId = c.raw.templateId;
        c.instrumentName = c.raw.instrumentName;
        if (const InstrumentTemplate* t = findInstrumentTemplateById(c.raw.templateId))
        {
            c.isTransposing = !t->transpose.isZero();
            c.transposeLabel = instrumentTransposeLabel(t->transpose.chromatic, t->transpose.isZero());
        }
    }

    return c;
}

QString stripInstrumentNumber(const QString& name)
{
    const QString s = name.trimmed();
    if (s.isEmpty())
    {
        return s;
    }

    //! A trailing instance marker ("Soprano II", "Sop. I", "Violin 2"): the numeral run must sit at the end, preceded by
    //! whitespace or the string start, so a real word that happens to end in Roman letters is not clipped. Cut it off and trim.
    static const QRegularExpression trailRe("(?:^|\\s+)(?:\\d+|[ivxlcm]+)\\s*$", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch tm = trailRe.match(s);
    if (tm.hasMatch())
    {
        const QString out = s.left(tm.capturedStart(0)).trimmed();
        return out.isEmpty() ? s : out;   //! never return a blank long from a numeral-only name
    }

    //! A leading instance marker ("I Soprano", "2 Violin"): a numeral run at the start followed by whitespace.
    static const QRegularExpression leadRe("^(?:\\d+|[ivxlcm]+)\\s+", QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch lm = leadRe.match(s);
    if (lm.hasMatch())
    {
        const QString out = s.mid(lm.capturedLength(0)).trimmed();
        return out.isEmpty() ? s : out;
    }

    return s;
}

bool isGenericInstrumentTemplateName(const QString& trackName)
{
    //! normalizeInstrumentName trims + lowercases + strips any trailing instance number, so "Voice 2" / "Instrument 1" fold in.
    const QString n = normalizeInstrumentName(trackName);
    static const char* kGeneric[] = { "", "voice", "musicxml part", "part", "unknown", "instrument" };
    for (const char* g : kGeneric)
    {
        if (n == QString::fromUtf8(g))
        {
            return true;
        }
    }

    return false;
}

bool isGenericOrNumberLabel(const QString& name)
{
    const QString s = name.trimmed();
    if (s.isEmpty())
    {
        return true;
    }

    //! A bare instance number, with or without a "No."/"No"/"Nr."/"#" prefix: "4", "No. 4", "No.4", "No 4", "Nr 4", "#4". This is
    //! the "No. 4" scan-label case -- a part numbered, not named.
    static const QRegularExpression numberRe("^(no\\.?|nr\\.?|#)?\\s*\\d+$", QRegularExpression::CaseInsensitiveOption);
    if (numberRe.match(s).hasMatch())
    {
        return true;
    }

    //! A lone "number" marker with NO digit ("No", "No.", "Nr", "Nr.", "#"): the NUMBER-STRIPPED residue of a "No. 4" label (the
    //! caller strips the trailing numeral before storing, so "No. 4" is remembered as "No."). Never a real instrument name.
    static const QRegularExpression markerRe("^(no\\.?|nr\\.?|#)$", QRegularExpression::CaseInsensitiveOption);
    if (markerRe.match(s).hasMatch())
    {
        return true;
    }

    //! A lone Roman-numeral instance marker ("IV", "iii", "X"). RESTRICTED to the I/V/X letters (covers instance numbers 1..39)
    //! so a real instrument abbreviation carrying the larger Roman letters -- "Cl" (C/L), "Vc" (C), "Vd" (D) -- is NOT caught;
    //! those are rememberable. Conservative by design (see the header note).
    static const QRegularExpression romanRe("^[ivx]+$", QRegularExpression::CaseInsensitiveOption);
    if (romanRe.match(s).hasMatch())
    {
        return true;
    }

    return false;
}

void applyNamePrefToDefaults(const QString& scannedLong, const QString& prefLong, const QString& prefShortStem,
                             QString& outLong, QString& outShort)
{
    const QString suffix = instrumentNumberSuffix(scannedLong.trimmed());

    //! SHORT: remembered stem + the part's own re-derived scan number suffix (short-then-numeral), per the 0.21.12 join. Applied
    //! only when the stem is non-empty, so a pref that never recorded a short leaves the generic default untouched. 0.26.2 SEED
    //! GATE: a stem that is a generic placeholder or a bare number / "No." / Roman-numeral label is INERT -- a pre-existing
    //! poisoned entry must never re-seed a new import.
    const QString stem = prefShortStem.trimmed();
    if (!stem.isEmpty() && !isScannedNamePlaceholder(stem) && !isGenericOrNumberLabel(stem))
    {
        outShort = suffix.isEmpty() ? stem : (stem + " " + suffix);
    }

    //! LONG: a NON-numbered part takes the remembered long; a NUMBERED part keeps its scanned numbered long (outLong as computed
    //! by defaultNamesInScore) so "II Soprano" is preserved rather than reconstructed from the base. 0.26.2 SEED GATE as above:
    //! skip a placeholder / number label so a bad "No. 4" -> piano entry (stored number-stripped as "No.") becomes inert.
    const QString longPref = prefLong.trimmed();
    if (suffix.isEmpty() && !longPref.isEmpty() && !isScannedNamePlaceholder(longPref) && !isGenericOrNumberLabel(longPref))
    {
        outLong = longPref;
    }

    return;
}
}
