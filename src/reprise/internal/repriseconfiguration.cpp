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

#include "repriseconfiguration.h"

#include <limits>

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include "settings.h"
#include "global/types/val.h"

#include "instrumentnameprefs.h"

using namespace mu;
using namespace mu::reprise;
using namespace muse;

//! Reprise-private settings group, kept out of the "project"/"import" modules so upstream merges stay clean.
static const std::string module_name("reprise");

//! Migrated from the earlier ImportPdfController/ImportProgressModel literals (same key strings -> values carry over).
static const Settings::Key LAST_IMPORT_PDF_DIR(module_name, "application/paths/lastImportPdfDir");
static const Settings::Key SCAN_RESOLUTION(module_name, "import/scanResolution");

//! Audiveris program path (C# parity: points at the program's .exe; empty = auto-detect).
static const Settings::Key AUDIVERIS_PATH(module_name, "omr/audiverisPath");

//! 0.22.6 CONFIRM-DIALOG POSITION MEMORY: the last on-screen top-left of the "Confirm import details" window (two ints). The
//! sentinel below marks "never moved yet" -> hasConfirmDialogPosition() returns false and the dialog centres as before.
static const Settings::Key CONFIRM_DIALOG_X(module_name, "ui/confirmDialog/x");
static const Settings::Key CONFIRM_DIALOG_Y(module_name, "ui/confirmDialog/y");
static constexpr int CONFIRM_DIALOG_POS_UNSET = std::numeric_limits<int>::min();

//! Global default OCR text language (Tesseract code) the intake dialog's language dropdown opens on.
static const Settings::Key OCR_LANGUAGE(module_name, "omr/ocrLanguage");

//! 0.22.8 IMPORT-ONLY LYRICS FONT: the family + size applied to the lyrics style (all verses) of a freshly imported scan.
static const Settings::Key IMPORT_LYRICS_FONT_FACE(module_name, "import/lyricsFontFace");
static const Settings::Key IMPORT_LYRICS_FONT_SIZE(module_name, "import/lyricsFontSize");

//! 0.22.22 FRAMELESS IMPORT-OPTIONS SWITCH: true (default) -> the branded frameless card, false -> the native OS-framed
//! dialog. Read at the options-URI registration (reprisemodule.cpp), so a change takes effect on the next launch.
static const Settings::Key IMPORT_PDF_OPTIONS_FRAMELESS(module_name, "ui/importPdfOptionsFrameless");

//! Default scan resolution (dpi). The useful range for notation really starts ~300.
static constexpr int DEFAULT_SCAN_RESOLUTION = 300;

//! The bundled baseline OCR language pack: English always ships beside the executable.
static const std::string DEFAULT_OCR_LANGUAGE("eng");

//! Baseline lyrics font, kept in lockstep with muse's lyricsOdd/EvenFont* style defaults (styledef.cpp: Edwin / 10pt). At
//! these values the import restyle is a no-op, so the default preference leaves muse's imported-lyrics behaviour unchanged.
static const std::string DEFAULT_IMPORT_LYRICS_FONT_FACE("Edwin");
static constexpr double DEFAULT_IMPORT_LYRICS_FONT_SIZE = 10.0;

//! Ship the new frameless Import-Scan options card by default; the native dialog stays one pref-flip + relaunch away.
static constexpr bool DEFAULT_IMPORT_PDF_OPTIONS_FRAMELESS = true;

void RepriseConfiguration::init()
{
    settings()->setDefaultValue(SCAN_RESOLUTION, Val(DEFAULT_SCAN_RESOLUTION));
    settings()->setDefaultValue(AUDIVERIS_PATH, Val(std::string()));
    settings()->setDefaultValue(OCR_LANGUAGE, Val(DEFAULT_OCR_LANGUAGE));
    settings()->setDefaultValue(LAST_IMPORT_PDF_DIR, Val(std::string()));
    settings()->setDefaultValue(CONFIRM_DIALOG_X, Val(CONFIRM_DIALOG_POS_UNSET));
    settings()->setDefaultValue(CONFIRM_DIALOG_Y, Val(CONFIRM_DIALOG_POS_UNSET));
    settings()->setDefaultValue(IMPORT_LYRICS_FONT_FACE, Val(DEFAULT_IMPORT_LYRICS_FONT_FACE));
    settings()->setDefaultValue(IMPORT_LYRICS_FONT_SIZE, Val(DEFAULT_IMPORT_LYRICS_FONT_SIZE));
    settings()->setDefaultValue(IMPORT_PDF_OPTIONS_FRAMELESS, Val(DEFAULT_IMPORT_PDF_OPTIONS_FRAMELESS));
}

