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
//! NOTE Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W1: foundation + keystone). These tools let the
//! headless --test harness drive + inspect the live GUI the way a user would, so dialog/tab-order testing no longer
//! needs a human at the keyboard. Every one of these is gated THREE ways: (1) the MCP server is not even started in a
//! release build (appfactory.cpp skips RControlModule unless REPRISE_TEST_MODE), (2) the MCP allowlist is EMPTY in
//! release (mcpcuration.h), and (3) each handler runtime-refuses outside REPRISE_TEST_MODE (automationcontroller.cpp).
//! They all run synchronously on the Qt GUI thread (the same dispatch path score.get-counts uses), so the focus chain,
//! muse navigation and the event loop are all reachable directly.

//! NOTE Reprise dev MCP/API tool (KEYSTONE): deliver ONE synthetic key (optionally with modifiers) to the focused
//! window, exactly as a real key press would arrive. Used headlessly to drive Tab / Shift+Tab (muse nav panel/control),
//! F6 (nav section), arrows, Enter/Escape and any printable key. `key` is a key spec: a single character ("a", "7",
//! "+") or a named key ("Tab", "Shift+Tab", "Enter", "Return", "Escape", "Space", "Up"/"Down"/"Left"/"Right",
//! "Home"/"End"/"PageUp"/"PageDown", "Backspace", "Delete", "F1".."F12"), with optional "Ctrl+"/"Shift+"/"Alt+"/"Meta+"
//! modifier prefixes (e.g. "Ctrl+Shift+Home"). The key is delivered via QWindowSystemInterface::handleKeyEvent (the QPA
//! path that feeds QGuiApplicationPrivate::processKeyEvent -> Qt's QShortcutMap), which is what makes muse's QML-Shortcut
//! navigation actually fire -- a plain QCoreApplication::sendEvent would bypass the shortcut map. `target` (optional)
//! forceActiveFocus()es the item with that objectName first. The output reports focus + muse-nav state BEFORE and AFTER
//! so one call shows the round-trip (the 9-manual-Tab-rounds case). ok=false + error on an unparseable key / no window.
struct SendKeyCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/send-key");
    static const inline auto title = muse::MnemonicString("reprise", "Send key");
    static const inline auto description
        = muse::TranslatableString("reprise", "Deliver a synthetic key (with optional modifiers) to the focused window");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string key;       // required: the key spec, e.g. "Tab", "Shift+Tab", "Enter", "Ctrl+Home", "a"
    std::string target;    // optional: objectName of an item to forceActiveFocus() before delivering the key

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "key", &SendKeyCommand::key,
                               "Key spec: a char ('a','7','+') or a named key ('Tab','Shift+Tab','Enter','Escape','Up',"
                               "'Down','Left','Right','Home','End','PageUp','PageDown','Backspace','Delete','F1'..'F12'),"
                               " with optional 'Ctrl+'/'Shift+'/'Alt+'/'Meta+' prefixes",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "target", &SendKeyCommand::target,
                               "objectName of the item to focus before the key (optional; default = current focus)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string key;          // resolved Qt key name
        std::string modifiers;    // resolved modifiers, e.g. "Shift" / "Ctrl+Shift" / "" (none)
        std::string window;       // focus window class + title the key was delivered to
        std::string focusBefore;  // objectName(class) of the focused item BEFORE
        std::string focusAfter;   // objectName(class) of the focused item AFTER
        std::string navBefore;    // muse nav "section > panel > control" BEFORE
        std::string navAfter;     // muse nav "section > panel > control" AFTER
    };

    using O = SendKeyCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the key was delivered" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "key", &O::key, "Resolved Qt key name" },
        muse::rcommand::Field{ "modifiers", &O::modifiers, "Resolved modifiers (empty if none)" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window the key was delivered to" },
        muse::rcommand::Field{ "focusBefore", &O::focusBefore, "Focused item objectName(class) before the key" },
        muse::rcommand::Field{ "focusAfter", &O::focusAfter, "Focused item objectName(class) after the key" },
        muse::rcommand::Field{ "navBefore", &O::navBefore, "muse nav 'section > panel > control' before the key" },
        muse::rcommand::Field{ "navAfter", &O::navAfter, "muse nav 'section > panel > control' after the key" },
    };
};

//! NOTE Reprise dev MCP/API tool: type a string into the focused control by delivering one synthetic key press+release
//! per character (uppercase letters carry a Shift modifier). Same QPA delivery path as send-key. `target` (optional)
//! forceActiveFocus()es the item with that objectName first. Intended for filling a focused text field headlessly.
struct TypeTextCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/type-text");
    static const inline auto title = muse::MnemonicString("reprise", "Type text");
    static const inline auto description = muse::TranslatableString("reprise", "Type a string into the focused control, key by key");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string text;      // required: the string to type
    std::string target;    // optional: objectName of an item to forceActiveFocus() before typing

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "text", &TypeTextCommand::text, "The string to type into the focused control",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "target", &TypeTextCommand::target,
                               "objectName of the item to focus before typing (optional; default = current focus)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        int charsTyped = 0;
        std::string window;
        std::string focusAfter;
    };

    using O = TypeTextCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the text was typed" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "charsTyped", &O::charsTyped, "Number of characters delivered" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window typed into" },
        muse::rcommand::Field{ "focusAfter", &O::focusAfter, "Focused item objectName(class) after typing" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: the current keyboard focus + muse navigation state. Reports the focus
//! window (QGuiApplication::focusWindow) class/title/active, the focus object (focusObject) and the QQuickWindow's
//! activeFocusItem (objectName + class), plus muse's INavigationController active section/panel/control + highlight.
//! Pairs with send-key: call before/after to confirm focus moved. Read-only.
struct GetFocusCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-focus");
    static const inline auto title = muse::MnemonicString("reprise", "Get focus");
    static const inline auto description = muse::TranslatableString("reprise", "Get the current keyboard focus and muse navigation state");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool hasFocusWindow = false;
        std::string windowClass;
        std::string windowTitle;
        bool windowActive = false;
        bool hasFocusObject = false;
        std::string focusObjectName;
        std::string focusObjectClass;
        std::string focusItemName;    // the QQuickWindow's activeFocusItem (often != focusObject)
        std::string focusItemClass;
        std::string navSection;
        std::string navPanel;
        std::string navControl;
        bool navHighlight = false;
        std::string error;
    };

    using O = GetFocusCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "hasFocusWindow", &O::hasFocusWindow, "Whether any window currently holds focus" },
        muse::rcommand::Field{ "windowClass", &O::windowClass, "Class name of the focus window" },
        muse::rcommand::Field{ "windowTitle", &O::windowTitle, "Title of the focus window" },
        muse::rcommand::Field{ "windowActive", &O::windowActive, "Whether the focus window is the active window" },
        muse::rcommand::Field{ "hasFocusObject", &O::hasFocusObject, "Whether a focus object is set" },
        muse::rcommand::Field{ "focusObjectName", &O::focusObjectName, "objectName of the focus object" },
        muse::rcommand::Field{ "focusObjectClass", &O::focusObjectClass, "Class name of the focus object" },
        muse::rcommand::Field{ "focusItemName", &O::focusItemName, "objectName of the QQuickWindow's active focus item" },
        muse::rcommand::Field{ "focusItemClass", &O::focusItemClass, "Class name of the active focus item" },
        muse::rcommand::Field{ "navSection", &O::navSection, "muse active navigation section name" },
        muse::rcommand::Field{ "navPanel", &O::navPanel, "muse active navigation panel name" },
        muse::rcommand::Field{ "navControl", &O::navControl, "muse active navigation control name" },
        muse::rcommand::Field{ "navHighlight", &O::navHighlight, "Whether muse navigation highlight is on" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
    };
};

