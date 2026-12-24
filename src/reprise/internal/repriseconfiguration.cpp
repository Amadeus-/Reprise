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

#include <algorithm>
#include <vector>

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>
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

//! 0.22.26 NOTATION SOFTWARE: the four optional third-party notation apps. Windows stores the program .exe, macOS the .app bundle.
static const Settings::Key SIBELIUS_PATH(module_name, "notation/sibeliusPath");
static const Settings::Key FINALE_PATH(module_name, "notation/finalePath");
static const Settings::Key MUSESCORE_PATH(module_name, "notation/musescorePath");
static const Settings::Key DORICO_PATH(module_name, "notation/doricoPath");

//! Per-app auto-detect-once sentinel: notation/<appId>AutoDetectDone (bool, default false).
static const char* const NOTATION_APP_IDS[] = { "sibelius", "finale", "musescore", "dorico" };

static Settings::Key notationAutoDetectKey(const std::string& appId)
{
    return Settings::Key(module_name, "notation/" + appId + "AutoDetectDone");
}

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
    settings()->setDefaultValue(SIBELIUS_PATH, Val(std::string()));
    settings()->setDefaultValue(FINALE_PATH, Val(std::string()));
    settings()->setDefaultValue(MUSESCORE_PATH, Val(std::string()));
    settings()->setDefaultValue(DORICO_PATH, Val(std::string()));
    for (const char* const appId : NOTATION_APP_IDS)
    {
        settings()->setDefaultValue(notationAutoDetectKey(appId), Val(false));
    }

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

muse::io::path_t RepriseConfiguration::sibeliusPath() const
{
    return settings()->value(SIBELIUS_PATH).toPath();
}

void RepriseConfiguration::setSibeliusPath(const muse::io::path_t& path)
{
    settings()->setSharedValue(SIBELIUS_PATH, Val(path.toStdString()));
}

muse::io::path_t RepriseConfiguration::finalePath() const
{
    return settings()->value(FINALE_PATH).toPath();
}

void RepriseConfiguration::setFinalePath(const muse::io::path_t& path)
{
    settings()->setSharedValue(FINALE_PATH, Val(path.toStdString()));
}

muse::io::path_t RepriseConfiguration::musescorePath() const
{
    return settings()->value(MUSESCORE_PATH).toPath();
}

void RepriseConfiguration::setMusescorePath(const muse::io::path_t& path)
{
    settings()->setSharedValue(MUSESCORE_PATH, Val(path.toStdString()));
}

muse::io::path_t RepriseConfiguration::doricoPath() const
{
    return settings()->value(DORICO_PATH).toPath();
}

void RepriseConfiguration::setDoricoPath(const muse::io::path_t& path)
{
    settings()->setSharedValue(DORICO_PATH, Val(path.toStdString()));
}

bool RepriseConfiguration::notationAutoDetectDone(const std::string& appId) const
{
    const Val value = settings()->value(notationAutoDetectKey(appId));
    return !value.isNull() && value.toBool();
}

