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

#include "importconfirmmodel.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

#include "global/translation.h"
#include "global/types/translatablestring.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationundostack.h"
#include "notation/imasternotation.h"
#include "notation/inotationparts.h"
#include "notation/types/instrumentstypes.h"

#include "engraving/dom/part.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/interval.h"

#include "internal/partinstrumentguess.h"
#include "internal/partinstrumentassign.h"
#include "internal/instrumentnameprefs.h"

#include "project/iprojectsession.h"
#include "project/inotationproject.h"
#include "project/irecentfilescontroller.h"
#include "project/iprojectconfiguration.h"
#include "project/types/projecttypes.h"
#include "project/types/recentfile.h"

#include "internal/importconfirmstate.h"

//! Reprise 0.35.1: the reusable branded confirm dialog -- its static open() entry + the config/button structs. The re-import
//! collision prompt below is its first consumer.
#include "repriseconfirmdialogmodel.h"

#include "engraving/types/fraction.h"
#include "engraving/types/types.h"

#include "engraving/dom/score.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/tempotext.h"
#include "engraving/dom/textbase.h"
#include "engraving/dom/text.h"
#include "engraving/dom/box.h"
#include "engraving/dom/timesig.h"
#include "engraving/dom/key.h"
#include "engraving/dom/staff.h"
#include "engraving/dom/factory.h"
#include "engraving/dom/property.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/note.h"
#include "engraving/dom/pitchspelling.h"

#include "engraving/editing/editkeysig.h"
#include "engraving/editing/edittimesig.h"
#include "engraving/editing/editscoreproperties.h"

#include "log.h"

using namespace mu::reprise;

//! Forward decl so load() (above the definition) can reach the head-of-score frame-text finder for the 0.19.4 Title/Composer
//! detection fallbacks (read an alternate frame source when the primary metaTag is empty).
static mu::engraving::TextBase* findFrameText(mu::engraving::Score* score, mu::engraving::TextStyleType style);

//! 0.19.5 title-rescue helper: does the string look like an INSTRUMENTATION caption (e.g. "Voice and Piano") rather than a real
//! title? Audiveris sometimes files such a caption into <work-title> and the real title into <movement-title>. Trim; strip a
//! leading "for " / "arr. for " (case-insensitive); split on , / & / + / the word "and" (case-insensitive); require >= 2 non-empty
//! tokens; return true ONLY if EVERY token is a known instrument/voice word. ("Voice and Piano" -> {voice, piano} -> true;
//! "Piano" alone -> < 2 tokens -> false; "Hard Times Come Again No More" -> non-instrument tokens -> false.)
static bool looksLikeInstrumentation(const QString& s)
{
    QString t = s.trimmed();
    if (t.isEmpty())
    {
        return false;
    }

    static const QRegularExpression leadRe("^\\s*(?:arr\\.\\s*for|for)\\s+", QRegularExpression::CaseInsensitiveOption);
    t.remove(leadRe);

    static const QRegularExpression splitRe("\\s*(?:,|&|\\+|\\band\\b)\\s*", QRegularExpression::CaseInsensitiveOption);
    const QStringList tokens = t.split(splitRe, Qt::SkipEmptyParts);
    if (tokens.size() < 2)
    {
        return false;
    }

    static const QSet<QString> instrumentWords = {
        "voice", "vocal", "vocals", "piano", "keyboard", "organ", "harpsichord", "guitar", "harp", "flute", "piccolo",
        "oboe", "clarinet", "bassoon", "recorder", "saxophone", "sax", "trumpet", "cornet", "horn", "trombone", "tuba",
        "euphonium", "violin", "viola", "cello", "violoncello", "contrabass", "bass", "strings", "percussion", "drums",
        "timpani", "choir", "chorus", "soprano", "mezzo", "alto", "tenor", "baritone", "satb", "sab", "ssa", "ttbb",
        "accompaniment", "ensemble", "band", "orchestra", "winds", "brass", "continuo", "descant"
    };

    for (const QString& tok : tokens)
    {
        const QString w = tok.trimmed().toLower();
        if (w.isEmpty())
        {
            continue;
        }

        if (!instrumentWords.contains(w))
        {
            return false;
        }
    }

    return true;
}

//! S1 (instrument selection): a short human key label for a template's NOMINAL transpose interval, for the row display. The
//! label is the SOUNDING pitch of a written C -- i.e. the instrument's key ("B-flat" clarinet, "E-flat" alto sax, "F" horn).
//! Derived from the chromatic semitone offset (negative = sounds below written), pitch-class mapped with a FLAT-preferring
//! spelling (most transposing winds are flat keys, and the flat spelling lands all the common cases correctly: Bb=-2, Eb=-9,
//! F=-7, compound Bb tenor sax=-14). A zero interval (concert instrument) yields an empty label (the row shows no key).
//! 0.39.0: this is purely INFORMATIONAL -- it tells the user what key the picked instrument is traditionally written in.
//! Assignment is now a pure relabel (see partinstrumentassign.h), so the part itself is NOT transposed; the label does not
//! imply any pitch change to the scanned notes.
static QString repriseTransposeLabel(const mu::engraving::Interval& tr)
{
    return instrumentTransposeLabel(tr.chromatic, tr.isZero());
}

//! 0.21.6 SECTION GROUPING. The [first, last] GLOBAL MEASURE INDEX (0-based, positional, pickup = 0 -- the same indexing the
//! proofing map uses) across which `part` has NOTATED content, judged by a real Chord (a note head) in any of the part's
//! staves/voices. Full-measure rests do NOT count, so a part that only sings in a later section (e.g. an SATB alternate refrain)
//! spans only the measures where it actually has notes. Returns {-1, -1} when the part has no notes anywhere.
//! 0.27.0: the SAME single loop now also yields, via the optional out-param, the COUNT of measures that contain a Chord (the
//! content-flag the Instrument Names tab shows as "notes in N measures"; 0 == a rest-only ghost == isEmpty). Sharing the loop
//! keeps the span (section grouping) and the count in exact lock-step -- one walk of the score per part.
static std::pair<int32_t, int32_t> partNoteMeasureSpan(mu::engraving::Score* score, const mu::engraving::Part* part,
                                                       int32_t* measuresWithNotes = nullptr)
{
    int32_t first = -1;
    int32_t last = -1;
    int32_t withNotes = 0;

    for (const mu::engraving::Measure* m = score->firstMeasure(); m; m = m->nextMeasure())
    {
        bool hasNote = false;
        for (const mu::engraving::Staff* st : part->staves())
        {
            if (!st)
            {
                continue;
            }

            const mu::engraving::staff_idx_t si = st->idx();
            for (mu::engraving::voice_idx_t v = 0; v < mu::engraving::VOICES && !hasNote; ++v)
            {
                const mu::engraving::track_idx_t track = mu::engraving::staff2track(si, v);
                for (const mu::engraving::Segment* seg = m->first(mu::engraving::SegmentType::ChordRest); seg;
                     seg = seg->next(mu::engraving::SegmentType::ChordRest))
                {
                    const mu::engraving::EngravingItem* e = seg->element(track);
                    if (e && e->isChord())
                    {
                        hasNote = true;
                        break;
                    }
                }
            }

            if (hasNote)
            {
                break;
            }
        }

        if (hasNote)
        {
            const int32_t gm = m->measureIndex();
            if (first < 0)
            {
                first = gm;
            }

            last = gm;
            ++withNotes;
        }
    }

    if (measuresWithNotes)
    {
        *measuresWithNotes = withNotes;
    }

    return { first, last };
}

//! 0.29.0 STAFF-IDENTIFYING INFO. Map a ClefType to a COMPACT, single-word clef family (what the user reads on the row), folding
//! every octave/historical variant into its base family so the inline label stays tight ("Treble" rather than "Treble clef 8va
//! bassa"). Returns empty for an invalid/unknown clef (the caller then just omits it). Reprise-side, deliberately terse -- muse's
//! TConv::translatedUserName gives the verbose per-variant names, which are too long for the row.
static QString compactClefName(mu::engraving::ClefType t)
{
    using CT = mu::engraving::ClefType;
    switch (t)
    {
    case CT::G: case CT::G15_MB: case CT::G8_VB: case CT::G8_VA: case CT::G15_MA:
    case CT::G8_VB_O: case CT::G8_VB_P: case CT::G_1: case CT::G8_VB_C:
        //: Compact clef name shown on an import-confirm instrument row (treble / G clef family).
        return muse::qtrc("reprise", "Treble");
    case CT::F: case CT::F15_MB: case CT::F8_VB: case CT::F_8VA: case CT::F_15MA:
    case CT::F_F18C: case CT::F_19C:
        //: Compact clef name shown on an import-confirm instrument row (bass / F clef family).
        return muse::qtrc("reprise", "Bass");
    case CT::F_B: case CT::C5:
        //: Compact clef name shown on an import-confirm instrument row (baritone clef).
        return muse::qtrc("reprise", "Baritone");
    case CT::F_C:
        //: Compact clef name shown on an import-confirm instrument row (subbass clef).
        return muse::qtrc("reprise", "Subbass");
    case CT::C1: case CT::C1_F18C: case CT::C1_F20C:
        //: Compact clef name shown on an import-confirm instrument row (soprano C clef).
        return muse::qtrc("reprise", "Soprano");
    case CT::C2:
        //: Compact clef name shown on an import-confirm instrument row (mezzo-soprano C clef).
        return muse::qtrc("reprise", "Mezzo-soprano");
    case CT::C3: case CT::C3_F18C: case CT::C3_F20C: case CT::C_19C:
        //: Compact clef name shown on an import-confirm instrument row (alto C clef).
        return muse::qtrc("reprise", "Alto");
    case CT::C4: case CT::C4_F18C: case CT::C4_F20C: case CT::C4_8VB:
        //: Compact clef name shown on an import-confirm instrument row (tenor C clef).
        return muse::qtrc("reprise", "Tenor");
    case CT::PERC: case CT::PERC2:
        //: Compact clef name shown on an import-confirm instrument row (percussion clef).
        return muse::qtrc("reprise", "Percussion");
    case CT::TAB: case CT::TAB4: case CT::TAB_SERIF: case CT::TAB4_SERIF:
        //: Compact clef name shown on an import-confirm instrument row (guitar tablature clef).
        return muse::qtrc("reprise", "Tab");
    default:
        break;
    }

    return QString();
}

//! 0.29.0 STAFF-IDENTIFYING INFO. One extra read pass per part (alongside partNoteMeasureSpan) that fills the three
//! staff-identifying strings the Instrument Names tab shows: the clef(s) at tick 0 (one per staff, " + "-joined for a grand
//! staff), the first notated note (score-order first Chord -> measure # + its TOP note's scientific pitch), and the sounding
//! pitch range (lowest–highest across every note). Pitch names use tpc1 (concert tpc) + pitch (sounding MIDI), so letter and
//! octave stay consistent; octave is scientific (middle C = C4). firstNote/range are left empty when the part has no notes.
struct PartStaffInfo
{
    QString clefLabel;
    QString firstNoteLabel;
    QString pitchRangeLabel;
};

