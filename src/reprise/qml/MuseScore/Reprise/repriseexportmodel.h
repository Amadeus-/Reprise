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
#include <QString>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "global/iglobalconfiguration.h"
#include "global/io/path.h"

#include "project/iprojectsession.h"
#include "project/inotationwritersregister.h"

#include "internal/irepriseconfiguration.h"

namespace mu::reprise {
//! View-model behind the 0.25.0 "Send to notation software" group hosted INSIDE the File > Export dialog (project module's
//! ExportDialog.qml). One concern:
//!
//! "Send to...": sendTo(appId) writes the CURRENT IN-MEMORY score (with the user's proofing edits, NOT the last-saved
//! file) to a temp UNCOMPRESSED .musicxml under muse's app-data dir, then launches the external notation app at the path set in
//! Preferences > Reprise > Notation Software with that file as an argument. UNIFORM MusicXML for all four targets (MuseScore
//! included) -- this sidesteps the MuseScore-5 .mscz forward-incompatibility and every cross-app issue. Each target is enabled
//! only when its configured path is a real file on disk (the *Available properties drive the gray-out).
//!
//! The dialog's native file-format export UI (format dropdown + options + Export button) already covers "save as <format>", so
//! the model carries NO save-as shortcut -- just the send-to targets and the gray-out state behind them.
//!
//! Lazy-IoC idiom (per ImportConfirmModel / BadTimingNavigatorModel): iocCtxForQmlObject(this) is lazy (reads qmlContext(this),
//! attached only AFTER the ctor), so nothing context-dependent runs in the ctor -- it is all deferred to load(), called from
//! Component.onCompleted. REPRISE DIVERGENCE (src\reprise).
class RepriseExportModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT;

    //! true once a score is open to export/send (Group 1 + Group 2 are meaningless with no score). Read-only to QML.
    Q_PROPERTY(bool hasScore READ hasScore NOTIFY availabilityChanged)

    //! Group-2 gray-out: each true IFF the app's Preferences path is non-empty AND the file exists on disk (QFile::exists).
    Q_PROPERTY(bool sibeliusAvailable READ sibeliusAvailable NOTIFY availabilityChanged)
    Q_PROPERTY(bool finaleAvailable READ finaleAvailable NOTIFY availabilityChanged)
    Q_PROPERTY(bool musescoreAvailable READ musescoreAvailable NOTIFY availabilityChanged)
    Q_PROPERTY(bool doricoAvailable READ doricoAvailable NOTIFY availabilityChanged)

    muse::GlobalInject<mu::reprise::IRepriseConfiguration> repriseConfiguration;
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<mu::project::INotationWritersRegister> writers;
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

public:
    explicit RepriseExportModel(QObject* parent = nullptr);

    //! Refresh the gray-out state (called from Component.onCompleted and whenever the dialog is shown).
    Q_INVOKABLE void load();

    //! Export the current in-memory score to a temp .musicxml and open it in the external app (appId =
    //! "sibelius" | "finale" | "musescore" | "dorico"). A no-op when the app is not available or no score is open.
    Q_INVOKABLE void sendTo(const QString& appId);

    bool hasScore() const;
    bool sibeliusAvailable() const;
    bool finaleAvailable() const;
    bool musescoreAvailable() const;
    bool doricoAvailable() const;

signals:
    void availabilityChanged();

private:
    //! The configured program path for appId, or empty when unknown.
    muse::io::path_t appPath(const QString& appId) const;

    //! True when path is a non-empty, existing file on disk (the single gray-out gate).
    bool appAvailable(const muse::io::path_t& path) const;

    //! The Reprise send-to temp dir (userAppDataPath()/reprise-send), created on demand. Its contents are overwritten per send
    //! and swept on app exit (a one-time aboutToQuit hook, registered the first time the model is constructed).
    muse::io::path_t tempDir() const;

    //! A filesystem-safe base name derived from the current score's title (falls back to "score").
    QString safeScoreBaseName() const;
};
}
