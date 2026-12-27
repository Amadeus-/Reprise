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

#include "partinstrumentlistmodel.h"

#include <algorithm>
#include <climits>

#include "global/translation.h"

using namespace mu::reprise;

PartInstrumentListModel::PartInstrumentListModel(QObject* parent)
    : QAbstractListModel(parent)
{
}

std::string PartInstrumentListModel::guessStateToString(GuessState s)
{
    switch (s)
    {
    case GuessState::Confident:  return "Confident";
    case GuessState::Unmatched:  return "Unmatched";
    case GuessState::UserPicked: return "UserPicked";
    }

    return "Unmatched";
}

PartInstrumentListModel::GuessState PartInstrumentListModel::guessStateToEnum(const char* name)
{
    static const struct { const char* Name; GuessState Return; } Table[] = {
        { "Confident",  GuessState::Confident },
        { "Unmatched",  GuessState::Unmatched },
        { "UserPicked", GuessState::UserPicked }
    };

    if (name)
    {
        const QString n = QString::fromUtf8(name);
        for (const auto& e : Table)
        {
            if (n.compare(QString::fromUtf8(e.Name), Qt::CaseInsensitive) == 0)
            {
                return e.Return;
            }
        }
    }

    return GuessState::Unmatched;
}

QString PartInstrumentListModel::badgeTextFor(GuessState s)
{
    switch (s)
    {
    case GuessState::Confident:
        //: Instrument-selection badge: Reprise auto-matched this part's instrument from the scanned name.
        return muse::qtrc("reprise", "guessed");
    case GuessState::Unmatched:
        //: Instrument-selection badge: Reprise could not confidently match this part -- the user should assign it.
        return muse::qtrc("reprise", "please assign");
    case GuessState::UserPicked:
        //: Instrument-selection badge: the user chose this part's instrument explicitly.
        return muse::qtrc("reprise", "you picked");
    }

    return muse::qtrc("reprise", "please assign");
}

int PartInstrumentListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid())
    {
        return 0;
    }

    return static_cast<int>(m_rows.size());
}

QVariant PartInstrumentListModel::data(const QModelIndex& index, int role) const
{
    const int row = index.row();
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return QVariant();
    }

    const PartInstrumentRow& r = m_rows[static_cast<size_t>(row)];

    switch (role)
    {
    case PartIdRole:
        return r.partId;
    case RecognizedNameRole:
        return r.recognizedName;
    case DetectedInstrumentNameRole:
        return r.detectedInstrumentName;
    case ChosenTemplateIdRole:
        return r.chosenTemplateId;
    case ChosenInstrumentNameRole:
        return r.chosenInstrumentName;
    case CurrentInstrumentNameRole:
        //! What the row shows as the live choice: the chosen instrument when one is set (guessed or picked), else the
        //! importer-detected instrument (the Unmatched / untouched case).
        return r.chosenInstrumentName.isEmpty() ? r.detectedInstrumentName : r.chosenInstrumentName;
    case GuessStateRole:
        return r.guessState;
    case BadgeTextRole:
        return badgeTextFor(static_cast<GuessState>(r.guessState));
    case TransposeLabelRole:
        return r.transposeLabel;
    case SectionHeaderRole:
        return r.sectionHeader;
    case OriginalLongNameRole:
        return r.originalLongName;
    case OriginalShortNameRole:
        return r.originalShortName;
    case NameInScoreRole:
        return r.nameInScore;
    case ShortNameInScoreRole:
        return r.shortNameInScore;
    case NStavesRole:
        return r.nstaves;
    case IsEmptyRole:
        return r.isEmpty;
    case MeasuresWithNotesRole:
        return r.measuresWithNotes;
    case MarkedForRemovalRole:
        return r.markedForRemoval;
    case GroupKeyRole:
        return r.groupKey;
    case GroupedRole:
        return r.groupKey > 0;
    case SplitRequestedRole:
        return r.splitRequested;
    case SelectedForGroupRole:
        return r.selectedForGroup;
    case CanSplitRole:
        return r.nstaves > 1;
    case ClefLabelRole:
        return r.clefLabel;
    case FirstNoteLabelRole:
        return r.firstNoteLabel;
    case PitchRangeLabelRole:
        return r.pitchRangeLabel;
    default:
        return QVariant();
    }
}

