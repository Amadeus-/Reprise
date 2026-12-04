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

#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>
#include <QTimer>

#include "global/log.h"

using namespace muse;
using namespace mu::reprise;

//! Max wait for `<audiveris> -version` before giving up and reporting the version as unavailable. Audiveris's jpackage
//! launcher spins up a JVM, so allow a few seconds; the UI never blocks on this (the About line shows "checking..." meanwhile).
static constexpr int32_t kProbeTimeoutMs = 5000;

AudiverisInfoService::AudiverisInfoService(QObject* parent)
    : QObject(parent)
{
}

AudiverisInfoService::~AudiverisInfoService()
{
    if (m_process)
    {
        m_process->disconnect(this);
        m_process->kill();
        m_process->deleteLater();
        m_process = nullptr;
    }
}

std::string AudiverisInfoService::cachedVersion() const
{
    return m_version.toStdString();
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

QString AudiverisInfoService::parseVersion(const QString& output)
{
    //! Audiveris's `-version` banner prints a line like "- Version:      5.11.0". Match "Version:" then the first
    //! version-like token after it, case-insensitively. Lenient on the leading dash/spacing; empty (-> "unavailable")
    //! rather than a wrong guess if the banner is ever reformatted.
    static const QRegularExpression re("Version:\\s*([0-9][0-9A-Za-z._-]*)",
                                       QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(output);
    if (m.hasMatch())
    {
        return m.captured(1).trimmed();
    }

    return QString();
}

void AudiverisInfoService::requestVersionProbe()
{
    //! Idempotent: already have the version, or a probe is already in flight -> nothing to do (safe to call on every
    //! About-dialog open).
    if (!m_version.isEmpty() || m_probing)
    {
        return;
    }

    const io::path_t exe = findAudiveris();
    if (exe.empty())
    {
        //! Audiveris not installed / not located -> settle as "unavailable" right away (probed, empty version).
        LOGI() << "Reprise: Audiveris not found; About reports its version as unavailable.";
        finishProbe(QString());
        return;
    }

    m_probing = true;

    m_process = new QProcess(this);
    m_process->setProgram(exe.toQString());
    m_process->setArguments(QStringList() << "-version");
    //! Audiveris prints the banner to stdout; merge so a build that logs it on stderr still parses.
    m_process->setProcessChannelMode(QProcess::MergedChannels);

    //! Hard timeout so a wedged launcher can never leave the About line stuck on "checking". Parented to the process
    //! so it is torn down with it; a stray late fire is neutralised by finishProbe's settle-once guard.
    QTimer* timeout = new QTimer(m_process);
    timeout->setSingleShot(true);
    timeout->setInterval(kProbeTimeoutMs);
    connect(timeout, &QTimer::timeout, this, [this]()
    {
        LOGW() << "Reprise: Audiveris -version probe timed out; reporting version unavailable.";
        finishProbe(QString());
    });

    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError)
    {
        //! Launch/crash failure (e.g. the exe vanished) -> unavailable. Guarded so a following finished() is a no-op.
        LOGW() << "Reprise: Audiveris -version probe failed to run; reporting version unavailable.";
        finishProbe(QString());
    });

    connect(m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus status)
    {
        QString version;
        if (status == QProcess::NormalExit && m_process)
        {
            version = parseVersion(QString::fromUtf8(m_process->readAllStandardOutput()));
        }
        finishProbe(version);
    });

    timeout->start();
    m_process->start();

    return;
}

void AudiverisInfoService::finishProbe(const QString& version)
{
    //! Settle exactly once per probe. The timeout, errorOccurred and finished signals can race; the first to arrive
    //! records the outcome and tears the process down, and every later call short-circuits here.
    if (m_probed && !m_probing)
    {
        return;
    }

    m_probing = false;
    m_probed = true;

    if (!version.isEmpty())
    {
        m_version = version;
        LOGI() << "Reprise: Audiveris version " << version << " (About Components block).";
    }

    if (m_process)
    {
        m_process->disconnect(this);
        m_process->kill();
        m_process->deleteLater();
        m_process = nullptr;
    }

    m_versionChanged.notify();

    return;
}
