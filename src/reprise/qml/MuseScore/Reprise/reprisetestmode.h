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
#include <qqmlintegration.h>

namespace mu::reprise {
//! QML-readable mirror of the REPRISE_TEST_MODE process flag (set in src\app\main.cpp from the --test / --headless-capture
//! launch flag). A trivial, context-free QML element (same lightweight pattern as ImportErrorModel) that every reprise fork
//! top-level dialog (import-options / progress / confirm / error) instantiates, so it can, in its Component.onCompleted,
//! render itself fully transparent (window opacity 0) when a headless MCP capture session is driving the app. Opacity 0 (set
//! BEFORE the first show) leaves the window never visible on screen and never flashing, yet logically shown + exposed -- which
//! the software-backend QQuickWindow capture path requires (it waits on isVisible() && isExposed() before grabWindow(), and
//! grabWindow renders the scene graph regardless of on-screen opacity). The main window itself is hidden separately in
//! startupwindowmodel.cpp; the splash is suppressed in guiapp.cpp. CONSTANT: the mode is fixed for the process lifetime.
//! REPRISE DIVERGENCE (src\reprise).
class RepriseTestMode : public QObject
{
    Q_OBJECT

    QML_ELEMENT

    Q_PROPERTY(bool active READ active CONSTANT)

public:
    explicit RepriseTestMode(QObject* parent = nullptr);

    bool active() const;
};
}
