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

#include "correctionkeypadmodel.h"

#include "rcommand/commandtypes.h"
#include "engraving/types/types.h"
#include "engraving/types/fraction.h"
#include "engraving/dom/accidental.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/score.h"
#include "engraving/dom/select.h"

#include "notation/inotation.h"
#include "notation/inotationelements.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationnoteinput.h"

using namespace mu::reprise;
using namespace muse;

CorrectionKeypadModel::CorrectionKeypadModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: Nothing that resolves the IoC context may run here -- iocCtxForQmlObject(this) is lazy and the QQmlContext is
    //! attached only after this ctor returns. Touching a ContextInject (commandDispatcher() / commandsController()) now trips
    //! the "QQmlContext is not set" assert and resolves to a null service. All context-dependent setup is deferred to init(),
    //! driven by the panel's Component.onCompleted (mirrors RepriseStatusBarExportModel).
}

CorrectionKeypadModel::~CorrectionKeypadModel()
{
    //! LEAK GUARD (exit path 3): the keypad is being destroyed (the proofing dock is torn down, or the score/project is
    //! closing) while Insert mode is active. Note input is global score state, so force it OFF here so a destroyed keypad can
    //! never leave the editor stranded in insert-entry. When the notation is already gone (full app/project shutdown),
    //! noteInput() returns null and this is a safe no-op -- the input state dies with the score being discarded anyway.
    endInsertModeIfActive();

    //! Unregister from the MCP bridge so a torn-down keypad is never driven by reprise.keypad-action (QPointer-guarded, so
    //! unregister only clears the slot when it still points at us). Guarded on m_inited: we only ever registered in init().
    if (m_inited && proofingViewControl())
    {
        proofingViewControl()->unregisterKeypad(this);
    }
}

void CorrectionKeypadModel::init()
{
    if (m_inited)
    {
        return;
    }

    m_inited = true;

    //! Keep the pad's checked/enabled state live. The three notifications cover everything the keypad reflects: the selection
    //! (what duration/dot/rest/accidental/voice is active + whether the gate is open), the undo stack (an edit lands, the
    //! navigator re-walks, the selected note's values change) and note-input state. The onNotify receiver is this (Asyncable),
    //! so each connection auto-disconnects on destruction.
    if (commandsController())
    {
        commandsController()->selectionChanged().onNotify(this, [this]()
        {
            //! Reprise (0.34.0) LEAK-GUARD REWORK: a deselect while in Insert mode NO LONGER ends note input. Insert is now
            //! enterable (and usable) with NO selection -- the pen stays armed on the live input position as the user places,
            //! and clicking away must not drop them out of Insert. The real leak paths -- toggling back to Modify (setInsertMode
            //! false, exit path 1) and panel/score teardown (the destructor, exit path 3) -- still force note input OFF, so the
            //! editor is never left stranded in note-input entry. (0.33.0 forced endNoteInput() here; that conflicted with
            //! Insert-without-selection and was removed.)
            refresh();
        });

        commandsController()->stackChanged().onNotify(this, [this]()
        {
            refresh();
        });

        commandsController()->noteInputStateChanged().onNotify(this, [this]()
        {
            refresh();
        });
    }

    //! Publish this live keypad to the MCP bridge so the dev reprise.keypad-action handler can drive it by meta-call (the
    //! same decoupled self-register idiom the navigator/confirm view-models use). Unregistered in the dtor.
    if (proofingViewControl())
    {
        proofingViewControl()->registerKeypad(this);
    }

    refresh();

    return;
}

void CorrectionKeypadModel::dispatch(const QString& commandId)
{
    if (!commandDispatcher())
    {
        return;
    }

    //! Fire the bare alias command id onto the current selection. muse::rcommand::Command is a Uri; the dispatch(const Command&)
    //! helper builds the request. The handlers (NotationCommandController::setDuration/toggleRest/toggleDots/changeVoice/...)
    //! operate IN PLACE on a present note/rest selection -- the keypad's canEdit gate guarantees one is selected, so the
    //! "nothing selected -> start note-input" fallback is never reached. Promise ignored.
    commandDispatcher()->dispatch(muse::rcommand::Command(commandId.toStdString()));

    return;
}

