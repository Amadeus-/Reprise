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

#include <gtest/gtest.h>

#include <functional>
#include <vector>

#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/bracketitem.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/instrtemplate.h"
#include "engraving/dom/masterscore.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/note.h"
#include "engraving/dom/part.h"
#include "engraving/dom/scoreorder.h"
#include "engraving/dom/segment.h"
#include "engraving/dom/staff.h"
#include "engraving/editing/editpart.h"
#include "engraving/editing/transaction/transaction.h"

#include "utils/scorerw.h"
#include "utils/scorecomp.h"

using namespace mu::engraving;
using namespace muse;

static const muse::io::path_t EDIT_STAFF_PART_DIR("editstaffpart_data/");

//! PROTOTYPE validation (0.29.0 Stage 1): the ChangeStaffPart re-parent primitive exercised through
//! a grand-staff SPLIT (on a real cross-staff fixture) and a GROUP, checking content / brace /
//! barline span / undo round-trip. See EditPart::splitGrandStaffPart / groupStavesIntoGrandStaff.
class Engraving_EditStaffPartTests : public ::testing::Test
{
protected:
    MasterScore* createMasterScore(const std::vector<String>& ids, int measureCount = 4)
    {
        MasterScore* score = compat::ScoreAccess::createMasterScore(nullptr);

        edit(score, [score, &ids](Transaction& tx) {
            for (const String& id : ids) {
                EditPart::insertPart(tx, score, searchTemplate(id), score->parts().size());
            }
        });

        score->appendMeasures(measureCount);
        return score;
    }

    void edit(MasterScore* score, const std::function<void(Transaction&)>& func)
    {
        score->startCmd(TranslatableString::untranslatable("Edit staff part tests"));
        func(score->transactionManager()->currentOrDummyTransaction());
        score->endCmd();
    }

    void undo(MasterScore* score)
    {
        score->undoRedo(true, nullptr);
    }

    Segment* firstCrSegment(const MasterScore* score) const
    {
        return score->firstMeasure()->first(SegmentType::ChordRest);
    }

    static BracketItem* findBrace(Score* score, staff_idx_t staffIdx)
    {
        for (BracketItem* bi : score->brackets(staffIdx)) {
            if (bi->bracketType() == BracketType::BRACE) {
                return bi;
            }
        }
        return nullptr;
    }
};

//---------------------------------------------------------
//   SplitGrandStaffPart (the hard gate: cross-staff content, brace, barline, undo round-trip)
//---------------------------------------------------------

