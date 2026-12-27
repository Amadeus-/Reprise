/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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

#include <optional>

#include "async/notification.h"
#include "types/string.h"

#include "types/instrumentstypes.h"
#include "types/staffparttypes.h"

namespace muse::async {
template<typename T>
class NotifyList;
}

namespace mu::notation {
class INotationParts
{
public:
    virtual ~INotationParts() = default;

    virtual muse::async::NotifyList<const Part*> partList() const = 0;
    virtual muse::async::NotifyList<const Staff*> staffList(const muse::ID& partId) const = 0;

    virtual bool hasParts() const = 0;

    virtual const Part* part(const muse::ID& partId) const = 0;
    virtual bool partExists(const muse::ID& partId) const = 0;

    virtual const Staff* staff(const muse::ID& staffId) const = 0;
    virtual bool staffExists(const muse::ID& staffId) const = 0;

    virtual StaffConfig staffConfig(const muse::ID& staffId, engraving::Fraction tick = { 0, 1 }) const = 0;
    virtual ScoreOrder scoreOrder() const = 0;

    virtual void setParts(const PartInstrumentList& instruments, const ScoreOrder& order) = 0;
    virtual void setScoreOrder(const ScoreOrder& order) = 0;
    virtual void setPartVisible(const muse::ID& partId, bool visible) = 0;
    virtual bool setVoiceVisible(const muse::ID& staffId, int voiceIndex, bool visible) = 0;
    virtual void setStaffVisible(const muse::ID& staffId, bool visible) = 0;
    virtual void setPartSharpFlat(const muse::ID& partId, const SharpFlat& sharpFlat) = 0;
    virtual void setInstrumentName(const InstrumentKey& instrumentKey, const muse::String& name) = 0;
    virtual void setInstrumentAbbreviature(const InstrumentKey& instrumentKey, const muse::String& abbreviature) = 0;
    virtual void setInstrumentGroupNameOptions(const std::vector<InstrumentKey>& instruments, bool useCustom, const muse::String& longName,
                                               const muse::String& shortName) = 0;
    virtual void setInstrumentNumber(const InstrumentKey& instrumentKey, int v) = 0;
    virtual void setStaffType(const muse::ID& staffId, StaffTypeId type) = 0;
    virtual void setStaffConfig(const muse::ID& staffId, const StaffConfig& config, engraving::Fraction tick = { 0, 1 }) = 0;
    virtual void setSharedPartEnabled(const muse::ID& partId, bool enable) = 0;

    struct ItemsRemoval {
        muse::IDList partIds;
        muse::IDList staffIds;
        muse::IDList systemObjectStaffIds;

        bool operator==(const ItemsRemoval& other) const
        {
            return partIds == other.partIds && staffIds == other.staffIds && systemObjectStaffIds == other.systemObjectStaffIds;
        }
    };

    //! Removes them all, as one undo step
    virtual void removeItems(const ItemsRemoval& removal) = 0;

    struct SystemObjectsMove {
        muse::ID staffId;
        muse::ID destinationStaffId;
        bool belowBottomStaff = false;

        bool operator==(const SystemObjectsMove& other) const
        {
            return staffId == other.staffId && destinationStaffId == other.destinationStaffId
                   && belowBottomStaff == other.belowBottomStaff;
        }
    };

    //! A part and its shared part afterwards
    struct PartPlacement {
        muse::ID partId;
        std::optional<muse::ID> sharedPartId = std::nullopt; // nullopt: not in a shared part

        bool operator==(const PartPlacement& other) const
        {
            return partId == other.partId && sharedPartId == other.sharedPartId;
        }
    };

    //! The parts' new order and shared parts, and where their system markings go
    struct PartsLayout {
        std::vector<PartPlacement> parts;
        std::vector<SystemObjectsMove> systemObjects;

        bool operator==(const PartsLayout& other) const
        {
            return parts == other.parts && systemObjects == other.systemObjects;
        }
    };

    //! Puts the parts in the given order and shared parts, and moves the system markings, as one undo step
    //! Returns false if the layout is rejected
    virtual bool setPartsLayout(const PartsLayout& layout) = 0;

    //! Puts the part's staves in the given order, as one undo step
    virtual void reorderStaves(const muse::IDList& staffIds) = 0;

    // Reprise §8 divergence (re-check on +Update): whole-feature addition, no upstream counterpart.
    //! Reprise (0.29.0): group the given single-staff parts (ADJACENT OR NOT) into one braced grand-staff part, as one
    //! undo step. The staves keep their content (pure re-parent, never a note merge); the first part in `partIds` becomes
    //! the grand staff. A no-op with fewer than two resolvable parts.
    virtual void groupPartsIntoGrandStaff(const muse::IDList& partIds) = 0;
    //! Reprise (0.29.0): split a grand-staff part back into single-staff parts (one per staff), as one undo step. Notes
    //! stay on their original staves; cross-staff display is dropped (a cross-staff beam can't span two parts). A no-op
    //! when the part is absent or has a single staff.
    virtual void splitGrandStaffPart(const muse::ID& partId) = 0;
    //! Reprise (0.29.0): true when `partIds` resolves to >=2 distinct single-staff parts (the group precondition).
    virtual bool canGroupParts(const muse::IDList& partIds) const = 0;
    //! Reprise (0.29.0): true when `partId` resolves to a part with more than one staff (the split precondition).
    virtual bool canSplitPart(const muse::ID& partId) const = 0;

    virtual bool appendStaff(Staff* staff, const muse::ID& destinationPartId) = 0;
    virtual bool appendLinkedStaff(Staff* staff, const muse::ID& sourceStaffId, const muse::ID& destinationPartId) = 0;

    virtual void insertPart(Part* part, size_t index) = 0;

    virtual void replacePart(const muse::ID& partId, Part* newPart) = 0;
    virtual void replaceInstrument(const InstrumentKey& instrumentKey, const Instrument& newInstrument,
                                   const StaffType* newStaffType = nullptr) = 0;
    virtual void replaceDrumset(const InstrumentKey& instrumentKey, const Drumset& newDrumset, bool undoable = true) = 0;

    virtual const std::vector<Staff*>& systemObjectStaves() const = 0;
    virtual muse::async::Notification systemObjectStavesChanged() const = 0;

    virtual void addSystemObjects(const muse::IDList& stavesIds) = 0;

    virtual void toggleStaveSharing(bool on) = 0;
    virtual bool canShareStaves(const Part* part) const = 0;
    virtual const SharedPart* movePartsToNewSharedPart(const muse::IDList& partIds) = 0;
    virtual bool movePartsToSharedPart(const muse::IDList& partIds, const muse::ID& sharedPartId) = 0;
    virtual void ungroupSharedPart(const muse::ID& sharedPartId) = 0;

    virtual muse::async::Notification partsChanged() const = 0;
    virtual muse::async::Notification scoreOrderChanged() const = 0;

    virtual muse::async::Notification sharedPartsChanged() const = 0;
};

using INotationPartsPtr = std::shared_ptr<INotationParts>;
}