static PartStaffInfo scanPartStaffInfo(mu::engraving::Score* score, const mu::engraving::Part* part)
{
    PartStaffInfo info;
    if (!score || !part)
    {
        return info;
    }

    //! Clef family per staff at the start of the piece (tick 0). A grand staff yields two (e.g. "Treble + Bass").
    QStringList clefs;
    for (const mu::engraving::Staff* st : part->staves())
    {
        if (!st)
        {
            continue;
        }

        const QString name = compactClefName(st->clef(mu::engraving::Fraction(0, 1)));
        if (!name.isEmpty())
        {
            clefs << name;
        }
    }
    info.clefLabel = clefs.join(QString::fromUtf8(" + "));

    //! First note + range: walk the part's chords in score order. The first Chord found supplies the "first note" (its highest
    //! note, by sounding pitch); every note feeds the min/max range.
    bool haveFirst = false;
    int32_t minPitch = 128;
    int32_t maxPitch = -1;
    int32_t minTpc = mu::engraving::Tpc::TPC_INVALID;
    int32_t maxTpc = mu::engraving::Tpc::TPC_INVALID;

    for (const mu::engraving::Measure* m = score->firstMeasure(); m; m = m->nextMeasure())
    {
        for (const mu::engraving::Segment* seg = m->first(mu::engraving::SegmentType::ChordRest); seg;
             seg = seg->next(mu::engraving::SegmentType::ChordRest))
        {
            for (const mu::engraving::Staff* st : part->staves())
            {
                if (!st)
                {
                    continue;
                }

                const mu::engraving::staff_idx_t si = st->idx();
                for (mu::engraving::voice_idx_t v = 0; v < mu::engraving::VOICES; ++v)
                {
                    const mu::engraving::track_idx_t track = mu::engraving::staff2track(si, v);
                    const mu::engraving::EngravingItem* e = seg->element(track);
                    if (!e || !e->isChord())
                    {
                        continue;
                    }

                    const mu::engraving::Chord* ch = static_cast<const mu::engraving::Chord*>(e);

                    const mu::engraving::Note* top = nullptr;
                    for (const mu::engraving::Note* n : ch->notes())
                    {
                        if (!n)
                        {
                            continue;
                        }

                        const int32_t p = static_cast<int32_t>(n->pitch());
                        if (p < minPitch)
                        {
                            minPitch = p;
                            minTpc = n->tpc1();
                        }
                        if (p > maxPitch)
                        {
                            maxPitch = p;
                            maxTpc = n->tpc1();
                        }

                        if (!top || n->pitch() > top->pitch())
                        {
                            top = n;
                        }
                    }

                    //! The earliest chord (first segment, top staff/voice) is the "first note".
                    if (!haveFirst && top)
                    {
                        const QString pitchName = mu::engraving::tpcUserName(top->tpc1(), top->pitch()).toQString();

                        //: Import-confirm tooltip: the part's first notated note, as a 1-based measure number + a pitch name.
                        info.firstNoteLabel = muse::qtrc("reprise", "m.%1, %2")
                                              .arg(m->measureIndex() + 1).arg(pitchName);
                        haveFirst = true;
                    }
                }
            }
        }
    }

    if (maxPitch >= 0 && minTpc != mu::engraving::Tpc::TPC_INVALID && maxTpc != mu::engraving::Tpc::TPC_INVALID)
    {
        const QString lo = mu::engraving::tpcUserName(minTpc, minPitch).toQString();
        const QString hi = mu::engraving::tpcUserName(maxTpc, maxPitch).toQString();
        info.pitchRangeLabel = (minPitch == maxPitch) ? lo : (lo + QString::fromUtf8("–") + hi);
    }

    return info;
}

ImportConfirmModel::ImportConfirmModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: nothing that resolves the IoC context may run here. iocCtxForQmlObject(this) is lazy (it reads qmlContext(this),
    //! attached only AFTER this ctor returns); touching projectSession() now trips the "QQmlContext is not set" assert and
    //! crashes on first use. All context-dependent setup is deferred to load(). Mirrors BadTimingNavigatorModel's ctor.
    //! Creating the owned instrument list model is context-free (a plain QAbstractListModel data-holder), so it is safe here;
    //! it is populated in load() once the context is attached. Parented to this -> destroyed with the dialog.
    m_instruments = new PartInstrumentListModel(this);
}

ImportConfirmModel::~ImportConfirmModel()
{
    //! 0.19.0 modal guard catch-all: release the single-import guard whenever the dialog is destroyed -- covers EVERY dismiss
    //! path (Save and Continue, Cancel, the header X, Escape), not just the two explicit buttons. Idempotent (no-op if already
    //! cleared by applyAndContinue()/cancel()). The import is "finished" once this dialog is gone, so New-Scan re-enables.
    if (importProgressTracker())
    {
        importProgressTracker()->setConfirmActive(false);
    }

    //! 0.21.7 modeless read-only guard catch-all: restore the score to editable on EVERY dismiss path, including the header X /
    //! Escape close that calls neither applyAndContinue() nor cancel(). Idempotent (no-op if already unlocked by those).
    setScoreEditLocked(false);

    //! Drop the self-registration so the dev reprise.confirm-set-field / confirm-get-state / dismiss-dialog handlers never reach a
    //! destroyed model (the control also holds this as a QPointer, which auto-nulls, but unregister keeps the slot clean). Mirrors
    //! BadTimingNavigatorModel's dtor.
    if (proofingViewControl())
    {
        proofingViewControl()->unregisterConfirm(this);
    }
}

QAbstractItemModel* ImportConfirmModel::instrumentRows() const
{
    return m_instruments;
}

bool ImportConfirmModel::hasSavedConfirmPosition() const
{
    return repriseConfiguration() && repriseConfiguration()->hasConfirmDialogPosition();
}

int ImportConfirmModel::savedConfirmX() const
{
    return repriseConfiguration() ? repriseConfiguration()->confirmDialogX() : 0;
}

int ImportConfirmModel::savedConfirmY() const
{
    return repriseConfiguration() ? repriseConfiguration()->confirmDialogY() : 0;
}

void ImportConfirmModel::saveConfirmPosition(int x, int y)
{
    if (!repriseConfiguration())
    {
        return;
    }

    repriseConfiguration()->setConfirmDialogPosition(x, y);

    //! DIAG (0.22.6): the save path is log-verifiable -- this line proves the dragged/closed position was written to settings.
    LOGI() << "Reprise confirm dialog: saved window position x=" << x << " y=" << y;

    return;
}

void ImportConfirmModel::logConfirmRestored(int x, int y)
{
    //! DIAG (0.22.6): the restore path is log-verifiable -- this line proves the remembered position was read from settings and
    //! applied (post-clamp) to the window on open.
    LOGI() << "Reprise confirm dialog: restored window position x=" << x << " y=" << y;

    return;
}

