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

#include <gtest/gtest.h>
#include <memory>

#include "engraving/engravingerrors.h"
#include "engraving/compat/scoreaccess.h"
#include "engraving/dom/chord.h"
#include "engraving/dom/jump.h"
#include "engraving/dom/measure.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/box.h"
#include "engraving/dom/text.h"
#include "engraving/dom/note.h"
#include "engraving/dom/marker.h"
#include "engraving/dom/masterscore.h"

#include "settings.h"
#include "importexport/musicxml/imusicxmlconfiguration.h"
#include "importexport/musicxml/internal/import/importmusicxml.h"
#include "importexport/musicxml/internal/export/exportmusicxml.h"

#include "engraving/tests/utils/scorerw.h"
#include "engraving/tests/utils/scorecomp.h"

#include "io/fileinfo.h"

//! NOTE Different platforms have different font metrics, which is why some tests fail
#ifdef Q_OS_LINUX
#define DISABLED_EXCEPT_ON_LINUX(testName) testName
#else
#define DISABLED_EXCEPT_ON_LINUX(testName) DISABLED_##testName
#endif

using namespace mu;
using namespace muse;
using namespace mu::iex::musicxml;
using namespace mu::engraving;

static const muse::io::path_t XML_IO_DATA_DIR("data/");

static const std::string MODULE_NAME("iex_musicxml");

static const std::string PREF_EXPORT_MUSICXML_EXPORTBREAKS("export/musicXml/exportBreaks");
static const std::string PREF_IMPORT_MUSICXML_IMPORTBREAKS("import/musicXml/importBreaks");
static const std::string PREF_IMPORT_MUSICXML_INFERTEXT("import/musicXml/importInferTextType");
static const std::string PREF_EXPORT_MUSICXML_EXPORTLAYOUT("export/musicXml/exportLayout");
static const std::string PREF_EXPORT_MUSICXML_EXPORTINVISIBLE("export/musicXml/exportInvisibleElements");

class MusicXml_Tests : public ::testing::Test
{
public:
    void musicXmlIoTest(const muse::io::path_t& fileName, bool exportLayout = false);
    void musicXmlIoTestRef(const muse::io::path_t& fileName);
    void musicXmlIoTestRefBreaks(const muse::io::path_t& fileName);
    void musicXmlMscxExportTestRef(const muse::io::path_t& fileName, bool exportLayout = false);
    void musicXmlMscxExportTestRefBreaks(const muse::io::path_t& fileName);
    void musicXmlMscxExportTestRefInvisibleElements(const muse::io::path_t& fileName);
    void musicXmlReadTestCompr(const muse::io::path_t& fileName);
    void musicXmlReadWriteTestCompr(const muse::io::path_t& fileName);
    void musicXmlImportTestRef(const muse::io::path_t& fileName);

    void setValue(const std::string& key, const Val& value);

    MasterScore* readScore(const muse::io::path_t& path, bool isAbsolutePath = false);
    bool saveCompareMusicXmlScore(MasterScore* score, const muse::io::path_t& savePath, const muse::io::path_t& compareWith);
};

//---------------------------------------------------------
//   fixupScore -- do required fixups after reading/importing score
//---------------------------------------------------------

static void fixupScore(MasterScore* score)
{
    score->connectTies();
    score->masterScore()->rebuildMidiMapping();
}

void MusicXml_Tests::setValue(const std::string& key, const Val& value)
{
    settings()->setSharedValue(Settings::Key(MODULE_NAME, key), value);
}

MasterScore* MusicXml_Tests::readScore(const muse::io::path_t& path, bool isAbsolutePath)
{
    const std::string suffix = muse::io::suffix(path);

    auto importXml = [](MasterScore* score, const muse::io::path_t& path) -> engraving::Err {
        return static_cast<engraving::Err>(importMusicXml(score, path.toQString(), false).code());
    };

    auto importMxl = [](MasterScore* score, const muse::io::path_t& path) -> engraving::Err {
        return static_cast<engraving::Err>(importCompressedMusicXml(score, path.toQString(), false).code());
    };

    ScoreRW::ImportFunc importFunc = nullptr;
    if (suffix == "xml" || suffix == "musicxml") {
        importFunc = importXml;
    } else if (suffix == "mxl") {
        importFunc = importMxl;
    }

    MasterScore* score = ScoreRW::readScore(path, isAbsolutePath, importFunc);
    return score;
}

bool MusicXml_Tests::saveCompareMusicXmlScore(MasterScore* score, const muse::io::path_t& savePath,
                                              const muse::io::path_t& compareWithLocalPath)
{
    EXPECT_TRUE(saveXml(score, savePath));
    return ScoreComp::compareFiles(ScoreRW::rootPath().appendingComponent(compareWithLocalPath), savePath);
}

//---------------------------------------------------------
//   musicXmlIoTest
//   read a MusicXML file, write to a new file and verify both files are identical
//---------------------------------------------------------

void MusicXml_Tests::musicXmlIoTest(const muse::io::path_t& fileName, bool exportLayout)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_IMPORT_MUSICXML_IMPORTBREAKS, Val(true));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(exportLayout));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(false));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + ".xml", XML_IO_DATA_DIR + fileName + ".xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlIoTestRef
//   read a MusicXML file, write to a new file and verify against reference
//---------------------------------------------------------

void MusicXml_Tests::musicXmlIoTestRef(const muse::io::path_t& fileName)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(false));
    setValue(PREF_IMPORT_MUSICXML_IMPORTBREAKS, Val(true));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + ".xml", XML_IO_DATA_DIR + fileName + "_ref.xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlIoTestRefBreaks
//   read a MusicXML file, write to a new file and verify against reference
//   using all possible settings for PREF_EXPORT_MUSICXML_EXPORTBREAKS
//---------------------------------------------------------

void MusicXml_Tests::musicXmlIoTestRefBreaks(const muse::io::path_t& fileName)
{
    MScore::debugMode = true;

    setValue(PREF_IMPORT_MUSICXML_IMPORTBREAKS, Val(true));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(false));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::No));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_no.xml", XML_IO_DATA_DIR + fileName + "_no_ref.xml"));

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_manual.xml", XML_IO_DATA_DIR + fileName + "_manual_ref.xml"));

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::All));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_all.xml", XML_IO_DATA_DIR + fileName + "_all_ref.xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlMscxExportTestRef
//   read a MuseScore mscx file, write to a MusicXML file and verify against reference
//---------------------------------------------------------

void MusicXml_Tests::musicXmlMscxExportTestRef(const muse::io::path_t& fileName, bool exportLayout)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(exportLayout));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + ".xml", XML_IO_DATA_DIR + fileName + "_ref.xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlMscxExportTestRefBreaks
//   read a MuseScore mscx file, write to a MusicXML file and verify against reference
//   using all possible settings for PREF_EXPORT_MUSICXML_EXPORTBREAKS
//---------------------------------------------------------

void MusicXml_Tests::musicXmlMscxExportTestRefBreaks(const muse::io::path_t& fileName)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(false));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::No));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_no.xml", XML_IO_DATA_DIR + fileName + "_no_ref.xml"));

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_manual.xml", XML_IO_DATA_DIR + fileName + "_manual_ref.xml"));

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::All));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_all.xml", XML_IO_DATA_DIR + fileName + "_all_ref.xml"));
    delete score;
}

void MusicXml_Tests::musicXmlMscxExportTestRefInvisibleElements(const muse::io::path_t& fileName)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(false));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".mscx");
    ASSERT_TRUE(score);
    score->doLayout();

    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_invisible.xml", XML_IO_DATA_DIR + fileName + "_invisible_ref.xml"));

    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(false));

    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_noinvisible.xml", XML_IO_DATA_DIR + fileName + "_noinvisible_ref.xml"));

    delete score;
}

//---------------------------------------------------------
//   musicXmlReadTestCompr
//   read a compressed MusicXML file, write to a new file and verify against reference
//---------------------------------------------------------

void MusicXml_Tests::musicXmlReadTestCompr(const muse::io::path_t& fileName)
{
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_IMPORT_MUSICXML_IMPORTBREAKS, Val(true));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".mxl");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_mxl_read.xml", XML_IO_DATA_DIR + fileName + ".xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlReadWriteTestCompr
//   read a MusicXML file, write to a compressed MusicXML file,
//   read the compressed MusicXML file, write to a new file and verify files are identical
//---------------------------------------------------------

void MusicXml_Tests::musicXmlReadWriteTestCompr(const muse::io::path_t& fileName)
{
    // read xml
    MScore::debugMode = true;

    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_IMPORT_MUSICXML_IMPORTBREAKS, Val(true));
    setValue(PREF_EXPORT_MUSICXML_EXPORTINVISIBLE, Val(true));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    // write mxl
    EXPECT_TRUE(saveMxl(score, fileName + "_mxl_read_write.mxl"));
    delete score;
    // read mxl
    score = readScore(fileName + "_mxl_read_write.mxl", true);
    EXPECT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    // write and verify
    EXPECT_TRUE(saveCompareMusicXmlScore(score, fileName + "_mxl_read_write.xml", XML_IO_DATA_DIR + fileName + ".xml"));
    delete score;
}

//---------------------------------------------------------
//   musicXmlImportTestRef
//   read a MusicXML file, write to a new MuseScore mscx file
//   and verify against a MuseScore mscx reference file
//---------------------------------------------------------

