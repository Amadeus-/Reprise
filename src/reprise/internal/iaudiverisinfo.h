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
//! NOTE: Reprise-own, app-lifetime service that reports the installed Audiveris engine's version for the
//! Help > About "Components" block. It launches `<audiveris> -version` ASYNCHRONOUSLY (QProcess, off the UI
//! thread) the first time a caller asks, parses the "- Version:" line out of Audiveris's own banner, and caches
//! it so later reads are instant. Exported globally so the appshell AboutModel (a different module) can reach it
//! via GlobalInject without blocking the dialog on the probe. If Audiveris is not installed, the probe fails, or
//! it times out, the cached version stays empty and probed() goes true so the caller can show "version unavailable".
class IAudiverisInfo : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IAudiverisInfo)

public:
    virtual ~IAudiverisInfo() = default;

    //! The parsed Audiveris version (e.g. "5.11.0"), or empty if not yet probed, Audiveris is absent, or the probe failed.
    virtual std::string cachedVersion() const = 0;

    //! True once a probe has completed (success OR failure), so a caller can tell "still checking" from "unavailable".
    virtual bool probed() const = 0;

    //! Kick an async `-version` probe if the version is not already cached and no probe is in flight. Returns immediately;
    //! the UI thread is never blocked. The result arrives via versionChanged(). A no-op once a version is cached.
    virtual void requestVersionProbe() = 0;

    //! Fires on the UI thread when a probe completes and cachedVersion()/probed() have been updated.
    virtual muse::async::Notification versionChanged() const = 0;
};
}
