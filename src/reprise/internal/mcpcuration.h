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
#include <set>
#include <string>
#include <vector>

#include <QtGlobal>

#include "rcommand/icommandsregister.h"
#include "rcommand/imodulecommandsregister.h"
#include "rcommand/commandtypes.h"

#include "log.h"

namespace mu::reprise {
//! NOTE: Reprise's agent-facing MCP toolset curation. Reprise auto-exposes EVERY registered command as an MCP
//! tool (the `CommandInfo::availabilities` default is `All` which includes the `MCP` bit), so ~450+ mostly
//! destructive editing commands show up. We drop that to a small, curated agent-facing allowlist by clearing
//! ONLY the `MCP` availability bit on every non-allowlisted command. All other bits are left untouched:
//! `Extension` (the QML plugin API) stays so plugins that invoke commands via cmd() keep working, and
//! `Internal`/`Shortcut` stay so the UI + keyboard shortcuts are unaffected. Done entirely fork-side, with no
//! edits to the pristine `muse\` submodule: each module's command register (which lives behind
//! `IModuleCommandsRegister`, src\ OR muse\) is swapped for a wrapper that returns the same command list with
//! the curated availabilities. The wrapper is installed at `onAllInited`, after every module's
//! `resolveImports` has registered its command register.

//! The command PATHS (Uri::path(), i.e. the MCP tool name with '.' replaced by '/') that KEEP the MCP bit.
//! Everything else loses MCP (but keeps Extension/Shortcut/Internal). Paths, not full URIs, so they match the
//! exact field McpController uses to build tool names (mcpcontroller.cpp commandToToolName -> command.path()).
//!
//! GATING (Reprise 0.21.0): the WHOLE agent-facing MCP surface is dev/--test-only. This returns the full allowlist
//! ONLY when REPRISE_TEST_MODE is set, else an EMPTY set -> in a release build every command (including these) loses
//! its MCP bit, so `tools/list` is empty and no automation/inspection tool exists for an end user. The env var is read
//! on EVERY call (the two sets are static DATA, not a cached decision), so there is no init-ordering hazard with the
//! function-local statics: REPRISE_TEST_MODE is set once in main.cpp (from --test) before any module init, long before
//! this is first called (onAllInited). This is ONE of three composed gates -- the MCP server is also not even started
//! in release (appfactory.cpp skips RControlModule unless REPRISE_TEST_MODE), and each new automation handler
//! runtime-refuses outside --test. CRITICAL: curateMcpToolset() ALWAYS runs (empty allowlist in release); it must NOT
//! be skipped, or the ~450 default-All editing commands would leak back as MCP tools.
inline const std::set<std::string>& mcpAllowlistPaths()
{
    static const std::set<std::string> s_empty;

    static const std::set<std::string> s_allow = {
        // read-only state queries (added for agent/MCP testing)
        "project/get-state",
        "score/get-counts",
        "score/get-health",
        "notation/get-editstate",
        "reprise/get-import-progress",
        "reprise/get-import-errors",
        "reprise/get-proofing-map",
        // 0.32.1 read-only (MCP-coverage gap #1): structured per-measure Timing-problems worklist (flagged vs. excused pickups)
        "reprise/timing-problems",
        // 0.33.0 read-only: the correction keypad's Modify/Insert mode + the live note-input state (toggle/leak-guard verification)
        "reprise/keypad-state",
        // MCP-coverage gaps #2/#3a/#4a/#5: the autonomous proof-loop DRIVE/OBSERVE surface -- unified navigator action
        // (fix/trim/ignore/restore/collapse/expand), curated keypad action, musical selection, per-measure ticks
        "reprise/navigator-action",   // POWERFUL: mutating (fix/trim), --test-gated
        "reprise/keypad-action",      // POWERFUL: mutating, --test-gated
        "reprise/select",             // changes the selection only, --test-gated
        "score/measure-ticks",        // read-only per-measure actual-vs-nominal ticks (positive length confirmation)
        // the OMR entry point (drivable headlessly with a "path" arg)
        "reprise/import-pdf",
        // 0.19.9 Tools action: re-open the "Confirm import details" dialog on the current .repr scan (drivable headlessly)
        "reprise/edit-import-details",
        // 0.20.0 Help-menu actions: open the Feedback dialog in bug / suggestion mode (drivable headlessly)
        "reprise/report-bug",
        "reprise/send-feedback",
        // 0.20.0 dev-only (--test gated): submit a canned feedback report through the live submit service
        "reprise/feedback-test-submit",
        // 0.21.0 dev-only (--test gated) AUTOMATION surface (W1): synthetic key / type + focus/nav introspection
        "reprise/send-key",
        "reprise/type-text",
        "reprise/get-focus",
        "reprise/focus-chain-dump",
        "reprise/get-nav-state",
        // 0.21.0 dev-only (--test gated) AUTOMATION surface (W2: STATE + DRIVE): control inspection, QML item tree,
        // muse nav graph (the real tab-order tool), two POWERFUL drive tools, and the selection + undo read-outs
        "reprise/list-controls",
        "reprise/get-control-state",
        "reprise/item-tree",
        "reprise/nav-tree",
        "reprise/set-control-property",   // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "reprise/invoke-method",          // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "score/get-selection",
        "score/get-frame-texts",          // 0.38.0: read title/footer VBox texts + alignment (footer-text observability)
        "reprise/undo-state",
        // 0.21.0 dev-only (--test gated) AUTOMATION surface (W3: BREADTH): synthetic mouse, modal/popup detection,
        // curated command dispatch, log tail, prefs get/set, window activate, event capture, OMR import cancel, region capture
        "reprise/send-mouse",             // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "reprise/modal-popup",
        "reprise/dispatch-command",       // POWERFUL: --test-gated + CURATED (refuses any path not on its own allowlist)
        "reprise/read-log",
        "reprise/get-prefs",
        "reprise/set-prefs",              // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "reprise/window-activate",        // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "reprise/event-capture",
        "reprise/import-cancel",          // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        // 0.21.4 dev-only (--test gated) "instrument selection S1" oracle tools: assign an instrument + apply the
        // compensating transpose, and run the shipped auto-guess on a bare part name
        "reprise/assign-instrument",            // POWERFUL: mutating, --test-gated (runtime-refuses outside --test)
        "reprise/guess-instrument-for-name",    // read-only oracle, --test-gated (runtime-refuses outside --test)
        "reprise/capture-region",
        // dev screenshot tool (captures the GUI window or current score to a PNG)
        "reprise/capture-screenshot",
        // dev tool: open the Import-Scan intake dialog for a file and capture it to a PNG
        "reprise/capture-import-dialog",
        // dev tool: open the Preferences dialog at the Reprise page and capture it to a PNG
        "reprise/capture-preferences",
        // dev tool (0.19.0): open the post-import Confirm dialog at a chosen tab and capture it to a PNG
        "reprise/capture-confirm-dialog",
        // dev tool (0.25.0): open the File > Export dialog and capture it to a PNG
        "reprise/capture-export-dialog",
        // dev "drive" tool: navigate the app shell to a named screen in-process
        "reprise/navigate",
        // dev read-only diagnostic: report which fork dialogs are open + the top window (see a modal before a 2nd open)
        "reprise/list-dialogs",
        // dev "drive" tools for the post-import Confirm dialog: set a field / read state / dismiss (apply = Save and Continue)
        "reprise/confirm-set-field",
        "reprise/confirm-get-state",
        "reprise/dismiss-dialog",
        // dev tools (0.35.1) for the GENERIC reusable branded confirm dialog: read its state / invoke a button by id
        "reprise/confirm-dialog-get-state",
        "reprise/confirm-dialog-invoke",
        // dev tool: observe + answer muse's STANDARD dialog (dirty-close Save/Don't-save/Cancel, etc.) by button role -- --test-gated
        "reprise/answer-standard-dialog",
        // dev "drive" tool: select a measure by global index and report its proofing-map rect (A3 follow band)
        "reprise/proofing-debug-goto",
        // dev "drive" tool: select a note by measure/staff/index and report its head box (B2 magnifier)
        "reprise/proofing-debug-select-note",
        // dev "drive" tool: set the live follow band's / magnifier's user zoom (drive + screenshot zoom states)
        "reprise/proofing-debug-set-zoom",
        // dev "drive" tool: regularize an under-full measure to its time signature (drives the bad-timing navigator Fix)
        "reprise/proofing-debug-regularize",
        // dev "drive" tool: collapse/expand or ignore/restore a bad-timing navigator record by list row (0.18.0 two-line)
        "reprise/proofing-debug-navigator",
        // OCR language-pack helpers (verify the Preferences pack manager headlessly)
        "reprise/list-languages",
        "reprise/add-language",
        "reprise/remove-language",
        // a minimal, safe set of project-level ops for headless testing
        "project/open",
        "project/close",
        "project/save",
        // 0.24.1: were "project/save-as" / "project/save-at" (hyphen) -- no such commands exist; the registered ids are the slash forms
        "project/save/as",
        "project/save/at",
        "project/export",
    };

    return qEnvironmentVariableIsSet("REPRISE_TEST_MODE") ? s_allow : s_empty;
}

//! Wraps one module's command register, returning its real command list with the MCP bit cleared on every
//! non-allowlisted command. Everything else (title, description, schemas, decoration, the OTHER availability
//! bits, annotations) is passed through unchanged.
class McpCurationModuleRegister : public muse::rcommand::IModuleCommandsRegister
{
public:
    McpCurationModuleRegister(const muse::rcommand::IModuleCommandsRegisterPtr& orig, const std::set<std::string>& allowPaths)
        : m_orig(orig)
    {
        for (const muse::rcommand::CommandInfo& info : orig->commandInfoList()) {
            muse::rcommand::CommandInfo ci = info;
            if (allowPaths.find(ci.command.path()) == allowPaths.end()) {
                //! Clear ONLY the MCP bit; keep Extension (plugins), Shortcut, Internal, Dispatch.
                ci.availabilities.setFlag(muse::rcommand::Availability::MCP, false);
            }
            m_curated.push_back(ci);
            m_commands.push_back(ci.command);
        }
    }