QHash<int, QByteArray> PartInstrumentListModel::roleNames() const
{
    return {
        { PartIdRole, "partId" },
        { RecognizedNameRole, "recognizedName" },
        { DetectedInstrumentNameRole, "detectedInstrumentName" },
        { ChosenTemplateIdRole, "chosenTemplateId" },
        { ChosenInstrumentNameRole, "chosenInstrumentName" },
        { CurrentInstrumentNameRole, "currentInstrumentName" },
        { GuessStateRole, "guessState" },
        { BadgeTextRole, "badgeText" },
        { TransposeLabelRole, "transposeLabel" },
        { SectionHeaderRole, "sectionHeader" },
        { OriginalLongNameRole, "originalLongName" },
        { OriginalShortNameRole, "originalShortName" },
        { NameInScoreRole, "nameInScore" },
        { ShortNameInScoreRole, "shortNameInScore" },
        { NStavesRole, "nstaves" },
        { IsEmptyRole, "isEmpty" },
        { MeasuresWithNotesRole, "measuresWithNotes" },
        { MarkedForRemovalRole, "markedForRemoval" },
        { GroupKeyRole, "groupKey" },
        { GroupedRole, "grouped" },
        { SplitRequestedRole, "splitRequested" },
        { SelectedForGroupRole, "selectedForGroup" },
        { CanSplitRole, "canSplit" },
        { ClefLabelRole, "clefLabel" },
        { FirstNoteLabelRole, "firstNoteLabel" },
        { PitchRangeLabelRole, "pitchRangeLabel" }
    };
}

QString PartInstrumentListModel::sectionHeaderFor(bool isMain, int32_t start, int32_t end, bool isPage, int32_t mainEnd,
                                                  int32_t overallEnd)
{
    //! Display numbering is 1-based (the stored span is 0-based page/measure indices).
    const int32_t lo = start + 1;

    if (isMain)
    {
        //! The opening group: if the main parts run all the way to the last page/measure, "Throughout" reads best; otherwise
        //! the real range from the opening.
        if (mainEnd >= overallEnd)
        {
            //: Instrument-section divider: the parts that play from the opening through to the end of the piece.
            return muse::qtrc("reprise", "Throughout");
        }

        const int32_t hiMain = mainEnd + 1;
        if (isPage)
        {
            return lo == hiMain ? muse::qtrc("reprise", "Page %1").arg(lo)
                                : muse::qtrc("reprise", "Pages %1–%2").arg(lo).arg(hiMain);
        }

        return lo == hiMain ? muse::qtrc("reprise", "Measure %1").arg(lo)
                            : muse::qtrc("reprise", "Measures %1–%2").arg(lo).arg(hiMain);
    }

    const int32_t hi = end + 1;
    if (isPage)
    {
        //: Instrument-section divider: parts that appear only on a single later page.
        return lo == hi ? muse::qtrc("reprise", "Page %1 only").arg(lo)
                        : muse::qtrc("reprise", "Pages %1–%2").arg(lo).arg(hi);
    }

    //: Instrument-section divider: parts that appear only in a single later measure (page data unavailable).
    return lo == hi ? muse::qtrc("reprise", "Measure %1 only").arg(lo)
                    : muse::qtrc("reprise", "Measures %1–%2").arg(lo).arg(hi);
}

