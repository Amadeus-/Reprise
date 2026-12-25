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

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "rcommand/icommanddispatcher.h"
#include "project/iprojectsession.h"

namespace mu::reprise {
//! View-model behind the notation status-bar "Export to file or notation software" button (0.26.0). `available` is true
//! whenever a project is open (mirrors ExportCommand's HasProject enable rule), giving a persistent, always-visible path to
//! File > Export while editing -- the left-nav Export entry is unreachable once a score is open (same rationale as the 0.25.0
//! dialog pivot). `openExport()` dispatches command://project/export, the SAME command the File-menu Export item fires, which
//! opens the 0.25.0 Export dialog (Export to file / Send to notation software). Recomputes + re-notifies on projectChanged so
//! the button appears the instant a score opens and hides when the last one closes. Sibling to RepriseEditImportDetailsModel.
//! REPRISE DIVERGENCE (src\reprise).
class RepriseStatusBarExportModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(bool available READ available NOTIFY availableChanged)

    QML_ELEMENT

    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };
    muse::ContextInject<muse::rcommand::ICommandDispatcher> commandDispatcher = { this };

public:
    explicit RepriseStatusBarExportModel(QObject* parent = nullptr);

    bool available() const { return m_available; }

    //! Wire up the IoC context + the projectChanged subscription. Deferred to a QML Component.onCompleted call (NOT the
    //! ctor): iocCtxForQmlObject(this) is lazy and reads qmlContext(this), which QML attaches only AFTER this C++ ctor
    //! returns -- touching a ContextInject any earlier trips the "QQmlContext is not set" assert.
    Q_INVOKABLE void init();

    //! Dispatch command://project/export -- opens the File > Export dialog (the exact command the File-menu Export item
    //! fires). A no-op when no dispatcher is resolved yet.
    Q_INVOKABLE void openExport();

signals:
    void availableChanged();

private:
    //! Recompute m_available from whether a project is open and emit availableChanged when it flips.
    void recompute();

    bool m_inited = false;
    bool m_available = false;
};
}
