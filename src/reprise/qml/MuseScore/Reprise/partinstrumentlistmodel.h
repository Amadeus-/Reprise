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

#include <cstdint>
#include <string>
#include <vector>

#include <QAbstractListModel>
#include <QHash>
#include <QString>

namespace mu::reprise {
//! Reprise "instrument selection S1" PER-PART list model. A plain QAbstractListModel data-holder (NO IoC injects) owned by,
//! and driven entirely by, ImportConfirmModel -- which has the proven context-scoped injects (the live notation + the
//! instrument-picker scenario). The model carries one row per part of the just-imported score: the recognized part name, the
//! importer-detected instrument, the auto-GUESSED or user-PICKED instrument, the confidence state (for the F2 badge), and a
//! short transposition label. The Confirm dialog's "Instrument Names" tab (ImportConfirmDialog.qml) binds a Repeater to it;
//! ImportConfirmModel::applyEditsToScore() reads rows() on Save to assign the changed parts through the compensation engine.
//! Exposed to QML via ImportConfirmModel's `instrumentRows` property (so the dialog needs no separate element). muse\ untouched.

//! One part's row. detectedInstrumentId is the importer's current instrument id for the part, snapshotted at load() -- the
//! "did it change?" comparison at apply time is chosenTemplateId != detectedInstrumentId (empty chosenTemplateId == keep the
//! detected instrument, a no-op). detectedInstrumentName is that instrument's display trackName.
struct PartInstrumentRow
{
    QString partId;
    QString recognizedName;          // the scanned <part-name> (Part::longName()), what the user reads to identify the part
    QString detectedInstrumentId;    // the importer-assigned instrument id (Part::instrumentId()) at load
    QString detectedInstrumentName;  // that instrument's display name (Instrument::trackName())
    QString chosenTemplateId;        // the auto-guess or user-pick template id; empty == keep detected
    QString chosenInstrumentName;    // the chosen template's display name; empty == keep detected
    int32_t guessState = 0;          // PartInstrumentListModel::GuessState
    QString transposeLabel;          // the chosen/detected key, e.g. "B♭"; empty == concert (non-transposing)

    //! 0.21.9 STAFF-NAME PRESERVATION. The ORIGINAL scanned staff names captured at load() from the part (what renders on the
    //! system before any assign), plus an editable `nameInScore` the user can correct. On Save, nameInScore becomes the part's
    //! LONG name and originalShortName the SHORT name -- NOT the instrument template's (which muse's replaceInstrument would
    //! otherwise impose). nameInScore DEFAULTS to the scanned long name (recognizedName when the long name is empty).
    QString originalLongName;        // scanned long staff name at load (the part's long name, as stored)
    QString originalShortName;       // scanned short staff name at load (the part's short name, as stored)
    QString nameInScore;             // editable long name applied on Save; defaults to the scanned long name

    //! 0.21.10 BUG-4 TWO-FIELD STAFF NAMES. A second editable field, the SHORT (inner-system) staff name, applied on Save
    //! ALONGSIDE nameInScore. Auto-filled from the chosen instrument's template short + any scanned number suffix ("S. I"),
    //! and REFRESHED on a Choose pick -- but only for a field the user has NOT edited (the dirty flags below). A field left
    //! BLANK at Save means "use the full long name on every system" (the part's short = its long). This REPLACES the 0.21.9
    //! short = originalShortName behaviour (the scanned short was poor / identical across like parts, so the two staves read as
    //! one -- BUG-4). nameEdited / shortEdited latch TRUE the first time the user types in that field (setNameInScore /
    //! setShortNameInScore), so an auto-refresh never clobbers a manual edit (nor an intentional blank).
    QString shortNameInScore;        // editable short name applied on Save; blank == use the long name everywhere
    bool nameEdited = false;         // the user typed in "Name in score" (suppresses auto-refresh of the long name)
    bool shortEdited = false;        // the user typed in "Short name" (suppresses auto-refresh of the short name)