void PartInstrumentListModel::regroupRows()
{
    if (m_rows.empty())
    {
        return;
    }

    //! The opening (MAIN) group = every part present from the earliest start. A part that starts later joins a group keyed
    //! by its exact (spanStart, spanEnd). If NO part starts later (every part shares minStart), there is a single section ->
    //! leave the order untouched and clear all headers (a plain, undivided list).
    int32_t minStart = INT_MAX;
    int32_t overallEnd = INT_MIN;
    for (const PartInstrumentRow& r : m_rows)
    {
        minStart = std::min(minStart, r.spanStart);
        overallEnd = std::max(overallEnd, r.spanEnd);
    }

    bool anyLater = false;
    int32_t mainEnd = INT_MIN;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (r.spanStart == minStart)
        {
            mainEnd = std::max(mainEnd, r.spanEnd);
        }
        else
        {
            anyLater = true;
        }
    }

    if (!anyLater)
    {
        for (PartInstrumentRow& r : m_rows)
        {
            r.sectionHeader.clear();
        }

        return;
    }

    //! Order: MAIN first (isMain key 0), then later groups by (spanStart, spanEnd) ascending. Stable, so the original
    //! within-group (score) order is preserved.
    std::stable_sort(m_rows.begin(), m_rows.end(), [minStart](const PartInstrumentRow& a, const PartInstrumentRow& b)
    {
        const bool aMain = (a.spanStart == minStart);
        const bool bMain = (b.spanStart == minStart);
        if (aMain != bMain)
        {
            return aMain;   //! MAIN sorts before any later group
        }

        if (a.spanStart != b.spanStart)
        {
            return a.spanStart < b.spanStart;
        }

        return a.spanEnd < b.spanEnd;
    });

    //! Walk the ordered rows; set the header on the FIRST row of each group, clear it on the rest. A row starts a new group
    //! when its group identity differs from the previous row's (both MAIN == same group; otherwise same (start,end) pair).
    const bool isPage = m_rows.front().spanIsPage;
    bool first = true;
    int32_t prevStart = 0;
    int32_t prevEnd = 0;
    bool prevMain = false;
    for (PartInstrumentRow& r : m_rows)
    {
        const bool isMain = (r.spanStart == minStart);
        const bool newGroup = first || (isMain != prevMain) || (!isMain && (r.spanStart != prevStart || r.spanEnd != prevEnd));

        r.sectionHeader = newGroup ? sectionHeaderFor(isMain, r.spanStart, r.spanEnd, isPage, mainEnd, overallEnd) : QString();

        first = false;
        prevStart = r.spanStart;
        prevEnd = r.spanEnd;
        prevMain = isMain;
    }

    return;
}

void PartInstrumentListModel::setRows(std::vector<PartInstrumentRow> rows)
{
    beginResetModel();
    m_rows = std::move(rows);
    regroupRows();
    endResetModel();

    //! 0.27.0: a fresh row set resets every markedForRemoval flag -> the survivor count changed; re-bind the QML guard.
    emit nonRemovedCountChanged();

    //! 0.29.0: a fresh row set also clears every grouping selection -> re-evaluate the "Group into grand staff" guard.
    emit selectionChanged();

    //! 0.30.2: a fresh row set changes the single-staff candidate tally -> re-bind the group hint + checkbox visibility.
    emit groupableSingleStaffCountChanged();

    return;
}

void PartInstrumentListModel::setChosenByPartId(const QString& partId, const QString& templateId,
                                                const QString& instrumentName, GuessState state, const QString& transposeLabel,
                                                const QString& defaultLongName, const QString& defaultShortName)
{
    for (size_t i = 0; i < m_rows.size(); ++i)
    {
        if (m_rows[i].partId != partId)
        {
            continue;
        }

        m_rows[i].chosenTemplateId = templateId;
        m_rows[i].chosenInstrumentName = instrumentName;
        m_rows[i].guessState = static_cast<int32_t>(state);
        m_rows[i].transposeLabel = transposeLabel;

        QVector<int> roles = { ChosenTemplateIdRole, ChosenInstrumentNameRole, CurrentInstrumentNameRole,
                               GuessStateRole, BadgeTextRole, TransposeLabelRole };

        //! 0.21.10 BUG-4: a Choose pick re-derives both staff names from the picked instrument -- but only for a field the user
        //! has NOT edited (nameEdited / shortEdited). An empty default means "do not touch" (so a plain re-pick with no computed
        //! default leaves names as-is). The dirty flags keep a manual edit (or an intentional blank short) safe.
        if (!defaultLongName.isNull() && !m_rows[i].nameEdited && m_rows[i].nameInScore != defaultLongName)
        {
            m_rows[i].nameInScore = defaultLongName;
            roles << NameInScoreRole;
        }
        if (!defaultShortName.isNull() && !m_rows[i].shortEdited && m_rows[i].shortNameInScore != defaultShortName)
        {
            m_rows[i].shortNameInScore = defaultShortName;
            roles << ShortNameInScoreRole;
        }

        const QModelIndex idx = index(static_cast<int>(i));
        emit dataChanged(idx, idx, roles);
        return;
    }

    return;
}

