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

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"
#include "ui/imainwindow.h"
#include "ui/inavigationcontroller.h"
#include "rcommand/icommanddispatcher.h"
#include "rcommand/commandable.h"
#include "global/types/retval.h"
#include "global/iglobalconfiguration.h"
#include "global/io/ifilesystem.h"
#include "project/iprojectsession.h"

#include "reprise/automationcommands.h"
#include "iimportprogresstracker.h"
#include "iproofingviewcontrol.h"
#include "inputeventrecorder.h"

class QWindow;
class QQuickWindow;
class QQuickItem;

namespace mu::reprise {
//! Dev-only (--test gated) MCP/API AUTOMATION controller (Reprise 0.21.0, W1). Backs reprise.send-key / type-text /
//! get-focus / focus-chain-dump / get-nav-state. Every handler runs synchronously on the Qt GUI thread (the same
//! dispatch path score.get-counts uses), so synthetic key events, the Qt Quick focus chain and muse's navigation are
//! all reachable directly -- no cross-thread marshalling. Keys are delivered through the QPA
//! QWindowSystemInterface::handleKeyEvent path so Qt's QShortcutMap (and therefore muse's QML-Shortcut navigation)
//! fires exactly as for a real press. All handlers runtime-refuse outside REPRISE_TEST_MODE (belt-and-suspenders).
class AutomationController : public muse::Contextable, public muse::async::Asyncable, public muse::rcommand::Commandable
{
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };
    muse::ContextInject<muse::ui::INavigationController> navigationController = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };   // W2: reach current notation (selection + undo stack)
    muse::GlobalInject<IImportProgressTracker> importProgressTracker;              // W3: import-cancel (reach the live OMR run)
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;            // W3: read-log + capture dirs
    muse::GlobalInject<muse::io::IFileSystem> fileSystem;                          // W3: write capture PNGs
    muse::GlobalInject<IProofingViewControl> proofingViewControl;                  // S1 K1: reach the live ImportConfirmModel

public:
    explicit AutomationController(const muse::modularity::ContextPtr& iocCtx)
        : muse::Contextable(iocCtx) {}

    void init();

