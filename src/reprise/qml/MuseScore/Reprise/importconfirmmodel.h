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
#include <QAbstractItemModel>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "global/iglobalconfiguration.h"
#include "interactive/iinteractive.h"

#include "project/iprojectsession.h"
#include "project/irecentfilescontroller.h"
#include "project/iprojectconfiguration.h"

#include "notation/iselectinstrumentscenario.h"

#include "internal/iimportprogresstracker.h"
#include "internal/iproofingviewcontrol.h"
#include "internal/iproofingmapservice.h"
#include "internal/irepriseconfiguration.h"

#include "partinstrumentlistmodel.h"

namespace mu::reprise {
//! View-model behind the Reprise 0.19.0 "Confirm the basics" post-import dialog (ImportConfirmDialog.qml) -- shown after
//! EVERY successful OMR import, replacing the old clean-import auto-close and the "Import finished" notice. load() reads the
//! detected score basics straight off the just-opened, now-current score; the user then confirms or CORRECTS them in the dialog.
//!
//! INCREMENT 3 SCOPE: the metadata/time/key/tempo/pickup properties are now fully TWO-WAY (MEMBER-backed, so a QML edit writes
//! straight back into the model and emits the NOTIFY) -- the model holds the user's EDITED values. There is still NO score-apply:
//! applyAndContinue()/cancel() only release the modal guard + close. Writing the edited values back to the score (metaTags + the
//! VBox frame + a time-sig re-bar + the key/tempo/pickup) lands in increment 4. Lazy-IoC idiom per BadTimingNavigatorModel:
//! iocCtxForQmlObject is lazy (reads qmlContext(this), attached only AFTER the ctor), so nothing context-dependent runs in the
//! ctor -- it is all deferred to load(), called from Component.onCompleted.
class ImportConfirmModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    //! true once a score is open to read from (distinguishes "nothing loaded" from a loaded-but-blank field). Read-only to QML.
    Q_PROPERTY(bool hasScore MEMBER m_hasScore NOTIFY loaded)

    //! Conditional top-banner data, read from the import snapshot (NOT the score): the newline-joined per-page "Page N: <reason>"
    //! report the preceding reportPartialImport recorded. Empty == a clean import (the banner is hidden). Read-only to QML.
    Q_PROPERTY(QString skippedReport MEMBER m_skippedReport NOTIFY loaded)

    //! 0.19.4: the three import edge-case flags, read from the SAME import snapshot as skippedReport (NOT the score). Each
    //! re-surfaces a notice that the old "Import finished" window used to show before the Confirm dialog replaced it: a
    //! multi-movement split warning, a "notes only -- couldn't read the text" note, and a generic-instrument best-guess nudge.
    //! Each drives a conditional banner shown ONLY when set; auto-cleared by the next import's fresh snapshot. Read-only to QML.
    Q_PROPERTY(bool multiMovement MEMBER m_multiMovement NOTIFY loaded)
    Q_PROPERTY(bool textDropped MEMBER m_textDropped NOTIFY loaded)
    Q_PROPERTY(bool genericParts MEMBER m_genericParts NOTIFY loaded)

    //! 0.27.0 OVER-SPLIT SUSPICION: true when the just-imported score has at least one rest-only (empty) part AND >=2 parts --
    //! the signature of Audiveris reading more parts than the original has (music split across staves). Drives the Instrument
    //! Names tab's over-split banner (gated to that tab in QML), which points the user at the per-row Remove control. Computed
    //! once in load() off the per-part content flags. Read-only to QML.
    Q_PROPERTY(bool overSplitSuspected MEMBER m_overSplitSuspected NOTIFY loaded)

