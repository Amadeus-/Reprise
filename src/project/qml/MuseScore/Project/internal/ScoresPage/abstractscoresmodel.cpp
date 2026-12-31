/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2023 MuseScore Limited and others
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
#include "abstractscoresmodel.h"

#include "uicomponents/view/modelutils.h"

using namespace mu::project;

const QString AbstractScoresModel::NAME_KEY("name");
const QString AbstractScoresModel::TITLE_KEY("scoreTitle");
const QString AbstractScoresModel::COMPOSER_KEY("composer");
const QString AbstractScoresModel::PAGES_KEY("pages");
const QString AbstractScoresModel::PATH_KEY("path");
const QString AbstractScoresModel::SUFFIX_KEY("suffix");
const QString AbstractScoresModel::FILE_SIZE_KEY("fileSize");
// Reprise 0.36.0: sort keys backing the Scans list header sorting.
const QString AbstractScoresModel::NAME_SORT_KEY("nameSortKey");
const QString AbstractScoresModel::MTIME_MS_KEY("mtimeMs");
const QString AbstractScoresModel::FILE_SIZE_BYTES_KEY("fileSizeBytes");
const QString AbstractScoresModel::THUMBNAIL_URL_KEY("thumbnailUrl");
const QString AbstractScoresModel::TIME_SINCE_MODIFIED_KEY("timeSinceModified");
const QString AbstractScoresModel::IS_CREATE_NEW_KEY("isCreateNew");
const QString AbstractScoresModel::IS_NO_RESULTS_FOUND_KEY("isNoResultsFound");
const QString AbstractScoresModel::PROCESSING_STATUS_KEY("processingStatus");
const QString AbstractScoresModel::CONVERT_ID_KEY("convertId");
const QString AbstractScoresModel::CONVERT_TYPE_KEY("convertType");
const QString AbstractScoresModel::UPLOAD_ID_KEY("uploadId");
const QString AbstractScoresModel::IS_CLOUD_KEY("isCloud");
const QString AbstractScoresModel::CLOUD_SCORE_ID_KEY("scoreId");
const QString AbstractScoresModel::CLOUD_VISIBILITY_KEY("cloudVisibility");
const QString AbstractScoresModel::CLOUD_VIEW_COUNT_KEY("cloudViewCount");

AbstractScoresModel::AbstractScoresModel(QObject* parent)
    : QAbstractListModel(parent)
{
    muse::uicomponents::ModelUtils::connectRowCountChangedSignal(this, &AbstractScoresModel::rowCountChanged);
}

QVariant AbstractScoresModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return QVariant();
    }

    QVariantMap item = m_items[index.row()];

    switch (role) {
    case NameRole: return item[NAME_KEY];
    case IsNoResultsFoundRole: return item[IS_NO_RESULTS_FOUND_KEY];
    case ProcessingStatusRole: return item[PROCESSING_STATUS_KEY];
    case ScoreRole: return item;
    // Reprise 0.36.0: numeric/normalized sort keys for the Scans list header sorting.
    case NameSortKeyRole: return item[NAME_SORT_KEY];
    case MtimeMsRole: return item[MTIME_MS_KEY];
    case FileSizeBytesRole: return item[FILE_SIZE_BYTES_KEY];
    }

    return QVariant();
}

int AbstractScoresModel::rowCount(const QModelIndex&) const
{
    return static_cast<int>(m_items.size());
}

QHash<int, QByteArray> AbstractScoresModel::roleNames() const
{
    static const QHash<int, QByteArray> ROLE_NAMES {
        { NameRole, NAME_KEY.toUtf8() },
        { IsNoResultsFoundRole, IS_NO_RESULTS_FOUND_KEY.toUtf8() },
        { ProcessingStatusRole, PROCESSING_STATUS_KEY.toUtf8() },
        { ScoreRole, "score" },
        // Reprise 0.36.0: expose the sort keys as roles so the Scans list SortFilterProxyModel's SorterValue can key off them.
        { NameSortKeyRole, NAME_SORT_KEY.toUtf8() },
        { MtimeMsRole, MTIME_MS_KEY.toUtf8() },
        { FileSizeBytesRole, FILE_SIZE_BYTES_KEY.toUtf8() }
    };

    return ROLE_NAMES;
}

QList<int> AbstractScoresModel::nonScoreItemIndices() const
{
    return {};
}