private:
    //! Deliver one synthetic key (optional modifiers) to the focused window, reporting focus + nav before/after.
    muse::RetVal<SendKeyCommand::Output> sendKey(const SendKeyCommand& cmd);

    //! Type a string key-by-key into the focused control.
    muse::RetVal<TypeTextCommand::Output> typeText(const TypeTextCommand& cmd);

    //! Read the current keyboard focus + muse navigation state.
    muse::RetVal<GetFocusCommand::Output> getFocus();

    //! Dump the Qt Quick focus (tab-order) chain of the focused window.
    muse::RetVal<FocusChainDumpCommand::Output> focusChainDump(const FocusChainDumpCommand& cmd);

    //! Read muse's active navigation section/panel/control + highlight.
    muse::RetVal<GetNavStateCommand::Output> getNavState();

    //! ---- W2 (STATE + DRIVE) ----

    //! Enumerate the interactive controls reachable in the focused window (focus-on-tab or objectName-bearing items).
    muse::RetVal<ListControlsCommand::Output> listControls(const ListControlsCommand& cmd);

    //! Read one control's full state + every readable Q_PROPERTY, addressed by objectName or child-index path.
    muse::RetVal<GetControlStateCommand::Output> getControlState(const GetControlStateCommand& cmd);

    //! Dump the live QML item tree of the focused window with path + index addressing.
    muse::RetVal<ItemTreeCommand::Output> itemTree(const ItemTreeCommand& cmd);

    //! Dump muse's live navigation graph (sections/panels/controls) in traversal order -- the real tab-order tool.
    muse::RetVal<NavTreeCommand::Output> navTree();

    //! POWERFUL: set one Q_PROPERTY on a control (--test-gated, mutating).
    muse::RetVal<SetControlPropertyCommand::Output> setControlProperty(const SetControlPropertyCommand& cmd);

    //! POWERFUL: invoke a Q_INVOKABLE/slot by name with optional string args (--test-gated, mutating).
    muse::RetVal<InvokeMethodCommand::Output> invokeMethod(const InvokeMethodCommand& cmd);

    //! Read the live notation selection (none/single/range/list + per-element type/tick/staff, pitch for notes).
    muse::RetVal<GetSelectionCommand::Output> getSelection();

    //! Read the score's title/text frames (VBoxes): per-frame texts + styles + alignment, plus title/footer convenience
    //! fields (0.38.0 footer text observability). Read-only, --test-gated.
    muse::RetVal<GetFrameTextsCommand::Output> getFrameTexts();

    //! Read the notation undo/redo stack state (canUndo/canRedo, top labels, depth, clean).
    muse::RetVal<UndoStateCommand::Output> undoState();

    //! ---- W3 (BREADTH) ----

    //! POWERFUL: deliver a synthetic mouse gesture (move/press/release/click) to a control or explicit point (--test-gated, mutating).
    muse::RetVal<SendMouseCommand::Output> sendMouse(const SendMouseCommand& cmd);

    //! Detect + report the current modal popup / menu / overlay (separate window or in-scene item), optionally capture.
    muse::RetVal<ModalPopupCommand::Output> modalPopup(const ModalPopupCommand& cmd);

    //! POWERFUL: dispatch a curated (allowlisted) command by path -- never a blanket pass-through (--test-gated, mutating).
    muse::RetVal<DispatchCommandCommand::Output> dispatchCommand(const DispatchCommandCommand& cmd);

    //! Tail the current Reprise session log (newest *.log in <userAppDataPath>/logs).
    muse::RetVal<ReadLogCommand::Output> readLog(const ReadLogCommand& cmd);

    //! Read muse preferences (optionally filtered by a "module/key" substring).
    muse::RetVal<GetPrefsCommand::Output> getPrefs(const GetPrefsCommand& cmd);

    //! POWERFUL: set one EXISTING muse preference, converting the string to its Val type (--test-gated, mutating).
    muse::RetVal<SetPrefsCommand::Output> setPrefs(const SetPrefsCommand& cmd);

    //! POWERFUL: activate/raise a window by objectName or title via the QPA focus-window path (--test-gated, mutating).
    muse::RetVal<WindowActivateCommand::Output> windowActivate(const WindowActivateCommand& cmd);

    //! Start/stop/get/clear the delivered input + navigation event capture (installs an app-level event filter).
    muse::RetVal<EventCaptureCommand::Output> eventCapture(const EventCaptureCommand& cmd);

    //! POWERFUL: cancel a running OMR import through the live progress model's real cancel path (--test-gated, mutating).
    muse::RetVal<ImportCancelCommand::Output> importCancel();

    //! ---- S1 (instrument selection) KEYSTONE SCAFFOLDING ----

    //! POWERFUL (K2): assign a real instrument to a part + apply the compensating DOWN transpose (--test-gated, mutating).
    muse::RetVal<AssignInstrumentCommand::Output> assignInstrument(const AssignInstrumentCommand& cmd);

    //! Read-only oracle: run the shipped F1 auto-guess on a bare part name (--test-gated).
    muse::RetVal<GuessInstrumentForNameCommand::Output> guessInstrumentForName(const GuessInstrumentForNameCommand& cmd);

    //! The curated (test-only) allowlist of command PATHS reprise.dispatch-command may dispatch (nav/selection/undo).
    static const std::set<std::string>& dispatchAllowlist();

    //! Resolve a control in the target window by objectName (`target`) or child-index `path`. On failure fills `error`
    //! and returns nullptr; also hands back the window description used by the drive handlers.
    QQuickItem* resolveControl(const std::string& target, const std::string& path, std::string& windowOut, std::string& errorOut) const;

    //! The window that should receive synthetic input: the focus window if any, else the top interactive window, else
    //! the main window. Returns the QWindow + its QQuickWindow cast (null cast when it is not a QQuickWindow).
    QWindow* resolveTargetWindow(QQuickWindow** outQuick) const;

    //! Make `w` the active FOCUS window before delivering synthetic input. In --test the dialog window is hidden +
    //! no-activate, so QGuiApplication::focusWindow() is null and Qt's QShortcutMap rejects every WindowShortcut
    //! (correctContext needs an active window) -- so muse's nav-next-panel (Tab) never fires. Telling Qt the window is
    //! focused at the QPA level (handleFocusWindowChanged, what a real activation does) lets the shortcut map route the
    //! key here. requestActivate() + a flush back that up on platforms that honor it.
    void ensureActiveForInput(QWindow* w);

    //! "section > panel > control" describing muse's active navigation (parts that are null are shown as "-").
    std::string navStateString() const;

    //! objectName(class) of the QQuickWindow's active focus item (or the QGuiApplication focus object as a fallback).
    std::string focusItemDescription(QQuickWindow* quick) const;

    //! W3: the delivered-event recorder (reprise.event-capture). Created on first "start", installed on qApp while
    //! capturing, removed on "stop". Lives for the controller's lifetime so a "get" after a "stop" still reads the list.
    std::unique_ptr<InputEventRecorder> m_eventRecorder;
    bool m_eventCapturing = false;
};
}
