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

#include <QString>

#include "modularity/ioc.h"
#include "async/notification.h"

#include "iaudiverisinfo.h"
#include "irepriseconfiguration.h"

namespace mu::reprise {
//! NOTE: The single owner of IAudiverisInfo. It reports the installed Audiveris OMR engine's version and the bundled
//! Tesseract OCR engine's version for the Help > About "Components" block by reading them straight off the DETECTED
//! Audiveris install -- WITHOUT launching the JVM. The Audiveris version is the Implementation-Version field of
//! META-INF/MANIFEST.MF inside app/audiveris.jar (read via muse::ZipReader); the Tesseract version is parsed from the
//! "tesseract-X.Y.Z-<preset>.jar" filename shipped beside it. Both reads are cheap local file/zip operations, so the
//! probe runs synchronously and caches the result PER RESOLVED LAUNCHER PATH: changing the Audiveris-executable preference
//! makes the next probe re-read the new install (no restart), while a repeat read of the same path is served from cache.
//! The outcome is still published via versionChanged() so the About view-model's relay is unchanged. Absent/unlocatable
//! Audiveris -> both versions stay empty, probed()=true.
class AudiverisInfoService : public IAudiverisInfo
{
public:
    explicit AudiverisInfoService() = default;

    std::string audiverisVersion() const override;
    std::string tesseractVersion() const override;
    bool probed() const override;
    void requestVersionProbe() override;
    muse::async::Notification versionChanged() const override;

private:
    muse::GlobalInject<IRepriseConfiguration> repriseConfiguration;

    //! Locate the Audiveris executable (configured override if present, else detection) -- same resolution the runner uses.
    muse::io::path_t findAudiveris() const;

    //! Resolve the directory holding Audiveris's jars (app/ or lib/) from the detected launcher path; empty if not found.
    static QString findJarDir(const muse::io::path_t& launcher);

    //! Read Implementation-Version (fallback Specification-Version) from META-INF/MANIFEST.MF inside audiverisJar.
    static QString readAudiverisVersion(const QString& audiverisJarPath);

    //! Parse "X.Y.Z" out of the "tesseract-X.Y.Z-<preset>.jar" filename in jarDir; empty if no such jar is present.
    static QString readTesseractVersion(const QString& jarDir);

    //! "" until probed; the read versions thereafter. Only read/written on the UI thread.
    QString m_audiverisVersion;
    QString m_tesseractVersion;

    //! The resolved Audiveris launcher path the cached versions were read FROM. requestVersionProbe() re-reads whenever the
    //! currently configured/detected launcher differs from this, so changing the Audiveris path refreshes the versions with
    //! no restart. Empty until the first probe.
    QString m_probedFromPath;

    //! True once a probe has finished (success or failure), so callers distinguish "checking" from "not detected".
    bool m_probed = false;

    muse::async::Notification m_versionChanged;
};
}