    //! Editable basics -- each MEMBER-backed + two-way: the dialog binds its control's value to the property and writes the
    //! edited value straight back (the model is the single source of truth for what the user confirmed). COMMON tab:
    Q_PROPERTY(QString title MEMBER m_title NOTIFY titleChanged)
    Q_PROPERTY(QString composer MEMBER m_composer NOTIFY composerChanged)
    //! Initial time signature as "N/D" (the detected meter, pre-set in the picker; the user may pick a different one).
    Q_PROPERTY(QString timeSignature MEMBER m_timeSignature NOTIFY timeSignatureChanged)
    //! Initial key signature as the SIGNED accidental count (-7..+7); 0 = C major / A minor. The Key enum value IS this count,
    //! so the slider maps 1:1. The human label ("3 flats (E-flat major)") is derived in the QML from this value.
    Q_PROPERTY(int keyAccidentals MEMBER m_keyAccidentals NOTIFY keyAccidentalsChanged)
    //! Initial tempo WORD ("Allegro", "Moderato", ...) -- just the word now; the metronome is separate (tempoBpm/tempoNoteIndex).
    //! Empty when none.
    Q_PROPERTY(QString tempo MEMBER m_tempo NOTIFY tempoChanged)
    //! Metronome: beats-per-minute (0 == no metronome) and the note-value index (0=quarter,1=dotted quarter,2=eighth,
    //! 3=dotted eighth,4=half,5=dotted half; MUST stay in sync with the QML noteOptions list + the C++ metSym/dotted maps in
    //! importconfirmmodel.cpp). A metronome is applied only when tempoBpm > 0.
    Q_PROPERTY(int tempoBpm MEMBER m_tempoBpm NOTIFY tempoBpmChanged)
    Q_PROPERTY(int tempoNoteIndex MEMBER m_tempoNoteIndex NOTIFY tempoNoteIndexChanged)
    //! true when the first measure is a pickup/anacrusis. The dialog's checkbox reveals the beats field below when checked.
    Q_PROPERTY(bool pickup MEMBER m_pickup NOTIFY pickupChanged)
    //! The pickup length as a "N/D" Fraction string (defaulted from the detected anacrusis length, else "1/4"). Only meaningful
    //! when pickup is true.
    Q_PROPERTY(QString pickupBeats MEMBER m_pickupBeats NOTIFY pickupBeatsChanged)

    //! UNCOMMON tab. subtitle is read from the title VBox frame (Fork A: subtitle is frame-only, never a metaTag); the rest are
    //! standard metaTags the MusicXML importer fills from the scan's credits.
    Q_PROPERTY(QString subtitle MEMBER m_subtitle NOTIFY subtitleChanged)
    Q_PROPERTY(QString arranger MEMBER m_arranger NOTIFY arrangerChanged)
    Q_PROPERTY(QString lyricist MEMBER m_lyricist NOTIFY lyricistChanged)

    //! RARE tab.
    Q_PROPERTY(QString translator MEMBER m_translator NOTIFY translatorChanged)
    Q_PROPERTY(QString copyright MEMBER m_copyright NOTIFY copyrightChanged)

    //! The active tab index (0 = Basic Settings, 1 = Uncommon Settings, 2 = Instrument Names). The QML dialog mirrors its
    //! own display tab two-way with this property, so the dev reprise.confirm-set-field tool can SWITCH tabs on a LIVE dialog
    //! (and confirm-get-state can read the current tab) without a synthetic click -- the capture-confirm-dialog tool still
    //! opens at a chosen tab via the dialog's initialTab UriQuery param, which seeds this.
    Q_PROPERTY(int currentTab MEMBER m_currentTab NOTIFY currentTabChanged)

    //! S1 (instrument selection): the per-part instrument list model, populated in load() from the just-imported score and
    //! exposed to the dialog's "Instrument Names" tab (a Repeater binds to it). Owned by this model (created in the ctor,
    //! parented to this), so QML never instantiates it and it needs no IoC injects of its own -- this model drives it with the
    //! context-scoped injects below. CONSTANT: the model OBJECT never changes (only its rows do, via its own signals).
    Q_PROPERTY(QAbstractItemModel * instrumentRows READ instrumentRows CONSTANT)

    QML_ELEMENT

    //! Context-scoped (per-project) handle to the current notation, resolved lazily (see the class note). Same inject the
    //! navigator model uses to reach the live score.
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

    //! 0.19.0: after Save and Continue re-saves the .repr with the edited metadata, re-prepend it so the Scans-home recent card
    //! re-reads the embedded score.mscz and shows the EDITED Title/Composer (not Audiveris's originals). Context-scoped like the
    //! import model's inject.
    muse::ContextInject<mu::project::IRecentFilesController> recentFilesController = { this };

    //! Reprise 0.35.0: resolves the user's Scores folder (userProjectsPath) so "Save and Continue" can silently target it
    //! for a freshly-imported project's FIRST .repr write (import no longer auto-persists). GlobalInject, matching the import
    //! progress model's inject.
    muse::GlobalInject<mu::project::IProjectConfiguration> projectConfiguration;