void RepriseConfiguration::setNotationAutoDetectDone(const std::string& appId, bool done)
{
    settings()->setSharedValue(notationAutoDetectKey(appId), Val(done));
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

bool RepriseConfiguration::isAudiverisPathValid() const
{
    const QString path = audiverisPath().toQString();
    if (path.isEmpty())
    {
        return false;
    }

    const QFileInfo info(path);
    if (!info.exists() || !info.isFile())
    {
        return false;
    }

    //! Must look like an Audiveris launcher (Audiveris.exe / .bat / .cmd, or the bare "audiveris" script). "oemer" is accepted only
    //! because detectAudiveris() keeps it in its PATH search-order for C# parity.
    const QString base = info.completeBaseName().toLower();
    const QString suffix = info.suffix().toLower();
    const bool nameOk = base.startsWith(QStringLiteral("audiveris")) || base == QStringLiteral("oemer");
    const bool suffixOk = suffix.isEmpty() || suffix == QStringLiteral("exe") || suffix == QStringLiteral("bat") || suffix == QStringLiteral("cmd");

    return nameOk && suffixOk;
}

//! ---------------------------------------------------------------------------------------------------------------------------
//! 0.22.26 NOTATION-SOFTWARE DETECTION (Sibelius / Finale / MuseScore / Dorico). Rule for every detector: BLANK if none is found,
//! the NEWEST install if several are. Windows branches are written against real installs where possible (Sibelius + MuseScore 4 are
//! verified on the dev machine); Finale + Dorico + every macOS branch are UNVERIFIED (not installed / not testable here).
//! ---------------------------------------------------------------------------------------------------------------------------
namespace {
struct Candidate
{
    QString path;
    std::vector<int> version;   //! compared lexicographically, so {10} > {3} and {5,1} > {5}
};

//! Every run of digits in the string, in order ("Finale 27" -> {27}); each run clamped to 2e9 so it fits an int.
std::vector<int> integersIn(const QString& text)
{
    std::vector<int> out;
    static const QRegularExpression digits(QStringLiteral("\\d+"));
    QRegularExpressionMatchIterator it = digits.globalMatch(text);
    while (it.hasNext())
    {
        bool ok = false;
        const qlonglong value = it.next().captured().toLongLong(&ok);
        out.push_back(ok ? int(std::min<qlonglong>(value, 2000000000LL)) : 0);
    }

    return out;
}

//! Highest-version candidate (first wins a tie, so earlier-listed sources take precedence); empty path when there are none.
muse::io::path_t newestOf(const std::vector<Candidate>& candidates)
{
    if (candidates.empty())
    {
        return muse::io::path_t();
    }

    const auto best = std::max_element(candidates.begin(), candidates.end(),
                                       [](const Candidate& a, const Candidate& b) { return a.version < b.version; });

    return muse::io::path_t(QDir::cleanPath(best->path));
}

//! True for anything that is Reprise itself (this fork keeps MuseScore-style names internally, so identity is judged by product
//! name / publisher / exe name / the running exe's own path -- never by the exe name alone).
bool isRepriseOwn(const QString& displayName, const QString& publisher, const QString& exePath)
{
    if (displayName.contains(QStringLiteral("Reprise"), Qt::CaseInsensitive) || publisher.contains(QStringLiteral("Reprise"), Qt::CaseInsensitive))
    {
        return true;
    }

    if (exePath.isEmpty())
    {
        return false;
    }

    if (QFileInfo(exePath).fileName().compare(QStringLiteral("Reprise.exe"), Qt::CaseInsensitive) == 0)
    {
        return true;
    }

    const QString self = QCoreApplication::applicationFilePath();
    return !self.isEmpty() && QDir::cleanPath(self).compare(QDir::cleanPath(exePath), Qt::CaseInsensitive) == 0;
}

//! Expand a wildcard path (segments of QDir name filters) under dir; the last segment matches files, or directories too when
//! lastIsDir (a macOS .app bundle is a directory). Results are absolute paths.
void expandGlob(const QDir& dir, const QStringList& segments, int index, bool lastIsDir, QStringList& out)
{
    const bool last = index == segments.size() - 1;
    QDir::Filters filters = QDir::NoDotAndDotDot;
    if (last)
    {
        filters |= lastIsDir ? (QDir::Files | QDir::Dirs) : QDir::Files;
    }
    else
    {
        filters |= QDir::Dirs;
    }

    const QStringList names = dir.entryList(QStringList { segments.at(index) }, filters);
    for (const QString& name : names)
    {
        if (last)
        {
            out.push_back(dir.absoluteFilePath(name));
        }
        else
        {
            expandGlob(QDir(dir.absoluteFilePath(name)), segments, index + 1, lastIsDir, out);
        }
    }

    return;
}

//! The directories an app can be installed under: Program Files bases on Windows, /Applications (+ ~/Applications) on macOS.
QStringList installBases()
{
    QStringList bases;
#if defined(Q_OS_WIN)
    for (const char* const var : { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432" })
    {
        const QString base = qEnvironmentVariable(var);
        if (!base.isEmpty())
        {
            bases.push_back(QDir::cleanPath(base));
        }
    }
#elif defined(Q_OS_MACOS)
    bases.push_back(QStringLiteral("/Applications"));
    bases.push_back(QDir::homePath() + QStringLiteral("/Applications"));
#endif
    bases.removeDuplicates();   //! ProgramW6432 == ProgramFiles on a 64-bit process

    return bases;
}

//! GENERIC GLOB HELPER: every file/bundle matching relativeGlob ("MakeMusic/Finale/*/Finale.exe") under each install base; the
//! candidate's version is every integer in the matched relative path (so "Finale 27" and "27" both rank as 27).
std::vector<Candidate> globCandidates(const QString& relativeGlob, bool lastIsDir)
{
    std::vector<Candidate> found;
    const QStringList segments = relativeGlob.split(QLatin1Char('/'), Qt::SkipEmptyParts);
    if (segments.isEmpty())
    {
        return found;
    }

    for (const QString& base : installBases())
    {
        QStringList matches;
        expandGlob(QDir(base), segments, 0, lastIsDir, matches);
        for (const QString& match : matches)
        {
            const QString relative = QDir(base).relativeFilePath(match);
            found.push_back({ QDir::cleanPath(match), integersIn(relative) });
        }
    }

    return found;
}

#if defined(Q_OS_WIN)
struct UninstallEntry
{
    QString displayName;
    QString publisher;
    QString displayVersion;
    QString installLocation;
};

//! REGISTRY-UNINSTALL-SCAN HELPER: every Uninstall entry from HKLM (native view + WOW6432Node) and HKCU.
std::vector<UninstallEntry> readUninstallEntries()
{
    static const char* const ROOTS[] = {
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
    };

    std::vector<UninstallEntry> entries;
    for (const char* const root : ROOTS)
    {
        QSettings registry(QString::fromLatin1(root), QSettings::NativeFormat);
        const QStringList groups = registry.childGroups();
        for (const QString& group : groups)
        {
            registry.beginGroup(group);
            UninstallEntry entry;
            entry.displayName = registry.value(QStringLiteral("DisplayName")).toString().trimmed();
            entry.publisher = registry.value(QStringLiteral("Publisher")).toString().trimmed();
            entry.displayVersion = registry.value(QStringLiteral("DisplayVersion")).toString().trimmed();
            entry.installLocation = registry.value(QStringLiteral("InstallLocation")).toString().trimmed();
            registry.endGroup();

            if (!entry.displayName.isEmpty())
            {
                entries.push_back(entry);
            }
        }
    }

    return entries;
}
#endif

#if defined(Q_OS_MACOS)
//! Read a key from <bundle>/Contents/Info.plist (QSettings' native format on macOS is plist). UNVERIFIED on a real Mac.
QString bundleInfoValue(const QString& bundlePath, const QString& key)
{
    const QSettings plist(bundlePath + QStringLiteral("/Contents/Info.plist"), QSettings::NativeFormat);
    return plist.value(key).toString();
}
#endif
} // namespace

muse::io::path_t RepriseConfiguration::detectSibelius() const
{
#if defined(Q_OS_WIN)
    //! Avid's installer registers an Uninstall entry named EXACTLY "Sibelius" (publisher "Avid Technology"); a decoy
    //! "Sibelius OpenType Fonts" entry (publisher "Avid") also exists, so the match must be exact, never a substring.
    //! Verified on the dev machine: C:\Program Files\Avid\Sibelius\Sibelius.exe.
    std::vector<Candidate> found;
    for (const UninstallEntry& entry : readUninstallEntries())
    {
        if (entry.displayName != QStringLiteral("Sibelius") || entry.publisher != QStringLiteral("Avid Technology") || entry.installLocation.isEmpty())
        {
            continue;
        }

        const QFileInfo exe(QDir(entry.installLocation).absoluteFilePath(QStringLiteral("Sibelius.exe")));
        if (exe.exists() && exe.isFile())
        {
            found.push_back({ exe.absoluteFilePath(), integersIn(entry.displayVersion) });
        }
    }

    //! Fallback if the registry entry is missing (portable / odd installs): the usual Program Files layout.
    if (found.empty())
    {
        found = globCandidates(QStringLiteral("Avid/Sibelius*/Sibelius.exe"), false);
    }

    return newestOf(found);
#elif defined(Q_OS_MACOS)
    //! UNVERIFIED (macOS): the .app bundle, found by presence in /Applications (+ ~/Applications).
    return newestOf(globCandidates(QStringLiteral("Sibelius*.app"), true));
#else
    return muse::io::path_t();
#endif
}

muse::io::path_t RepriseConfiguration::detectFinale() const
{
#if defined(Q_OS_WIN)
    //! UNVERIFIED (Finale is discontinued and not installed on the dev machine): MakeMusic's default layout is
    //! Program Files\MakeMusic\Finale\<version>\Finale.exe, where the version folder may be "27" or "Finale 27".
    return newestOf(globCandidates(QStringLiteral("MakeMusic/Finale/*/Finale.exe"), false));
#elif defined(Q_OS_MACOS)
    //! UNVERIFIED (macOS).
    return newestOf(globCandidates(QStringLiteral("Finale*.app"), true));
#else
    return muse::io::path_t();
#endif
}

muse::io::path_t RepriseConfiguration::detectDorico() const
{
#if defined(Q_OS_WIN)
    //! UNVERIFIED (forum-sourced layout; Dorico is not installed on the dev machine): Program Files\Steinberg\Dorico <N>\Dorico<N>.exe.
    return newestOf(globCandidates(QStringLiteral("Steinberg/Dorico*/Dorico*.exe"), false));
#elif defined(Q_OS_MACOS)
    //! UNVERIFIED (macOS).
    return newestOf(globCandidates(QStringLiteral("Dorico*.app"), true));
#else
    return muse::io::path_t();
#endif
}

muse::io::path_t RepriseConfiguration::detectMuseScore() const
{
    //! VERSION-GENERAL (MuseScore 3 / 4 / 5): collect every genuine MuseScore install, pick the highest MAJOR as an INTEGER (so 10 > 3).
    //! MS5 detection is forward-looking -- verify against the first MuseScore 5 release.
    //! Known limitation: a Microsoft-Store MuseScore install has no Program Files path and won't be found by the Uninstall-key/glob
    //! scan (backlogged).
    //! Reprise (a MuseScore fork) is NEVER a candidate: rejected by DisplayName/Publisher containing "Reprise", an exe named Reprise.exe,
    //! or a path equal to the running executable -- publisher + name drive this, not the exe name alone (a fork can keep MuseScoreN.exe).
    std::vector<Candidate> found;

#if defined(Q_OS_WIN)
    //! Verified on the dev machine: DisplayName "MuseScore Studio 4" (NOT "MuseScore 4"), Publisher "MuseScore Limited", DisplayVersion 4.7.x,
    //! exe C:\Program Files\MuseScore 4\bin\MuseScore4.exe.
    static const QRegularExpression nameRe(QStringLiteral("^MuseScore( Studio)? ?\\d+"), QRegularExpression::CaseInsensitiveOption);
    for (const UninstallEntry& entry : readUninstallEntries())
    {
        if (entry.publisher != QStringLiteral("MuseScore Limited") || !nameRe.match(entry.displayName).hasMatch() || entry.installLocation.isEmpty())
        {
            continue;
        }

        //! The major comes from DisplayVersion's first integer (more reliable than the marketing name), else from the name.
        std::vector<int> numbers = integersIn(entry.displayVersion);
        if (numbers.empty())
        {
            numbers = integersIn(entry.displayName);
        }

        if (numbers.empty())
        {
            continue;
        }

        const int major = numbers.front();
        const QFileInfo exe(QDir(entry.installLocation).absoluteFilePath(QStringLiteral("bin/MuseScore%1.exe").arg(major)));
        if (!exe.exists() || !exe.isFile() || isRepriseOwn(entry.displayName, entry.publisher, exe.absoluteFilePath()))
        {
            continue;
        }

        found.push_back({ exe.absoluteFilePath(), { major } });
    }

    //! Fallback for installs with no (or an unreadable) Uninstall entry: Program Files\MuseScore <N>\bin\MuseScore<N>.exe.
    static const QRegularExpression exeRe(QStringLiteral("^MuseScore\\d+\\.exe$"), QRegularExpression::CaseInsensitiveOption);
    for (const Candidate& globbed : globCandidates(QStringLiteral("MuseScore */bin/MuseScore*.exe"), false))
    {
        if (!exeRe.match(QFileInfo(globbed.path).fileName()).hasMatch() || isRepriseOwn(QString(), QString(), globbed.path) || globbed.version.empty())
        {
            continue;
        }

        found.push_back({ globbed.path, { globbed.version.front() } });
    }
#elif defined(Q_OS_MACOS)
    //! UNVERIFIED (macOS): "MuseScore 4.app" style bundles; the binary is Contents/MacOS/mscore and CFBundleIdentifier is
    //! org.musescore.MuseScore. The bundle (not the inner binary) is what gets stored.
    for (const Candidate& bundle : globCandidates(QStringLiteral("MuseScore*.app"), true))
    {
        const QString identifier = bundleInfoValue(bundle.path, QStringLiteral("CFBundleIdentifier"));
        if (!QFileInfo::exists(bundle.path + QStringLiteral("/Contents/MacOS/mscore")) || identifier.contains(QStringLiteral("Reprise"), Qt::CaseInsensitive)
            || QFileInfo(bundle.path).fileName().contains(QStringLiteral("Reprise"), Qt::CaseInsensitive))
        {
            continue;
        }

        std::vector<int> numbers = integersIn(bundleInfoValue(bundle.path, QStringLiteral("CFBundleShortVersionString")));
        if (numbers.empty())
        {
            numbers = bundle.version;
        }

        if (!numbers.empty())
        {
            found.push_back({ bundle.path, { numbers.front() } });
        }
    }
#endif

    return newestOf(found);
}
