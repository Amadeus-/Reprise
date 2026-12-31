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

#include <memory>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"
#include "ui/imainwindow.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/commandable.h"
#include "global/types/ret.h"
#include "global/iglobalconfiguration.h"
#include "global/io/ifilesystem.h"
#include "global/io/path.h"

#include "appshell/internal/isessionsmanager.h"
#include "project/iprojectsession.h"
#include "project/iprojectconfiguration.h"

#include "irepriseconfiguration.h"
#include "ilanguagepackservice.h"
#include "iimportprogresstracker.h"
#include "iproofingmapservice.h"
#include "iproofingviewcontrol.h"
#include "audiverisrunner.h"

#include "reprise/reprisecommands.h"

class QQuickWindow;

namespace mu::reprise {
//! Orchestrates Reprise's "Import PDF" flow: pick a PDF -> intake dialog (pages + resolution) -> show the async
//! recognition progress popup. The popup's view-model (ImportProgressModel) owns the Audiveris run and the import;
//! this controller only drives the picker + intake dialog and launches the popup.
class ImportPdfController : public muse::Contextable, public muse::async::Asyncable, public muse::rcommand::Commandable
{
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<muse::io::IFileSystem> fileSystem;
    muse::GlobalInject<mu::reprise::IRepriseConfiguration> repriseConfiguration;
    muse::GlobalInject<mu::reprise::ILanguagePackService> languagePackService;
    muse::GlobalInject<mu::reprise::IImportProgressTracker> importProgressTracker;
    muse::GlobalInject<mu::reprise::IProofingMapService> proofingMapService;
    muse::GlobalInject<mu::reprise::IProofingViewControl> proofingViewControl;
    muse::GlobalInject<mu::project::IProjectConfiguration> projectConfiguration;
    muse::ContextInject<mu::appshell::ISessionsManager> sessionsManager = { this };
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

public:
    explicit ImportPdfController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void init();

private:
    //! Classic interactive flow (no "path" arg) OR headless flow (a "path" arg skips the picker + options dialog).
    muse::Ret importPdf(const muse::rcommand::Params& params);

    //! 0.19.9 Tools-menu action: re-open the "Confirm import details" dialog on the already-open Reprise scan. Opens the SAME
    //! confirm URI the auto-post-import flow uses (the dialog self-seeds from the current score). Guarded: a benign no-op unless
    //! the current project is a .repr scan (belt-and-suspenders beside the command's enable rule). No import snapshot is involved
    //! -- on a re-open the modal import guard (confirmActive) is already clear and dismiss leaves it clear.
    muse::Ret editImportDetails();

    //! Launch the recognition progress popup for pdfPath with the given page range + resolution + recognition options
    //! (the popup's view-model owns the Audiveris run + import). Also seeds the progress tracker so a poll sees it
    //! immediately. The options ride the progress UriQuery into the popup, which hands them to AudiverisRunner::start().
    void launchImport(const muse::io::path_t& pdfPath, const std::string& pages, int dpi, const RecognitionOptions& options);

    //! The OCR languages installed in Reprise's shipped tessdata, serialized as a JSON array of {code, name} objects
    //! for the intake dialog's language dropdown (QML cannot enumerate files; the enumeration is done in C++ via
    //! AudiverisRunner::installedOcrLanguages(), which excludes 'osd'). Always includes at least English so the
    //! dropdown is never empty even if the tessdata folder cannot be read.
    std::string buildLanguagesJson() const;

    //! Pre-flight the pixel size of an IMAGE input (PDFs are skipped -- Audiveris rasterises them at a chosen DPI, so
    //! there is no fixed pixel count to check). Mirrors Audiveris' SheetStub maxPixelCount cap (default 20,000,000):
    //! a multi-frame TIFF is multiple sheets, so every frame is checked and the largest decides. Returns an error Ret
    //! (with a clear message) when a sheet exceeds the cap, so BOTH the interactive dialog and the headless/MCP caller
    //! can block the run up front instead of letting Audiveris abort mid-run with a raw non-zero exit code.
    muse::Ret preflightImageSize(const muse::io::path_t& path) const;

