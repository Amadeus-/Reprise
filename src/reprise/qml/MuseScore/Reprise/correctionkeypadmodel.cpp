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

void CorrectionKeypadModel::refresh()
{
    auto c = commandsController();

    const bool canEdit = c ? c->isNoteOrRestSelected() : false;
    const bool hasSel = c ? c->hasSelection() : false;
    const bool niMode = c ? c->isNoteInputMode() : false;
    const int dur = c ? durationCode(c->currentDurationType()) : 0;
    const int dots = c ? c->currentDotCount() : 0;
    const bool isRest = c ? c->currentIsRest() : false;
    const int acc = c ? accidentalCode(c->currentAccidentalType()) : 0;
    const int voice = c ? (static_cast<int>(c->currentVoice()) + 1) : 0;
    const bool tuplet = c ? c->tupletPending() : false;
    //! Reprise (0.32.0): recompute the "Remove beats" safe-to-apply gate from the live selection (same cadence as the rest).
    const bool canRemoveBeats = selectionIsContainedForRemoval();

    if (canEdit == m_canEdit && hasSel == m_hasSelection && niMode == m_noteInputMode
        && dur == m_currentDuration && dots == m_currentDotCount && isRest == m_currentIsRest
        && acc == m_currentAccidental && voice == m_currentVoice && tuplet == m_tupletActive
        && canRemoveBeats == m_canRemoveBeats)
    {
        return;
    }

    m_canEdit = canEdit;
    m_hasSelection = hasSel;
    m_noteInputMode = niMode;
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