TEST_F(Engraving_EditStaffPartTests, SplitGrandStaffPart_PreservesCrossStaffContentBraceBarlineAndUndo)
{
    // [GIVEN] A single 2-staff part (a braced grand staff) with a note on the upper staff and a
    //         cross-staff note authored on the lower staff (staffMove = -1), like the organ P3 case
    MasterScore* score = ScoreRW::readScore(EDIT_STAFF_PART_DIR + "grandStaffCrossStaff.mscx");
    ASSERT_TRUE(score);
    ASSERT_EQ(score->parts().size(), 1u);

    Part* part = score->parts().at(0);
    ASSERT_EQ(part->nstaves(), 2u);
    ASSERT_EQ(score->nstaves(), 2u);

    Staff* s0 = score->staff(0);
    Staff* s1 = score->staff(1);

    // [GIVEN] The grand-staff brace spans both staves and the barline spans down from the top staff
    BracketItem* brace = findBrace(score, 0);
    ASSERT_TRUE(brace);
    EXPECT_EQ(brace->bracketSpan(), 2u);
    EXPECT_TRUE(s0->barLineSpan());

    Segment* seg = firstCrSegment(score);
    ASSERT_TRUE(seg);
    Chord* upper = toChord(seg->element(0)); // staff 0, voice 0
    Chord* lower = toChord(seg->element(4)); // staff 1, voice 0 (the cross-staff chord)
    ASSERT_TRUE(upper);
    ASSERT_TRUE(lower);
    ASSERT_EQ(upper->notes().size(), 1u);
    ASSERT_EQ(lower->notes().size(), 1u);
    EXPECT_EQ(upper->notes().front()->pitch(), 72);
    EXPECT_EQ(lower->notes().front()->pitch(), 60);
    EXPECT_EQ(lower->staffMove(), -1); // authored on staff 1, displayed cross-staff on staff 0

    // Save a reference copy for the undo round-trip comparison
    ASSERT_TRUE(ScoreRW::saveScore(score, "grandStaffCrossStaff-before.mscx"));

    // [WHEN] The grand staff is split into two single-staff parts
    Part* newPart = nullptr;
    edit(score, [score, part, &newPart](Transaction& tx) {
        newPart = EditPart::splitGrandStaffPart(tx, score, part);
    });

    // [THEN] There are two parts, each with one staff; the live staves kept their identity and global index
    ASSERT_TRUE(newPart);
    ASSERT_EQ(score->parts().size(), 2u);
    EXPECT_EQ(part->nstaves(), 1u);
    EXPECT_EQ(newPart->nstaves(), 1u);
    EXPECT_EQ(score->nstaves(), 2u);
    EXPECT_EQ(score->staff(0), s0);
    EXPECT_EQ(score->staff(1), s1);
    EXPECT_EQ(s0->part(), part);
    EXPECT_EQ(s1->part(), newPart);

    // [THEN] The brace is gone and the barline no longer spans
    EXPECT_FALSE(findBrace(score, 0));
    EXPECT_FALSE(s0->barLineSpan());

    // [THEN] CONTENT: the very same chord objects are still on their authored staves/tracks and ticks.
    // The notes are NOT cloned or duplicated: no content move happened, only a part re-parent.
    Chord* upperAfter = toChord(seg->element(0));
    Chord* lowerAfter = toChord(seg->element(4));
    ASSERT_EQ(upperAfter, upper);
    ASSERT_EQ(lowerAfter, lower);
    EXPECT_EQ(upperAfter->track(), 0u);
    EXPECT_EQ(lowerAfter->track(), 4u);
    EXPECT_EQ(upperAfter->notes().front()->pitch(), 72);
    EXPECT_EQ(lowerAfter->notes().front()->pitch(), 60);
    EXPECT_EQ(upperAfter->tick(), Fraction(0, 1));
    EXPECT_EQ(lowerAfter->tick(), Fraction(0, 1));
    // NOTE: after the split the cross-staff display is neutralised (staffMove -> 0), because a
    // cross-staff relationship cannot span two separate parts. The move is remembered internally
    // (storedStaffMove) and is re-applied automatically when the grand staff is restored on undo.

    // [WHEN] Undo
    undo(score);

    // [THEN] Back to one braced grand-staff part, with the barline spanning and the cross-staff note restored
    ASSERT_EQ(score->parts().size(), 1u);
    EXPECT_EQ(part->nstaves(), 2u);
    EXPECT_EQ(s0->part(), part);
    EXPECT_EQ(s1->part(), part);

    BracketItem* braceAfterUndo = findBrace(score, 0);
    ASSERT_TRUE(braceAfterUndo);
    EXPECT_EQ(braceAfterUndo->bracketSpan(), 2u);
    EXPECT_TRUE(s0->barLineSpan());
    EXPECT_EQ(lower->staffMove(), -1);

    // [THEN] The undone score is identical to the original (content + structure round-trip)
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "grandStaffCrossStaff-after.mscx",
                                            "grandStaffCrossStaff-before.mscx", /*compareWithSavedFile*/ true));

    delete score;
}

//---------------------------------------------------------
//   GroupStavesIntoGrandStaff (the reverse direction)
//---------------------------------------------------------

