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

#include <QHash>
#include <QString>

namespace mu::reprise {
//! Reprise 0.21.15 INSTRUMENT-NAME PREFERENCE-MEMORY. A tiny reprise-side JSON-backed store that remembers the user's preferred
//! staff (long) + short names PER INSTRUMENT TEMPLATE, GLOBALLY across all scores, so a future import's auto-fill can be seeded
//! from what the user chose last time for that instrument. The file lives at <userAppDataPath>/instrument-name-prefs.json with
//! the shape:
//!     { "version": 1, "prefs": { "<templateId>": { "long": "Soprano", "shortStem": "Sop." }, ... } }
//! The stored `long` and `shortStem` are NUMBER-STRIPPED (no instance numeral): the seed re-derives each part's own scan number
//! suffix at import time (so a remembered "Sop." becomes "Sop. I" / "Sop. II" per part). NO IoC: constructed with the absolute
//! file path (the caller resolves <userAppDataPath> via its IGlobalConfiguration inject), so this stays pure/testable, mirroring
//! partinstrumentguess. Robust to a missing/corrupt/foreign-shaped file (every bad read is treated as an empty store). muse\
//! untouched.

//! One remembered name preference for a template. `valid` is false when get() found no stored pref for the queried template id
//! (both strings empty) -- the caller then keeps the generic auto-guess.
struct InstrumentNamePref
{
    QString longName;    // the remembered staff (long) name, number-stripped (e.g. "Soprano", "Piano")
    QString shortStem;   // the remembered short-name STEM, number-stripped (e.g. "Sop.", "P.")
    bool valid = false;  // false == no pref stored for the queried template id
};

class InstrumentNamePrefs
{
public:
    explicit InstrumentNamePrefs(const QString& filePath);

    //! The remembered pref for `templateId`, or an invalid (empty) pref when none is stored / the file is missing or corrupt.
    InstrumentNamePref get(const QString& templateId) const;

    //! Record (last-write-wins) the user's preferred names for `templateId`. `longName` / `shortStem` should already be
    //! number-stripped by the caller. A no-op (returns false) when templateId is empty. Returns true when the file was written.
    bool upsert(const QString& templateId, const QString& longName, const QString& shortStem);

    //! Forget every remembered preference (empties / deletes the file). Returns true on success (incl. "already absent").
    bool clear();

private:
    //! Read the whole store from disk into a templateId -> pref map. A missing / unreadable / malformed file yields an empty
    //! map (never throws). Only entries under the top-level "prefs" object with the expected shape are kept.
    QHash<QString, InstrumentNamePref> loadAll() const;

    //! Write the whole store back as { "version": 1, "prefs": { ... } }, creating the parent dir on demand. Returns false on a
    //! create/open/write failure.
    bool storeAll(const QHash<QString, InstrumentNamePref>& prefs) const;

    QString m_filePath;
};
}
