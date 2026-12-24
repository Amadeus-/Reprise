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

#include <qqmlintegration.h>

#include <QObject>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "interactive/iinteractive.h"
#include "ui/iuiconfiguration.h"

#include "reprise/internal/irepriseconfiguration.h"
#include "reprise/internal/ilanguagepackservice.h"

namespace mu::preferences {
//! View-model behind the Reprise Preferences page. Reads/writes the single Reprise configuration (the Audiveris
//! executable path, the scan resolution, and the default OCR language) and
//! drives the OCR language-pack manager through the shared ILanguagePackService (install / update / remove packs,
//! list installed + available). The Audiveris Detect button calls the ported detection and returns the found path.
class ReprisePreferencesModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT
    QML_ELEMENT;

    Q_PROPERTY(QString audiverisPath READ audiverisPath WRITE setAudiverisPath NOTIFY audiverisPathChanged)
    //! 0.22.26 NOTATION SOFTWARE: the four optional apps' paths (Windows .exe / macOS .app bundle).
    Q_PROPERTY(QString sibeliusPath READ sibeliusPath WRITE setSibeliusPath NOTIFY sibeliusPathChanged)
    Q_PROPERTY(QString finalePath READ finalePath WRITE setFinalePath NOTIFY finalePathChanged)
    Q_PROPERTY(QString musescorePath READ musescorePath WRITE setMusescorePath NOTIFY musescorePathChanged)
    Q_PROPERTY(QString doricoPath READ doricoPath WRITE setDoricoPath NOTIFY doricoPathChanged)
    Q_PROPERTY(int scanResolution READ scanResolution WRITE setScanResolution NOTIFY scanResolutionChanged)
    Q_PROPERTY(QString ocrLanguage READ ocrLanguage WRITE setOcrLanguage NOTIFY ocrLanguageChanged)

    //! 0.22.8 IMPORT-ONLY LYRICS FONT: the family + size Reprise applies to an imported scan's lyrics (see IRepriseConfiguration).
    Q_PROPERTY(QString lyricsFontFace READ lyricsFontFace WRITE setLyricsFontFace NOTIFY lyricsFontFaceChanged)
    Q_PROPERTY(double lyricsFontSize READ lyricsFontSize WRITE setLyricsFontSize NOTIFY lyricsFontSizeChanged)

    muse::GlobalInject<mu::reprise::IRepriseConfiguration> repriseConfiguration;
    muse::GlobalInject<mu::reprise::ILanguagePackService> languagePackService;
    muse::GlobalInject<muse::ui::IUiConfiguration> uiConfiguration;
    muse::ContextInject<muse::IInteractive> interactive = { this };

public:
    explicit ReprisePreferencesModel(QObject* parent = nullptr);

    Q_INVOKABLE void load();

    //! Run the ported detection and return the found Audiveris path (empty if nothing was found), for the Detect
    //! button to prefill the field + flash a status.
    Q_INVOKABLE QString detectAudiveris() const;

    //! True when the stored Audiveris path is a real Audiveris launcher; the page re-detects on open when this is false (self-heal).
    Q_INVOKABLE bool isAudiverisPathValid() const;

    //! Notation Software detectors: the found path, or "" when the app is not installed.
    Q_INVOKABLE QString detectSibelius() const;
    Q_INVOKABLE QString detectFinale() const;
    Q_INVOKABLE QString detectMuseScore() const;
    Q_INVOKABLE QString detectDorico() const;

    //! AUTO-DETECT-ONCE: for each optional app whose first-run flag is still false, run its detector, store the path if found, and set the
    //! flag. Idempotent -- after the first pass a path the user clears stays cleared. Returns the app ids newly detected, as a JSON
    //! object {appId: path} so the page can flash a status for each.
    Q_INVOKABLE QString firstRunDetectNotationApps();

    //! Directory of a file path, used as the FilePicker start folder (mirrors ImportPreferencesModel::fileDirectory).
    Q_INVOKABLE QString fileDirectory(const QString& filePath) const;

    //! Language-pack manager, all delegating to the shared ILanguagePackService (the same code the MCP helpers call).
    //! installedPacksJson / availablePacksJson return JSON arrays of {code, name} the QML builds its lists from.
    Q_INVOKABLE QString installedPacksJson() const;
    Q_INVOKABLE QString availablePacksJson() const;

    //! Download + install (or update) a pack by code. Returns "" on success, else a user-facing error message. The
    //! QML shows a busy state around the (blocking) call and refreshes the lists afterward.
    Q_INVOKABLE QString addOrUpdateLanguage(const QString& code);

    //! Remove an installed pack by code. Returns "" on success, else a user-facing error message (e.g. the baseline
    //! English pack or the current default language cannot be removed).
    Q_INVOKABLE QString removeLanguage(const QString& code);

    //! The curated font-family list the lyrics-font combo builds its model from (muse's possibleFontFamilies()).
    Q_INVOKABLE QStringList allFonts() const;

    //! Control 1: ask (destructive confirm, Cancel default) then clear the remembered instrument-name store. The actual
    //! delete runs through configuration()->clearInstrumentNamePrefs() only if the user confirms. A no-op on Cancel.
    Q_INVOKABLE void requestClearInstrumentNames();

    QString audiverisPath() const;
    QString sibeliusPath() const;
    QString finalePath() const;
    QString musescorePath() const;
    QString doricoPath() const;
    int scanResolution() const;
    QString ocrLanguage() const;
    QString lyricsFontFace() const;
    double lyricsFontSize() const;

public slots:
    void setAudiverisPath(QString path);
    void setSibeliusPath(QString path);
    void setFinalePath(QString path);
    void setMusescorePath(QString path);
    void setDoricoPath(QString path);
    void setScanResolution(int dpi);
    void setOcrLanguage(QString code);
    void setLyricsFontFace(QString face);
    void setLyricsFontSize(double pt);

signals:
    void audiverisPathChanged(QString audiverisPath);
    void sibeliusPathChanged(QString sibeliusPath);
    void finalePathChanged(QString finalePath);
    void musescorePathChanged(QString musescorePath);
    void doricoPathChanged(QString doricoPath);
    void scanResolutionChanged(int scanResolution);
    void ocrLanguageChanged(QString ocrLanguage);
    void lyricsFontFaceChanged(QString lyricsFontFace);
    void lyricsFontSizeChanged(double lyricsFontSize);
};
}
