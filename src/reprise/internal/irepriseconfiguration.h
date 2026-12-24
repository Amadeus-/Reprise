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
#include "global/io/path.h"

namespace mu::reprise {
//! NOTE: Single Reprise-private configuration surface, exported globally so the Preferences page view-model, the
//! Import-PDF controller, the async runner, and the progress popup all read/write the SAME settings. Consolidates
//! the scattered reprise/* keys (lastImportPdfDir, scanResolution) plus the Audiveris program
//! path and the default OCR language. Also owns the Audiveris detection search-order (ported faithfully from the C#
//! Reprise Recognizer). The Tesseract OCR engine ships bundled inside Audiveris and Reprise ships + manages its
//! training data (see ILanguagePackService), so there is no standalone Tesseract path to configure any more.
class IRepriseConfiguration : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IRepriseConfiguration)

public:
    virtual ~IRepriseConfiguration() = default;

    //! Configured Audiveris executable (empty = auto-detect). A non-empty, existing value wins over detection.
    virtual muse::io::path_t audiverisPath() const = 0;
    virtual void setAudiverisPath(const muse::io::path_t& path) = 0;

    //! Scan resolution (dpi) handed to Audiveris for PDF rasterisation. Default 300.
    virtual int scanResolution() const = 0;
    virtual void setScanResolution(int dpi) = 0;

    //! Global default OCR text language (Tesseract code, e.g. "eng") the intake dialog's language dropdown opens on.
    //! Only a currently-installed language pack should be stored here. Default "eng" (the bundled baseline pack).
    virtual std::string ocrLanguage() const = 0;
    virtual void setOcrLanguage(const std::string& code) = 0;

    //! Last folder a PDF was imported from (Reprise-private, independent of File > Open). Default empty.
    virtual muse::io::path_t lastImportPdfDir() const = 0;
    virtual void setLastImportPdfDir(const muse::io::path_t& dir) = 0;

    //! 0.22.6 CONFIRM-DIALOG POSITION MEMORY. The on-screen top-left the "Confirm import details" window was last moved to,
    //! remembered GLOBALLY (across imports and sessions) so a future import reopens the dialog where the user left it. Stored as
    //! two ints under reprise/ui/confirmDialog/*. Until the user first moves the dialog nothing is stored: hasConfirmDialogPosition()
    //! is then false and the dialog centres on the main window as before. The QML applies a screen-bounds clamp on restore, so a
    //! stale value from a now-disconnected monitor can never reopen the window off-screen.
    virtual bool hasConfirmDialogPosition() const = 0;
    virtual int confirmDialogX() const = 0;
    virtual int confirmDialogY() const = 0;
    virtual void setConfirmDialogPosition(int x, int y) = 0;

    //! 0.22.8 CLEAR REMEMBERED INSTRUMENT NAMES. Delete the instrument-name-prefs.json store (the per-template remembered
    //! long/short staff names future imports auto-fill from). Resolves the same app-data path ImportConfirmModel writes it to
    //! (via the injected IGlobalConfiguration). A safe no-op when the file does not exist; only affects FUTURE-import auto-fill,
    //! never any already-open or saved score.
    virtual void clearInstrumentNamePrefs() = 0;

    //! 0.22.8 IMPORT-ONLY LYRICS FONT. The font family + size Reprise applies to the lyrics style (all verses) of a freshly
    //! imported scan, so a scan's lyrics can match a chosen look without touching the global default style or any other score.
    //! Defaults mirror muse's lyrics style (Edwin / 10pt): at the defaults the import restyle is a no-op and muse's behaviour is
    //! unchanged (hasCustomImportLyricsFont() is then false). Stored under reprise/import/lyricsFont*.
    virtual std::string importLyricsFontFace() const = 0;
    virtual void setImportLyricsFontFace(const std::string& face) = 0;
    virtual double importLyricsFontSize() const = 0;
    virtual void setImportLyricsFontSize(double pt) = 0;

    //! True only when the configured lyrics font differs from the muse baseline (Edwin / 10pt) -- the single gate the
    //! import restyle checks, so an untouched (default) preference leaves the imported score's lyrics exactly as muse produced them.
    virtual bool hasCustomImportLyricsFont() const = 0;

    //! 0.22.22 FRAMELESS IMPORT-OPTIONS SWITCH. When true (the DEFAULT) the Import-Scan options dialog is the branded
    //! frameless card (ImportPdfOptionsDialogFramed.qml, RepriseDialogSurface chrome); when false it is the original
    //! NATIVE OS-framed dialog (ImportPdfOptionsDialog.qml, kept intact beside it). Read ONCE at the options-URI
    //! registration (reprisemodule.cpp resolveImports), so changing it takes effect on the next launch -- reverting to the
    //! native dialog is just flipping this pref + relaunch, NO rebuild. Stored under reprise/ui/importPdfOptionsFrameless.
    virtual bool importPdfOptionsFrameless() const = 0;
    virtual void setImportPdfOptionsFrameless(bool frameless) = 0;

    //! Locate Audiveris by the C# Recognizer search order (PATH names audiveris/Audiveris/oemer, then the standard
    //! install folders under the common program-file bases). Empty if nothing is found.
    virtual muse::io::path_t detectAudiveris() const = 0;

    //! True when the stored Audiveris path is a real file whose name is an Audiveris launcher (Audiveris.exe / .bat / .cmd, or the
    //! bare "audiveris" launcher on macOS/Linux). Used by the Preferences page to self-heal a broken path (re-detect on open).
    virtual bool isAudiverisPathValid() const = 0;

    //! 0.22.26 NOTATION SOFTWARE. Four OPTIONAL third-party notation apps (Sibelius / Finale / MuseScore / Dorico). Windows stores the
    //! program .exe; macOS stores the .app BUNDLE path. Empty = not set. These never gate any feature; the stored path is only
    //! remembered for a later "open in ..." concern. Keys live under reprise/notation/*.
    virtual muse::io::path_t sibeliusPath() const = 0;
    virtual void setSibeliusPath(const muse::io::path_t& path) = 0;
    virtual muse::io::path_t finalePath() const = 0;
    virtual void setFinalePath(const muse::io::path_t& path) = 0;
    virtual muse::io::path_t musescorePath() const = 0;
    virtual void setMusescorePath(const muse::io::path_t& path) = 0;
    virtual muse::io::path_t doricoPath() const = 0;
    virtual void setDoricoPath(const muse::io::path_t& path) = 0;

    //! Per-app detectors. Blank when the app is not installed; the NEWEST install when several are found. Never returns this app (Reprise).
    virtual muse::io::path_t detectSibelius() const = 0;
    virtual muse::io::path_t detectFinale() const = 0;
    virtual muse::io::path_t detectMuseScore() const = 0;
    virtual muse::io::path_t detectDorico() const = 0;

    //! AUTO-DETECT-ONCE sentinel, one per optional app (appId = "sibelius" | "finale" | "musescore" | "dorico"). False until the
    //! first-run detection pass has run for that app; afterwards a path the user clears STAYS cleared (it only refills on an explicit Detect).
    virtual bool notationAutoDetectDone(const std::string& appId) const = 0;
    virtual void setNotationAutoDetectDone(const std::string& appId, bool done) = 0;
};
}