TEST_F(Engraving_EditStaffPartTests, GroupStavesIntoGrandStaff_FormsBracedGrandStaffAndUndoes)
{
    // [GIVEN] Two single-staff parts, each with a note
    MasterScore* score = createMasterScore({ u"flute", u"flute" });
    ASSERT_EQ(score->parts().size(), 2u);
    ASSERT_EQ(score->nstaves(), 2u);

    Part* p0 = score->parts().at(0);
    Part* p1 = score->parts().at(1);
    Staff* s0 = score->staff(0);
    Staff* s1 = score->staff(1);

    Segment* seg = firstCrSegment(score);
    ASSERT_TRUE(seg);

    edit(score, [score, seg](Transaction&) {
        score->setNoteRest(seg, 0, NoteVal(72), Fraction(1, 4));
    });
    edit(score, [score, seg](Transaction&) {
        score->setNoteRest(seg, 4, NoteVal(60), Fraction(1, 4));
    });

    Chord* c0 = toChord(seg->element(0));
    Chord* c1 = toChord(seg->element(4));
    ASSERT_TRUE(c0);
    ASSERT_TRUE(c1);
    EXPECT_EQ(c0->notes().front()->pitch(), 72);
    EXPECT_EQ(c1->notes().front()->pitch(), 60);
    EXPECT_FALSE(findBrace(score, 0));

    ASSERT_TRUE(ScoreRW::saveScore(score, "groupGrandStaff-before.mscx"));

    // [WHEN] The two parts are grouped into one grand staff
    edit(score, [score, p0, p1](Transaction& tx) {
        EditPart::groupStavesIntoGrandStaff(tx, score, { p0, p1 });
    });

    // [THEN] One part with two staves, both now owned by the first part
    ASSERT_EQ(score->parts().size(), 1u);
    EXPECT_EQ(p0->nstaves(), 2u);
    EXPECT_EQ(score->nstaves(), 2u);
    EXPECT_EQ(score->staff(0), s0);
    EXPECT_EQ(score->staff(1), s1);
    EXPECT_EQ(s0->part(), p0);
    EXPECT_EQ(s1->part(), p0);

    // [THEN] A brace spans both staves and the barline spans down
    BracketItem* brace = findBrace(score, 0);
    ASSERT_TRUE(brace);
    EXPECT_EQ(brace->bracketSpan(), 2u);
    EXPECT_TRUE(s0->barLineSpan());

    // [THEN] CONTENT: the same chord objects remain on their authored staves/tracks
    Chord* c0After = toChord(seg->element(0));
    Chord* c1After = toChord(seg->element(4));
    ASSERT_EQ(c0After, c0);
    ASSERT_EQ(c1After, c1);
    EXPECT_EQ(c0After->notes().front()->pitch(), 72);
    EXPECT_EQ(c1After->notes().front()->pitch(), 60);

    // [WHEN] Undo
    undo(score);

    // [THEN] The two single-staff parts are restored, the brace and barline span are gone
    ASSERT_EQ(score->parts().size(), 2u);
    EXPECT_EQ(p0->nstaves(), 1u);
    EXPECT_EQ(p1->nstaves(), 1u);
    EXPECT_EQ(s0->part(), p0);
    EXPECT_EQ(s1->part(), p1);
    EXPECT_FALSE(findBrace(score, 0));
    EXPECT_FALSE(s0->barLineSpan());

    // [THEN] The undone score is identical to the original
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "groupGrandStaff-after.mscx",
                                            "groupGrandStaff-before.mscx", /*compareWithSavedFile*/ true));

    delete score;
}

//---------------------------------------------------------
//   GroupStavesIntoGrandStaff (0.29.0 Stage 2 GATE): NON-ADJACENT parts, with a part between them that must stay put.
//   Proves the whole-part reorder-then-reparent path preserves content/brace/barline + is byte-identical on undo.
//---------------------------------------------------------

