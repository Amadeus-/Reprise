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

#include "automationcontroller.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QList>
#include <QMetaMethod>
#include <QMetaObject>
#include <QMetaType>
#include <QPointF>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QWindow>

//! NOTE The QPA window-system interface is what lets a SYNTHETIC key drive muse navigation. Delivering via
//! QWindowSystemInterface::handleKeyEvent routes through QGuiApplicationPrivate::processKeyEvent -> Qt's QShortcutMap,
//! which is where muse's QML-Shortcut-bound nav actions (nav-next-panel = Tab, nav-next-section = F6, ...) fire. A
//! plain QCoreApplication::sendEvent(window, keyEvent) would bypass the shortcut map and NOT drive muse nav. Needs
//! Qt6::GuiPrivate (linked in this module's CMakeLists). REPRISE DIVERGENCE (src\reprise). The same QPA path carries a
//! synthetic MOUSE event (handleMouseEvent) for W3's reprise.send-mouse.
#include <qpa/qwindowsysteminterface.h>

#include "global/settings.h"
#include "global/io/path.h"

#include "capturecontentvisibleguard.h"

#include "ui/inavigation.h"

#include "notation/inotation.h"
#include "notation/imasternotation.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"
#include "notation/inotationundostack.h"
#include "notation/inotationelements.h"

#include "engraving/dom/engravingitem.h"
#include "engraving/dom/note.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/chordrest.h"
#include "engraving/dom/durationtype.h"
#include "engraving/dom/select.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/box.h"
#include "engraving/dom/text.h"
#include "engraving/dom/mscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/score.h"
#include "engraving/dom/masterscore.h"

#include "global/log.h"

#include "automationsupport.h"
#include "partinstrumentassign.h"
#include "partinstrumentguess.h"

using namespace mu;
using namespace mu::reprise;
using namespace mu::reprise::automation;
using namespace muse;

namespace {
//! One QML item as a JSON node: {path, i, name, class, visible, enabled, focusOnTab, activeFocus, x, y, w, h, text,
//! childCount}. `text` is only added when the item has a non-empty "text" property. Scene coords so the geometry lines
//! up with capture-screenshot output.
QJsonObject describeItemNode(QQuickItem* item, const QString& path, int i)
{
    QJsonObject e;
    e["path"] = path;
    e["i"] = i;
    e["name"] = item->objectName();
    e["class"] = QString::fromLatin1(item->metaObject()->className());
    e["visible"] = item->isVisible();
    e["enabled"] = item->isEnabled();
    e["focusOnTab"] = item->activeFocusOnTab();
    e["activeFocus"] = item->hasActiveFocus();

    const QPointF sp = item->mapToScene(QPointF(0, 0));
    e["x"] = sp.x();
    e["y"] = sp.y();
    e["w"] = item->width();
    e["h"] = item->height();
    e["childCount"] = item->childItems().size();

    const QVariant tv = item->property("text");
    if (tv.isValid() && tv.canConvert<QString>())
    {
        const QString t = tv.toString();
        if (!t.isEmpty())
        {
            e["text"] = t;
        }
    }

    return e;
}

//! Depth-first collect every item under `item` (inclusive) into `out`, each carrying its child-index `path`, until
//! `max` nodes are reached. childItems() order is the addressing order itemByPath() walks.
void collectTree(QQuickItem* item, const QString& path, int& count, int max, QJsonArray& out)
{
    if (!item || count >= max)
    {
        return;
    }

    out.append(describeItemNode(item, path, count));
    ++count;

    const QList<QQuickItem*> children = item->childItems();
    for (int c = 0; c < children.size() && count < max; ++c)
    {
        collectTree(children.at(c), path + "/" + QString::number(c), count, max, out);
    }
}

//! True when a class name looks like an interactive control type. muse QML controls commonly set focusOnTab=false and
//! carry no objectName, so a class-name heuristic is needed to surface them (buttons, fields, checkboxes, ...).
bool isInteractiveClass(const QString& cls)
{
    static const char* const kParts[] = {
        "Button", "TextField", "TextInput", "TextArea", "TextEdit", "CheckBox", "RadioButton",
        "ComboBox", "Dropdown", "MenuItem", "TabButton", "Slider", "SpinBox", "MouseArea", "ListItemBlank"
    };
    for (const char* p : kParts)
    {
        if (cls.contains(QLatin1String(p)))
        {
            return true;
        }
    }

    return false;
}

//! Depth-first collect the INTERACTIVE/addressable items under `item`: a non-empty objectName, OR focus-on-tab, OR an
//! interactive-looking class. The effective-visibility flag is REPORTED (describeItemNode) but NOT used as a filter --
//! in --test the whole window is hidden, so effective isVisible() is always false and would suppress everything. The
//! whole subtree is still walked for children, but non-interactive nodes are not emitted.
void collectControls(QQuickItem* item, const QString& path, int& count, int max, QJsonArray& out)
{
    if (!item || count >= max)
    {
        return;
    }

    const bool interactive = !item->objectName().isEmpty()
                             || item->activeFocusOnTab()
                             || isInteractiveClass(QString::fromLatin1(item->metaObject()->className()));
    if (interactive)
    {
        out.append(describeItemNode(item, path, count));
        ++count;
    }

    const QList<QQuickItem*> children = item->childItems();
    for (int c = 0; c < children.size() && count < max; ++c)
    {
        collectControls(children.at(c), path + "/" + QString::number(c), count, max, out);
    }
}
}

void AutomationController::init()
{
    //! Explicit std::function selects the exact HasOutput onRequest overload (auto-marshals Output -> structuredContent),
    //! mirroring ImportPdfController / ScreenshotController registration.
    commandDispatcher()->onRequest<SendKeyCommand>(
        this, std::function<muse::RetVal<SendKeyCommand::Output>(const SendKeyCommand&)>(
            [this](const SendKeyCommand& c) { return sendKey(c); }));

    commandDispatcher()->onRequest<TypeTextCommand>(
        this, std::function<muse::RetVal<TypeTextCommand::Output>(const TypeTextCommand&)>(
            [this](const TypeTextCommand& c) { return typeText(c); }));

    commandDispatcher()->onRequest<GetFocusCommand>(
        this, std::function<muse::RetVal<GetFocusCommand::Output>()>(
            [this]() { return getFocus(); }));

    commandDispatcher()->onRequest<FocusChainDumpCommand>(
        this, std::function<muse::RetVal<FocusChainDumpCommand::Output>(const FocusChainDumpCommand&)>(
            [this](const FocusChainDumpCommand& c) { return focusChainDump(c); }));

    commandDispatcher()->onRequest<GetNavStateCommand>(
        this, std::function<muse::RetVal<GetNavStateCommand::Output>()>(
            [this]() { return getNavState(); }));

    //! ---- W2 (STATE + DRIVE) ----
    commandDispatcher()->onRequest<ListControlsCommand>(
        this, std::function<muse::RetVal<ListControlsCommand::Output>(const ListControlsCommand&)>(
            [this](const ListControlsCommand& c) { return listControls(c); }));

    commandDispatcher()->onRequest<GetControlStateCommand>(
        this, std::function<muse::RetVal<GetControlStateCommand::Output>(const GetControlStateCommand&)>(
            [this](const GetControlStateCommand& c) { return getControlState(c); }));

    commandDispatcher()->onRequest<ItemTreeCommand>(
        this, std::function<muse::RetVal<ItemTreeCommand::Output>(const ItemTreeCommand&)>(
            [this](const ItemTreeCommand& c) { return itemTree(c); }));

    commandDispatcher()->onRequest<NavTreeCommand>(
        this, std::function<muse::RetVal<NavTreeCommand::Output>()>(
            [this]() { return navTree(); }));

    commandDispatcher()->onRequest<SetControlPropertyCommand>(
        this, std::function<muse::RetVal<SetControlPropertyCommand::Output>(const SetControlPropertyCommand&)>(
            [this](const SetControlPropertyCommand& c) { return setControlProperty(c); }));

    commandDispatcher()->onRequest<InvokeMethodCommand>(
        this, std::function<muse::RetVal<InvokeMethodCommand::Output>(const InvokeMethodCommand&)>(
            [this](const InvokeMethodCommand& c) { return invokeMethod(c); }));

    commandDispatcher()->onRequest<GetSelectionCommand>(
        this, std::function<muse::RetVal<GetSelectionCommand::Output>()>(
            [this]() { return getSelection(); }));

    commandDispatcher()->onRequest<GetFrameTextsCommand>(
        this, std::function<muse::RetVal<GetFrameTextsCommand::Output>()>(
            [this]() { return getFrameTexts(); }));

    commandDispatcher()->onRequest<UndoStateCommand>(
        this, std::function<muse::RetVal<UndoStateCommand::Output>()>(
            [this]() { return undoState(); }));

    //! ---- W3 (BREADTH) ----
    commandDispatcher()->onRequest<SendMouseCommand>(
        this, std::function<muse::RetVal<SendMouseCommand::Output>(const SendMouseCommand&)>(
            [this](const SendMouseCommand& c) { return sendMouse(c); }));

    commandDispatcher()->onRequest<ModalPopupCommand>(
        this, std::function<muse::RetVal<ModalPopupCommand::Output>(const ModalPopupCommand&)>(
            [this](const ModalPopupCommand& c) { return modalPopup(c); }));

    commandDispatcher()->onRequest<DispatchCommandCommand>(
        this, std::function<muse::RetVal<DispatchCommandCommand::Output>(const DispatchCommandCommand&)>(
            [this](const DispatchCommandCommand& c) { return dispatchCommand(c); }));

    commandDispatcher()->onRequest<ReadLogCommand>(
        this, std::function<muse::RetVal<ReadLogCommand::Output>(const ReadLogCommand&)>(
            [this](const ReadLogCommand& c) { return readLog(c); }));

    commandDispatcher()->onRequest<GetPrefsCommand>(
        this, std::function<muse::RetVal<GetPrefsCommand::Output>(const GetPrefsCommand&)>(
            [this](const GetPrefsCommand& c) { return getPrefs(c); }));

    commandDispatcher()->onRequest<SetPrefsCommand>(
        this, std::function<muse::RetVal<SetPrefsCommand::Output>(const SetPrefsCommand&)>(
            [this](const SetPrefsCommand& c) { return setPrefs(c); }));

    commandDispatcher()->onRequest<WindowActivateCommand>(
        this, std::function<muse::RetVal<WindowActivateCommand::Output>(const WindowActivateCommand&)>(
            [this](const WindowActivateCommand& c) { return windowActivate(c); }));

    commandDispatcher()->onRequest<EventCaptureCommand>(
        this, std::function<muse::RetVal<EventCaptureCommand::Output>(const EventCaptureCommand&)>(
            [this](const EventCaptureCommand& c) { return eventCapture(c); }));

    commandDispatcher()->onRequest<ImportCancelCommand>(
        this, std::function<muse::RetVal<ImportCancelCommand::Output>()>(
            [this]() { return importCancel(); }));

    //! ---- S1 (instrument selection) KEYSTONE SCAFFOLDING ----
    commandDispatcher()->onRequest<AssignInstrumentCommand>(
        this, std::function<muse::RetVal<AssignInstrumentCommand::Output>(const AssignInstrumentCommand&)>(
            [this](const AssignInstrumentCommand& c) { return assignInstrument(c); }));

    commandDispatcher()->onRequest<GuessInstrumentForNameCommand>(
        this, std::function<muse::RetVal<GuessInstrumentForNameCommand::Output>(const GuessInstrumentForNameCommand&)>(
            [this](const GuessInstrumentForNameCommand& c) { return guessInstrumentForName(c); }));

    return;
}

