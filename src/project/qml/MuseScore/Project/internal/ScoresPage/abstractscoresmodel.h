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

#pragma once

#include <QAbstractListModel>
#include <qqmlintegration.h>

namespace mu::project {
class AbstractScoresModel : public QAbstractListModel
{
    Q_OBJECT

    Q_PROPERTY(int rowCount READ rowCount NOTIFY rowCountChanged)
    Q_PROPERTY(QList<int> nonScoreItemIndices READ nonScoreItemIndices NOTIFY rowCountChanged)

    QML_ELEMENT;
    QML_UNCREATABLE("Not creatable as it is an abstract base class");

public:
    explicit AbstractScoresModel(QObject* parent = nullptr);

    Q_INVOKABLE virtual void load() = 0;

    QVariant data(const QModelIndex& index, int role) const override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QHash<int, QByteArray> roleNames() const override;

    virtual QList<int> nonScoreItemIndices() const;

signals:
    void rowCountChanged();

protected:
    enum Roles {
        NameRole = Qt::UserRole + 1,
        IsNoResultsFoundRole,
        ProcessingStatusRole,
        ScoreRole,
        // Reprise 0.36.0: dedicated sort keys for the Scans list column-header sorting. The display values
        // (timeSinceModified / fileSize) are formatted strings that sort wrongly, so sorting keys off these
        // numeric/normalized roles instead: a case-folded name key, the file mtime in epoch ms, and the raw byte size.
        NameSortKeyRole,
        MtimeMsRole,
        FileSizeBytesRole
    };

    static const QString NAME_KEY;
    // Reprise: decorated-card roles. NAME_KEY stays the plain clean name (open/delete identity); these carry the
    // embedded score title, composer and the .repr page-range label so the card QML can compose "{Title} ({Composer}) [pages]".
    static const QString TITLE_KEY;
    static const QString COMPOSER_KEY;
    static const QString PAGES_KEY;
    static const QString PATH_KEY;
    static const QString SUFFIX_KEY;
    static const QString FILE_SIZE_KEY;
    // Reprise 0.36.0: sort keys backing the Scans list header sorting (see Roles above).
    static const QString NAME_SORT_KEY;
    static const QString MTIME_MS_KEY;
    static const QString FILE_SIZE_BYTES_KEY;
    static const QString THUMBNAIL_URL_KEY;
    static const QString TIME_SINCE_MODIFIED_KEY;
    static const QString IS_CREATE_NEW_KEY;
    static const QString IS_NO_RESULTS_FOUND_KEY;
    static const QString PROCESSING_STATUS_KEY;
    static const QString CONVERT_ID_KEY;
    static const QString CONVERT_TYPE_KEY;
    static const QString UPLOAD_ID_KEY;
    static const QString IS_CLOUD_KEY;
    static const QString CLOUD_SCORE_ID_KEY;
    static const QString CLOUD_VISIBILITY_KEY;
    static const QString CLOUD_VIEW_COUNT_KEY;

    std::vector<QVariantMap> m_items;
};
}