void MusicXml_Tests::musicXmlImportTestRef(const muse::io::path_t& fileName)
{
    MScore::debugMode = false;
    setValue(PREF_EXPORT_MUSICXML_EXPORTBREAKS, Val(IMusicXmlConfiguration::MusicXmlExportBreaksType::Manual));
    setValue(PREF_EXPORT_MUSICXML_EXPORTLAYOUT, Val(false));
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName + ".xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();
    EXPECT_TRUE(ScoreComp::saveCompareScore(score, fileName + ".mscx", XML_IO_DATA_DIR + fileName + "_ref.mscx"));
    delete score;
}

//---------------------------------------------------------
//   Reprise 0.38.0 footer-text import routing
//---------------------------------------------------------

namespace {
//! One text found inside a title/text frame (VBox) of an imported score.
struct RepriseFrameText {
    int frameIndex = 0;
    bool firstFrame = false;
    TextStyleType style = TextStyleType::DEFAULT;
    String text;
    AlignH alignH = AlignH::LEFT;
    double bboxWidth = 0.0;     // laid-out text width (EVU)
    double frameWidth = 0.0;    // owning frame laid-out width (EVU) = printable system width
};

//! Walk every title/text frame (VBox/TBox) of the score and collect its non-empty Text children.
static std::vector<RepriseFrameText> collectRepriseFrameTexts(MasterScore* score)
{
    std::vector<RepriseFrameText> out;
    MeasureBase* first = score->first();
    int frameIndex = 0;
    for (MeasureBase* mb = first; mb; mb = mb->next()) {
        if (!(mb->isVBox() || mb->isTBox())) {
            continue;
        }
        double frameWidth = 0.0;
        if (mb->ldata() && mb->ldata()->isSetBbox()) {
            frameWidth = mb->ldata()->bbox().width();
        }
        for (const EngravingItem* e : mb->el()) {
            if (!e || !e->isText()) {
                continue;
            }
            const Text* txt = toText(e);
            if (txt->plainText().isEmpty()) {
                continue;
            }
            RepriseFrameText ft;
            ft.frameIndex = frameIndex;
            ft.firstFrame = (mb == first);
            ft.style = txt->textStyleType();
            ft.text = txt->plainText();
            ft.alignH = txt->align().horizontal;
            ft.frameWidth = frameWidth;
            if (txt->ldata() && txt->ldata()->isSetBbox()) {
                ft.bboxWidth = txt->ldata()->bbox().width();
            }
            out.push_back(ft);
        }
        ++frameIndex;
    }
    return out;
}
} // namespace

//! Reprise 0.38.0: an import whose ONLY credits are credit-type="footer" must STILL build the native title frame
//! (trap a -- the createDefaultHeader gate now keys off "no non-footer credits") AND route each footer credit into a
//! SEPARATE footer VBox after the measures, with alignment derived from default-x via alignForCreditWords (trap c --
//! deterministic routing off the explicit footer type, not y-position). Two footer credits (far-left default-x and
//! far-right default-x) prove the alignment is read from default-x regardless of the exact page width.
TEST_F(MusicXml_Tests, repriseFooterRouting) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooter.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    MeasureBase* first = score->first();
    ASSERT_TRUE(first);
    //! Trap a: the title frame must still be built even though a (footer) credit is present.
    ASSERT_TRUE(first->isVBox()) << "title VBox must be built when only footer credits are present";

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);

    //! The title frame carries the title + composer from the metadata (createDefaultHeader ran).
    bool titleInFirstFrame = false;
    bool composerInFirstFrame = false;
    for (const RepriseFrameText& ft : texts) {
        if (ft.firstFrame && ft.style == TextStyleType::TITLE && ft.text == u"Footer Test Title") {
            titleInFirstFrame = true;
        }
        if (ft.firstFrame && ft.style == TextStyleType::COMPOSER && ft.text == u"Test Composer") {
            composerInFirstFrame = true;
        }
    }
    EXPECT_TRUE(titleInFirstFrame) << "the title VBox must carry the work-title";
    EXPECT_TRUE(composerInFirstFrame) << "the title VBox must carry the composer";

    //! Trap c: each footer line landed in a NON-title frame (a footer VBox), NOT the title frame; alignment from default-x.
    bool leftFooterInFooterFrame = false;
    bool rightFooterInFooterFrame = false;
    bool footerLeakedIntoTitle = false;
    for (const RepriseFrameText& ft : texts) {
        const bool isFooterLine = (ft.text == u"Left footer line" || ft.text == u"Right footer line");
        if (isFooterLine && ft.firstFrame) {
            footerLeakedIntoTitle = true;
        }
        if (!ft.firstFrame && ft.text == u"Left footer line") {
            leftFooterInFooterFrame = true;
            EXPECT_EQ(ft.alignH, AlignH::LEFT) << "far-left default-x footer must align LEFT";
        }
        if (!ft.firstFrame && ft.text == u"Right footer line") {
            rightFooterInFooterFrame = true;
            EXPECT_EQ(ft.alignH, AlignH::RIGHT) << "far-right default-x footer must align RIGHT";
        }
    }
    EXPECT_TRUE(leftFooterInFooterFrame) << "the left footer credit must land in a footer VBox";
    EXPECT_TRUE(rightFooterInFooterFrame) << "the right footer credit must land in a footer VBox";
    EXPECT_FALSE(footerLeakedIntoTitle) << "a footer credit must NOT scatter into the title frame";

    delete score;
}

//! Reprise 0.38.0 regression: a short copyright (c) line (no explicit credit-type; classified as rights via
//! isLikelyRightsText) must STILL become the copyright metadata, NOT a footer VBox text -- the footer routing keys off
//! the explicit credit-type="footer" only and must not swallow a rights line. The title frame + lyricist still build.
TEST_F(MusicXml_Tests, repriseFooterRightsRegression) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterRights.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    //! The (c) line became the copyright metadata (rights path), not a footer text.
    const String copyright = score->metaTag(u"copyright");
    EXPECT_TRUE(copyright.contains(u"2027 Test Composer")) << "a short copyright line must classify as Rights -> copyright metadata";

    //! The title / lyricist metadata is untouched by the rights line (not wiped). (As upstream, a non-footer credit
    //! present suppresses the default title FRAME, so we assert the preserved METADATA, not a built frame, here.)
    EXPECT_TRUE(score->metaTag(u"workTitle").contains(u"Rights Regression Title")) << "title metadata must survive a rights line";
    EXPECT_TRUE(score->metaTag(u"lyricist").contains(u"Test Lyricist")) << "lyricist metadata must survive a rights line";

    //! The (c) line must NOT have been routed into a footer/frame VBox (footer routing is by explicit type only).
    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);
    bool rightsLeakedIntoFrame = false;
    for (const RepriseFrameText& ft : texts) {
        if (ft.text.contains(u"2027 Test Composer")) {
            rightsLeakedIntoFrame = true;
        }
    }
    EXPECT_FALSE(rightsLeakedIntoFrame) << "the copyright line must NOT appear as a footer/frame text";

    delete score;
}

//! Reprise 0.38.0 (footer overprint fix): three footer credits that share a horizontal alignment (all centered) must
//! STACK as DISTINCT rows, not superimpose. The fix merges same-alignment footer lines into ONE multi-line Text (the
//! engine stacks its \n lines). Asserts exactly ONE non-title DEFAULT footer text exists (not three overprinting ones)
//! and that it carries all three lines as three \n-separated rows, centered.
TEST_F(MusicXml_Tests, repriseFooterStacking) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterStack.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);

    int footerDefaultTextCount = 0;
    String footerText;
    AlignH footerAlign = AlignH::LEFT;
    for (const RepriseFrameText& ft : texts) {
        if (!ft.firstFrame && ft.style == TextStyleType::DEFAULT) {
            ++footerDefaultTextCount;
            footerText = ft.text;
            footerAlign = ft.alignH;
        }
    }

    //! Exactly ONE footer Text for the three same-alignment lines -> they were merged/stacked, not left as 3 overprints.
    EXPECT_EQ(footerDefaultTextCount, 1) << "three same-alignment footer lines must merge into ONE stacked footer text, not overprint as three";
    //! That one Text carries three DISTINCT stacked rows (two newlines) with all three lines, centered.
    EXPECT_EQ(footerText.count(String(u"\n")), 2) << "the merged footer text must hold three \\n-separated (stacked) rows";
    EXPECT_TRUE(footerText.contains(u"Footer line one"));
    EXPECT_TRUE(footerText.contains(u"Footer line two"));
    EXPECT_TRUE(footerText.contains(u"Footer line three"));
    EXPECT_EQ(footerAlign, AlignH::HCENTER) << "centered footer lines keep center alignment";

    delete score;
}

//! Reprise 0.38.0 (footer alignment keyed off EMITTED halign, not default-x): these fixtures carry NO <page-layout>, so
//! the importer's page width is 0 -- exactly the stripped-scan condition under which the old default-x heuristic
//! collapsed every footer line to "right" (the Wine-Dark-Sea bug). Alignment must now come from the credit-words halign.

