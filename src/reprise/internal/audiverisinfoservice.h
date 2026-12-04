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

#include <string>

#include <QObject>
#include <QString>

#include "modularity/ioc.h"
#include "async/notification.h"

#include "iaudiverisinfo.h"
#include "irepriseconfiguration.h"

class QProcess;

namespace mu::reprise {
//! NOTE: Async Audiveris-version probe, the single owner of IAudiverisInfo. It runs `<audiveris> -version` through a
//! raw QProcess in signal mode (start() + finished), so the Help > About dialog can ask for the engine version without
//! ever blocking the UI thread on process launch. The version is parsed out of Audiveris's own banner ("- Version: X")
//! and cached for the rest of the session; a failure/absent-Audiveris/timeout leaves the cache empty with probed()=true.
//! A QObject so it can parent the QProcess and connect its finished signal; app-lifetime (registered in registerExports).
class AudiverisInfoService : public QObject, public IAudiverisInfo
{
    Q_OBJECT

public:
    explicit AudiverisInfoService(QObject* parent = nullptr);
    ~AudiverisInfoService() override;

    std::string cachedVersion() const override;
    bool probed() const override;
    void requestVersionProbe() override;
    muse::async::Notification versionChanged() const override;

private:
    muse::GlobalInject<IRepriseConfiguration> repriseConfiguration;

    //! Locate the Audiveris executable (configured override if present, else detection) -- same resolution the runner uses.
    muse::io::path_t findAudiveris() const;

    //! Parse the Audiveris "-version" banner for the "- Version: X" line; empty if no version token is present.
    static QString parseVersion(const QString& output);

    //! Tear down the current probe process + timeout timer and record the outcome (version, or empty on failure), then notify.
    void finishProbe(const QString& version);

    QProcess* m_process = nullptr;

    //! "" until a successful probe; the parsed version thereafter. Only read/written on the UI thread.
    QString m_version;

    //! True once a probe has finished (success or failure), so callers distinguish "checking" from "unavailable".
    bool m_probed = false;

    //! Guards against launching a second probe while one is in flight.
    bool m_probing = false;

    muse::async::Notification m_versionChanged;
};
}