void CorrectionKeypadModel::removeSelectedBeats()
{
    //! Defense in depth: re-check the whole-measure / barline guard against the LIVE selection right now, so even a stray
    //! or queued call can never delete a whole measure or merge two bars. The QML button already gates enabled on
    //! canRemoveBeats, but this guarantees it independent of the UI state.
    if (!selectionIsContainedForRemoval())
    {
        return;
    }

    //! Shorten the measure by removing the selected beats. This is the exact command the navigator "Trim" also drives;
    //! here the selection is whatever the user has (a wrong note/rest, or a partial within-measure range), and the guard
    //! above guarantees it is contained -> cmdTimeDelete shortens only that measure, leaving following measures intact.
    dispatch("command://notation/remove-selected-range");

    return;
}

bool CorrectionKeypadModel::selectionIsContainedForRemoval() const
{
    auto c = commandsController();
    //! Must have a note or rest selected (the same gate the pad's canEdit uses): this also rules out a selected end-barline
    //! (which cmdTimeDelete would treat as a join-measures request) -- isNoteOrRestSelected is false for a barline.
    if (!c || !c->isNoteOrRestSelected())
    {
        return false;
    }

    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    mu::engraving::Score* score = (notation && notation->elements()) ? notation->elements()->msScore() : nullptr;
    if (!score)
    {
        return false;
    }

    const mu::engraving::Selection& sel = score->selection();
    if (sel.isNone())
    {
        return false;
    }

    //! A single note/rest selection takes cmdTimeDelete's non-range branch: it removes just that chord/rest's own duration
    //! from its measure -> contained, EXCEPT one whole-measure case: a chord/rest that starts AT the measure's start AND
    //! fills the entire bar (a full-measure rest, or a whole note that spans the measure). Removing that covers the whole
    //! measure from its start, so cmdTimeDelete's doTimeDelete reaches deleteMeasures and DELETES the bar -- the exact
    //! accidental-measure-deletion this per-note tool must refuse. (A full-measure rest selects as a SINGLE element, not a
    //! range, so the range branch below never sees it; it has to be caught here.) Any other single note/rest -- not at the
    //! bar start, or shorter than the bar -- only shortens its measure (contained), so it stays allowed.
    if (!sel.isRange())
    {
        const mu::engraving::ChordRest* cr = sel.cr();
        if (cr)
        {
            const mu::engraving::Measure* cm = cr->measure();
            if (cm && cr->rtick().isZero() && cr->actualTicks() >= cm->ticks())
            {
                return false;
            }
        }

        return true;
    }

    //! A RANGE: reject anything that is NOT a partial slice of ONE measure.
    //! (a) crossing a measure boundary (start measure != end measure) -> multi-measure time delete.
    mu::engraving::MeasureBase* mb1 = sel.startMeasureBase();
    mu::engraving::MeasureBase* mb2 = sel.endMeasureBase();
    if (!mb1 || mb1 != mb2 || !mb1->isMeasure())
    {
        return false;
    }

    //! (b) the WHOLE measure (start of the bar through its end) -> cmdTimeDelete's deleteMeasures branch deletes the bar.
    const mu::engraving::Measure* m = mu::engraving::toMeasure(mb1);
    const mu::engraving::Fraction ts = sel.tickStart();
    const mu::engraving::Fraction te = sel.tickEnd();
    if (ts <= m->tick() && te >= m->tick() + m->ticks())
    {
        return false;
    }

    //! A partial range strictly inside one measure -> contained (shortens only this measure). Safe.

    return true;
}

mu::notation::INotationNoteInputPtr CorrectionKeypadModel::noteInput() const
{
    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (!notation || !notation->interaction())
    {
        return nullptr;
    }

    return notation->interaction()->noteInput();
}

void CorrectionKeypadModel::endInsertModeIfActive()
{
    //! Shared by both leak guards (deselect + teardown): force note input OFF whenever the keypad believes it is in Insert
    //! mode. Checked against the LIVE note-input state too, so it is a safe no-op if note input was already ended elsewhere.
    if (!m_insertMode)
    {
        return;
    }

    mu::notation::INotationNoteInputPtr ni = noteInput();
    if (ni && ni->isNoteInputMode())
    {
        ni->endNoteInput();
    }

    return;
}

