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

#include "audiverisinfoservice.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringList>

#include "global/io/path.h"
#include "global/types/bytearray.h"
#include "global/serialization/zipreader.h"
#include "global/log.h"

using namespace muse;
using namespace mu::reprise;

std::string AudiverisInfoService::audiverisVersion() const
{
    return m_audiverisVersion.toStdString();
}

std::string AudiverisInfoService::tesseractVersion() const
{
    return m_tesseractVersion.toStdString();
}

bool AudiverisInfoService::probed() const
{
    return m_probed;
}

muse::async::Notification AudiverisInfoService::versionChanged() const
{
    return m_versionChanged;
}

muse::io::path_t AudiverisInfoService::findAudiveris() const
{
    //! A configured path wins when it still exists; otherwise the C#-matched detection search order -- identical to
    //! AudiverisRunner::findAudiveris() so the About line reports the very engine the import flow would run.
    const io::path_t configured = repriseConfiguration()->audiverisPath();
    if (!configured.empty() && QFileInfo::exists(configured.toQString()))
    {
        return configured;
    }

    return repriseConfiguration()->detectAudiveris();
}

QString AudiverisInfoService::findJarDir(const muse::io::path_t& launcher)
{
    if (launcher.empty())
    {
        return QString();
    }

    const QDir launcherDir = QFileInfo(launcher.toQString()).absoluteDir();

    //! The jars live in app/ (jpackage layout: <root>/Audiveris.exe + <root>/app) or lib/ (gradle distribution:
    //! <root>/bin/Audiveris.bat + <root>/lib). Probe both relative to the detected launcher -- from its own dir and
    //! one level up -- plus beside the launcher; the first dir that actually holds audiveris.jar wins.
    static const char* const REL_DIRS[] = { "app", "lib", "../app", "../lib", "." };
    for (const char* const rel : REL_DIRS)
    {
        const QString dir = QDir::cleanPath(launcherDir.absoluteFilePath(QString::fromLatin1(rel)));
        if (QFileInfo::exists(dir + "/audiveris.jar"))
        {
            return dir;
        }
    }

    return QString();
}

QString AudiverisInfoService::readAudiverisVersion(const QString& audiverisJarPath)
{
    //! audiveris.jar is an ordinary zip; read its manifest without unpacking. Implementation-Version is the engine's
    //! own build version ("5.11.0"); Specification-Version is the identical fallback if the former is ever absent.
    const muse::io::path_t jarPath(audiverisJarPath);
    muse::ZipReader zip(jarPath);
    if (!zip.exists() || zip.hasError())
    {
        return QString();
    }

    const muse::ByteArray manifest = zip.fileData("META-INF/MANIFEST.MF");
    if (manifest.size() == 0)
    {
        return QString();
    }

    const QString text = QString::fromUtf8(manifest.toQByteArrayNoCopy());

    static const QRegularExpression implRe("Implementation-Version:\\s*([0-9][0-9A-Za-z._-]*)",
                                           QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch implMatch = implRe.match(text);
    if (implMatch.hasMatch())
    {
        return implMatch.captured(1).trimmed();
    }

    static const QRegularExpression specRe("Specification-Version:\\s*([0-9][0-9A-Za-z._-]*)",
                                           QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch specMatch = specRe.match(text);
    if (specMatch.hasMatch())
    {
        return specMatch.captured(1).trimmed();
    }

    return QString();
}

QString AudiverisInfoService::readTesseractVersion(const QString& jarDir)
{
    //! Audiveris bundles Tesseract as a JavaCPP preset jar named "tesseract-<engineVer>-<presetVer>-...jar"
    //! (e.g. "tesseract-5.5.2-1.5.13-windows-x86_64.jar"); the first X.Y.Z group is the Tesseract OCR engine version.
    const QStringList jars = QDir(jarDir).entryList(QStringList() << "tesseract-*.jar", QDir::Files);

    static const QRegularExpression re("^tesseract-([0-9]+\\.[0-9]+\\.[0-9]+)-");
    for (const QString& name : jars)
    {
        const QRegularExpressionMatch m = re.match(name);
        if (m.hasMatch())
        {
            return m.captured(1);
        }
    }

    return QString();
}

void AudiverisInfoService::requestVersionProbe()
{
    //! Re-read the engine versions from the CURRENTLY configured/detected Audiveris install (each read is a cheap local
    //! jar/manifest + directory scan). The result is cached PER RESOLVED LAUNCHER PATH: a repeat call for the same path
    //! returns the cached numbers, but when the Audiveris-executable preference changes (Preferences > Reprise OK, the MCP
    //! set-prefs, or a Preferences self-heal re-detect) findAudiveris() resolves to a DIFFERENT launcher than the one last
    //! probed, so the versions are re-read -- Help > About and the feedback version stamp then report the new install's
    //! versions on their next read, with no restart. An unsuccessful probe leaves the version empty and is retried every
    //! call, so a user who installs/fixes Audiveris mid-session still gets the real numbers on the next read.
    const muse::io::path_t launcher = findAudiveris();
    const QString launcherPath = launcher.toQString();

    if (!m_audiverisVersion.isEmpty() && launcherPath == m_probedFromPath)
    {
        return;
    }

    //! (Re)probe this launcher: forget any previous result first, so a path that no longer resolves settles as
    //! "not detected" rather than keeping the prior install's stale numbers.
    m_probedFromPath = launcherPath;
    m_audiverisVersion.clear();
    m_tesseractVersion.clear();

    const QString jarDir = findJarDir(launcher);
    if (jarDir.isEmpty())
    {
        //! Audiveris not installed / not located -> settle as "not detected" (probed, empty versions).
        m_probed = true;
        LOGI() << "Reprise: Audiveris not located; About reports its engine versions as not detected.";
        m_versionChanged.notify();
        return;
    }

    m_audiverisVersion = readAudiverisVersion(jarDir + "/audiveris.jar");
    m_tesseractVersion = readTesseractVersion(jarDir);
    m_probed = true;

    LOGI() << "Reprise: Audiveris version '" << m_audiverisVersion << "', Tesseract version '" << m_tesseractVersion
           << "' (About Components block).";

    m_versionChanged.notify();

    return;
}
