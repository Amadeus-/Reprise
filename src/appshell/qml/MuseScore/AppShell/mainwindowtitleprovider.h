/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <qqmlintegration.h>

#include "async/asyncable.h"
#include "project/iprojectsession.h"
#include "modularity/ioc.h"
#include "global/iapplication.h"
#include "interactive/iinteractive.h"

#include "internal/iappshellcommandscontroller.h"

namespace mu::appshell {
class MainWindowTitleProvider : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    Q_PROPERTY(QString filePath READ filePath NOTIFY filePathChanged)
    Q_PROPERTY(bool fileModified READ fileModified NOTIFY fileModifiedChanged)

    //! NOTE: True only when the user explicitly entered full screen. Used by the Windows title bar to
    //! decide whether to hide the title text + caption buttons, instead of Window.visibility (which Qt
    //! misreports as FullScreen for a maximized frameless window that covers the whole screen).
    Q_PROPERTY(bool requestedFullScreen READ requestedFullScreen NOTIFY requestedFullScreenChanged)

    QML_ELEMENT

    muse::ContextInject<project::IProjectSession> context = { this };
    muse::ContextInject<IAppshellCommandsController> commandsController = { this };
    muse::ContextInject<muse::IInteractive> interactive = { this };
    muse::GlobalInject<muse::IApplication> application;

public:
    explicit MainWindowTitleProvider(QObject* parent = nullptr);

    Q_INVOKABLE void load();

    QString title() const;
    QString filePath() const;
    bool fileModified() const;
    bool requestedFullScreen() const;

signals:
    void titleChanged(QString title);
    void filePathChanged(QString filePath);
    void fileModifiedChanged(bool fileModified);
    void requestedFullScreenChanged();

private:
    void update();

    //! Reprise: true only while a score is actually being edited on the notation page. Keys off the current
    //! MAIN page (the notation page is in the interactive stack only when it is the current primary page), so
    //! the Home/Scans page never inherits the open score's filename in the window title.
    bool isEditingNotation() const;

    void setTitle(const QString& title);
    void setFilePath(const QString& filePath);
    void setFileModified(bool fileModified);

    QString m_title;
    QString m_filePath;
    bool m_fileModified;
};
}
