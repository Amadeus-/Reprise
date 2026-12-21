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

#include "instrumentnameprefs.h"

#include <cstdint>

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include "global/log.h"

using namespace mu::reprise;

//! The on-disk schema version. Bumped only if the shape changes incompatibly; loadAll tolerates any value (an unknown version
//! is read best-effort, never discarded, so a forward-written file is not silently wiped).
static constexpr int32_t PREFS_SCHEMA_VERSION = 1;

InstrumentNamePrefs::InstrumentNamePrefs(const QString& filePath)
    : m_filePath(filePath)
{
}

QHash<QString, InstrumentNamePref> InstrumentNamePrefs::loadAll() const
{
    QHash<QString, InstrumentNamePref> out;

    QFile f(m_filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
    {
        return out;   //! no store yet (first run) -- an empty map, not an error
    }

    const QByteArray bytes = f.readAll();
    f.close();

    //! Qt's QJsonDocument/QJsonValue default safely on a missing/wrong-typed key (toObject()->{}, toString()->""), so a
    //! malformed or foreign-shaped file simply yields an empty map rather than crashing -- the same hardened-read idiom the
    //! feedback queue uses. A non-object root (an array, a scalar, garbage) is rejected outright.
    const QJsonDocument doc = QJsonDocument::fromJson(bytes);
    if (!doc.isObject())
    {
        LOGW() << "Reprise instrument-name prefs: " << m_filePath << " is not a JSON object; treating as empty.";
        return out;
    }

    const QJsonObject root = doc.object();
    const QJsonValue prefsVal = root.value("prefs");
    if (!prefsVal.isObject())
    {
        return out;   //! no (or wrong-typed) prefs block -- an empty store
    }

    const QJsonObject prefs = prefsVal.toObject();
    for (auto it = prefs.constBegin(); it != prefs.constEnd(); ++it)
    {
        const QString templateId = it.key().trimmed();
        if (templateId.isEmpty() || !it.value().isObject())
        {
            continue;
        }

        const QJsonObject po = it.value().toObject();
        InstrumentNamePref pref;
        pref.longName = po.value("long").toString();
        pref.shortStem = po.value("shortStem").toString();
        pref.valid = true;
        out.insert(templateId, pref);
    }

    return out;
}

bool InstrumentNamePrefs::storeAll(const QHash<QString, InstrumentNamePref>& prefs) const
{
    //! Ensure the parent directory exists (<userAppDataPath> normally does, but a fresh profile may not have touched it yet).
    const QFileInfo fi(m_filePath);
    QDir().mkpath(fi.absolutePath());

    QJsonObject prefsObj;
    for (auto it = prefs.constBegin(); it != prefs.constEnd(); ++it)
    {
        QJsonObject po;
        po["long"] = it.value().longName;
        po["shortStem"] = it.value().shortStem;
        prefsObj.insert(it.key(), po);
    }

    QJsonObject root;
    root["version"] = PREFS_SCHEMA_VERSION;
    root["prefs"] = prefsObj;

    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);

    QFile f(m_filePath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        LOGE() << "Reprise instrument-name prefs: could not write " << m_filePath;
        return false;
    }

    const int64_t written = f.write(bytes);
    f.close();

    return written == static_cast<int64_t>(bytes.size());
}

InstrumentNamePref InstrumentNamePrefs::get(const QString& templateId) const
{
    const QString key = templateId.trimmed();
    if (key.isEmpty())
    {
        return InstrumentNamePref();
    }

    const QHash<QString, InstrumentNamePref> all = loadAll();
    const auto it = all.constFind(key);
    if (it == all.constEnd())
    {
        return InstrumentNamePref();
    }

    return it.value();
}

bool InstrumentNamePrefs::upsert(const QString& templateId, const QString& longName, const QString& shortStem)
{
    const QString key = templateId.trimmed();
    if (key.isEmpty())
    {
        return false;
    }

    //! Last-write-wins: load the current store, overwrite this template's entry, write it all back. This is the deliberate
    //! self-correction path -- a later edit+Save for the same instrument supersedes an earlier remembered preference.
    QHash<QString, InstrumentNamePref> all = loadAll();

    InstrumentNamePref pref;
    pref.longName = longName;
    pref.shortStem = shortStem;
    pref.valid = true;
    all.insert(key, pref);

    const bool ok = storeAll(all);
    if (ok)
    {
        LOGI() << "Reprise instrument-name prefs: remembered '" << key << "' -> long='" << longName
               << "' shortStem='" << shortStem << "'";
    }

    return ok;
}

bool InstrumentNamePrefs::clear()
{
    QFile f(m_filePath);
    if (!f.exists())
    {
        return true;   //! already clear
    }

    const bool ok = f.remove();
    if (ok)
    {
        LOGI() << "Reprise instrument-name prefs: cleared all remembered instrument names (" << m_filePath << ").";
    }
    else
    {
        LOGW() << "Reprise instrument-name prefs: could not remove " << m_filePath;
    }

    return ok;
}