void PartInstrumentListModel::setNameInScore(int row, const QString& text)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    //! A user edit latches the dirty flag even when the text is unchanged, so touching a field (then leaving it) still pins it
    //! against an auto-refresh. The value short-circuit below only skips the dataChanged, not the flag.
    m_rows[static_cast<size_t>(row)].nameEdited = true;

    if (m_rows[static_cast<size_t>(row)].nameInScore == text)
    {
        return;
    }

    m_rows[static_cast<size_t>(row)].nameInScore = text;

    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, { NameInScoreRole });

    return;
}

void PartInstrumentListModel::setShortNameInScore(int row, const QString& text)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    //! A user edit (including clearing the field) pins the short name against auto-refresh -- see setNameInScore.
    m_rows[static_cast<size_t>(row)].shortEdited = true;

    if (m_rows[static_cast<size_t>(row)].shortNameInScore == text)
    {
        return;
    }

    m_rows[static_cast<size_t>(row)].shortNameInScore = text;

    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, { ShortNameInScoreRole });

    return;
}

void PartInstrumentListModel::setMarkedForRemoval(int row, bool marked)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    if (m_rows[static_cast<size_t>(row)].markedForRemoval == marked)
    {
        return;
    }

    m_rows[static_cast<size_t>(row)].markedForRemoval = marked;

    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, { MarkedForRemovalRole });

    //! The survivor count moved -> re-evaluate the >=1-survivor guard bound in the Instrument Names tab.
    emit nonRemovedCountChanged();

    //! 0.30.2: marking/unmarking a part changes the single-staff candidate tally -> re-bind the group hint + checkboxes.
    emit groupableSingleStaffCountChanged();

    return;
}

int32_t PartInstrumentListModel::markedForRemovalCount() const
{
    int32_t n = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (r.markedForRemoval)
        {
            ++n;
        }
    }

    return n;
}

int PartInstrumentListModel::nonRemovedCount() const
{
    return static_cast<int>(m_rows.size()) - static_cast<int>(markedForRemovalCount());
}

const PartInstrumentRow* PartInstrumentListModel::rowAt(int32_t row) const
{
    if (row < 0 || row >= static_cast<int32_t>(m_rows.size()))
    {
        return nullptr;
    }

    return &m_rows[static_cast<size_t>(row)];
}

void PartInstrumentListModel::setSelectedForGroup(int row, bool selected)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    if (m_rows[static_cast<size_t>(row)].selectedForGroup == selected)
    {
        return;
    }

    m_rows[static_cast<size_t>(row)].selectedForGroup = selected;

    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, { SelectedForGroupRole });

    //! The selection moved -> the "Group into grand staff" toolbar action re-evaluates canGroupSelection().
    emit selectionChanged();

    return;
}

void PartInstrumentListModel::groupSelected()
{
    //! Only stamp a group when the current selection is a valid grand-staff group (>=2 single-staff, un-grouped,
    //! not-marked-for-removal rows). The C++ backstop here mirrors the QML-disabled toolbar action.
    if (!canGroupSelection())
    {
        return;
    }

    //! The next group id = one past the highest existing key, so a second group never collides with the first.
    int32_t nextKey = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        nextKey = std::max(nextKey, r.groupKey);
    }
    ++nextKey;

    for (size_t i = 0; i < m_rows.size(); ++i)
    {
        PartInstrumentRow& r = m_rows[i];
        if (!r.selectedForGroup)
        {
            continue;
        }

        r.groupKey = nextKey;
        r.selectedForGroup = false;
        r.splitRequested = false;   //! a grouped row is never also a split

        const QModelIndex idx = index(static_cast<int>(i));
        emit dataChanged(idx, idx, { GroupKeyRole, GroupedRole, SelectedForGroupRole, SplitRequestedRole });
    }

    emit selectionChanged();

    //! 0.30.2: the grouped rows left the single-staff candidate pool (groupKey > 0 now) -> re-bind the hint + checkboxes.
    emit groupableSingleStaffCountChanged();

    return;
}

