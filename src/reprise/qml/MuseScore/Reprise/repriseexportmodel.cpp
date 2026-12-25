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

#include "repriseexportmodel.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

#include "global/io/file.h"
#include "global/io/iodevice.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"

#include "log.h"

using namespace mu::reprise;
using namespace muse;

//! The uncompressed-MusicXML writer suffix, used for every "Send to" target (uniform MusicXML).
static const std::string SEND_TO_SUFFIX("musicxml");

RepriseExportModel::RepriseExportModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: nothing that resolves the IoC context may run here. iocCtxForQmlObject(this) is lazy (it reads qmlContext(this),
    //! attached only AFTER this ctor returns); touching projectSession() now trips the "QQmlContext is not
    //! set" assert. All context-dependent work is deferred to load() / the Q_INVOKABLE handlers. Mirrors ImportConfirmModel.
}

void RepriseExportModel::load()
{
    //! The score's current state and the four app paths can change while the page is parked, so a fresh pass is run every
    //! time the page is shown; the single NOTIFY re-evaluates hasScore + all four *Available bindings.
    emit availabilityChanged();

    return;
}

bool RepriseExportModel::hasScore() const
{
    return projectSession() && projectSession()->masterNotation() && projectSession()->masterNotation()->notation();
}

muse::io::path_t RepriseExportModel::appPath(const QString& appId) const
{
    if (!repriseConfiguration())
    {
        return muse::io::path_t();
    }

    if (appId == QStringLiteral("sibelius"))
    {
        return repriseConfiguration()->sibeliusPath();
    }
    if (appId == QStringLiteral("finale"))
    {
        return repriseConfiguration()->finalePath();
    }
    if (appId == QStringLiteral("musescore"))
    {
        return repriseConfiguration()->musescorePath();
    }
    if (appId == QStringLiteral("dorico"))
    {
        return repriseConfiguration()->doricoPath();
    }

    return muse::io::path_t();
}

bool RepriseExportModel::appAvailable(const muse::io::path_t& path) const
{
    const QString qpath = path.toQString();
    if (qpath.isEmpty())
    {
        return false;
    }

    //! On Windows the stored path is the program .exe; on macOS it is the .app bundle (a directory). QFileInfo::exists() is
    //! true for both, which is exactly the gray-out gate the feature wants (non-empty AND present on disk).
    return QFileInfo::exists(qpath);
}

bool RepriseExportModel::sibeliusAvailable() const
{
    return appAvailable(appPath(QStringLiteral("sibelius")));
}

bool RepriseExportModel::finaleAvailable() const
{
    return appAvailable(appPath(QStringLiteral("finale")));
}

bool RepriseExportModel::musescoreAvailable() const
{
    return appAvailable(appPath(QStringLiteral("musescore")));
}

bool RepriseExportModel::doricoAvailable() const
{
    return appAvailable(appPath(QStringLiteral("dorico")));
}

QString RepriseExportModel::safeScoreBaseName() const
{
    QString name;
    if (projectSession() && projectSession()->masterNotation() && projectSession()->masterNotation()->notation())
    {
        name = projectSession()->masterNotation()->notation()->name().toQString();
    }

    name = name.trimmed();
    if (name.isEmpty())
    {
        name = QStringLiteral("score");
    }

    //! Collapse anything a filesystem could choke on (path separators, reserved punctuation) to '_'. Keeps letters/digits/
    //! spaces/dashes/underscores/dots.
    static const QRegularExpression illegal(QStringLiteral("[^\\w \\-.]"), QRegularExpression::UseUnicodePropertiesOption);
    name.replace(illegal, QStringLiteral("_"));

    return name;
}

muse::io::path_t RepriseExportModel::tempDir() const
{
    if (!globalConfiguration())
    {
        return muse::io::path_t();
    }

    const QString dir = globalConfiguration()->userAppDataPath().toQString() + QStringLiteral("/reprise-send");

    //! One-time launch-lifetime sweep: the first time the dir path is resolved, hook aboutToQuit to remove the whole temp
    //! subdir on exit. Captures only the dir STRING (never this), so it is safe even after the model is destroyed with the
    //! page. Guarded by a static so repeated page visits register the hook only once per process.
    static bool s_sweepRegistered = false;
    if (!s_sweepRegistered)
    {
        s_sweepRegistered = true;
        const QString sweepDir = dir;
        QObject::connect(qApp, &QCoreApplication::aboutToQuit, qApp, [sweepDir]() {
            QDir(sweepDir).removeRecursively();
        });
    }

    QDir().mkpath(dir);

    return muse::io::path_t(dir);
}

void RepriseExportModel::sendTo(const QString& appId)
{
    if (!hasScore() || !writers())
    {
        return;
    }

    const muse::io::path_t exe = appPath(appId);
    if (!appAvailable(exe))
    {
        return;   //! button should be disabled in this state; defensive no-op
    }

    const notation::INotationPtr notation = projectSession()->masterNotation()->notation();

    //! UNIFORM MusicXML for every target: write the CURRENT in-memory score (with the user's proofing edits) to an uncompressed
    //! .musicxml in the Reprise temp dir, named after the score title and OVERWRITTEN per send.
    project::INotationWriterPtr writer = writers()->writer(SEND_TO_SUFFIX);
    if (!writer)
    {
        LOGE() << "no MusicXML writer registered; cannot send to " << appId;
        return;
    }

    const muse::io::path_t dir = tempDir();
    if (dir.empty())
    {
        LOGE() << "could not resolve the Reprise send-to temp dir";
        return;
    }

    const QString filePathQ = dir.toQString() + QStringLiteral("/") + safeScoreBaseName() + QStringLiteral(".musicxml");
    const muse::io::path_t filePath(filePathQ);

    muse::io::File file(filePath);
    if (!file.open(muse::io::IODevice::WriteOnly))
    {
        LOGE() << "could not open temp file for send-to: " << filePath;
        return;
    }

    const muse::Ret ret = writer->writeSync(notation, file);
    file.close();

    if (!ret)
    {
        LOGE() << "MusicXML export for send-to failed: " << ret.toString();
        return;
    }

    const QString exeQ = exe.toQString();
    const QString fileQ = filePathQ;

#if defined(Q_OS_MACOS)
    //! TODO(macOS, UNVERIFIED -- no Mac to test on): the stored path is an .app bundle, so it is launched via `open -a <bundle>
    //! <file>` rather than executed directly. Kept as an explicit branch so the Windows path below stays the verified one.
    QProcess::startDetached(QStringLiteral("open"), { QStringLiteral("-a"), exeQ, fileQ });
#else
    //! Windows (the verified target): every one of the four apps opens a score given as a file-path argument.
    QProcess::startDetached(exeQ, { fileQ });
#endif

    return;
}