//! ALL-LEFT: two halign=left footer lines -> ONE merged LEFT stacked block (the target end-state once Audiveris emits
//! halign=left for every footer line). Not "right".
TEST_F(MusicXml_Tests, repriseFooterAllLeft) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterAllLeft.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);
    int footerCount = 0;
    String footerText;
    AlignH footerAlign = AlignH::RIGHT;   // start at RIGHT so a missing footer can't accidentally read LEFT
    for (const RepriseFrameText& ft : texts) {
        if (!ft.firstFrame && ft.style == TextStyleType::DEFAULT) {
            ++footerCount;
            footerText = ft.text;
            footerAlign = ft.alignH;
        }
    }
    EXPECT_EQ(footerCount, 1) << "two same-(left)-alignment lines must merge into ONE footer block";
    EXPECT_EQ(footerAlign, AlignH::LEFT) << "all-left footer must render LEFT (never a synthesized right)";
    EXPECT_EQ(footerText.count(String(u"\n")), 1) << "the merged left block must hold two stacked rows";
    EXPECT_TRUE(footerText.contains(u"All-left footer line one"));
    EXPECT_TRUE(footerText.contains(u"All-left footer line two"));

    delete score;
}

//! ALL-RIGHT: two halign=right footer lines -> ONE merged RIGHT stacked block. Genuine right stays right.
TEST_F(MusicXml_Tests, repriseFooterAllRight) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterAllRight.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);
    int footerCount = 0;
    String footerText;
    AlignH footerAlign = AlignH::LEFT;
    for (const RepriseFrameText& ft : texts) {
        if (!ft.firstFrame && ft.style == TextStyleType::DEFAULT) {
            ++footerCount;
            footerText = ft.text;
            footerAlign = ft.alignH;
        }
    }
    EXPECT_EQ(footerCount, 1) << "two same-(right)-alignment lines must merge into ONE footer block";
    EXPECT_EQ(footerAlign, AlignH::RIGHT) << "genuinely all-right footer stays RIGHT";
    EXPECT_EQ(footerText.count(String(u"\n")), 1) << "the merged right block must hold two stacked rows";

    delete score;
}

//! MIXED left+center: the regression that the all-center fixture missed. A left line + a center line must NEVER
//! synthesize a spurious "right": the left line gets a LEFT footer text, the center line a CENTER footer text, as two
//! distinct groups. (With NO page-layout, the OLD default-x heuristic produced ONE merged "right" text for both.)
TEST_F(MusicXml_Tests, repriseFooterMixedNoSpuriousRight) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterMixed.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);
    int footerCount = 0;
    bool anyRight = false;
    bool leftLineIsLeft = false;
    bool centerLineIsCenter = false;
    for (const RepriseFrameText& ft : texts) {
        if (ft.firstFrame || ft.style != TextStyleType::DEFAULT) {
            continue;
        }
        ++footerCount;
        if (ft.alignH == AlignH::RIGHT) {
            anyRight = true;
        }
        if (ft.text.contains(u"Only for performance") && ft.alignH == AlignH::LEFT) {
            leftLineIsLeft = true;
        }
        if (ft.text.contains(u"Performing from or distributing") && ft.alignH == AlignH::HCENTER) {
            centerLineIsCenter = true;
        }
    }
    EXPECT_FALSE(anyRight) << "a left+center footer mix must NOT synthesize a spurious right-aligned text";
    EXPECT_TRUE(leftLineIsLeft) << "the emitted-left footer line must render LEFT";
    EXPECT_TRUE(centerLineIsCenter) << "the emitted-center footer line must render CENTER";
    EXPECT_EQ(footerCount, 2) << "left + center = two distinct alignment groups (one LEFT text, one CENTER text)";

    delete score;
}

//! Reprise 0.38.0 (footer WRAP): a long single footer line on a stripped scan (NO <page-layout>) must WRAP within the
//! score's printable page width, not run off the right margin. MuseScore frame text does not auto-wrap, so the importer
//! inserts '\n' at word boundaries sized to Sid::pagePrintableWidth. Asserts the long line laid out to >1 row AND that
//! the widest laid-out row fits within the footer frame's width (does not overflow).
TEST_F(MusicXml_Tests, repriseFooterLongWraps) {
    MScore::debugMode = true;
    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(true));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testRepriseFooterLongWrap.xml");
    ASSERT_TRUE(score);
    fixupScore(score);
    score->doLayout();

    const std::vector<RepriseFrameText> texts = collectRepriseFrameTexts(score);
    int footerCount = 0;
    RepriseFrameText footer;
    for (const RepriseFrameText& ft : texts) {
        if (!ft.firstFrame && ft.style == TextStyleType::DEFAULT) {
            ++footerCount;
            footer = ft;
        }
    }
    ASSERT_EQ(footerCount, 1) << "expected exactly one footer text";
    EXPECT_EQ(footer.alignH, AlignH::LEFT) << "the footer stays left-aligned after wrapping";
    //! The long line wrapped onto multiple rows (the fix inserted at least one break).
    EXPECT_GE(footer.text.count(String(u"\n")), 1) << "the long footer line must wrap onto more than one row";
    //! And every laid-out row fits within the footer frame (does not overflow the printable width).
    ASSERT_GT(footer.frameWidth, 0.0);
    EXPECT_LE(footer.bboxWidth, footer.frameWidth) << "the wrapped footer must fit within the frame (no right-margin overflow)";

    delete score;
}