    //! Pre-flight a PDF input for read-blocking encryption (image inputs are skipped -- they carry no security handler).
    //! A password-protected / encrypted PDF is detected UP FRONT via QPdfDocument::load() (see detectPdfEncryption) and
    //! rejected with a clear, plain-English Ret message, so neither the interactive user nor a headless/MCP caller is
    //! ever handed the cryptic Audiveris recognition failure a later rasterization attempt would produce. Returns an OK
    //! Ret for a non-PDF, a readable PDF, or any non-encryption load failure (those fall through to normal handling).
    muse::Ret preflightPdfEncryption(const muse::io::path_t& path) const;

    //! Everything the intake dialog needs to decide what to show, computed ONCE in C++ so the decision is a single
    //! source of truth that is also logged (see inspectImage). pageCount is the reliable multi-frame count for an image
    //! (QImageReader::imageCount() under-reports some TIFFs) or the PDF page count (0 == unknown). width/height are the
    //! image's native pixel dimensions (0 for a PDF). showPageRange is the final decision: show the page-range field.
    struct ImageInfo
    {
        bool isImage = false;
        int pageCount = 1;
        bool pdfConfident = false;
        int width = 0;
        int height = 0;
        int embeddedDpi = 0;
        bool showPageRange = true;
    };

    //! Inspect the picked input and LOG the intake-dialog decision values, so a HEADLESS/MCP import makes the dialog's
    //! show/hide logic observable in the log without a GUI. For an image: reliable frame count + native resolution ->
    //! showPageRange = (frames > 1). For a PDF: in-house page count -> showPageRange = NOT (confidently a single page),
    //! so an uncertain count still shows the range and never silently drops pages. Called by BOTH the interactive and
    //! headless paths.
    ImageInfo inspectImage(const muse::io::path_t& path, bool isImage) const;

    //! Force-close the dialog opened for `query` and wait (bounded, pumping the GUI event loop) until it is FULLY settled:
    //! off the interactive stack AND -- when `known` is supplied -- its window object actually destroyed. This is the core
    //! of the second-call-crash fix. interactive()->close(query) does NOT hide a dialog opened with the fire-and-forget
    //! async interactive()->open() (the close request never reaches the window), so the dialog would linger on the stack;
    //! the NEXT open then races its teardown and trips Interactive::onClose's objectId.isValid() assert -> SIGSEGV.
    //! Closing the QQuickWindow directly fires Hide -> WindowView::onHidden -> closed -> Interactive::onClose
    //! synchronously, popping it off the stack. We then drain the deferred QML destroy() + queued onClosed callback so the
    //! next open starts from a clean state. Pass the grabbed window as `known` (precise), or nullptr to act on whatever is
    //! the top dialog for `query`. No-op (no delay) when nothing matching is open; bounded, so it can never hang.
    void forceCloseAndSettle(const muse::UriQuery& query, QQuickWindow* known) const;

    //! Success auto-close of the recognition progress popup. Driven by ImportProgressModel via the shared tracker's
    //! popupCloseRequested notification (observed in init()). Runs forceCloseAndSettle on the popup's own window --
    //! registered by the popup through the tracker -- so the fire-and-forget popup is torn down safely from HERE (an
    //! app-lifetime object that outlives it) instead of closing itself via a root.hide() that races the project-open's
    //! interactive-stack churn and double-delivers Interactive::onClose. Invoked on a fresh event-loop turn (Async::call)
    //! so the popup's own call stack has fully unwound before its window + view-model are destroyed.
    void closeProgressPopup();

    //! FIX 2: a recognition failed. Driven by the tracker's errorWindowRequested notification (observed in init(), on a
    //! fresh event-loop turn). Closes + settles the progress popup (reusing forceCloseAndSettle, like the success
    //! auto-close) and opens the dedicated "musescore://reprise/importpdf/error" window, populated from the snapshot's
    //! error message + details -- so the progress popup never doubles as the error view.
    void showRecognitionError();