//! NOTE Reprise dev MCP/API read-only query (THE tab-order tool): dump the Qt Quick focus chain in order starting from
//! the current active focus item (or `target`'s objectName, or the focus window's content item), walking
//! QQuickItem::nextItemInFocusChain forward until it wraps back to the start or `max` is reached. Each entry carries
//! {i, name, class, activeFocus, visible, enabled, focusOnTab, x, y, w, h, text} so a tab-order bug (wrong order,
//! missing/extra stop, an item that can't be tabbed to) is directly observable headlessly. `entriesJson` is a JSON
//! array encoded as a string (same convention as get-proofing-map). Read-only.
struct FocusChainDumpCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/focus-chain-dump");
    static const inline auto title = muse::MnemonicString("reprise", "Focus chain dump");
    static const inline auto description
        = muse::TranslatableString("reprise", "Dump the Qt Quick focus (tab-order) chain of the focused window");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int max = 200;         // optional: cap on entries (default 200; the walk also stops when it wraps to the start)
    std::string target;    // optional: objectName of the item to start the walk from (default = active focus item)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "max", &FocusChainDumpCommand::max,
                               "Maximum entries to return (optional; default 200)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "target", &FocusChainDumpCommand::target,
                               "objectName of the item to start the chain from (optional; default = active focus item)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        int count = 0;
        std::string startedAt;    // objectName(class) of the start item
        std::string window;       // class + title of the window walked
        std::string entriesJson;  // JSON array of focus-chain entries
    };

    using O = FocusChainDumpCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the chain was dumped" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "count", &O::count, "Number of items in the returned chain" },
        muse::rcommand::Field{ "startedAt", &O::startedAt, "objectName(class) of the start item" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window walked" },
        muse::rcommand::Field{ "entriesJson", &O::entriesJson,
                               "JSON array: [{i,name,class,activeFocus,visible,enabled,focusOnTab,x,y,w,h,text}]" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: muse's navigation state only (active section/panel/control + highlight),
//! a lean companion to get-focus for callers that just want the nav read-out. Read-only.
struct GetNavStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-nav-state");
    static const inline auto title = muse::MnemonicString("reprise", "Get navigation state");
    static const inline auto description = muse::TranslatableString("reprise", "Get muse's active navigation section/panel/control");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        std::string section;
        std::string panel;
        std::string control;
        bool highlight = false;
    };

    using O = GetNavStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the nav state was read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "section", &O::section, "Active navigation section name (empty if none)" },
        muse::rcommand::Field{ "panel", &O::panel, "Active navigation panel name (empty if none)" },
        muse::rcommand::Field{ "control", &O::control, "Active navigation control name (empty if none)" },
        muse::rcommand::Field{ "highlight", &O::highlight, "Whether navigation highlight is on" },
    };
};

//! NOTE Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W2: STATE + DRIVE). These extend the W1 foundation
//! (send-key/type-text/get-focus/focus-chain-dump/get-nav-state) with per-control state inspection, the live QML item
//! tree, muse's full navigation graph, two POWERFUL drive tools (set a property / invoke a method), and the two score
//! read-outs the harness lacked (current selection + undo stack). Every one runs synchronously on the Qt GUI thread
//! and runtime-refuses outside REPRISE_TEST_MODE. The two POWERFUL (mutating) tools (set-control-property, invoke-method)
//! are --test-gated like the rest -- the real release protection is that RControlModule is not added (no server) and the
//! allowlist is empty in release (NOT a second same-predicate guard clause, which would be redundant dead code).
//! Addressing is shared across the drive tools: a control is named by its `target` (objectName) OR
//! by `path` -- a slash-joined chain of child indices from the window's content item (e.g. "0/2/1"), the stable scheme
//! reprise.item-tree prints for every node.

//! NOTE Reprise dev MCP/API read-only query: enumerate the interactive controls currently reachable in the focused
//! window -- every visible item that is either focus-on-tab or carries an objectName (the addressable ones). Each entry
//! is {i, path, name, class, enabled, visible, focusOnTab, activeFocus, x, y, w, h, text}, so the harness can see what
//! is on screen and pick a target/path to drive. `controlsJson` is a JSON array encoded as a string (get-proofing-map
//! convention). Read-only.
struct ListControlsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/list-controls");
    static const inline auto title = muse::MnemonicString("reprise", "List controls");
    static const inline auto description = muse::TranslatableString("reprise", "List the interactive controls reachable in the focused window");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int max = 400;            // optional: cap on entries (default 400)
    std::string target;       // optional: objectName of a subtree root to enumerate within (default = window content item)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "max", &ListControlsCommand::max, "Maximum controls to return (optional; default 400)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "target", &ListControlsCommand::target,
                               "objectName of a subtree root to enumerate within (optional; default = whole window)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string window;
        int count = 0;
        std::string controlsJson;
    };

    using O = ListControlsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the controls were listed" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window enumerated" },
        muse::rcommand::Field{ "count", &O::count, "Number of controls returned" },
        muse::rcommand::Field{ "controlsJson", &O::controlsJson,
                               "JSON array: [{i,path,name,class,enabled,visible,focusOnTab,activeFocus,x,y,w,h,text}]" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: the full state of ONE control, addressed by `target` (objectName) or
//! `path` (child-index chain from the content item). Reports class/objectName/path, geometry (scene coords), focus +
//! focusOnTab, enabled/visible, and `propertiesJson` -- every readable Q_PROPERTY of the item stringified (name -> value)
//! so a value/checked/currentIndex/text etc. is directly observable without a per-control tool. Read-only.
struct GetControlStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-control-state");
    static const inline auto title = muse::MnemonicString("reprise", "Get control state");
    static const inline auto description = muse::TranslatableString("reprise", "Read one control's full state + properties");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string target;       // objectName (either target or path required)
    std::string path;         // child-index chain, e.g. "0/2/1"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &GetControlStateCommand::target,
                               "objectName of the control (either target or path is required)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &GetControlStateCommand::path,
                               "child-index path from the window content item, e.g. '0/2/1' (alternative to target)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;
        std::string window;
        std::string name;
        std::string className;
        std::string path;
        bool visible = false;
        bool enabled = false;
        bool activeFocus = false;
        bool focusOnTab = false;
        double x = 0;
        double y = 0;
        double w = 0;
        double h = 0;
        std::string propertiesJson;
    };

    using O = GetControlStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the control was found + read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether a matching control was found" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window searched" },
        muse::rcommand::Field{ "name", &O::name, "objectName of the control" },
        muse::rcommand::Field{ "className", &O::className, "Class name of the control" },
        muse::rcommand::Field{ "path", &O::path, "child-index path of the control from the content item" },
        muse::rcommand::Field{ "visible", &O::visible, "Whether the control is visible" },
        muse::rcommand::Field{ "enabled", &O::enabled, "Whether the control is enabled" },
        muse::rcommand::Field{ "activeFocus", &O::activeFocus, "Whether the control has active focus" },
        muse::rcommand::Field{ "focusOnTab", &O::focusOnTab, "Whether the control is reachable by Tab" },
        muse::rcommand::Field{ "x", &O::x, "Scene x of the control" },
        muse::rcommand::Field{ "y", &O::y, "Scene y of the control" },
        muse::rcommand::Field{ "w", &O::w, "Width of the control" },
        muse::rcommand::Field{ "h", &O::h, "Height of the control" },
        muse::rcommand::Field{ "propertiesJson", &O::propertiesJson, "JSON object of every readable Q_PROPERTY (name -> value)" },
    };
};

