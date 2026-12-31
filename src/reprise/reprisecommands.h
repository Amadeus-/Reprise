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

#include <string>
#include <tuple>

#include "rcommand/commandtypes.h"
#include "rcommand/typedcommand.h"

namespace mu::reprise {
inline static const muse::rcommand::Command REPRISE_IMPORT_PDF_COMMAND("command://reprise/import-pdf");

//! NOTE Reprise Tools-menu action (0.19.9): re-open the post-import "Confirm import details" dialog on an already-open Reprise
//! scan. A bare Command (like REPRISE_IMPORT_PDF_COMMAND, its sibling UI action) rather than a typed MCP struct: it takes no
//! input + returns no structured output, it just opens the confirm URI, which self-seeds from the current score. ENABLED only
//! when the current project is a .repr scan (the enable rule in reprisecommandsstate.cpp), so it greys out on any other doc.
inline static const muse::rcommand::Command REPRISE_EDIT_IMPORT_DETAILS_COMMAND("command://reprise/edit-import-details");

//! NOTE Reprise 0.20.0 Feedback Client (Phase 1) Help-menu actions: open the one reprise-owned Feedback dialog in BUG mode
//! ("Report a bug") or SUGGESTION mode ("Send feedback"). Bare Commands (like REPRISE_EDIT_IMPORT_DETAILS_COMMAND): each takes
//! no input and returns no structured output -- the handler just opens "musescore://reprise/feedback" with a `mode` query param
//! (bug vs suggestion). Always enabled (the reprisecommandsstate default). Allowlisted for MCP (mcpcuration.h) so the --test
//! harness can dispatch them headlessly; each carries the title its Help menu item shows.
inline static const muse::rcommand::Command REPRISE_REPORT_BUG_COMMAND("command://reprise/report-bug");
inline static const muse::rcommand::Command REPRISE_SEND_FEEDBACK_COMMAND("command://reprise/send-feedback");

//! The scan file types Reprise's interactive OMR import accepts (PDF + the raster image formats Audiveris can read). The
//! argument is a lower-cased suffix with no leading dot (io::suffix form). Kept here so every entry point tests the SAME
//! set: the File > Open dispatch (OpenProjectScenario), the app-shell drag-and-drop handler, and the New-Scan picker.
inline bool isRepriseScanSuffix(const std::string& suffix)
{
    return suffix == "pdf" || suffix == "png" || suffix == "jpg" || suffix == "jpeg"
           || suffix == "tif" || suffix == "tiff" || suffix == "bmp" || suffix == "gif";
}

//! NOTE Reprise read-only MCP/API query: progress of the current/last Import-PDF (Audiveris OMR) run. Lets a
//! headless agent poll a running import without any GUI interaction.
struct GetImportProgressCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-import-progress");
    static const inline auto title = muse::MnemonicString("reprise", "Get import progress");
    static const inline auto description = muse::TranslatableString("reprise", "Get progress of the current or last PDF import");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool active = false;
        std::string status;      // "idle" | "running" | "done" | "confirm-pending" | "error"
        std::string phase;
        int percent = -1;
        int page = 0;
        int totalPages = 0;
        std::string pdfPath;
        //! 0.19.5 modal guard: true while the post-import "Confirm the basics" dialog is UP after a successful import. The
        //! run's `active` flag is already false by then (recognition finished), so a headless agent that polled only `active`
        //! would wrongly think the import is fully done and proceed -- then a second import-pdf / project-open would spawn a
        //! detached window. With this exposed (and `status` == "confirm-pending"), an agent knows the modal is still up and
        //! must resolve it (or wait) before the next open.
        bool confirmActive = false;
    };

    using O = GetImportProgressCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "active", &O::active, "Whether an import is currently running" },
        muse::rcommand::Field{ "status", &O::status, "idle | running | done | confirm-pending | error" },
        muse::rcommand::Field{ "phase", &O::phase, "Human-readable current recognition stage" },
        muse::rcommand::Field{ "percent", &O::percent, "Progress 0-100, or -1 while indeterminate" },
        muse::rcommand::Field{ "page", &O::page, "Current sheet being recognised (1-based, 0 until known)" },
        muse::rcommand::Field{ "totalPages", &O::totalPages, "Total sheets in the run (0 until known)" },
        muse::rcommand::Field{ "pdfPath", &O::pdfPath, "Source PDF of the current/last run" },
        muse::rcommand::Field{ "confirmActive", &O::confirmActive,
                               "Whether the post-import Confirm dialog is still up (import not truly finished; status is 'confirm-pending')" },
    };
};

//! NOTE Reprise read-only MCP/API query: error(s) from the current/last Import-PDF run.
struct GetImportErrorsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-import-errors");
    static const inline auto title = muse::MnemonicString("reprise", "Get import errors");
    static const inline auto description = muse::TranslatableString("reprise", "Get error details from the current or last PDF import");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool hasError = false;
        std::string error;
        std::string details;
    };

    using O = GetImportErrorsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "hasError", &O::hasError, "Whether the last finished import ended in error" },
        muse::rcommand::Field{ "error", &O::error, "Short error message (empty if none)" },
        muse::rcommand::Field{ "details", &O::details, "A tail of Audiveris output for the error (empty if none)" },
    };
};

//! NOTE Reprise read-only MCP/API query: the Two-Pane Proofing coordinate map captured at the last OMR import. Returns
//! the source scan path, the measure count, the per-page sheet-image dimensions + DPI, and one rect per measure (in
//! global measure order) in that page's pixel space. `pages` and `measures` are JSON arrays encoded as strings (the
//! list-languages idiom), so a headless agent can verify the whole map. hasMap=false when no import has been captured.
struct GetProofingMapCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-proofing-map");
    static const inline auto title = muse::MnemonicString("reprise", "Get proofing map");
    static const inline auto description
        = muse::TranslatableString("reprise", "Get the scan-to-score coordinate map captured at the last OMR import");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool hasMap = false;
        std::string sourcePath;
        int measureCount = 0;
        int pageCount = 0;
        int noteCount = 0;
        std::string pages;       // JSON array: [{index,w,h,dpi}]
        std::string measures;    // JSON array: [{gm,page,x,y,w,h}]
        std::string notes;       // JSON array: [{gm,staff,tick,voice,step,octave,page,x,y,w,h}]
    };

    using O = GetProofingMapCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "hasMap", &O::hasMap, "Whether a proofing map has been captured" },
        muse::rcommand::Field{ "sourcePath", &O::sourcePath, "The original scanned PDF/image of the captured map" },
        muse::rcommand::Field{ "measureCount", &O::measureCount, "Number of measures in the map" },
        muse::rcommand::Field{ "pageCount", &O::pageCount, "Number of pages (sheets) in the map" },
        muse::rcommand::Field{ "noteCount", &O::noteCount, "Number of per-note head boxes in the map (Phase B1)" },
        muse::rcommand::Field{ "pages", &O::pages, "JSON array of pages: [{index,w,h,dpi}] (sheet-image pixels)" },
        muse::rcommand::Field{ "measures", &O::measures,
                               "JSON array of measure rects in global order: [{gm,page,x,y,w,h}] (page pixel space)" },
        muse::rcommand::Field{ "notes", &O::notes,
                               "JSON array of per-note head boxes: [{gm,staff,tick,voice,step,octave,page,x,y,w,h}] "
                               "(step 0..6=C..B, diatonic; page pixel space; empty for an unmatched/grace note)" },
    };
};

//! NOTE Reprise dev MCP/API tool: capture the running GUI to a PNG and return its absolute path. target="window"
//! (the default) grabs the whole main application window; target="score" renders the current score's page (0-based,
//! default page 0) through the registered "png" notation writer; target="dialog" grabs the topmost open dialog/popup
//! QQuickWindow (owned popups/dialogs/menus are NOT part of the main-window grab). The handler runs synchronously on the Qt GUI thread
//! (the same dispatch path score.get-counts uses), so QQuickWindow::grabWindow() + the PNG writer are called directly
//! -- no cross-thread marshalling. An optional "path" overrides the per-target fixed overwrite filename; "page"
//! applies only to the score target. Failures carry ok=false + an error string (the call itself still succeeds) so a
//! headless agent always receives structured output with ok/path/error.
struct CaptureScreenshotCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-screenshot");
    static const inline auto title = muse::MnemonicString("reprise", "Capture screenshot");
    static const inline auto description
        = muse::TranslatableString("reprise", "Capture the GUI window or current score to a PNG and return its path");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string target;    // "window" (default when empty) | "score" | "dialog"
    std::string path;      // optional absolute output path override
    int page = 0;          // score target only: 0-based page to render

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &CaptureScreenshotCommand::target,
                               "What to capture: 'window' (default), 'score' or 'dialog' (the topmost open dialog/popup)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &CaptureScreenshotCommand::path,
                               "Absolute output PNG path (optional; default is a per-target overwrite file)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "page", &CaptureScreenshotCommand::page,
                               "Score page to render, 0-based (score target only; default 0)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
    };

    using O = CaptureScreenshotCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise 0.21.0 dev-only (--test gated) MCP/API tool (W3): capture a SUB-REGION of a window to a PNG. Default
//! window is the main window; `windowName` (optional) targets a specific top-level window by objectName or title (so a
//! separate dialog/popup window can be captured). `x`/`y`/`w`/`h` crop in the grabbed image's pixel space; with w/h <= 0
//! the whole window is used (so windowName alone = capture a named window in full). Reuses the ScreenshotController
//! raster/grab path + the --test content guard. Failures carry ok=false + an error string. Read-only.
struct CaptureRegionCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-region");
    static const inline auto title = muse::MnemonicString("reprise", "Capture region");
    static const inline auto description
        = muse::TranslatableString("reprise", "Capture a sub-region of a window (or a named window) to a PNG");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string windowName; // optional: objectName or title of a top-level window (default = main window)
    int x = 0;              // crop x in the grabbed image's pixels
    int y = 0;              // crop y
    int w = 0;              // crop width (<= 0 => to the right edge / whole window)
    int h = 0;              // crop height (<= 0 => to the bottom edge / whole window)
    std::string path;       // optional absolute output PNG path override

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "windowName", &CaptureRegionCommand::windowName,
                               "objectName or title of a top-level window to capture (optional; default = main window)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "x", &CaptureRegionCommand::x, "Crop x in grabbed-image pixels (optional; default 0)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "y", &CaptureRegionCommand::y, "Crop y in grabbed-image pixels (optional; default 0)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "w", &CaptureRegionCommand::w, "Crop width (optional; <=0 => to the right edge)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "h", &CaptureRegionCommand::h, "Crop height (optional; <=0 => to the bottom edge)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &CaptureRegionCommand::path,
                               "Absolute output PNG path (optional; default is an overwrite file)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
        std::string window;    // class + title of the window captured
        int x = 0;             // the actual crop applied
        int y = 0;
        int w = 0;
        int h = 0;
    };

    using O = CaptureRegionCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window captured" },
        muse::rcommand::Field{ "x", &O::x, "Applied crop x" },
        muse::rcommand::Field{ "y", &O::y, "Applied crop y" },
        muse::rcommand::Field{ "w", &O::w, "Applied crop width" },
        muse::rcommand::Field{ "h", &O::h, "Applied crop height" },
    };
};