void CorrectionKeypadModel::setInsertMode(bool on)
{
    mu::notation::INotationNoteInputPtr ni = noteInput();
    if (!ni)
    {
        return;
    }

    if (on)
    {
        //! ENTER via startNoteInput(TIMEWISE) -- NOT the toggle-insert-mode command (which only flips the method of an
        //! already-running note input). If note input is somehow already running in another method, switch it to TIMEWISE.
        if (!ni->isNoteInputMode())
        {
            ni->startNoteInput(mu::notation::NoteInputMethod::TIMEWISE);
        }
        else if (!ni->usingNoteInputMethod(mu::notation::NoteInputMethod::TIMEWISE))
        {
            ni->setNoteInputMethod(mu::notation::NoteInputMethod::TIMEWISE);
        }

        //! GUARD: startNoteInput falls back to BY_NOTE_NAME when TIMEWISE is unavailable (e.g. a TAB staff). If we entered
        //! note input but did NOT land in TIMEWISE, back out entirely rather than strand the pad in a non-insert note-entry.
        if (ni->isNoteInputMode() && !ni->usingNoteInputMethod(mu::notation::NoteInputMethod::TIMEWISE))
        {
            ni->endNoteInput();
        }

        //! Reprise (0.34.0): startNoteInput resets the engine rest flag to false, so RE-APPLY the keypad's armed pen rest-mode
        //! now that we have landed in TIMEWISE note input. (Duration + dots are kept by startNoteInput across sessions, so only
        //! the rest arm needs re-applying.) Pushes the pen's rest state to the live input state the ghost + a staff-click read.
        if (ni->isNoteInputMode() && ni->usingNoteInputMethod(mu::notation::NoteInputMethod::TIMEWISE) && m_penIsRest)
        {
            ni->setRestMode(true);
        }
    }
    else
    {
        //! LEAK GUARD (exit path 1): toggle back to Modify -> leave note input.
        if (ni->isNoteInputMode())
        {
            ni->endNoteInput();
        }
    }

    //! Mirror the resulting live state into insertMode (and the rest of the pad). noteInputStateChanged would also drive this,
    //! but refreshing now keeps the toggle visually in lockstep with the click.
    refresh();

    return;
}

void CorrectionKeypadModel::togglePenRest()
{
    //! Arm/disarm the pen's rest-mode (Insert mode). Flip the LIVE note-input rest flag via setRestMode so muse's native ghost
    //! shows a rest (vs a pitched note) and a staff-click putNote drops a rest. Persist the arm in m_penIsRest so it survives a
    //! re-entry of Insert (setInsertMode re-applies it after startNoteInput, which resets the engine flag). A no-op unless in
    //! note-input mode. Re-check live as defense in depth so a stray/queued call can never flip rest-mode outside note input.
    mu::notation::INotationNoteInputPtr ni = noteInput();
    if (!ni || !ni->isNoteInputMode())
    {
        return;
    }

    const bool newRest = !ni->state().rest();
    ni->setRestMode(newRest);
    m_penIsRest = newRest;

    refresh();

    return;
}

void CorrectionKeypadModel::placeAtInputCursorForTest(bool insert)
{
    //! TEST-ONLY placement driver (see header). Place the armed pen at the live input cursor via the EXACT native path -- the
    //! same putNote a ScoreView staff-click fires -- so a headless --test harness can exercise + observe placement (a --test
    //! window cannot receive a synthetic ScoreView click). The input cursor rect center is a valid canvas position that
    //! getPosition resolves back to the current input segment; insert=true takes the insert-and-shift (timewise) branch.
    mu::notation::INotationNoteInputPtr ni = noteInput();
    if (!ni || !ni->isNoteInputMode())
    {
        return;
    }

    const muse::RectF rect = ni->cursorRect();
    if (!rect.isValid() || rect.isEmpty())
    {
        return;
    }

    ni->putNote(rect.center(), /*replace*/ false, insert);

    return;
}