void ImportConfirmModel::load()
{
    //! Publish this live model so the dev confirm-drive MCP handlers can reach it by meta-call with no concrete-type coupling (the
    //! dialog is modal, so exactly one is registered at a time; unregistered in the dtor). Mirrors BadTimingNavigatorModel::load.
    if (proofingViewControl())
    {
        proofingViewControl()->registerConfirm(this);
    }

    //! Resolve the context lazily, here (safe -- the QQmlContext is attached by the time Component.onCompleted fires), and walk
    //! the now-current, just-opened score for the detected basics. Any missing link leaves hasScore false + every field empty.
    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    mu::engraving::Score* score = (notation && notation->elements()) ? notation->elements()->msScore() : nullptr;

    m_hasScore = (score != nullptr);

    //! 0.21.7 NON-BLOCKING CONFIRM: the dialog is modeless now, so hold the open score READ-ONLY while it is up -- the user can
    //! scroll/zoom/pan to inspect the import, but an inspect gesture can never edit the music before Save. Lock only when a
    //! score is actually open (a no-score re-open is a safe no-op). Released in applyAndContinue (before the edits land), cancel,
    //! or the dtor. On the Edit-import-details re-open load() runs again -> re-locking is idempotent.
    if (score)
    {
        setScoreEditLocked(true);
    }

    m_title.clear();
    m_composer.clear();
    m_timeSignature.clear();
    m_keyAccidentals = 0;
    m_tempo.clear();
    m_pickup = false;
    m_pickupBeats = "1/4";
    m_subtitle.clear();
    m_arranger.clear();
    m_lyricist.clear();
    m_translator.clear();
    m_copyright.clear();
    m_skippedReport.clear();
    m_multiMovement = false;
    m_textDropped = false;
    m_genericParts = false;
    m_overSplitSuspected = false;

    //! Conditional banner: the per-page skipped report recorded by the just-finished import (read from the snapshot, NOT the
    //! score). Independent of whether a score is open, so it is read before the no-score early-out. 0.19.4: the three import
    //! edge-case flags (multi-movement split / notes-only text-dropped / generic-instrument nudge) ride along in the same
    //! snapshot and each drive a conditional notice banner in the dialog.
    if (importProgressTracker())
    {
        const mu::reprise::ImportProgressSnapshot snap = importProgressTracker()->snapshot();
        m_skippedReport = QString::fromStdString(snap.partialSkippedReport);
        m_multiMovement = snap.partialMultiMovement;
        m_textDropped = snap.partialTextDropped;
        m_genericParts = snap.partialGenericParts;
    }

    if (!score)
    {
        if (m_instruments)
        {
            m_instruments->setRows({});
        }

        emit loaded();
        return;
    }

    //! Title / Composer + the UNCOMMON/RARE text credits: standard MusicXML metaTags the importer fills from the scan's
    //! credit-words (the canonical key set is MasterScore's default metaTags). An absent credit reads empty -> placeholder.
    m_title = score->metaTag(u"workTitle").toQString().trimmed();
    //! 0.19.4 Title detection widening: if the standard workTitle metaTag is empty (common on OMR scans where Audiveris puts the
    //! title only into the page's title-frame credit, e.g. OHN's "O Holy Night"), fall back to the TITLE-styled head-of-score
    //! frame text, then to the movementTitle metaTag -- so the dialog pre-fills a visible title instead of showing "unset".
    if (m_title.isEmpty())
    {
        if (const mu::engraving::TextBase* tb = findFrameText(score, mu::engraving::TextStyleType::TITLE))
        {
            m_title = tb->plainText().toQString().trimmed();
        }
    }
    if (m_title.isEmpty())
    {
        m_title = score->metaTag(u"movementTitle").toQString().trimmed();
    }

    m_composer = score->metaTag(u"composer").toQString().trimmed();
    //! 0.19.4 Composer detection widening: if the composer metaTag is empty, fall back to the COMPOSER-styled head-of-score frame
    //! text (the scan's composer credit, which Audiveris may place in the frame without writing the metaTag) -- so the dialog
    //! pre-fills the visible composer instead of "unset".
    if (m_composer.isEmpty())
    {
        if (const mu::engraving::TextBase* tb = findFrameText(score, mu::engraving::TextStyleType::COMPOSER))
        {
            m_composer = tb->plainText().toQString().trimmed();
        }
    }

    m_arranger = score->metaTag(u"arranger").toQString().trimmed();
    m_lyricist = score->metaTag(u"lyricist").toQString().trimmed();
    m_translator = score->metaTag(u"translator").toQString().trimmed();
    m_copyright = score->metaTag(u"copyright").toQString().trimmed();

    //! Subtitle: Fork A keeps the subtitle FRAME-ONLY (no metaTag), so it is read from the title VBox -- the first SUBTITLE-styled
    //! text element in any frame at the head of the score. Absent -> empty -> placeholder.
    for (const mu::engraving::MeasureBase* mb = score->first(); mb && !mb->isMeasure(); mb = mb->next())
    {
        for (const mu::engraving::EngravingItem* e : mb->el())
        {
            if (e && e->isTextBase() && mu::engraving::toTextBase(e)->textStyleType() == mu::engraving::TextStyleType::SUBTITLE)
            {
                m_subtitle = mu::engraving::toTextBase(e)->plainText().toQString().trimmed();
                break;
            }
        }

        if (!m_subtitle.isEmpty())
        {
            break;
        }
    }

    //! 0.19.5 TITLE RESCUE: Audiveris sometimes files an instrumentation caption (e.g. "Voice and Piano") into <work-title> and
    //! the REAL title into <movement-title>. The detection above reads workTitle first, so the dialog would pre-fill Title with
    //! the caption and the existing workTitle-empty fallback never fires. If the detected title LOOKS like instrumentation AND a
    //! real (non-instrumentation) movementTitle exists, demote the caption to the Subtitle (only when the subtitle is empty) and
    //! promote the movementTitle to the Title. The ORIG snapshot below is taken from the RAW detected values (captured here) so
    //! titleCh/subtitleCh fire and applyEditsToScore() WRITES the correction on Save, with provenance kept as detected-vs-confirmed.
    const QString rawDetectedTitle = m_title;
    const QString rawDetectedSubtitle = m_subtitle;
    const QString movTitle = score->metaTag(u"movementTitle").toQString().trimmed();
    if (looksLikeInstrumentation(m_title) && !movTitle.isEmpty() && !looksLikeInstrumentation(movTitle) && movTitle != m_title)
    {
        if (m_subtitle.isEmpty())
        {
            m_subtitle = m_title;   //! demote the instrumentation caption -> Subtitle
        }

        m_title = movTitle;         //! promote the real title
    }

    //! Time signature: the nominal of the first real measure, rendered "N/D". On a fresh OMR scan this may itself be Audiveris's
    //! (possibly wrong) read -- which is exactly why the user is being asked to confirm it.
    const mu::engraving::Measure* first = score->firstMeasure();
    if (first)
    {
        const mu::engraving::Fraction ts = first->timesig();
        if (ts.isValid() && ts.numerator() > 0 && ts.denominator() > 0)
        {
            m_timeSignature = QString("%1/%2").arg(ts.numerator()).arg(ts.denominator());
        }

        //! Pickup: the OMR flagged the first bar as an anacrusis (its actual length < the nominal time signature). Seed the
        //! beats field from the anacrusis's actual length (Measure::ticks()); leave the "1/4" default otherwise.
        m_pickup = first->isAnacrusis();
        if (m_pickup)
        {
            const mu::engraving::Fraction len = first->ticks();
            if (len.isValid() && len.numerator() > 0 && len.denominator() > 0)
            {
                m_pickupBeats = QString("%1/%2").arg(len.numerator()).arg(len.denominator());
            }
        }
    }

    //! Key signature: score->keysig() is the SIGNED accidental count at the start (-7..+7), which is exactly what the slider
    //! takes. Clamp defensively; the human label is derived from this value in the QML.
    m_keyAccidentals = std::clamp(score->keysig(), -7, 7);

    //! Tempo: the first TempoText anywhere in the first measure. Split the detected text into a WORD (text field) and a METRONOME
    //! (note-value + BPM). OMR often garbles the metronome -- e.g. "Andante cantabile (J = as)" where "J = as" is a mangled
    //! quarter = 63. Best-effort: pull a trailing "= <number>" as the BPM (note-value defaults to quarter, since the OMR glyph is
    //! unreliable); strip a trailing "(...)" (or the "X = N" tail) from the word. Unparseable metronome -> BPM 0 (blank), the
    //! recovered word stays in the text field for the user to fix.
    QString rawTempo;
    if (first)
    {
        for (const mu::engraving::Segment* seg = first->first(); seg && rawTempo.isEmpty(); seg = seg->next())
        {
            for (const mu::engraving::EngravingItem* e : seg->annotations())
            {
                if (e && e->isTempoText())
                {
                    rawTempo = mu::engraving::toTempoText(e)->plainText().toQString().trimmed();
                    break;
                }
            }
        }
    }

    if (!rawTempo.isEmpty())
    {
        const QRegularExpressionMatch bpmM = QRegularExpression("=\\s*(\\d+)").match(rawTempo);
        if (bpmM.hasMatch())
        {
            m_tempoBpm = bpmM.captured(1).toInt();
            m_tempoNoteIndex = 0;   //! default quarter -- the detected note glyph is too unreliable to trust
        }

        QString word = rawTempo;
        const int paren = word.indexOf('(');
        if (paren >= 0)
        {
            word = word.left(paren);   //! strip a trailing "(... = N)" metronome parenthetical
        }
        else
        {
            const int eq = word.indexOf('=');
            if (eq >= 0)
            {
                word = word.left(eq);   //! strip a bare "note = N" tail
            }
        }
        m_tempo = word.trimmed();
    }

    LOGI() << "Reprise confirm dialog: title='" << m_title << "' composer='" << m_composer
           << "' time=" << m_timeSignature << " keyAccidentals=" << m_keyAccidentals << " tempo='" << m_tempo
           << "' tempoBpm=" << m_tempoBpm << " tempoNoteIndex=" << m_tempoNoteIndex
           << " pickup=" << m_pickup << " pickupBeats=" << m_pickupBeats << " subtitle='" << m_subtitle
           << "' arranger='" << m_arranger << "' lyricist='" << m_lyricist << "' translator='" << m_translator
           << "' copyright='" << m_copyright << "' skipped=" << (m_skippedReport.isEmpty() ? "none" : "yes");

    //! Snapshot the detected values so applyEditsToScore() can apply ONLY the fields the user actually changes.
    //! 0.19.5: Title/Subtitle use the RAW detected values (pre-rescue) so a title-rescue correction counts as a CHANGE and is
    //! written to the score on Save, and the detected-vs-confirmed provenance stays honest.
    m_origTitle = rawDetectedTitle;
    m_origComposer = m_composer;
    m_origTimeSignature = m_timeSignature;
    m_origKeyAccidentals = m_keyAccidentals;
    m_origTempo = m_tempo;
    m_origTempoBpm = m_tempoBpm;
    m_origTempoNoteIndex = m_tempoNoteIndex;
    m_origPickup = m_pickup;
    m_origPickupBeats = m_pickupBeats;
    m_origSubtitle = rawDetectedSubtitle;
    m_origArranger = m_arranger;
    m_origLyricist = m_lyricist;
    m_origTranslator = m_translator;
    m_origCopyright = m_copyright;

    //! S1 (instrument selection): build one row per part and run the F1 auto-guess. For each part, the recognized <part-name>
    //! (Part::longName) + the importer's instrument trackName/musicXmlId feed guessInstrumentForPart. A CONFIDENT hit PRE-FILLS
    //! the chosen template (state Confident -> badge "guessed"); a non-confident result KEEPS the importer-detected instrument
    //! (state Unmatched -> badge "please assign"), leaving chosenTemplateId empty so the apply pass treats it as a no-op. The
    //! transpose label shows the chosen instrument's key (e.g. "B-flat"), so the user can see the transposition a pick implies.
    if (m_instruments)
    {
        //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY: resolve the prefs file once; empty when unresolvable (seed becomes a no-op).
        const QString prefsPath = instrumentNamePrefsPath();

        std::vector<PartInstrumentRow> rows;
        for (const mu::engraving::Part* part : score->parts())
        {
            if (!part)
            {
                continue;
            }

            PartInstrumentRow row;
            row.partId = part->id().toQString();
            row.recognizedName = part->longName().toQString().trimmed();
            if (row.recognizedName.isEmpty())
            {
                row.recognizedName = part->partName().toQString().trimmed();
            }

            row.detectedInstrumentId = part->instrumentId().toQString();
            const mu::engraving::Instrument* inst = part->instrument();
            row.detectedInstrumentName = inst ? inst->trackName().toQString() : QString();

            //! 0.21.9 STAFF-NAME PRESERVATION: snapshot the part's scanned long/short staff names (what renders on the system
            //! before any assign). The scanned long name is the LONG-default anchor below.
            row.originalLongName = part->longName().toQString();
            row.originalShortName = part->shortName().toQString();
            QString scannedLong = row.originalLongName.trimmed();
            if (scannedLong.isEmpty())
            {
                scannedLong = row.recognizedName;
            }

            const QString detTrack = inst ? inst->trackName().toQString() : QString();
            const QString detMxml = inst ? inst->musicXmlId().toQString() : QString();

            //! ONE shared F1 classification (also used by the dev reprise.guess-instrument-for-name oracle).
            const InstrumentClassification guess = classifyInstrumentForPart(row.recognizedName, detTrack, detMxml);

            //! The instrument whose template long/short seeds the auto-filled staff names: a confident guess's template now,
            //! else none (Unmatched -> the SHORT falls back to an abbreviation of the long). Empty strings when none.
            QString templLong;
            QString templShort;
            if (guess.confident)
            {
                row.chosenTemplateId = guess.templateId;
                row.chosenInstrumentName = guess.instrumentName;
                row.guessState = static_cast<int32_t>(PartInstrumentListModel::GuessState::Confident);
                row.transposeLabel = guess.transposeLabel;

                if (const mu::engraving::InstrumentTemplate* t = findInstrumentTemplateById(guess.templateId))
                {
                    templLong = t->instrumentName.longName().toQString();
                    templShort = t->instrumentName.shortName().toQString();
                }
            }
            else
            {
                //! Non-confident: keep the importer-detected instrument (chosenTemplateId stays empty -> apply no-op), badge
                //! "please assign". No transpose label (Audiveris's detected Voice/Piano is non-transposing).
                row.guessState = static_cast<int32_t>(PartInstrumentListModel::GuessState::Unmatched);
            }

            //! 0.21.10 BUG-4 TWO-FIELD STAFF NAMES: auto-fill BOTH the "Name in score" (long) and "Short name" from the scanned
            //! name + the guessed instrument's template (see defaultNamesInScore). A Choose pick re-derives both in
            //! setChosenByPartId; a reopen overlay (below) replaces them from the persisted record.
            QString defLong;
            QString defShort;
            defaultNamesInScore(scannedLong, templLong, templShort, defLong, defShort);

            //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY (SEED): when this part resolves to a CONCRETE template for which the
            //! user has a remembered preference, seed the auto-fill defaults from that preference INSTEAD of the generic
            //! heuristic -- the short gets the remembered stem + this part's own re-derived scan number ("Sop." + "II" = "Sop.
            //! II"), the long gets the remembered long for a non-numbered part (a numbered part keeps its scanned numbered long).
            //! The effective template is the chosen/guessed one, else the importer-detected instrument. Precedence: a persisted
            //! manual edit (the reopen overlay below) > this pref > the generic default. A reopen with a saved record is untouched.
            //!
            //! 0.30.0 CROSS-TEMPLATE LEAK FIX: an Unmatched part has NO confident guess / user pick, so chosenTemplateId is empty
            //! and effectiveTemplateId falls back to the IMPORTER-DETECTED id. But engraving's Instrument::recognizeId() blindly
            //! defaults ANY unrecognized non-drum part to "piano" (instrument.cpp), so a part that is really a DIFFERENT instrument
            //! -- e.g. an organ PEDAL staff Audiveris labels with the GM synth-voice placeholder "Voice Oohs" -- also reports
            //! detectedInstrumentId == "piano" and would wrongly inherit a "piano" pref the user set on a GENUINE piano (the
            //! Saint-Saens Tollite Hostia leak: Pedal picking up the Piano's Keys./Organ). GUARD: when relying on the detected-id
            //! fallback (no concrete template match), seed ONLY if the part's OWN detected instrument is a REAL instrument name,
            //! not a generic / GM-synth placeholder ("Voice Oohs" / "Voice" / "Choir Aahs" / empty ...). A confident guess or a
            //! user pick (chosenTemplateId non-empty) IS a genuine template match and always seeds, keyed by that template.
            const QString effectiveTemplateId = row.chosenTemplateId.isEmpty() ? row.detectedInstrumentId : row.chosenTemplateId;
            const bool matchedConcreteTemplate = !row.chosenTemplateId.isEmpty();
            const bool detectedIsRealInstrument = !isScannedNamePlaceholder(row.detectedInstrumentName);
            if (!prefsPath.isEmpty() && !effectiveTemplateId.isEmpty() && (matchedConcreteTemplate || detectedIsRealInstrument))
            {
                //! Concreteness via the resolved template's trackName, else the displayed detected/chosen name (see recordNamePrefs).
                const mu::engraving::InstrumentTemplate* et = findInstrumentTemplateById(effectiveTemplateId);
                const QString checkName = et ? et->trackName.toQString()
                                             : (row.chosenInstrumentName.isEmpty() ? row.detectedInstrumentName : row.chosenInstrumentName);
                if (!isGenericInstrumentTemplateName(checkName))
                {
                    const InstrumentNamePref pref = InstrumentNamePrefs(prefsPath).get(effectiveTemplateId);
                    if (pref.valid)
                    {
                        applyNamePrefToDefaults(scannedLong, pref.longName, pref.shortStem, defLong, defShort);
                    }
                }
            }

            row.nameInScore = defLong;
            row.shortNameInScore = defShort;

            //! 0.21.6 SECTION GROUPING: the part's notated MEASURE span (global measure indices, pickup = 0). Stored as the
            //! span now (spanIsPage = false); converted to a SOURCE-PAGE span below when a valid proofing map covers it. A
            //! part with no notes anywhere ({-1,-1}) collapses to {0,0} so it groups with the opening parts.
            //! 0.27.0: the SAME walk also yields the content flags shown on the Instrument Names tab -- measuresWithNotes (the
            //! "notes in N measures" count) and isEmpty (a {-1,-1} span == no Chord anywhere == a rest-only over-split ghost).
            //! nstaves is read straight off the part (a grand staff reads as 2). Do NOT use Part::hasPitchedStaff here -- that
            //! is staff CONFIG, not CONTENT; a full-measure-rest part has pitched staves yet no notes.
            int32_t measuresWithNotes = 0;
            const std::pair<int32_t, int32_t> span = partNoteMeasureSpan(score, part, &measuresWithNotes);
            row.spanStart = span.first < 0 ? 0 : span.first;
            row.spanEnd = span.second < 0 ? 0 : span.second;
            row.spanIsPage = false;

            row.nstaves = static_cast<int32_t>(part->nstaves());
            row.isEmpty = (span.first < 0);
            row.measuresWithNotes = measuresWithNotes;

            //! 0.29.0 STAFF-IDENTIFYING INFO: the clef(s), first note and pitch range shown inline + in the row's hover tooltip,
            //! read once here from the master score (one extra read pass; never changes thereafter).
            const PartStaffInfo staffInfo = scanPartStaffInfo(score, part);
            row.clefLabel = staffInfo.clefLabel;
            row.firstNoteLabel = staffInfo.firstNoteLabel;
            row.pitchRangeLabel = staffInfo.pitchRangeLabel;

            rows.push_back(std::move(row));
        }

        //! 0.21.10 BUG-5 REOPEN-PERSISTENCE: overlay the persisted per-part selection (when the .repr carried one) by partId,
        //! so a reopen faithfully restores "you picked" + the chosen instrument + both staff names instead of re-classifying
        //! from the score. Records are keyed by partId (stable across the regroup reorder). A row with NO record keeps its
        //! fresh guess; the lightweight fallback then upgrades an Unmatched row whose CURRENT instrument is already concrete
        //! (an older assigned .repr with no per-part record reads as assigned rather than "please assign"). The names/picks
        //! are already in the open score (applied on the prior Save), so no re-apply is needed -- the dirty flags stay false.
        mu::reprise::ImportConfirmState persisted;
        bool hasPersisted = false;
        const mu::project::INotationProjectPtr overlayProject = projectSession() ? projectSession()->project() : nullptr;
        if (overlayProject && overlayProject->hasImportConfirmState())
        {
            persisted = overlayProject->importConfirmState();
            hasPersisted = true;
        }

        std::unordered_map<std::string, const mu::reprise::PartInstrumentConfirm*> recByPart;
        if (hasPersisted)
        {
            for (const mu::reprise::PartInstrumentConfirm& pc : persisted.parts)
            {
                recByPart[pc.partId] = &pc;
            }
        }

        for (PartInstrumentRow& r : rows)
        {
            const auto it = recByPart.find(r.partId.toStdString());
            if (it != recByPart.end())
            {
                const mu::reprise::PartInstrumentConfirm& pc = *it->second;
                r.guessState = pc.guessState;
                r.chosenTemplateId = QString::fromStdString(pc.chosenTemplateId);
                r.nameInScore = QString::fromStdString(pc.nameInScore);
                r.shortNameInScore = QString::fromStdString(pc.shortName);

                if (!r.chosenTemplateId.isEmpty())
                {
                    if (const mu::engraving::InstrumentTemplate* t = findInstrumentTemplateById(r.chosenTemplateId))
                    {
                        r.chosenInstrumentName = t->trackName.toQString();
                        r.transposeLabel = instrumentTransposeLabel(t->transpose.chromatic, t->transpose.isZero());
                    }
                }
                else
                {
                    r.chosenInstrumentName.clear();
                    r.transposeLabel.clear();
                }

                continue;
            }

            if (r.guessState == static_cast<int32_t>(PartInstrumentListModel::GuessState::Unmatched)
                && !r.detectedInstrumentName.trimmed().isEmpty()
                && !isScannedNamePlaceholder(r.detectedInstrumentName))
            {
                r.guessState = static_cast<int32_t>(PartInstrumentListModel::GuessState::Confident);
                r.chosenTemplateId = r.detectedInstrumentId;
                r.chosenInstrumentName = r.detectedInstrumentName;
            }
        }

        //! Convert each part's MEASURE span to a SOURCE-PAGE span when the latest import's proofing map is valid AND covers
        //! every row's span endpoints. The map is keyed by global measure index (same positional indexing used above) ->
        //! page index, and each page carries its real sourcePage. Page data is the better grouping signal (it reads as the
        //! printed page), so it is used whole-or-not: if ANY endpoint can't be resolved, EVERY row stays on the measure span
        //! so the grouping unit is consistent. No map (a .repr reopen with none, or an OMR geometry failure) -> measure spans.
        bool pageDataOk = false;
        if (proofingMapService() && proofingMapService()->hasMap())
        {
            const mu::reprise::ProofingMap& pmap = proofingMapService()->map();

            //! Count the score's measures so page mode is trusted ONLY when the map still lines up 1:1 with the score. A
            //! post-import re-bar (e.g. meter inference) can change the measure count after the map was captured, which would
            //! shift every global index; on any mismatch we keep the always-correct measure spans instead of mis-paging.
            int32_t scoreMeasureCount = 0;
            for (const mu::engraving::Measure* m = score->firstMeasure(); m; m = m->nextMeasure())
            {
                ++scoreMeasureCount;
            }

            if (pmap.valid && !pmap.measures.empty() && !pmap.pages.empty() && pmap.measureCount == scoreMeasureCount)
            {
                std::unordered_map<int32_t, int32_t> pageIdxToSource;
                for (const mu::reprise::ProofingPageInfo& p : pmap.pages)
                {
                    pageIdxToSource[p.index] = p.sourcePage;
                }

                std::unordered_map<int32_t, int32_t> gmToSource;
                for (const mu::reprise::ProofingMeasureRect& mr : pmap.measures)
                {
                    const auto it = pageIdxToSource.find(mr.pageIndex);
                    if (it != pageIdxToSource.end())
                    {
                        gmToSource[mr.globalMeasureIndex] = it->second;
                    }
                }

                //! Resolve both endpoints of every row; only commit page spans if ALL resolve (consistent grouping unit).
                std::vector<std::pair<int32_t, int32_t>> pageSpans;
                pageSpans.reserve(rows.size());
                bool allResolved = true;
                for (const PartInstrumentRow& r : rows)
                {
                    const auto a = gmToSource.find(r.spanStart);
                    const auto b = gmToSource.find(r.spanEnd);
                    if (a == gmToSource.end() || b == gmToSource.end())
                    {
                        allResolved = false;
                        break;
                    }

                    pageSpans.emplace_back(a->second, b->second);
                }

                if (allResolved && pageSpans.size() == rows.size())
                {
                    for (size_t i = 0; i < rows.size(); ++i)
                    {
                        rows[i].spanStart = pageSpans[i].first;
                        rows[i].spanEnd = pageSpans[i].second;
                        rows[i].spanIsPage = true;
                    }

                    pageDataOk = true;
                }
            }
        }

        LOGI() << "Reprise confirm: instrument section grouping span unit = "
               << (pageDataOk ? "SOURCE PAGE (proofing map)" : "MEASURE (fallback -- no usable proofing map)");

        //! 0.27.0 OVER-SPLIT SUSPICION: computed BEFORE the rows are moved into the model. True when the score has >=2 parts
        //! AND at least one is a rest-only ghost (isEmpty) -- the tell that Audiveris read more parts than the original has.
        //! Drives the Instrument Names tab banner. A single-part score, or one with notes in every part, raises no suspicion.
        bool anyEmptyPart = false;
        for (const PartInstrumentRow& rr : rows)
        {
            if (rr.isEmpty)
            {
                anyEmptyPart = true;
                break;
            }
        }
        m_overSplitSuspected = anyEmptyPart && (score->parts().size() >= 2);

        m_instruments->setRows(std::move(rows));
    }

    //! Emit every field's NOTIFY so the two-way bindings pick up the freshly-read values, plus loaded() for the read-only
    //! (hasScore / skippedReport / banner) bindings.
    emit titleChanged();
    emit composerChanged();
    emit timeSignatureChanged();
    emit keyAccidentalsChanged();
    emit tempoChanged();
    emit tempoBpmChanged();
    emit tempoNoteIndexChanged();
    emit pickupChanged();
    emit pickupBeatsChanged();
    emit subtitleChanged();
    emit arrangerChanged();
    emit lyricistChanged();
    emit translatorChanged();
    emit copyrightChanged();
    emit loaded();

    return;
}