//! NOTE Reprise dev MCP/API tool: open the Import-Scan intake dialog (ImportPdfOptionsDialog) for a given file and
//! capture it to a PNG, so the modal intake dialog can be verified headlessly (it is never reachable via the normal
//! import flow headlessly, since that path skips the picker + the dialog). "path" is the scan (PDF or image) whose
//! intake dialog to render; the handler runs the SAME dialog-prep the interactive flow uses (resolution auto-detect,
//! page-count/frame inspection, image pre-flight) to pass identical params, then opens the dialog ASYNC (NOT openSync,
//! so there is no blocking nested modal loop), spins the GUI event loop until the dialog's QQuickWindow is exposed,
//! grabWindow()s it to a PNG, and closes the dialog again -- all on the Qt GUI thread. "outPath" optionally overrides
//! the default <userAppDataPath>/screenshots/mcp-import-dialog.png. Failures carry ok=false + an error string (the
//! call itself still succeeds) so a headless agent always receives structured ok/path/error output.
struct CaptureImportDialogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-import-dialog");
    static const inline auto title = muse::MnemonicString("reprise", "Capture import dialog");
    static const inline auto description
        = muse::TranslatableString("reprise", "Open the Import-Scan intake dialog for a file and capture it to a PNG");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string path;      // required: absolute path of the scan (PDF or image) whose intake dialog to render
    std::string outPath;   // optional absolute output PNG path override
    bool expandOptions = false;   // optional: open with the "Options" disclosure expanded (for a capture of that state)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "path", &CaptureImportDialogCommand::path,
                               "Absolute path of the scan (PDF or image) whose intake dialog to render",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "outPath", &CaptureImportDialogCommand::outPath,
                               "Absolute output PNG path (optional; default is a fixed overwrite file)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "expandOptions", &CaptureImportDialogCommand::expandOptions,
                               "Open the dialog with the Options panel expanded, to capture that state (optional; default false)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
    };

    using O = CaptureImportDialogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the dialog capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API helper: list the OCR language packs Reprise knows about -- the installed ones (in the
//! shipped tessdata folder) and the curated packs available to add -- plus the current default language. Feeds the
//! SAME ILanguagePackService the Preferences pack manager and the intake dialog use, so a headless agent can verify
//! add / remove / list without the GUI. Read-only.
struct ListLanguagesCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/list-languages");
    static const inline auto title = muse::MnemonicString("reprise", "List languages");
    static const inline auto description = muse::TranslatableString("reprise", "List installed and available OCR language packs");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        std::string installedJson;
        std::string availableJson;
        std::string defaultLanguage;
    };

    using O = ListLanguagesCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "installedJson", &O::installedJson, "JSON array of installed packs: [{code,name}]" },
        muse::rcommand::Field{ "availableJson", &O::availableJson, "JSON array of not-yet-installed packs: [{code,name}]" },
        muse::rcommand::Field{ "defaultLanguage", &O::defaultLanguage, "The current default OCR language code" },
    };
};

//! NOTE Reprise dev MCP/API helper: download + install (or update) an OCR language pack by code, via the SAME
//! ILanguagePackService code path the Preferences "Add language..." button uses. Blocking (the download runs to
//! completion before returning). ok=false + an error on an unknown code / no internet / a failed install.
struct AddLanguageCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/add-language");
    static const inline auto title = muse::MnemonicString("reprise", "Add language");
    static const inline auto description = muse::TranslatableString("reprise", "Download and install an OCR language pack");
    static const inline auto availabilities = muse::rcommand::Availability::API;

    std::string code;      // required: the Tesseract language code to install, e.g. "lat"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "code", &AddLanguageCommand::code,
                               "Tesseract language code to download and install, e.g. 'lat' or 'fra'",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string installedJson;
    };

    using O = AddLanguageCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the pack was installed" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "installedJson", &O::installedJson, "JSON array of installed packs after the call" },
    };
};

//! NOTE Reprise dev MCP/API helper: remove an installed OCR language pack by code, via the SAME ILanguagePackService
//! code path the Preferences "Remove" button uses. Refuses to remove English or the current default language.
struct RemoveLanguageCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/remove-language");
    static const inline auto title = muse::MnemonicString("reprise", "Remove language");
    static const inline auto description = muse::TranslatableString("reprise", "Remove an installed OCR language pack");
    static const inline auto availabilities = muse::rcommand::Availability::API;

    std::string code;      // required: the Tesseract language code to remove

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "code", &RemoveLanguageCommand::code,
                               "Tesseract language code of the installed pack to remove, e.g. 'lat'",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string installedJson;
    };

    using O = RemoveLanguageCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the pack was removed" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "installedJson", &O::installedJson, "JSON array of installed packs after the call" },
    };
};

//! NOTE Reprise dev MCP/API tool: open the Preferences dialog at the Reprise page and capture it to a PNG, so the
//! Preferences language-pack UI -- otherwise only reachable through live GUI clicks -- can be verified headlessly.
//! Opens "muse://preferences?currentPageId=reprise" ASYNC, spins the GUI event loop until the dialog window is
//! exposed, grabWindow()s it, then closes + fully settles the dialog (same pattern as capture-import-dialog).
//! "outPath" optionally overrides the default <userAppDataPath>/screenshots/mcp-preferences.png.
struct CapturePreferencesCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-preferences");
    static const inline auto title = muse::MnemonicString("reprise", "Capture preferences");
    static const inline auto description
        = muse::TranslatableString("reprise", "Open the Preferences dialog at the Reprise page and capture it to a PNG");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string outPath;   // optional absolute output PNG path override

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "outPath", &CapturePreferencesCommand::outPath,
                               "Absolute output PNG path (optional; default is a fixed overwrite file)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
    };

    using O = CapturePreferencesCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API tool (0.19.0): open the "Confirm the basics" post-import dialog at a chosen tab and capture it to
//! a PNG, so each tab (Common/Uncommon/Rare) can be verified headlessly WITHOUT a synthetic click on its tab strip. The dialog
//! self-reads the CURRENT score for its read-outs and the import snapshot for its skipped-pages banner, so open the imported
//! score (or a seeded .repr) first. "tab" is 0=Common, 1=Uncommon, 2=Rare (passed as the dialog's initialTab UriQuery param).
//! Opens the confirm URI ASYNC, spins the GUI event loop until the dialog window is exposed, grabWindow()s it, then closes +
//! settles it -- the exact pattern capture-preferences uses. "outPath" optionally overrides the default fixed overwrite file.
struct CaptureConfirmDialogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-confirm-dialog");
    static const inline auto title = muse::MnemonicString("reprise", "Capture confirm dialog");
    static const inline auto description
        = muse::TranslatableString("reprise", "Open the post-import Confirm dialog at a chosen tab and capture it to a PNG");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int tab = 0;           // optional: 0=Common (default), 1=Uncommon, 2=Rare
    std::string outPath;   // optional absolute output PNG path override

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "tab", &CaptureConfirmDialogCommand::tab,
                               "Which tab to show: 0=Common (default), 1=Uncommon, 2=Rare",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "outPath", &CaptureConfirmDialogCommand::outPath,
                               "Absolute output PNG path (optional; default is a fixed overwrite file)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
    };

    using O = CaptureConfirmDialogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the dialog capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API tool (0.25.0): open the File > Export dialog and capture it to a PNG, so the Reprise