void PartInstrumentListModel::ungroup(int row)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    const int32_t key = m_rows[static_cast<size_t>(row)].groupKey;
    if (key == 0)
    {
        return;
    }

    //! Clear the key from every member of this group so the whole cluster reverts to independent single-staff parts.
    for (size_t i = 0; i < m_rows.size(); ++i)
    {
        if (m_rows[i].groupKey != key)
        {
            continue;
        }

        m_rows[i].groupKey = 0;

        const QModelIndex idx = index(static_cast<int>(i));
        emit dataChanged(idx, idx, { GroupKeyRole, GroupedRole });
    }

    //! 0.30.2: ungrouped rows return to the single-staff candidate pool (groupKey == 0 again) -> re-bind the hint + checkboxes.
    emit groupableSingleStaffCountChanged();

    return;
}

void PartInstrumentListModel::setSplitRequested(int row, bool requested)
{
    if (row < 0 || row >= static_cast<int>(m_rows.size()))
    {
        return;
    }

    PartInstrumentRow& r = m_rows[static_cast<size_t>(row)];

    //! Only a grand-staff row (nstaves > 1) can be split; silently ignore the request on a single-staff part.
    if (requested && r.nstaves <= 1)
    {
        return;
    }

    if (r.splitRequested == requested)
    {
        return;
    }

    r.splitRequested = requested;

    QVector<int> roles = { SplitRequestedRole };

    //! A split row is never also a group member or selected for grouping.
    if (requested && (r.groupKey != 0 || r.selectedForGroup))
    {
        r.groupKey = 0;
        r.selectedForGroup = false;
        roles << GroupKeyRole << GroupedRole << SelectedForGroupRole;
    }

    const QModelIndex idx = index(row);
    emit dataChanged(idx, idx, roles);

    if (roles.contains(SelectedForGroupRole))
    {
        emit selectionChanged();
    }

    //! 0.30.2: toggling split (and the groupKey clear it may trigger) changes the single-staff candidate tally -> re-bind.
    emit groupableSingleStaffCountChanged();

    return;
}

bool PartInstrumentListModel::canGroupSelection() const
{
    int32_t selected = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (!r.selectedForGroup)
        {
            continue;
        }

        //! Every selected row must be a clean, single-staff, un-grouped, surviving part -- otherwise the group is invalid.
        if (r.nstaves != 1 || r.markedForRemoval || r.groupKey != 0)
        {
            return false;
        }

        ++selected;
    }

    return selected >= 2;
}

int PartInstrumentListModel::selectedForGroupCount() const
{
    int n = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (r.selectedForGroup)
        {
            ++n;
        }
    }

    return n;
}

int32_t PartInstrumentListModel::splitRequestedCount() const
{
    int32_t n = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (r.splitRequested)
        {
            ++n;
        }
    }

    return n;
}

bool PartInstrumentListModel::isGroupCandidate(const PartInstrumentRow& r)
{
    //! A single-staff part that is not marked for removal, not already grouped and not set to split -- i.e. a row that shows
    //! its group checkbox. MUST match the checkbox `visible:` in ImportConfirmDialog.qml.

    return r.nstaves == 1 && !r.markedForRemoval && r.groupKey == 0 && !r.splitRequested;
}

int PartInstrumentListModel::groupableSingleStaffCount() const
{
    int n = 0;
    for (const PartInstrumentRow& r : m_rows)
    {
        if (isGroupCandidate(r))
        {
            ++n;
        }
    }

    return n;
}