    //! 0.19.0 "Confirm the basics" dialog. Driven by the tracker's confirmWindowRequested notification (observed in init(),
    //! on a fresh event-loop turn). Close-then-open discipline: DISMISS the progress popup
    //! (settled) first, then open the dedicated "musescore://reprise/importpdf/confirm" window. Shown AFTER the import opens +
    //! auto-saves, on EVERY successful import -- it replaces the clean-import auto-close and the old "Import finished" notice. The
    //! dialog's view-model reads the detected Title/Composer/time/key/tempo from the now-current score itself (no UriQuery
    //! payload needed here); the recorded partial facts live in the snapshot for the dialog's later tabs.
    void showImportConfirm();

    //! Read-only MCP/API queries backed by the shared progress tracker.
    muse::RetVal<GetImportProgressCommand::Output> getImportProgress() const;
    muse::RetVal<GetImportErrorsCommand::Output> getImportErrors() const;

    //! Read-only MCP/API query: the Two-Pane Proofing coordinate map captured at the last OMR import, backed by the
    //! shared IProofingMapService. Serializes the pages + measure rects to JSON arrays (the list-languages idiom).
    muse::RetVal<GetProofingMapCommand::Output> getProofingMap() const;

    //! OCR language-pack MCP/API helpers (list / add / remove), all delegating to the shared ILanguagePackService so
    //! they drive the EXACT install/remove/enumerate code path the Preferences pack-manager buttons use (DRY).
    muse::RetVal<ListLanguagesCommand::Output> listLanguages() const;
    muse::RetVal<AddLanguageCommand::Output> addLanguage(const AddLanguageCommand& cmd);
    muse::RetVal<RemoveLanguageCommand::Output> removeLanguage(const RemoveLanguageCommand& cmd);

    //! JSON array ([{code,name}]) of the currently-installed OCR packs, shared by the list/add/remove helpers.
    std::string installedPacksJson() const;

    //! Dev MCP/API tool: open the Import-Scan intake dialog (ImportPdfOptionsDialog) for a given file and grab it to a
    //! PNG, so the modal intake dialog -- unreachable headlessly via the normal import flow -- can be verified. Runs the
    //! SAME dialog-prep the interactive path uses (detectPdfResolution / inspectImage / preflightImageSize) to pass
    //! identical params, opens the dialog ASYNC (never openSync, so there is no blocking nested modal loop), spins the
    //! GUI event loop until the dialog window is exposed, QQuickWindow::grabWindow()s it, then closes the dialog. All on
    //! the Qt GUI thread (the same synchronous dispatch path as the other reprise queries). ok=false + error on failure.
    muse::RetVal<CaptureImportDialogCommand::Output> captureImportDialog(const CaptureImportDialogCommand& cmd);

    //! Dev MCP/API tool: open the Preferences dialog at the Reprise page and grab it to a PNG, so the Preferences
    //! language-pack UI can be verified headlessly. Opens "muse://preferences?currentPageId=reprise" ASYNC, spins the
    //! GUI event loop until the dialog is exposed, grabWindow()s it, then force-closes + settles it (same pattern as
    //! captureImportDialog). ok=false + error on failure.
    muse::RetVal<CapturePreferencesCommand::Output> capturePreferences(const CapturePreferencesCommand& cmd);

    //! Dev MCP/API tool (0.19.0): open the "Confirm the basics" post-import dialog at a chosen tab (initialTab UriQuery param)
    //! and grab it to a PNG, so each tab can be verified headlessly without a synthetic click on its tab strip. The dialog's
    //! view-model reads the CURRENT score + the import snapshot, so a score must be open (open the imported .repr first). Opens
    //! the confirm URI ASYNC, spins the GUI event loop until the window is exposed, grabWindow()s it, then force-closes +
    //! settles it -- the same pattern as capturePreferences. ok=false + error on failure.
    muse::RetVal<CaptureConfirmDialogCommand::Output> captureConfirmDialog(const CaptureConfirmDialogCommand& cmd);