QWindow* AutomationController::resolveTargetWindow(QQuickWindow** outQuick) const
{
    //! Prefer the window that actually holds keyboard focus; fall back to the top interactive window (a modal dialog),
    //! then the main window. This is the window a real key press would reach.
    QWindow* w = QGuiApplication::focusWindow();
    if (!w)
    {
        w = interactive() ? interactive()->topWindow() : nullptr;
    }
    if (!w)
    {
        w = mainWindow() ? mainWindow()->qWindow() : nullptr;
    }

    if (outQuick)
    {
        *outQuick = qobject_cast<QQuickWindow*>(w);
    }

    return w;
}

std::string AutomationController::navStateString() const
{
    if (!navigationController())
    {
        return "-";
    }

    auto name = [](const auto* nav) -> std::string
    {
        return nav ? nav->name().toStdString() : std::string("-");
    };

    return name(navigationController()->activeSection()) + " > "
           + name(navigationController()->activePanel()) + " > "
           + name(navigationController()->activeControl());
}

void AutomationController::ensureActiveForInput(QWindow* w)
{
    if (!w)
    {
        return;
    }

    //! The load-bearing step for hidden --test windows: set this window as the QPA focus window so
    //! QGuiApplication::focusWindow() is non-null and QShortcutMap::correctContext accepts the dialog's WindowShortcuts
    //! (muse nav). Without this a synthetic Tab reaches the window but muse's nav-next-panel shortcut never matches.
    QWindowSystemInterface::handleFocusWindowChanged(w, Qt::OtherFocusReason);
    w->requestActivate();
    QWindowSystemInterface::flushWindowSystemEvents();
}

std::string AutomationController::focusItemDescription(QQuickWindow* quick) const
{
    if (quick && quick->activeFocusItem())
    {
        return describeObject(quick->activeFocusItem());
    }

    return describeObject(QGuiApplication::focusObject());
}

muse::RetVal<SendKeyCommand::Output> AutomationController::sendKey(const SendKeyCommand& cmd)
{
    using RV = muse::RetVal<SendKeyCommand::Output>;

    SendKeyCommand::Output out;

    //! Dev-only: never usable in a normal user session (belt-and-suspenders beside the server-start + allowlist gates).
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const KeySpec spec = parseKeySpec(cmd.key);
    if (!spec.ok)
    {
        out.error = "could not parse key spec '" + cmd.key + "'";
        return RV::make_ok(out);
    }

    out.key = QKeySequence(spec.key).toString().toStdString();
    out.modifiers = modifiersToString(spec.mods);

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!w)
    {
        out.error = "no window to deliver the key to";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    //! Optional explicit focus target: find the item by objectName in the quick window and force focus to it first.
    if (!cmd.target.empty() && quick)
    {
        QQuickItem* item = findItemByObjectName(quick->contentItem(), QString::fromStdString(cmd.target));
        if (!item)
        {
            out.error = "no item with objectName '" + cmd.target + "' in the focused window";
            return RV::make_ok(out);
        }

        item->forceActiveFocus();
        settle(30);
    }

    //! Make this the active focus window so Qt's shortcut map routes the key here (hidden/offscreen --test windows are
    //! not auto-activated, which otherwise blocks muse's WindowShortcut nav). Do this BEFORE reading the "before" state.
    ensureActiveForInput(w);

    out.focusBefore = focusItemDescription(quick);
    out.navBefore = navStateString();

    //! Deliver the real key sequence via the QPA path (see the handleKeyEvent include note). processKeyEvent synthesizes
    //! the ShortcutOverride itself, so KeyPress + KeyRelease is the full sequence; flush processes it synchronously.
    const QString text = spec.text;
    QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyPress, spec.key, spec.mods, text);
    QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyRelease, spec.key, spec.mods, text);
    QWindowSystemInterface::flushWindowSystemEvents();

    //! SETTLE/FLUSH decision (documented, TRACED in W1 dogfood): muse navigation changes do NOT land synchronously --
    //! a nav key fires Qt's QShortcutMap -> the QML Shortcut.activated -> controller.activate -> navigateTo ->
    //! INavigation(Panel/Control)::requestActive -> the QML active binding -> back to C++ via a queued async
    //! Notification. A single short settle reads the PRE-change state. So: flush, then pump a minimum settle and
    //! continue until the nav read STABILIZES (bounded), making navAfter authoritative in-call. (A caller can also just
    //! poll get-nav-state/get-focus afterwards -- a separate call always sees the committed state.) A key that opens a
    //! BLOCKING modal would enter a nested loop here and not return until it closes; test-mode dialogs open async, so
    //! W1's keystone (nav keys) never hits that -- documented caveat, not a silent hang.
    settle(120);
    std::string prevNav = navStateString();
    for (int32_t i = 0; i < 12; ++i)   // cap ~120 + 12*40 = ~600ms
    {
        settle(40);
        const std::string curNav = navStateString();
        if (curNav == prevNav)
        {
            break;
        }

        prevNav = curNav;
    }

    out.focusAfter = focusItemDescription(quick);
    out.navAfter = navStateString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<TypeTextCommand::Output> AutomationController::typeText(const TypeTextCommand& cmd)
{
    using RV = muse::RetVal<TypeTextCommand::Output>;

    TypeTextCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.text.empty())
    {
        out.ok = true;
        return RV::make_ok(out);
    }

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!w)
    {
        out.error = "no window to type into";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    if (!cmd.target.empty() && quick)
    {
        QQuickItem* item = findItemByObjectName(quick->contentItem(), QString::fromStdString(cmd.target));
        if (!item)
        {
            out.error = "no item with objectName '" + cmd.target + "' in the focused window";
            return RV::make_ok(out);
        }

        item->forceActiveFocus();
        settle(30);
    }

    ensureActiveForInput(w);

    const QString text = QString::fromStdString(cmd.text);
    for (const QChar ch : text)
    {
        Qt::KeyboardModifiers mods = Qt::NoModifier;
        if (ch.isLetter() && ch.isUpper())
        {
            mods |= Qt::ShiftModifier;
        }

        const int key = ch.toUpper().unicode();
        const QString chText(ch);
        QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyPress, key, mods, chText);
        QWindowSystemInterface::handleKeyEvent(w, QEvent::KeyRelease, key, mods, chText);
        ++out.charsTyped;
    }

    QWindowSystemInterface::flushWindowSystemEvents();
    settle(40);

    out.focusAfter = focusItemDescription(quick);
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<GetFocusCommand::Output> AutomationController::getFocus()
{
    using RV = muse::RetVal<GetFocusCommand::Output>;

    GetFocusCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QWindow* fw = QGuiApplication::focusWindow();
    if (fw)
    {
        out.hasFocusWindow = true;
        out.windowClass = QString::fromLatin1(fw->metaObject()->className()).toStdString();
        out.windowTitle = fw->title().toStdString();
        out.windowActive = fw->isActive();
    }

    QObject* fo = QGuiApplication::focusObject();
    if (fo)
    {
        out.hasFocusObject = true;
        out.focusObjectName = fo->objectName().toStdString();
        out.focusObjectClass = QString::fromLatin1(fo->metaObject()->className()).toStdString();
    }

    QQuickWindow* quick = qobject_cast<QQuickWindow*>(fw);
    if (quick && quick->activeFocusItem())
    {
        QQuickItem* fi = quick->activeFocusItem();
        out.focusItemName = fi->objectName().toStdString();
        out.focusItemClass = QString::fromLatin1(fi->metaObject()->className()).toStdString();
    }

    if (navigationController())
    {
        if (auto* s = navigationController()->activeSection())
        {
            out.navSection = s->name().toStdString();
        }
        if (auto* p = navigationController()->activePanel())
        {
            out.navPanel = p->name().toStdString();
        }
        if (auto* c = navigationController()->activeControl())
        {
            out.navControl = c->name().toStdString();
        }
        out.navHighlight = navigationController()->isHighlight();
    }

    return RV::make_ok(out);
}