TEST_F(Engraving_EditStaffPartTests, GroupStavesIntoGrandStaff_NonAdjacentFormsBracedGrandStaffAndUndoes)
{
    // [GIVEN] THREE single-staff parts (p0, p1, p2), each with a note. We group the OUTER two (p0 + p2), with p1
    //         sitting between them -- the real use case (e.g. the Pastoral organ P1/P2/P4 with P3 in the middle).
    MasterScore* score = createMasterScore({ u"flute", u"flute", u"flute" });
    ASSERT_EQ(score->parts().size(), 3u);
    ASSERT_EQ(score->nstaves(), 3u);

    Part* p0 = score->parts().at(0);
    Part* p1 = score->parts().at(1);
    Part* p2 = score->parts().at(2);
    Staff* s0 = score->staff(0);
    Staff* s1 = score->staff(1);
    Staff* s2 = score->staff(2);

    Segment* seg = firstCrSegment(score);
    ASSERT_TRUE(seg);

    edit(score, [score, seg](Transaction&) {
        score->setNoteRest(seg, 0, NoteVal(72), Fraction(1, 4));
    });
    edit(score, [score, seg](Transaction&) {
        score->setNoteRest(seg, 4, NoteVal(64), Fraction(1, 4));
    });
    edit(score, [score, seg](Transaction&) {
        score->setNoteRest(seg, 8, NoteVal(60), Fraction(1, 4));
    });

    Chord* c0 = toChord(seg->element(0)); // s0, pitch 72 (grouped, top)
    Chord* c1 = toChord(seg->element(4)); // s1, pitch 64 (the untouched middle part)
    Chord* c2 = toChord(seg->element(8)); // s2, pitch 60 (grouped, bottom)
    ASSERT_TRUE(c0);
    ASSERT_TRUE(c1);
    ASSERT_TRUE(c2);
    EXPECT_EQ(c0->notes().front()->pitch(), 72);
    EXPECT_EQ(c1->notes().front()->pitch(), 64);
    EXPECT_EQ(c2->notes().front()->pitch(), 60);
    EXPECT_FALSE(findBrace(score, 0));

    ASSERT_TRUE(ScoreRW::saveScore(score, "groupGrandStaffNonAdj-before.mscx"));

    // [WHEN] The OUTER two parts (p0, p2) are grouped into one grand staff -- p1 sits between them in the score
    edit(score, [score, p0, p2](Transaction& tx) {
        EditPart::groupStavesIntoGrandStaff(tx, score, { p0, p2 });
    });

    // [THEN] Two parts remain: the grand staff (p0, two staves) and the untouched middle part (p1, one staff)
    ASSERT_EQ(score->parts().size(), 2u);
    EXPECT_EQ(p0->nstaves(), 2u);
    EXPECT_EQ(p1->nstaves(), 1u);
    EXPECT_EQ(score->nstaves(), 3u);

    // [THEN] GLOBAL STAFF ORDER: the grouped staves are now adjacent (s0, s2), the middle part's staff follows (s1).
    // The live Staff objects kept their identity; only the global order + part membership moved.
    EXPECT_EQ(score->staff(0), s0);
    EXPECT_EQ(score->staff(1), s2);
    EXPECT_EQ(score->staff(2), s1);
    EXPECT_EQ(s0->part(), p0);
    EXPECT_EQ(s2->part(), p0);
    EXPECT_EQ(s1->part(), p1);

    // [THEN] A brace spans the two grouped staves and the barline spans down from the top grouped staff
    BracketItem* brace = findBrace(score, 0);
    ASSERT_TRUE(brace);
    EXPECT_EQ(brace->bracketSpan(), 2u);
    EXPECT_TRUE(s0->barLineSpan());

    // [THEN] CONTENT: the SAME chord objects are preserved (no clone), now on their reordered tracks, pitches intact.
    // s0 -> global 0 (track 0); s2 -> global 1 (track 4); s1 -> global 2 (track 8).
    Chord* c0After = toChord(seg->element(0));
    Chord* c2After = toChord(seg->element(4));
    Chord* c1After = toChord(seg->element(8));
    ASSERT_EQ(c0After, c0);
    ASSERT_EQ(c2After, c2);
    ASSERT_EQ(c1After, c1);
    EXPECT_EQ(c0After->notes().front()->pitch(), 72);
    EXPECT_EQ(c2After->notes().front()->pitch(), 60);
    EXPECT_EQ(c1After->notes().front()->pitch(), 64);

    // [WHEN] Undo
    undo(score);

    // [THEN] Back to three single-staff parts in the original order, brace + barline span gone
    ASSERT_EQ(score->parts().size(), 3u);
    EXPECT_EQ(p0->nstaves(), 1u);
    EXPECT_EQ(p1->nstaves(), 1u);
    EXPECT_EQ(p2->nstaves(), 1u);
    EXPECT_EQ(score->staff(0), s0);
    EXPECT_EQ(score->staff(1), s1);
    EXPECT_EQ(score->staff(2), s2);
    EXPECT_EQ(s0->part(), p0);
    EXPECT_EQ(s1->part(), p1);
    EXPECT_EQ(s2->part(), p2);
    EXPECT_FALSE(findBrace(score, 0));
    EXPECT_FALSE(s0->barLineSpan());

    // [THEN] The undone score is byte-identical to the original (content + structure + global order round-trip)
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, "groupGrandStaffNonAdj-after.mscx",
                                            "groupGrandStaffNonAdj-before.mscx", /*compareWithSavedFile*/ true));

    delete score;
}