TEST_F(MusicXml_Tests, accidentals1) {
    musicXmlIoTest("testAccidentals1");
}
TEST_F(MusicXml_Tests, accidentals2) {
    musicXmlIoTest("testAccidentals2");
}
TEST_F(MusicXml_Tests, accidentals3) {
    musicXmlIoTest("testAccidentals3");
}
TEST_F(MusicXml_Tests, arpCrossVoice) {
    musicXmlImportTestRef("testArpCrossVoice");
}
TEST_F(MusicXml_Tests, arpGliss1) {
    musicXmlIoTest("testArpGliss1");
}
TEST_F(MusicXml_Tests, arpGliss2) {
    musicXmlIoTest("testArpGliss2");
}
TEST_F(MusicXml_Tests, arpGliss3) {
    musicXmlIoTest("testArpGliss3");
}
TEST_F(MusicXml_Tests, arpOnRest) {
    musicXmlImportTestRef("testArpOnRest");
}
TEST_F(MusicXml_Tests, articulationCombination) {
    musicXmlIoTestRef("testArticulationCombination");
}
TEST_F(MusicXml_Tests, backupRoundingError) {
    musicXmlImportTestRef("testBackupRoundingError");
}
TEST_F(MusicXml_Tests, barlineFermatas) {
    musicXmlIoTest("testBarlineFermatas");
}
TEST_F(MusicXml_Tests, barlineJump) {
    musicXmlImportTestRef("testBarlineJump");
}
TEST_F(MusicXml_Tests, barlineLoc) {
    musicXmlImportTestRef("testBarlineLoc");
}
TEST_F(MusicXml_Tests, noteflightStartRepeatBarline) {
    musicXmlImportTestRef("testNoteflightStartRepeatBarline");
}
TEST_F(MusicXml_Tests, barlineSpan) {
    musicXmlIoTest("testBarlineSpan");
}
TEST_F(MusicXml_Tests, barlineTips) {
    musicXmlIoTest("testBarlineTips");
}
TEST_F(MusicXml_Tests, barStyles) {
    musicXmlIoTest("testBarStyles");
}
TEST_F(MusicXml_Tests, barStyles2) {
    musicXmlIoTest("testBarStyles2");
}
TEST_F(MusicXml_Tests, barStyles3) {
    musicXmlIoTest("testBarStyles3");
}
TEST_F(MusicXml_Tests, barStyles4) {
    musicXmlIoTest("testBarStyles4");
}
TEST_F(MusicXml_Tests, bracketTypes) {
    musicXmlImportTestRef("testBracketTypes");
}
TEST_F(MusicXml_Tests, DISABLED_beamEnd) {
    musicXmlIoTest("testBeamEnd");
}
TEST_F(MusicXml_Tests, beamModes) {
    musicXmlImportTestRef("testBeamModes");
}
TEST_F(MusicXml_Tests, beams1) {
    musicXmlIoTest("testBeams1");
}
TEST_F(MusicXml_Tests, beams2) {
    musicXmlIoTest("testBeams2");
}
TEST_F(MusicXml_Tests, beams3) {
    musicXmlIoTestRef("testBeams3");
}
TEST_F(MusicXml_Tests, beams4) {
    musicXmlIoTest("testBeams4");
}
TEST_F(MusicXml_Tests, breaksImplExpl) {
    musicXmlMscxExportTestRefBreaks("testBreaksImplExpl");
}
TEST_F(MusicXml_Tests, breaksMMRest) {
    musicXmlMscxExportTestRefBreaks("testBreaksMMRest");
}
TEST_F(MusicXml_Tests, breaksManual) {
    musicXmlIoTestRefBreaks("testBreaksManual");
}
TEST_F(MusicXml_Tests, breaksPage) {
    musicXmlMscxExportTestRefBreaks("testBreaksPage");
}
TEST_F(MusicXml_Tests, breaksSystem) {
    musicXmlMscxExportTestRefBreaks("testBreaksSystem");
}
TEST_F(MusicXml_Tests, breathMarks) {
    musicXmlIoTest("testBreathMarks");
}
TEST_F(MusicXml_Tests, buzzRoll) {
    musicXmlImportTestRef("testBuzzRoll");
}
TEST_F(MusicXml_Tests, buzzRoll2) {
    musicXmlIoTest("testBuzzRoll2");
}
TEST_F(MusicXml_Tests, changeTranspose) {
    musicXmlIoTest("testChangeTranspose");
}
TEST_F(MusicXml_Tests, changeTransposeNoDiatonic) {
    musicXmlIoTestRef("testChangeTranspose-no-diatonic");
}
TEST_F(MusicXml_Tests, chordDiagrams1) {
    musicXmlIoTest("testChordDiagrams1");
}
TEST_F(MusicXml_Tests, chordNoVoice) {
    musicXmlIoTestRef("testChordNoVoice");
}
TEST_F(MusicXml_Tests, chordSymbols) {
    musicXmlMscxExportTestRef("testChordSymbols");
}
TEST_F(MusicXml_Tests, chordSymbols2) {
    musicXmlImportTestRef("testChordSymbols2");
}
TEST_F(MusicXml_Tests, clefs1) {
    musicXmlIoTest("testClefs1");
}
TEST_F(MusicXml_Tests, clefs2) {
    musicXmlIoTest("testClefs2");
}
TEST_F(MusicXml_Tests, codaHBox) {
    musicXmlImportTestRef("testCodaHBox");
}
TEST_F(MusicXml_Tests, colorExport) {
    musicXmlMscxExportTestRef("testColorExport");
}
TEST_F(MusicXml_Tests, colors) {
    musicXmlIoTest("testColors");
}
TEST_F(MusicXml_Tests, completeMeasureRests) {
    musicXmlIoTest("testCompleteMeasureRests");
}
TEST_F(MusicXml_Tests, copyrightScale) {
    musicXmlImportTestRef("testCopyrightScale");
}
TEST_F(MusicXml_Tests, cueGraceNotes1) {
    musicXmlImportTestRef("testCueGraceNotes");
}
TEST_F(MusicXml_Tests, cueGraceNotes2) {
    musicXmlIoTestRef("testCueGraceNotes");
}
TEST_F(MusicXml_Tests, cueNotes) {
    musicXmlIoTest("testCueNotes");
}
TEST_F(MusicXml_Tests, cueNotes2) {
    musicXmlMscxExportTestRef("testCueNotes2");
}
TEST_F(MusicXml_Tests, cueNotes3) {
    musicXmlImportTestRef("testCueNotes3");
}
TEST_F(MusicXml_Tests, dalSegno) {
    musicXmlIoTest("testDalSegno");
}
TEST_F(MusicXml_Tests, dcalCoda) {
    // "D.C. al Coda" with <sound dacapo="yes"/> imports as a D.C. al Coda jump,
    // so the exported <sound tocoda> attribute becomes linked to the coda marker
    musicXmlIoTestRef("testDCalCoda");
}
TEST_F(MusicXml_Tests, dcalFine) {
    musicXmlIoTest("testDCalFine");
}
TEST_F(MusicXml_Tests, dcalFineNoInferTextType) {
    // Explicit <sound dacapo="yes"/> and <sound fine="yes"/> attributes must be
    // imported as Jump/Marker elements even when text type inference is disabled
    MScore::debugMode = true;

    setValue(PREF_IMPORT_MUSICXML_INFERTEXT, Val(false));

    MasterScore* score = readScore(XML_IO_DATA_DIR + "testDCalFine.xml");
    ASSERT_TRUE(score);

    const Jump* jump = nullptr;
    const Marker* marker = nullptr;
    for (const MeasureBase* mb = score->first(); mb; mb = mb->next()) {
        for (const EngravingItem* el : mb->el()) {
            if (el->isJump()) {
                jump = toJump(el);
            } else if (el->isMarker()) {
                marker = toMarker(el);
            }
        }
    }

    ASSERT_TRUE(jump);
    EXPECT_EQ(jump->jumpType(), JumpType::DC_AL_FINE);
    ASSERT_TRUE(marker);
    EXPECT_EQ(marker->markerType(), MarkerType::FINE);

    delete score;
}
TEST_F(MusicXml_Tests, directions1) {
    musicXmlIoTestRef("testDirections1");
}
TEST_F(MusicXml_Tests, directions2) {
    musicXmlIoTest("testDirections2");
}
TEST_F(MusicXml_Tests, displayStepOctave) {
    musicXmlMscxExportTestRef("testDisplayStepOctave");
}
TEST_F(MusicXml_Tests, divisionsDefinedTooLate1) {
    musicXmlIoTestRef("testDivsDefinedTooLate1");
}
TEST_F(MusicXml_Tests, divisionsDefinedTooLate2) {
    musicXmlIoTestRef("testDivsDefinedTooLate2");
}
TEST_F(MusicXml_Tests, divisionsDuration) {
    musicXmlIoTest("testDivisionsDuration");
}
TEST_F(MusicXml_Tests, doletOttavas) {
    musicXmlImportTestRef("testDoletOttavas");
}
TEST_F(MusicXml_Tests, doubleClefError) {
    musicXmlIoTestRef("testDoubleClefError");
}
TEST_F(MusicXml_Tests, drumset1) {
    musicXmlIoTest("testDrumset1");
}
TEST_F(MusicXml_Tests, drumset2) {
    musicXmlIoTest("testDrumset2");
}
TEST_F(MusicXml_Tests, dsalCoda) {
    musicXmlImportTestRef("testDSalCoda");
}
TEST_F(MusicXml_Tests, dsalCodaMisplaced) {
    musicXmlImportTestRef("testDSalCodaMisplaced");
}
TEST_F(MusicXml_Tests, durationLargeErrorMscx) {
    musicXmlImportTestRef("testDurationLargeError");
}
TEST_F(MusicXml_Tests, duplicateFermataOnGraceNote) {
    musicXmlImportTestRef("testDuplicateFermataOnGraceNote");
}
TEST_F(MusicXml_Tests, duplicateFermataOnGraceNoteAndMainNote) {
    musicXmlImportTestRef("testDuplicateFermataOnGraceNoteAndMainNote");
}
TEST_F(MusicXml_Tests, duplicateInstrChange) {
    musicXmlImportTestRef("testDuplicateInstrChange");
}
TEST_F(MusicXml_Tests, durationLargeErrorXml) {
    musicXmlIoTestRef("testDurationLargeError");
}
TEST_F(MusicXml_Tests, durationRoundingErrorMscx) {
    musicXmlImportTestRef("testDurationRoundingError");
}
TEST_F(MusicXml_Tests, durationRoundingErrorXml) {
    musicXmlIoTestRef("testDurationRoundingError");
}
TEST_F(MusicXml_Tests, dynamics1) {
    musicXmlIoTest("testDynamics1");
}
TEST_F(MusicXml_Tests, dynamics2) {
    musicXmlIoTest("testDynamics2");
}
TEST_F(MusicXml_Tests, dynamics3) {
    musicXmlIoTestRef("testDynamics3");
}
TEST_F(MusicXml_Tests, elision) {
    musicXmlImportTestRef("testElision");
}
TEST_F(MusicXml_Tests, emptyMeasure) {
    musicXmlIoTestRef("testEmptyMeasure");
}
TEST_F(MusicXml_Tests, emptyVoice1) {
    musicXmlIoTestRef("testEmptyVoice1");
}
TEST_F(MusicXml_Tests, excludeInvisibleElements) {
    musicXmlMscxExportTestRefInvisibleElements("testExcludeInvisibleElements");
}
TEST_F(MusicXml_Tests, excessHiddenStaves) {
    musicXmlImportTestRef("testExcessHiddenStaves");
}
TEST_F(MusicXml_Tests, extendedLyrics) {
    musicXmlIoTestRef("testExtendedLyrics");
}
TEST_F(MusicXml_Tests, figuredBass1) {
    musicXmlIoTest("testFiguredBass1");
}
TEST_F(MusicXml_Tests, figuredBass2) {
    musicXmlIoTest("testFiguredBass2");
}
TEST_F(MusicXml_Tests, figuredBass3) {
    musicXmlIoTest("testFiguredBass3");
}
TEST_F(MusicXml_Tests, figuredBassDivisions) {
    musicXmlIoTest("testFiguredBassDivisions");
}
TEST_F(MusicXml_Tests, finaleDynamics) {
    musicXmlImportTestRef("testFinaleDynamics");
}
TEST_F(MusicXml_Tests, finaleInstr) {
    musicXmlImportTestRef("testFinaleInstr");
}
TEST_F(MusicXml_Tests, finaleInstr2) {
    musicXmlImportTestRef("testFinaleInstr2");
}
TEST_F(MusicXml_Tests, finaleSystemObjects) {
    musicXmlImportTestRef("testFinaleSystemObjects");
}
TEST_F(MusicXml_Tests, formattedThings) {
    musicXmlIoTest("testFormattedThings");
}
TEST_F(MusicXml_Tests, fractionMinus) {
    musicXmlIoTestRef("testFractionMinus");
}
TEST_F(MusicXml_Tests, fractionPlus) {
    musicXmlIoTestRef("testFractionPlus");
}
TEST_F(MusicXml_Tests, fractionTicks) {
    musicXmlIoTestRef("testFractionTicks");
}
TEST_F(MusicXml_Tests, glissandoLines) {
    musicXmlIoTest("testGlissandoLines");
}
TEST_F(MusicXml_Tests, glissandoStyle) {
    musicXmlImportTestRef("testGlissandoStyle");
}
TEST_F(MusicXml_Tests, glissFall) {
    musicXmlImportTestRef("testGlissFall");
}
TEST_F(MusicXml_Tests, grace1) {
    musicXmlIoTest("testGrace1");
}
TEST_F(MusicXml_Tests, grace2) {
    musicXmlIoTest("testGrace2");
}
TEST_F(MusicXml_Tests, grace3) {
    musicXmlIoTest("testGrace3");
}
TEST_F(MusicXml_Tests, graceAfter1) {
    musicXmlIoTest("testGraceAfter1");
}
TEST_F(MusicXml_Tests, graceAfter2) {
    musicXmlIoTest("testGraceAfter2");
}
TEST_F(MusicXml_Tests, graceAfter3) {
    musicXmlIoTest("testGraceAfter3");
}
TEST_F(MusicXml_Tests, DISABLED_graceAfter4) {
    musicXmlIoTest("testGraceAfter4");
}
TEST_F(MusicXml_Tests, graceFermata) {
    musicXmlIoTest("testGraceFermata");
}
TEST_F(MusicXml_Tests, groupTime) {
    musicXmlIoTest("testGroupTime");
}
TEST_F(MusicXml_Tests, groupTime2) {
    musicXmlIoTest("testGroupTime2");
}
TEST_F(MusicXml_Tests, guitarBends) {
    musicXmlMscxExportTestRef("testGuitarBends");
}
TEST_F(MusicXml_Tests, hammerPull) {
    musicXmlIoTest("testHammerPull");
}
TEST_F(MusicXml_Tests, harpPedals) {
    musicXmlMscxExportTestRef("testHarpPedals");
}
TEST_F(MusicXml_Tests, hairpinDynamics) {
    musicXmlMscxExportTestRef("testHairpinDynamics");
}
TEST_F(MusicXml_Tests, handbells1) {
    musicXmlIoTest("testHandbells1");
}
TEST_F(MusicXml_Tests, handbells2) {
    musicXmlIoTest("testHandbells2");
}
TEST_F(MusicXml_Tests, harmony1) {
    musicXmlIoTest("testHarmony1");
}
TEST_F(MusicXml_Tests, harmony2) {
    musicXmlIoTest("testHarmony2");
}
TEST_F(MusicXml_Tests, harmony3) {
    musicXmlIoTest("testHarmony3");
}
TEST_F(MusicXml_Tests, harmony4) {
    musicXmlIoTest("testHarmony4");
}
TEST_F(MusicXml_Tests, harmony5) {
    musicXmlIoTest("testHarmony5"); // chordnames without chordrest
}
TEST_F(MusicXml_Tests, harmony6) {
    musicXmlMscxExportTestRef("testHarmony6");
}
TEST_F(MusicXml_Tests, harmony7) {
    musicXmlMscxExportTestRef("testHarmony7");
}
TEST_F(MusicXml_Tests, harmony8) {
    musicXmlIoTest("testHarmony8");
}
TEST_F(MusicXml_Tests, harmony9) {
    musicXmlIoTest("testHarmony9"); // chordnames without chordrest
}
TEST_F(MusicXml_Tests, harmonMutes) {
    musicXmlIoTest("testHarmonMutes");
}
TEST_F(MusicXml_Tests, hello) {
    musicXmlIoTest("testHello");
}
TEST_F(MusicXml_Tests, helloReadCompr) {
    musicXmlReadTestCompr("testHello");
}
TEST_F(MusicXml_Tests, helloReadWriteCompr) {
    musicXmlReadWriteTestCompr("testHello");
}
TEST_F(MusicXml_Tests, holes) {
    musicXmlIoTest("testHoles");
}
TEST_F(MusicXml_Tests, implicitMeasure1) {
    musicXmlIoTest("testImplicitMeasure1");
}
TEST_F(MusicXml_Tests, importDrums) {
    musicXmlImportTestRef("testImportDrums");
}
TEST_F(MusicXml_Tests, importDrums2) {
    musicXmlImportTestRef("testImportDrums2");
}
TEST_F(MusicXml_Tests, incompleteTuplet) {
    musicXmlIoTestRef("testIncompleteTuplet");
}
TEST_F(MusicXml_Tests, incorrectMidiProgram) {
    musicXmlIoTestRef("testIncorrectMidiProgram");
}
TEST_F(MusicXml_Tests, invisibleNotations1) {
    musicXmlIoTest("testInvisibleNotations1");
}
TEST_F(MusicXml_Tests, invisibleNotations2) {
    musicXmlIoTest("testInvisibleNotations2");
}
TEST_F(MusicXml_Tests, incorrectStaffNumber1) {
    musicXmlIoTestRef("testIncorrectStaffNumber1");
}
TEST_F(MusicXml_Tests, incorrectStaffNumber2) {
    musicXmlIoTestRef("testIncorrectStaffNumber2");
}
TEST_F(MusicXml_Tests, DISABLED_EXCEPT_ON_LINUX(inferredCredits1)) {
    musicXmlImportTestRef("testInferredCredits1");
}
TEST_F(MusicXml_Tests, DISABLED_EXCEPT_ON_LINUX(inferredCredits2)) {
    musicXmlImportTestRef("testInferredCredits2");
}
TEST_F(MusicXml_Tests, inferCodaII) {
    musicXmlImportTestRef("testInferCodaII");
}
TEST_F(MusicXml_Tests, inferredDynamicRange) {
    musicXmlImportTestRef("testInferredDynamicRange");
}
TEST_F(MusicXml_Tests, inferSegnoII) {
    musicXmlImportTestRef("testInferSegnoII");
}
TEST_F(MusicXml_Tests, inferFraction) {
    musicXmlImportTestRef("testInferFraction");
}
TEST_F(MusicXml_Tests, localTimesig1) {
    musicXmlMscxExportTestRef("testLocalTimesig1");
}
TEST_F(MusicXml_Tests, localTimesig2) {
    musicXmlMscxExportTestRef("testLocalTimesig2");
}
TEST_F(MusicXml_Tests, localTimesig3) {
    musicXmlMscxExportTestRef("testLocalTimesig3");
}
TEST_F(MusicXml_Tests, localTimesig4) {
    musicXmlMscxExportTestRef("testLocalTimesig4");
}
TEST_F(MusicXml_Tests, localTimesig5) {
    musicXmlMscxExportTestRef("testLocalTimesig5");
}
TEST_F(MusicXml_Tests, localTimesig6) {
    musicXmlMscxExportTestRef("testLocalTimesig6");
}
TEST_F(MusicXml_Tests, localTimesig8) {
    musicXmlMscxExportTestRef("testLocalTimesig8");
}
TEST_F(MusicXml_Tests, localTimesig9) {
    musicXmlMscxExportTestRef("testLocalTimesig9");
}
TEST_F(MusicXml_Tests, localTimesig10) {
    musicXmlMscxExportTestRef("testLocalTimesig10");
}
TEST_F(MusicXml_Tests, localTimesig11) {
    musicXmlMscxExportTestRef("testLocalTimesig11");
}
TEST_F(MusicXml_Tests, localTimesig12) {
    musicXmlMscxExportTestRef("testLocalTimesig12");
}
TEST_F(MusicXml_Tests, localTimesig14) {
    musicXmlMscxExportTestRef("testLocalTimesig14");
}
TEST_F(MusicXml_Tests, inferredFingerings) {
    musicXmlImportTestRef("testInferredFingerings");
}
TEST_F(MusicXml_Tests, inferredCrescLines) {
    musicXmlImportTestRef("testInferredCrescLines");
}
TEST_F(MusicXml_Tests, inferredDynamicsExpression) {
    musicXmlImportTestRef("testInferredDynamicsExpression");
}
TEST_F(MusicXml_Tests, inferredRights) {
    musicXmlImportTestRef("testInferredRights");
}
TEST_F(MusicXml_Tests, inferredTechnique) {
#if defined(__GNUC__) && __GNUC__ == 14
    GTEST_SKIP() << "Failed with gcc14";
#else
    musicXmlImportTestRef("testInferredTechnique");
#endif
}
TEST_F(MusicXml_Tests, inferredTempoText) {
    musicXmlImportTestRef("testInferredTempoText");
}
TEST_F(MusicXml_Tests, inferredTempoText2) {
    musicXmlImportTestRef("testInferredTempoText2");
}
TEST_F(MusicXml_Tests, inferredCrescLines2) {
    musicXmlImportTestRef("testInferredCrescLines2");
}
TEST_F(MusicXml_Tests, inferredPercStemDir) {
    musicXmlImportTestRef("testInferredPercStemDir");
}
TEST_F(MusicXml_Tests, instrumentChangeMIDIportExport) {
    musicXmlMscxExportTestRef("testInstrumentChangeMIDIportExport");
}
TEST_F(MusicXml_Tests, instrumentSound) {
    musicXmlIoTestRef("testInstrumentSound");
}
TEST_F(MusicXml_Tests, instrImport) {
    musicXmlImportTestRef("testInstrImport");
}
TEST_F(MusicXml_Tests, invalidLayout) {
    musicXmlMscxExportTestRef("testInvalidLayout");
}
TEST_F(MusicXml_Tests, invalidTimesig) {
    musicXmlIoTestRef("testInvalidTimesig");
}
TEST_F(MusicXml_Tests, invisibleElements) {
    musicXmlIoTest("testInvisibleElements");
}
TEST_F(MusicXml_Tests, invisibleNote) {
    musicXmlMscxExportTestRef("testInvisibleNote");
}
TEST_F(MusicXml_Tests, invisibleTempo) {
    musicXmlIoTest("testInvisibleTempo");
}
TEST_F(MusicXml_Tests, keysig1) {
    musicXmlIoTest("testKeysig1");
}
TEST_F(MusicXml_Tests, keysig2) {
    musicXmlIoTest("testKeysig2");
}
TEST_F(MusicXml_Tests, DISABLED_EXCEPT_ON_LINUX(layout)) {
    musicXmlIoTest("testLayout", true);
}
TEST_F(MusicXml_Tests, lessWhiteSpace) {
    musicXmlIoTestRef("testLessWhiteSpace");
}
TEST_F(MusicXml_Tests, lines1) {
    musicXmlIoTest("testLines1");
}
TEST_F(MusicXml_Tests, lines2) {
    musicXmlIoTest("testLines2");
}
TEST_F(MusicXml_Tests, lines3) {
    musicXmlIoTest("testLines3");
}
TEST_F(MusicXml_Tests, lines4) {
    musicXmlIoTest("testLines4");
}
TEST_F(MusicXml_Tests, lineDetails) {
    musicXmlIoTest("testLineDetails");
}
TEST_F(MusicXml_Tests, lyricBracket) {
    musicXmlImportTestRef("testLyricBracket");
}
TEST_F(MusicXml_Tests, lyricColor) {
    musicXmlIoTest("testLyricColor");
}
TEST_F(MusicXml_Tests, lyricVisibility) {
    musicXmlImportTestRef("testLyricVisibility");
}
TEST_F(MusicXml_Tests, lyricPos) {
    musicXmlImportTestRef("testLyricPos");
}
TEST_F(MusicXml_Tests, lyrics1) {
    musicXmlIoTestRef("testLyrics1");
}
TEST_F(MusicXml_Tests, lyricExtension1) {
    musicXmlIoTest("testLyricExtensions");
}
TEST_F(MusicXml_Tests, lyricExtension2) {
    musicXmlImportTestRef("testLyricExtensions");
}
TEST_F(MusicXml_Tests, lyricExtension3) {
    musicXmlIoTest("testLyricExtension2");
}
TEST_F(MusicXml_Tests, lyricExtension4) {
    musicXmlImportTestRef("testLyricExtension2");
}
TEST_F(MusicXml_Tests, lyricsNorwegianOSlash) {
    musicXmlImportTestRef("testLyricsNorwegianOSlash");
}
TEST_F(MusicXml_Tests, lyricsVoice2a) {
    musicXmlIoTest("testLyricsVoice2a");
}
TEST_F(MusicXml_Tests, lyricsVoice2b) {
    musicXmlIoTestRef("testLyricsVoice2b");
}
TEST_F(MusicXml_Tests, maxNumberLevel) {
    musicXmlMscxExportTestRef("testMaxNumberLevel");
}
TEST_F(MusicXml_Tests, measureLength) {
    musicXmlIoTestRef("testMeasureLength");
}
TEST_F(MusicXml_Tests, measureNumbers) {
    musicXmlIoTest("testMeasureNumbers");
}
TEST_F(MusicXml_Tests, measureNumberOffset) {
    musicXmlIoTest("testMeasureNumberOffset");
}
TEST_F(MusicXml_Tests, measureRepeats1) {
    musicXmlIoTestRef("testMeasureRepeats1");
}
TEST_F(MusicXml_Tests, DISABLED_measureRepeats2) {
    musicXmlIoTestRef("testMeasureRepeats2");
}
TEST_F(MusicXml_Tests, measureRepeats3) {
    musicXmlIoTest("testMeasureRepeats3");
}
TEST_F(MusicXml_Tests, measureStyleSlash) {
    musicXmlImportTestRef("testMeasureStyleSlash");
}
TEST_F(MusicXml_Tests, midiPortExport) {
    musicXmlMscxExportTestRef("testMidiPortExport");
}
TEST_F(MusicXml_Tests, ms3KitAndPerc) {
    musicXmlImportTestRef("testMS3KitAndPerc");
}
TEST_F(MusicXml_Tests, multiInstrumentPart1) {
    musicXmlIoTest("testMultiInstrumentPart1");
}
TEST_F(MusicXml_Tests, multiInstrumentPart2) {
    musicXmlIoTest("testMultiInstrumentPart2");
}
TEST_F(MusicXml_Tests, multiInstrumentPart3) {
    musicXmlMscxExportTestRef("testMultiInstrumentPart3");
}
TEST_F(MusicXml_Tests, multiMeasureRest1) {
    musicXmlIoTestRef("testMultiMeasureRest1");
}
TEST_F(MusicXml_Tests, multiMeasureRest2) {
    musicXmlIoTestRef("testMultiMeasureRest2");
}
TEST_F(MusicXml_Tests, multiMeasureRest3) {
    musicXmlIoTestRef("testMultiMeasureRest3");
}
TEST_F(MusicXml_Tests, multiMeasureRest4) {
    musicXmlIoTestRef("testMultiMeasureRest4");
}
TEST_F(MusicXml_Tests, multipleNotations) {
    musicXmlIoTestRef("testMultipleNotations");
}
TEST_F(MusicXml_Tests, namedNoteheads) {
    musicXmlImportTestRef("testNamedNoteheads");
}
TEST_F(MusicXml_Tests, namedNoteheadsPercussion) {
    musicXmlImportTestRef("testNamedNoteheadsPercussion");
}
TEST_F(MusicXml_Tests, negativeOffset) {
    musicXmlImportTestRef("testNegativeOffset");
}
TEST_F(MusicXml_Tests, negativeOctave) {
    musicXmlMscxExportTestRef("testNegativeOctave");
}
TEST_F(MusicXml_Tests, nonStandardKeySig1) {
    musicXmlIoTest("testNonStandardKeySig1");
}
TEST_F(MusicXml_Tests, nonStandardKeySig2) {
    musicXmlIoTest("testNonStandardKeySig2");
}
TEST_F(MusicXml_Tests, nonStandardKeySig3) {
    musicXmlIoTest("testNonStandardKeySig3");
}
TEST_F(MusicXml_Tests, nonUniqueThings) {
    musicXmlIoTestRef("testNonUniqueThings");
}
TEST_F(MusicXml_Tests, noteAttributes1) {
    musicXmlIoTest("testNoteAttributes1");
}
TEST_F(MusicXml_Tests, noteAttributes2Import) {
    musicXmlImportTestRef("testNoteAttributes2");
}
TEST_F(MusicXml_Tests, noteAttributes2io) {
    musicXmlIoTestRef("testNoteAttributes2");
}
TEST_F(MusicXml_Tests, noteAttributes3) {
    musicXmlIoTest("testNoteAttributes3");
}
TEST_F(MusicXml_Tests, noteColor) {
    musicXmlIoTest("testNoteColor");
}
TEST_F(MusicXml_Tests, noteDynamics) {
    musicXmlImportTestRef("testNoteDynamics");
}
TEST_F(MusicXml_Tests, noteheadNames) {
    musicXmlIoTest("testNoteheadNames");
}
TEST_F(MusicXml_Tests, noteheadParentheses) {
    musicXmlIoTest("testNoteheadParentheses");
}
TEST_F(MusicXml_Tests, noteheads) {
    musicXmlIoTest("testNoteheads");
}
TEST_F(MusicXml_Tests, noteheads2) {
    musicXmlMscxExportTestRef("testNoteheads2");
}
TEST_F(MusicXml_Tests, noteheadsFilled) {
    musicXmlIoTest("testNoteheadsFilled");
}
TEST_F(MusicXml_Tests, notesRests1) {
    musicXmlIoTest("testNotesRests1");
}
TEST_F(MusicXml_Tests, notesRests2) {
    musicXmlIoTest("testNotesRests2");
}
TEST_F(MusicXml_Tests, numberedLyrics) {
    musicXmlIoTestRef("testNumberedLyrics");
}
TEST_F(MusicXml_Tests, numerals) {
    musicXmlIoTest("testNumerals");
}
TEST_F(MusicXml_Tests, octaveShiftPartTime)
{
    std::unique_ptr<MasterScore> score(readScore(XML_IO_DATA_DIR + "testOctaveShiftPartTime.xml"));
    ASSERT_TRUE(score);
    ASSERT_TRUE(score->firstMeasure());
    Measure* measure = score->firstMeasure()->nextMeasure();
    ASSERT_TRUE(measure);

    // Part 1 makes the preceding score measure an eighth longer than part 2.
    // The sixth note must still be shifted; the last two must be unshifted.
    const int expectedPitches[] = { 60, 62, 64, 65, 67, 69, 83, 84 };
    Fraction tick = measure->tick();
    for (int pitch : expectedPitches) {
        const Chord* chord = measure->findChord(tick, VOICES);
        ASSERT_TRUE(chord);
        ASSERT_EQ(chord->notes().size(), 1);
        EXPECT_EQ(chord->notes().front()->pitch(), pitch);
        tick += Fraction(1, 8);
    }
}

