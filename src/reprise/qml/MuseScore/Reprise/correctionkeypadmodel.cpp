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
#include "engraving/dom/accidental.h"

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

    if (canEdit == m_canEdit && hasSel == m_hasSelection && niMode == m_noteInputMode
        && dur == m_currentDuration && dots == m_currentDotCount && isRest == m_currentIsRest
        && acc == m_currentAccidental && voice == m_currentVoice && tuplet == m_tupletActive)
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
