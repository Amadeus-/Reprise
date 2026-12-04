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

#include <QObject>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "iappshellconfiguration.h"
#include "update/iupdateconfiguration.h"
#include "global/iglobalconfiguration.h"
#include "global/iapplication.h"
#include "reprise/internal/iaudiverisinfo.h"

class QUrl;

namespace mu::appshell {
class AboutModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    QML_ELEMENT

    //! Reprise "Components" block: the Audiveris version shown in About updates via audiverisVersionChanged once the
    //! async probe returns (both read-only, so one NOTIFY covers them).
    Q_PROPERTY(QString audiverisVersion READ audiverisVersion NOTIFY audiverisVersionChanged)
    Q_PROPERTY(bool audiverisProbed READ audiverisProbed NOTIFY audiverisVersionChanged)

    muse::GlobalInject<IAppShellConfiguration> configuration;
    muse::GlobalInject<muse::update::IUpdateConfiguration> updateConfiguration;
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<muse::IApplication> application;
    muse::GlobalInject<mu::reprise::IAudiverisInfo> audiverisInfo;

public:
    explicit AboutModel(QObject* parent = nullptr);

    Q_INVOKABLE QString museScoreVersion() const;

    //! Bare MAJOR.MINOR.PATCH version string (e.g. "0.19.11"), with no "Unstable prerelease for" wrap and no build
    //! suffix. Used by the About "Components" block so the Reprise line matches the plain "Qt x" / "Audiveris x" format.
    Q_INVOKABLE QString repriseVersion() const;

    Q_INVOKABLE QString museScoreRevisionLink() const;
    Q_INVOKABLE QString museScoreBuildDateTime() const;
    Q_INVOKABLE QVariantMap museScoreUrl() const;
    Q_INVOKABLE QVariantMap museScoreForumUrl() const;
    Q_INVOKABLE QVariantMap museScoreContributionUrl() const;
    Q_INVOKABLE QVariantMap museScorePrivacyPolicyUrl() const;

    Q_INVOKABLE QVariantMap musicXMLLicenseUrl() const;
    Q_INVOKABLE QVariantMap musicXMLLicenseDeedUrl() const;

    //! Runtime Qt version (qVersion()), shown in the Reprise "Components" block.
    Q_INVOKABLE QString qtVersion() const;

    //! Cached Audiveris engine version ("" until the async probe returns or when Audiveris is unavailable), and whether
    //! a probe has finished (so QML can show "checking..." vs "version unavailable"). The probe itself is kicked once
    //! from the constructor (About open), so these stay simple const reads.
    QString audiverisVersion() const;
    bool audiverisProbed() const;

    Q_INVOKABLE void copyRevisionToClipboard() const;

    Q_INVOKABLE void toggleDevMode();

signals:
    void audiverisVersionChanged();

private:
    QVariantMap makeUrl(const QUrl& url, bool showPath = true) const;
};
}