//! Parse a "N/D" time-signature / pickup-length string into a Fraction. Returns an invalid Fraction (denominator 0) on any
//! malformed / non-positive input, so callers can skip applying garbage.
static mu::engraving::Fraction parseTimeSigStr(const QString& s)
{
    const QStringList parts = s.split('/');
    if (parts.size() != 2)
    {
        return mu::engraving::Fraction();
    }

    bool okN = false;
    bool okD = false;
    const int n = parts.at(0).trimmed().toInt(&okN);
    const int d = parts.at(1).trimmed().toInt(&okD);
    if (!okN || !okD || n <= 0 || d <= 0)
    {
        return mu::engraving::Fraction();
    }

    return mu::engraving::Fraction(n, d);
}

//! The first head-of-score frame Text element of the given style (TITLE/SUBTITLE/COMPOSER/...), or nullptr. Walks the frames
//! before the first real measure, mirroring load()'s subtitle read.
static mu::engraving::TextBase* findFrameText(mu::engraving::Score* score, mu::engraving::TextStyleType style)
{
    for (mu::engraving::MeasureBase* mb = score->first(); mb && !mb->isMeasure(); mb = mb->next())
    {
        for (mu::engraving::EngravingItem* e : mb->el())
        {
            if (e && e->isTextBase() && mu::engraving::toTextBase(e)->textStyleType() == style)
            {
                return mu::engraving::toTextBase(e);
            }
        }
    }

    return nullptr;
}

//! The first head-of-score VBox (title frame), or nullptr.
static mu::engraving::VBox* firstHeadVBox(mu::engraving::Score* score)
{
    for (mu::engraving::MeasureBase* mb = score->first(); mb && !mb->isMeasure(); mb = mb->next())
    {
        if (mb->isVBox())
        {
            return mu::engraving::toVBox(mb);
        }
    }

    return nullptr;
}

//! Apply a frame-text edit (Fork A, the VBox half): update the existing styled Text if present, else create it in the title
//! frame (if one exists). An empty value with no existing element is a no-op (nothing to create/clear). Undo-safe.
static void applyFrameText(mu::engraving::Score* score, mu::engraving::TextStyleType style, const QString& text)
{
    mu::engraving::TextBase* tb = findFrameText(score, style);
    if (tb)
    {
        tb->undoChangeProperty(mu::engraving::Pid::TEXT, mu::engraving::String(text));
        return;
    }

    if (text.isEmpty())
    {
        return;
    }

    mu::engraving::VBox* vbox = firstHeadVBox(score);
    if (!vbox)
    {
        return;
    }

    mu::engraving::Text* t = mu::engraving::Factory::createText(vbox, style);
    t->setXmlText(mu::engraving::String(text));
    score->undoAddElement(t);
}

//! The SMuFL metronome-note sym for a note-value index (0=quarter,1=dotted quarter,2=eighth,3=dotted eighth,4=half,5=dotted
//! half). MUST stay in sync with the QML noteOptions list + the model's tempoNoteIndex doc.
static QString metNoteSymForIndex(int idx)
{
    switch (idx)
    {
    case 2: case 3: return "metNote8thUp";
    case 4: case 5: return "metNoteHalfUp";
    default:        return "metNoteQuarterUp";
    }
}

static bool noteIndexIsDotted(int idx)
{
    return idx == 1 || idx == 3 || idx == 5;
}

//! Build the TempoText xmlText for a word + metronome. Empty when BOTH are empty (-> clears the tempo). The metronome uses the
//! SMuFL pattern TempoText::updateTempo parses (<sym>metNoteXUp</sym>[<sym>space</sym><sym>metAugmentationDot</sym>] = BPM), so
//! followText + updateTempo set the real playback tempo, not just the display.
static QString buildTempoXml(const QString& word, int noteIdx, int bpm)
{
    QString xml = word.trimmed().toHtmlEscaped();
    if (bpm > 0)
    {
        QString met = "<sym>" + metNoteSymForIndex(noteIdx) + "</sym>";
        if (noteIndexIsDotted(noteIdx))
        {
            met += "<sym>space</sym><sym>metAugmentationDot</sym>";
        }
        met += " = " + QString::number(bpm);
        if (!xml.isEmpty())
        {
            xml += " ";
        }
        xml += met;
    }

    return xml;
}

//! Apply the tempo edit (Fork C): edit the existing TempoText anywhere in m.1 if present, else add one on m.1's first
//! chord/rest. Undo-safe. An empty value with no existing TempoText is a no-op; emptying an existing one clears it. followText +
//! updateTempo make the metronome BPM drive PLAYBACK, not just the display text.
static void applyTempo(mu::engraving::Score* score, mu::engraving::Measure* fm, const QString& text)
{
    for (mu::engraving::Segment* seg = fm->first(); seg; seg = seg->next())
    {
        for (mu::engraving::EngravingItem* e : seg->annotations())
        {
            if (e && e->isTempoText())
            {
                e->undoChangeProperty(mu::engraving::Pid::TEXT, mu::engraving::String(text));
                e->undoChangeProperty(mu::engraving::Pid::TEMPO_FOLLOW_TEXT, true);
                mu::engraving::toTempoText(e)->updateTempo();
                return;
            }
        }
    }

    if (text.isEmpty())
    {
        return;
    }

    mu::engraving::Segment* cr = fm->first(mu::engraving::SegmentType::ChordRest);
    if (!cr)
    {
        return;
    }

    mu::engraving::TempoText* tt = mu::engraving::Factory::createTempoText(cr);
    tt->setTrack(0);
    tt->setXmlText(mu::engraving::String(text));
    tt->setFollowText(true);
    tt->updateTempo();
    score->undoAddElement(tt);
}