    //! Reprise 0.35.1 RE-IMPORT COLLISION PROMPT: the interactive surface saveConfirmedProject() uses to OPEN the reusable
    //! branded confirm dialog (RepriseConfirmDialogModel::open) for the three-way "a saved score with this name already exists"
    //! prompt (Save as new copy / Replace / Cancel) when a fresh import's canonical target already exists. Context-scoped, the
    //! same inject ImportPdfController uses. Under --test the target is redirected to a temp sandbox, so the prompt fires there
    //! too (headless-testable via the reprise.confirm-dialog-* MCP tools) rather than being skipped.
    muse::ContextInject<muse::IInteractive> interactive = { this };

    //! S1 (instrument selection): the context-scoped instrument-picker scenario. Wired here so the picker can be invoked
    //! from THIS dialog's model context (the same inject PartTreeItem uses) by chooseInstrument(). Resolved lazily (context
    //! attached after the ctor, like the others).
    muse::ContextInject<mu::notation::ISelectInstrumentsScenario> selectInstrumentsScenario = { this };

    //! App-lifetime import snapshot (the skipped-pages report + provenance flags recorded on the just-finished import). Read in
    //! load() for the conditional banner; also carries the 0.19.0 modal guard (setConfirmActive), released here on dismiss.
    muse::GlobalInject<mu::reprise::IImportProgressTracker> importProgressTracker;

    //! App-lifetime bridge to the LIVE view-models. This transient dialog self-registers its model here on load() and
    //! unregisters in its dtor, so the dev reprise.confirm-set-field / confirm-get-state / dismiss-dialog handlers can reach
    //! it with no concrete-type coupling (the same idiom the proofing-debug tools use). GlobalInject (not context-scoped).
    muse::GlobalInject<mu::reprise::IProofingViewControl> proofingViewControl;

    //! 0.21.6 SECTION GROUPING (READ-ONLY use): the latest import's scan<->score coordinate map. Read in load() ONLY to map
    //! each part's notated MEASURE span to a SOURCE-PAGE span, so the Instrument Names tab can group parts by the page they
    //! appear on. Never written here (the import flow owns it); when no valid map is held, load() falls back to measure spans.
    muse::GlobalInject<mu::reprise::IProofingMapService> proofingMapService;

    //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY: resolves <userAppDataPath> so the per-template remembered staff/short names
    //! can be read (seed in load()/chooseInstrument) and written (record in applyAndContinue()) at
    //! <userAppDataPath>/instrument-name-prefs.json -- the same app-data dir the feedback offline queue uses.
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;

    //! 0.22.6 CONFIRM-DIALOG POSITION MEMORY: the Reprise-private settings surface that remembers the "Confirm import details"
    //! window's last on-screen top-left. The QML dialog saves its position here when the user drags it (and on close) and reads
    //! it back on open to reopen in the same spot. GlobalInject -- the same settings store the Preferences page + import flow use.
    muse::GlobalInject<mu::reprise::IRepriseConfiguration> repriseConfiguration;

public:
    explicit ImportConfirmModel(QObject* parent = nullptr);
    ~ImportConfirmModel() override;

    //! Called from the dialog's Component.onCompleted: resolve the IoC context (safe here, not in the ctor), read the current
    //! score's detected basics into the properties, and emit the per-field NOTIFYs + loaded(). Safe with no score (leaves fields
    //! at their defaults).
    Q_INVOKABLE void load();

    //! Save and Continue: applies the user-confirmed edits to the already-open score (undo-wrapped applyEditsToScore -- metaTags +
    //! the VBox title-frame Text, a time-sig re-bar, key sig, tempo, pickup; only CHANGED fields), records the detected-vs-confirmed
    //! provenance on the project, re-saves the .repr (so importconfirm.json is embedded), re-prepends the Scans-home recent card,
    //! and releases the modal single-import guard. The QML then closes the dialog. (Increments 4+5 landed; this is no longer a stub.)
    Q_INVOKABLE void applyAndContinue();

    //! Dismiss without applying. Releases the modal guard; the QML closes the window.
    Q_INVOKABLE void cancel();

    //! S1 instrument-list accessor for the instrumentRows property.
    QAbstractItemModel* instrumentRows() const;

    //! S1 (instrument selection): open muse's instrument picker for the part at `row` of the instrument list. Builds the
    //! InstrumentKey for that part and invokes the context-scoped ISelectInstrumentsScenario::selectInstrument (the proven K1
    //! path), then on resolve records the picked template on the row (guessState = UserPicked) so the live display updates and
    //! applyAndContinue() will assign it. Async: a cancel leaves the row unchanged. A no-op if the row/score/scenario is absent.
    Q_INVOKABLE void chooseInstrument(int row);