TEST_F(MusicXml_Tests, octaveShift) {
    musicXmlIoTest("testOctaveShift");
}
TEST_F(MusicXml_Tests, ornaments) {
    musicXmlIoTest("testOrnaments");
}
TEST_F(MusicXml_Tests, otherNotationNoSmufl) {
    musicXmlImportTestRef("testOtherNotationNoSmufl");
}
TEST_F(MusicXml_Tests, overlappingSpanners) {
    musicXmlIoTest("testOverlappingSpanners");
}
TEST_F(MusicXml_Tests, pageNumbers1) {
    musicXmlMscxExportTestRefBreaks("testPageNumbers1");
}
TEST_F(MusicXml_Tests, pageNumbers2) {
    musicXmlMscxExportTestRefBreaks("testPageNumbers2");
}
TEST_F(MusicXml_Tests, pageNumbers3) {
    musicXmlMscxExportTestRefBreaks("testPageNumbers3");
}
TEST_F(MusicXml_Tests, pageNumbers4) {
    musicXmlMscxExportTestRefBreaks("testPageNumbers4");
}
TEST_F(MusicXml_Tests, pageNumbers5) {
    musicXmlMscxExportTestRefBreaks("testPageNumbers5");
}
TEST_F(MusicXml_Tests, partNames) {
    musicXmlImportTestRef("testPartNames");
}
TEST_F(MusicXml_Tests, partNames2) {
    musicXmlIoTest("testPartNames2");
}
TEST_F(MusicXml_Tests, pedalChanges) {
    musicXmlIoTest("testPedalChanges");
}
TEST_F(MusicXml_Tests, pedalChangesBroken) {
    musicXmlImportTestRef("testPedalChangesBroken");
}
TEST_F(MusicXml_Tests, pedalStyles) {
    musicXmlIoTest("testPedalStyles");
}
TEST_F(MusicXml_Tests, placementDefaults) {
    musicXmlImportTestRef("testPlacementDefaults");
}
TEST_F(MusicXml_Tests, playtech) {
    musicXmlIoTest("testPlaytech");
}
TEST_F(MusicXml_Tests, polychord) {
    musicXmlIoTest("testPolychords");
}
TEST_F(MusicXml_Tests, printSpacingNo) {
    musicXmlIoTestRef("testPrintSpacingNo");
}
TEST_F(MusicXml_Tests, placementOffsetDefaults) {
    musicXmlImportTestRef("testPlacementOffsetDefaults");
}
TEST_F(MusicXml_Tests, repeatCounts) {
    musicXmlIoTest("testRepeatCounts");
}
TEST_F(MusicXml_Tests, repeatSingleMeasure) {
    musicXmlIoTest("testRepeatSingleMeasure");
}
TEST_F(MusicXml_Tests, restNotations) {
    musicXmlIoTestRef("testRestNotations");
}
TEST_F(MusicXml_Tests, restsNoType) {
    musicXmlIoTestRef("testRestsNoType");
}
TEST_F(MusicXml_Tests, restsTypeWhole) {
    musicXmlIoTestRef("testRestsTypeWhole");
}
TEST_F(MusicXml_Tests, secondVoiceMelismata) {
    musicXmlImportTestRef("testSecondVoiceMelismata");
}
TEST_F(MusicXml_Tests, sibMetronomeMarks) {
    musicXmlImportTestRef("testSibMetronomeMarks");
}
TEST_F(MusicXml_Tests, sibOttavas) {
    musicXmlImportTestRef("testSibOttavas");
}
TEST_F(MusicXml_Tests, sibRitLine) {
    musicXmlImportTestRef("testSibRitLine");
}
TEST_F(MusicXml_Tests, slurTieDirection) {
    musicXmlIoTest("testSlurTieDirection");
}
TEST_F(MusicXml_Tests, slurTieLineStyle) {
    musicXmlIoTest("testSlurTieLineStyle");
}
TEST_F(MusicXml_Tests, slurs) {
    musicXmlIoTest("testSlurs");
}
TEST_F(MusicXml_Tests, slurs2) {
    musicXmlIoTest("testSlurs2");
}
TEST_F(MusicXml_Tests, sound1) {
    musicXmlIoTestRef("testSound1");
}
TEST_F(MusicXml_Tests, sound2) {
    musicXmlIoTestRef("testSound2");
}
TEST_F(MusicXml_Tests, specialCharacters) {
    musicXmlIoTest("testSpecialCharacters");
}
TEST_F(MusicXml_Tests, stackedHarm) {
    musicXmlMscxExportTestRef("testStackedHarm");
}
TEST_F(MusicXml_Tests, staffEmptiness) {
    musicXmlImportTestRef("testStaffEmptiness");
}
TEST_F(MusicXml_Tests, staffSize) {
    musicXmlIoTest("testStaffSize");
}
TEST_F(MusicXml_Tests, staffTwoKeySigs) {
    musicXmlIoTest("testStaffTwoKeySigs");
}
TEST_F(MusicXml_Tests, sticking) {
    musicXmlImportTestRef("testSticking");
}
TEST_F(MusicXml_Tests, stickingLyrics) {
    musicXmlImportTestRef("testStickingLyrics");
}
TEST_F(MusicXml_Tests, stringData) {
    musicXmlIoTest("testStringData");
}
TEST_F(MusicXml_Tests, stringMute) {
    musicXmlImportTestRef("testStringmute");
}
TEST_F(MusicXml_Tests, stringVoiceName) {
    musicXmlIoTestRef("testStringVoiceName");
}
TEST_F(MusicXml_Tests, swing) {
    musicXmlIoTest("testSwing");
}
TEST_F(MusicXml_Tests, systemBrackets1) {
    musicXmlIoTest("testSystemBrackets1");
}
TEST_F(MusicXml_Tests, systemBrackets2) {
    musicXmlIoTest("testSystemBrackets2");
}
TEST_F(MusicXml_Tests, systemBrackets3) {
    musicXmlImportTestRef("testSystemBrackets3");
}
TEST_F(MusicXml_Tests, systemBrackets4) {
    musicXmlIoTest("testSystemBrackets1");
}
TEST_F(MusicXml_Tests, systemBrackets5) {
    musicXmlIoTest("testSystemBrackets1");
}
TEST_F(MusicXml_Tests, systemDirection) {
    musicXmlIoTest("testSystemDirection");
}
TEST_F(MusicXml_Tests, DISABLED_EXCEPT_ON_LINUX(systemDistance)) {
    musicXmlMscxExportTestRef("testSystemDistance", true);
}
TEST_F(MusicXml_Tests, DISABLED_EXCEPT_ON_LINUX(systemDividers)) {
    musicXmlIoTest("testSystemDividers", true);
}
TEST_F(MusicXml_Tests, systemObjectStaves) {
    musicXmlImportTestRef("testSystemObjectStaves");
}
TEST_F(MusicXml_Tests, tablature1) {
    musicXmlIoTest("testTablature1");
}
TEST_F(MusicXml_Tests, tablature2) {
    musicXmlIoTest("testTablature2");
}
TEST_F(MusicXml_Tests, tablature3) {
    musicXmlIoTest("testTablature3");
}
TEST_F(MusicXml_Tests, tablature4) {
    musicXmlIoTest("testTablature4");
}
TEST_F(MusicXml_Tests, tablature5) {
    musicXmlIoTestRef("testTablature5");
}
TEST_F(MusicXml_Tests, tablature6) {
    musicXmlMscxExportTestRef("testTabs");
}
TEST_F(MusicXml_Tests, tapping) {
    musicXmlIoTest("testTapping");
}
TEST_F(MusicXml_Tests, tboxAboveBelow1) {
    musicXmlMscxExportTestRef("testTboxAboveBelow1");
}
TEST_F(MusicXml_Tests, tboxAboveBelow2) {
    musicXmlMscxExportTestRef("testTboxAboveBelow2");
}
TEST_F(MusicXml_Tests, tboxAboveBelow3) {
    musicXmlMscxExportTestRef("testTboxAboveBelow3");
}
TEST_F(MusicXml_Tests, tboxMultiPage1) {
    musicXmlMscxExportTestRef("testTboxMultiPage1");
}
TEST_F(MusicXml_Tests, tboxVbox1) {
    musicXmlMscxExportTestRef("testTboxVbox1");
}
TEST_F(MusicXml_Tests, tboxWords1) {
    musicXmlMscxExportTestRef("testTboxWords1");
}
TEST_F(MusicXml_Tests, tempo1) {
    musicXmlIoTest("testTempo1");
}
TEST_F(MusicXml_Tests, tempo2) {
    musicXmlIoTestRef("testTempo2");
}
TEST_F(MusicXml_Tests, tempo3) {
    musicXmlIoTestRef("testTempo3");
}
TEST_F(MusicXml_Tests, tempo4) {
    musicXmlIoTestRef("testTempo4");
}
TEST_F(MusicXml_Tests, metronome) {
    musicXmlIoTest("testMetronome");
}
TEST_F(MusicXml_Tests, tempo5) {
    musicXmlIoTest("testTempo5");
}
TEST_F(MusicXml_Tests, tempo6) {
    musicXmlIoTest("testTempo6");
}
TEST_F(MusicXml_Tests, tempoLineFermata) {
    musicXmlImportTestRef("testTempoLineFermata");
}
TEST_F(MusicXml_Tests, tempoOverlap) {
    musicXmlIoTestRef("testTempoOverlap");
}
TEST_F(MusicXml_Tests, tempoPrecision) {
    musicXmlMscxExportTestRef("testTempoPrecision");
}
TEST_F(MusicXml_Tests, tempoTextSpace1) {
    musicXmlImportTestRef("testTempoTextSpace1");
}
TEST_F(MusicXml_Tests, tempoTextSpace2) {
    musicXmlImportTestRef("testTempoTextSpace2");
}
TEST_F(MusicXml_Tests, textLines) {
    musicXmlMscxExportTestRef("testTextLines");
}
TEST_F(MusicXml_Tests, testTextOrder) {
    musicXmlImportTestRef("testTextOrder");
}
TEST_F(MusicXml_Tests, textQuirkInference) {
    musicXmlImportTestRef("testTextQuirkInference");
}
TEST_F(MusicXml_Tests, tieTied) {
    musicXmlIoTestRef("testTieTied");
}
TEST_F(MusicXml_Tests, importTie1) {
    musicXmlImportTestRef("importTie1");
}
TEST_F(MusicXml_Tests, importTie2) {
    // Finale ties to different voices
    musicXmlImportTestRef("importTie2");
}
TEST_F(MusicXml_Tests, importTie3) {
    // Dolet6 ties to different voices & staves
    musicXmlImportTestRef("importTie3");
}
TEST_F(MusicXml_Tests, importTie4) {
    // Dolet8 ties to different voices & staves
    musicXmlImportTestRef("importTie4");
}
TEST_F(MusicXml_Tests, importTie5) {
    musicXmlIoTest("importTie5");
}
TEST_F(MusicXml_Tests, timesig1) {
    musicXmlIoTest("testTimesig1");
}
TEST_F(MusicXml_Tests, timesig3) {
    musicXmlIoTest("testTimesig3");
}
TEST_F(MusicXml_Tests, timesig4) {
    musicXmlIoTest("testTimesig4");
}
TEST_F(MusicXml_Tests, timesig5) {
    musicXmlMscxExportTestRef("testTimesig5");
}
TEST_F(MusicXml_Tests, timeTick) {
    musicXmlImportTestRef("testTimeTick");
}
TEST_F(MusicXml_Tests, timeTickExport) {
    musicXmlMscxExportTestRef("testTimeTickExport");
}
TEST_F(MusicXml_Tests, titleSwapMu) {
    musicXmlImportTestRef("testTitleSwapMu");
}
TEST_F(MusicXml_Tests, titleSwapSib) {
    musicXmlImportTestRef("testTitleSwapSib");
}
TEST_F(MusicXml_Tests, trackHandling) {
    musicXmlIoTest("testTrackHandling");
}
TEST_F(MusicXml_Tests, tremolo) {
    musicXmlIoTest("testTremolo");
}
TEST_F(MusicXml_Tests, trills) {
    musicXmlMscxExportTestRef("testTrills");
}
TEST_F(MusicXml_Tests, tuplets1) {
    musicXmlIoTestRef("testTuplets1");
}
TEST_F(MusicXml_Tests, tuplets2) {
    musicXmlIoTestRef("testTuplets2");
}
TEST_F(MusicXml_Tests, tuplets3) {
    musicXmlIoTestRef("testTuplets3");
}
TEST_F(MusicXml_Tests, tuplets4) {
    musicXmlIoTest("testTuplets4");
}
TEST_F(MusicXml_Tests, tuplets5) {
    musicXmlIoTestRef("testTuplets5");
}
TEST_F(MusicXml_Tests, tuplets6) {
    musicXmlIoTestRef("testTuplets6");
}
TEST_F(MusicXml_Tests, tuplets7) {
    musicXmlIoTest("testTuplets7");
}
TEST_F(MusicXml_Tests, tuplets8) {
    musicXmlMscxExportTestRef("testTuplets8");
}
TEST_F(MusicXml_Tests, tuplets9) {
    musicXmlIoTest("testTuplets9");
}
TEST_F(MusicXml_Tests, tupletTie) {
    musicXmlImportTestRef("testTupletTie");
}
TEST_F(MusicXml_Tests, twoNoteTremoloTuplet) {
    musicXmlIoTest("testTwoNoteTremoloTuplet");
}
TEST_F(MusicXml_Tests, uninitializedDivisions) {
    musicXmlIoTestRef("testUninitializedDivisions");
}
TEST_F(MusicXml_Tests, unnecessaryBarlines) {
    musicXmlImportTestRef("testUnnecessaryBarlines");
}
TEST_F(MusicXml_Tests, unusualDurations) {
    musicXmlIoTestRef("testUnusualDurations");
}
TEST_F(MusicXml_Tests, unterminatedTies) {
    musicXmlImportTestRef("testUnterminatedTies");
}
TEST_F(MusicXml_Tests, virtualInstruments) {
    musicXmlIoTestRef("testVirtualInstruments");
}
TEST_F(MusicXml_Tests, voiceMapper1) {
    musicXmlIoTestRef("testVoiceMapper1");
}
TEST_F(MusicXml_Tests, voiceMapper2) {
    musicXmlIoTestRef("testVoiceMapper2");
}
TEST_F(MusicXml_Tests, voiceMapper3) {
    musicXmlIoTestRef("testVoiceMapper3");
}
TEST_F(MusicXml_Tests, voicePiano1) {
    musicXmlIoTest("testVoicePiano1");
}
TEST_F(MusicXml_Tests, volta1) {
    musicXmlIoTest("testVolta1");
}
TEST_F(MusicXml_Tests, volta2) {
    musicXmlIoTest("testVolta2");
}
TEST_F(MusicXml_Tests, voltaHiding1) {
    musicXmlImportTestRef("testVoltaHiding");
}
TEST_F(MusicXml_Tests, voltaHiding2) {
    musicXmlIoTestRef("testVoltaHiding");
}
TEST_F(MusicXml_Tests, wedgeOffset) {
    musicXmlImportTestRef("testWedgeOffset");
}
TEST_F(MusicXml_Tests, wedgeCR) {
    musicXmlMscxExportTestRef("testWedgeCR");
}
TEST_F(MusicXml_Tests, wedge1) {
    musicXmlIoTest("testWedge1");
}
TEST_F(MusicXml_Tests, wedge2) {
    musicXmlIoTest("testWedge2");
}
TEST_F(MusicXml_Tests, wedge3) {
    musicXmlIoTest("testWedge3");
}
TEST_F(MusicXml_Tests, wedge4) {
    musicXmlMscxExportTestRef("testWedge4");
}
TEST_F(MusicXml_Tests, wedge5) {
    musicXmlIoTestRef("testWedge5");
}
TEST_F(MusicXml_Tests, words1) {
    musicXmlIoTest("testWords1");
}
TEST_F(MusicXml_Tests, words2) {
    musicXmlIoTest("testWords2");
}
TEST_F(MusicXml_Tests, hiddenStaves)
{
    muse::io::path_t fileName = String::fromUtf8("testHiddenStaves.xml");
    MasterScore* score = readScore(XML_IO_DATA_DIR + fileName);

    EXPECT_EQ(score->style().value(Sid::hideEmptyStaves).toBool(), true);
}

