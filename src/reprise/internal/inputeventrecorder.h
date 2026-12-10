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

#include <QEvent>
#include <QJsonArray>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLatin1String>
#include <QMouseEvent>
#include <QObject>
#include <QShortcutEvent>
#include <QString>

//! NOTE Reprise 0.21.0 dev-only (--test gated) AUTOMATION W3 helper: an application-level event filter that records the
//! INPUT + navigation events Qt actually delivers, so reprise.event-capture can prove what an injected key/mouse did.
//! No Q_OBJECT / moc is needed -- it only overrides the virtual eventFilter() (no signals/slots). It is installed on
//! qApp while capturing and removed when stopped; the owning AutomationController holds it and reads m_events back. The
//! recorder is PASSIVE: eventFilter always returns false, so it never consumes or alters the events it observes.

namespace mu::reprise {
class InputEventRecorder : public QObject
{
public:
    explicit InputEventRecorder(QObject* parent = nullptr)
        : QObject(parent) {}

    void setMax(int max) { m_max = max > 0 ? max : 400; }
    void clear() { m_events = QJsonArray(); }
    int count() const { return m_events.size(); }
    const QJsonArray& events() const { return m_events; }

protected:
    bool eventFilter(QObject* obj, QEvent* ev) override
    {
        if (!ev)
        {
            return false;
        }

        const QEvent::Type t = ev->type();
        const char* typeName = nullptr;
        QString detail;

        switch (t)
        {
        case QEvent::KeyPress:          typeName = "KeyPress";          break;
        case QEvent::KeyRelease:        typeName = "KeyRelease";        break;
        case QEvent::ShortcutOverride:  typeName = "ShortcutOverride";  break;
        case QEvent::MouseButtonPress:  typeName = "MouseButtonPress";  break;
        case QEvent::MouseButtonRelease: typeName = "MouseButtonRelease"; break;
        case QEvent::MouseMove:         typeName = "MouseMove";         break;
        case QEvent::Shortcut:          typeName = "Shortcut";          break;
        default:                        break;
        }

        if (!typeName)
        {
            return false;   // only the input/nav events above are recorded
        }

        if (t == QEvent::KeyPress || t == QEvent::KeyRelease || t == QEvent::ShortcutOverride)
        {
            const QKeyEvent* ke = static_cast<QKeyEvent*>(ev);
            detail = QString("key=%1 mods=0x%2 text='%3'")
                     .arg(QString::number(ke->key(), 16))
                     .arg(QString::number(static_cast<int>(ke->modifiers()), 16))
                     .arg(ke->text());
        }
        else if (t == QEvent::MouseButtonPress || t == QEvent::MouseButtonRelease || t == QEvent::MouseMove)
        {
            const QMouseEvent* me = static_cast<QMouseEvent*>(ev);
            detail = QString("button=0x%1 buttons=0x%2 pos=%3,%4")
                     .arg(QString::number(static_cast<int>(me->button()), 16))
                     .arg(QString::number(static_cast<int>(me->buttons()), 16))
                     .arg(me->position().x())
                     .arg(me->position().y());
        }
        else if (t == QEvent::Shortcut)
        {
            const QShortcutEvent* se = static_cast<QShortcutEvent*>(ev);
            detail = QString("shortcut='%1'").arg(se->key().toString());
        }

        if (m_events.size() < m_max)
        {
            QJsonObject e;
            e["i"] = m_events.size();
            e["type"] = QLatin1String(typeName);
            e["target"] = obj ? obj->objectName() : QString();
            e["class"] = obj ? QString::fromLatin1(obj->metaObject()->className()) : QString();
            e["detail"] = detail;
            m_events.append(e);
        }

        return false;   // never consume -- purely observational
    }

private:
    QJsonArray m_events;
    int m_max = 400;
};
}