muse::io::path_t RepriseConfiguration::audiverisPath() const
{
    return settings()->value(AUDIVERIS_PATH).toPath();
}

void RepriseConfiguration::setAudiverisPath(const muse::io::path_t& path)
{
    settings()->setSharedValue(AUDIVERIS_PATH, Val(path.toStdString()));
}

int RepriseConfiguration::scanResolution() const
{
    return settings()->value(SCAN_RESOLUTION).toInt();
}

void RepriseConfiguration::setScanResolution(int dpi)
{
    settings()->setSharedValue(SCAN_RESOLUTION, Val(dpi));
}

std::string RepriseConfiguration::ocrLanguage() const
{
    const std::string code = settings()->value(OCR_LANGUAGE).toString();
    return code.empty() ? DEFAULT_OCR_LANGUAGE : code;
}

void RepriseConfiguration::setOcrLanguage(const std::string& code)
{
    settings()->setSharedValue(OCR_LANGUAGE, Val(code.empty() ? DEFAULT_OCR_LANGUAGE : code));
}

muse::io::path_t RepriseConfiguration::lastImportPdfDir() const
{
    return settings()->value(LAST_IMPORT_PDF_DIR).toPath();
}

void RepriseConfiguration::setLastImportPdfDir(const muse::io::path_t& dir)
{
    settings()->setSharedValue(LAST_IMPORT_PDF_DIR, Val(dir.toStdString()));
}

bool RepriseConfiguration::hasConfirmDialogPosition() const
{
    return settings()->value(CONFIRM_DIALOG_X).toInt() != CONFIRM_DIALOG_POS_UNSET
           && settings()->value(CONFIRM_DIALOG_Y).toInt() != CONFIRM_DIALOG_POS_UNSET;
}

int RepriseConfiguration::confirmDialogX() const
{
    return settings()->value(CONFIRM_DIALOG_X).toInt();
}

int RepriseConfiguration::confirmDialogY() const
{
    return settings()->value(CONFIRM_DIALOG_Y).toInt();
}

void RepriseConfiguration::setConfirmDialogPosition(int x, int y)
{
    settings()->setSharedValue(CONFIRM_DIALOG_X, Val(x));
    settings()->setSharedValue(CONFIRM_DIALOG_Y, Val(y));
}

QString RepriseConfiguration::instrumentNamePrefsPath() const
{
    if (!globalConfiguration())
    {
        return QString();
    }

    //! The SAME app-data file ImportConfirmModel reads/writes (one flat JSON file beside the feedback offline queue).
    return globalConfiguration()->userAppDataPath().toQString() + "/instrument-name-prefs.json";
}

void RepriseConfiguration::clearInstrumentNamePrefs()
{
    const QString prefsPath = instrumentNamePrefsPath();
    if (prefsPath.isEmpty())
    {
        return;   //! no resolvable path -> nothing stored to clear
    }

    //! InstrumentNamePrefs::clear() is a safe no-op when the file does not exist, so this is always safe to call.
    InstrumentNamePrefs(prefsPath).clear();

    return;
}

std::string RepriseConfiguration::importLyricsFontFace() const
{
    const std::string face = settings()->value(IMPORT_LYRICS_FONT_FACE).toString();
    return face.empty() ? DEFAULT_IMPORT_LYRICS_FONT_FACE : face;
}

void RepriseConfiguration::setImportLyricsFontFace(const std::string& face)
{
    settings()->setSharedValue(IMPORT_LYRICS_FONT_FACE, Val(face.empty() ? DEFAULT_IMPORT_LYRICS_FONT_FACE : face));
}