    //! 0.21.6 SECTION GROUPING. The span (where this part has notated content) used to cluster parts into labeled sections:
    //! SOURCE-page indices when the proofing map was available (spanIsPage true), else global MEASURE indices (fallback).
    //! Both are 0-based and inclusive; a part with no notes at all lands at {0,0} so it groups with the opening parts. The
    //! caller (ImportConfirmModel::load) fills these; setRows() then partitions + orders the rows and sets sectionHeader.
    int32_t spanStart = 0;           // first page/measure (per spanIsPage) with content
    int32_t spanEnd = 0;             // last page/measure (per spanIsPage) with content
    bool spanIsPage = false;         // true = span is in source pages (proofing map); false = global-measure fallback
    QString sectionHeader;           // the divider heading shown ABOVE this row -- set ONLY on the FIRST row of each group,
                                     // empty on every other row AND on every row of a single-section score (-> a plain list)

    //! 0.27.0 REMOVE-PARTS + CONTENT FLAGS. nstaves/isEmpty/measuresWithNotes are CONTENT facts read ONCE at load() (they
    //! never change thereafter): nstaves = Part::nstaves() (a grand staff reads as 2); isEmpty = the part has NO Chord in any
    //! measure (a rest-only "ghost" part -- the over-split tell); measuresWithNotes = how many measures hold >=1 Chord.
    //! markedForRemoval is the user's DEFERRED "drop this part on Save" toggle (reversible any time before Save) -- the actual
    //! delete runs in ImportConfirmModel::applyAndContinue() as one undo step via INotationParts::removeItems, behind a
    //! >=1-survivor guard (never remove every part). The content flags drive the row's sub-line + the over-split banner.
    int32_t nstaves = 1;             // staff count for the part (a grand staff = 2); >1 shows "grand staff, N staves"
    bool isEmpty = false;            // true == no Chord anywhere (rest-only ghost); shows "empty" + is removable with no confirm
    int32_t measuresWithNotes = 0;   // count of measures containing at least one Chord; shows "notes in N measures"
    bool markedForRemoval = false;   // the user's deferred "remove on Save" toggle (reversible until Save)

    //! 0.29.0 BRACKET GROUP/SPLIT. Two deferred intent flags mirroring markedForRemoval (snapshot facts at load, store only
    //! intent on the row, apply once in applyAndContinue() AFTER the removeItems step as their own undo steps, reversible until
    //! Save, backstop-guarded in C++). groupKey clusters the rows the user chose to fuse into one braced grand-staff part: 0 ==
    //! not grouped, >0 == a group id shared by every member (the LOWEST-index member is the grand-staff target). splitRequested
    //! marks a grand-staff row (nstaves > 1) the user chose to break back into single-staff parts. selectedForGroup is the
    //! TRANSIENT pre-commit checkbox state (never persisted) used to build the next group; it is cleared the moment groupSelected()
    //! stamps a groupKey. A row can never be BOTH a group member and a split at once (the setters clear the other).
    int32_t groupKey = 0;            // 0 == not in a deferred group; >0 == the shared group id (lowest-index member is target)
    bool splitRequested = false;     // the user's deferred "split this grand staff on Save" toggle (grand-staff rows only)
    bool selectedForGroup = false;   // transient checkbox selection used to build a group (cleared on groupSelected())

    //! 0.29.0 STAFF-IDENTIFYING INFO. Read ONCE at load() from the master score (never change thereafter) so a user can tell one
    //! single-staff row from another at a glance -- "Notes in N measures" alone does not differentiate. clefLabel = the compact
    //! clef family at tick 0, one per staff joined with " + " (e.g. "Treble", or "Treble + Bass" for a grand staff); it renders
    //! INLINE on the row's content-flag line. firstNoteLabel = the first notated note as measure # + scientific pitch name
    //! (e.g. "m.2, G4"); pitchRangeLabel = lowest–highest SOUNDING pitch, scientific (e.g. "G3–C5"). The last two are empty when
    //! the part has no notes. All three, plus recognizedName (the Audiveris-detected name), fill the row's hover tooltip.
    QString clefLabel;               // compact clef family at tick 0, one per staff ("Treble" / "Treble + Bass"); inline + tooltip
    QString firstNoteLabel;          // first notated note as "m.N, <pitch>" (scientific); empty when the part has no notes
    QString pitchRangeLabel;         // lowest–highest sounding pitch, scientific ("G3–C5"); empty when the part has no notes
};

class PartInstrumentListModel : public QAbstractListModel
{
    Q_OBJECT

