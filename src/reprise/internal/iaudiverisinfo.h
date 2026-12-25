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

#include "modularity/imoduleinterface.h"
#include "async/notification.h"

namespace mu::reprise {
//! NOTE: Reprise-own, app-lifetime service that reports the version of the installed Audiveris OMR engine AND the
//! Tesseract OCR engine bundled inside it, for the Help > About "Components" block. It reads them from the DETECTED
//! Audiveris install (the same path the import runner uses) WITHOUT launching the JVM: the Audiveris version comes
//! from the Implementation-Version field of META-INF/MANIFEST.MF inside app/audiveris.jar, and the Tesseract version
//! from the "tesseract-X.Y.Z-<preset>.jar" filename the install ships beside it. Exported globally so the appshell
//! AboutModel (a different module) can reach it via GlobalInject. If Audiveris is not installed/located, both
//! versions stay empty and probed() goes true so the caller can show a "not detected" string instead of a number.
class IAudiverisInfo : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IAudiverisInfo)

public:
    virtual ~IAudiverisInfo() = default;

    //! The installed Audiveris version (e.g. "5.11.0"), or empty if not yet probed, Audiveris is absent, or the read failed.
    virtual std::string audiverisVersion() const = 0;

    //! The bundled Tesseract OCR version (e.g. "5.5.2"), or empty if not yet probed, Audiveris is absent, or the read failed.
    virtual std::string tesseractVersion() const = 0;

    //! True once a probe has completed (success OR failure), so a caller can tell "still checking" from "not detected".
    virtual bool probed() const = 0;

    //! Read the installed Audiveris/Tesseract versions. A cheap local jar/manifest + directory read (no JVM launch); the
    //! result is published via versionChanged(). Served from cache while the configured/detected Audiveris launcher is
    //! unchanged; re-reads when the Audiveris path changes, so About/the feedback stamp refresh with no restart.
    virtual void requestVersionProbe() = 0;

    //! Fires on the UI thread when a probe completes and audiverisVersion()/tesseractVersion()/probed() have been updated.
    virtual muse::async::Notification versionChanged() const = 0;
};
}