//---------------------------------------------------------
//   importWithErrors
//   a file, which is imported with errors, is not loaded until the user agrees to load it anyway
//---------------------------------------------------------

//! NOTE The duration of the note has an element inside, which the import cannot read
static const ByteArray XML_WITH_ERRORS(
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<score-partwise version=\"4.0\">\n"
    "  <part-list><score-part id=\"P1\"><part-name>Music</part-name></score-part></part-list>\n"
    "  <part id=\"P1\">\n"
    "    <measure number=\"1\">\n"
    "      <attributes><divisions>1</divisions></attributes>\n"
    "      <note><pitch><step>C</step><octave>4</octave></pitch><duration>4<foo/></duration><type>whole</type></note>\n"
    "    </measure>\n"
    "  </part>\n"
    "</score-partwise>\n");

static Ret importXmlWithErrors(bool forceMode)
{
    // The errors are reported to the user only when there is one
    MScore::noGui = false;

    MasterScore* score = compat::ScoreAccess::createMasterScoreWithBaseStyle(muse::modularity::globalCtx());
    Ret ret = importMusicXmlfromBuffer(score, u"errors.xml", XML_WITH_ERRORS, forceMode);
    delete score;

    MScore::noGui = true;

    return ret;
}

TEST_F(MusicXml_Tests, importWithErrors_NotForced_ReportsTheErrors) {
    Ret ret = importXmlWithErrors(/*forceMode*/ false);

    EXPECT_EQ(ret.code(), int(Err::FileCorrupted));

    //! The errors are the details, the message for the user is up to the caller
    EXPECT_NE(ret.text().find("expected token type and name ‘EndElement note’"), std::string::npos);
}

TEST_F(MusicXml_Tests, importWithErrors_Forced_Imports) {
    Ret ret = importXmlWithErrors(/*forceMode*/ true);

    EXPECT_TRUE(ret);
}