//! "Send to notation software" group added inside that dialog (plus the native file-format UI) can be verified headlessly.
//! The dialog needs a score open (export requires one), so open a project first. Opens "musescore://project/export" ASYNC,
//! spins the GUI event loop until the dialog window is exposed, grabWindow()s it, then closes + settles it -- the exact
//! pattern capture-preferences / capture-confirm-dialog use. "outPath" optionally overrides the default fixed overwrite file.
struct CaptureExportDialogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/capture-export-dialog");
    static const inline auto title = muse::MnemonicString("reprise", "Capture export dialog");
    static const inline auto description
        = muse::TranslatableString("reprise", "Open the File > Export dialog and capture it to a PNG");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string outPath;   // optional absolute output PNG path override

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "outPath", &CaptureExportDialogCommand::outPath,
                               "Absolute output PNG path (optional; default is a fixed overwrite file)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string path;
        std::string error;
    };

    using O = CaptureExportDialogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the dialog capture succeeded" },
        muse::rcommand::Field{ "path", &O::path, "Absolute path of the written PNG (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the Two-Pane Proofing follow band (Phase A3): select a measure by its
//! GLOBAL measure index (0-based, pickup = 0) in the current score and report the proofing-map rect that index resolves
//! to. Selecting the measure drives the live selectionChanged the follow band observes, so a headless agent can verify
//! the band scrolls to + highlights the CORRECT original measure at a KNOWN position, and the returned {gm,page,x,y,w,h}
//! proves the notation current-measure index == the map's globalMeasureIndex (both positional). Runs synchronously on the
//! Qt GUI thread (the same dispatch path the other reprise queries use). found=false when the index has no map rect;
//! ok=false + error when there is no current score / the index is out of range. Marked ReadOnly so it is allowlisted with
//! the other dev tools -- it only changes the selection, not the document.
struct ProofingDebugGotoCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/proofing-debug-goto");
    static const inline auto title = muse::MnemonicString("reprise", "Proofing debug goto");
    static const inline auto description
        = muse::TranslatableString("reprise", "Select a measure by global index and report its proofing-map rect (drives the follow band)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int measure = 0;      // required: global measure index to select (0-based, pickup = 0)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "measure", &ProofingDebugGotoCommand::measure,
                               "Global measure index to select, 0-based (pickup/anacrusis = 0)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        bool found = false;
        int measure = 0;
        int gm = -1;
        int page = -1;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        int measureCount = 0;
        std::string error;
    };

    using O = ProofingDebugGotoCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the measure was selected (a current score exists and the index is in range)" },
        muse::rcommand::Field{ "found", &O::found, "Whether that measure index has a rect in the proofing map" },
        muse::rcommand::Field{ "measure", &O::measure, "The requested global measure index (echoed back)" },
        muse::rcommand::Field{ "gm", &O::gm, "The matched map globalMeasureIndex (-1 if not found)" },
        muse::rcommand::Field{ "page", &O::page, "0-based page the measure sits on (-1 if not found)" },
        muse::rcommand::Field{ "x", &O::x, "Measure rect x in sheet-image pixels" },
        muse::rcommand::Field{ "y", &O::y, "Measure rect y in sheet-image pixels" },
        muse::rcommand::Field{ "w", &O::w, "Measure rect width in sheet-image pixels" },
        muse::rcommand::Field{ "h", &O::h, "Measure rect height in sheet-image pixels" },
        muse::rcommand::Field{ "measureCount", &O::measureCount, "Number of measures in the held map" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the Two-Pane Proofing FULL DETAIL VIEW magnifier (Phase B2): select ONE
//! NOTE in the current score by its measure + staff + in-measure index, which drives the live selectionChanged the
//! floating magnifier observes, so a headless agent can verify the magnifier zooms + highlights the CORRECT recognised
//! note. The handler walks to the Nth positional measure (pickup = 0), scans its ChordRest segments in tick order on the
//! requested staff, picks the `index`-th note, and selects it SINGLE. It ALSO computes the Phase B1 runtime key straight
//! from that Note (gm/staffIdx/tickInMeasure/step/octave/voice) and reports whether the proofing map holds a head box
//! for it plus that box's geometry -- so the note<->box match can be checked directly against reprise.get-proofing-map
//! (self-check: the reported staff == the note's staffIdx by construction; a box MISS flags the grace/untrusted fallback
//! the magnifier then shows as a dashed measure marker). Runs synchronously on the Qt GUI thread. ok=false + error on no
//! current score / out-of-range measure or index. Marked ReadOnly so it is allowlisted with the other dev tools -- it
//! only changes the selection, not the document.
struct ProofingDebugSelectNoteCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/proofing-debug-select-note");
    static const inline auto title = muse::MnemonicString("reprise", "Proofing debug select note");
    static const inline auto description
        = muse::TranslatableString("reprise", "Select a note by measure/staff/index and report its proofing-map head box (drives the magnifier)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int measure = 0;      // required: global measure index (0-based, pickup = 0)
    int staff = 0;        // optional: global 0-based staff index (default 0)
    int index = 0;        // optional: 0-based note index within that measure+staff, tick then chord order (default 0)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "measure", &ProofingDebugSelectNoteCommand::measure,
                               "Global measure index to select within, 0-based (pickup/anacrusis = 0)",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "staff", &ProofingDebugSelectNoteCommand::staff,
                               "Global 0-based staff index to pick the note from (optional; default 0)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "index", &ProofingDebugSelectNoteCommand::index,
                               "0-based note index within the measure+staff, in tick then chord order (optional; default 0)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        bool found = false;
        int measure = 0;
        int staff = 0;
        int index = 0;
        int noteCount = 0;
        int gm = -1;
        int tick = 0;
        int step = -1;
        int octave = 0;
        int voice = 0;
        std::string noteName;
        bool hasBox = false;
        bool isFallback = false;
        int page = -1;
        int x = 0;
        int y = 0;
        int w = 0;
        int h = 0;
        std::string error;
    };

    using O = ProofingDebugSelectNoteCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether a note was selected (a current score exists and the indices are in range)" },
        muse::rcommand::Field{ "found", &O::found, "Whether a note was found at measure+staff+index" },
        muse::rcommand::Field{ "measure", &O::measure, "The requested global measure index (echoed back)" },
        muse::rcommand::Field{ "staff", &O::staff, "The requested staff index (echoed back; == the note's staffIdx)" },
        muse::rcommand::Field{ "index", &O::index, "The requested in-measure note index (echoed back)" },
        muse::rcommand::Field{ "noteCount", &O::noteCount, "Number of notes found in that measure+staff" },
        muse::rcommand::Field{ "gm", &O::gm, "The selected note's global measure index (B1 key; -1 if none)" },
        muse::rcommand::Field{ "tick", &O::tick, "The selected note's tickInMeasure (MuseScore 480/quarter; B1 key)" },
        muse::rcommand::Field{ "step", &O::step, "The selected note's diatonic step 0..6=C..B (B1 key; -1 if none)" },
        muse::rcommand::Field{ "octave", &O::octave, "The selected note's scientific octave (B1 key)" },
        muse::rcommand::Field{ "voice", &O::voice, "The selected note's voice (advisory; not part of the box match)" },
        muse::rcommand::Field{ "noteName", &O::noteName, "Short pitch label of the selected note, e.g. 'C4'" },
        muse::rcommand::Field{ "hasBox", &O::hasBox, "Whether the proofing map holds a head box for the note's B1 key" },
        muse::rcommand::Field{ "isFallback", &O::isFallback,
                               "True when no head box was found (grace/untrusted) -> the magnifier shows a measure fallback" },
        muse::rcommand::Field{ "page", &O::page, "0-based page the head box (or fallback measure rect) sits on (-1 if none)" },
        muse::rcommand::Field{ "x", &O::x, "Head box x in sheet-image pixels (or measure-rect x on a fallback)" },
        muse::rcommand::Field{ "y", &O::y, "Head box y in sheet-image pixels (or measure-rect y on a fallback)" },
        muse::rcommand::Field{ "w", &O::w, "Head box width in sheet-image pixels (or measure-rect width on a fallback)" },
        muse::rcommand::Field{ "h", &O::h, "Head box height in sheet-image pixels (or measure-rect height on a fallback)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the Two-Pane Proofing panels: set the LIVE follow band's or floating
//! magnifier's user zoom factor, so a headless agent can drive + screenshot the zoom states and regression-check them.
//! `panel` picks which live view-model to drive ("band" = the A3 follow band, "magnifier" = the B2 full-detail
//! magnifier); `factor` is the user zoom (1.0 = fit-to-width / the auto-chosen note zoom). The handler reaches the
//! transient QML-instantiated view-model through IProofingViewControl (each model self-registers on load) and drives its
//! `userZoom` Q_PROPERTY via the Qt property system -- the model's setUserZoom clamps to [0.5, 4.0], and the CLAMPED
//! applied value is read back into `zoom`. Runs synchronously on the Qt GUI thread (the same dispatch path the other
//! proofing-debug tools use). ok=false + error ("no <panel> proofing panel is open") when that panel is not currently
//! loaded, or when `panel` is neither "band" nor "magnifier". Marked ReadOnly so it is allowlisted with the other dev
//! tools -- it only changes a view-model's zoom, not the document.
struct ProofingDebugSetZoomCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/proofing-debug-set-zoom");
    static const inline auto title = muse::MnemonicString("reprise", "Proofing debug set zoom");
    static const inline auto description
        = muse::TranslatableString("reprise", "Set the live proofing follow band's or magnifier's user zoom factor");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string panel;    // required: "band" or "magnifier"
    double factor = 1.0;  // required: user zoom factor (1.0 = fit-to-width; clamped to [0.5, 4.0] by the model)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "panel", &ProofingDebugSetZoomCommand::panel,
                               "Which live proofing panel to zoom: 'band' (A3 follow band) or 'magnifier' (B2 full-detail view)",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "factor", &ProofingDebugSetZoomCommand::factor,
                               "User zoom factor (1.0 = fit-to-width / auto note zoom; clamped to [0.5, 4.0])",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        double zoom = 0.0;
        std::string error;
    };

    using O = ProofingDebugSetZoomCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the requested panel was live and its zoom was set" },
        muse::rcommand::Field{ "zoom", &O::zoom, "The clamped user zoom actually applied (0 on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the BAD-TIMING NAVIGATOR's one-click "Regularize measure" Fix (Phase: bad-
//! timing navigator): extend the measure at a GLOBAL index to its nominal time signature, filling the freed beats with
//! RESTS (Measure::adjustToLen, the exact path BadTimingNavigatorModel::regularize uses). This exists because synthetic
//! QML button clicks are unreliable at high DPI, so a headless agent drives the regularize path directly and verifies the
//! row clears. SAFE-ONLY: it extends a measure ONLY when it is UNDER-full (ticks < timesig); an over-full / exactly-
//! nominal bar is REFUSED (regularized=false, no mutation) so it can never truncate notes -- identical to the model's
//! guard. Undo-safe (wrapped in the undo stack). Runs synchronously on the Qt GUI thread. NOT ReadOnly (it mutates when
//! it regularizes); allowlisted alongside the other proofing-debug dev tools.
struct ProofingDebugRegularizeCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/proofing-debug-regularize");
    static const inline auto title = muse::MnemonicString("reprise", "Proofing debug regularize");
    static const inline auto description
        = muse::TranslatableString("reprise", "Regularize an under-full measure to its time signature (drives the bad-timing navigator Fix)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::Idempotent;

    int measure = 0;      // required: global measure index to regularize (0-based, pickup = 0)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "measure", &ProofingDebugRegularizeCommand::measure,
                               "Global measure index to regularize, 0-based (pickup/anacrusis = 0)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        bool regularized = false;
        int measure = 0;
        std::string before;
        std::string after;
        std::string timesig;
        std::string error;
        //! Reprise (0.32.2) FlashOnly cursor-jump coverage: after regularizing, the handler drives the navigator's FlashOnly
        //! warp onto this measure (the exact post-Fix cue) and reports whether the OS pointer stayed put and the flash fired,
        //! so a tester asserts the no-pointer-warp behavior WITHOUT a screenshot. All empty/false when the navigator panel
        //! is not open or the editor view's geometry could not be resolved (e.g. a hidden --test window -> warpReached false).
        bool warpReached = false;
        std::string pointerGlobalBefore;   // "x,y" global screen px just before the (skipped) pointer warp
        std::string pointerGlobalAfter;    // "x,y" just after -- equals pointerGlobalBefore for the FlashOnly cue
        bool flashRequested = false;       // whether the flash cue fired (the fixed-bar accent-blue box)
        std::string flashRect;             // "x,y,w,h" the flash target rect in editor view px (empty when not resolved)
    };

    using O = ProofingDebugRegularizeCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the measure was resolved (a current score exists and the index is in range)" },
        muse::rcommand::Field{ "regularized", &O::regularized, "Whether the measure was actually extended (true only for an under-full bar)" },
        muse::rcommand::Field{ "measure", &O::measure, "The requested global measure index (echoed back)" },
        muse::rcommand::Field{ "before", &O::before, "The measure's actual length before, as a fraction (e.g. '3/4')" },
        muse::rcommand::Field{ "after", &O::after, "The measure's actual length after (== timesig when regularized)" },
        muse::rcommand::Field{ "timesig", &O::timesig, "The measure's nominal time signature, as a fraction" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "warpReached", &O::warpReached, "Whether the FlashOnly warp resolved the editor-view geometry (false on a hidden --test window)" },
        muse::rcommand::Field{ "pointerGlobalBefore", &O::pointerGlobalBefore, "Global pointer px 'x,y' before the warp" },
        muse::rcommand::Field{ "pointerGlobalAfter", &O::pointerGlobalAfter, "Global pointer px 'x,y' after the warp (== before for FlashOnly: the pointer must not move)" },
        muse::rcommand::Field{ "flashRequested", &O::flashRequested, "Whether the just-fixed-bar flash cue fired" },
        muse::rcommand::Field{ "flashRect", &O::flashRect, "The flash target rect 'x,y,w,h' in editor view px (empty when geometry unresolved)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the 0.18.0 two-line BAD-TIMING NAVIGATOR: toggle one record's disclosure
//! (collapse/expand) or ignore state (ignore/restore) by its 0-based LIST ROW, so a headless agent exercises the chevron +
//! Ignore/Restore interactions + the per-record .repr persistence without a synthetic QML click. The handler reaches the
//! transient QML-instantiated BadTimingNavigatorModel through IProofingViewControl (it self-registers on load) and drives
//! its setCollapsed / setIgnored Q_INVOKABLEs by meta-call -- the same decoupled idiom proofing-debug-set-zoom uses. `row`
//! is the position in the navigator list (NOT a measure index: ignored records stay listed, so the list order is stable).
//! `action` is "collapse" | "expand" | "ignore" | "restore". A toggle marks the project unsaved (so a following Save
//! captures it), but is deliberately NOT an undo-stack edit. Runs synchronously on the Qt GUI thread. ok=false + error when
//! the navigator panel is not open, `action` is unknown, or `row` is out of range. NOT ReadOnly (it changes UI state +
//! marks the project dirty); allowlisted alongside the other proofing-debug dev tools.
struct ProofingDebugNavigatorCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/proofing-debug-navigator");
    static const inline auto title = muse::MnemonicString("reprise", "Proofing debug navigator");
    static const inline auto description
        = muse::TranslatableString("reprise", "Collapse/expand or ignore/restore a bad-timing navigator record by list row");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::Idempotent;

    int row = 0;           // required: 0-based position in the navigator list
    std::string action;    // required: "collapse" | "expand" | "ignore" | "restore"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "row", &ProofingDebugNavigatorCommand::row,
                               "0-based navigator list row (list position, not a measure index)",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "action", &ProofingDebugNavigatorCommand::action,
                               "What to do: 'collapse' | 'expand' | 'ignore' | 'restore'",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        int row = 0;
        std::string action;
        int count = 0;
        int activeCount = 0;
        std::string error;
    };

    using O = ProofingDebugNavigatorCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the action was applied (the navigator panel is open, action known, row in range)" },
        muse::rcommand::Field{ "row", &O::row, "The requested list row (echoed back)" },
        muse::rcommand::Field{ "action", &O::action, "The requested action (echoed back)" },
        muse::rcommand::Field{ "count", &O::count, "Total navigator records after the action (active + ignored)" },
        muse::rcommand::Field{ "activeCount", &O::activeCount, "Active (non-ignored) record count after the action -- the header badge N" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API READ-ONLY query: the structured "Timing problems" worklist -- MCP-coverage-audit gap #1
//! (Reprise-MCP-Coverage-Audit.md). Before this an agent could read only `score.get-health`'s aggregate
//! `irregularMeasureCount` (a RAW ticks!=timesig count that includes legit pickups) + an unstructured `details` string;
//! it could not see, per measure, whether a short/irregular bar is actually FLAGGED as a problem or EXCUSED as a pickup,
//! nor WHY. This returns one row per irregular measure (actual length != nominal time signature) with the measure number,
//! its actual length + nominal time signature, whether it is flagged, the kind, found-vs-expected, and -- when NOT flagged
//! -- the exclusion reason. `flagged` and `exclusionReason` derive from the SAME irregularExclusionReason() the navigator
//! uses (badtimingcheck.cpp), so this dump can never disagree with what the Timing-problems list actually surfaces.
//! `problemCount` is the exact count of navigator timing-problem entries (= scanScoreForBadTiming().size()) -- the headline
//! "Timing problems" number -- so an agent-tester can assert both positive (genuine errors still flagged) and negative
//! (pickup pairs excluded, with reason). Read-only; never mutates. Returns ok + hasScore=false (not an error) with no score
//! open, so an agent can poll it. Allowlisted dev/--test-only alongside the other reprise read tools.
struct TimingProblemsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/timing-problems");
    static const inline auto title = muse::MnemonicString("reprise", "Timing problems");
    static const inline auto description
        = muse::TranslatableString("reprise", "Read the per-measure Timing-problems worklist (flagged vs. excused pickups, with reason)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        bool hasScore = false;
        int problemCount = 0;     // total navigator timing-problem entries (scanScoreForBadTiming size) -- the header count
        int irregularCount = 0;   // measures whose actual length != nominal time signature (== number of rows)
        std::string rowsJson;     // JSON array (string) -- see rowsJson field doc for the per-row shape
    };

    using O = TimingProblemsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran (true even when no score is open)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "hasScore", &O::hasScore, "Whether a score is currently open" },
        muse::rcommand::Field{ "problemCount", &O::problemCount,
                               "Total Timing-problems entries the navigator would list (the header count that drops as problems are excused/fixed)" },
        muse::rcommand::Field{ "irregularCount", &O::irregularCount,
                               "Number of irregular measures (actual length != nominal time signature) -- the row count" },
        muse::rcommand::Field{ "rowsJson", &O::rowsJson,
                               "JSON array, one object per irregular measure: "
                               "[{measureNumber,measureIndex0,displayedMeasureNumber,ticks,timesig,flagged,kind,found,expected,"
                               "endBarlineType,nextRestatesTimeSig,exclusionReason}] where exclusionReason is one of "
                               "none|leading-pickup|completion-pair|final-bar|section-final (none ⇒ flagged). measureNumber is the "
                               "POSITIONAL 1-based number (pickup = 1); measureIndex0 is the 0-based positional key (pickup = 0); "
                               "displayedMeasureNumber is the EDITOR's number (excludes the pickup; pickup = 0). endBarlineType is "
                               "the measure's end barline (e.g. normal|double|end) and nextRestatesTimeSig whether the next measure "
                               "opens with a restated time signature -- the two signals that drive the section-final exclusion" },
    };
};

//! NOTE Reprise 0.33.0 dev MCP/API READ-ONLY query (MCP coverage for the correction-keypad Modify/Insert toggle): report the
//! keypad's current MODE and the live note-input state of the current score, so an agent-tester can confirm the toggle ENTERS
//! insert (insertMode + noteInputActive true, method TIMEWISE), LEAVES it on every exit path (all false), and never leaks
//! global note-input state. insertMode is derived from the score's own InputState (noteEntryMode && method == TIMEWISE) -- the
//! same truth the keypad view-model mirrors -- so it needs no QML model instance and is a pure read of the live score. Returns
//! ok + hasScore=false (not an error) with no score open, so an agent can poll it. Allowlisted dev/--test-only.
struct KeypadStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/keypad-state");
    static const inline auto title = muse::MnemonicString("reprise", "Keypad state");
    static const inline auto description
        = muse::TranslatableString("reprise", "Read the correction keypad's Modify/Insert mode and the live note-input state");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        bool hasScore = false;
        bool insertMode = false;        // note input active AND method == TIMEWISE (the keypad's Insert mode)
        bool noteInputActive = false;   // score inputState().noteEntryMode()
        std::string noteInputMethod;    // the active method name (empty when note input is off)
        bool canEdit = false;           // a note or rest is selected (the keypad's edit gate)
        bool hasSelection = false;      // any selection present
        // Reprise (0.34.0): the ARMED PEN (only meaningful in Insert mode; 0 / false otherwise). Read straight from the live
        // input state the ghost + a staff-click use, so an agent sees exactly what will be placed.
        int penDuration = 0;            // input duration code: 1=whole 2=half 4=quarter 8=eighth 16=16th 32=32nd 64=64th (0 if none)
        bool penIsRest = false;         // input state rest flag (the pen places a rest vs a pitched note)
        int penDots = 0;                // input duration dot count
    };

    using O = KeypadStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran (true even when no score is open)" },
        muse::rcommand::Field{ "hasScore", &O::hasScore, "Whether a score is currently open" },
        muse::rcommand::Field{ "insertMode", &O::insertMode,
                               "Whether the keypad is in Insert mode (note input active AND method is TIMEWISE)" },
        muse::rcommand::Field{ "noteInputActive", &O::noteInputActive, "Whether note input mode is currently active" },
        muse::rcommand::Field{ "noteInputMethod", &O::noteInputMethod,
                               "The active note-input method (timewise|by-note-name|by-duration|repitch|rhythm|realtime-auto|"
                               "realtime-manual|default|unknown); empty when note input is off" },
        muse::rcommand::Field{ "canEdit", &O::canEdit, "Whether a note or rest is selected (the keypad's edit gate)" },
        muse::rcommand::Field{ "hasSelection", &O::hasSelection, "Whether any selection is present" },
        muse::rcommand::Field{ "penDuration", &O::penDuration,
                               "Armed pen duration code (Insert mode): 1=whole 2=half 4=quarter 8=eighth 16=16th 32=32nd "
                               "64=64th; 0 when not in Insert mode" },
        muse::rcommand::Field{ "penIsRest", &O::penIsRest, "Whether the armed pen places a rest (Insert mode); false otherwise" },
        muse::rcommand::Field{ "penDots", &O::penDots, "Armed pen dot count (Insert mode); 0 otherwise" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool (MCP-coverage gap #2): the UNIFIED bad-timing-navigator action -- ONE clean
//! agent command for Fix (regularize) / Trim (to time signature) / Ignore / Restore / Collapse / Expand, so the
//! autonomous load->proof->verify loop no longer needs the split proofing-debug-regularize + proofing-debug-navigator
//! dev tools OR the REPRISE_TEST_MODE BadTimingNavigator.testTrim QML forwarder. Addressable TWO ways: by `measureIndex0`
//! (0-based POSITIONAL measure index, pickup = 0 -- the SAME key reprise.timing-problems reports per row, so a tester can
//! drive the exact bar it just read) OR by `row` (the navigator list row). Supply one; measureIndex0 wins if both are
//! given. SAFE-ONLY where it mutates, mirroring the model: `fix` extends an UNDER-full bar to its time signature filling
//! with rests (refused on an over-full/exactly-nominal bar); `trim` removes only an OVER-full bar's excess [nominal-end..
//! measure-end). `fix` runs the measure-positional adjustToLen path directly (panel-INDEPENDENT -- works even if the
//! proofing panel is not loaded); `trim`/`ignore`/`restore`/`collapse`/`expand` drive the LIVE BadTimingNavigatorModel by
//! meta-call (so the navigator panel must be open, and the addressed row must exist). Undo-safe where it mutates. Runs on
//! the Qt GUI thread. ok=false + error on no score / unknown action / out-of-range / panel-not-open / unresolvable row.
struct NavigatorActionCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/navigator-action");
    static const inline auto title = muse::MnemonicString("reprise", "Navigator action");
    static const inline auto description
        = muse::TranslatableString("reprise", "Drive a bad-timing navigator action (fix/trim/ignore/restore/collapse/expand) by measure index or row");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string action;       // required: fix | trim | ignore | restore | collapse | expand
    int measureIndex0 = -1;   // 0-based POSITIONAL measure index (pickup = 0); -1 = address by row instead
    int row = -1;             // navigator list row (0-based); used only when measureIndex0 < 0

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "action", &NavigatorActionCommand::action,
                               "What to do: 'fix' (regularize an under-full bar) | 'trim' (trim an over-full bar) | 'ignore' | "
                               "'restore' | 'collapse' | 'expand'",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "measureIndex0", &NavigatorActionCommand::measureIndex0,
                               "0-based POSITIONAL measure index (pickup = 0; the key reprise.timing-problems reports). "
                               "-1 to address by row instead (optional; default -1)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "row", &NavigatorActionCommand::row,
                               "Navigator list row, 0-based (used only when measureIndex0 < 0) (optional; default -1)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        bool applied = false;     // whether the action actually changed state (e.g. fix refused on a non-under-full bar -> false)
        std::string action;
        int measureIndex0 = -1;   // the resolved positional measure index the action hit (-1 if unresolved)
        int row = -1;             // the resolved navigator row the action hit (-1 for the panel-independent fix path)
        std::string before;       // fix/trim: the measure's actual length before, as a fraction
        std::string after;        // fix/trim: the measure's actual length after
        std::string timesig;      // fix/trim: the measure's nominal time signature
        int count = 0;            // navigator total records after the action (active + ignored; 0 if panel not open)
        int activeCount = 0;      // navigator active (non-ignored) record count after the action -- the header badge N
        int problemCount = 0;     // scanScoreForBadTiming size after the action -- the headline Timing-problems count
        std::string error;
    };

    using O = NavigatorActionCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the action resolved + ran (a score exists, action known, target resolved)" },
        muse::rcommand::Field{ "applied", &O::applied, "Whether state actually changed (fix/trim refuse a non-matching bar -> false)" },
        muse::rcommand::Field{ "action", &O::action, "The requested action (echoed back)" },
        muse::rcommand::Field{ "measureIndex0", &O::measureIndex0, "The resolved positional measure index the action hit (-1 if unresolved)" },
        muse::rcommand::Field{ "row", &O::row, "The resolved navigator list row (-1 for the panel-independent fix path)" },
        muse::rcommand::Field{ "before", &O::before, "fix/trim: the measure's actual length before, as a fraction (empty otherwise)" },
        muse::rcommand::Field{ "after", &O::after, "fix/trim: the measure's actual length after (empty otherwise)" },
        muse::rcommand::Field{ "timesig", &O::timesig, "fix/trim: the measure's nominal time signature (empty otherwise)" },
        muse::rcommand::Field{ "count", &O::count, "Navigator total records after the action (active + ignored; 0 if panel not open)" },
        muse::rcommand::Field{ "activeCount", &O::activeCount, "Navigator active (non-ignored) record count after the action" },
        muse::rcommand::Field{ "problemCount", &O::problemCount, "scanScoreForBadTiming size after the action (the headline count)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool (MCP-coverage gap #3a): the UNIFIED Correction-keypad action -- a CURATED keypad
//! vocabulary mapped to the EXACT note-entry command-ids a keypad-button click dispatches, so the autonomous proof loop can
//! correct a selection WITHOUT the REPRISE_TEST_MODE CorrectionKeypad.testDispatch / testRemoveBeats forwarders. Drives the
//! LIVE CorrectionKeypadModel (it self-registers with IProofingViewControl on init(), the same idiom the navigator/confirm
//! models use), so the Correction keypad tab must be loaded. GATED on the SAME guards the pad enforces: every EDITING action
//! (durations/dot/tie/accidentals/triplet/tuplet-dialog/voices, and 'rest' in Modify mode) requires canEdit (a note or rest
//! selected) so a call can NEVER fall into muse's "nothing selected -> auto-start note-input" trap; 'remove-beats' requires
//! canRemoveBeats (a within-measure selection). The Insert-pen actions ('insert-on'/'insert-off'/'pen-rest'/'place') are NOT
//! gated on canEdit (Insert is enterable with no selection). Because the keypad dispatches through ICommandDispatcher, the
//! effect is QUEUED (runs after this handler returns) -- so `applied` means "dispatched", and the agent confirms the result
//! with a follow-up state query (reprise.select / score.get-selection / reprise.timing-problems). ok=false + error when the
//! keypad is not open, the action is unknown, or a gate is closed.
struct KeypadActionCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/keypad-action");
    static const inline auto title = muse::MnemonicString("reprise", "Keypad action");
    static const inline auto description
        = muse::TranslatableString("reprise", "Drive a correction-keypad action (duration/dot/rest/tie/accidental/tuplet/voice/remove-beats/insert pen)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string action;    // required: see the field doc for the full curated vocabulary

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "action", &KeypadActionCommand::action,
                               "One of: dur-whole|dur-half|dur-quarter|dur-eighth|dur-16th|dur-32nd (set duration); dot "
                               "(toggle single dot); rest (toggle rest in Modify, arm/disarm the pen rest in Insert); tie; "
                               "flat|natural|sharp|dflat|dsharp (accidental); triplet; tuplet-dialog; voice-1|voice-2|voice-3|"
                               "voice-4; remove-beats; insert-on|insert-off (Modify/Insert toggle); pen-rest (arm/disarm pen "
                               "rest in Insert); place (drop the armed pen at the input cursor, Insert mode)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        bool applied = false;          // whether the action was dispatched/driven (gate open)
        std::string action;
        std::string command;           // the muse command-id dispatched (empty for the non-dispatch actions)
        bool canEdit = false;          // the keypad gate state at call time
        bool canRemoveBeats = false;
        bool insertMode = false;       // whether the keypad was in Insert mode at call time
        std::string error;
    };

    using O = KeypadActionCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the keypad was open + the action known (the gate state is in canEdit/canRemoveBeats)" },
        muse::rcommand::Field{ "applied", &O::applied, "Whether the action was dispatched/driven (false when a required gate was closed)" },
        muse::rcommand::Field{ "action", &O::action, "The requested action (echoed back)" },
        muse::rcommand::Field{ "command", &O::command, "The muse command-id dispatched (empty for insert-on/off/pen-rest/place/remove-beats)" },
        muse::rcommand::Field{ "canEdit", &O::canEdit, "The keypad edit gate at call time (a note or rest is selected)" },
        muse::rcommand::Field{ "canRemoveBeats", &O::canRemoveBeats, "The remove-beats gate at call time (a within-measure selection)" },
        muse::rcommand::Field{ "insertMode", &O::insertMode, "Whether the keypad was in Insert mode at call time" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool (MCP-coverage gap #4a): make a MUSICALLY-ADDRESSED selection, so the proof loop can
//! set up a selection for keypad-action without note-ordinal addressing (proofing-debug-select-note picks the Nth note in tick
//! order; this picks by beat/staff/voice). With no `beat`, selects the WHOLE measure (a range) -- or the measure range
//! [measure..measureEnd] when measureEnd is given. With a `beat` (1-based, in the measure's time-signature beat unit -- e.g.
//! beat 3 in 4/4 = the third quarter), selects the chord/rest sounding at that beat on the given staff/voice (SINGLE). Then it
//! reads the resulting selection back RICH -- the primary element's type, positional measureIndex0, editor-displayed number,
//! beat, staff, voice, isRest, durationType, dots and absolute tick, plus a range's span -- so a tester can confirm EXACTLY
//! what got selected (gap #4b, without leaning on the thinner score.get-selection). Runs on the Qt GUI thread. ok=false + error
//! on no score / out-of-range measure / no chord-rest at that beat+staff+voice.
struct SelectCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/select");
    static const inline auto title = muse::MnemonicString("reprise", "Select");
    static const inline auto description
        = muse::TranslatableString("reprise", "Make a musical selection by measure (and optional beat/staff/voice or measure range) and read it back");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    int measure = 0;        // required: 0-based POSITIONAL measure index (pickup = 0)
    int measureEnd = -1;    // optional: end measure for a measure-range select (>= measure); -1 = single measure
    int beat = -1;          // optional: 1-based beat in the timesig beat unit; -1 = whole measure (not a single CR)
    int staff = 0;          // optional: 0-based staff index (default 0)
    int voice = -1;         // optional: 0-based voice; -1 = first voice that has a chord/rest at the beat

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "measure", &SelectCommand::measure,
                               "0-based POSITIONAL measure index to select in (pickup/anacrusis = 0)",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "measureEnd", &SelectCommand::measureEnd,
                               "End measure for a measure-RANGE select, 0-based (>= measure). -1 = single measure (optional; default -1)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "beat", &SelectCommand::beat,
                               "1-based beat in the measure's time-signature beat unit (e.g. 3 in 4/4 = the 3rd quarter). "
                               "-1 = select the whole measure instead of one chord/rest (optional; default -1)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "staff", &SelectCommand::staff,
                               "0-based staff index (optional; default 0)", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "voice", &SelectCommand::voice,
                               "0-based voice; -1 = first voice with a chord/rest at the beat (optional; default -1)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        bool found = false;
        std::string error;
        std::string state;             // "none" | "single" | "range" | "list"
        int elementCount = 0;
        //! The PRIMARY selected element (the single CR, or a range's start CR): the rich read-back a tester asserts against.
        std::string type;              // the element's type name (e.g. "Chord" / "Rest")
        int measureIndex0 = -1;        // positional measure index of the primary element (pickup = 0)
        int displayedMeasureNumber = 0;// editor-displayed number (excludes a leading pickup; pickup = 0)
        int beat = -1;                 // resolved 1-based beat of the primary CR (-1 if not a single CR / off a beat boundary)
        std::string beatInMeasure;     // the primary CR's rtick within the measure, as a fraction (e.g. "1/2")
        int staff = -1;
        int voice = -1;
        bool isRest = false;
        std::string durationType;      // "whole" | "half" | "quarter" | "eighth" | "16th" | "32nd" | "64th" | "measure" | ...
        int dots = 0;
        std::string tick;              // the primary CR's ABSOLUTE tick, as a fraction
        //! Range-only: the span + end measure.
        int spanTicks = 0;             // (tickEnd - tickStart) in MuseScore ticks (range only; 0 otherwise)
        int endMeasureIndex0 = -1;     // positional index of the range's end measure (range only; -1 otherwise)
    };

    using O = SelectCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the selection was made (score open, measure in range, a CR found for a beat)" },
        muse::rcommand::Field{ "found", &O::found, "Whether the requested target resolved to a selectable element" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "state", &O::state, "Resulting selection state: none | single | range | list" },
        muse::rcommand::Field{ "elementCount", &O::elementCount, "Number of selected elements" },
        muse::rcommand::Field{ "type", &O::type, "Primary selected element's type name (e.g. Chord / Rest)" },
        muse::rcommand::Field{ "measureIndex0", &O::measureIndex0, "Positional measure index of the primary element (pickup = 0)" },
        muse::rcommand::Field{ "displayedMeasureNumber", &O::displayedMeasureNumber, "Editor-displayed measure number (excludes a leading pickup; pickup = 0)" },
        muse::rcommand::Field{ "beat", &O::beat, "Resolved 1-based beat of the primary chord/rest (-1 when not a single CR / off a beat)" },
        muse::rcommand::Field{ "beatInMeasure", &O::beatInMeasure, "The primary chord/rest's rtick within its measure, as a fraction" },
        muse::rcommand::Field{ "staff", &O::staff, "Primary element's 0-based staff index" },
        muse::rcommand::Field{ "voice", &O::voice, "Primary element's 0-based voice" },
        muse::rcommand::Field{ "isRest", &O::isRest, "Whether the primary element is a rest" },
        muse::rcommand::Field{ "durationType", &O::durationType, "Primary chord/rest's duration type (whole/half/quarter/eighth/16th/32nd/64th/measure/...)" },
        muse::rcommand::Field{ "dots", &O::dots, "Primary chord/rest's augmentation-dot count" },
        muse::rcommand::Field{ "tick", &O::tick, "Primary chord/rest's ABSOLUTE tick, as a fraction" },
        muse::rcommand::Field{ "spanTicks", &O::spanTicks, "Range only: (tickEnd - tickStart) in MuseScore ticks (0 for a single selection)" },
        muse::rcommand::Field{ "endMeasureIndex0", &O::endMeasureIndex0, "Range only: positional index of the range's end measure (-1 for a single selection)" },
    };
};

//! NOTE Reprise dev MCP/API READ-ONLY query (MCP-coverage gap #5): per-measure ACTUAL-vs-NOMINAL ticks for EVERY measure.
//! reprise.timing-problems lists ONLY irregular measures, so it can report a problem's absence (the row disappears when a bar
//! becomes regular) but NOT a POSITIVE per-measure length -- a tester cannot read "measure 5 is now exactly 4/4 (1920 ticks)".
//! This dumps all measures (index0 positional pickup=0, editor-displayed number, actual length, nominal time signature, both as
//! fraction + raw tick count, the signed tick delta, and the irregular/flagged pair from the SAME irregularExclusionReason the
//! navigator uses) so a fix/trim can be confirmed to have produced the EXACT expected length. Named score.* to group with
//! score.get-counts / score.get-health. Pure read; never mutates. ok + hasScore=false (not an error) with no score open.
struct MeasureTicksCommand {
    static const inline auto id = muse::rcommand::Command("command://score/measure-ticks");
    static const inline auto title = muse::MnemonicString("score", "Measure ticks");
    static const inline auto description
        = muse::TranslatableString("score", "Per-measure actual-vs-nominal ticks for every measure (positive length confirmation)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        bool hasScore = false;
        int measureCount = 0;
        std::string measuresJson;      // JSON array (string) -- see the field doc for the per-measure shape
    };

    using O = MeasureTicksCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran (true even when no score is open)" },
        muse::rcommand::Field{ "hasScore", &O::hasScore, "Whether a score is currently open" },
        muse::rcommand::Field{ "measureCount", &O::measureCount, "Number of measures (the row count)" },
        muse::rcommand::Field{ "measuresJson", &O::measuresJson,
                               "JSON array, one object per measure: "
                               "[{measureIndex0,displayedMeasureNumber,actualTicks,nominalTicks,actualTickCount,nominalTickCount,"
                               "delta,irregular,flagged,exclusionReason}] where measureIndex0 is the 0-based positional key "
                               "(pickup = 0); displayedMeasureNumber excludes a leading pickup (pickup = 0); actualTicks/nominalTicks "
                               "are fraction strings; actualTickCount/nominalTickCount are raw MuseScore ticks; delta = actual - nominal "
                               "ticks; irregular = actualTicks != nominalTicks; flagged = irregular AND not excused; exclusionReason is "
                               "none|leading-pickup|completion-pair|final-bar|section-final" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool: navigate the app shell to a named screen IN-PROCESS, with no foreground
//! activation and no synthetic mouse input (the Firefox-bridge model). The handler runs synchronously on the Qt GUI
//! thread (the same dispatch path the capture tools use), calling interactive()->open(UriQuery(...)) for the resolved
//! target: "scans"/"plugins"/"learn" open the Home page at that section, "home" opens the Home page (default section
//! scores), "notation" opens the notation/score page. An unknown target carries ok=false + an error naming the valid
//! targets, so a headless agent always receives structured ok/page/error output.
struct NavigateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/navigate");
    static const inline auto title = muse::MnemonicString("reprise", "Navigate");
    static const inline auto description = muse::TranslatableString("reprise", "Navigate the app shell to a named screen in-process");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string target;    // required: "scans" | "plugins" | "learn" | "home" | "notation"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &NavigateCommand::target,
                               "Screen to open: 'scans', 'plugins', 'learn', 'home' or 'notation'",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string page;
        std::string error;
    };

    using O = NavigateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether navigation succeeded" },
        muse::rcommand::Field{ "page", &O::page, "The resolved target/URI that was opened (empty on failure)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise read-only MCP/API diagnostic (0.19.5): report which of Reprise's four fork dialog URIs are currently open
//! on the interactive stack (options / progress / error / confirm), plus the topmost window's class / title / visibility.
//! Lets a headless agent SEE a modal (the post-import Confirm especially) BEFORE it blindly fires a second import-pdf /
//! project-open that would spawn a detached window -- the companion read to get-import-progress's confirmActive. Also
//! surfaces a native/non-QQuickWindow top window (its class != a QQuickWindow), so a widget dialog the QQuickWindow capture
//! path cannot grab is still reported as present. Runs synchronously on the Qt GUI thread. Read-only (opens nothing).
struct ListDialogsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/list-dialogs");
    static const inline auto title = muse::MnemonicString("reprise", "List dialogs");
    static const inline auto description = muse::TranslatableString("reprise", "Report which Reprise fork dialogs are open and the top window");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        bool optionsOpen = false;     // musescore://reprise/importpdf/options
        bool progressOpen = false;    // musescore://reprise/importpdf/progress
        bool errorOpen = false;       // musescore://reprise/importpdf/error
        bool confirmOpen = false;     // musescore://reprise/importpdf/confirm
        bool confirmActive = false;   // the import snapshot's modal guard (mirrors get-import-progress)
        std::string topWindowClass;   // QObject className of the top window (empty if none)
        std::string topWindowTitle;   // the top window's title
        bool topWindowVisible = false;
        bool topIsMainWindow = false; // true when the top window IS the main application window (no dialog layered above)
        std::string error;
    };

    using O = ListDialogsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query succeeded" },
        muse::rcommand::Field{ "optionsOpen", &O::optionsOpen, "Whether the Import-Scan options dialog is open" },
        muse::rcommand::Field{ "progressOpen", &O::progressOpen, "Whether the recognition progress popup is open" },
        muse::rcommand::Field{ "errorOpen", &O::errorOpen, "Whether the Recognition-failed dialog is open" },
        muse::rcommand::Field{ "confirmOpen", &O::confirmOpen, "Whether the post-import Confirm dialog is open" },
        muse::rcommand::Field{ "confirmActive", &O::confirmActive, "The import snapshot's Confirm modal guard (mirrors get-import-progress)" },
        muse::rcommand::Field{ "topWindowClass", &O::topWindowClass, "QObject class name of the topmost window (empty if none)" },
        muse::rcommand::Field{ "topWindowTitle", &O::topWindowTitle, "Title of the topmost window" },
        muse::rcommand::Field{ "topWindowVisible", &O::topWindowVisible, "Whether the topmost window is visible" },
        muse::rcommand::Field{ "topIsMainWindow", &O::topIsMainWindow, "Whether the topmost window is the main application window" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for the post-import "Confirm the basics" dialog: set ONE editable field on the LIVE
//! dialog's view-model, so a headless agent can correct a detected basic (Title/Composer/time/key/tempo/pickup/credits) or switch
//! tabs without a synthetic click. The handler reaches the transient QML-instantiated ImportConfirmModel through
//! IProofingViewControl (it self-registers on load()) and drives the named Q_PROPERTY via the Qt property system -- the identical
//! idiom proofing-debug-set-zoom uses for userZoom, with no concrete-type coupling. `field` is the model property name:
//! "title" | "composer" | "subtitle" | "arranger" | "lyricist" | "translator" | "copyright" | "timeSignature" ("N/D") |
//! "keyAccidentals" (-7..+7) | "tempo" (word) | "tempoBpm" | "tempoNoteIndex" (0=quarter..5=dotted half) | "pickup" (true/false) |
//! "pickupBeats" ("N/D") | "tab" (alias "currentTab", 0=Common/1=Uncommon/2=Instrument Names). `value` is the new value as a STRING
//! (parsed to the property's real type: int/bool/string). It only edits the dialog's pending values; nothing is written to the score
//! until dismiss-dialog{apply:true} (= Save and Continue). Marked ReadOnly (like set-zoom) so it is allowlisted with the other dev
//! tools -- it changes a view-model property, not the document. ok=false + error when the Confirm dialog is not open, the field is
//! unknown, or the value cannot be parsed to that field's type.
struct ConfirmSetFieldCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/confirm-set-field");
    static const inline auto title = muse::MnemonicString("reprise", "Confirm set field");
    static const inline auto description
        = muse::TranslatableString("reprise", "Set one field on the live post-import Confirm dialog");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string field;     // required: the model property name (see the header note), or "tab"/"currentTab"
    std::string value;     // required: the new value as a string (parsed to the field's int/bool/string type)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "field", &ConfirmSetFieldCommand::field,
                               "Field to set: title|composer|subtitle|arranger|lyricist|translator|copyright|timeSignature|"
                               "keyAccidentals|tempo|tempoBpm|tempoNoteIndex|pickup|pickupBeats|tab; OR a per-part staff name on "
                               "the Instrument Names tab: partLongName:<row> (the \"Staff name\") or partShortName:<row> (the "
                               "\"Short name\"), 0-based row; an empty value clears the short name",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "value", &ConfirmSetFieldCommand::value,
                               "New value as a string (parsed to the field's type: int for keyAccidentals/tempoBpm/tempoNoteIndex/"
                               "tab, true/false for pickup, otherwise text)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string field;
        std::string value;     // the value read back from the model after the set (the applied value)
        std::string error;
    };

    using O = ConfirmSetFieldCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the field was set (the Confirm dialog is open, field known, value parsed)" },
        muse::rcommand::Field{ "field", &O::field, "The requested field (echoed back)" },
        muse::rcommand::Field{ "value", &O::value, "The value read back from the model after the set (the applied value)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise read-only MCP/API query: read the LIVE post-import Confirm dialog's current field values + state, so a headless
//! agent can verify what the dialog shows (and what a confirm-set-field edit left it at) without a screenshot. Reaches the
//! transient ImportConfirmModel through IProofingViewControl (it self-registers on load()); hasModel=false when no Confirm dialog
//! is open (every field is then left at its default + the error names it). confirmActive mirrors get-import-progress's modal guard.
struct ConfirmGetStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/confirm-get-state");
    static const inline auto title = muse::MnemonicString("reprise", "Confirm get state");
    static const inline auto description
        = muse::TranslatableString("reprise", "Read the live post-import Confirm dialog's current field values");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        bool hasModel = false;       // whether a live Confirm dialog is registered (open)
        bool confirmActive = false;  // the import snapshot's modal guard (mirrors get-import-progress)
        bool hasScore = false;       // the model read a current score on load()
        int currentTab = 0;
        std::string title;
        std::string composer;
        std::string subtitle;
        std::string arranger;
        std::string lyricist;
        std::string translator;
        std::string copyright;
        std::string timeSignature;
        int keyAccidentals = 0;
        std::string tempo;
        int tempoBpm = 0;
        int tempoNoteIndex = 0;
        bool pickup = false;
        std::string pickupBeats;
        std::string error;
    };

    using O = ConfirmGetStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran (always true; read hasModel for dialog presence)" },
        muse::rcommand::Field{ "hasModel", &O::hasModel, "Whether a live Confirm dialog is open (its view-model is registered)" },
        muse::rcommand::Field{ "confirmActive", &O::confirmActive, "The import snapshot's Confirm modal guard (mirrors get-import-progress)" },
        muse::rcommand::Field{ "hasScore", &O::hasScore, "Whether the model read a current score on load()" },
        muse::rcommand::Field{ "currentTab", &O::currentTab, "Active tab: 0=Basic, 1=Uncommon, 2=Instrument Names" },
        muse::rcommand::Field{ "title", &O::title, "Title field" },
        muse::rcommand::Field{ "composer", &O::composer, "Composer field" },
        muse::rcommand::Field{ "subtitle", &O::subtitle, "Subtitle field (may be multi-line)" },
        muse::rcommand::Field{ "arranger", &O::arranger, "Arranger field" },
        muse::rcommand::Field{ "lyricist", &O::lyricist, "Lyricist field" },
        muse::rcommand::Field{ "translator", &O::translator, "Translator field" },
        muse::rcommand::Field{ "copyright", &O::copyright, "Copyright field" },
        muse::rcommand::Field{ "timeSignature", &O::timeSignature, "Initial time signature as 'N/D'" },
        muse::rcommand::Field{ "keyAccidentals", &O::keyAccidentals, "Initial key signature as the signed accidental count (-7..+7)" },
        muse::rcommand::Field{ "tempo", &O::tempo, "Tempo word (e.g. 'Allegro')" },
        muse::rcommand::Field{ "tempoBpm", &O::tempoBpm, "Metronome BPM (0 = no metronome)" },
        muse::rcommand::Field{ "tempoNoteIndex", &O::tempoNoteIndex, "Metronome note value (0=quarter..5=dotted half)" },
        muse::rcommand::Field{ "pickup", &O::pickup, "Whether the first measure is a pickup/anacrusis" },
        muse::rcommand::Field{ "pickupBeats", &O::pickupBeats, "Pickup length as a 'N/D' fraction (meaningful only when pickup)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success; names 'no Confirm dialog open' when hasModel is false)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool: DISMISS the LIVE post-import "Confirm the basics" dialog the SAFE way, so a headless
//! agent can resolve the modal (it blocks a second import/open) without a synthetic click AND without stranding state. It NEVER
//! bare-closes the window (that would leave the snapshot's confirmActive guard stuck true AND discard in-progress edits -- exactly
//! what capture-confirm-dialog refuses to do). Instead it invokes the model's own release path by meta-call: apply=true ->
//! applyAndContinue() (applies the edits + re-saves the .repr + re-prepends the recent card, Save and Continue), apply=false ->
//! cancel() (discard, release the guard). Then it closes + settles the confirm window (the same forceCloseAndSettle teardown the
//! button's root.hide() triggers) -- safe now because the guard is already released and edits handled. ok=false + error when no
//! Confirm dialog is open. NOT ReadOnly (apply=true writes + saves the score); allowlisted alongside the other dev tools.
struct DismissDialogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/dismiss-dialog");
    static const inline auto title = muse::MnemonicString("reprise", "Dismiss dialog");
    static const inline auto description
        = muse::TranslatableString("reprise", "Dismiss the live post-import Confirm dialog (apply = Save and Continue, else Cancel)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    bool apply = false;    // required: true -> applyAndContinue() (save+apply), false -> cancel() (discard)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "apply", &DismissDialogCommand::apply,
                               "true = Save and Continue (applyAndContinue: apply edits + re-save); false = Cancel (discard)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        bool applied = false;  // true when apply was requested and the apply path (applyAndContinue) ran
        std::string error;
    };

    using O = DismissDialogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether a live Confirm dialog was found and dismissed" },
        muse::rcommand::Field{ "applied", &O::applied, "Whether the apply path (applyAndContinue -> save) ran (true only when apply was requested)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise 0.35.1 read-only MCP/API query for the GENERIC reusable branded confirm dialog (RepriseConfirmDialog -- distinct
//! from the post-import "Confirm the basics" dialog that confirm-get-state/confirm-set-field drive). Reads the LIVE dialog's
//! title + message + buttons so a headless agent can verify what a confirmation shows (and which button is the default /
//! destructive) before invoking one, without a screenshot. Reaches the transient RepriseConfirmDialogModel through
//! IProofingViewControl::confirmDialogModel() (it self-registers on load()); hasModel=false when no generic confirm dialog is open.
struct ConfirmDialogGetStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/confirm-dialog-get-state");
    static const inline auto title = muse::MnemonicString("reprise", "Confirm dialog get state");
    static const inline auto description
        = muse::TranslatableString("reprise", "Read the live reusable branded confirm dialog's title, message and buttons");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        bool hasModel = false;      // whether a live generic confirm dialog is registered (open)
        std::string title;
        std::string message;
        std::string buttonsJson;    // JSON array (string) -- see the field doc for the per-button shape
        std::string error;
    };

    using O = ConfirmDialogGetStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran (always true; read hasModel for dialog presence)" },
        muse::rcommand::Field{ "hasModel", &O::hasModel, "Whether a live generic confirm dialog is open (its view-model is registered)" },
        muse::rcommand::Field{ "title", &O::title, "The dialog title" },
        muse::rcommand::Field{ "message", &O::message, "The dialog body message" },
        muse::rcommand::Field{ "buttonsJson", &O::buttonsJson,
                               "JSON array of buttons in footer order: [{id,label,isDefault,isDestructive}]; pass an id to "
                               "confirm-dialog-invoke to choose that button" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success; names 'no confirm dialog open' when hasModel is false)" },
    };
};

//! NOTE Reprise 0.35.1 MCP/API "drive" tool for the GENERIC reusable branded confirm dialog (RepriseConfirmDialog). Choose a
//! button BY ID (as confirm-dialog-get-state reports them): resolves the live RepriseConfirmDialogModel through
//! IProofingViewControl::confirmDialogModel() and invokes its invoke(buttonId) by meta-call -- running that button's bound C++
//! action (e.g. the re-import collision's Save-as-new-copy / Replace / Cancel) -- then closes + settles the dialog window, the
//! same safe teardown the QML button's root.hide() reaches. NEVER a bare window-close (that would leave the action un-run). NOT
//! ReadOnly (a button's action may write/save the document). ok=false + error when no generic confirm dialog is open. An unknown
//! id still closes the dialog (its invoke() is a safe no-op for an unknown id).
struct ConfirmDialogInvokeCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/confirm-dialog-invoke");
    static const inline auto title = muse::MnemonicString("reprise", "Confirm dialog invoke");
    static const inline auto description
        = muse::TranslatableString("reprise", "Choose a button (by id) on the live reusable branded confirm dialog");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string buttonId;    // required: the button id to invoke (from confirm-dialog-get-state's buttonsJson)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "buttonId", &ConfirmDialogInvokeCommand::buttonId,
                               "The id of the button to choose (as reported by confirm-dialog-get-state's buttonsJson)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string buttonId;    // the requested id (echoed back)
        std::string error;
    };

    using O = ConfirmDialogInvokeCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether a live generic confirm dialog was found and the button invoked" },
        muse::rcommand::Field{ "buttonId", &O::buttonId, "The requested button id (echoed back)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API "drive" tool for muse's STANDARD modal dialog (muse://interactive/standard -- the Save / Don't save /
//! Cancel prompt raised when closing a DIRTY project, and every other IInteractive::warning/question/info/error dialog). The
//! headless --test window cannot be answered by the synthetic send-mouse / send-key a real click uses (keynav sticks on the default
//! button), so this answers the dialog PROGRAMMATICALLY through its OWN result mechanism -- exactly as a button click does -- never
//! by synthetic input. It resolves the live StandardDialog as the QObject parent of interactive()->topWindow() (muse's WindowView
//! owns its QQuickView as a child and registers THAT as the top window), OBSERVES its buttons (returned in buttonsJson), and -- when
//! a `role` is given -- INVOKES one by setting the dialog's `ret` to { errcode:0, value:{ buttonId, showAgain:true }} then calling
//! hide(), the identical path StandardDialogPanel.onClicked runs, which resolves the pending warning()/question() promise with that
//! button. `role` is a SEMANTIC button name (save | dontSave | cancel | ok | discard | yes | no | close | continue | apply | retry |
//! ignore), matched to the dialog's buttons by muse IInteractive::Button id; an EMPTY role OBSERVES only (invokes nothing). Dev-only:
//! REFUSES (ok=false) outside REPRISE_TEST_MODE. found=false when no standard dialog is open; error when the requested role is
//! unknown or is not among the dialog's buttons. Allowlisted (mcpcuration.h) alongside the other dev dialog-drive tools.
struct AnswerStandardDialogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/answer-standard-dialog");
    static const inline auto title = muse::MnemonicString("reprise", "Answer standard dialog");
    static const inline auto description
        = muse::TranslatableString("reprise", "Observe and answer muse's standard Save/Don't-save/Cancel (etc.) dialog by button role");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string role;   // optional: save|dontSave|cancel|ok|discard|yes|no|close|continue|apply|retry|ignore; empty = observe only

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "role", &AnswerStandardDialogCommand::role,
                               "Semantic button to invoke: save | dontSave | cancel | ok | discard | yes | no | close | continue | "
                               "apply | retry | ignore. Empty = observe the buttons (buttonsJson) without invoking any "
                               "(optional; default empty)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        bool found = false;       // whether a muse standard dialog was open (the top window is a StandardDialog)
        bool invoked = false;     // whether a button was invoked (false when role was empty / observe-only)
        int buttonId = -1;        // the muse Button id invoked (IInteractive::Button int), -1 if none
        std::string role;         // the requested role (echoed back)
        std::string dialogTitle;  // the dialog's window title (context)
        std::string buttonsJson;  // JSON array of the observed buttons: [{buttonId,text,role,isAccent,isDefault}]
        std::string error;
    };

    using O = AnswerStandardDialogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the requested operation succeeded: a dialog was observed (empty role) or a "
                               "button was invoked (role given). false (with found/buttonsJson still set) when the role is unknown "
                               "or absent, or (found=false) when no standard dialog is open" },
        muse::rcommand::Field{ "found", &O::found, "Whether a muse standard dialog is open (the top window is a StandardDialog)" },
        muse::rcommand::Field{ "invoked", &O::invoked, "Whether a button was invoked (false for an empty/observe-only role)" },
        muse::rcommand::Field{ "buttonId", &O::buttonId, "The muse Button id invoked (IInteractive::Button int; -1 if none)" },
        muse::rcommand::Field{ "role", &O::role, "The requested role (echoed back)" },
        muse::rcommand::Field{ "dialogTitle", &O::dialogTitle, "The dialog's window title" },
        muse::rcommand::Field{ "buttonsJson", &O::buttonsJson,
                               "JSON array of the dialog's buttons in footer order: [{buttonId,text,role,isAccent,isDefault}] "
                               "(role is muse's ButtonRole int; buttonId is the IInteractive::Button int to pass as `role`'s target)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success; names 'no standard dialog open' when found is false)" },
    };
};