    //! 0.27.0 REMOVE-PARTS >=1-SURVIVOR GUARD (QML side): how many parts are NOT marked for removal. The Instrument Names tab
    //! binds each per-row Remove control's enabled state to (nonRemovedCount > 1), so the LAST surviving part can never be
    //! marked (the C++ side in applyAndContinue backstops this). Re-emitted whenever a row's markedForRemoval flag toggles.
    Q_PROPERTY(int nonRemovedCount READ nonRemovedCount NOTIFY nonRemovedCountChanged)

    //! 0.29.0 BRACKET GROUP: how many rows are currently checkbox-selected to be grouped. The Instrument Names tab binds the
    //! "Group into grand staff" toolbar action's enabled state to canGroupSelection() (which reads this), and re-reads it on
    //! this NOTIFY. Re-emitted whenever a row's selectedForGroup toggles (and on setRows, which clears every selection).
    Q_PROPERTY(int selectedForGroupCount READ selectedForGroupCount NOTIFY selectionChanged)

    //! 0.30.2 GROUP-AFFORDANCE GATE: how many rows are single-staff grouping CANDIDATES right now -- the same predicate that
    //! decides a row shows its group checkbox (see isGroupCandidate): a single-staff part, not marked for removal, not already
    //! grouped, not set to split. The Instrument Names tab hides BOTH the "tick two or more..." hint AND every per-row group
    //! checkbox when this is < 2 (grouping is impossible with 0 or 1 candidate), so the affordance never shows where it cannot
    //! act. Re-emitted whenever a predicate input moves: setRows, setMarkedForRemoval, groupSelected, ungroup, setSplitRequested.
    Q_PROPERTY(int groupableSingleStaffCount READ groupableSingleStaffCount NOTIFY groupableSingleStaffCountChanged)

public:
    explicit PartInstrumentListModel(QObject* parent = nullptr);

    //! Per-row provenance for the F2 badge + apply logic. Sequential (not a flag set), so no bitmask operators.
    enum class GuessState : int32_t
    {
        Confident = 0,   //! an auto-guess exact-hit -> row pre-filled, badge "guessed"
        Unmatched = 1,   //! no confident guess -> importer-detected kept, badge "please assign"
        UserPicked = 2   //! the user chose via the picker, badge "you picked"
    };

    //! House-style string accessors for the GuessState enum (forward + reverse), used by the badge text + for logging.
    static std::string guessStateToString(GuessState s);
    static GuessState guessStateToEnum(const char* name);

    enum Roles
    {
        PartIdRole = Qt::UserRole + 1,
        RecognizedNameRole,
        DetectedInstrumentNameRole,
        ChosenTemplateIdRole,
        ChosenInstrumentNameRole,
        CurrentInstrumentNameRole,   //! the instrument to SHOW: chosen when set, else detected (what the row displays)
        GuessStateRole,              //! the raw enum int (for QML state logic)
        BadgeTextRole,               //! the F2 badge words ("guessed" / "please assign" / "you picked")
        TransposeLabelRole,
        SectionHeaderRole,           //! 0.21.6: the group divider heading for this row (non-empty only on a group's first row)
        OriginalLongNameRole,        //! 0.21.9: the scanned long staff name captured at load (read-only reference)
        OriginalShortNameRole,       //! 0.21.9: the scanned short staff name captured at load (applied as the short name)
        NameInScoreRole,             //! 0.21.9: the editable long name applied on Save (defaults to the scanned long name)
        ShortNameInScoreRole,        //! 0.21.10: the editable short name applied on Save (blank == use the long name)
        NStavesRole,                 //! 0.27.0: the part's staff count (grand staff = 2); drives the row content sub-line
        IsEmptyRole,                 //! 0.27.0: true when the part has no notes anywhere (a rest-only over-split ghost)
        MeasuresWithNotesRole,       //! 0.27.0: count of measures containing >=1 Chord ("notes in N measures")
        MarkedForRemovalRole,        //! 0.27.0: the user's deferred "remove on Save" toggle (reversible until Save)
        GroupKeyRole,                //! 0.29.0: the deferred group id (0 == not grouped; >0 == member of that group)
        GroupedRole,                 //! 0.29.0: convenience bool == (groupKey > 0) for the "will be grouped" row state
        SplitRequestedRole,          //! 0.29.0: the user's deferred "split this grand staff on Save" toggle
        SelectedForGroupRole,        //! 0.29.0: transient checkbox selection used to build the next group
        CanSplitRole,                //! 0.29.0: true when the part has >1 staff (a grand staff that can be split)
        ClefLabelRole,               //! 0.29.0: compact clef family at tick 0, one per staff ("Treble" / "Treble + Bass")
        FirstNoteLabelRole,          //! 0.29.0: first notated note as "m.N, <pitch>" (scientific); empty when no notes
        PitchRangeLabelRole          //! 0.29.0: lowest–highest sounding pitch, scientific ("G3–C5"); empty when no notes
    };

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    //! Replace every row (dialog load). Wrapped in begin/endResetModel. 0.21.6: before the reset, the rows are PARTITIONED
    //! into labeled sections and reordered (see regroupRows) using each row's span fields, so the dialog can draw a divider
    //! above each group. The caller fills spanStart/spanEnd/spanIsPage first; the ordering + sectionHeader are derived here.
    void setRows(std::vector<PartInstrumentRow> rows);