//! NOTE Reprise dev MCP/API read-only query (THE addressing tool): dump the live QML item tree of the focused window,
//! each node {path, i, name, class, visible, enabled, focusOnTab, x, y, w, h, text, childCount}. `path` is the stable
//! child-index chain the drive tools accept (target/path). Depth-first, bounded by `max`. Optionally start at a subtree
//! root by `target` (objectName) or `path`. `treeJson` is a JSON array encoded as a string. Read-only.
struct ItemTreeCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/item-tree");
    static const inline auto title = muse::MnemonicString("reprise", "Item tree");
    static const inline auto description = muse::TranslatableString("reprise", "Dump the QML item tree of the focused window with path + index addressing");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int max = 600;            // optional: cap on nodes (default 600)
    std::string target;       // optional: objectName of a subtree root (default = window content item)
    std::string path;         // optional: child-index path of a subtree root (alternative to target)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "max", &ItemTreeCommand::max, "Maximum nodes to return (optional; default 600)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "target", &ItemTreeCommand::target,
                               "objectName of a subtree root (optional; default = window content item)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &ItemTreeCommand::path,
                               "child-index path of a subtree root (optional; alternative to target)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string window;
        std::string rootPath;
        int count = 0;
        std::string treeJson;
    };

    using O = ItemTreeCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the tree was dumped" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window walked" },
        muse::rcommand::Field{ "rootPath", &O::rootPath, "child-index path of the root the walk started from" },
        muse::rcommand::Field{ "count", &O::count, "Number of nodes returned" },
        muse::rcommand::Field{ "treeJson", &O::treeJson,
                               "JSON array: [{path,i,name,class,visible,enabled,focusOnTab,x,y,w,h,text,childCount}]" },
    };
};