double RepriseConfiguration::importLyricsFontSize() const
{
    const double pt = settings()->value(IMPORT_LYRICS_FONT_SIZE).toDouble();
    return pt > 0.0 ? pt : DEFAULT_IMPORT_LYRICS_FONT_SIZE;
}

void RepriseConfiguration::setImportLyricsFontSize(double pt)
{
    settings()->setSharedValue(IMPORT_LYRICS_FONT_SIZE, Val(pt > 0.0 ? pt : DEFAULT_IMPORT_LYRICS_FONT_SIZE));
}

bool RepriseConfiguration::hasCustomImportLyricsFont() const
{
    //! The import restyle's single gate: true only when the configured family/size differs from the muse baseline, so an
    //! untouched (default) preference never restyles an imported score's lyrics.
    return importLyricsFontFace() != DEFAULT_IMPORT_LYRICS_FONT_FACE
           || importLyricsFontSize() != DEFAULT_IMPORT_LYRICS_FONT_SIZE;
}

bool RepriseConfiguration::importPdfOptionsFrameless() const
{
    //! Read at the options-URI registration in resolveImports(), which runs BEFORE init() seeds the default -- so a never-set
    //! key reads back null here. Fall back to the frameless default in that case; a user-set value (persisted by the MCP
    //! set-prefs / the setter below) wins. Once init() has seeded the default this simply returns the stored/default bool.
    const Val value = settings()->value(IMPORT_PDF_OPTIONS_FRAMELESS);
    if (value.isNull())
    {
        return DEFAULT_IMPORT_PDF_OPTIONS_FRAMELESS;
    }

    return value.toBool();
}

void RepriseConfiguration::setImportPdfOptionsFrameless(bool frameless)
{
    settings()->setSharedValue(IMPORT_PDF_OPTIONS_FRAMELESS, Val(frameless));
}

muse::io::path_t RepriseConfiguration::which(const QString& name) const
{
    //! C# Recognizer.Which(): walk the PATH, trying the bare name and the Windows executable/script suffixes.
    const QString pathEnv = qEnvironmentVariable("PATH");
    if (pathEnv.isEmpty())
    {
        return muse::io::path_t();
    }

    const QStringList dirs = pathEnv.split(QDir::listSeparator(), Qt::SkipEmptyParts);
    for (const QString& dir : dirs)
    {
        const QStringList candidates = { name, name + ".exe", name + ".bat", name + ".cmd" };
        for (const QString& candidate : candidates)
        {
            const QFileInfo info(QDir(dir).absoluteFilePath(candidate));
            if (info.exists() && info.isFile())
            {
                return muse::io::path_t(QDir::cleanPath(info.absoluteFilePath()));
            }
        }
    }

    return muse::io::path_t();
}

muse::io::path_t RepriseConfiguration::detectAudiveris() const
{
    //! C# Recognizer.DetectOmr(): PATH first (names audiveris, Audiveris, oemer -- kept verbatim for search-order
    //! parity even though Reprise only runs Audiveris), then the standard install folders.
    static const char* const PATH_NAMES[] = { "audiveris", "Audiveris", "oemer" };
    for (const char* const name : PATH_NAMES)
    {
        const muse::io::path_t found = which(QString::fromLatin1(name));
        if (!found.empty())
        {
            return found;
        }
    }

    //! Env bases x relative install layouts, in the C# order.
    static const char* const BASE_VARS[] = { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432", "LOCALAPPDATA" };
    static const char* const REL_PATHS[] = {
        "Audiveris/bin/Audiveris.bat",
        "Audiveris/Audiveris.exe",
        "Audiveris/bin/Audiveris.exe",
        "Programs/Audiveris/bin/Audiveris.bat"
    };

    for (const char* const var : BASE_VARS)
    {
        const QString base = qEnvironmentVariable(var);
        if (base.isEmpty())
        {
            continue;
        }

        for (const char* const rel : REL_PATHS)
        {
            const QFileInfo info(QDir(base).absoluteFilePath(QString::fromLatin1(rel)));
            if (info.exists())
            {
                return muse::io::path_t(QDir::cleanPath(info.absoluteFilePath()));
            }
        }
    }

    return muse::io::path_t();
}