void CorrectionKeypadModel::clearSelectionForTest()
{
    //! TEST-ONLY deselect driver (see header). Clears the live notation selection so the selectionChanged leak guard can be
    //! exercised headlessly. The QML forwarder gates the exposure on REPRISE_TEST_MODE.
    const mu::notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (notation && notation->interaction())
    {
        notation->interaction()->clearSelection();
    }

    return;
}

void CorrectionKeypadModel::refresh()
{
    auto c = commandsController();

    const bool canEdit = c ? c->isNoteOrRestSelected() : false;
    const bool hasSel = c ? c->hasSelection() : false;
    const bool niMode = c ? c->isNoteInputMode() : false;
    //! Reprise (0.33.0): Insert mode == note input active in the TIMEWISE (grow-measure) method. Derived from the live state,
    //! so an external start/stop/method-switch of note input keeps the Modify/Insert toggle in sync (never desynced).
    const bool insertMode = niMode && c && (c->noteInputMethod() == mu::notation::NoteInputMethod::TIMEWISE);
    const int dur = c ? durationCode(c->currentDurationType()) : 0;
    const int dots = c ? c->currentDotCount() : 0;
    const bool isRest = c ? c->currentIsRest() : false;
    const int acc = c ? accidentalCode(c->currentAccidentalType()) : 0;
    const int voice = c ? (static_cast<int>(c->currentVoice()) + 1) : 0;
    const bool tuplet = c ? c->tupletPending() : false;
    //! Reprise (0.32.0): recompute the "Remove beats" safe-to-apply gate from the live selection (same cadence as the rest).
    const bool canRemoveBeats = selectionIsContainedForRemoval();

    //! Reprise (0.34.1): the rest-button HIGHLIGHT now reads the authoritative engine rest (m_currentIsRest, below), so the
    //! stale binding is already fixed here -- do NOT also sync m_penIsRest from the engine in refresh(). Such a sync clobbers
    //! the persistence arm during the endNoteInput teardown (where a refresh can still see note input active while the engine
    //! rest has just reset to false), which would skip the setInsertMode re-apply and leave the pen UN-armed on re-entry.
    //! m_penIsRest stays the keypad-owned arm, written only by togglePenRest, and setInsertMode re-applies it after re-entry.

    if (canEdit == m_canEdit && hasSel == m_hasSelection && niMode == m_noteInputMode
        && insertMode == m_insertMode
        && dur == m_currentDuration && dots == m_currentDotCount && isRest == m_currentIsRest
        && acc == m_currentAccidental && voice == m_currentVoice && tuplet == m_tupletActive
        && canRemoveBeats == m_canRemoveBeats)
    {
        return;
    }

    m_canEdit = canEdit;
    m_hasSelection = hasSel;
    m_noteInputMode = niMode;
    m_insertMode = insertMode;
    m_currentDuration = dur;
    m_currentDotCount = dots;
    m_currentIsRest = isRest;
    m_currentAccidental = acc;
    m_currentVoice = voice;
    m_tupletActive = tuplet;
    m_canRemoveBeats = canRemoveBeats;

    emit stateChanged();

    return;
}

int CorrectionKeypadModel::durationCode(mu::engraving::DurationType type)
{
    switch (type)
    {
    case mu::engraving::DurationType::V_WHOLE:   return 1;
    case mu::engraving::DurationType::V_HALF:    return 2;
    case mu::engraving::DurationType::V_QUARTER: return 4;
    case mu::engraving::DurationType::V_EIGHTH:  return 8;
    case mu::engraving::DurationType::V_16TH:    return 16;
    case mu::engraving::DurationType::V_32ND:    return 32;
    case mu::engraving::DurationType::V_64TH:    return 64;
    default:                                     return 0;
    }
}

int CorrectionKeypadModel::accidentalCode(mu::engraving::AccidentalType type)
{
    switch (type)
    {
    case mu::engraving::AccidentalType::FLAT:    return 1;
    case mu::engraving::AccidentalType::NATURAL: return 2;
    case mu::engraving::AccidentalType::SHARP:   return 3;
    case mu::engraving::AccidentalType::FLAT2:   return 4;
    case mu::engraving::AccidentalType::SHARP2:  return 5;
    default:                                     return 0;
    }
}