bool ImportConfirmModel::applyEditsToScore()
{
    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    mu::engraving::Score* score = (notation && notation->elements()) ? notation->elements()->msScore() : nullptr;
    if (!score || !notation->undoStack())
    {
        return false;
    }

    //! Only the fields the user actually CHANGED are applied -- no spurious undo entries for untouched fields.
    const bool titleCh = m_title != m_origTitle;
    const bool composerCh = m_composer != m_origComposer;
    const bool arrangerCh = m_arranger != m_origArranger;
    const bool lyricistCh = m_lyricist != m_origLyricist;
    const bool translatorCh = m_translator != m_origTranslator;
    const bool copyrightCh = m_copyright != m_origCopyright;
    const bool subtitleCh = m_subtitle != m_origSubtitle;
    const bool timeCh = m_timeSignature != m_origTimeSignature;
    const bool keyCh = m_keyAccidentals != m_origKeyAccidentals;
    const bool tempoCh = (m_tempo != m_origTempo) || (m_tempoBpm != m_origTempoBpm) || (m_tempoNoteIndex != m_origTempoNoteIndex);
    const bool pickupCh = (m_pickup != m_origPickup) || (m_pickup && m_pickupBeats != m_origPickupBeats);

    //! S1 (instrument selection): did any part's FINAL chosen template differ from the importer-detected instrument? A row is
    //! an assignment only when it has a non-empty chosenTemplateId that differs from its detected instrument id. The actual
    //! assignments run as a SEPARATE follow-up step after the metadata transaction (the engine opens its own transactions --
    //! never nested).
    //! 0.21.14 #4b: WHAT THE DIALOG SHOWS IS WHAT LANDS IN THE SCORE, for EVERY part. An ASSIGN row (chosen template differs
    //! from the detected instrument) runs the compensation-engine assign (which also applies its displayed long/short names).
    //! Every OTHER (non-assign) row now has its CURRENT DISPLAYED long + short staff names applied via the name-only path --
    //! whether AUTO-POPULATED or hand-edited -- so an untouched auto-filled short (e.g. Piano's "P.", a soprano's "S. II") is
    //! no longer dropped. This SUPERSEDES the earlier "apply names only for a dirty (nameEdited/shortEdited) row" behaviour: the
    //! dirty flags now govern ONLY whether a Choose pick may re-populate a field (setChosenByPartId), NEVER whether Save applies
    //! it. So any non-assign part makes Save a name apply (nameChanged), and any part with rows makes Save non-trivial.
    //! 0.27.0 REMOVE-PARTS: a part the user marked for removal must NOT be assigned, named, or counted as a change here -- it
    //! is about to be deleted on Save. removingParts is true ONLY when the removal will actually run (>=1 marked AND NOT all
    //! parts marked -- the >=1-survivor guard); if the guard would trip (all marked), removingParts is false so NOTHING is
    //! excluded and nothing is removed (the marked parts simply stay, fully named). The actual delete runs after this method.
    const int32_t totalRows = m_instruments ? m_instruments->count() : 0;
    const int32_t markedRows = m_instruments ? m_instruments->markedForRemovalCount() : 0;
    const bool removingParts = (markedRows >= 1 && markedRows < totalRows);

    bool instrChanged = false;
    bool nameChanged = false;
    if (m_instruments)
    {
        for (const PartInstrumentRow& r : m_instruments->rows())
        {
            if (removingParts && r.markedForRemoval)
            {
                continue;   //! skip a part about to be deleted on Save -- never assign/name a doomed part
            }

            //! 0.29.0 BRACKET GROUP/SPLIT: a row about to be grand-staff grouped or split must NOT have its instrument
            //! REASSIGNED here (reassigning swaps clefs/staff structure, which would fight the restructure that runs as its
            //! own step after this). Its displayed NAME still applies (so the grand-staff target / the split's staff-0 part
            //! keep the confirmed label); only the instrument-swap is suppressed. A restructure row therefore counts as a
            //! name change, never an instrument change.
            const bool restructureThis = (r.groupKey != 0) || r.splitRequested;
            const bool assignThis = !restructureThis && !r.chosenTemplateId.isEmpty() && r.chosenTemplateId != r.detectedInstrumentId;
            if (assignThis)
            {
                instrChanged = true;
            }
            else
            {
                nameChanged = true;
            }
        }
    }

    if (!(titleCh || composerCh || arrangerCh || lyricistCh || translatorCh || copyrightCh || subtitleCh
          || timeCh || keyCh || tempoCh || pickupCh || instrChanged || nameChanged))
    {
        return false;
    }

    notation->undoStack()->transaction(muse::TranslatableString("reprise", "Confirm import details"),
                                       [&](mu::engraving::Transaction& tx)
    {
        //! Metadata metaTags (Fork A, the metaTag half; changed only). Subtitle is frame-only (no metaTag); copyright renders
        //! via the footer style from its metaTag. Arranger's frame half shares the COMPOSER frame text (see the A2/A3 block below).
        if (titleCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"workTitle", mu::engraving::String(m_title)));
        }
        if (composerCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"composer", mu::engraving::String(m_composer)));
        }
        if (arrangerCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"arranger", mu::engraving::String(m_arranger)));
        }
        if (lyricistCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"lyricist", mu::engraving::String(m_lyricist)));
        }
        if (translatorCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"translator", mu::engraving::String(m_translator)));
        }
        if (copyrightCh)
        {
            score->undo(new mu::engraving::ChangeMetaText(score, u"copyright", mu::engraving::String(m_copyright)));
        }

        //! VBox title-frame Text (Fork A, the frame half; the Scans-home card reads this). Title/Subtitle/Composer+Arranger/
        //! Lyricist/Translator have frame text; copyright is metaTag-only (footer style).
        if (titleCh)
        {
            applyFrameText(score, mu::engraving::TextStyleType::TITLE, m_title);
        }
        if (subtitleCh)
        {
            //! B1 (R1 fix): the subtitle may be MULTI-LINE. Apply it WITH its literal "\n" line breaks -- a "\n" RENDERS as a
            //! line break in a VBox title-frame Text, whereas a literal "<br/>" does NOT render (that was the one-line bug). This
            //! matches the native importer exactly (inferFromTitle: subtitleLines.join(u"\n") -> setXmlText). m_subtitle already
            //! carries "\n" from the multi-line field, so it is passed through unchanged.
            applyFrameText(score, mu::engraving::TextStyleType::SUBTITLE, m_subtitle);
        }
        //! A2 + A3 FIX: Composer + Arranger share the single COMPOSER-styled frame text. MuseScore has NO arranger title-frame
        //! style, and the scan itself stores composer+arranger in one COMPOSER text block, so (per Fork A -> both metaTag AND
        //! frame) the arranger is written into the SAME frame text as the composer: composer on line 1, "arr. <arranger>" on
        //! line 2 when an arranger is present. Rebuilt whenever EITHER changed, so the visible title block matches the confirmed
        //! Composer/Arranger (fixes the metaTag-vs-garbled-frame mismatch when the user edits either).
        //! R1 fix: the two lines are joined with a literal "\n" (NOT "<br/>") -- "\n" RENDERS as a line break in a VBox
        //! title-frame Text, matching the native importer (join(u"\n") + setXmlText); a literal "<br/>" does NOT render.
        if (composerCh || arrangerCh)
        {
            QString block = m_composer;
            if (!m_arranger.isEmpty())
            {
                const QString arr = QString("arr. %1").arg(m_arranger);
                block = block.isEmpty() ? arr : (block + "\n" + arr);
            }
            applyFrameText(score, mu::engraving::TextStyleType::COMPOSER, block);
        }
        if (lyricistCh)
        {
            applyFrameText(score, mu::engraving::TextStyleType::LYRICIST, m_lyricist);
        }
        if (translatorCh)
        {
            applyFrameText(score, mu::engraving::TextStyleType::TRANSLATOR, m_translator);
        }

        //! Time signature (Fork B): a REAL re-bar. EditTimeSig::addTimeSig -> rewriteMeasures is natively scoped to "rewrite up
        //! to the next time signature", so changing the initial meter re-bars only m.1..(before the next existing time sig) and
        //! every downstream time-sig change + its barring is preserved -- no explicit scoping needed. Structural, so done first.
        if (timeCh)
        {
            const mu::engraving::Fraction ns = parseTimeSigStr(m_timeSignature);
            mu::engraving::Measure* fm0 = score->firstMeasure();
            if (ns.isValid() && fm0)
            {
                mu::engraving::TimeSig* ts = mu::engraving::Factory::createTimeSig(score->dummy());
                ts->setSig(ns);
                mu::engraving::EditTimeSig::addTimeSig(tx, score, fm0, 0, ts, false);
            }
        }

        //! Re-fetch the first measure: the time-sig re-bar may have recreated it.
        mu::engraving::Measure* fm = score->firstMeasure();

        //! Key signature: per staff at tick 0. The Key enum value IS the signed accidental count.
        //! A1 FIX: the Fork B time-sig re-bar (addTimeSig -> rewriteMeasures) DROPS the header key signature (traced:
        //! score->keysig() -2 -> 0 after a time-sig change). So the key must be re-applied after ANY re-bar, not only when
        //! the user moved the key slider -- otherwise an unchanged key is silently stripped. Re-applying m_keyAccidentals
        //! (which equals the detected key when the slider wasn't moved) restores it; when the slider WAS moved it applies the
        //! new value. No re-bar + unchanged key -> nothing to do.
        if ((keyCh || timeCh) && fm)
        {
            mu::engraving::KeySigEvent ke;
            ke.setConcertKey(mu::engraving::Key(m_keyAccidentals));
            ke.setKey(mu::engraving::Key(m_keyAccidentals));
            for (mu::engraving::Staff* st : score->staves())
            {
                mu::engraving::EditKeySig::undoChangeKeySig(tx, score, st, fm->tick(), ke);
            }
        }

        //! Tempo (Fork C): word + metronome (note-value + BPM) as one TempoText; followText drives real playback tempo.
        //! A1-SIBLING FIX (0.19.0): the Fork B re-bar also drops a TempoText that sat in the re-barred opening, exactly like the
        //! key sig -- so re-apply the tempo after any re-bar too ((tempoCh || timeCh)), symmetric to the key. GUARD: on a
        //! time-only change apply ONLY when there is a real tempo value (a non-empty built xml), so a re-bar + an empty re-apply
        //! can never CLEAR a surviving TempoText. The explicit-edit path (tempoCh) still applies exactly as entered -- including
        //! an empty value, which is the user intentionally CLEARING the tempo.
        if ((tempoCh || timeCh) && fm)
        {
            const QString tempoXml = buildTempoXml(m_tempo, m_tempoNoteIndex, m_tempoBpm);
            if (tempoCh || !tempoXml.isEmpty())
            {
                applyTempo(score, fm, tempoXml);
            }
        }

        //! Pickup: make/clear the anacrusis by setting the first measure's ACTUAL length (nominal stays), plus exclude-from-
        //! numbering. Unchecking restores the actual length to the nominal time signature.
        if (pickupCh && fm)
        {
            if (m_pickup)
            {
                const mu::engraving::Fraction len = parseTimeSigStr(m_pickupBeats);
                if (len.isValid())
                {
                    fm->adjustToLen(len);
                    fm->undoChangeProperty(mu::engraving::Pid::EXCLUDE_FROM_NUMBERING, true);
                }
            }
            else
            {
                fm->adjustToLen(fm->timesig());
                fm->undoChangeProperty(mu::engraving::Pid::EXCLUDE_FROM_NUMBERING, false);
            }
        }
    });

    //! #6 fix (0.19.2): after the text edits are applied + laid out, shrink the title VBox to fit its (now final, clean) content.
    //! The MusicXML importer pads the title frame -- resizeTitleBox sums each text bbox + ONE spatium, and pass2 ("add some
    //! height") piles MORE on top -- and in the GUI render MuseScore's VBox autosize does NOT override an explicit stored
    //! boxHeight (contentRect ~= boxHeight; the text-sum recompute is noImages-only). So the frame stayed bloated (a big gap,
    //! composer pushed to the bottom). We recompute the COMPACT height (resizeTitleBox's base: sum of the laid-out text bboxes +
    //! one spatium pad each, WITHOUT pass2's extra) and set it, autosize off, in a follow-up transaction (so it reads the
    //! post-edit bboxes and relayouts). Result matches the scan's compact proportions: composer right under the subtitle.
    //! S1: only refit when a TITLE-FRAME text field actually changed -- an instrument-only Save must not touch the frame.
    const bool frameTextCh = titleCh || subtitleCh || composerCh || arrangerCh || lyricistCh || translatorCh;
    mu::engraving::VBox* vbox = frameTextCh ? firstHeadVBox(score) : nullptr;
    if (vbox)
    {
        const double padding = vbox->style().spatium();
        double total = 0.0;
        for (const mu::engraving::EngravingItem* e : vbox->el())
        {
            if (e && e->isText())
            {
                total += e->height() + padding;
            }
        }

        if (total > 0.0)
        {
            const mu::engraving::Spatium def = vbox->propertyDefault(mu::engraving::Pid::BOX_HEIGHT).value<mu::engraving::Spatium>();
            const mu::engraving::Spatium fit = mu::engraving::Spatium::fromAbsolute(total, vbox->spatium());
            const mu::engraving::Spatium h = (fit > def) ? fit : def;
            notation->undoStack()->transaction(muse::TranslatableString("reprise", "Fit title frame"),
                                               [&](mu::engraving::Transaction&)
            {
                vbox->setAutoSizeEnabled(false);
                vbox->undoChangeProperty(mu::engraving::Pid::BOX_HEIGHT, h);
            });
        }
    }

    //! S1 (instrument selection): assign every part whose FINAL chosen template differs from the importer-detected instrument.
    //! Run as a SEPARATE follow-up step AFTER the "Confirm import details" metadata transaction (and the title-frame refit),
    //! NEVER nested inside it: the relabel (assignInstrumentToPart) opens its OWN undo transaction (replaceInstrument), and
    //! nesting that transaction inside an already-open one would corrupt the undo stack -- exactly why "Fit title frame" is
    //! also a separate follow-up. A row left at the importer-detected instrument (empty chosenTemplateId, or a chosen template
    //! that equals the detected one) is NOT reassigned -- but its displayed names are still applied below (0.21.14 #4b).
    //! 0.39.0 PURE RELABEL: the assign changes only name + sound/MIDI and leaves the scanned notes/transposition untouched
    //! (no compensating transpose); here we only map the chosen template id to its template and call it.
    if (m_instruments)
    {
        for (const PartInstrumentRow& r : m_instruments->rows())
        {
            //! 0.27.0 REMOVE-PARTS: skip a part the user marked for removal (when the removal will actually run) -- it is
            //! deleted as its own step right after this method, so neither assign it nor apply its names first.
            if (removingParts && r.markedForRemoval)
            {
                continue;
            }

            //! 0.29.0 BRACKET GROUP/SPLIT: suppress the instrument REASSIGN for a row to be grouped/split (see the matching
            //! note in the change-detection loop above); its displayed names still apply through the name-only path below.
            const bool restructureThis = (r.groupKey != 0) || r.splitRequested;
            const bool assignThis = !restructureThis && !r.chosenTemplateId.isEmpty() && r.chosenTemplateId != r.detectedInstrumentId;

            //! 0.22.5 FIX: a BLANK short name is now HONORED as a TRULY EMPTY short. It is applied as an empty (non-null)
            //! string, so muse renders the LONG (staff) name on system 1 and NO instrument label on subsequent systems
            //! (updateName removes the InstrumentName element for an empty name; formattedInstrumentName returns the raw
            //! shortName and never re-derives it from the long). This SUPERSEDES the earlier 0.21.x behaviour that fell a blank
            //! short back to the long name -- which wrongly repeated the staff name on every system (the "No.4 on every system"
            //! bug). A non-blank short is applied exactly as shown; QString("") is non-null, so the assign path treats it as
            //! "apply empty" (not "keep the current short"). Keys off the ACTUALLY-EMPTY displayed short string (trimmed),
            //! NEVER a dirty flag -- so an auto-populated non-empty short (e.g. "S. II") is still applied as-is.
            const QString shortApply = r.shortNameInScore.trimmed().isEmpty() ? QString("") : r.shortNameInScore;

            //! 0.21.9/0.21.10: ASSIGN path -- a real instrument change. The engine applies the chosen template AND sets the
            //! displayed staff names (nameInScore -> long, shortApply -> short), so the assign never clobbers the labels.
            if (assignThis)
            {
                const mu::engraving::InstrumentTemplate* templ = findInstrumentTemplateById(r.chosenTemplateId);
                if (!templ)
                {
                    LOGW() << "Reprise confirm: chosen instrument template not found, skipping: " << r.chosenTemplateId;
                    continue;
                }

                const mu::reprise::AssignResult ar = assignInstrumentToPart(notation, r.partId, templ, r.nameInScore,
                                                                            shortApply);
                if (!ar.ok)
                {
                    LOGW() << "Reprise confirm: assignInstrumentToPart failed for part " << r.partId << ": " << ar.error;
                }
                else
                {
                    LOGI() << "Reprise confirm: assigned part " << r.partId << " -> " << r.chosenTemplateId
                           << " (compensated=" << ar.compensated << ")";
                }

                continue;
            }

            //! 0.21.14 #4b: NAME-ONLY path -- the instrument is unchanged, so apply the part's CURRENT DISPLAYED long
            //! (nameInScore) + short (shortApply) for EVERY such part, whether AUTO-POPULATED or hand-edited. This no longer
            //! gates on the dirty flags (the old behaviour dropped an untouched auto-filled short, e.g. Piano's "P."): the
            //! dialog's displayed values are the user's confirmed intent, so what the dialog SHOWS is what lands in the score.
            const bool ok = setPartNamesInScore(notation, r.partId, r.nameInScore, shortApply);
            if (!ok)
            {
                LOGW() << "Reprise confirm: setPartNamesInScore failed for part " << r.partId;
            }
            else
            {
                LOGI() << "Reprise confirm: set name-in-score for part " << r.partId << " -> long='" << r.nameInScore
                       << "' short='" << shortApply << "'";
            }
        }
    }

    return true;
}

