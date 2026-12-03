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

#include <QPointer>
#include <QQuickItem>
#include <QQuickView>
#include <QQuickWindow>

namespace mu::reprise {
//! In REPRISE_TEST_MODE the fork dialogs are content-hidden by default (frameless windows ignore window opacity, so hiding the root content
//! item is what guarantees no painted frame). The on-demand capture grab re-enables it for the grab only; this guard saves the content
//! item's visible flag, forces it true, and restores it on scope exit so every return path restores. The window-level isVisible()/isExposed()
//! the capture waits on are unaffected by it. The WindowView hosts its content as the root object of its QQuickView.
class CaptureContentVisibleGuard
{
public:
    explicit CaptureContentVisibleGuard(QQuickWindow* window)
    {
        QQuickView* view = qobject_cast<QQuickView*>(window);
        QQuickItem* root = view ? view->rootObject() : nullptr;
        if (root)
        {
            m_item = root;
            m_wasVisible = root->isVisible();
            root->setVisible(true);
        }

        return;
    }

    ~CaptureContentVisibleGuard()
    {
        if (m_item)
        {
            m_item->setVisible(m_wasVisible);
        }

        return;
    }

private:
    QPointer<QQuickItem> m_item;
    bool m_wasVisible = true;
};
}