//! NOTE Reprise dev MCP/API read-only query (THE REAL tab-order tool): dump muse's live INavigationController graph --
//! sections -> panels -> controls -- each with name, enabled, active, and its Index order/column/row, in nav traversal
//! order (sorted by order then row). This, NOT the Qt focus chain, is how Tab/F6 actually move (muse controls set
//! focusOnTab=false and drive navigation through nav-next-panel / nav-next-section), so a tab-order bug is diagnosed
//! here. `treeJson` is a JSON array encoded as a string; the active section/panel/control are also reported flat.
//! Read-only.
struct NavTreeCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/nav-tree");
    static const inline auto title = muse::MnemonicString("reprise", "Navigation tree");
    static const inline auto description = muse::TranslatableString("reprise", "Dump muse's live navigation graph (sections/panels/controls) in traversal order");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        std::string activeSection;
        std::string activePanel;
        std::string activeControl;
        bool highlight = false;
        int sectionCount = 0;
        std::string treeJson;
    };

    using O = NavTreeCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the nav graph was dumped" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "activeSection", &O::activeSection, "Active navigation section name (empty if none)" },
        muse::rcommand::Field{ "activePanel", &O::activePanel, "Active navigation panel name (empty if none)" },
        muse::rcommand::Field{ "activeControl", &O::activeControl, "Active navigation control name (empty if none)" },
        muse::rcommand::Field{ "highlight", &O::highlight, "Whether navigation highlight is on" },
        muse::rcommand::Field{ "sectionCount", &O::sectionCount, "Number of navigation sections" },
        muse::rcommand::Field{ "treeJson", &O::treeJson,
                               "JSON array of sections: [{name,order,enabled,active,type,panels:[{name,order,enabled,active,"
                               "direction,controls:[{name,order,column,row,enabled,active}]}]}]" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: set ONE Q_PROPERTY on a control addressed by `target` (objectName) or
//! `path`. `value` is a string parsed to the property's existing type (the confirm-set-field idiom: read the current
//! value to learn the type, convert the string, write via the Qt property system so the setter's NOTIFY fires and QML
//! bindings update). POWERFUL (mutating): --test-gated (the real release protection is no RControlModule + empty
//! allowlist in release, not a redundant second same-predicate guard). Reports the old + applied value.
struct SetControlPropertyCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/set-control-property");
    static const inline auto title = muse::MnemonicString("reprise", "Set control property");
    static const inline auto description = muse::TranslatableString("reprise", "Set one Q_PROPERTY on a control (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string target;       // objectName (either target or path required)
    std::string path;         // child-index chain (alternative to target)
    std::string property;     // required: the Q_PROPERTY name
    std::string value;        // required: the value as a string (converted to the property's type)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &SetControlPropertyCommand::target,
                               "objectName of the control (either target or path is required)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &SetControlPropertyCommand::path,
                               "child-index path from the content item (alternative to target)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "property", &SetControlPropertyCommand::property, "The Q_PROPERTY name to set",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "value", &SetControlPropertyCommand::value,
                               "The value as a string (converted to the property's current type)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;
        std::string name;
        std::string className;
        std::string property;
        std::string oldValue;
        std::string newValue;
    };

    using O = SetControlPropertyCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the property was set" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether a matching control was found" },
        muse::rcommand::Field{ "name", &O::name, "objectName of the control" },
        muse::rcommand::Field{ "className", &O::className, "Class name of the control" },
        muse::rcommand::Field{ "property", &O::property, "The property that was set" },
        muse::rcommand::Field{ "oldValue", &O::oldValue, "The value before the set" },
        muse::rcommand::Field{ "newValue", &O::newValue, "The value read back after the set" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: invoke a Q_INVOKABLE / slot by NAME on a control addressed by `target`
//! (objectName) or `path`, with optional string args. The method is resolved via the meta-object by name + arg count;
//! each string arg is converted to the matching parameter's type, and the return value (if any) is stringified.
//! POWERFUL (mutating): --test-gated like set-control-property (the real release protection is no RControlModule + empty
//! allowlist in release, not a redundant second same-predicate guard).
struct InvokeMethodCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/invoke-method");
    static const inline auto title = muse::MnemonicString("reprise", "Invoke method");
    static const inline auto description = muse::TranslatableString("reprise", "Invoke a Q_INVOKABLE/slot on a control by name (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string target;       // objectName (either target or path required)
    std::string path;         // child-index chain (alternative to target)
    std::string method;       // required: the method name
    std::string argsJson;     // optional: a JSON array of string args, e.g. ["1","true"]

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &InvokeMethodCommand::target,
                               "objectName of the control (either target or path is required)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &InvokeMethodCommand::path,
                               "child-index path from the content item (alternative to target)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "method", &InvokeMethodCommand::method, "The Q_INVOKABLE/slot name to invoke",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "argsJson", &InvokeMethodCommand::argsJson,
                               "JSON array of string args converted to the method's param types (optional; e.g. [\"1\",\"true\"])",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;
        std::string name;
        std::string method;
        int argCount = 0;
        std::string returnValue;
    };

    using O = InvokeMethodCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the method was invoked" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether a matching control + method was found" },
        muse::rcommand::Field{ "name", &O::name, "objectName of the control" },
        muse::rcommand::Field{ "method", &O::method, "The method that was invoked" },
        muse::rcommand::Field{ "argCount", &O::argCount, "Number of args delivered" },
        muse::rcommand::Field{ "returnValue", &O::returnValue, "The stringified return value (empty if void)" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: the live notation SELECTION. Before this there was NO MCP accessor for
//! what is selected -- this reads muse's INotationSelection (none/single/range/list) and, per selected EngravingItem,
//! {type, tick, ticks, staff, track, measureIndex} plus pitch/octave/name for a Note. `elementsJson` is a JSON array
//! encoded as a string. Read-only.
struct GetSelectionCommand {
    static const inline auto id = muse::rcommand::Command("command://score/get-selection");
    static const inline auto title = muse::MnemonicString("action", "Get selection");
    static const inline auto description = muse::TranslatableString("action", "Get the current score selection (elements, type, tick, staff)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        bool isScoreOpen = false;
        std::string state;        // "none" / "single" / "range" / "list"
        bool isNone = true;
        bool isSingle = false;
        bool isRange = false;
        int elementCount = 0;
        //! MCP-coverage gap #4b: the span of a RANGE selection in MuseScore ticks (tickEnd - tickStart); 0 for a single/none
        //! selection. Fixes the thin read-back where only per-element absolute ticks were exposed (no range length).
        int spanTicks = 0;
        std::string elementsJson;
    };

    using O = GetSelectionCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the selection was read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "isScoreOpen", &O::isScoreOpen, "Whether a score is currently open" },
        muse::rcommand::Field{ "state", &O::state, "Selection state: none / single / range / list" },
        muse::rcommand::Field{ "isNone", &O::isNone, "Whether nothing is selected" },
        muse::rcommand::Field{ "isSingle", &O::isSingle, "Whether exactly one element is selected" },
        muse::rcommand::Field{ "isRange", &O::isRange, "Whether a range is selected" },
        muse::rcommand::Field{ "elementCount", &O::elementCount, "Number of selected elements" },
        muse::rcommand::Field{ "spanTicks", &O::spanTicks, "Range selection span in MuseScore ticks (tickEnd - tickStart); 0 for single/none" },
        muse::rcommand::Field{ "elementsJson", &O::elementsJson,
                               "JSON array: [{type,tick,ticks,staff,track,measureIndex,voice,isRest?,durationType?,dots?,"
                               "beatInMeasure?,pitch?,octave?,name?}] -- voice/isRest/durationType/dots/beatInMeasure are present "
                               "for a chord/rest element (MCP-coverage gap #4b); pitch/octave/name for a Note" },
    };
};