    //! Dev MCP/API tool (0.25.0): open the File > Export dialog and grab it to a PNG, so the Reprise "Send to notation
    //! software" group inside that dialog (and the native file-format UI) can be verified headlessly. The dialog needs a
    //! score open (export requires one), so open a project first. Opens the export URI ASYNC, spins the GUI event loop
    //! until the window is exposed, grabWindow()s it, then force-closes + settles it -- the same pattern as
    //! capturePreferences. ok=false + error on failure.
    muse::RetVal<CaptureExportDialogCommand::Output> captureExportDialog(const CaptureExportDialogCommand& cmd);

    //! Dev MCP/API "drive" tool: navigate the app shell to a named screen in-process via interactive()->open(UriQuery),
    //! with no foreground activation and no synthetic input. Maps the "target" arg to a Home-page section URI (scans /
    //! plugins / learn / home) or the notation page URI, then opens it on the Qt GUI thread. ok=false + error on an
    //! unknown target.
    muse::RetVal<NavigateCommand::Output> navigate(const NavigateCommand& cmd);

    //! Dev MCP/API read-only diagnostic (0.19.5): report which of Reprise's four fork dialog URIs (options/progress/error/
    //! confirm) are open on the interactive stack + the topmost window's class/title/visibility, so a headless agent can SEE
    //! a modal (the post-import Confirm especially) before firing a second import-pdf / project-open that would spawn a
    //! detached window. Runs on the Qt GUI thread. Opens nothing.
    muse::RetVal<ListDialogsCommand::Output> listDialogs() const;

    //! Dev MCP/API "drive" tool for the Two-Pane Proofing follow band (Phase A3): select the measure at the given GLOBAL
    //! index (0-based, pickup = 0) in the current score -- which drives the live selectionChanged the band observes -- and
    //! report the proofing-map rect that index resolves to. Proves the notation current-measure index == the map's
    //! globalMeasureIndex. Runs on the Qt GUI thread (synchronous dispatch). ok=false + error on no score / out of range.
    muse::RetVal<ProofingDebugGotoCommand::Output> proofingDebugGoto(const ProofingDebugGotoCommand& cmd);

    //! Dev MCP/API "drive" tool for the Two-Pane Proofing FULL DETAIL VIEW magnifier (Phase B2): select ONE note by
    //! measure/staff/index -- which drives the live selectionChanged the floating magnifier observes -- and report the
    //! note's Phase B1 runtime key plus whether the proofing map holds a head box for it (and that box's geometry). Lets
    //! a headless agent verify the magnifier zooms + highlights the correct note, and check the note<->box match against
    //! reprise.get-proofing-map. Runs on the Qt GUI thread. ok=false + error on no score / out-of-range measure or index.
    muse::RetVal<ProofingDebugSelectNoteCommand::Output> proofingDebugSelectNote(const ProofingDebugSelectNoteCommand& cmd);

    //! Dev MCP/API "drive" tool for the Two-Pane Proofing panels: set the LIVE follow band's or floating magnifier's user
    //! zoom factor, so a headless agent can drive + screenshot each zoom state and regression-check it. Reaches the
    //! transient QML view-model through IProofingViewControl (each model self-registers on load) and drives its userZoom
    //! Q_PROPERTY via the Qt property system -- setUserZoom clamps to [0.5, 4.0] and the clamped value is read back. Runs
    //! on the Qt GUI thread. ok=false + error when the requested panel is not currently loaded, or panel is unknown.
    muse::RetVal<ProofingDebugSetZoomCommand::Output> proofingDebugSetZoom(const ProofingDebugSetZoomCommand& cmd);

    //! Dev MCP/API "drive" tool for the bad-timing navigator's one-click Fix: extend the measure at a global index to its
    //! time signature (adjustToLen, fills with rests) -- the exact path BadTimingNavigatorModel::regularize uses -- so a
    //! headless agent can exercise it without a synthetic QML click. SAFE-ONLY: regularizes a measure only when it is
    //! under-full (ticks < timesig); an over-full / exactly-nominal bar is refused (regularized=false, no mutation), so it
    //! can never truncate. Undo-safe. Runs on the Qt GUI thread. ok=false + error on no score / out-of-range index.
    muse::RetVal<ProofingDebugRegularizeCommand::Output> proofingDebugRegularize(const ProofingDebugRegularizeCommand& cmd);