    std::string moduleName() const override { return m_orig->moduleName(); }
    const std::vector<muse::rcommand::Command>& commandList() const override { return m_commands; }
    const std::vector<muse::rcommand::CommandInfo>& commandInfoList() const override { return m_curated; }
    muse::async::Notification commandListChanged() const override { return m_orig->commandListChanged(); }

private:
    muse::rcommand::IModuleCommandsRegisterPtr m_orig;
    std::vector<muse::rcommand::CommandInfo> m_curated;
    std::vector<muse::rcommand::Command> m_commands;
};

//! Swap every registered module's command register for a curating wrapper. Idempotent (skips already-wrapped
//! modules). Call once, late (onAllInited), when all modules have registered their command registers.
inline void curateMcpToolset(const std::shared_ptr<muse::rcommand::ICommandsRegister>& reg)
{
    if (!reg) {
        return;
    }

    //! Collect all module names up front (via the command->module map) BEFORE mutating the register.
    const std::vector<muse::rcommand::CommandInfo> all = reg->commandInfoList();
    std::set<std::string> moduleNames;
    for (const muse::rcommand::CommandInfo& info : all) {
        const std::string& mn = reg->commandModuleName(info.command);
        if (!mn.empty()) {
            moduleNames.insert(mn);
        }
    }

    size_t wrapped = 0;
    for (const std::string& mn : moduleNames) {
        muse::rcommand::IModuleCommandsRegisterPtr orig = reg->moduleRegister(mn);
        if (!orig) {
            continue;
        }

        //! Already curated (defensive against a double call).
        if (std::dynamic_pointer_cast<McpCurationModuleRegister>(orig)) {
            continue;
        }

        auto wrapper = std::make_shared<McpCurationModuleRegister>(orig, mcpAllowlistPaths());
        reg->unreg(orig);
        reg->reg(wrapper);
        ++wrapped;
    }

    LOGI() << "Reprise: curated MCP toolset across " << wrapped << " module(s); allowlist size "
           << mcpAllowlistPaths().size();
}
}