//! NOTE Reprise dev MCP/API read-only query (0.38.0, footer text): the score's TITLE/TEXT FRAMES (VBoxes) and the text they
//! carry. Before this there was NO MCP accessor for frame/VBox text -- get-selection exposes element type/tick but not the
//! text CONTENT of a title/footer frame. This walks the score's MeasureBase list, and per VBox frame reports its tick, its
//! position (first frame == title frame; a non-first frame == footer frame) and its texts {style, text, alignH}. It also
//! fills convenience fields so a Reprise-Tester can confirm the 0.38.0 footer routing in one read: the title frame still
//! built (hasTitleFrame/titleText) AND the imported footer credit landed in the native footer VBox (hasFooterText /
//! footerText / footerAlign = left|center|right). `framesJson` is the full JSON array encoded as a string. Read-only,
//! --test-gated (mirrors get-selection).
struct GetFrameTextsCommand {
    static const inline auto id = muse::rcommand::Command("command://score/get-frame-texts");
    static const inline auto title = muse::MnemonicString("action", "Get frame texts");
    static const inline auto description = muse::TranslatableString("action", "Get the score's title/text frame (VBox) texts, styles and alignment");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        bool isScoreOpen = false;
        int frameCount = 0;
        bool hasTitleFrame = false;
        std::string titleText;       // the first (title) frame's texts, joined by " / "
        bool hasFooterText = false;
        std::string footerText;      // the footer frame's texts, joined by " / "
        std::string footerAlign;     // horizontal alignment of the footer text: left / center / right / justify
        //! Layout-width observability for the footer wrap fix (0.38.0). All in engraving units (EVU). footerFits is the
        //! key proof a long footer line is constrained: the widest laid-out footer line (footerMaxLineWidth) is <= the
        //! footer frame's printable content width (footerContentWidth). If a line still overflowed, footerFits is false.
        bool footerFits = true;
        double footerContentWidth = 0.0;
        double footerMaxLineWidth = 0.0;
        std::string framesJson;      // [{tick,index,isTitleFrame,isFooterFrame,frameWidth,contentWidth,texts:[{style,text,alignH,bboxWidth}]}]
    };

    using O = GetFrameTextsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the frames were read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "isScoreOpen", &O::isScoreOpen, "Whether a score is currently open" },
        muse::rcommand::Field{ "frameCount", &O::frameCount, "Number of text/title frames (VBoxes) found" },
        muse::rcommand::Field{ "hasTitleFrame", &O::hasTitleFrame, "Whether the score's first frame is a title VBox" },
        muse::rcommand::Field{ "titleText", &O::titleText, "The title frame's texts, joined by ' / ' (empty if none)" },
        muse::rcommand::Field{ "hasFooterText", &O::hasFooterText, "Whether a non-title footer VBox carrying text was found" },
        muse::rcommand::Field{ "footerText", &O::footerText, "The footer frame's texts, joined by ' / ' (empty if none)" },
        muse::rcommand::Field{ "footerAlign", &O::footerAlign, "Footer text horizontal alignment: left / center / right / justify" },
        muse::rcommand::Field{ "footerFits", &O::footerFits,
                               "True if every laid-out footer line fits within the footer frame's printable content width (the wrap worked)" },
        muse::rcommand::Field{ "footerContentWidth", &O::footerContentWidth, "Footer frame printable content width in engraving units (EVU)" },
        muse::rcommand::Field{ "footerMaxLineWidth", &O::footerMaxLineWidth, "Widest laid-out footer line bbox width in engraving units (EVU)" },
        muse::rcommand::Field{ "framesJson", &O::framesJson,
                               "JSON array: [{tick,index,isTitleFrame,isFooterFrame,frameWidth,contentWidth,texts:[{style,text,alignH,bboxWidth}]}]" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: the notation UNDO/REDO stack -- canUndo/canRedo, the top undo + redo action
//! labels, the total action count and current index, and whether the stack is clean. Reads muse's INotationUndoStack.
//! Pairs with the (non-exposed) Undo/Redo commands so the harness can confirm an edit landed + is reversible. Read-only.
struct UndoStateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/undo-state");
    static const inline auto title = muse::MnemonicString("reprise", "Undo state");
    static const inline auto description = muse::TranslatableString("reprise", "Get the undo/redo stack state (canUndo/canRedo, top labels, depth)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool ok = false;
        std::string error;
        bool projectOpen = false;
        bool canUndo = false;
        bool canRedo = false;
        std::string undoActionName;
        std::string redoActionName;
        int actionCount = 0;
        int currentIndex = 0;
        bool isClean = true;
    };

    using O = UndoStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the undo state was read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "projectOpen", &O::projectOpen, "Whether a project/notation is open" },
        muse::rcommand::Field{ "canUndo", &O::canUndo, "Whether there is an action to undo" },
        muse::rcommand::Field{ "canRedo", &O::canRedo, "Whether there is an action to redo" },
        muse::rcommand::Field{ "undoActionName", &O::undoActionName, "Label of the top undo action (empty if none)" },
        muse::rcommand::Field{ "redoActionName", &O::redoActionName, "Label of the top redo action (empty if none)" },
        muse::rcommand::Field{ "actionCount", &O::actionCount, "Total actions on the undo/redo stack" },
        muse::rcommand::Field{ "currentIndex", &O::currentIndex, "Current index into the undo/redo stack" },
        muse::rcommand::Field{ "isClean", &O::isClean, "Whether the stack is at a clean (saved) state" },
    };
};

//! NOTE Reprise 0.21.0 dev-only (--test gated) AUTOMATION surface (W3: BREADTH). The final tool-adding pass on top of
//! W1 (keys/focus) and W2 (state/drive): synthetic mouse, modal/popup detection, a CURATED (allowlisted, never blanket)
//! command dispatch, log tail, preferences get/set, window activation, delivered-event capture, and OMR import cancel.
//! Every one runs synchronously on the Qt GUI thread and runtime-refuses outside REPRISE_TEST_MODE. The mutating ones
//! (send-mouse, dispatch-command, set-prefs, window-activate, import-cancel) are POWERFUL but carry a SINGLE --test gate
//! like the rest -- the real release protection is that RControlModule is not added (no server) and the allowlist is
//! empty in release, not a second same-predicate guard clause (which would be redundant dead code). Addressing reuses the
//! W2 scheme: a control is named by `target` (objectName) OR by `path` (slash-joined child indices from the window
//! content item). (reprise.capture-region lives with the other capture tools in ScreenshotController / reprisecommands.h.)