    //! 0.22.6 CONFIRM-DIALOG POSITION MEMORY. The dialog's QML calls these to persist / restore its own on-screen position so a
    //! future import reopens the window where the user last dragged it. hasSavedConfirmPosition() is false on the first-ever run
    //! (nothing stored) -> the QML leaves the window centred. savedConfirmX/Y() return the remembered top-left (meaningful only
    //! when hasSavedConfirmPosition() is true); saveConfirmPosition() records the current top-left (called on drag-release and on
    //! close). The QML owns the screen-bounds clamp on restore; this layer just reads/writes the ints.
    Q_INVOKABLE bool hasSavedConfirmPosition() const;
    Q_INVOKABLE int savedConfirmX() const;
    Q_INVOKABLE int savedConfirmY() const;
    Q_INVOKABLE void saveConfirmPosition(int x, int y);

    //! 0.22.6: emit a DIAG that the remembered position was read back and applied to the window on open (the QML owns the
    //! screen-bounds clamp, so it passes the FINAL applied x/y here). Pairs with saveConfirmPosition's save-side DIAG so the
    //! whole write-then-read-then-apply cycle is visible in the reprise log without a real-GUI capture.
    Q_INVOKABLE void logConfirmRestored(int x, int y);

signals:
    //! Fired once load() has filled every field, so the read-only (hasScore/skippedReport) bindings refresh together.
    void loaded();

    //! Per-field change notifications (also fired by load()); drive the two-way bindings.
    void titleChanged();
    void composerChanged();
    void timeSignatureChanged();
    void keyAccidentalsChanged();
    void tempoChanged();
    void tempoBpmChanged();
    void tempoNoteIndexChanged();
    void pickupChanged();
    void pickupBeatsChanged();
    void subtitleChanged();
    void arrangerChanged();
    void lyricistChanged();
    void translatorChanged();
    void copyrightChanged();
    void currentTabChanged();

private:
    //! Apply the user-confirmed edits to the already-open score via the undo stack (increment 4). Called by applyAndContinue()
    //! when at least one field changed from its as-loaded value. Applies ONLY changed fields (no spurious undo for untouched
    //! ones): metaTags + the title-frame Text (Fork A), tempo (Fork C), key sig, pickup, and a native-scoped time-sig re-bar
    //! (Fork B). Returns true if anything was applied (so the caller re-saves the .repr).
    bool applyEditsToScore();

    //! Reprise 0.35.0 IMPORT SAVE-ON-CONFIRM: perform the FIRST on-disk write of a freshly-imported score, here at "Save and
    //! Continue" (import no longer auto-persists at recognition -- see ImportProgressModel::recordReprBundleInfo). A newly-
    //! imported project (isNewlyCreated) has no .repr path yet: silently SAVE-AS to the user's Scores folder (userProjectsPath),
    //! named from the source scan's base name, with the same (N)-increment de-dupe the old auto-save used so a repeated import
    //! of the same scan never clobbers an existing bundle. An already-saved project (a .repr reopened via Edit-import-details,
    //! or one the tester explicitly save-as'd via MCP) just re-saves in place. After a successful save the real .repr is
    //! prepended to the recent list and the throwaway import temp dropped. REPRISE_TEST_MODE: the IMPLICIT Scores-folder target
    //! is SKIPPED (automated tester imports must never litter the user's Scores dir) -- but an explicit path already on the
    //! project (a tester save-as) still saves normally. Best-effort: a failure leaves the score open + unsaved.
    //!
    //! Reprise 0.35.1 RE-IMPORT COLLISION PROMPT: once the target folder is resolved (redirected to a temp sandbox under --test),
    //! if the CANONICAL name <dir>/<base>.repr is FREE the save is silent exactly as above (no dialog -- a first import of any
    //! scan never prompts). If it ALREADY EXISTS, the REUSABLE branded three-way dialog (RepriseConfirmDialogModel::open) branches
    //! on the button chosen: "Save as new copy" (the safe, accented default -- runs the (N)-increment de-dupe -> <base> (N).repr),
    //! "Replace" (destructive, non-default -- overwrites <base>.repr in place), or "Cancel" (writes NOTHING; the imported score
    //! stays open as an unsaved working score). Each button's action is an std::function captured BY VALUE and handed to the
    //! independent confirm-dialog window via the app-lifetime IProofingViewControl, so it runs correctly even though THIS model is
    //! destroyed the instant applyAndContinue() returns and the QML does root.hide() -- the lifetime fix that the old
    //! interactive()->question() prompt lacked (its orphaned promise never presented). A defensive no-dialog-surface fallback
    //! always picks the SAFE (N) copy, never Replace.
    void saveConfirmedProject();

