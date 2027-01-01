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

#include "reprisecommandsregister.h"

#include "reprise/reprisecommands.h"
#include "reprise/automationcommands.h"

using namespace muse;
using namespace muse::rcommand;
using namespace muse::ui;
using namespace mu::reprise;

static const std::vector<CommandInfo> s_commandInfos = {
    CommandInfo{
        REPRISE_IMPORT_PDF_COMMAND,
        TranslatableString("reprise", "Import &Scan…"),
        TranslatableString("reprise", "Import a scan and recognise it as a score (Audiveris)"),
        //! NOTE When "path" is supplied (e.g. from an MCP/API caller) the interactive file picker and options dialog
        //! are skipped and the import runs headlessly with the given page range + resolution. With no "path" the
        //! classic interactive flow (file picker + options dialog) runs.
        InputSchema({
            { "path", Arg(DataType::String, std::string("Absolute path of the PDF to import (optional; empty = pick interactively)"), Presence::Optional) },
            { "pages", Arg(DataType::String, std::string("Page range, e.g. 'all', '1', '1-3', '1,4,6-9' (optional; default all)"), Presence::Optional) },
            { "dpi", Arg(DataType::Int, std::string("Scan resolution handed to Audiveris (optional; default from settings)"), Presence::Optional) },
            { "recognizeText", Arg(DataType::Bool, std::string("Recognize text & lyrics via OCR (optional; default true). False skips the TEXTS/OCR step for a faster notes-only import"), Presence::Optional) },
            { "language", Arg(DataType::String, std::string("OCR text language code, e.g. 'eng' (optional; default eng). '+'-joined accepted for multi-language, e.g. 'eng+deu'"), Presence::Optional) },
            { "chordSymbols", Arg(DataType::Bool, std::string("Detect chord symbols (optional; default false)"), Presence::Optional) },
            { "lyricsAboveStaff", Arg(DataType::Bool, std::string("Lyrics appear above the staff rather than below (optional; default false)"), Presence::Optional) },
        }),
        Decoration(IconCode::Code::IMPORT)
    },

    //! NOTE (0.19.9) Tools-menu action: re-open the "Confirm import details" dialog on the current .repr scan. No input, no
    //! structured output -- the handler just opens the confirm URI (which self-seeds from the current score). Its enable rule
    //! (reprisecommandsstate.cpp) greys it out unless the current project is a .repr. Allowlisted for MCP (mcpcuration.h) so the
    //! headless --test harness can dispatch it; carries the MnemonicString title the Tools menu item shows.
    CommandInfo{
        REPRISE_EDIT_IMPORT_DETAILS_COMMAND,
        TranslatableString("reprise", "Edit import details…"),
        TranslatableString("reprise", "Re-open the import details dialog for the current scan"),
        InputSchema({}),
        Decoration(IconCode::Code::EDIT)
    },

    //! NOTE (0.20.0) Help-menu actions: open the Feedback dialog in bug / suggestion mode. Bare Commands (no input, no
    //! structured output) -- the handler opens the feedback URI with a `mode` param. Always enabled; allowlisted for MCP.
    //! Each carries the MnemonicString title + a one-line description its Help menu item shows, with a sensible glyph.
    CommandInfo{
        REPRISE_REPORT_BUG_COMMAND,
        TranslatableString("reprise", "Report a bug"),
        TranslatableString("reprise", "Report a problem in Reprise and attach your recent log"),
        InputSchema({}),
        Decoration(IconCode::Code::QUESTION)
    },

    CommandInfo{
        REPRISE_SEND_FEEDBACK_COMMAND,
        TranslatableString("reprise", "Send feedback…"),
        TranslatableString("reprise", "Send a suggestion or feedback about Reprise"),
        InputSchema({}),
        Decoration(IconCode::Code::FEEDBACK)
    },

    // Reprise read-only MCP/API queries
    makeCommandInfo<GetImportProgressCommand>(),
    makeCommandInfo<GetImportErrorsCommand>(),
    makeCommandInfo<GetProofingMapCommand>(),

    // Reprise dev MCP/API tool: capture the GUI window or current score to a PNG
    makeCommandInfo<CaptureScreenshotCommand>(),

    // Reprise dev MCP/API tool: open the Import-Scan intake dialog for a file and capture it to a PNG
    makeCommandInfo<CaptureImportDialogCommand>(),

    // Reprise OCR language-pack helpers (list / add / remove), sharing the Preferences manager's code path
    makeCommandInfo<ListLanguagesCommand>(),
    makeCommandInfo<AddLanguageCommand>(),
    makeCommandInfo<RemoveLanguageCommand>(),

    // Reprise dev MCP/API tool: open the Preferences dialog at the Reprise page and capture it to a PNG
    makeCommandInfo<CapturePreferencesCommand>(),

    // Reprise dev MCP/API tool (0.19.0): open the post-import Confirm dialog at a chosen tab and capture it to a PNG
    makeCommandInfo<CaptureConfirmDialogCommand>(),

    // Reprise dev MCP/API tool (0.25.0): open the File > Export dialog and capture it to a PNG
    makeCommandInfo<CaptureExportDialogCommand>(),

    // Reprise dev MCP/API "drive" tool: navigate the app shell to a named screen in-process
    makeCommandInfo<NavigateCommand>(),

    // Reprise dev MCP/API read-only diagnostic (0.19.5): report which fork dialogs are open + the top window
    makeCommandInfo<ListDialogsCommand>(),

    // Reprise dev MCP/API "drive" tools for the post-import Confirm dialog: set a field, read the state, dismiss (apply/cancel)
    makeCommandInfo<ConfirmSetFieldCommand>(),
    makeCommandInfo<ConfirmGetStateCommand>(),
    makeCommandInfo<DismissDialogCommand>(),

    // Reprise 0.35.1 dev MCP/API tools for the GENERIC reusable branded confirm dialog: read its state, invoke a button by id
    makeCommandInfo<ConfirmDialogGetStateCommand>(),
    makeCommandInfo<ConfirmDialogInvokeCommand>(),

    // Reprise dev MCP/API "drive" tool (--test gated): observe + answer muse's standard Save/Don't-save/Cancel dialog by role
    makeCommandInfo<AnswerStandardDialogCommand>(),

    // Reprise dev MCP/API tool: select a measure by global index and report its proofing-map rect (drives the A3 band)
    makeCommandInfo<ProofingDebugGotoCommand>(),

    // Reprise dev MCP/API tool: select a note by measure/staff/index and report its head box (drives the B2 magnifier)
    makeCommandInfo<ProofingDebugSelectNoteCommand>(),

    // Reprise dev MCP/API tool: set the live follow band's / magnifier's user zoom (drive + screenshot zoom states)
    makeCommandInfo<ProofingDebugSetZoomCommand>(),

    // Reprise dev MCP/API tool: regularize an under-full measure to its time signature (drives the bad-timing navigator Fix)
    makeCommandInfo<ProofingDebugRegularizeCommand>(),

    // Reprise dev MCP/API tool: collapse/expand or ignore/restore a bad-timing navigator record by list row (0.18.0 two-line)
    makeCommandInfo<ProofingDebugNavigatorCommand>(),

    // Reprise 0.32.1 dev MCP/API read-only tool (MCP-coverage gap #1): per-measure Timing-problems worklist (flagged vs. excused pickups)
    makeCommandInfo<TimingProblemsCommand>(),

    // Reprise 0.33.0 dev MCP/API read-only tool: the correction keypad's Modify/Insert mode + the live note-input state
    makeCommandInfo<KeypadStateCommand>(),

    // Reprise dev MCP/API DRIVE/OBSERVE surface closing the autonomous proof loop (MCP-coverage gaps #2/#3a/#4a/#5):
    // unified navigator action, curated keypad action, musical selection + rich read-back, per-measure ticks
    makeCommandInfo<NavigatorActionCommand>(),
    makeCommandInfo<KeypadActionCommand>(),
    makeCommandInfo<SelectCommand>(),
    makeCommandInfo<MeasureTicksCommand>(),

    // Reprise 0.20.0 dev-only MCP/API hook (--test gated): submit a canned feedback report through the live submit service
    makeCommandInfo<FeedbackTestSubmitCommand>(),

    // Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W1): synthetic key/type + focus/nav introspection
    makeCommandInfo<SendKeyCommand>(),
    makeCommandInfo<TypeTextCommand>(),
    makeCommandInfo<GetFocusCommand>(),
    makeCommandInfo<FocusChainDumpCommand>(),
    makeCommandInfo<GetNavStateCommand>(),

    // Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W2: STATE + DRIVE): control inspection, the QML item
    // tree, muse's nav graph (the real tab-order tool), two POWERFUL drive tools, and the selection + undo read-outs
    makeCommandInfo<ListControlsCommand>(),
    makeCommandInfo<GetControlStateCommand>(),
    makeCommandInfo<ItemTreeCommand>(),
    makeCommandInfo<NavTreeCommand>(),
    makeCommandInfo<SetControlPropertyCommand>(),
    makeCommandInfo<InvokeMethodCommand>(),
    makeCommandInfo<GetSelectionCommand>(),
    // Reprise 0.38.0 read-only: title/footer VBox texts + alignment (footer-text observability). This metadata-register
    // entry is REQUIRED for tools/list to enumerate the command -- the onRequest dispatch handler + the mcpcuration
    // allowlist are NOT enough on their own (tools/list reads commandInfoList(), i.e. THIS s_commandInfos vector).
    makeCommandInfo<GetFrameTextsCommand>(),
    makeCommandInfo<UndoStateCommand>(),

    // Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W3: BREADTH): synthetic mouse, modal/popup detection,
    // curated command dispatch, log tail, prefs get/set, window activate, event capture, and OMR import cancel. The
    // region/named-window capture (CaptureRegionCommand) is handled by ScreenshotController but registered here too.
    makeCommandInfo<SendMouseCommand>(),
    makeCommandInfo<ModalPopupCommand>(),
    makeCommandInfo<DispatchCommandCommand>(),
    makeCommandInfo<ReadLogCommand>(),
    makeCommandInfo<GetPrefsCommand>(),
    makeCommandInfo<SetPrefsCommand>(),
    makeCommandInfo<WindowActivateCommand>(),
    makeCommandInfo<EventCaptureCommand>(),
    makeCommandInfo<ImportCancelCommand>(),
    makeCommandInfo<CaptureRegionCommand>(),

    // Reprise 0.21.4 dev-only (--test gated) "instrument selection S1" oracle tools: assign an instrument + apply the
    // compensating transpose, and run the shipped auto-guess on a bare part name
    makeCommandInfo<AssignInstrumentCommand>(),
    makeCommandInfo<GuessInstrumentForNameCommand>(),
};

std::string RepriseCommandsRegister::moduleName() const
{
    return "reprise";
}

const std::vector<muse::rcommand::Command>& RepriseCommandsRegister::commandList() const
{
    static std::vector<muse::rcommand::Command> commands;
    if (commands.empty())
    {
        commands.reserve(s_commandInfos.size());
        for (const auto& info : s_commandInfos)
        {
            commands.push_back(info.command);
        }
    }

    return commands;
}

const std::vector<muse::rcommand::CommandInfo>& RepriseCommandsRegister::commandInfoList() const
{
    return s_commandInfos;
}