//! NOTE Reprise dev MCP/API POWERFUL drive tool: deliver a synthetic MOUSE gesture to a target, via the QPA mouse path
//! (QWindowSystemInterface::handleMouseEvent -> the same window-system route a real mouse takes). `action` is
//! "move" / "press" / "release" / "click" (click = press+release). The point is the center of the control addressed by
//! `target` (objectName) or `path`, or explicit scene `x`/`y` when neither is given. `button` is "left" (default) /
//! "right" / "middle"; `modifiers` is an optional "Ctrl+Shift+..." prefix string. POWERFUL (mutating): --test-gated.
struct SendMouseCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/send-mouse");
    static const inline auto title = muse::MnemonicString("reprise", "Send mouse");
    static const inline auto description = muse::TranslatableString("reprise", "Deliver a synthetic mouse gesture (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string action;    // "move" / "press" / "release" / "click" (default "click")
    std::string target;    // optional: objectName of the control to click (point = its center)
    std::string path;      // optional: child-index path of the control (point = its center)
    double x = -1;         // optional: explicit scene x (used when neither target nor path is given)
    double y = -1;         // optional: explicit scene y
    std::string button;    // optional: "left" (default) / "right" / "middle"
    std::string modifiers; // optional: "Ctrl+Shift+..." modifier prefix

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "action", &SendMouseCommand::action,
                               "Gesture: 'move' / 'press' / 'release' / 'click' (default 'click')",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "target", &SendMouseCommand::target,
                               "objectName of the control to click; the point is its center (optional)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &SendMouseCommand::path,
                               "child-index path of the control to click (optional; alternative to target)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "x", &SendMouseCommand::x, "Explicit scene x (optional; used when no target/path)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "y", &SendMouseCommand::y, "Explicit scene y (optional; used when no target/path)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "button", &SendMouseCommand::button, "Mouse button: 'left' (default) / 'right' / 'middle'",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "modifiers", &SendMouseCommand::modifiers,
                               "Modifier prefix, e.g. 'Ctrl+Shift+' (optional)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string action;
        std::string button;
        std::string window;
        std::string target;    // objectName(class) of the control hit (empty for explicit x/y)
        double x = 0;          // scene point the event was delivered at
        double y = 0;
    };

    using O = SendMouseCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the mouse gesture was delivered" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "action", &O::action, "The gesture delivered" },
        muse::rcommand::Field{ "button", &O::button, "The button used" },
        muse::rcommand::Field{ "window", &O::window, "Class + title of the window the gesture was delivered to" },
        muse::rcommand::Field{ "target", &O::target, "objectName(class) of the control hit (empty for explicit x/y)" },
        muse::rcommand::Field{ "x", &O::x, "Scene x the event was delivered at" },
        muse::rcommand::Field{ "y", &O::y, "Scene y the event was delivered at" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: detect + report the current modal popup / menu / overlay. Two cases: a
//! separate QQuickWindow layered above the main window (a dialog/popup/menu lives in its OWN window), reported with
//! class/title/geometry/visible; or, when the top window IS the main window, an in-scene visible Popup/Menu/Overlay/
//! Dropdown item found by a class-name scan of the main window content tree. With `capture=true` and a separate popup
//! window, grabs it to a PNG (reusing the --test content guard) and returns the path. Read-only (capture writes a PNG
//! only). Pairs with capture-screenshot target='dialog' and list-dialogs.
struct ModalPopupCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/modal-popup");
    static const inline auto title = muse::MnemonicString("reprise", "Modal popup");
    static const inline auto description = muse::TranslatableString("reprise", "Detect and report the current modal popup / menu / overlay");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    bool capture = false;      // optional: also grab a separate popup window to a PNG
    std::string path;          // optional: output PNG path override (capture only)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "capture", &ModalPopupCommand::capture,
                               "Also grab a separate popup WINDOW to a PNG (optional; default false)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "path", &ModalPopupCommand::path,
                               "Output PNG path override when capture=true (optional)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool hasPopup = false;
        std::string kind;          // "window" (separate QQuickWindow) / "item" (in-scene) / "" (none)
        std::string name;          // objectName
        std::string className;
        std::string title;         // window title (window kind only)
        bool isMainWindow = false; // true when the top window is just the main window (no separate popup)
        bool visible = false;
        double x = 0;
        double y = 0;
        double w = 0;
        double h = 0;
        std::string capturePath;   // written PNG path (capture=true, window kind)
    };

    using O = ModalPopupCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the query ran" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "hasPopup", &O::hasPopup, "Whether a modal popup / menu / overlay was found" },
        muse::rcommand::Field{ "kind", &O::kind, "'window' (separate window), 'item' (in-scene), or '' (none)" },
        muse::rcommand::Field{ "name", &O::name, "objectName of the popup" },
        muse::rcommand::Field{ "className", &O::className, "Class name of the popup" },
        muse::rcommand::Field{ "title", &O::title, "Window title (window kind only)" },
        muse::rcommand::Field{ "isMainWindow", &O::isMainWindow, "True when the top window is only the main window" },
        muse::rcommand::Field{ "visible", &O::visible, "Whether the popup is visible" },
        muse::rcommand::Field{ "x", &O::x, "Scene/screen x of the popup" },
        muse::rcommand::Field{ "y", &O::y, "Scene/screen y of the popup" },
        muse::rcommand::Field{ "w", &O::w, "Width of the popup" },
        muse::rcommand::Field{ "h", &O::h, "Height of the popup" },
        muse::rcommand::Field{ "capturePath", &O::capturePath, "Written PNG path (capture=true, window kind; else empty)" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: dispatch an existing registered command by its path, but ONLY from a
//! CURATED allowlist of safe, named, non-destructive commands (navigation / selection / undo / redo / cancel). This is
//! deliberately NOT a blanket pass-through to all ~450 editing commands (that is the Rev-3 don't-build item): any path
//! not on the curated list is refused. `path` is the command path (e.g. "notation/undo", "notation/select/next-item").
//! POWERFUL (mutating): --test-gated. The command runs on the GUI thread; the handler pumps the event loop until the dispatch
//! promise resolves (bounded) so the result is reported in-call.
struct DispatchCommandCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/dispatch-command");
    static const inline auto title = muse::MnemonicString("reprise", "Dispatch command");
    static const inline auto description = muse::TranslatableString("reprise", "Dispatch a curated, named command by path (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string path;      // required: the command path, e.g. "notation/undo"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "path", &DispatchCommandCommand::path,
                               "Command path from the curated allowlist, e.g. 'notation/undo', 'notation/select/next-item'"
                               " (a path not on the allowlist is refused)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string path;          // the path dispatched
        bool allowed = false;      // whether the path was on the curated allowlist
        bool dispatched = false;   // whether the dispatch was issued (the command is queued to run)
        bool resolved = false;     // whether the dispatch promise resolved IN-CALL (many commands run after return)
        bool succeeded = false;    // when resolved: whether the command returned ok
        std::string retCode;       // when resolved: the command's Ret code/text
        std::string note;          // when not resolved in-call: how to observe the effect
    };

    using O = DispatchCommandCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the dispatch was issued (allowed + dispatched)" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "path", &O::path, "The command path dispatched" },
        muse::rcommand::Field{ "allowed", &O::allowed, "Whether the path was on the curated allowlist" },
        muse::rcommand::Field{ "dispatched", &O::dispatched, "Whether the dispatch was issued (command queued to run)" },
        muse::rcommand::Field{ "resolved", &O::resolved, "Whether the dispatch promise resolved during this call" },
        muse::rcommand::Field{ "succeeded", &O::succeeded, "When resolved: whether the command returned ok" },
        muse::rcommand::Field{ "retCode", &O::retCode, "When resolved: the command's Ret code/text" },
        muse::rcommand::Field{ "note", &O::note, "When not resolved in-call: how to observe the effect" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: tail the current Reprise session log. Picks the NEWEST *.log in
//! <userAppDataPath>/logs (excluding the audio-plugin-registration log), the same selection buildLogTailAttachment uses,
//! and returns its last `lines` lines (default 200), capped to `maxBytes` (default 65536). Read-only.
struct ReadLogCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/read-log");
    static const inline auto title = muse::MnemonicString("reprise", "Read log");
    static const inline auto description = muse::TranslatableString("reprise", "Tail the current Reprise session log");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    int lines = 200;       // optional: number of trailing lines (default 200)
    int maxBytes = 65536;  // optional: byte cap read from the tail (default 64 KiB)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "lines", &ReadLogCommand::lines, "Number of trailing lines to return (optional; default 200)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "maxBytes", &ReadLogCommand::maxBytes, "Byte cap read from the tail (optional; default 65536)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string logFile;   // absolute path of the chosen log
        int lineCount = 0;
        std::string text;      // the tail text
    };

    using O = ReadLogCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the log was read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "logFile", &O::logFile, "Absolute path of the log read" },
        muse::rcommand::Field{ "lineCount", &O::lineCount, "Number of lines returned" },
        muse::rcommand::Field{ "text", &O::text, "The tail text" },
    };
};

