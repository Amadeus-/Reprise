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

#include <QString>

#include "modularity/ioc.h"
#include "global/iglobalconfiguration.h"

#include "irepriseconfiguration.h"

namespace mu::reprise {
//! settings()-backed implementation of IRepriseConfiguration. Keys live under the reprise/* group so upstream
//! merges stay clean. The Audiveris detection search-order is a faithful Qt port of the C# Reprise Recognizer.
class RepriseConfiguration : public IRepriseConfiguration
{
public:
    RepriseConfiguration() = default;

    //! Seed the default values (called from the module's onInit).
    void init();

    muse::io::path_t audiverisPath() const override;
    void setAudiverisPath(const muse::io::path_t& path) override;

    int scanResolution() const override;
    void setScanResolution(int dpi) override;

    std::string ocrLanguage() const override;
    void setOcrLanguage(const std::string& code) override;

    muse::io::path_t lastImportPdfDir() const override;
    void setLastImportPdfDir(const muse::io::path_t& dir) override;

    bool hasConfirmDialogPosition() const override;
    int confirmDialogX() const override;
    int confirmDialogY() const override;
    void setConfirmDialogPosition(int x, int y) override;

    void clearInstrumentNamePrefs() override;

    std::string importLyricsFontFace() const override;
    void setImportLyricsFontFace(const std::string& face) override;
    double importLyricsFontSize() const override;
    void setImportLyricsFontSize(double pt) override;
    bool hasCustomImportLyricsFont() const override;

    bool importPdfOptionsFrameless() const override;
    void setImportPdfOptionsFrameless(bool frameless) override;

    muse::io::path_t detectAudiveris() const override;
    bool isAudiverisPathValid() const override;

    muse::io::path_t sibeliusPath() const override;
    void setSibeliusPath(const muse::io::path_t& path) override;
    muse::io::path_t finalePath() const override;
    void setFinalePath(const muse::io::path_t& path) override;
    muse::io::path_t musescorePath() const override;
    void setMusescorePath(const muse::io::path_t& path) override;
    muse::io::path_t doricoPath() const override;
    void setDoricoPath(const muse::io::path_t& path) override;

    muse::io::path_t detectSibelius() const override;
    muse::io::path_t detectFinale() const override;
    muse::io::path_t detectMuseScore() const override;
    muse::io::path_t detectDorico() const override;

    bool notationAutoDetectDone(const std::string& appId) const override;
    void setNotationAutoDetectDone(const std::string& appId, bool done) override;

private:
    //! C# Recognizer.Which(): scan each PATH directory for <name>, <name>.exe, <name>.bat, <name>.cmd. Empty if none.
    muse::io::path_t which(const QString& name) const;

    //! Resolve the shared instrument-name-prefs.json path (same app-data file ImportConfirmModel writes), via the injected
    //! global config. Empty when IGlobalConfiguration is unresolvable (then clearInstrumentNamePrefs() is a safe no-op).
    QString instrumentNamePrefsPath() const;

    //! The global app configuration, consulted only to resolve the app-data folder the instrument-name prefs file lives in.
    muse::GlobalInject<muse::IGlobalConfiguration> globalConfiguration;
};
}