//! NOTE Reprise 0.20.0 dev-only MCP/API hook (gated to REPRISE_TEST_MODE): submit a feedback report END-TO-END through the
//! LIVE IFeedbackSubmitService with the given canned field values, so a headless --test run can exercise the real multipart
//! round-trip (and the pre-send DIAG) against the feedback endpoint WITHOUT the native file picker + on-screen dialog (those
//! are the user's check). This is NOT a user-facing action: the handler REFUSES (ok=false) unless REPRISE_TEST_MODE is set.
//! It builds a FeedbackSubmission from the args, captures ts at "open" `openedMsAgo` milliseconds in the past (so the server's
//! >=3s-since-open guard passes without a real wait), lets the service fill the auto-context (appVersion/userAgent/log tail),
//! and returns the parsed issueId plus the field-by-field DIAG. Allowlisted (mcpcuration.h) so the harness can dispatch it.
//! 0.20.1 (Phase 2) adds two offline-queue test levers so the queued-while-offline -> drained-on-retry path is headless-
//! verifiable WITHOUT physically disconnecting: `forceQueue` POSTs to an UNREACHABLE URL so submit() fails transiently, then
//! ENQUEUES the report (one folder under <userAppDataPath>/feedback_queue), exactly as the live dialog does when offline;
//! `drain` re-POSTs every queued report to the REAL endpoint and deletes each on success. The output reports the queue state
//! (pendingBefore/pendingAfter), the new queued id, the queue dir, and a folder-contents listing (queueDiag).
struct FeedbackTestSubmitCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/feedback-test-submit");
    static const inline auto title = muse::MnemonicString("reprise", "Feedback test submit");
    static const inline auto description
        = muse::TranslatableString("reprise", "Dev-only: submit a canned feedback report through the live submit service (--test gated)");
    static const inline auto availabilities = muse::rcommand::Availability::API;

    std::string type;          // "bug" (default when empty) | "suggestion"
    std::string subject;
    std::string descriptionText;   // the wire field is "description"; the member is renamed to avoid the static `description`
    std::string severity;      // bug only: low | medium | high | critical
    std::string steps;         // bug only: folded into description under a "Steps to reproduce:" heading
    std::string pageUrl;       // optional: overrides the auto-read current view URI
    bool attachLog = false;    // bug: attach the recent log tail to prove multipart file upload
    int openedMsAgo = 4000;    // how long "ago" the dialog was opened (>=3000 to pass the server guard; default 4000)
    bool forceQueue = false;   // Phase 2: POST to an unreachable URL so the submit fails transiently, then ENQUEUE it offline
    bool drain = false;        // Phase 2: drain the offline queue (re-POST each queued report to the real endpoint)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "type", &FeedbackTestSubmitCommand::type,
                               "'bug' (default) or 'suggestion'", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "subject", &FeedbackTestSubmitCommand::subject,
                               "The report subject", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "description", &FeedbackTestSubmitCommand::descriptionText,
                               "The report description", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "severity", &FeedbackTestSubmitCommand::severity,
                               "Bug only: low | medium | high | critical", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "steps", &FeedbackTestSubmitCommand::steps,
                               "Bug only: steps to reproduce (folded into description under a heading)", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "pageUrl", &FeedbackTestSubmitCommand::pageUrl,
                               "Optional: override the auto-read current view URI", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "attachLog", &FeedbackTestSubmitCommand::attachLog,
                               "Bug: attach the recent log tail (default false)", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "openedMsAgo", &FeedbackTestSubmitCommand::openedMsAgo,
                               "How many ms ago the dialog 'opened' (>=3000 to pass the server guard; default 4000)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "forceQueue", &FeedbackTestSubmitCommand::forceQueue,
                               "Phase 2: force a transient network failure (unreachable URL) so the submit is SAVED to the offline queue (default false)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "drain", &FeedbackTestSubmitCommand::drain,
                               "Phase 2: drain the offline queue (re-POST every queued report to the real endpoint) (default false)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        bool submitted = false;
        int issueId = 0;
        std::string diag;
        std::string error;
        bool networkFailure = false;   // the submit failed with a transport-level (offline/transient) error
        bool queued = false;           // the report was saved to the offline queue (forceQueue path)
        std::string queuedId;          // the new queue folder id (empty if not queued)
        std::string queueDir;          // the absolute offline-queue directory
        int pendingBefore = 0;         // queued-report count before this call
        int pendingAfter = 0;          // queued-report count after this call
        std::string queueDiag;         // human listing of the queue (folders + files + sizes) after this call
    };

    using O = FeedbackTestSubmitCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the hook ran (false when not in --test mode)" },
        muse::rcommand::Field{ "submitted", &O::submitted, "Whether the submit round-trip succeeded (issueId is valid)" },
        muse::rcommand::Field{ "issueId", &O::issueId, "The feedback tracker issue number on success (0 on failure)" },
        muse::rcommand::Field{ "diag", &O::diag, "The field-by-field dump of the exact multipart assembled before POST" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "networkFailure", &O::networkFailure, "Whether the submit failed with a transport-level (offline/transient) error" },
        muse::rcommand::Field{ "queued", &O::queued, "Whether the report was saved to the offline queue (the forceQueue path)" },
        muse::rcommand::Field{ "queuedId", &O::queuedId, "The new offline-queue folder id (empty if not queued)" },
        muse::rcommand::Field{ "queueDir", &O::queueDir, "The absolute offline-queue directory" },
        muse::rcommand::Field{ "pendingBefore", &O::pendingBefore, "How many reports were queued before this call" },
        muse::rcommand::Field{ "pendingAfter", &O::pendingAfter, "How many reports are queued after this call" },
        muse::rcommand::Field{ "queueDiag", &O::queueDiag, "Human listing of the offline queue (folders + files + sizes) after this call" },
    };
};
}