muse::RetVal<FocusChainDumpCommand::Output> AutomationController::focusChainDump(const FocusChainDumpCommand& cmd)
{
    using RV = muse::RetVal<FocusChainDumpCommand::Output>;

    FocusChainDumpCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!quick)
    {
        out.error = "no Qt Quick window is focused";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    //! Start from the explicit target, else the active focus item, else the window's content item.
    QQuickItem* start = nullptr;
    if (!cmd.target.empty())
    {
        start = findItemByObjectName(quick->contentItem(), QString::fromStdString(cmd.target));
        if (!start)
        {
            out.error = "no item with objectName '" + cmd.target + "' in the focused window";
            return RV::make_ok(out);
        }
    }
    else
    {
        start = quick->activeFocusItem();
        if (!start)
        {
            start = quick->contentItem();
        }
    }

    if (!start)
    {
        out.error = "no start item for the focus chain";
        return RV::make_ok(out);
    }

    out.startedAt = describeObject(start);

    const int32_t maxEntries = cmd.max <= 0 ? 200 : cmd.max;

    QJsonArray entries;
    QQuickItem* cur = start;
    int32_t i = 0;
    do
    {
        QJsonObject e;
        e["i"] = i;
        e["name"] = cur->objectName();
        e["class"] = QString::fromLatin1(cur->metaObject()->className());
        e["activeFocus"] = cur->hasActiveFocus();
        e["visible"] = cur->isVisible();
        e["enabled"] = cur->isEnabled();
        e["focusOnTab"] = cur->activeFocusOnTab();

        const QPointF sp = cur->mapToScene(QPointF(0, 0));
        e["x"] = sp.x();
        e["y"] = sp.y();
        e["w"] = cur->width();
        e["h"] = cur->height();

        const QVariant tv = cur->property("text");
        if (tv.isValid() && tv.canConvert<QString>())
        {
            const QString t = tv.toString();
            if (!t.isEmpty())
            {
                e["text"] = t;
            }
        }

        entries.append(e);
        ++i;

        cur = cur->nextItemInFocusChain(true);
    }
    while (cur && cur != start && i < maxEntries);

    out.count = i;
    out.entriesJson = QString::fromUtf8(QJsonDocument(entries).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<GetNavStateCommand::Output> AutomationController::getNavState()
{
    using RV = muse::RetVal<GetNavStateCommand::Output>;

    GetNavStateCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (!navigationController())
    {
        out.error = "navigation controller unavailable";
        return RV::make_ok(out);
    }

    if (auto* s = navigationController()->activeSection())
    {
        out.section = s->name().toStdString();
    }
    if (auto* p = navigationController()->activePanel())
    {
        out.panel = p->name().toStdString();
    }
    if (auto* c = navigationController()->activeControl())
    {
        out.control = c->name().toStdString();
    }

    out.highlight = navigationController()->isHighlight();
    out.ok = true;

    return RV::make_ok(out);
}

// ======================================================================================================================
//  W2 (STATE + DRIVE)
// ======================================================================================================================

QQuickItem* AutomationController::resolveControl(const std::string& target, const std::string& path,
                                                 std::string& windowOut, std::string& errorOut) const
{
    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!quick)
    {
        errorOut = "no Qt Quick window is focused";
        return nullptr;
    }

    windowOut = describeObject(w);

    QQuickItem* root = quick->contentItem();
    if (!root)
    {
        errorOut = "focused window has no content item";
        return nullptr;
    }

    if (!target.empty())
    {
        QQuickItem* item = findItemByObjectName(root, QString::fromStdString(target));
        if (!item)
        {
            errorOut = "no item with objectName '" + target + "' in the focused window";
            return nullptr;
        }

        return item;
    }

    if (!path.empty())
    {
        QQuickItem* item = itemByPath(root, QString::fromStdString(path));
        if (!item)
        {
            errorOut = "no item at path '" + path + "' in the focused window";
            return nullptr;
        }

        return item;
    }

    errorOut = "either 'target' (objectName) or 'path' is required";
    return nullptr;
}

muse::RetVal<ListControlsCommand::Output> AutomationController::listControls(const ListControlsCommand& cmd)
{
    using RV = muse::RetVal<ListControlsCommand::Output>;

    ListControlsCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!quick)
    {
        out.error = "no Qt Quick window is focused";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    QQuickItem* root = quick->contentItem();
    if (!cmd.target.empty())
    {
        root = findItemByObjectName(quick->contentItem(), QString::fromStdString(cmd.target));
        if (!root)
        {
            out.error = "no item with objectName '" + cmd.target + "' in the focused window";
            return RV::make_ok(out);
        }
    }

    if (!root)
    {
        out.error = "focused window has no content item";
        return RV::make_ok(out);
    }

    const int maxEntries = cmd.max <= 0 ? 400 : cmd.max;
    QJsonArray controls;
    int count = 0;
    //! Start the path at the content item (""); if a subtree root was given, its path is relative to that root.
    collectControls(root, QString(), count, maxEntries, controls);

    out.count = count;
    out.controlsJson = QString::fromUtf8(QJsonDocument(controls).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<GetControlStateCommand::Output> AutomationController::getControlState(const GetControlStateCommand& cmd)
{
    using RV = muse::RetVal<GetControlStateCommand::Output>;

    GetControlStateCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    std::string window;
    std::string error;
    QQuickItem* item = resolveControl(cmd.target, cmd.path, window, error);
    out.window = window;
    if (!item)
    {
        out.error = error;
        return RV::make_ok(out);
    }

    out.found = true;
    out.name = item->objectName().toStdString();
    out.className = QString::fromLatin1(item->metaObject()->className()).toStdString();
    out.path = cmd.path;
    out.visible = item->isVisible();
    out.enabled = item->isEnabled();
    out.activeFocus = item->hasActiveFocus();
    out.focusOnTab = item->activeFocusOnTab();

    const QPointF sp = item->mapToScene(QPointF(0, 0));
    out.x = sp.x();
    out.y = sp.y();
    out.w = item->width();
    out.h = item->height();

    //! Dump every readable Q_PROPERTY (the full meta-object chain) name -> value, so a control's value/checked/
    //! currentIndex/text etc. is observable without a per-control tool.
    QJsonObject props;
    const QMetaObject* mo = item->metaObject();
    for (int p = 0; p < mo->propertyCount(); ++p)
    {
        const QMetaProperty mp = mo->property(p);
        if (!mp.isReadable())
        {
            continue;
        }

        props[QString::fromLatin1(mp.name())] = variantToJson(mp.read(item));
    }

    out.propertiesJson = QString::fromUtf8(QJsonDocument(props).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<ItemTreeCommand::Output> AutomationController::itemTree(const ItemTreeCommand& cmd)
{
    using RV = muse::RetVal<ItemTreeCommand::Output>;

    ItemTreeCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!quick)
    {
        out.error = "no Qt Quick window is focused";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    QQuickItem* root = quick->contentItem();
    QString rootPath;
    if (!cmd.target.empty())
    {
        root = findItemByObjectName(quick->contentItem(), QString::fromStdString(cmd.target));
        if (!root)
        {
            out.error = "no item with objectName '" + cmd.target + "' in the focused window";
            return RV::make_ok(out);
        }
    }
    else if (!cmd.path.empty())
    {
        root = itemByPath(quick->contentItem(), QString::fromStdString(cmd.path));
        if (!root)
        {
            out.error = "no item at path '" + cmd.path + "' in the focused window";
            return RV::make_ok(out);
        }

        rootPath = QString::fromStdString(cmd.path);
    }

    if (!root)
    {
        out.error = "focused window has no content item";
        return RV::make_ok(out);
    }

    out.rootPath = rootPath.toStdString();

    const int maxNodes = cmd.max <= 0 ? 600 : cmd.max;
    QJsonArray tree;
    int count = 0;
    collectTree(root, rootPath, count, maxNodes, tree);

    out.count = count;
    out.treeJson = QString::fromUtf8(QJsonDocument(tree).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<NavTreeCommand::Output> AutomationController::navTree()
{
    using RV = muse::RetVal<NavTreeCommand::Output>;
    using namespace muse::ui;

    NavTreeCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (!navigationController())
    {
        out.error = "navigation controller unavailable";
        return RV::make_ok(out);
    }

    if (auto* s = navigationController()->activeSection())
    {
        out.activeSection = s->name().toStdString();
    }
    if (auto* p = navigationController()->activePanel())
    {
        out.activePanel = p->name().toStdString();
    }
    if (auto* c = navigationController()->activeControl())
    {
        out.activeControl = c->name().toStdString();
    }
    out.highlight = navigationController()->isHighlight();

    //! muse keeps sections/panels/controls in std::set (unordered for traversal), so sort each level by Index.order()
    //! (column) then row -- the order Tab / F6 actually move through them. This is the authoritative tab-order view.
    auto byIndex = [](const INavigation* a, const INavigation* b)
    {
        const INavigation::Index ia = a->index();
        const INavigation::Index ib = b->index();
        if (ia.order() != ib.order())
        {
            return ia.order() < ib.order();
        }

        return ia.row < ib.row;
    };

    const std::set<INavigationSection*>& sections = navigationController()->sections();
    std::vector<INavigationSection*> sortedSections(sections.begin(), sections.end());
    std::sort(sortedSections.begin(), sortedSections.end(), byIndex);

    QJsonArray sectionsArr;
    for (INavigationSection* sec : sortedSections)
    {
        if (!sec)
        {
            continue;
        }

        QJsonObject so;
        so["name"] = sec->name();
        so["order"] = sec->index().order();
        so["enabled"] = sec->enabled();
        so["active"] = sec->active();
        so["type"] = static_cast<int>(sec->type());

        std::vector<INavigationPanel*> sortedPanels(sec->panels().begin(), sec->panels().end());
        std::sort(sortedPanels.begin(), sortedPanels.end(), byIndex);

        QJsonArray panelsArr;
        for (INavigationPanel* pan : sortedPanels)
        {
            if (!pan)
            {
                continue;
            }

            QJsonObject po;
            po["name"] = pan->name();
            po["order"] = pan->index().order();
            po["enabled"] = pan->enabled();
            po["active"] = pan->active();
            po["direction"] = static_cast<int>(pan->direction());

            std::vector<INavigationControl*> sortedControls(pan->controls().begin(), pan->controls().end());
            std::sort(sortedControls.begin(), sortedControls.end(), byIndex);

            QJsonArray controlsArr;
            for (INavigationControl* ctrl : sortedControls)
            {
                if (!ctrl)
                {
                    continue;
                }

                QJsonObject co;
                co["name"] = ctrl->name();
                co["order"] = ctrl->index().order();
                co["column"] = ctrl->index().column;
                co["row"] = ctrl->index().row;
                co["enabled"] = ctrl->enabled();
                co["active"] = ctrl->active();
                controlsArr.append(co);
            }

            po["controls"] = controlsArr;
            panelsArr.append(po);
        }

        so["panels"] = panelsArr;
        sectionsArr.append(so);
    }

    out.sectionCount = static_cast<int>(sortedSections.size());
    out.treeJson = QString::fromUtf8(QJsonDocument(sectionsArr).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<SetControlPropertyCommand::Output> AutomationController::setControlProperty(const SetControlPropertyCommand& cmd)
{
    using RV = muse::RetVal<SetControlPropertyCommand::Output>;

    SetControlPropertyCommand::Output out;
    out.property = cmd.property;

    //! POWERFUL tool: dev/--test-only; mutating. A single --test gate -- the real release protection is that
    //! RControlModule is not added (no server) and the allowlist is empty in release, not a second same-predicate read.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.property.empty())
    {
        out.error = "'property' is required";
        return RV::make_ok(out);
    }

    std::string window;
    std::string error;
    QQuickItem* item = resolveControl(cmd.target, cmd.path, window, error);
    if (!item)
    {
        out.error = error;
        return RV::make_ok(out);
    }

    out.found = true;
    out.name = item->objectName().toStdString();
    out.className = QString::fromLatin1(item->metaObject()->className()).toStdString();

    const QByteArray propName = QByteArray::fromStdString(cmd.property);
    const QVariant before = item->property(propName.constData());
    if (!before.isValid())
    {
        //! The property may still be settable as a dynamic property, but an unknown name is almost always a typo --
        //! surface it rather than silently create a dynamic property.
        out.error = "control has no readable property '" + cmd.property + "'";
        return RV::make_ok(out);
    }

    out.oldValue = before.toString().toStdString();

    //! Convert the string value to the property's CURRENT type (the confirm-set-field idiom), then write via the Qt
    //! property system so the generated setter's NOTIFY fires and QML two-way bindings update synchronously (GUI thread).
    QVariant value = QVariant(QString::fromStdString(cmd.value));
    if (before.typeId() != QMetaType::QString)
    {
        QVariant converted = value;
        if (converted.convert(before.metaType()))
        {
            value = converted;
        }
    }

    const bool okSet = item->setProperty(propName.constData(), value);
    settle(30);

    out.newValue = item->property(propName.constData()).toString().toStdString();
    out.ok = okSet || out.newValue == value.toString().toStdString();
    if (!out.ok)
    {
        out.error = "setProperty('" + cmd.property + "') did not take";
    }

    return RV::make_ok(out);
}

muse::RetVal<InvokeMethodCommand::Output> AutomationController::invokeMethod(const InvokeMethodCommand& cmd)
{
    using RV = muse::RetVal<InvokeMethodCommand::Output>;

    InvokeMethodCommand::Output out;
    out.method = cmd.method;

    //! POWERFUL tool: dev/--test-only; mutating. A single --test gate (same honest protection as set-control-property:
    //! no RControlModule + empty allowlist in release are the real layers, not a redundant second same-predicate read).
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.method.empty())
    {
        out.error = "'method' is required";
        return RV::make_ok(out);
    }

    std::string window;
    std::string error;
    QQuickItem* item = resolveControl(cmd.target, cmd.path, window, error);
    if (!item)
    {
        out.error = error;
        return RV::make_ok(out);
    }

    out.found = true;
    out.name = item->objectName().toStdString();

    //! Parse the optional JSON array of string args.
    QStringList argStrings;
    if (!cmd.argsJson.empty())
    {
        QJsonParseError perr;
        const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(cmd.argsJson), &perr);
        if (perr.error != QJsonParseError::NoError || !doc.isArray())
        {
            out.error = "argsJson must be a JSON array of strings";
            return RV::make_ok(out);
        }

        for (const QJsonValue& v : doc.array())
        {
            argStrings << (v.isString() ? v.toString() : QString::fromUtf8(QJsonDocument(QJsonArray{ v }).toJson(QJsonDocument::Compact)));
        }
    }
    out.argCount = static_cast<int>(argStrings.size());

    //! Resolve the method by name + arg count via the meta-object. Convert each string arg to the matching parameter's
    //! metatype so int/bool/double/QString params all work; invoke with QGenericArgument pointers into local storage.
    const QMetaObject* mo = item->metaObject();
    QMetaMethod chosen;
    bool haveMethod = false;
    for (int m = 0; m < mo->methodCount(); ++m)
    {
        const QMetaMethod mm = mo->method(m);
        if (mm.name() != QByteArray::fromStdString(cmd.method))
        {
            continue;
        }
        if (mm.parameterCount() != argStrings.size())
        {
            continue;
        }
        if (mm.methodType() != QMetaMethod::Method && mm.methodType() != QMetaMethod::Slot)
        {
            continue;
        }

        chosen = mm;
        haveMethod = true;
        break;
    }

    if (!haveMethod)
    {
        out.error = "no Q_INVOKABLE/slot '" + cmd.method + "' taking " + std::to_string(argStrings.size()) + " arg(s)";
        return RV::make_ok(out);
    }

    //! Build converted args. Keep the QVariant storage alive for the whole invoke (QGenericArgument holds raw pointers).
    std::vector<QVariant> argStore;
    argStore.reserve(argStrings.size());
    for (int a = 0; a < argStrings.size(); ++a)
    {
        const QMetaType pType = chosen.parameterMetaType(a);
        QVariant v = QVariant(argStrings.at(a));
        if (pType.id() != QMetaType::QString && pType.isValid())
        {
            QVariant conv = v;
            if (conv.convert(pType))
            {
                v = conv;
            }
        }
        argStore.push_back(v);
    }

    QGenericArgument ga[10];
    for (int a = 0; a < argStrings.size() && a < 10; ++a)
    {
        ga[a] = QGenericArgument(argStore[a].typeName(), argStore[a].constData());
    }

    //! Capture a return value when the method is non-void. Use QVariant storage sized to the return metatype.
    const QMetaType retType = chosen.returnMetaType();
    const bool hasReturn = retType.isValid() && retType.id() != QMetaType::Void;
    QVariant retStore(retType);
    QGenericReturnArgument gret = hasReturn
                                  ? QGenericReturnArgument(retType.name(), retStore.data())
                                  : QGenericReturnArgument();

    const bool invoked = chosen.invoke(item, Qt::DirectConnection, gret,
                                       ga[0], ga[1], ga[2], ga[3], ga[4], ga[5], ga[6], ga[7], ga[8], ga[9]);
    settle(30);

    if (!invoked)
    {
        out.error = "QMetaMethod::invoke('" + cmd.method + "') failed (arg type mismatch?)";
        return RV::make_ok(out);
    }

    if (hasReturn)
    {
        out.returnValue = retStore.toString().toStdString();
    }
    out.ok = true;

    return RV::make_ok(out);
}

//! Map an engraving DurationType to a stable lower-case wire string for the get-selection enrichment (MCP gap #4b). The
//! common proofing-relevant values are named; anything else reports "other". (Kept file-local; the reprise select tool has
//! its own copy in importpdfcontroller.cpp -- the two live in different translation units.)
static std::string durationTypeNameForSelection(engraving::DurationType type)
{
    switch (type)
    {
    case engraving::DurationType::V_LONG:    return "long";
    case engraving::DurationType::V_BREVE:   return "breve";
    case engraving::DurationType::V_WHOLE:   return "whole";
    case engraving::DurationType::V_HALF:    return "half";
    case engraving::DurationType::V_QUARTER: return "quarter";
    case engraving::DurationType::V_EIGHTH:  return "eighth";
    case engraving::DurationType::V_16TH:    return "16th";
    case engraving::DurationType::V_32ND:    return "32nd";
    case engraving::DurationType::V_64TH:    return "64th";
    case engraving::DurationType::V_128TH:   return "128th";
    case engraving::DurationType::V_256TH:   return "256th";
    case engraving::DurationType::V_512TH:   return "512th";
    case engraving::DurationType::V_1024TH:  return "1024th";
    case engraving::DurationType::V_ZERO:    return "zero";
    case engraving::DurationType::V_MEASURE: return "measure";
    case engraving::DurationType::V_INVALID: return "invalid";
    }

    return "other";
}

muse::RetVal<GetSelectionCommand::Output> AutomationController::getSelection()
{
    using RV = muse::RetVal<GetSelectionCommand::Output>;

    GetSelectionCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (!notation)
    {
        out.ok = true;   // not an error: just no score open
        out.state = "none";
        return RV::make_ok(out);
    }

    out.isScoreOpen = true;

    notation::INotationSelectionPtr sel = notation->interaction() ? notation->interaction()->selection() : nullptr;
    if (!sel)
    {
        out.ok = true;
        out.state = "none";
        return RV::make_ok(out);
    }

    out.isNone = sel->isNone();
    out.isSingle = sel->isSingle();
    out.isRange = sel->isRange();
    out.state = out.isNone ? "none" : (out.isRange ? "range" : (out.isSingle ? "single" : "list"));

    engraving::Score* score = notation->elements() ? notation->elements()->msScore() : nullptr;

    //! measureIndex by positional walk (pickup = 0), matching ProofingMapBuilder's gm convention and the other tools.
    auto measureIndexForTick = [score](const engraving::Fraction& tick) -> int
    {
        if (!score)
        {
            return -1;
        }

        int idx = 0;
        for (const engraving::Measure* m = score->firstMeasure(); m; m = m->nextMeasure(), ++idx)
        {
            if (tick >= m->tick() && tick < (m->tick() + m->ticks()))
            {
                return idx;
            }
        }

        return -1;
    };

    const std::vector<engraving::EngravingItem*>& els = sel->elements();
    out.elementCount = static_cast<int>(els.size());

    //! Bound the serialized list so a big range selection cannot produce an unbounded payload.
    const int kMaxSerialized = 200;
    QJsonArray arr;
    int serialized = 0;
    for (engraving::EngravingItem* el : els)
    {
        if (!el || serialized >= kMaxSerialized)
        {
            break;
        }

        QJsonObject e;
        e["type"] = QString::fromLatin1(el->typeName());
        const engraving::Fraction tick = el->tick();
        e["tick"] = QString("%1/%2").arg(tick.numerator()).arg(tick.denominator());
        e["ticks"] = tick.ticks();
        e["staff"] = static_cast<int>(el->staffIdx());
        e["track"] = static_cast<int>(el->track());
        e["measureIndex"] = measureIndexForTick(tick);
        e["voice"] = static_cast<int>(el->voice());

        //! MCP-coverage gap #4b: enrich a chord/rest element with isRest / durationType / dots / beatInMeasure so a tester can
        //! confirm a keypad duration/rest edit landed (the thin read-back previously exposed only type + absolute tick + pitch).
        const engraving::ChordRest* cr = nullptr;
        if (el->isNote())
        {
            cr = engraving::toNote(el)->chord();
        }
        else if (el->isChordRest())
        {
            cr = engraving::toChordRest(el);
        }

        if (cr)
        {
            e["isRest"] = cr->isRest();
            e["durationType"] = QString::fromStdString(durationTypeNameForSelection(cr->durationType().type()));
            e["dots"] = cr->durationType().dots();
            const engraving::Fraction rt = cr->rtick();
            e["beatInMeasure"] = QString("%1/%2").arg(rt.numerator()).arg(rt.denominator());
        }

        if (el->isNote())
        {
            const engraving::Note* n = engraving::toNote(el);
            e["pitch"] = n->pitch();
            e["octave"] = n->octave();
            e["name"] = n->tpcUserName().toQString();
        }

        arr.append(e);
        ++serialized;
    }

    //! Range span (tickEnd - tickStart) from the engraving Selection -- fixes the thin read-back that had no range length.
    if (out.isRange && score)
    {
        const engraving::Selection& es = score->selection();
        out.spanTicks = static_cast<int>((es.tickEnd() - es.tickStart()).ticks());
    }

    out.elementsJson = QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

//! Reprise 0.38.0 (footer text observability): read the score's title/text frames (VBoxes) and the text they carry, so a
//! Reprise-Tester can confirm the footer credit landed in the native footer VBox AND the title frame still built. Mirrors
//! getSelection: read-only, --test-gated, returns make_ok with isScoreOpen=false rather than an error when no score is open.
muse::RetVal<GetFrameTextsCommand::Output> AutomationController::getFrameTexts()
{
    using RV = muse::RetVal<GetFrameTextsCommand::Output>;

    GetFrameTextsCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (!notation)
    {
        out.ok = true;   // not an error: just no score open
        return RV::make_ok(out);
    }

    engraving::Score* score = notation->elements() ? notation->elements()->msScore() : nullptr;
    if (!score)
    {
        out.ok = true;
        return RV::make_ok(out);
    }

    out.isScoreOpen = true;

    auto styleName = [](engraving::TextStyleType t) -> QString
    {
        switch (t)
        {
        case engraving::TextStyleType::TITLE:      return "title";
        case engraving::TextStyleType::SUBTITLE:   return "subtitle";
        case engraving::TextStyleType::COMPOSER:   return "composer";
        case engraving::TextStyleType::LYRICIST:   return "lyricist";
        case engraving::TextStyleType::TRANSLATOR: return "translator";
        case engraving::TextStyleType::FRAME:      return "frame";
        case engraving::TextStyleType::DEFAULT:    return "default";
        default:                                   return "other";
        }
    };

    auto alignName = [](engraving::AlignH h) -> QString
    {
        switch (h)
        {
        case engraving::AlignH::LEFT:    return "left";
        case engraving::AlignH::RIGHT:   return "right";
        case engraving::AlignH::HCENTER: return "center";
        case engraving::AlignH::JUSTIFY: return "justify";
        default:                         return "left";
        }
    };

    const engraving::MeasureBase* firstMb = score->first();

    QJsonArray frames;
    int frameIndex = 0;
    for (const engraving::MeasureBase* mb = firstMb; mb; mb = mb->next())
    {
        if (!(mb->isVBox() || mb->isTBox()))
        {
            continue;
        }

        const bool isTitleFrame = (mb == firstMb);

        QJsonArray texts;
        QStringList plainTexts;
        QString firstAlign;
        double frameMaxTextWidth = 0.0;
        for (const engraving::EngravingItem* e : mb->el())
        {
            if (!e || !e->isText())
            {
                continue;
            }

            const engraving::Text* txt = engraving::toText(e);
            const QString plain = txt->plainText().toQString();
            if (plain.isEmpty())
            {
                continue;
            }

            //! Laid-out text width (EVU) so a tester can verify the footer line is constrained to the frame (the wrap fix).
            double bboxW = 0.0;
            if (txt->ldata() && txt->ldata()->isSetBbox())
            {
                bboxW = txt->ldata()->bbox().width();
            }

            const QString alignH = alignName(txt->align().horizontal);
            QJsonObject to;
            to["style"] = styleName(txt->textStyleType());
            to["text"] = plain;
            to["alignH"] = alignH;
            to["bboxWidth"] = bboxW;
            texts.append(to);
            plainTexts << plain;
            frameMaxTextWidth = std::max(frameMaxTextWidth, bboxW);
            if (firstAlign.isEmpty())
            {
                firstAlign = alignH;
            }
        }

        const bool hasText = !plainTexts.isEmpty();
        const bool isFooterFrame = (!isTitleFrame && hasText);

        //! Frame printable content width (EVU) = laid-out frame width minus its L/R margins.
        double frameWidth = 0.0;
        if (mb->ldata() && mb->ldata()->isSetBbox())
        {
            frameWidth = mb->ldata()->bbox().width();
        }
        double contentWidth = frameWidth;
        if (mb->isVBox())
        {
            const engraving::VBox* vb = engraving::toVBox(mb);
            contentWidth = frameWidth - (vb->leftMargin() + vb->rightMargin()) * engraving::DPMM;
        }

        QJsonObject fo;
        const engraving::Fraction tick = mb->tick();
        fo["tick"] = QString("%1/%2").arg(tick.numerator()).arg(tick.denominator());
        fo["index"] = frameIndex;
        fo["isTitleFrame"] = isTitleFrame;
        fo["isFooterFrame"] = isFooterFrame;
        fo["frameWidth"] = frameWidth;
        fo["contentWidth"] = contentWidth;
        fo["texts"] = texts;
        frames.append(fo);

        if (isTitleFrame)
        {
            out.hasTitleFrame = true;
            if (hasText)
            {
                out.titleText = plainTexts.join(" / ").toStdString();
            }
        }
        else if (isFooterFrame && !out.hasFooterText)
        {
            out.hasFooterText = true;
            out.footerText = plainTexts.join(" / ").toStdString();
            out.footerAlign = firstAlign.toStdString();
            out.footerContentWidth = contentWidth;
            out.footerMaxLineWidth = frameMaxTextWidth;
            out.footerFits = (contentWidth <= 0.0) ? true : (frameMaxTextWidth <= contentWidth);
        }

        ++frameIndex;
    }

    out.frameCount = frameIndex;
    out.framesJson = QString::fromUtf8(QJsonDocument(frames).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<UndoStateCommand::Output> AutomationController::undoState()
{
    using RV = muse::RetVal<UndoStateCommand::Output>;

    UndoStateCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (!notation)
    {
        out.ok = true;   // no project open: not an error
        return RV::make_ok(out);
    }

    notation::INotationUndoStackPtr stack = notation->undoStack();
    if (!stack)
    {
        out.ok = true;
        return RV::make_ok(out);
    }

    out.projectOpen = true;
    out.canUndo = stack->canUndo();
    out.canRedo = stack->canRedo();
    if (out.canUndo)
    {
        out.undoActionName = stack->topMostUndoActionName().translated().toStdString();
    }
    if (out.canRedo)
    {
        out.redoActionName = stack->topMostRedoActionName().translated().toStdString();
    }
    out.actionCount = static_cast<int>(stack->undoRedoActionCount());
    out.currentIndex = static_cast<int>(stack->currentStateIndex());
    out.isClean = stack->isStackClean();
    out.ok = true;

    return RV::make_ok(out);
}

// ======================================================================================================================
//  W3 (BREADTH)
// ======================================================================================================================

namespace {
//! Parse a modifier prefix string ("Ctrl+Shift+" / "Ctrl+Shift") into Qt::KeyboardModifiers. Reuses the send-key
//! prefix table so the two tools accept the same spelling.
Qt::KeyboardModifiers parseModifiersStr(const std::string& spec)
{
    Qt::KeyboardModifiers mods = Qt::NoModifier;
    QString s = QString::fromStdString(spec).trimmed();
    const QStringList parts = s.split('+', Qt::SkipEmptyParts);
    for (const QString& p : parts)
    {
        const QString pl = p.toLower();
        if (pl == "ctrl" || pl == "control") { mods |= Qt::ControlModifier; }
        else if (pl == "shift")              { mods |= Qt::ShiftModifier; }
        else if (pl == "alt")                { mods |= Qt::AltModifier; }
        else if (pl == "meta" || pl == "cmd" || pl == "win") { mods |= Qt::MetaModifier; }
    }

    return mods;
}

//! Map a button name to Qt::MouseButton (default when empty/unknown).
Qt::MouseButton parseButton(const std::string& name, Qt::MouseButton def)
{
    const QString n = QString::fromStdString(name).toLower();
    if (n == "left")   { return Qt::LeftButton; }
    if (n == "right")  { return Qt::RightButton; }
    if (n == "middle") { return Qt::MiddleButton; }

    return def;
}

//! A human button name for the read-out.
std::string buttonName(Qt::MouseButton b)
{
    switch (b)
    {
    case Qt::LeftButton:   return "left";
    case Qt::RightButton:  return "right";
    case Qt::MiddleButton: return "middle";
    default:               return "left";
    }
}

//! Find a top-level QWindow by objectName or title (exact first, then a case-insensitive title contains). Null if none.
QWindow* findTopLevelWindowByName(const QString& name)
{
    if (name.isEmpty())
    {
        return nullptr;
    }

    const QList<QWindow*> windows = QGuiApplication::topLevelWindows();
    for (QWindow* w : windows)
    {
        if (w && (w->objectName() == name || w->title() == name))
        {
            return w;
        }
    }
    for (QWindow* w : windows)
    {
        if (w && w->title().contains(name, Qt::CaseInsensitive))
        {
            return w;
        }
    }

    return nullptr;
}

//! Recursive scan for the first VISIBLE in-scene popup/menu/overlay item under `item` (class-name heuristic). Returns
//! nullptr if none. Used by modal-popup when the top window is just the main window (muse popups live in the scene).
QQuickItem* findInScenePopup(QQuickItem* item)
{
    if (!item)
    {
        return nullptr;
    }

    static const char* const kParts[] = { "Popup", "Menu", "Overlay", "Dropdown", "Dialog" };
    const QString cls = QString::fromLatin1(item->metaObject()->className());
    bool looksPopup = false;
    for (const char* p : kParts)
    {
        if (cls.contains(QLatin1String(p)))
        {
            looksPopup = true;
            break;
        }
    }
    if (looksPopup && item->isVisible() && item->width() > 0 && item->height() > 0)
    {
        return item;
    }

    const QList<QQuickItem*> children = item->childItems();
    for (QQuickItem* c : children)
    {
        if (QQuickItem* found = findInScenePopup(c))
        {
            return found;
        }
    }

    return nullptr;
}
}

muse::RetVal<SendMouseCommand::Output> AutomationController::sendMouse(const SendMouseCommand& cmd)
{
    using RV = muse::RetVal<SendMouseCommand::Output>;

    SendMouseCommand::Output out;
    out.action = cmd.action.empty() ? std::string("click") : cmd.action;

    //! dev/--test-only; mutating. A single --test gate -- the real release protection is that RControlModule is not
    //! added (so no server) and the allowlist is empty in release, not a second same-predicate read here.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QQuickWindow* quick = nullptr;
    QWindow* w = resolveTargetWindow(&quick);
    if (!w)
    {
        out.error = "no window to deliver the mouse event to";
        return RV::make_ok(out);
    }

    out.window = describeObject(w);

    //! Resolve the scene point: a control's center (target/path) or explicit x/y.
    QPointF scenePt;
    if ((!cmd.target.empty() || !cmd.path.empty()) && quick)
    {
        QQuickItem* root = quick->contentItem();
        QQuickItem* item = !cmd.target.empty()
                           ? findItemByObjectName(root, QString::fromStdString(cmd.target))
                           : itemByPath(root, QString::fromStdString(cmd.path));
        if (!item)
        {
            out.error = "no control for the given target/path in the focused window";
            return RV::make_ok(out);
        }

        out.target = describeObject(item);
        scenePt = item->mapToScene(QPointF(item->width() / 2.0, item->height() / 2.0));
    }
    else if (cmd.x >= 0 && cmd.y >= 0)
    {
        scenePt = QPointF(cmd.x, cmd.y);
    }
    else
    {
        out.error = "either 'target'/'path' or explicit x/y (>= 0) is required";
        return RV::make_ok(out);
    }

    out.x = scenePt.x();
    out.y = scenePt.y();

    const Qt::MouseButton button = parseButton(cmd.button, Qt::LeftButton);
    out.button = buttonName(button);
    const Qt::KeyboardModifiers mods = parseModifiersStr(cmd.modifiers);

    //! Make the window the active focus window so routing matches a real click (hidden --test windows are not auto-active).
    ensureActiveForInput(w);

    const QPointF global = w->mapToGlobal(scenePt);

    auto deliver = [&](QEvent::Type type, Qt::MouseButtons state)
    {
        QWindowSystemInterface::handleMouseEvent(w, scenePt, global, state, button, type, mods);
    };

    const std::string act = out.action;
    if (act == "move")
    {
        deliver(QEvent::MouseMove, Qt::NoButton);
    }
    else if (act == "press")
    {
        deliver(QEvent::MouseButtonPress, button);
    }
    else if (act == "release")
    {
        deliver(QEvent::MouseButtonRelease, Qt::NoButton);
    }
    else if (act == "click")
    {
        deliver(QEvent::MouseButtonPress, button);
        deliver(QEvent::MouseButtonRelease, Qt::NoButton);
    }
    else
    {
        out.error = "unknown action '" + act + "' (expected move/press/release/click)";
        return RV::make_ok(out);
    }

    QWindowSystemInterface::flushWindowSystemEvents();
    settle(60);

    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<ModalPopupCommand::Output> AutomationController::modalPopup(const ModalPopupCommand& cmd)
{
    using RV = muse::RetVal<ModalPopupCommand::Output>;

    ModalPopupCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QWindow* tw = interactive() ? interactive()->topWindow() : nullptr;
    QWindow* mw = mainWindow() ? mainWindow()->qWindow() : nullptr;

    //! Case 1: a separate window layered above the main window (a dialog/popup/menu in its own QQuickWindow).
    if (tw && tw != mw)
    {
        out.hasPopup = true;
        out.kind = "window";
        out.name = tw->objectName().toStdString();
        out.className = QString::fromLatin1(tw->metaObject()->className()).toStdString();
        out.title = tw->title().toStdString();
        out.visible = tw->isVisible();
        out.x = tw->position().x();
        out.y = tw->position().y();
        out.w = tw->width();
        out.h = tw->height();

        if (cmd.capture)
        {
            QQuickWindow* dlg = qobject_cast<QQuickWindow*>(tw);
            if (!dlg)
            {
                out.error = "popup window is not a QQuickWindow (cannot grab)";
            }
            else if (globalConfiguration() && fileSystem())
            {
                const muse::io::path_t dir = globalConfiguration()->userAppDataPath() + "/screenshots";
                fileSystem()->makePath(dir);
                const muse::io::path_t absPath = cmd.path.empty() ? (dir + "/mcp-modal-popup.png") : muse::io::path_t(cmd.path);

                QImage img;
                {
                    //! --test hides the fork dialog content; the guard re-shows it on the offscreen window for the grab only.
                    CaptureContentVisibleGuard contentGuard(dlg);
                    settle(120);
                    img = dlg->grabWindow();
                }

                if (img.isNull())
                {
                    out.error = "grab failed (popup window not renderable?)";
                }
                else if (!img.save(absPath.toQString(), "PNG"))
                {
                    out.error = "failed to save popup PNG to " + absPath.toStdString();
                }
                else
                {
                    out.capturePath = absPath.toStdString();
                }
            }
        }

        out.ok = true;
        return RV::make_ok(out);
    }

    //! Case 2: the top window is the main window (or there is none) -- scan the scene for an in-scene popup item.
    out.isMainWindow = (tw && tw == mw);
    QQuickWindow* mquick = qobject_cast<QQuickWindow*>(mw);
    if (mquick && mquick->contentItem())
    {
        QQuickItem* popup = findInScenePopup(mquick->contentItem());
        if (popup)
        {
            out.hasPopup = true;
            out.kind = "item";
            out.name = popup->objectName().toStdString();
            out.className = QString::fromLatin1(popup->metaObject()->className()).toStdString();
            out.visible = popup->isVisible();
            const QPointF sp = popup->mapToScene(QPointF(0, 0));
            out.x = sp.x();
            out.y = sp.y();
            out.w = popup->width();
            out.h = popup->height();
        }
    }

    out.ok = true;

    return RV::make_ok(out);
}

const std::set<std::string>& AutomationController::dispatchAllowlist()
{
    //! CURATED (never blanket): only safe, named, non-destructive navigation / selection / undo-redo / cancel commands.
    //! A path not in this set is refused by dispatchCommand -- the Rev-3 "no blanket dispatch-command" constraint.
    static const std::set<std::string> s_allow = {
        "notation/undo",
        "notation/redo",
        "notation/cancel",
        "notation/select",
        "notation/select/all",
        "notation/select/section",
        "notation/select/first-item",
        "notation/select/last-item",
        "notation/select/next-item",
        "notation/select/prev-item",
        "notation/select/next-segment",
        "notation/select/prev-segment",
        "notation/select/next-track",
        "notation/select/prev-track",
        "notation/select/next-frame",
        "notation/select/prev-frame",
        "notation/select/next-system",
        "notation/select/prev-system",
        "notation/select/up-note-in-chord",
        "notation/select/down-note-in-chord",
        "notation/select/top-note-in-chord",
        "notation/select/bottom-note-in-chord",
        "notation/select/top-staff",
        "notation/select/empty-trailing-measure",
        "notation/select/notes-in-chord",
        //! Safe, read-only app command: opens the "About Reprise" info dialog (no score/state mutation) so it can be
        //! driven + captured headlessly under --test.
        "app/about-musescore",
        //! Safe, read-only app command: opens the Preferences dialog via the ordinary menu path -- interactive()->open
        //! ("muse://preferences") with NO currentPageId query -- so PreferencesModel::load("") runs the default-page
        //! logic. (The capture-preferences dev tool forces currentPageId=reprise and so cannot prove that default.)
        //! No score/state mutation; dialog edits are only committed on explicit Apply, which --test never issues.
        "app/preferences",
    };

    return s_allow;
}

muse::RetVal<DispatchCommandCommand::Output> AutomationController::dispatchCommand(const DispatchCommandCommand& cmd)
{
    using RV = muse::RetVal<DispatchCommandCommand::Output>;

    DispatchCommandCommand::Output out;
    out.path = cmd.path;

    //! dev/--test-only; mutating. A single --test gate -- the real release protection is that RControlModule is not
    //! added (so no server) and the allowlist is empty in release, not a second same-predicate read here.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.path.empty())
    {
        out.error = "'path' is required";
        return RV::make_ok(out);
    }

    //! CURATED allowlist: refuse anything not explicitly listed (NOT a blanket pass-through to ~450 editing commands).
    if (dispatchAllowlist().find(cmd.path) == dispatchAllowlist().end())
    {
        out.allowed = false;
        out.error = "command '" + cmd.path + "' is not on the curated dispatch allowlist";
        return RV::make_ok(out);
    }
    out.allowed = true;

    const muse::rcommand::Command command("command://" + cmd.path);

    //! Issue the dispatch. IMPORTANT: a nested command dispatched from WITHIN a command handler is QUEUED by the command
    //! dispatcher and runs AFTER this handler returns (it does not re-enter synchronously), so the promise usually does
    //! NOT resolve during this call. That is BY DESIGN -- a server-side blocking wait is architecturally disallowed (the
    //! handler runs on the GUI thread, Rev-3 (m)). We therefore report the dispatch as ISSUED and let the caller observe
    //! the effect via a follow-up state query (e.g. score.get-selection / reprise.undo-state). We still briefly pump the
    //! loop in case a command DOES resolve in-call, and fill succeeded/retCode when it does. State is a shared_ptr so a
    //! late resolve cannot write to a dead stack.
    struct DispatchState { bool done = false; bool ok = false; std::string retText; };
    auto state = std::make_shared<DispatchState>();
    commandDispatcher()->dispatch(command).onResolve(this, [state](const muse::rcommand::Response& r)
    {
        state->done = true;
        state->ok = !(!r.ret);
        state->retText = r.ret.toString();
    });
    out.dispatched = true;
    out.ok = true;

    for (int32_t i = 0; i < 10 && !state->done; ++i)   // brief opportunistic pump (~0.2s); not a blocking wait
    {
        settle(20);
    }

    out.resolved = state->done;
    if (state->done)
    {
        out.succeeded = state->ok;
        out.retCode = state->retText;
    }
    else
    {
        out.note = "command dispatched (queued); it runs after this call returns -- observe the effect via a follow-up "
                   "state query (e.g. score.get-selection, reprise.undo-state)";
    }

    return RV::make_ok(out);
}

muse::RetVal<ReadLogCommand::Output> AutomationController::readLog(const ReadLogCommand& cmd)
{
    using RV = muse::RetVal<ReadLogCommand::Output>;

    ReadLogCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (!globalConfiguration())
    {
        out.error = "global configuration unavailable";
        return RV::make_ok(out);
    }

    //! Newest *.log in <userAppDataPath>/logs, excluding the audio-plugin-registration log (same selection the feedback
    //! log-tail attachment uses).
    const QString logsDir = globalConfiguration()->userAppDataPath().toQString() + "/logs";
    QDir dir(logsDir);
    if (!dir.exists())
    {
        out.error = "no logs dir at " + logsDir.toStdString();
        return RV::make_ok(out);
    }

    const QFileInfoList entries = dir.entryInfoList(QStringList() << "*.log", QDir::Files, QDir::Time);
    QString chosen;
    for (const QFileInfo& fi : entries)
    {
        if (fi.fileName().startsWith("audiopluginregistration", Qt::CaseInsensitive))
        {
            continue;
        }
        chosen = fi.absoluteFilePath();
        break;
    }

    if (chosen.isEmpty())
    {
        out.error = "no session log found in " + logsDir.toStdString();
        return RV::make_ok(out);
    }

    QFile f(chosen);
    if (!f.open(QIODevice::ReadOnly))
    {
        out.error = "could not open log " + chosen.toStdString();
        return RV::make_ok(out);
    }

    const int64_t maxBytes = cmd.maxBytes > 0 ? cmd.maxBytes : 65536;
    const int64_t size = f.size();
    if (size > maxBytes)
    {
        f.seek(size - maxBytes);
    }
    QByteArray raw = f.readAll();
    f.close();

    QString text = QString::fromUtf8(raw);

    //! Keep only the last `lines` lines.
    const int wantLines = cmd.lines > 0 ? cmd.lines : 200;
    QStringList all = text.split('\n');
    if (all.size() > wantLines)
    {
        all = all.mid(all.size() - wantLines);
    }

    out.logFile = chosen.toStdString();
    out.lineCount = static_cast<int>(all.size());
    out.text = all.join('\n').toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<GetPrefsCommand::Output> AutomationController::getPrefs(const GetPrefsCommand& cmd)
{
    using RV = muse::RetVal<GetPrefsCommand::Output>;

    GetPrefsCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const QString filter = QString::fromStdString(cmd.filter).trimmed();

    auto typeName = [](muse::Val::Type t) -> const char*
    {
        switch (t)
        {
        case muse::Val::Type::Bool:   return "bool";
        case muse::Val::Type::Int:    return "int";
        case muse::Val::Type::Int64:  return "int64";
        case muse::Val::Type::Double: return "double";
        case muse::Val::Type::String: return "string";
        case muse::Val::Type::List:   return "list";
        case muse::Val::Type::Map:    return "map";
        case muse::Val::Type::Color:  return "color";
        default:                      return "undefined";
        }
    };

    QJsonArray arr;
    int count = 0;
    const muse::Settings::Items& items = muse::settings()->items();
    for (const auto& [key, item] : items)
    {
        const QString id = QString::fromStdString(key.moduleName) + "/" + QString::fromStdString(key.key);
        if (!filter.isEmpty() && !id.contains(filter, Qt::CaseInsensitive))
        {
            continue;
        }

        QJsonObject e;
        e["module"] = QString::fromStdString(key.moduleName);
        e["key"] = QString::fromStdString(key.key);
        e["value"] = QString::fromStdString(item.value.toString());
        e["default"] = QString::fromStdString(item.defaultValue.toString());
        e["type"] = QLatin1String(typeName(item.value.type()));
        e["canBeManuallyEdited"] = item.canBeManuallyEdited;
        arr.append(e);
        ++count;
    }

    out.count = count;
    out.settingsJson = QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact)).toStdString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<SetPrefsCommand::Output> AutomationController::setPrefs(const SetPrefsCommand& cmd)
{
    using RV = muse::RetVal<SetPrefsCommand::Output>;

    SetPrefsCommand::Output out;
    out.module = cmd.module;
    out.key = cmd.key;

    //! dev/--test-only; mutating. A single --test gate -- the real release protection is that RControlModule is not
    //! added (so no server) and the allowlist is empty in release, not a second same-predicate read here.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.module.empty() || cmd.key.empty())
    {
        out.error = "'module' and 'key' are required";
        return RV::make_ok(out);
    }

    const muse::Settings::Key key(cmd.module, cmd.key);

    //! The key MUST already exist (so a typo can't create a junk setting); items() is the source of truth for existence
    //! AND the current type we convert the string into.
    const muse::Settings::Items& items = muse::settings()->items();
    auto it = items.find(key);
    if (it == items.end())
    {
        out.found = false;
        out.error = "no existing setting '" + cmd.module + "/" + cmd.key + "'";
        return RV::make_ok(out);
    }

    out.found = true;
    const muse::Val current = it->second.value;
    out.oldValue = current.toString();

    //! Convert the string to the setting's current Val type.
    const std::string sval = cmd.value;
    muse::Val newVal;
    switch (current.type())
    {
    case muse::Val::Type::Bool:
    {
        const QString q = QString::fromStdString(sval).trimmed().toLower();
        newVal = muse::Val(q == "true" || q == "1" || q == "yes" || q == "on");
        out.type = "bool";
        break;
    }
    case muse::Val::Type::Int:
        newVal = muse::Val(QString::fromStdString(sval).toInt());
        out.type = "int";
        break;
    case muse::Val::Type::Int64:
        newVal = muse::Val(static_cast<int64_t>(QString::fromStdString(sval).toLongLong()));
        out.type = "int64";
        break;
    case muse::Val::Type::Double:
        newVal = muse::Val(QString::fromStdString(sval).toDouble());
        out.type = "double";
        break;
    default:
        newVal = muse::Val(sval);
        out.type = "string";
        break;
    }

    muse::settings()->setLocalValue(key, newVal);

    out.newValue = muse::settings()->value(key).toString();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<WindowActivateCommand::Output> AutomationController::windowActivate(const WindowActivateCommand& cmd)
{
    using RV = muse::RetVal<WindowActivateCommand::Output>;

    WindowActivateCommand::Output out;

    //! dev/--test-only; mutating. A single --test gate -- the real release protection is that RControlModule is not
    //! added (so no server) and the allowlist is empty in release, not a second same-predicate read here.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    QWindow* w = nullptr;
    if (!cmd.target.empty())
    {
        w = findTopLevelWindowByName(QString::fromStdString(cmd.target));
        if (!w)
        {
            out.error = "no top-level window matching '" + cmd.target + "'";
            return RV::make_ok(out);
        }
    }
    else
    {
        w = resolveTargetWindow(nullptr);
        if (!w)
        {
            out.error = "no window to activate";
            return RV::make_ok(out);
        }
    }

    out.found = true;
    out.windowClass = QString::fromLatin1(w->metaObject()->className()).toStdString();
    out.windowTitle = w->title().toStdString();

    ensureActiveForInput(w);
    settle(40);

    out.isFocusWindow = (QGuiApplication::focusWindow() == w);
    out.x = w->position().x();
    out.y = w->position().y();
    out.w = w->width();
    out.h = w->height();
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<EventCaptureCommand::Output> AutomationController::eventCapture(const EventCaptureCommand& cmd)
{
    using RV = muse::RetVal<EventCaptureCommand::Output>;

    EventCaptureCommand::Output out;
    out.action = cmd.action;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.action.empty())
    {
        out.error = "'action' is required ('start'/'stop'/'get'/'clear')";
        return RV::make_ok(out);
    }

    QGuiApplication* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance());

    if (cmd.action == "start")
    {
        if (!m_eventRecorder)
        {
            m_eventRecorder = std::make_unique<InputEventRecorder>();
        }
        m_eventRecorder->setMax(cmd.max);
        if (!m_eventCapturing && app)
        {
            app->installEventFilter(m_eventRecorder.get());
            m_eventCapturing = true;
        }
    }
    else if (cmd.action == "stop")
    {
        if (m_eventCapturing && app && m_eventRecorder)
        {
            app->removeEventFilter(m_eventRecorder.get());
        }
        m_eventCapturing = false;
    }
    else if (cmd.action == "clear")
    {
        if (m_eventRecorder)
        {
            m_eventRecorder->clear();
        }
    }
    else if (cmd.action == "get")
    {
        // no state change; just report below
    }
    else
    {
        out.error = "unknown action '" + cmd.action + "' (expected start/stop/get/clear)";
        return RV::make_ok(out);
    }

    out.capturing = m_eventCapturing;
    if (m_eventRecorder)
    {
        out.count = m_eventRecorder->count();
        out.eventsJson = QString::fromUtf8(QJsonDocument(m_eventRecorder->events()).toJson(QJsonDocument::Compact)).toStdString();
    }
    else
    {
        out.eventsJson = "[]";
    }
    out.ok = true;

    return RV::make_ok(out);
}

muse::RetVal<ImportCancelCommand::Output> AutomationController::importCancel()
{
    using RV = muse::RetVal<ImportCancelCommand::Output>;

    ImportCancelCommand::Output out;

    //! dev/--test-only; mutating. A single --test gate -- the real release protection is that RControlModule is not
    //! added (so no server) and the allowlist is empty in release, not a second same-predicate read here.
    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (!importProgressTracker())
    {
        out.error = "import progress tracker unavailable";
        return RV::make_ok(out);
    }

    const ImportProgressSnapshot snap = importProgressTracker()->snapshot();
    out.wasActive = snap.active;
    if (!snap.active)
    {
        out.ok = true;
        out.note = "no import running";
        return RV::make_ok(out);
    }

    //! The ONLY true in-process abort is the progress popup's own cancel path (ImportProgressModel::cancel ->
    //! AudiverisRunner::cancel, which kills the Audiveris process AND abandons the run so nothing respawns). Reach the
    //! live QML model through the globally-registered progress window and invoke it. No faked success.
    QObject* winObj = importProgressTracker()->progressWindow();
    QObject* model = nullptr;
    if (winObj)
    {
        if (QString::fromLatin1(winObj->metaObject()->className()).contains("ImportProgressModel"))
        {
            model = winObj;
        }
        else
        {
            const QList<QObject*> kids = winObj->findChildren<QObject*>();
            for (QObject* k : kids)
            {
                if (k && QString::fromLatin1(k->metaObject()->className()).contains("ImportProgressModel"))
                {
                    model = k;
                    break;
                }
            }
        }
    }

    if (!model)
    {
        out.ok = true;
        out.cancelled = false;
        out.note = "an import is running but the progress model is not reachable right now (no in-process cancel "
                   "available between phases); the reliable abort is restarting Reprise";
        return RV::make_ok(out);
    }

    const bool invoked = QMetaObject::invokeMethod(model, "cancel", Qt::DirectConnection);
    settle(60);

    if (!invoked)
    {
        out.ok = true;
        out.cancelled = false;
        out.note = "found the progress model but ImportProgressModel::cancel() could not be invoked; the reliable "
                   "abort is restarting Reprise";
        return RV::make_ok(out);
    }

    out.cancelled = true;
    out.ok = true;

    return RV::make_ok(out);
}

// ======================================================================================================================
//  S1 (instrument selection) KEYSTONE SCAFFOLDING
// ======================================================================================================================

muse::RetVal<AssignInstrumentCommand::Output> AutomationController::assignInstrument(const AssignInstrumentCommand& cmd)
{
    using RV = muse::RetVal<AssignInstrumentCommand::Output>;

    AssignInstrumentCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    if (cmd.templateId.empty())
    {
        out.error = "templateId is required";
        return RV::make_ok(out);
    }

    const notation::INotationPtr notation = projectSession() ? projectSession()->currentNotation() : nullptr;
    if (!notation)
    {
        out.error = "no score open";
        return RV::make_ok(out);
    }

    //! Resolve the part id: prefer an explicit partId, else map partIndex through the master score's parts vector.
    QString partId = QString::fromStdString(cmd.partId);
    if (partId.isEmpty())
    {
        notation::IMasterNotationPtr master = projectSession()->masterNotation();
        engraving::MasterScore* score = master ? master->masterScore() : nullptr;
        if (!score)
        {
            out.error = "no master score";
            return RV::make_ok(out);
        }

        const std::vector<engraving::Part*>& parts = score->parts();
        if (cmd.partIndex < 0 || cmd.partIndex >= static_cast<int>(parts.size()))
        {
            out.error = "partIndex " + std::to_string(cmd.partIndex) + " out of range (parts="
                        + std::to_string(parts.size()) + ")";
            return RV::make_ok(out);
        }

        partId = parts.at(cmd.partIndex)->id().toQString();
    }

    const engraving::InstrumentTemplate* templ = findInstrumentTemplateById(QString::fromStdString(cmd.templateId));
    if (!templ)
    {
        out.error = "no instrument template with id '" + cmd.templateId + "'";
        out.partId = partId.toStdString();
        return RV::make_ok(out);
    }

    const AssignResult res = assignInstrumentToPart(notation, partId, templ);

    out.found = true;
    out.ok = res.ok;
    out.error = res.error.toStdString();
    out.partId = res.partId.toStdString();
    out.templateId = res.templateId.toStdString();
    out.instrumentName = res.instrumentName.toStdString();
    out.transposeDiatonic = res.transposeDiatonic;
    out.transposeChromatic = res.transposeChromatic;
    out.octavesDown = res.octavesDown;
    out.reducedIntervalIndex = res.reducedIntervalIndex;
    out.compensated = res.compensated;
    out.staffStart = res.staffStart;
    out.staffEnd = res.staffEnd;

    return RV::make_ok(out);
}

muse::RetVal<GuessInstrumentForNameCommand::Output> AutomationController::guessInstrumentForName(const GuessInstrumentForNameCommand& cmd)
{
    using RV = muse::RetVal<GuessInstrumentForNameCommand::Output>;

    GuessInstrumentForNameCommand::Output out;

    if (!testModeActive())
    {
        out.error = "dev-only tool: refused outside --test mode";
        return RV::make_ok(out);
    }

    const QString name = QString::fromStdString(cmd.name);
    const QString detected = QString::fromStdString(cmd.detected);
    const QString detMxml = QString::fromStdString(cmd.detectedMusicXmlId);

    //! The SAME classification the Confirm dialog rows use (importconfirmmodel.cpp load()).
    const InstrumentClassification c = classifyInstrumentForPart(name, detected, detMxml);

    out.ok = true;
    out.input = cmd.name;
    out.normalized = normalizeInstrumentName(name).toStdString();
    out.rawTemplateId = c.raw.templateId.toStdString();
    out.resolvedTemplateId = c.templateId.toStdString();
    out.resolvedTemplateName = c.instrumentName.toStdString();
    out.isTransposing = c.isTransposing;
    out.transposeLabel = c.transposeLabel.toStdString();
    out.guessState = c.confident ? "Confident" : "Unmatched";
    out.badgeText = c.confident ? "guessed" : "please assign";

    return RV::make_ok(out);
}