//! NOTE Reprise dev MCP/API read-only query: read muse preferences. With no `filter`, returns every setting
//! (module/key/value/default/canBeManuallyEdited); `filter` (optional) keeps only keys whose "module/key" contains the
//! substring (case-insensitive). `settingsJson` is a JSON array encoded as a string. Read-only.
struct GetPrefsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/get-prefs");
    static const inline auto title = muse::MnemonicString("reprise", "Get preferences");
    static const inline auto description = muse::TranslatableString("reprise", "Read muse preferences (optionally filtered by key substring)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string filter;    // optional: case-insensitive "module/key" substring filter

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "filter", &GetPrefsCommand::filter,
                               "Case-insensitive 'module/key' substring filter (optional; empty = all)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        int count = 0;
        std::string settingsJson;
    };

    using O = GetPrefsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the preferences were read" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "count", &O::count, "Number of settings returned" },
        muse::rcommand::Field{ "settingsJson", &O::settingsJson,
                               "JSON array: [{module,key,value,default,type,canBeManuallyEdited}]" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: set one muse preference. The key MUST already exist (so a typo cannot
//! create a junk setting); the string `value` is converted to the existing setting's Val type, then written with
//! setLocalValue. POWERFUL (mutating): --test-gated. Reports the old + applied value. (Scoped sensibly: existing-keys-only, and
//! the whole surface is --test-only, so a bad write cannot reach an end-user config.)
struct SetPrefsCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/set-prefs");
    static const inline auto title = muse::MnemonicString("reprise", "Set preference");
    static const inline auto description = muse::TranslatableString("reprise", "Set one existing muse preference (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string module;    // required: the setting's module name
    std::string key;       // required: the setting's key
    std::string value;     // required: the value as a string (converted to the setting's type)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "module", &SetPrefsCommand::module, "The setting's module name",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "key", &SetPrefsCommand::key, "The setting's key (must already exist)",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "value", &SetPrefsCommand::value, "The value as a string (converted to the setting's type)",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;
        std::string module;
        std::string key;
        std::string type;
        std::string oldValue;
        std::string newValue;
    };

    using O = SetPrefsCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the preference was set" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether the key already existed" },
        muse::rcommand::Field{ "module", &O::module, "The setting's module" },
        muse::rcommand::Field{ "key", &O::key, "The setting's key" },
        muse::rcommand::Field{ "type", &O::type, "The setting's Val type" },
        muse::rcommand::Field{ "oldValue", &O::oldValue, "The value before the set" },
        muse::rcommand::Field{ "newValue", &O::newValue, "The value read back after the set" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: activate / raise a window by name via the QPA focus-window path (the
//! same handleFocusWindowChanged route send-key uses so a hidden --test window becomes the shortcut-map's active
//! window). `target` matches a window's objectName OR title; with no target the resolved target window (focus/top/main)
//! is activated. POWERFUL (mutating): --test-gated. Reports the activated window + whether it is now the focus window.
struct WindowActivateCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/window-activate");
    static const inline auto title = muse::MnemonicString("reprise", "Activate window");
    static const inline auto description = muse::TranslatableString("reprise", "Activate/raise a window by name (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string target;    // optional: objectName or title of the window (default = the resolved target window)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "target", &WindowActivateCommand::target,
                               "objectName or title of the window to activate (optional; default = focus/top/main)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;
        std::string windowClass;
        std::string windowTitle;
        bool isFocusWindow = false;
        double x = 0;
        double y = 0;
        double w = 0;
        double h = 0;
    };

    using O = WindowActivateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the window was activated" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether a matching window was found" },
        muse::rcommand::Field{ "windowClass", &O::windowClass, "Class of the activated window" },
        muse::rcommand::Field{ "windowTitle", &O::windowTitle, "Title of the activated window" },
        muse::rcommand::Field{ "isFocusWindow", &O::isFocusWindow, "Whether it is now the focus window" },
        muse::rcommand::Field{ "x", &O::x, "Window x" },
        muse::rcommand::Field{ "y", &O::y, "Window y" },
        muse::rcommand::Field{ "w", &O::w, "Window width" },
        muse::rcommand::Field{ "h", &O::h, "Window height" },
    };
};

//! NOTE Reprise dev MCP/API read-only control surface: capture delivered input/navigation events to prove what an
//! injected key/mouse actually did. `action` is "start" (install an app-level event filter), "stop" (remove it),
//! "get" (return the captured list), or "clear" (empty the list, keep capturing). Each captured event is
//! {i, type, target, class, detail} where detail carries the key name / button / etc. `eventsJson` is a JSON array
//! encoded as a string. Read-only (it only observes).
struct EventCaptureCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/event-capture");
    static const inline auto title = muse::MnemonicString("reprise", "Event capture");
    static const inline auto description = muse::TranslatableString("reprise", "Start/stop/get captured input + navigation events");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    std::string action;    // "start" / "stop" / "get" / "clear"
    int max = 400;         // optional: cap on events kept/returned (default 400)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "action", &EventCaptureCommand::action,
                               "'start' / 'stop' / 'get' / 'clear'",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "max", &EventCaptureCommand::max, "Cap on events kept/returned (optional; default 400)",
                               muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string action;
        bool capturing = false;
        int count = 0;
        std::string eventsJson;
    };

    using O = EventCaptureCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the action ran" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "action", &O::action, "The action performed" },
        muse::rcommand::Field{ "capturing", &O::capturing, "Whether capture is currently on" },
        muse::rcommand::Field{ "count", &O::count, "Number of events currently held" },
        muse::rcommand::Field{ "eventsJson", &O::eventsJson, "JSON array: [{i,type,target,class,detail}]" },
    };
};

//! NOTE Reprise dev MCP/API POWERFUL drive tool: cancel a running OMR import. The ONLY true in-process abort is the
//! progress popup's own Cancel path (ImportProgressModel::cancel -> AudiverisRunner::cancel, which kills the Audiveris
//! process AND abandons the run so nothing respawns). This reaches that live QML model through the globally-registered
//! progress window and invokes cancel(). If an import is running but the progress model is not reachable (e.g. between
//! phases, no window registered), it does NOT fake success: it reports that an in-process cancel is not available right
//! now and that restarting Reprise is the reliable abort. POWERFUL (mutating): --test-gated.
struct ImportCancelCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/import-cancel");
    static const inline auto title = muse::MnemonicString("reprise", "Import cancel");
    static const inline auto description = muse::TranslatableString("reprise", "Cancel a running OMR import (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    struct Output {
        bool ok = false;
        std::string error;
        bool wasActive = false;    // an import was running when called
        bool cancelled = false;    // the in-process cancel path was invoked
        std::string note;          // honest capability note when cancel was not reachable
    };

    using O = ImportCancelCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the request was handled" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "wasActive", &O::wasActive, "Whether an import was running when called" },
        muse::rcommand::Field{ "cancelled", &O::cancelled, "Whether the in-process cancel path was invoked" },
        muse::rcommand::Field{ "note", &O::note, "Honest capability note when an in-process cancel was not reachable" },
    };
};

//! NOTE Reprise 0.21.4 "instrument selection S1" dev-only (--test gated) oracle tools. assign-instrument drives the real
//! compensation engine (partinstrumentassign) so a MusicXML export diff can verify the written/sounding split, and
//! guess-instrument-for-name runs the shipped auto-guess on a bare name. Both carry the standard three gates (no
//! RControlModule / empty allowlist in release + runtime refusal outside REPRISE_TEST_MODE).

