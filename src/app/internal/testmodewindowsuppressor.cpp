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

#include "testmodewindowsuppressor.h"

#include <QCoreApplication>
#include <QEvent>
#include <QPlatformSurfaceEvent>
#include <QQuickItem>
#include <QQuickView>
#include <QtGlobal>

#include "log.h"

using namespace mu::app;

//! Far off every physical screen -- the same park point the main-window pre-show hide and the per-dialog QML clamp already use.
static const QPoint OFFSCREEN_POS(-32000, -32000);

TestModeWindowSuppressor::TestModeWindowSuppressor(QObject* parent)
    : QObject(parent)
{
}

void TestModeWindowSuppressor::installIfTestMode(QCoreApplication* app)
{
    if (!qEnvironmentVariableIsSet("REPRISE_TEST_MODE"))
    {
        return;
    }

    if (!app)
    {
        LOGW() << "REPRISE_TEST_MODE: no application to install the global window suppressor on";
        return;
    }

    //! Parented to the application so it lives for the whole run; installed on the application object so it receives EVERY event
    //! delivered to EVERY object (the application-global filter), which includes every top-level window's surface/show/expose/move.
    TestModeWindowSuppressor* suppressor = new TestModeWindowSuppressor(app);
    app->installEventFilter(suppressor);

    LOGI() << "REPRISE_TEST_MODE: global top-level-window suppressor installed";

    return;
}

bool TestModeWindowSuppressor::eventFilter(QObject* watched, QEvent* event)
{
    //! Only the window lifecycle/geometry events can map or move a window; everything else passes straight through untouched.
    const QEvent::Type type = event->type();
    const bool isSurfaceCreated = (type == QEvent::PlatformSurface)
                                  && (static_cast<QPlatformSurfaceEvent*>(event)->surfaceEventType()
                                      == QPlatformSurfaceEvent::SurfaceCreated);

    const bool isInteresting = (type == QEvent::Show)
                               || (type == QEvent::Expose)
                               || (type == QEvent::Move)
                               || (type == QEvent::PlatformSurface);

    if (!isInteresting)
    {
        return QObject::eventFilter(watched, event);
    }

    //! The discriminator: a QQuickView is one of muse's on-demand dialog/popup windows (WindowView/DialogView/PopupView all host a
    //! QQuickView). The main window is an ApplicationWindow created as a plain QQuickWindow (NOT a QQuickView) and is already handled
    //! by startupwindowmodel.cpp, so it, and any internal render/offscreen helper window, falls through here untouched.
    QQuickView* view = qobject_cast<QQuickView*>(watched);
    if (!view)
    {
        return QObject::eventFilter(watched, event);
    }

    //! Read the frameless state BEFORE touching any flag (setFlag below preserves it, but reading it first is clearest). A frameless
    //! DialogView is a per-pixel-alpha (UpdateLayeredWindow) window; the fork dialogs set frameless:true, the stock dialogs (About,
    //! Preferences, ...) do not.
    const bool frameless = view->flags().testFlag(Qt::FramelessWindowHint);

    //! Park it off every physical screen FIRST (before the flag change below, so that if changing window flags forces the platform to
    //! recreate/re-show the native window, it comes back at the already off-screen geometry rather than flashing at its on-screen one).
    //! This is the generalised form of the per-dialog x/y-clamp Connections: re-clamped on Show, Expose, surface creation AND every
    //! Move, so the instant muse's showView()->setGeometry() (or anything else) puts it back on-screen it is yanked straight back off.
    //! The '!=' guard means the re-clamp that this very setPosition triggers is a no-op, so there is no feedback loop.
    if (view->position() != OFFSCREEN_POS)
    {
        view->setPosition(OFFSCREEN_POS);
    }

    //! Never steal focus / never activate over the user's work. Set once (changing window flags can force a platform re-show, so we
    //! avoid churning it on every event; the fork dialogs already open NoActivateFocus, so this is a no-op for them).
    if (!view->flags().testFlag(Qt::WindowDoesNotAcceptFocus))
    {
        view->setFlag(Qt::WindowDoesNotAcceptFocus, true);
    }

    //! Content-hide ONLY frameless windows. For them it is the REAL on-screen guarantee: a frameless per-pixel-alpha dialog ignores
    //! window opacity, so hiding the painted content (the QQuickView root item) is what ensures no visible frame even if an off-screen
    //! move were a frame late. A normal (framed) window is fully hidden by the off-screen move ALONE -- so we deliberately do NOT
    //! content-hide it, because its capture path (e.g. capturePreferences) grabs it WITHOUT a CaptureContentVisibleGuard and would come
    //! back blank if its content were hidden. Done only on surface creation / first show -- both fire while the window is first mapped
    //! (before the first present) and NEVER during a grab. The frameless capture paths DO wrap the grab in CaptureContentVisibleGuard,
    //! which re-shows this same root content on the still off-screen window for the grab and restores it; a grab emits at most
    //! Expose/Move (handled above as position-only), so this filter never re-hides content mid-capture and captures stay non-blank.
    if (frameless && (type == QEvent::Show || isSurfaceCreated))
    {
        QQuickItem* root = view->rootObject();
        if (root && root->isVisible())
        {
            root->setVisible(false);
        }
    }

    //! Do NOT consume the event -- muse still needs to process it (geometry/size resolution in showView, etc.). We only mutate window
    //! state as a side effect.
    return QObject::eventFilter(watched, event);
}
