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

#include <QByteArray>
#include <QString>

#include "internal/scangeometrystripper.h"

using namespace mu::reprise;

//! Contract lock for ScanGeometryStripper::stripBytes -- the pure bytes-in -> bytes-out transform. These tests pin the
//! behaviour of the FALLBACK credit apparatus (the credit classify / merge / rebuild path), which is now INERT for
//! Audiveris FORK output (the X2 patch drops positioned <credit> at source) but remains LIVE for stock / pre-X2
//! Audiveris output that still emits positioned credits. The geometry / tempo / dynamic-lyric / leading-meter passes
//! are the stripper's always-on work and are deliberately NOT asserted here.
class ScanGeometryStripper_CreditTests : public ::testing::Test
{
};

//! FORK case (inert): clean metadata (<movement-title> + <identification><creator>) and ZERO <credit>. Because no
//! <credit> is present the stripper's `anyCredit` stays false, so the whole credit apparatus is a runtime no-op: it
//! adds no <credit>, injects no <work>/<work-title>, and leaves the movement-title and creator metadata byte-for-byte.
TEST_F(ScanGeometryStripper_CreditTests, ForkOutput_CreditPathIsNoOp)
{
    const QByteArray input =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<score-partwise version=\"4.0\">\n"
        "  <movement-title>Clean Title</movement-title>\n"
        "  <identification>\n"
        "    <creator type=\"composer\">Clean Composer</creator>\n"
        "    <encoding>\n"
        "      <software>Audiveris</software>\n"
        "    </encoding>\n"
        "  </identification>\n"
        "  <part-list>\n"
        "    <score-part id=\"P1\">\n"
        "      <part-name>Music</part-name>\n"
        "    </score-part>\n"
        "  </part-list>\n"
        "  <part id=\"P1\">\n"
        "    <measure number=\"1\">\n"
        "      <attributes>\n"
        "        <divisions>1</divisions>\n"
        "        <time>\n"
        "          <beats>4</beats>\n"
        "          <beat-type>4</beat-type>\n"
        "        </time>\n"
        "        <clef>\n"
        "          <sign>G</sign>\n"
        "          <line>2</line>\n"
        "        </clef>\n"
        "      </attributes>\n"
        "      <note>\n"
        "        <pitch>\n"
        "          <step>C</step>\n"
        "          <octave>4</octave>\n"
        "        </pitch>\n"
        "        <duration>4</duration>\n"
        "        <type>whole</type>\n"
        "      </note>\n"
        "    </measure>\n"
        "  </part>\n"
        "</score-partwise>\n";

    const QByteArray out = ScanGeometryStripper::stripBytes(input);
    const QString outStr = QString::fromUtf8(out);

    //! The transform succeeded.
    ASSERT_FALSE(out.isEmpty());

    //! The credit apparatus made NO change: no <credit> added, and the title / creator metadata passed through unchanged.
    EXPECT_FALSE(outStr.contains("<credit"));
    EXPECT_FALSE(outStr.contains("<work-title")) << "fork output must not gain a work-title: the credit rebuild is skipped";
    EXPECT_TRUE(outStr.contains("<movement-title>Clean Title</movement-title>"));
    EXPECT_TRUE(outStr.contains("<creator type=\"composer\">Clean Composer</creator>"));
}

//! STOCK case (live): a credit-bearing MusicXML with a DOUBLED title credit, a right-column composer credit, a
//! bottom-of-page FOOTER credit (low default-y) and a LilyPond/Mutopia BOILERPLATE credit. The fallback credit-strip
//! must FIRE: every positioned <credit> is removed, the footer and boilerplate credits are dropped (not promoted into
//! the title frame), and the doubled title is de-duplicated per classifyCredit into a single <work-title>.
TEST_F(ScanGeometryStripper_CreditTests, StockOutput_CreditStripFires)
{
    const QByteArray input =
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<score-partwise version=\"4.0\">\n"
        "  <defaults>\n"
        "    <page-layout>\n"
        "      <page-height>2000</page-height>\n"
        "      <page-width>1600</page-width>\n"
        "    </page-layout>\n"
        "  </defaults>\n"
        "  <credit page=\"1\">\n"
        "    <credit-type>title</credit-type>\n"
        "    <credit-words default-x=\"800\" default-y=\"1850\" font-size=\"28\">My Song</credit-words>\n"
        "  </credit>\n"
        "  <credit page=\"1\">\n"
        "    <credit-type>title</credit-type>\n"
        "    <credit-words default-x=\"802\" default-y=\"1848\" font-size=\"28\">My Song</credit-words>\n"
        "  </credit>\n"
        "  <credit page=\"1\">\n"
        "    <credit-type>composer</credit-type>\n"
        "    <credit-words default-x=\"1400\" default-y=\"1800\" font-size=\"14\">W. A. Mozart</credit-words>\n"
        "  </credit>\n"
        "  <credit page=\"1\">\n"
        "    <credit-words default-x=\"800\" default-y=\"120\" font-size=\"8\">Page 1 of 3</credit-words>\n"
        "  </credit>\n"
        "  <credit page=\"1\">\n"
        "    <credit-words default-x=\"800\" default-y=\"1950\" font-size=\"8\">Typeset using LilyPond</credit-words>\n"
        "  </credit>\n"
        "  <part-list>\n"
        "    <score-part id=\"P1\">\n"
        "      <part-name>Music</part-name>\n"
        "    </score-part>\n"
        "  </part-list>\n"
        "  <part id=\"P1\">\n"
        "    <measure number=\"1\">\n"
        "      <attributes>\n"
        "        <divisions>1</divisions>\n"
        "        <time>\n"
        "          <beats>4</beats>\n"
        "          <beat-type>4</beat-type>\n"
        "        </time>\n"
        "        <clef>\n"
        "          <sign>G</sign>\n"
        "          <line>2</line>\n"
        "        </clef>\n"
        "      </attributes>\n"
        "      <note>\n"
        "        <pitch>\n"
        "          <step>C</step>\n"
        "          <octave>4</octave>\n"
        "        </pitch>\n"
        "        <duration>4</duration>\n"
        "        <type>whole</type>\n"
        "      </note>\n"
        "    </measure>\n"
        "  </part>\n"
        "</score-partwise>\n";

    //! Sanity: the input really is credit-bearing with a doubled title.
    const QString inStr = QString::fromUtf8(input);
    ASSERT_TRUE(inStr.contains("<credit"));
    ASSERT_EQ(inStr.count("My Song"), 2);

    const QByteArray out = ScanGeometryStripper::stripBytes(input);
    const QString outStr = QString::fromUtf8(out);

    //! The transform succeeded.
    ASSERT_FALSE(out.isEmpty());

    //! Every positioned <credit> is gone (the strip fired).
    EXPECT_FALSE(outStr.contains("<credit"));

    //! The footer and boilerplate credits were DROPPED, not reflowed into the title frame.
    EXPECT_FALSE(outStr.contains("Page 1 of 3")) << "bottom-of-page footer credit must be dropped";
    EXPECT_FALSE(outStr.contains("LilyPond")) << "LilyPond/Mutopia boilerplate credit must be dropped";

    //! The title was promoted to a single, de-duplicated <work-title>; the composer became a creator.
    EXPECT_TRUE(outStr.contains("<work-title>My Song</work-title>"));
    EXPECT_EQ(outStr.count("My Song"), 1) << "the doubled title must collapse to ONE work-title";
    EXPECT_TRUE(outStr.contains("<creator type=\"composer\">W. A. Mozart</creator>"));
}