    //! Set the chosen instrument for the part `partId` (addressed by id, not row index, so it survives any reorder): updates
    //! the chosen template id/name + the guess state + the transpose label, then emits a single-row dataChanged. No-op when
    //! the part id is unknown. 0.21.10: ALSO refreshes the "Name in score" (long) + "Short name" to the passed defaults, but
    //! ONLY for a field the user has not edited (the row's nameEdited / shortEdited dirty flags) -- so a Choose pick re-derives
    //! both names from the picked instrument without clobbering a manual edit. Pass empty defaults to leave both names as-is.
    void setChosenByPartId(const QString& partId, const QString& templateId, const QString& instrumentName,
                           GuessState state, const QString& transposeLabel,
                           const QString& defaultLongName = QString(), const QString& defaultShortName = QString());

    //! 0.21.9: set the editable "Name in score" (LONG name) for the row at `row` from QML (the Instrument Names tab's text
    //! field writes through here on every edit). Emits a single-row dataChanged for NameInScoreRole. No-op on a bad index or
    //! when the value is unchanged (so a programmatic re-seed never feeds a binding loop). 0.21.10: latches nameEdited TRUE so
    //! a later auto-refresh (a Choose pick) never overwrites a manually-entered long name.
    Q_INVOKABLE void setNameInScore(int row, const QString& text);

    //! 0.21.10 BUG-4: set the editable "Short name" for the row at `row` from QML, mirroring setNameInScore. Emits a single-row
    //! dataChanged for ShortNameInScoreRole and latches shortEdited TRUE (so an auto-refresh respects a manual short, including
    //! an intentional blank). No-op on a bad index or an unchanged value.
    Q_INVOKABLE void setShortNameInScore(int row, const QString& text);

    //! 0.27.0 REMOVE-PARTS: toggle the row's deferred "remove on Save" flag from QML (the trash / undo-remove control). Emits a
    //! single-row dataChanged for MarkedForRemovalRole AND nonRemovedCountChanged (so the >=1-survivor guard re-evaluates live).
    //! No-op on a bad index. The actual part delete is deferred to ImportConfirmModel::applyAndContinue() (one undo step on Save).
    Q_INVOKABLE void setMarkedForRemoval(int row, bool marked);

    //! 0.27.0: removal bookkeeping. markedForRemovalCount() is read by applyAndContinue() to build the removal set and enforce
    //! the >=1-survivor guard; nonRemovedCount() is the QML-bound survivor count (count() - markedForRemovalCount()).
    int32_t markedForRemovalCount() const;
    int nonRemovedCount() const;

    //! 0.29.0 BRACKET GROUP/SPLIT (QML intent setters, mirroring setMarkedForRemoval). Each emits the row's dataChanged and
    //! any affected list-wide NOTIFY, and is a no-op on a bad index / unchanged value.
    //! setSelectedForGroup toggles a row's transient grouping checkbox (clears a marked/grouped row's selection is caller's job);
    //! groupSelected stamps the NEXT unused groupKey onto every currently-selected groupable row (>=2 of them) then clears the
    //! selection; ungroup clears the groupKey from every member of the group the given row belongs to; setSplitRequested toggles
    //! a grand-staff row's deferred split. A row is never both grouped and split: stamping a group clears splitRequested, and
    //! requesting a split clears the groupKey + selection. A row marked for removal is never grouped/split.
    Q_INVOKABLE void setSelectedForGroup(int row, bool selected);
    Q_INVOKABLE void groupSelected();
    Q_INVOKABLE void ungroup(int row);
    Q_INVOKABLE void setSplitRequested(int row, bool requested);