    //! Dev MCP/API "drive" tool for the 0.18.0 two-line bad-timing navigator: collapse/expand (chevron) or ignore/restore one
    //! record by its 0-based list row, so a headless agent exercises those interactions + the .repr persistence without a
    //! synthetic QML click. Reaches the transient QML BadTimingNavigatorModel through IProofingViewControl (it self-registers
    //! on load) and drives its setCollapsed / setIgnored Q_INVOKABLEs by meta-call. Runs on the Qt GUI thread. ok=false +
    //! error when the navigator panel is not open, the action is unknown, or the row is out of range.
    muse::RetVal<ProofingDebugNavigatorCommand::Output> proofingDebugNavigator(const ProofingDebugNavigatorCommand& cmd);

    //! Dev MCP/API READ-ONLY tool (MCP-coverage gap #1): dump the per-measure Timing-problems worklist of the current score
    //! -- one row per irregular measure with flagged + exclusionReason derived from the SAME irregularExclusionReason() the
    //! navigator uses, plus the headline problemCount (= scanScoreForBadTiming size). A pure read of the live score walk (no
    //! navigator model needed), so it works whether or not the proofing panel is loaded. Never mutates.
    muse::RetVal<TimingProblemsCommand::Output> timingProblems();

    //! Dev MCP/API READ-ONLY query (0.33.0): report the correction keypad's Modify/Insert mode + the live note-input state of
    //! the current score (insertMode = noteEntryMode && method == TIMEWISE), computed straight from the score's InputState +
    //! selection -- no QML model instance needed. Lets a headless agent confirm the Modify/Insert toggle enters/leaves insert
    //! and never leaks global note-input state. Never mutates; ok + hasScore=false (not an error) with no score open.
    muse::RetVal<KeypadStateCommand::Output> keypadState() const;

    //! Dev MCP/API "drive" tool (MCP-coverage gap #2): the UNIFIED bad-timing-navigator action -- fix/trim/ignore/restore/
    //! collapse/expand addressed by measureIndex0 (the timing-problems key) or by navigator row. `fix` runs the measure-
    //! positional adjustToLen safe path directly (panel-independent); the rest drive the LIVE BadTimingNavigatorModel by
    //! meta-call (so the navigator panel must be open). Keeps the model's safe-only guards. Runs on the Qt GUI thread.
    muse::RetVal<NavigatorActionCommand::Output> navigatorAction(const NavigatorActionCommand& cmd);

    //! Dev MCP/API "drive" tool (MCP-coverage gap #3a): the UNIFIED correction-keypad action -- a curated vocabulary mapped to
    //! the exact note-entry command-ids a keypad-button click dispatches, driving the LIVE CorrectionKeypadModel (reached via
    //! IProofingViewControl) by meta-call. Gated on the pad's own canEdit / canRemoveBeats guards. Runs on the Qt GUI thread;
    //! the dispatched edit is QUEUED (observe the effect with a follow-up state query). ok=false + error when the keypad is
    //! not open, the action is unknown, or a gate is closed.
    muse::RetVal<KeypadActionCommand::Output> keypadAction(const KeypadActionCommand& cmd);

    //! Dev MCP/API "drive" tool (MCP-coverage gap #4a): make a MUSICALLY-addressed selection (measure, optional beat/staff/
    //! voice, or a measure range) and read the result back rich, so a tester can set up + confirm a selection for keypad-action
    //! without note-ordinal addressing. Runs on the Qt GUI thread. ok=false + error on no score / out-of-range / no CR at beat.
    muse::RetVal<SelectCommand::Output> select(const SelectCommand& cmd);

    //! Dev MCP/API READ-ONLY query (MCP-coverage gap #5): per-measure ACTUAL-vs-NOMINAL ticks for every measure, so a fix/trim
    //! can be confirmed to have produced the exact expected length (timing-problems lists only irregular bars -- it cannot give
    //! a POSITIVE length for a regular measure). A pure read of the live score walk; never mutates.
    muse::RetVal<MeasureTicksCommand::Output> measureTicks();