//! Fill an ImportConfirmFields block from the given field values (QString -> std::string).
static mu::reprise::ImportConfirmFields makeConfirmFields(const QString& title, const QString& subtitle, const QString& composer,
                                                         const QString& arranger, const QString& lyricist,
                                                         const QString& translator, const QString& copyright,
                                                         const QString& timeSig, int keyFifths, const QString& tempoWord,
                                                         int tempoBpm, int tempoNoteIndex, bool pickup, const QString& pickupBeats)
{
    mu::reprise::ImportConfirmFields f;
    f.title = title.toStdString();
    f.subtitle = subtitle.toStdString();
    f.composer = composer.toStdString();
    f.arranger = arranger.toStdString();
    f.lyricist = lyricist.toStdString();
    f.translator = translator.toStdString();
    f.copyright = copyright.toStdString();
    f.timeSig = timeSig.toStdString();
    f.keyFifths = keyFifths;
    f.tempoWord = tempoWord.toStdString();
    f.tempoBpm = tempoBpm;
    f.tempoNoteIndex = tempoNoteIndex;
    f.pickup = pickup;
    f.pickupBeats = pickupBeats.toStdString();

    return f;
}

void ImportConfirmModel::applyAndContinue()
{
    //! 0.21.7: release the modeless read-only guard FIRST -- applyEditsToScore writes through NotationUndoStack::prepareChanges/
    //! commitChanges, which a locked stack would swallow (no edits applied). Unlock, then apply.
    setScoreEditLocked(false);

    //! INCREMENT 4: apply the user's confirmed edits to the already-open score (undo-wrapped).
    const bool applied = applyEditsToScore();

    //! 0.27.0 REMOVE-PARTS: drop every part the user marked for removal on the Instrument Names tab. Runs as its OWN step --
    //! AFTER applyEditsToScore() (and its "Confirm import details" / "Fit title frame" / assign transactions), NEVER nested in
    //! them: INotationParts::removeItems opens its own undo transaction (notationparts.cpp), exactly the same constraint the
    //! assign engine respects. It runs on the now-UNLOCKED undo stack (setScoreEditLocked(false) ran first; a locked stack
    //! would silently swallow the delete). The subsequent project->save() re-writes the .repr, so the removal persists with no
    //! extra wiring. removingParts gates on the >=1-SURVIVOR HARD GUARD: if the marked set covers every part (marked >= total),
    //! SKIP removal entirely so a Save can never leave a scoreless project (the QML guard already forbids marking the last
    //! survivor; this is the belt-and-suspenders backstop). The same flag drove the assign/name exclusions in applyEditsToScore.
    const int32_t removeTotal = m_instruments ? m_instruments->count() : 0;
    const int32_t removeMarked = m_instruments ? m_instruments->markedForRemovalCount() : 0;
    const bool removingParts = (removeMarked >= 1 && removeMarked < removeTotal);
    if (removingParts)
    {
        const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
        const mu::notation::IMasterNotationPtr master = notation ? notation->masterNotation() : nullptr;
        const mu::notation::INotationPartsPtr parts = master ? master->parts() : nullptr;
        if (parts)
        {
            mu::notation::INotationParts::ItemsRemoval removal;
            for (const PartInstrumentRow& r : m_instruments->rows())
            {
                if (r.markedForRemoval)
                {
                    removal.partIds.push_back(muse::ID(r.partId));
                }
            }

            parts->removeItems(removal);
            LOGI() << "Reprise confirm: removed " << removal.partIds.size() << " marked part(s) of " << removeTotal;
        }
        else
        {
            LOGW() << "Reprise confirm: cannot resolve master notation parts; skipping part removal";
        }
    }

    //! 0.29.0 BRACKET GROUP/SPLIT: resolve the deferred grand-staff intents the user set on the Instrument Names tab. Runs
    //! as its OWN step(s) -- AFTER applyEditsToScore()'s metadata/assign/name transactions AND the removeItems step, NEVER
    //! nested in them: each INotationParts::group/split opens its own undo transaction (notationparts.cpp). On the now-
    //! UNLOCKED undo stack (setScoreEditLocked(false) ran at the top of this method). Groups first, then splits (the two
    //! intent sets are disjoint -- a row is never both). A marked-for-removal row (when the removal runs) is skipped, as is
    //! any row whose part no longer resolves; a group that would have fewer than two surviving members is skipped. The
    //! subsequent project->save() re-writes the .repr, so the restructure persists with no extra wiring.
    if (m_instruments)
    {
        const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
        const mu::notation::IMasterNotationPtr master = notation ? notation->masterNotation() : nullptr;
        const mu::notation::INotationPartsPtr parts = master ? master->parts() : nullptr;
        if (parts)
        {
            //! GROUPS: cluster surviving rows by groupKey, preserving first-seen (display) order within each group so the
            //! grand staff presents its staves top-to-bottom as shown. The first member of each group is the grand-staff target.
            std::vector<int32_t> groupOrder;
            std::unordered_map<int32_t, muse::IDList> groupMembers;
            for (const PartInstrumentRow& r : m_instruments->rows())
            {
                if (r.groupKey == 0 || (removingParts && r.markedForRemoval))
                {
                    continue;
                }

                if (groupMembers.find(r.groupKey) == groupMembers.end())
                {
                    groupOrder.push_back(r.groupKey);
                }

                groupMembers[r.groupKey].push_back(muse::ID(r.partId));
            }

            for (int32_t key : groupOrder)
            {
                const muse::IDList& members = groupMembers[key];
                if (members.size() >= 2 && parts->canGroupParts(members))
                {
                    parts->groupPartsIntoGrandStaff(members);
                    LOGI() << "Reprise confirm: grouped " << members.size() << " parts into a grand staff (group " << key << ")";
                }
                else
                {
                    LOGW() << "Reprise confirm: skipping grand-staff group " << key << " (fewer than two surviving members)";
                }
            }

            //! SPLITS: break each requested grand-staff part back into single-staff parts (one undo step each).
            for (const PartInstrumentRow& r : m_instruments->rows())
            {
                if (!r.splitRequested || (removingParts && r.markedForRemoval))
                {
                    continue;
                }

                const muse::ID partId(r.partId);
                if (parts->canSplitPart(partId))
                {
                    parts->splitGrandStaffPart(partId);
                    LOGI() << "Reprise confirm: split grand-staff part " << r.partId << " into single-staff parts";
                }
                else
                {
                    LOGW() << "Reprise confirm: skipping split of part " << r.partId << " (not a multi-staff part)";
                }
            }
        }
        else
        {
            LOGW() << "Reprise confirm: cannot resolve master notation parts; skipping grand-staff group/split";
        }
    }

    //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY (RECORD): remember the user's edited staff/short names per concrete instrument
    //! template so a future import of the same instrument auto-fills them. Edit-triggered + last-write-wins (see recordNamePrefs).
    recordNamePrefs();

    //! INCREMENT 5: record the "Confirm the basics" provenance (what the user confirmed + what Audiveris detected) on the
    //! project, then re-save the .repr so importconfirm.json is embedded (written only on Save and Continue, never on Cancel),
    //! and re-prepend the .repr so the Scans-home recent card re-reads the edited Title/Composer.
    const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
    if (project)
    {
        mu::reprise::ImportConfirmState state;
        state.version = 1;
        state.confirmed = makeConfirmFields(m_title, m_subtitle, m_composer, m_arranger, m_lyricist, m_translator, m_copyright,
                                            m_timeSignature, m_keyAccidentals, m_tempo, m_tempoBpm, m_tempoNoteIndex,
                                            m_pickup, m_pickupBeats);

        //! PROVENANCE: `detected` is the ORIGINAL Audiveris baseline and must survive re-confirms. load() reads m_orig* off the
        //! CURRENT score -- on a FIRST confirm that IS the detected baseline, but on a RE-OPEN (the 0.19.9 Edit-import-details
        //! action) the score already carries the previously-CONFIRMED values, so m_orig* are NOT the Audiveris baseline. So when
        //! the project already holds an importconfirm record (from the .repr on open, or an earlier Save and Continue this
        //! session), PRESERVE its detected and only update confirmed. First confirm (no prior record) -> detected = the as-loaded
        //! m_orig* baseline, exactly as before.
        if (project->hasImportConfirmState())
        {
            state.detected = project->importConfirmState().detected;
        }
        else
        {
            state.detected = makeConfirmFields(m_origTitle, m_origSubtitle, m_origComposer, m_origArranger, m_origLyricist,
                                               m_origTranslator, m_origCopyright, m_origTimeSignature, m_origKeyAccidentals,
                                               m_origTempo, m_origTempoBpm, m_origTempoNoteIndex, m_origPickup, m_origPickupBeats);
        }

        //! 0.21.10 BUG-5 REOPEN-PERSISTENCE: snapshot the final per-part selection so a reopen restores "you picked" + the
        //! chosen instrument + both staff names instead of rebuilding from the score. One record per row (keyed by partId),
        //! carrying the final chosen template (empty when the detected instrument was kept), both applied staff names, and the
        //! badge state. load() overlays these by partId on the next open.
        if (m_instruments)
        {
            //! 0.29.0 BRACKET GROUP: a grouped part's NON-FIRST members are re-parented into the first member (the grand-staff
            //! target) and then removed, so their partIds no longer resolve on reopen -- persisting them would be dead weight.
            //! Track which groupKeys have already contributed their target (the first row seen for that key) and skip the rest.
            std::unordered_set<int32_t> groupTargetSeen;

            for (const PartInstrumentRow& r : m_instruments->rows())
            {
                //! 0.27.0 REMOVE-PARTS: never persist a per-part record for a part just deleted (when the removal ran) -- its
                //! partId no longer resolves on reopen, so a stale record would just be dead weight in the .repr.
                if (removingParts && r.markedForRemoval)
                {
                    continue;
                }

                //! 0.29.0: skip a grouped non-target member (its part is consumed by the grand staff on Save).
                if (r.groupKey != 0)
                {
                    if (groupTargetSeen.find(r.groupKey) != groupTargetSeen.end())
                    {
                        continue;
                    }

                    groupTargetSeen.insert(r.groupKey);
                }

                mu::reprise::PartInstrumentConfirm pc;
                pc.partId = r.partId.toStdString();
                pc.chosenTemplateId = r.chosenTemplateId.toStdString();
                pc.nameInScore = r.nameInScore.toStdString();
                pc.shortName = r.shortNameInScore.toStdString();
                pc.guessState = r.guessState;
                pc.groupKey = r.groupKey;
                pc.splitRequested = r.splitRequested;
                state.parts.push_back(std::move(pc));
            }
        }

        project->setImportConfirmState(state);

        //! Reprise 0.35.0: the FIRST on-disk write of the imported score happens HERE (import no longer auto-persists at
        //! recognition). saveConfirmedProject() silently SAVE-ASes a fresh import to the Scores folder, re-saves a reopened
        //! .repr in place, is a no-op for the IMPLICIT Scores-folder target under --test, and repoints the Scans-home recent
        //! card to the just-saved .repr (so it re-reads the EDITED Title/Composer). setImportConfirmState above ran first, so
        //! importconfirm.json is embedded by this save.
        saveConfirmedProject();
    }

    //! Release the modal single-import guard (the dtor also does, as a catch-all); the QML then closes the dialog.
    if (importProgressTracker())
    {
        importProgressTracker()->setConfirmActive(false);
    }

    LOGI() << "Reprise confirm dialog: applyAndContinue (applied=" << applied << ")";

    return;
}

