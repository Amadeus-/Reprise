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

#include <QByteArray>
#include <QString>

#include "modularity/ioc.h"
#include "global/iapplication.h"
#include "global/iglobalconfiguration.h"
#include "global/io/ifilesystem.h"

#include "ifeedbacksubmitservice.h"
#include "iaudiverisinfo.h"

namespace mu::reprise {
//! NOTE: The single owner of IFeedbackSubmitService (Reprise 0.20.0 Feedback Client, Phase 1). Builds a multipart/form-data
//! body from the caller's fields plus the auto-context it fills (appVersion, the OS userAgent, the empty honeypot, and -- for
//! a bug report -- the recent log tail), POSTs it to the feedback endpoint with a QNetworkAccessManager, blocks (pumping the
//! event loop) on the reply, and parses the JSON. App-lifetime (registered in RepriseModule::registerExports); not a QObject
//! (the QNetworkAccessManager + reply live on the stack inside submit(), the LanguagePackService download idiom).
class FeedbackSubmitService : public IFeedbackSubmitService
{
    muse::GlobalInject<muse::IApplication> application;
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
    muse::GlobalInject<muse::io::IFileSystem> fileSystem;
    //! The DETECTED Audiveris + bundled-Tesseract versions for the submission's audiverisVersion/tesseractVersion fields.
    //! Globally exported (MODULE_GLOBAL_INTERFACE), reached the same way the appshell AboutModel reaches it via GlobalInject.
    muse::GlobalInject<IAudiverisInfo> audiverisInfo;

public:
    FeedbackSubmitService() = default;

    FeedbackResult submit(const FeedbackSubmission& submission) override;

    FeedbackResolvedContext resolveContext(const FeedbackSubmission& submission) const override;

private:
    //! The OS string sent as `userAgent`: the pretty product name + the CPU architecture (mirrors aboutmodel.cpp's revision
    //! clipboard string), e.g. "Windows 11 Version 24H2 (x86_64)". Never carries the user's name or any private detail.
    QString buildUserAgent() const;

    //! Build the recent-log tail attachment for a bug report: find the newest Reprise session log under
    //! globalConfiguration()->userAppDataPath()/logs, read its last ~150 KB, strip NUL/control bytes to genuine text, and
    //! return it as a *.log text/plain part. Returns false (no part) when no readable log exists.
    bool buildLogTailAttachment(FeedbackAttachment& out) const;
};
}