    //! Dev MCP/API "drive" tool for the post-import Confirm dialog: set one editable field (or switch tabs) on the LIVE
    //! dialog's view-model, reached through IProofingViewControl (it self-registers on load). Drives the named Q_PROPERTY via
    //! the Qt property system, parsing the string value to the property's int/bool/string type -- the set-zoom idiom. Runs on
    //! the Qt GUI thread. ok=false + error when the Confirm dialog is not open, the field is unknown, or the value won't parse.
    muse::RetVal<ConfirmSetFieldCommand::Output> confirmSetField(const ConfirmSetFieldCommand& cmd);

    //! Dev MCP/API read-only query: read the LIVE Confirm dialog's current field values + state through IProofingViewControl,
    //! so a headless agent can verify what the dialog shows (and what a confirm-set-field edit left it at) without a screenshot.
    //! hasModel=false when no Confirm dialog is open. Runs on the Qt GUI thread.
    muse::RetVal<ConfirmGetStateCommand::Output> confirmGetState() const;

    //! Dev MCP/API "drive" tool: dismiss the LIVE Confirm dialog the SAFE way -- invoke the model's applyAndContinue() (apply)
    //! or cancel() (discard) by meta-call (releasing the modal guard + handling edits), THEN close + settle the confirm window.
    //! NEVER a bare window-close (that strands confirmActive + discards edits). Runs on the Qt GUI thread. ok=false + error when
    //! no Confirm dialog is open.
    muse::RetVal<DismissDialogCommand::Output> dismissDialog(const DismissDialogCommand& cmd);

    //! Reprise 0.35.1 dev MCP/API read-only query: read the LIVE GENERIC reusable branded confirm dialog's title + message +
    //! buttons through IProofingViewControl::confirmDialogModel() (it self-registers on load()), so a headless agent can verify
    //! a confirmation before choosing a button -- distinct from confirmGetState(), which drives the post-import Confirm dialog.
    //! hasModel=false when no generic confirm dialog is open. Runs on the Qt GUI thread.
    muse::RetVal<ConfirmDialogGetStateCommand::Output> confirmDialogGetState() const;

    //! Reprise 0.35.1 dev MCP/API "drive" tool: choose a button (by id) on the LIVE generic confirm dialog -- resolve its model
    //! through IProofingViewControl::confirmDialogModel() and invoke(buttonId) by meta-call (running that button's bound action),
    //! THEN close + settle the dialog window. Runs on the Qt GUI thread. ok=false + error when no generic confirm dialog is open.
    muse::RetVal<ConfirmDialogInvokeCommand::Output> confirmDialogInvoke(const ConfirmDialogInvokeCommand& cmd);

    //! Reprise dev MCP/API "drive" tool (--test gated): observe + answer muse's STANDARD modal dialog (muse://interactive/standard
    //! -- the dirty-close Save/Don't-save/Cancel prompt + every other IInteractive::warning/question/info/error). Resolves the live
    //! StandardDialog as topWindow()->parent(), reads its buttons, and (when a role is given) invokes one by setting the dialog's
    //! `ret` and calling hide() -- the same result path a button click runs, which resolves the pending promise. NEVER synthetic
    //! input, never a bare window-close. Runs on the Qt GUI thread. found=false when no standard dialog is open.
    muse::RetVal<AnswerStandardDialogCommand::Output> answerStandardDialog(const AnswerStandardDialogCommand& cmd);

    //! Start folder for the PDF picker: the stored Reprise folder if it still exists, else the Documents folder.
    muse::io::path_t defaultImportPdfDir() const;
    //! Persist the folder of the picked PDF (Reprise-private, independent of File > Open). Non-empty picks only.
    void rememberImportPdfDir(const muse::io::path_t& pdfPath);

    //! Last-used scan resolution, used as the dialog default (defaults to 300 dpi).
    int scanResolution() const;
    void setScanResolution(int dpi);

    //! Kept only for the pre-flight findAudiveris() check; the actual run lives in ImportProgressModel.
    std::shared_ptr<AudiverisRunner> m_audiverisRunner;
};
}