//! Reprise 0.35.1: write a freshly-imported project to `reprPath` (SaveAs), then repoint the Scans-home recent card to it and
//! drop the throwaway import temp (`prevPath`). Shared by the NO-collision silent save and both re-import collision-prompt
//! branches (Save as new copy / Replace), so the save + recent-list repoint stay identical across all three paths. `recentCtrl`
//! may be null (the repoint is then skipped). Best-effort: a failed save logs and leaves the project open + unsaved. Free
//! (file-local) so the async collision-prompt resolve callback can call it WITHOUT touching the (by-then-destroyed) model --
//! it captures only the project + recent-files shared_ptrs (keeping both alive) and the paths, never `this`.
static void saveImportedProjectTo(const mu::project::INotationProjectPtr& project,
                                  const std::shared_ptr<mu::project::IRecentFilesController>& recentCtrl,
                                  const muse::io::path_t& reprPath, const muse::io::path_t& prevPath)
{
    if (!project)
    {
        return;
    }

    const muse::Ret ret = project->save(reprPath, mu::project::SaveMode::SaveAs);
    if (!ret)
    {
        LOGW() << "Reprise confirm: save-as of the imported project to the Scores folder failed: " << ret.toString();
        return;
    }

    //! Point the recent list at the saved .repr and drop the throwaway import temp the open added (no-op if it was never
    //! listed, or is the same path).
    if (recentCtrl)
    {
        if (!prevPath.empty() && prevPath != reprPath)
        {
            recentCtrl->removeRecentFile(prevPath);
        }
        recentCtrl->prependRecentFile(mu::project::RecentFile(reprPath));
    }

    LOGI() << "Reprise confirm: imported score saved as .repr: " << reprPath.toQString();

    return;
}

void ImportConfirmModel::saveConfirmedProject()
{
    const mu::project::INotationProjectPtr project = projectSession() ? projectSession()->project() : nullptr;
    if (!project)
    {
        return;
    }

    //! Capture the pre-save path FIRST. For a fresh import this is the throwaway scan-geometry-stripped MusicXML temp the
    //! open added to the recent list; once the real .repr lands we drop it. For an already-saved project it equals the final
    //! path and is left untouched (the differs-check below).
    const muse::io::path_t prevPath = project->path();

    //! A project opened from a .repr (the 0.19.9 Edit-import-details reopen) or one the tester already SAVE-ASed via MCP has
    //! an explicit path -> re-save in place (this also preserves an explicit MCP save/save-at/save-as target under --test).
    //! Only a freshly-imported, never-saved project (isNewlyCreated) needs an implicit Scores-folder target built below.
    if (!project->isNewlyCreated())
    {
        const muse::Ret ret = project->save();
        if (!ret)
        {
            LOGW() << "Reprise confirm: re-save of the .repr failed: " << ret.toString();
            return;
        }

        if (recentFilesController())
        {
            recentFilesController()->prependRecentFile(mu::project::RecentFile(project->path()));
        }

        return;
    }

    //! Build the silent Scores-folder target, reusing the old auto-save's logic: userProjectsPath() (fall back to the scan's
    //! own folder if unconfigured), named from the source scan's base name, de-duped with a (N) increment so a repeat import
    //! of the SAME scan never clobbers an existing bundle. The .repr suffix is defined canonically in project/internal/reprfile.h.
    const QString scanPath = project->reprOriginalScanPath().toQString();
    QString base = QFileInfo(scanPath).completeBaseName();
    if (base.isEmpty())
    {
        base = project->displayName();
    }
    if (base.isEmpty())
    {
        base = QStringLiteral("Untitled");
    }

    QString dir = projectConfiguration() ? projectConfiguration()->userProjectsPath().toQString() : QString();
    if (dir.isEmpty() && !scanPath.isEmpty())
    {
        dir = QFileInfo(scanPath).absolutePath();
    }
    if (dir.isEmpty())
    {
        LOGW() << "Reprise confirm: cannot resolve a Scores folder for the imported save; leaving the project unsaved";
        return;
    }

    //! Reprise 0.35.1 SANDBOX REDIRECT (replaces the old REPRISE_TEST_MODE write-SKIP early-return): under automated --test we
    //! must never litter the user's real Scores folder, yet we DO want the WHOLE save + collision flow to run so the re-import
    //! collision prompt is headless-testable. So redirect the target dir to a throwaway temp sandbox (%TEMP%/reprise-test-saves);
    //! everything downstream -- the canonical name, the collision check, the branded prompt, the (N) de-dupe, the save -- then
    //! operates there, leaving the real Scores folder pristine while collisions fire normally. An EXPLICIT MCP save/save-at/
    //! save-as to a chosen path is a different code path (the !isNewlyCreated branch above) and is unaffected.
    if (qEnvironmentVariableIsSet("REPRISE_TEST_MODE"))
    {
        dir = QDir::tempPath() + "/reprise-test-saves";
    }

    QDir().mkpath(dir);

    //! Reprise 0.35.1 RE-IMPORT COLLISION PROMPT. The CANONICAL target is <dir>/<base>.repr (under --test, <dir> is the sandbox
    //! set above). If it is FREE, save silently exactly as the 0.35.0 path did (a first import of any scan, or any import whose
    //! name is still free, never prompts -- the old (N) loop would have yielded this same free name on its first check). Only an
    //! ACTUAL name collision raises the dialog -- including under --test, where it now fires against the sandbox copy.
    const QString canonicalPath = dir + "/" + base + ".repr";
    if (!QFileInfo::exists(canonicalPath))
    {
        saveImportedProjectTo(project, recentFilesController(), muse::io::path_t(canonicalPath), prevPath);
        return;
    }

    //! COLLISION: a .repr of this name already exists in the target folder (a re-import of the same scan, or a name clash). Ask
    //! the user with the REUSABLE branded three-way confirm dialog (RepriseConfirmDialog). CRITICAL LIFETIME: this model is
    //! destroyed the instant applyAndContinue() returns and the QML runs root.hide(), so each button's bound action must NEVER
    //! touch `this`: it captures BY VALUE the project + recent-files shared_ptrs (each copy keeps its target alive past this model)
    //! and the computed dir/base/paths, and drives the save from those alone. The dialog's OWN model (RepriseConfirmDialogModel)
    //! holds those actions on the independent confirm-dialog window, so they outlive us. This is exactly why the old
    //! interactive()->question() path failed here: its promise's onResolve was orphaned the moment our transient parent died on
    //! root.hide(), so the prompt never presented. "Save as new copy" is the SAFE, accented default; "Replace" is destructive;
    //! "Cancel" writes nothing.
    const std::shared_ptr<mu::project::IRecentFilesController> recentCtrl = recentFilesController();

    //! Defensive: if the dialog surfaces are somehow unresolvable, NEVER lose the import -- fall back to the SAFE, non-destructive
    //! (N)-increment copy (the old 0.35.0 behaviour) rather than prompting or overwriting.
    if (!interactive() || !proofingViewControl())
    {
        QString candidate = canonicalPath;
        for (int32_t n = 2; QFileInfo::exists(candidate); ++n)
        {
            candidate = dir + "/" + base + " (" + QString::number(n) + ").repr";
        }

        LOGW() << "Reprise confirm: re-import collision but no dialog surface; defaulting to new copy " << candidate;
        saveImportedProjectTo(project, recentCtrl, muse::io::path_t(candidate), prevPath);
        return;
    }

    //! Build the three-button config. Each onInvoke captures by value (project/recentCtrl shared_ptrs keep their targets alive;
    //! dir/base/canonicalPath/prevPath are plain copies), so it runs correctly after this model is gone.
    RepriseConfirmDialogConfig cfg;
    cfg.title = muse::qtrc("reprise", "A saved score with this name already exists");
    //! Reprise 0.36.0: the message is a RichText rich-text string (RepriseConfirmDialog.qml renders it as Text.RichText, so a
    //! true <ul><li> bulleted list with a hanging indent is honored). An intro line names the three options, then each option is
    //! a bullet whose action-word(s) are bolded with <b>…</b> to map it to its button: "Cancel" -> Cancel, "Replace" -> Replace,
    //! "Save"/"as new copy" -> Save as new copy. The Cancel parenthetical is italicized with <i>…</i>. Generic (no filename).
    cfg.message = muse::qtrc("reprise",
                             "Your scores folder already has a saved Reprise file for this scan. You may choose from the "
                             "following three options:"
                             "<ul>"
                             "<li><b>Cancel</b> the save process <i>(i.e., open this import without saving it, allowing you to "
                             "then save it as a different name.)</i></li>"
                             "<li><b>Replace</b> the existing import with this new version</li>"
                             "<li><b>Save</b> this import <b>as new copy</b></li>"
                             "</ul>");

    //! "Cancel" (non-destructive, writes NOTHING): the imported score stays open as an unsaved working score (consistent with the
    //! "import opens unsaved" model); the user can Save / Save As later.
    RepriseConfirmButton cancelBtn;
    cancelBtn.label = muse::qtrc("reprise", "Cancel");
    cancelBtn.id = "cancel";
    cancelBtn.isDefault = false;
    cancelBtn.isDestructive = false;
    cancelBtn.onInvoke = []()
    {
        LOGI() << "Reprise confirm: re-import collision -- user chose Cancel; leaving the imported score open + unsaved";
    };

    //! "Replace" (destructive): overwrite the existing <base>.repr in place.
    RepriseConfirmButton replaceBtn;
    replaceBtn.label = muse::qtrc("reprise", "Replace");
    replaceBtn.id = "replace";
    replaceBtn.isDefault = false;
    replaceBtn.isDestructive = true;
    replaceBtn.onInvoke = [project, recentCtrl, canonicalPath, prevPath]()
    {
        LOGI() << "Reprise confirm: re-import collision -- user chose Replace; overwriting the existing .repr";
        saveImportedProjectTo(project, recentCtrl, muse::io::path_t(canonicalPath), prevPath);
    };

    //! "Save as new copy" (the SAFE, accented default): the SAME (N)-increment de-dupe the 0.35.0 path used -- <base> (2).repr,
    //! (3)... The canonical name is known taken (that is why we are here), so the loop starts at n = 2.
    RepriseConfirmButton saveNewCopyBtn;
    saveNewCopyBtn.label = muse::qtrc("reprise", "Save as new copy");
    saveNewCopyBtn.id = "save-new-copy";
    saveNewCopyBtn.isDefault = true;
    saveNewCopyBtn.isDestructive = false;
    saveNewCopyBtn.onInvoke = [project, recentCtrl, dir, base, canonicalPath, prevPath]()
    {
        QString candidate = canonicalPath;
        for (int32_t n = 2; QFileInfo::exists(candidate); ++n)
        {
            candidate = dir + "/" + base + " (" + QString::number(n) + ").repr";
        }

        LOGI() << "Reprise confirm: re-import collision -- user chose Save as new copy; writing " << candidate;
        saveImportedProjectTo(project, recentCtrl, muse::io::path_t(candidate), prevPath);
    };

    //! Footer order (left -> right): Cancel, Replace, Save as new copy -- so the accented default sits right-most / primary.
    cfg.buttons.push_back(std::move(cancelBtn));
    cfg.buttons.push_back(std::move(replaceBtn));
    cfg.buttons.push_back(std::move(saveNewCopyBtn));

    LOGI() << "Reprise confirm: re-import collision on " << canonicalPath << " -- prompting (new copy / replace / cancel)";

    //! Hand the config to the app-lifetime control + open the independent branded dialog, then RETURN: we may be destroyed
    //! immediately (root.hide()), but the dialog + its bound actions stand alone.
    RepriseConfirmDialogModel::open(proofingViewControl(), interactive(), std::move(cfg));

    return;
}

