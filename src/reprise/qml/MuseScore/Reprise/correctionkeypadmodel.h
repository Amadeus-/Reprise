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

#include <QObject>
#include <QString>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "rcommand/icommanddispatcher.h"
#include "notation/inotationcommandscontroller.h"
#include "project/iprojectsession.h"

namespace mu::reprise {
//! View-model behind the Reprise Sibelius-style correction keypad (0.31.0) -- a right-column proofing dock of clickable
//! duration / dot / rest / tie / accidental / tuplet / voice buttons that CORRECT the current score selection against the
//! original scan. It adds NO editing logic: every button dispatches an EXISTING muse note-entry command id (set-duration,
//! toggle-dots, toggle-rest, toggle-tie, toggle-accidental, add-tuplet, use-voice) through muse::rcommand::ICommandDispatcher
//! onto the live selection the bad-timing navigator (and the user's own clicks) produce -- the exact commands muse's own Note
//! Input toolbar fires, each one undoable step. It reads live state from mu::notation::INotationCommandsController so the pad
//! lights up the active duration / dot / rest / accidental / voice and, crucially, GATES every button on isNoteOrRestSelected()
//! so a click can never fall into muse's "nothing selected -> auto-start note-input" fallback (the one must-do mitigation).
//! APPLY-TO-SELECTION only: the keypad NEVER enters note-input mode and offers NO "auto-fix / re-bar" action (faithful-to-scan).
//! Follows the RepriseStatusBarExportModel ctor/init deferral idiom (iocCtxForQmlObject is lazy; a ContextInject touched in the
//! ctor trips the "QQmlContext is not set" assert), so all context-dependent wiring happens in init() from Component.onCompleted.
//! REPRISE DIVERGENCE (src\reprise).
class CorrectionKeypadModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    //! The MUST-DO GATE: true only when a note or rest is selected. Every editing button binds enabled to this, so an
    //! empty-selection click can never auto-start note-input mode (muse's setDuration/toggleRest/toggleDots/changeVoice
    //! all start note-input when selection()->isNone()).
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY stateChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY stateChanged)
    Q_PROPERTY(bool noteInputMode READ noteInputMode NOTIFY stateChanged)

    //! Reprise (0.32.0): true only when "Remove beats" is SAFE to apply to the current selection -- a note/rest is selected
    //! (canEdit) AND the selection is contained strictly inside a single measure (a single note/rest, or a partial within-
    //! measure range). It is FALSE for a whole-measure selection or a range that crosses a barline, because
    //! remove-selected-range (= Score::cmdTimeDelete) would then take the whole-measure deleteMeasures or end-barline
    //! joinMeasures branch and DELETE/MERGE a measure -- never what a per-note correction tool should do. The "Remove beats"
    //! button binds enabled to this, so the whole-measure/barline-crossing case is simply greyed out (the chosen guard).
    Q_PROPERTY(bool canRemoveBeats READ canRemoveBeats NOTIFY stateChanged)

    //! Live checked-state feeds. currentDuration is a small code (1=whole, 2=half, 4=quarter, 8=eighth, 16=16th, 32=32nd,
    //! 64=64th, else 0); currentAccidental is a code (1=flat, 2=natural, 3=sharp, 4=double-flat, 5=double-sharp, else 0);
    //! currentVoice is the 1-based voice number (1-4, 0 when none). The QML grid compares these to light the active button.
    Q_PROPERTY(int currentDuration READ currentDuration NOTIFY stateChanged)
    Q_PROPERTY(int currentDotCount READ currentDotCount NOTIFY stateChanged)
    Q_PROPERTY(bool currentIsRest READ currentIsRest NOTIFY stateChanged)
    Q_PROPERTY(int currentAccidental READ currentAccidental NOTIFY stateChanged)
    Q_PROPERTY(int currentVoice READ currentVoice NOTIFY stateChanged)
    Q_PROPERTY(bool tupletActive READ tupletActive NOTIFY stateChanged)

    QML_ELEMENT

    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<mu::notation::INotationCommandsController> commandsController = { this };
    //! Reprise (0.32.0): read the LIVE engraving selection (start/end measure + tick span) so the "Remove beats" guard can
    //! tell a safe partial-within-measure selection from a whole-measure / barline-crossing one. INotationCommandsController
    //! exposes isRangeSelection()/isMeasureSelected() but not the start/end measure bases, so the precise guard needs the
    //! score's Selection directly -- reached the same way the bad-timing navigator reaches it (project session -> notation).
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

public:
    explicit CorrectionKeypadModel(QObject* parent = nullptr);

    bool canEdit() const { return m_canEdit; }
    bool hasSelection() const { return m_hasSelection; }
    bool noteInputMode() const { return m_noteInputMode; }
    bool canRemoveBeats() const { return m_canRemoveBeats; }
    int currentDuration() const { return m_currentDuration; }
    int currentDotCount() const { return m_currentDotCount; }
    bool currentIsRest() const { return m_currentIsRest; }
    int currentAccidental() const { return m_currentAccidental; }
    int currentVoice() const { return m_currentVoice; }
    bool tupletActive() const { return m_tupletActive; }

    //! Wire up the IoC context + the INotationCommandsController subscriptions. Deferred to a QML Component.onCompleted call
    //! (NOT the ctor): iocCtxForQmlObject(this) is lazy and reads qmlContext(this), which QML attaches only AFTER this C++
    //! ctor returns -- touching a ContextInject any earlier trips the "QQmlContext is not set" assert.
    Q_INVOKABLE void init();

    //! Dispatch a bare muse command id (e.g. "command://notation/set-duration/quarter") onto the current selection. The alias
    //! command carries its parameter via redirect, so no params are needed here. A no-op when no dispatcher is resolved yet.
    Q_INVOKABLE void dispatch(const QString& commandId);

    //! Reprise (0.32.0): the "Remove beats" button. Removes the selected beats from the current (within-measure) selection
    //! via command://notation/remove-selected-range, shortening that measure. Re-checks the whole-measure / barline guard
    //! (selectionIsContainedForRemoval) LIVE as defense in depth and is a no-op if it would delete a whole measure or merge
    //! two bars, so even a stray/queued call stays safe. The QML button also gates its enabled on canRemoveBeats.
    Q_INVOKABLE void removeSelectedBeats();

signals:
    void stateChanged();

private:
    //! Recompute every live-state field from the controller and emit stateChanged once if any flipped. Driven by the
    //! controller's selectionChanged / stackChanged / noteInputStateChanged notifications (and once at init).
    void refresh();

    static int durationCode(mu::engraving::DurationType type);
    static int accidentalCode(mu::engraving::AccidentalType type);

    //! Reprise (0.32.0): true iff removing time from the current selection is CONTAINED (shortens only one measure): a
    //! note/rest is selected AND the selection is either a single note/rest or a partial range within a SINGLE measure
    //! (not the whole measure, not crossing a barline). Reads the live engraving Selection through the project session.
    //! Drives m_canRemoveBeats and the removeSelectedBeats() defense-in-depth re-check.
    bool selectionIsContainedForRemoval() const;

    bool m_inited = false;
    bool m_canEdit = false;
    bool m_hasSelection = false;
    bool m_noteInputMode = false;
    bool m_canRemoveBeats = false;
    int m_currentDuration = 0;
    int m_currentDotCount = 0;
    bool m_currentIsRest = false;
    int m_currentAccidental = 0;
    int m_currentVoice = 0;
    bool m_tupletActive = false;
};
}