//! NOTE Reprise dev MCP/API POWERFUL drive tool (the correctness risk): assign a real instrument to one
//! part and apply the compensating DOWN transpose so WRITTEN pitches stay equal to the printed scan and the SOUNDING
//! pitch becomes correct (partinstrumentassign::assignInstrumentToPart). The part is named by `partId` (muse::ID string),
//! or by `partIndex` into the master score's parts when partId is empty. `templateId` is an instruments.xml id (e.g.
//! "bb-clarinet", "alto-saxophone", "horn", "tenor-saxophone"). The output reports the template transpose + the
//! octave/reduced split actually applied so a MusicXML export diff can be checked against it. POWERFUL (mutating):
//! --test-gated (the real release protection is no RControlModule + empty allowlist in release).
struct AssignInstrumentCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/assign-instrument");
    static const inline auto title = muse::MnemonicString("reprise", "Assign instrument");
    static const inline auto description
        = muse::TranslatableString("reprise", "Assign an instrument to a part + apply the compensating transpose (dev/--test only, powerful)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    int partIndex = -1;        // part index into the master score (used when partId is empty)
    std::string partId;        // muse::ID string of the part (preferred when set)
    std::string templateId;    // instruments.xml id, e.g. "bb-clarinet"

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "partIndex", &AssignInstrumentCommand::partIndex,
                               "Part index into the master score's parts (used when partId is empty; default -1)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "partId", &AssignInstrumentCommand::partId,
                               "muse::ID string of the part (preferred when set; alternative to partIndex)",
                               muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "templateId", &AssignInstrumentCommand::templateId,
                               "instruments.xml template id, e.g. 'bb-clarinet'",
                               muse::rcommand::Presence::Required },
    };

    struct Output {
        bool ok = false;
        std::string error;
        bool found = false;            // the part + template were both resolved
        std::string partId;            // the resolved part's id
        std::string templateId;
        std::string instrumentName;
        int transposeDiatonic = 0;     // template transpose (written -> sounding)
        int transposeChromatic = 0;
        int octavesDown = 0;           // Perfect-Octave DOWN steps applied
        int reducedIntervalIndex = -1; // allIntervals index of the reduced DOWN component (-1 = none)
        bool compensated = false;      // false for a non-transposing template (replace only)
        int staffStart = 0;
        int staffEnd = 0;
    };

    using O = AssignInstrumentCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the assignment + compensation succeeded" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "found", &O::found, "Whether the part and the template were both resolved" },
        muse::rcommand::Field{ "partId", &O::partId, "The resolved part's muse::ID string" },
        muse::rcommand::Field{ "templateId", &O::templateId, "The instrument template id applied" },
        muse::rcommand::Field{ "instrumentName", &O::instrumentName, "The template's track name" },
        muse::rcommand::Field{ "transposeDiatonic", &O::transposeDiatonic, "Template transpose diatonic steps (written -> sounding)" },
        muse::rcommand::Field{ "transposeChromatic", &O::transposeChromatic, "Template transpose chromatic (semitones, written -> sounding)" },
        muse::rcommand::Field{ "octavesDown", &O::octavesDown, "Perfect-Octave DOWN steps applied as compensation" },
        muse::rcommand::Field{ "reducedIntervalIndex", &O::reducedIntervalIndex,
                               "allIntervals index of the reduced DOWN interval applied (-1 = none)" },
        muse::rcommand::Field{ "compensated", &O::compensated, "Whether a compensating transpose was applied (false = non-transposing template)" },
        muse::rcommand::Field{ "staffStart", &O::staffStart, "First staff index of the part (inclusive)" },
        muse::rcommand::Field{ "staffEnd", &O::staffEnd, "One past the last staff index of the part (exclusive)" },
    };
};

//! NOTE Reprise dev MCP/API read-only ORACLE (0.21.4 S1): run the SHIPPED F1 auto-guess (normalizeInstrumentName ->
//! searchTemplateForInstrNameList / musicXmlId -> classifyInstrumentForPart, the SAME function the Confirm dialog's rows use)
//! on a bare part name, with no scan needed. --test-gated like the other S1 tools.
struct GuessInstrumentForNameCommand {
    static const inline auto id = muse::rcommand::Command("command://reprise/guess-instrument-for-name");
    static const inline auto title = muse::MnemonicString("reprise", "Guess instrument for name");
    static const inline auto description
        = muse::TranslatableString("reprise", "Run the shipped instrument auto-guess on a part name (dev/--test only)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::None;

    std::string name;                       // the recognized <part-name> as scanned
    std::string detected = "Grand Piano";   // the importer-detected trackName (Audiveris default)
    std::string detectedMusicXmlId;         // the importer-detected musicXmlId (default empty)

    static const inline auto input = std::tuple {
        muse::rcommand::Field{ "name", &GuessInstrumentForNameCommand::name, "The recognized part name, e.g. 'Clarinet in B♭'",
                               muse::rcommand::Presence::Required },
        muse::rcommand::Field{ "detected", &GuessInstrumentForNameCommand::detected,
                               "Importer-detected instrument trackName (default 'Grand Piano')", muse::rcommand::Presence::Optional },
        muse::rcommand::Field{ "detectedMusicXmlId", &GuessInstrumentForNameCommand::detectedMusicXmlId,
                               "Importer-detected musicXmlId (default empty)", muse::rcommand::Presence::Optional },
    };

    struct Output {
        bool ok = false;
        std::string error;
        std::string input;
        std::string normalized;
        std::string resolvedTemplateId;
        std::string resolvedTemplateName;
        bool isTransposing = false;
        std::string transposeLabel;
        std::string guessState;
        std::string badgeText;
        std::string rawTemplateId;      // unfiltered scorer hit (may be set for a non-confident regex fallback)
    };

    using O = GuessInstrumentForNameCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "ok", &O::ok, "Whether the request was handled" },
        muse::rcommand::Field{ "error", &O::error, "Error message (empty on success)" },
        muse::rcommand::Field{ "input", &O::input, "The input name echoed" },
        muse::rcommand::Field{ "normalized", &O::normalized, "normalizeInstrumentName(input)" },
        muse::rcommand::Field{ "resolvedTemplateId", &O::resolvedTemplateId, "Chosen template id (empty when Unmatched)" },
        muse::rcommand::Field{ "resolvedTemplateName", &O::resolvedTemplateName, "Chosen template track name (empty when Unmatched)" },
        muse::rcommand::Field{ "isTransposing", &O::isTransposing, "Whether the chosen template transposes" },
        muse::rcommand::Field{ "transposeLabel", &O::transposeLabel, "Key label e.g. B♭ / E♭ / F (empty if concert)" },
        muse::rcommand::Field{ "guessState", &O::guessState, "Confident or Unmatched" },
        muse::rcommand::Field{ "badgeText", &O::badgeText, "'guessed' or 'please assign'" },
        muse::rcommand::Field{ "rawTemplateId", &O::rawTemplateId, "Unfiltered scorer template id (diagnostic)" },
    };
};
}