QString ImportConfirmModel::instrumentNamePrefsPath() const
{
    if (!globalConfiguration())
    {
        return QString();
    }

    //! Same app-data dir the feedback offline queue writes to; one flat JSON file alongside it.
    return globalConfiguration()->userAppDataPath().toQString() + "/instrument-name-prefs.json";
}

void ImportConfirmModel::recordNamePrefs()
{
    if (!m_instruments)
    {
        return;
    }

    const QString prefsPath = instrumentNamePrefsPath();
    if (prefsPath.isEmpty())
    {
        return;
    }

    InstrumentNamePrefs prefs(prefsPath);

    for (const PartInstrumentRow& r : m_instruments->rows())
    {
        //! Only remember a row the user DELIBERATELY touched -- a purely auto-derived name adds no signal and would just store
        //! OMR noise. The dirty flags (nameEdited / shortEdited) are the deliberate-edit signal.
        if (!r.nameEdited && !r.shortEdited)
        {
            continue;
        }

        //! 0.26.2 DON'T-POISON GATE: only remember a CONFIDENTLY identified part -- a green "guessed" exact-hit (Confident) or a
        //! deliberate Choose pick (UserPicked). An amber "please assign" / unrecognized default-Piano fallback (Unmatched) is
        //! exactly the case that poisoned the memory ("No. 4" on an unrecognized single-staff scan -> remembered against the
        //! default piano template), so it is never upserted regardless of a name edit.
        const auto guessState = static_cast<PartInstrumentListModel::GuessState>(r.guessState);
        if (guessState != PartInstrumentListModel::GuessState::Confident
            && guessState != PartInstrumentListModel::GuessState::UserPicked)
        {
            continue;
        }

        //! Key the pref by the template the part actually resolves to: the chosen/guessed one, else the importer-detected
        //! instrument (so editing a kept-detected Piano still remembers "piano").
        const QString templateId = r.chosenTemplateId.isEmpty() ? r.detectedInstrumentId : r.chosenTemplateId;
        if (templateId.isEmpty())
        {
            continue;
        }

        //! Record ONLY for a concrete instrument -- never a generic/placeholder ("Voice", "MusicXML Part", ...), which carries
        //! no reusable preference. Piano / Grand Piano ARE concrete (see isGenericInstrumentTemplateName). The concreteness
        //! check prefers the resolved template's trackName, but falls back to the row's DISPLAYED instrument name when the id is
        //! not an instruments.xml template id (an importer-detected instrument kept as-is) -- the pref is still keyed by the
        //! stable id string, which is what the next import's detected id will match.
        const mu::engraving::InstrumentTemplate* t = findInstrumentTemplateById(templateId);
        const QString checkName = t ? t->trackName.toQString()
                                    : (r.chosenInstrumentName.isEmpty() ? r.detectedInstrumentName : r.chosenInstrumentName);
        if (isGenericInstrumentTemplateName(checkName))
        {
            continue;
        }

        //! Remember the NUMBER-STRIPPED displayed names: the staff-name long without its instance numeral ("I Soprano" ->
        //! "Soprano") and the short-name STEM without its numeral ("Sop. I" -> "Sop."). The seed re-derives each part's own scan
        //! number at import time, so storing the stem (not the numbered short) is what makes the memory reusable across parts.
        const QString longPref = stripInstrumentNumber(r.nameInScore);
        const QString shortStem = stripInstrumentNumber(r.shortNameInScore);

        //! 0.30.0 PER-FIELD GATING (supersedes the 0.26.2 all-or-nothing-per-row veto): the long and short name fields are now
        //! judged INDEPENDENTLY, so a non-generic field IS remembered even when the OTHER field was left at a generic/default/
        //! blank value. A field is rememberable only when it is non-empty AND not a placeholder ("Voice", "Piano", ...) AND not a
        //! bare number / "No. N" / lone Roman-numeral label ("No. 4", "4", "IV") -- the same 0.26.2 don't-poison test, applied per
        //! field rather than to the whole row. This closes the 0.26.2 gap where a good user-edited SHORT (e.g. "Keys." on a
        //! defaulted-Piano part whose long stayed "Piano") was dropped because the generic LONG vetoed the entire upsert. A BLANK
        //! field is "no preference", never a bad label. The confident/UserPicked guessState guardrail above still gates the row.
        const bool longOk = !longPref.isEmpty() && !isScannedNamePlaceholder(longPref) && !isGenericOrNumberLabel(longPref);
        const bool shortOk = !shortStem.isEmpty() && !isScannedNamePlaceholder(shortStem) && !isGenericOrNumberLabel(shortStem);
        if (!longOk && !shortOk)
        {
            continue;   //! neither field carries a rememberable value -- nothing worth storing for this template
        }

        //! Per-field MERGE against the store's CURRENT entry: upsert overwrites BOTH fields (last-write-wins), so a field we are
        //! NOT recording this time (left generic/blank) must carry forward its PREVIOUSLY remembered value rather than blank it --
        //! otherwise recording a good short would wipe a good remembered long, and vice versa (the symmetric asymmetry). A field
        //! with no prior value simply stays empty, which the seed reads as "no preference".
        const InstrumentNamePref existing = prefs.get(templateId);
        const QString longToStore = longOk ? longPref : existing.longName;
        const QString shortToStore = shortOk ? shortStem : existing.shortStem;

        prefs.upsert(templateId, longToStore, shortToStore);
    }

    return;
}

void ImportConfirmModel::cancel()
{
    //! INCREMENT 1 STUB: dismiss without applying. The QML closes the dialog. Release the single-import guard promptly.
    if (importProgressTracker())
    {
        importProgressTracker()->setConfirmActive(false);
    }

    //! 0.21.7: release the modeless read-only guard (restore the score to editable).
    setScoreEditLocked(false);

    LOGI() << "Reprise confirm dialog: cancel (increment 1 stub)";

    return;
}

void ImportConfirmModel::setScoreEditLocked(bool locked)
{
    //! 0.21.7 modeless read-only guard. Resolve the current notation's undo stack and lock / unlock it. m_scoreEditLocked tracks
    //! OUR lock so an unlock never clears a lock we did not set, and a no-score / repeated call is a safe no-op. A LOCKED stack
    //! makes NotationUndoStack::prepareChanges a no-op -> every undoable edit is suppressed while navigation (which never touches
    //! the undo stack) still works. See the header note. Pure reprise-side (public INotationUndoStack API; no muse edit).
    if (m_scoreEditLocked == locked)
    {
        return;
    }

    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    const mu::notation::INotationUndoStackPtr undoStack = notation ? notation->undoStack() : nullptr;
    if (!undoStack)
    {
        return;
    }

    if (locked)
    {
        undoStack->lock();
    }
    else
    {
        undoStack->unlock();
    }

    m_scoreEditLocked = locked;

    LOGI() << "Reprise confirm dialog: score editing " << (locked ? "LOCKED (read-only inspect)" : "UNLOCKED");

    return;
}

void ImportConfirmModel::chooseInstrument(int row)
{
    //! S1 instrument selection: open muse's instrument picker for the row's part, from THIS model's context. Build the
    //! InstrumentKey exactly as PartTreeItem::replaceInstrument does, invoke the context-scoped scenario, and on resolve
    //! record the pick on the row (guessState = UserPicked). The promise resolves when the user picks and rejects/cancels
    //! otherwise; a cancel leaves the row untouched. No-op on any missing link.
    if (!m_instruments)
    {
        return;
    }

    const PartInstrumentRow* r = m_instruments->rowAt(row);
    if (!r)
    {
        return;
    }

    if (!selectInstrumentsScenario())
    {
        LOGW() << "Reprise confirm: instrument picker scenario not resolvable from this context";
        return;
    }

    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    mu::engraving::Score* score = (notation && notation->elements()) ? notation->elements()->msScore() : nullptr;
    if (!score)
    {
        return;
    }

    //! Resolve the part by id (the row holds the id, stable across any reorder) to build the picker key.
    const mu::engraving::Part* part = nullptr;
    for (const mu::engraving::Part* p : score->parts())
    {
        if (p && p->id().toQString() == r->partId)
        {
            part = p;
            break;
        }
    }

    if (!part)
    {
        return;
    }

    mu::notation::InstrumentKey key;
    key.partId = part->id();
    key.instrumentId = part->instrumentId();
    key.tick = mu::engraving::Part::MAIN_INSTRUMENT_TICK;

    const QString capturedPartId = r->partId;

    //! 0.21.10 BUG-4: capture the row's scanned long name so the pick can re-derive BOTH staff-name defaults from the picked
    //! instrument's template (respecting the user-edited dirty flags, inside setChosenByPartId).
    QString capturedScannedLong = r->originalLongName.trimmed();
    if (capturedScannedLong.isEmpty())
    {
        capturedScannedLong = r->recognizedName;
    }

    muse::async::Promise<mu::notation::InstrumentTemplate> promise = selectInstrumentsScenario()->selectInstrument(key);
    promise.onResolve(this, [this, capturedPartId, capturedScannedLong](const mu::notation::InstrumentTemplate& templ) {
        if (!m_instruments)
        {
            return;
        }

        const QString templId = templ.id.toQString();
        const QString templName = templ.trackName.toQString();
        const QString label = repriseTransposeLabel(templ.transpose);

        //! Re-derive the long + short staff-name defaults from the picked template; setChosenByPartId applies each only to a
        //! field the user has not edited.
        QString defLong;
        QString defShort;
        defaultNamesInScore(capturedScannedLong, templ.instrumentName.longName().toQString(),
                            templ.instrumentName.shortName().toQString(), defLong, defShort);

        //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY: a Choose re-pick re-seeds from the NEWLY-picked instrument's remembered
        //! preference (when one exists for a concrete template), exactly like load()'s seed. setChosenByPartId still respects the
        //! user-edited dirty flags, so a manual edit is never clobbered.
        const QString prefsPath = instrumentNamePrefsPath();
        if (!prefsPath.isEmpty() && !templId.isEmpty() && !isGenericInstrumentTemplateName(templName))
        {
            const InstrumentNamePref pref = InstrumentNamePrefs(prefsPath).get(templId);
            if (pref.valid)
            {
                applyNamePrefToDefaults(capturedScannedLong, pref.longName, pref.shortStem, defLong, defShort);
            }
        }

        m_instruments->setChosenByPartId(capturedPartId, templId, templName,
                                         PartInstrumentListModel::GuessState::UserPicked, label, defLong, defShort);

        LOGI() << "Reprise confirm: user picked instrument for part " << capturedPartId << " -> " << templId
               << " (nameDefault='" << defLong << "' shortDefault='" << defShort << "')";
    });
    promise.onReject(this, [](int code, const std::string& msg) {
        LOGI() << "Reprise confirm: instrument pick cancelled/failed for picker code=" << code << " msg=" << msg;
    });

    return;
}
