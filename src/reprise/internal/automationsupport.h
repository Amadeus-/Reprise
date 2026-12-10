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

#include <cstdint>
#include <string>

#include <QChar>
#include <QEvent>
#include <QEventLoop>
#include <QJsonValue>
#include <QList>
#include <QMetaType>
#include <QObject>
#include <QQuickItem>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QVariant>
#include <Qt>
#include <QtGlobal>

//! NOTE Reprise 0.21.0 dev-only AUTOMATION shared infrastructure (W1). Header-only inline helpers reused by the W1
//! automation controller (and the W2/W3 state/drive tools to come): the REPRISE_TEST_MODE gate, a key-name -> Qt::Key
//! parser with modifier prefixes, a recursive find-by-objectName over the QQuickItem tree, a short event-loop settle,
//! and small objectName(class) describe helpers. All fork-side; muse\ is untouched.

namespace mu::reprise::automation {
//! The single runtime gate every automation handler asserts (belt-and-suspenders beside the server-start gate in
//! appfactory.cpp and the empty-in-release allowlist in mcpcuration.h). REPRISE_TEST_MODE is set once in main.cpp from
//! the --test flag, before any module init, so this read is stable for the whole session.
inline bool testModeActive()
{
    return qEnvironmentVariableIsSet("REPRISE_TEST_MODE");
}

//! A parsed key spec: the Qt key code, the modifier set, the text payload a real press would carry, and whether the
//! spec parsed. `key` is int (Qt::Key values + ASCII punctuation codes both fit) so an unmapped printable char still
//! works via its uppercased code -- exactly what QTest does.
struct KeySpec
{
    int key = 0;
    Qt::KeyboardModifiers mods = Qt::NoModifier;
    QString text;
    bool ok = false;
};

//! Resolve a named key to its Qt::Key + the text a real press carries. Returns false for an unknown name so the caller
//! can fall through to single-char handling. Case-insensitive.
inline bool namedKeyToQt(const QString& nameLower, int& outKey, QString& outText)
{
    outText = QString();

    if (nameLower == "tab")           { outKey = Qt::Key_Tab;       outText = "\t"; return true; }
    if (nameLower == "backtab")       { outKey = Qt::Key_Backtab;                   return true; }
    if (nameLower == "enter"
        || nameLower == "return")     { outKey = Qt::Key_Return;    outText = "\r"; return true; }
    if (nameLower == "esc"
        || nameLower == "escape")     { outKey = Qt::Key_Escape;                    return true; }
    if (nameLower == "space")         { outKey = Qt::Key_Space;     outText = " ";  return true; }
    if (nameLower == "backspace")     { outKey = Qt::Key_Backspace;                 return true; }
    if (nameLower == "del"
        || nameLower == "delete")     { outKey = Qt::Key_Delete;                    return true; }
    if (nameLower == "up")            { outKey = Qt::Key_Up;                        return true; }
    if (nameLower == "down")          { outKey = Qt::Key_Down;                      return true; }
    if (nameLower == "left")          { outKey = Qt::Key_Left;                      return true; }
    if (nameLower == "right")         { outKey = Qt::Key_Right;                     return true; }
    if (nameLower == "home")          { outKey = Qt::Key_Home;                      return true; }
    if (nameLower == "end")           { outKey = Qt::Key_End;                       return true; }
    if (nameLower == "pageup")        { outKey = Qt::Key_PageUp;                    return true; }
    if (nameLower == "pagedown")      { outKey = Qt::Key_PageDown;                  return true; }

    //! F1..F12 (and up to F24 should any shortcut use them).
    if (nameLower.size() >= 2 && nameLower.at(0) == QChar('f'))
    {
        bool okNum = false;
        const int n = nameLower.mid(1).toInt(&okNum);
        if (okNum && n >= 1 && n <= 24)
        {
            outKey = Qt::Key_F1 + (n - 1);
            return true;
        }
    }

    return false;
}

//! Parse a key spec like "Tab", "Shift+Tab", "Ctrl+Shift+Home", "a", "7", "+". Modifier prefixes are stripped
//! case-insensitively off the front; whatever remains is the key (a named key or a single character). "Shift+Tab"
//! resolves to Key_Backtab (the Qt convention a real Shift+Tab produces), so muse's nav-prev-panel shortcut matches.
inline KeySpec parseKeySpec(const std::string& spec)
{
    KeySpec out;
    QString s = QString::fromStdString(spec).trimmed();
    if (s.isEmpty())
    {
        return out;
    }

    //! Strip modifier prefixes off the front, longest-match first, until none remain. A lone "+" left as the key is
    //! preserved (e.g. "Ctrl++" -> Ctrl + '+').
    bool stripped = true;
    while (stripped && s.size() > 1)
    {
        stripped = false;
        struct { const char* prefix; Qt::KeyboardModifier mod; } table[] = {
            { "control+", Qt::ControlModifier },
            { "ctrl+",    Qt::ControlModifier },
            { "shift+",   Qt::ShiftModifier },
            { "alt+",     Qt::AltModifier },
            { "meta+",    Qt::MetaModifier },
            { "cmd+",     Qt::MetaModifier },
            { "win+",     Qt::MetaModifier },
        };
        for (const auto& e : table)
        {
            const QString pfx = QString::fromLatin1(e.prefix);
            if (s.size() > pfx.size() && s.left(pfx.size()).compare(pfx, Qt::CaseInsensitive) == 0)
            {
                out.mods |= e.mod;
                s = s.mid(pfx.size());
                stripped = true;
                break;
            }
        }
    }

    const QString keyPart = s;
    const QString keyLower = keyPart.toLower();

    int namedKey = 0;
    QString namedText;
    if (namedKeyToQt(keyLower, namedKey, namedText))
    {
        out.key = namedKey;
        out.text = namedText;
    }
    else if (keyPart.size() == 1)
    {
        //! Single printable char: Qt::Key for ASCII letters/digits/punctuation equals the uppercased unicode value
        //! (Key_A == 'A' == 0x41, Key_Plus == '+' == 0x2B, ...). text carries the char exactly as given.
        const QChar c = keyPart.at(0);
        out.key = c.toUpper().unicode();
        out.text = keyPart;
        //! A typed uppercase letter implies Shift so a receiver that inspects modifiers sees a real capital.
        if (c.isLetter() && c.isUpper())
        {
            out.mods |= Qt::ShiftModifier;
        }
    }
    else
    {
        //! Unknown multi-char key name.
        return out;
    }

    //! Qt produces Key_Backtab (not Shift+Key_Tab) for a real Shift+Tab; normalize so QShortcutMap matches nav-prev.
    if (out.key == Qt::Key_Tab && (out.mods & Qt::ShiftModifier))
    {
        out.key = Qt::Key_Backtab;
    }

    out.ok = true;

    return out;
}

//! Human-readable modifier list, e.g. "Ctrl+Shift" (empty when none). Order is stable (Ctrl, Shift, Alt, Meta).
inline std::string modifiersToString(Qt::KeyboardModifiers mods)
{
    QStringList parts;
    if (mods & Qt::ControlModifier) { parts << "Ctrl"; }
    if (mods & Qt::ShiftModifier)   { parts << "Shift"; }
    if (mods & Qt::AltModifier)     { parts << "Alt"; }
    if (mods & Qt::MetaModifier)    { parts << "Meta"; }

    return parts.join("+").toStdString();
}

//! "objectName(ClassName)" for a QObject, or "(null)" / "(ClassName)" when there is no objectName. Used throughout the
//! read-outs so a focus/nav item is identifiable even when it carries no objectName (many QML items do not).
inline std::string describeObject(const QObject* obj)
{
    if (!obj)
    {
        return "(null)";
    }

    const QString cls = QString::fromLatin1(obj->metaObject()->className());
    const QString name = obj->objectName();
    if (name.isEmpty())
    {
        return QString("(%1)").arg(cls).toStdString();
    }

    return QString("%1(%2)").arg(name, cls).toStdString();
}

//! Recursive find-by-objectName over a QQuickItem subtree (childItems, not QObject::children, so visual-only children
//! are included). Returns the first match in depth-first order, or nullptr. QObject::findChild could also work but this
//! keeps the walk to the visual item tree the automation tools reason about.
inline QQuickItem* findItemByObjectName(QQuickItem* root, const QString& objectName)
{
    if (!root || objectName.isEmpty())
    {
        return nullptr;
    }

    if (root->objectName() == objectName)
    {
        return root;
    }

    const QList<QQuickItem*> children = root->childItems();
    for (QQuickItem* child : children)
    {
        if (QQuickItem* found = findItemByObjectName(child, objectName))
        {
            return found;
        }
    }

    return nullptr;
}

//! Bounded nested event-loop settle so queued effects (focus-change notifications, QML bindings, nav activation) are
//! processed before a handler reads state back. Same idiom as ScreenshotController's capture spin. Runs on the GUI
//! thread; `ms` is a small ceiling, not a fixed wait (the loop just drains for that long).
inline void settle(int ms)
{
    QEventLoop loop;
    QTimer timer;
    timer.setSingleShot(true);
    QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
    timer.start(ms);
    loop.exec();
}

//! Resolve a child-index path ("0/2/1") from `root` to a QQuickItem: each component indexes into childItems() at that
//! depth. An empty path returns `root` itself. Returns nullptr on any out-of-range / malformed component. This is the
//! stable addressing scheme reprise.item-tree prints and the drive tools (get/set/invoke) accept alongside objectName.
inline QQuickItem* itemByPath(QQuickItem* root, const QString& path)
{
    if (!root)
    {
        return nullptr;
    }

    const QString trimmed = path.trimmed();
    if (trimmed.isEmpty())
    {
        return root;
    }

    QQuickItem* cur = root;
    const QStringList parts = trimmed.split('/', Qt::SkipEmptyParts);
    for (const QString& part : parts)
    {
        bool okNum = false;
        const int idx = part.toInt(&okNum);
        if (!okNum || idx < 0)
        {
            return nullptr;
        }

        const QList<QQuickItem*> children = cur->childItems();
        if (idx >= children.size())
        {
            return nullptr;
        }

        cur = children.at(idx);
        if (!cur)
        {
            return nullptr;
        }
    }

    return cur;
}

//! Stringify a QVariant into a JSON value the read-outs can carry: bool/number stay typed; everything else falls back to
//! its string form (empty string when it cannot convert). Keeps property dumps compact + lossless for the common types.
inline QJsonValue variantToJson(const QVariant& v)
{
    if (!v.isValid())
    {
        return QJsonValue();
    }

    switch (v.typeId())
    {
    case QMetaType::Bool:
        return QJsonValue(v.toBool());
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        return QJsonValue(v.toLongLong());
    case QMetaType::Double:
    case QMetaType::Float:
        return QJsonValue(v.toDouble());
    case QMetaType::QString:
        return QJsonValue(v.toString());
    default:
        break;
    }

    if (v.canConvert<QString>())
    {
        return QJsonValue(v.toString());
    }

    return QJsonValue(QString::fromLatin1(v.typeName()));
}
}
