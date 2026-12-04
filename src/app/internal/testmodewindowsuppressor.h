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

#include <QObject>

class QCoreApplication;

namespace mu::app {
//! Reprise dev test mode (--test / --headless-capture, signalled via REPRISE_TEST_MODE in src\app\main.cpp): a GLOBAL top-level
//! window suppressor. The older per-window suppression (splash early-return, main-window pre-show hide, the per-dialog QML x/y-clamp
//! + content-hide, the startup-prompt gates) only covered the windows we knew about by name, so any un-gated top-level window (e.g.
//! Help>About, Preferences) still popped on the user's screen. This installs ONE application-global QObject event filter on the
//! QGuiApplication that auto-handles EVERY non-main top-level window with no per-window code: on the window's surface creation / first
//! show it is parked far off every physical screen, made no-activate, and its painted content is hidden; a re-clamp on every position
//! change yanks it back off-screen the instant anything moves it on-screen (the generalised form of the fork-dialog clamp). It touches
//! ONLY reprise-owned src\ -- muse\ stays pristine. REPRISE DIVERGENCE (src\app).
//!
//! Discriminator (why this reliably excludes the main window without any muse edit or IoC lookup): every muse on-demand dialog/popup
//! window is a QQuickView (muse\...\windowview.cpp: m_view = new QQuickView(...)), while the main window is an ApplicationWindow created
//! as a plain QQuickWindow that is NOT a QQuickView (muse\...\guiapplication.cpp loadMainWindow: dynamic_cast<QQuickWindow*>). So
//! qobject_cast<QQuickView*>(window) is true for exactly the non-main dialog/popup windows and false for the main window (which is
//! already handled, hidden, by startupwindowmodel.cpp) and for any internal render/offscreen helper window. The main window is thus
//! left entirely untouched, as required.
//!
//! Capture compatibility: content is hidden ONLY on surface-created / show -- events that fire while the window is first mapped, NEVER
//! during a grab. The capture path (CaptureContentVisibleGuard in src\reprise) re-shows the target window's content on the still
//! off-screen window for the grab and restores it; a grab triggers at most Expose/Move (handled here as position-only, content left
//! alone), so this filter never fights the guard and captures stay non-blank.
class TestModeWindowSuppressor : public QObject
{
public:
    explicit TestModeWindowSuppressor(QObject* parent = nullptr);

    //! Installs a single suppressor as an application-global event filter, but ONLY when REPRISE_TEST_MODE is set. A normal launch
    //! installs nothing, so non-test behaviour is byte-for-byte unchanged. The filter is parented to the application so it lives for
    //! the whole run.
    static void installIfTestMode(QCoreApplication* app);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
};
}