    //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY. The absolute path of the global prefs file (<userAppDataPath>/
    //! instrument-name-prefs.json). Empty when IGlobalConfiguration is unresolvable (then the seed/record are safe no-ops).
    QString instrumentNamePrefsPath() const;

    //! 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY (RECORD). Called from applyAndContinue() after the score edits land: for each
    //! row that resolves to a CONCRETE instrument template AND whose staff/short field the user DELIBERATELY edited
    //! (nameEdited || shortEdited), remember that template's number-stripped long + short STEM (last-write-wins). Generic /
    //! placeholder templates and purely auto-derived rows are skipped. A no-op when the prefs path is unresolvable.
    void recordNamePrefs();

    //! 0.21.7 NON-BLOCKING CONFIRM read-only guard: lock / unlock the current notation's undo stack while the dialog is open.
    //! The dialog is now modeless (the user can scroll/zoom/pan the score behind it to inspect the import), so the score must be
    //! held read-only so an inspect gesture can never edit the music before Save. A LOCKED undo stack makes NotationUndoStack::
    //! prepareChanges a no-op, so every undoable edit (note input, delete, paste, edit-drag) is suppressed while navigation
    //! (scroll/zoom/select-for-view -- none of which touch the undo stack) still works. Locked in load() when a score is open;
    //! UNLOCKED in applyAndContinue() BEFORE applyEditsToScore writes the confirmed edits, in cancel(), and in the dtor
    //! (catch-all for the header-X / Escape close that calls neither). m_scoreEditLocked tracks whether WE locked it, so unlock
    //! never clears a lock we did not set. Pure reprise-side (calls the public INotationUndoStack API; no muse edit).
    void setScoreEditLocked(bool locked);

    //! S1 (instrument selection): the per-part instrument list model, owned by this model (created in the ctor, parented to
    //! this). Populated in load(); read in applyEditsToScore() to assign the changed parts through the compensation engine.
    PartInstrumentListModel* m_instruments = nullptr;

    bool m_hasScore = false;

    //! 0.21.7: true while WE hold the notation undo stack locked for the modeless read-only guard (see setScoreEditLocked).
    bool m_scoreEditLocked = false;

    QString m_title;
    QString m_composer;
    QString m_timeSignature;
    int m_keyAccidentals = 0;
    QString m_tempo;
    int m_tempoBpm = 0;
    int m_tempoNoteIndex = 0;
    bool m_pickup = false;
    QString m_pickupBeats = "1/4";
    QString m_subtitle;
    QString m_arranger;
    QString m_lyricist;
    QString m_translator;
    QString m_copyright;
    QString m_skippedReport;

    //! The active tab index, mirrored two-way with the QML dialog's display tab (see the currentTab Q_PROPERTY). Seeded from
    //! the dialog's initialTab on open; driven live by reprise.confirm-set-field.
    int m_currentTab = 0;

    //! 0.19.4 import edge-case flags (read from the import snapshot in load(), not the score).
    bool m_multiMovement = false;
    bool m_textDropped = false;
    bool m_genericParts = false;

    //! 0.27.0: the over-split suspicion flag (>=1 empty part AND >=2 parts), computed in load() -- see the Q_PROPERTY above.
    bool m_overSplitSuspected = false;

    //! The as-LOADED (detected) values, snapshotted at the end of load(). applyEditsToScore() compares the live property
    //! values against these to apply only the fields the user actually changed.
    QString m_origTitle;
    QString m_origComposer;
    QString m_origTimeSignature;
    int m_origKeyAccidentals = 0;
    QString m_origTempo;
    int m_origTempoBpm = 0;
    int m_origTempoNoteIndex = 0;
    bool m_origPickup = false;
    QString m_origPickupBeats = "1/4";
    QString m_origSubtitle;
    QString m_origArranger;
    QString m_origLyricist;
    QString m_origTranslator;
    QString m_origCopyright;
};
}