    //! 0.29.0: true when the current checkbox selection is a valid grand-staff group (>=2 rows, each a single-staff, not-
    //! marked-for-removal, not-already-grouped part). The "Group into grand staff" toolbar action binds enabled to this.
    Q_INVOKABLE bool canGroupSelection() const;

    //! 0.29.0: selection/intent bookkeeping read by applyAndContinue() + the QML guard. selectedForGroupCount drives the
    //! Q_PROPERTY above; the others are read by the dialog model when resolving the deferred intents on Save.
    int selectedForGroupCount() const;
    int32_t splitRequestedCount() const;

    //! 0.30.2: count of single-staff grouping candidates (see isGroupCandidate). Drives the groupableSingleStaffCount
    //! Q_PROPERTY so the hint + per-row group checkboxes hide when fewer than two parts can actually be grouped.
    int groupableSingleStaffCount() const;

    //! Read-only row access for ImportConfirmModel::applyEditsToScore() (the apply pass) and chooseInstrument() (building the
    //! picker key). rowAt returns nullptr for an out-of-range index.
    const std::vector<PartInstrumentRow>& rows() const { return m_rows; }
    const PartInstrumentRow* rowAt(int32_t row) const;

    int32_t count() const { return static_cast<int32_t>(m_rows.size()); }

signals:
    //! 0.27.0: fired whenever a row's markedForRemoval toggles (and on setRows), so the QML >=1-survivor guard re-binds.
    void nonRemovedCountChanged();

    //! 0.29.0: fired whenever the grouping checkbox selection changes (and on setRows / groupSelected), so the QML
    //! "Group into grand staff" toolbar action re-evaluates canGroupSelection().
    void selectionChanged();

    //! 0.30.2: fired whenever the number of single-staff grouping candidates changes (setRows, setMarkedForRemoval,
    //! groupSelected, ungroup, setSplitRequested), so the QML group hint + per-row checkboxes re-bind their visibility.
    void groupableSingleStaffCountChanged();

private:
    //! The F2 badge words for a guess state (localised).
    static QString badgeTextFor(GuessState s);

    //! 0.30.2: the single-staff grouping-candidate predicate, kept in ONE place so the groupableSingleStaffCount tally and the
    //! QML per-row group-checkbox visibility always agree. A candidate is a single-staff part (nstaves == 1) that is not marked
    //! for removal, not already in a group (groupKey == 0) and not set to split. MIRRORED by the checkbox `visible:` in
    //! ImportConfirmDialog.qml -- keep the two in step if either changes.
    static bool isGroupCandidate(const PartInstrumentRow& r);

    //! 0.21.6 SECTION GROUPING. Partition m_rows into groups and set each group's leading row's sectionHeader:
    //! - The MAIN group = every part whose spanStart equals the minimum spanStart (present from the opening). One group.
    //! - Each remaining part joins a group keyed by its exact (spanStart, spanEnd) pair (parts with the same span cluster).
    //! - Groups are ordered MAIN first, then by (spanStart, spanEnd) ascending; within a group the original order is kept.
    //! - SINGLE SECTION (every part starts at the minimum -> no later group) -> NO headers at all (a plain, undivided list).
    //! Operates in place on m_rows (caller wraps the model reset). Pure ordering/labeling -- the row contents are untouched.
    void regroupRows();

    //! The localised divider heading for one group. isMain -> the opening group ("Pages 1–N" / "Throughout" when it runs to
    //! the last page; measure form on the fallback). Otherwise a later section ("Page X only" / "Pages X–Y"; measure form on
    //! the fallback). start/end are the group's 0-based span; isPage selects page vs measure wording; mainEnd/overallEnd are
    //! the MAIN group's and the whole list's maximum span-end (so the opening group can read "Throughout" when it reaches the end).
    static QString sectionHeaderFor(bool isMain, int32_t start, int32_t end, bool isPage, int32_t mainEnd, int32_t overallEnd);

    std::vector<PartInstrumentRow> m_rows;
};
}
