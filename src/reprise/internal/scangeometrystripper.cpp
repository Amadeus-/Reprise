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

#include "scangeometrystripper.h"

#include <memory>
#include <vector>
#include <utility>

#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QRegularExpression>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include "global/log.h"
#include "global/io/path.h"
#include "global/types/bytearray.h"
#include "global/serialization/zipreader.h"

using namespace mu::reprise;

namespace {
//! Lightweight in-memory MusicXML node. A pull-parser (QXmlStreamReader) cannot look ahead -- but this transform must
//! inject <work> at the TOP of the document after seeing <credit>s near the BOTTOM, de-duplicate the title credits, and
//! drop a <print>/<defaults> only AFTER discovering it is empty once its geometry children are removed. So we parse into
//! this tiny tree, mutate it, then re-serialize with QXmlStreamWriter. Text nodes are kept VERBATIM (whitespace
//! included) so every musical and textual value survives byte-for-byte and the output keeps the source's pretty-printing.
struct XmlNode
{
    enum Kind { Element, Text };

    Kind kind = Element;
    QString name;                                       // element name (Kind == Element)
    QString text;                                       // character data (Kind == Text)
    std::vector<std::pair<QString, QString> > attrs;    // ordered attribute (name, value) pairs
    std::vector<std::unique_ptr<XmlNode> > kids;
};

//! Position attributes stripped from EVERY element EXCEPT credits: absolute/relative scan coordinates. (Credits keep
//! their position so MuseScore's title-frame placement/alignment logic -- which buckets credits into the page header by
//! default-y and aligns them by default-x -- still works; see the credit handling in stripBytes.)
static bool isPositionAttr(const QString& a)
{
    return a == "default-x" || a == "default-y" || a == "relative-x" || a == "relative-y";
}

//! Slur-curve control points: scan-fitted bezier handles. MuseScore re-shapes slurs from the notes, so these only
//! pin the curve to the scan's geometry.
static bool isBezierAttr(const QString& a)
{
    return a == "bezier-x" || a == "bezier-y" || a == "bezier-x2" || a == "bezier-y2";
}

//! Pure-geometry layout blocks removed wherever they appear (under <defaults> and under <print>): the scan's page,
//! system and staff geometry plus the global scaling / appearance tuning. Their tag names never name musical content,
//! so removing them by name anywhere is safe. <page-layout> is included here so it is STRIPPED from the output: its
//! page-width/page-height, if kept, would set MuseScore's layout page size and re-stretch sparse systems to the scan's
//! page. The page WIDTH/HEIGHT the credit classifier and footer-drop still need are read from the INPUT (before this
//! strip runs), so dropping page-layout from the output costs nothing there.
static bool isGeometryBlock(const QString& name)
{
    return name == "page-layout" || name == "system-layout" || name == "staff-layout"
           || name == "scaling" || name == "appearance";
}

//! Break attributes on <print> that force the scan's system/page breaks (and the scan page number).
static bool isPrintBreakAttr(const QString& a)
{
    return a == "new-system" || a == "new-page" || a == "blank-page" || a == "page-number";
}

static bool hasElementChild(const XmlNode* n)
{
    for (const std::unique_ptr<XmlNode>& k : n->kids)
    {
        if (k->kind == XmlNode::Element)
        {
            return true;
        }
    }

    return false;
}

//! Strip geometry recursively: remove position + bezier attributes on every element, the <measure width> attribute,
//! the <print> break attributes, and the whole geometry-block subtrees. A <print> left with no attributes AND no
//! element children (e.g. one that carried only system-layout + staff-layout) is dropped; a <print> still carrying a
//! non-geometry child (e.g. <measure-numbering>) is kept, reduced to that. A <defaults> left with no element children
//! (its scaling + page-layout removed) is dropped; one still carrying fonts (e.g. <lyric-font>) is kept. CREDIT
//! subtrees are left UNTOUCHED -- they are rebuilt separately (with their position intact) by the credit handling.
static void stripGeometry(XmlNode* n)
{
    std::vector<std::pair<QString, QString> > keptAttrs;
    for (std::pair<QString, QString>& a : n->attrs)
    {
        if (isPositionAttr(a.first) || isBezierAttr(a.first))
        {
            continue;
        }

        if (n->name == "measure" && a.first == "width")
        {
            continue;
        }

        if (n->name == "print" && isPrintBreakAttr(a.first))
        {
            continue;
        }

        keptAttrs.push_back(std::move(a));
    }
    n->attrs = std::move(keptAttrs);

    std::vector<std::unique_ptr<XmlNode> > keptKids;
    for (std::unique_ptr<XmlNode>& k : n->kids)
    {
        if (k->kind == XmlNode::Element)
        {
            if (isGeometryBlock(k->name))
            {
                continue;
            }

            //! Leave credit subtrees exactly as the credit handling rebuilt them (position preserved).
            if (k->name == "credit")
            {
                keptKids.push_back(std::move(k));
                continue;
            }

            stripGeometry(k.get());

            if (k->name == "print" && k->attrs.empty() && !hasElementChild(k.get()))
            {
                continue;
            }

            if (k->name == "defaults" && !hasElementChild(k.get()))
            {
                continue;
            }
        }

        keptKids.push_back(std::move(k));
    }
    n->kids = std::move(keptKids);
}

//! Concatenate every descendant text node into one string -- the visible text of an element.
static QString innerText(const XmlNode* n)
{
    QString out;
    for (const std::unique_ptr<XmlNode>& k : n->kids)
    {
        if (k->kind == XmlNode::Text)
        {
            out += k->text;
        }
        else
        {
            out += innerText(k.get());
        }
    }

    return out;
}

static bool hasLetter(const QString& s)
{
    for (const QChar& c : s)
    {
        if (c.isLetter())
        {
            return true;
        }
    }

    return false;
}

//! Reprise 0.19.6 (A2): typesetter / engraving / rights BOILERPLATE that is never score metadata -- e.g. the Mutopia /
//! LilyPond page footer ("Typeset using LilyPond ... Placed in the public domain ..."). A credit whose text contains any
//! of these terms (case-insensitive) is dropped like the lone-artifact credits, so it never reflows into the title frame.
//! Kept DELIBERATELY SHORT and unambiguous so a real title / composer / subtitle is never caught; this also subsumes the
//! backlog "corner editorial / typesetter strip" item.
static bool isBoilerplateCredit(const QString& text)
{
    static const QString kBoilerplate[] = {
        QStringLiteral("typeset"),
        QStringLiteral("lilypond"),
        QStringLiteral("mutopia"),
        QStringLiteral("placed in the public domain"),
        QStringLiteral("public domain"),
        QStringLiteral("free to distribute")
    };

    for (const QString& term : kBoilerplate)
    {
        if (text.contains(term, Qt::CaseInsensitive))
        {
            return true;
        }
    }

    return false;
}

//! One scan <credit>, reduced to what the title-frame decision needs: its page, its combined credit-words text, the
//! largest credit-words font size, its first credit-words position (raw string + numeric), and any explicit type.
struct CreditData
{
    QString page;
    QString text;
    double fontSize = 0.0;
    double defaultX = 0.0;
    double defaultY = 0.0;
    QString rawX;
    QString rawY;
    QString explicitType;
};

//! One merged title-frame slot: all same-slot scan credits folded into a single multi-line text, with the first
//! credit's page + position kept so MuseScore places and aligns it the way it placed the originals.
struct CreditSlot
{
    QString name;
    QString page;
    QString rawX;
    QString rawY;
    QString mergedText;
};

//! Gather one credit's text, largest font size, first position, and explicit credit-type.
static void collectCredit(const XmlNode* n, CreditData& out, bool& haveX)
{
    for (const std::unique_ptr<XmlNode>& k : n->kids)
    {
        if (k->kind != XmlNode::Element)
        {
            continue;
        }

        if (k->name == "credit-type")
        {
            if (out.explicitType.isEmpty())
            {
                out.explicitType = innerText(k.get()).trimmed();
            }
        }
        else if (k->name == "credit-words")
        {
            const QString t = innerText(k.get()).trimmed();
            if (!t.isEmpty())
            {
                if (!out.text.isEmpty())
                {
                    out.text += " ";
                }

                out.text += t;
            }

            for (const std::pair<QString, QString>& a : k->attrs)
            {
                if (a.first == "font-size")
                {
                    bool ok = false;
                    const double fs = a.second.toDouble(&ok);
                    if (ok && fs > out.fontSize)
                    {
                        out.fontSize = fs;
                    }
                }
                else if (a.first == "default-x" && !haveX)
                {
                    out.rawX = a.second;
                    out.defaultX = a.second.toDouble();
                    haveX = true;
                }
                else if (a.first == "default-y" && out.rawY.isEmpty())
                {
                    out.rawY = a.second;
                    out.defaultY = a.second.toDouble();
                }
            }
        }
        else
        {
            collectCredit(k.get(), out, haveX);
        }
    }

    return;
}

//! The title credit: the non-explicit-type credit carrying the LARGEST credit-words font size (first in document order
//! on a tie). Audiveris frequently sets a scanned title LEFT of centre (e.g. hardtimes' title at default-x 466 on a
//! 1619-wide page, chord-leadsheet's at 449 on 1374), so the column heuristic below would mis-file it as a lyricist;
//! font size is the reliable title signal -- it is exactly what MuseScore's own middle-column guess falls back to.
//! Returns nullptr when no candidate carries a font size, so classifyCredit falls back to the pure column heuristic.
static const CreditData* fontTitleCredit(const std::vector<CreditData>& all)
{
    double maxFont = 0.0;
    const CreditData* best = nullptr;
    for (const CreditData& c : all)
    {
        if (!c.explicitType.isEmpty())
        {
            continue;                                   // an explicit credit-type already names its slot
        }

        if (c.fontSize > maxFont)
        {
            maxFont = c.fontSize;
            best = &c;
        }
    }

    return maxFont > 0.0 ? best : nullptr;
}

//! Classify a credit into a title-frame slot, mirroring MuseScore's own creditWordTypeGuess (importmusicxmlpass1):
//! an explicit credit-type wins; otherwise the LARGEST-font credit is the title wherever it sits (fontTitleCredit),
//! the right column is the composer, the left column the lyricist, and a remaining middle credit is a subtitle. This
//! lets the frame be built deterministically from credit-type, independent of exact position.
static QString classifyCredit(const CreditData& c, const std::vector<CreditData>& all, double pageWidth)
{
    if (c.explicitType == "title" || c.explicitType == "subtitle"
        || c.explicitType == "composer" || c.explicitType == "lyricist")
    {
        return c.explicitType;
    }

    //! The largest-font credit is the title wherever it sits on the page -- this rescues an off-centre scanned title
    //! that the column heuristic below would otherwise file as a lyricist or composer.
    const CreditData* const fontTitle = fontTitleCredit(all);
    if (fontTitle && &c == fontTitle)
    {
        return QStringLiteral("title");
    }

    const double pw1 = pageWidth / 3.0;
    const double pw2 = pageWidth * 2.0 / 3.0;
    if (c.defaultX > pw2)
    {
        return QStringLiteral("composer");
    }

    if (c.defaultX < pw1)
    {
        return QStringLiteral("lyricist");
    }

    //! A middle-column credit that is not the font title: when a font title was chosen it is a subtitle; otherwise fall
    //! back to MuseScore's own guess -- the largest-font middle credit is the title, anything smaller a subtitle.
    if (fontTitle)
    {
        return QStringLiteral("subtitle");
    }

    for (const CreditData& o : all)
    {
        if (&o == &c)
        {
            continue;
        }

        if (o.defaultX < pw1 || o.defaultX > pw2)
        {
            continue;
        }

        if (c.fontSize < o.fontSize)
        {
            return QStringLiteral("subtitle");
        }
    }

    return QStringLiteral("title");
}

static std::unique_ptr<XmlNode> makeElement(const QString& name)
{
    auto n = std::make_unique<XmlNode>();
    n->kind = XmlNode::Element;
    n->name = name;

    return n;
}

static std::unique_ptr<XmlNode> makeText(const QString& text)
{
    auto n = std::make_unique<XmlNode>();
    n->kind = XmlNode::Text;
    n->text = text;

    return n;
}

//! Build one clean, de-duplicated title-frame credit: <credit page="P"><credit-type>SLOT</credit-type>
//! <credit-words default-x="X" default-y="Y">merged text</credit-words></credit>. The merged text may carry embedded
//! newlines (several same-slot scan credits folded into one multi-line text), so each style slot holds exactly one
//! text and MuseScore never stacks two texts at the same frame position (the cause of the doubled/overlapping title).
static std::unique_ptr<XmlNode> makeCredit(const QString& page, const QString& slot,
                                           const QString& rawX, const QString& rawY, const QString& mergedText)
{
    std::unique_ptr<XmlNode> credit = makeElement("credit");
    if (!page.isEmpty())
    {
        credit->attrs.emplace_back(QStringLiteral("page"), page);
    }

    std::unique_ptr<XmlNode> type = makeElement("credit-type");
    type->kids.push_back(makeText(slot));

    std::unique_ptr<XmlNode> words = makeElement("credit-words");
    if (!rawX.isEmpty())
    {
        words->attrs.emplace_back(QStringLiteral("default-x"), rawX);
    }
    if (!rawY.isEmpty())
    {
        words->attrs.emplace_back(QStringLiteral("default-y"), rawY);
    }
    words->kids.push_back(makeText(mergedText));

    credit->kids.push_back(makeText("\n    "));
    credit->kids.push_back(std::move(type));
    credit->kids.push_back(makeText("\n    "));
    credit->kids.push_back(std::move(words));
    credit->kids.push_back(makeText("\n  "));

    return credit;
}

//! Build <work><work-title>title</work-title></work> for the file's Title property (the frame itself is built from the
//! title credit; this keeps the score metadata correct too). Placed as the first child of score-partwise.
static std::unique_ptr<XmlNode> makeWork(const QString& title)
{
    std::unique_ptr<XmlNode> work = makeElement("work");
    std::unique_ptr<XmlNode> workTitle = makeElement("work-title");
    workTitle->kids.push_back(makeText(title));

    work->kids.push_back(makeText("\n    "));
    work->kids.push_back(std::move(workTitle));
    work->kids.push_back(makeText("\n  "));

    return work;
}

//! Serialize a node (and its subtree) through QXmlStreamWriter. Text is written with writeCharacters (which re-escapes
//! &, <, >), attributes with writeAttribute (which escapes too), so the output is always well-formed.
static void writeNode(QXmlStreamWriter& w, const XmlNode* n)
{
    if (n->kind == XmlNode::Text)
    {
        w.writeCharacters(n->text);
        return;
    }

    w.writeStartElement(n->name);
    for (const std::pair<QString, QString>& a : n->attrs)
    {
        w.writeAttribute(a.first, a.second);
    }

    for (const std::unique_ptr<XmlNode>& k : n->kids)
    {
        writeNode(w, k.get());
    }

    w.writeEndElement();

    return;
}

//! ==== Reprise 0.18.6: re-anchor tempo-word directions to the top staff ====
//! Audiveris often attaches a tempo word (e.g. "Moderato") to an inner part/staff. MuseScore's MusicXML text-type
//! inference only promotes a <words> direction to a TempoText when it sits on the GLOBAL FIRST staff
//! (isLikelyTempoText's track2staff(track)==0 gate), so an inner-staff tempo word stays plain staff text. This pass
//! moves each qualifying tempo-word <direction> into the FIRST part's same-numbered measure (dropping its <staff>) so
//! the inference then promotes it. Scoped to MIRROR isLikelyTempoText: pure <words>-only directions, non-italic, not
//! placement="below", whose plain text matches the SAME 29-term list -- so technique/expression/dynamics/fingering are
//! never touched. (A non-italic expression that happens to be in the tempo list, e.g. "dolce", is promoted exactly as
//! MuseScore's own inference would -- consistent, not a Reprise-specific over-reach.)

static QString attrValue(const XmlNode* n, const QString& name)
{
    for (const std::pair<QString, QString>& a : n->attrs)
    {
        if (a.first == name)
        {
            return a.second;
        }
    }

    return QString();
}

//! True (+ fills outText/outItalic) when `dir` is a PURE words direction: every <direction-type> child is a <words>
//! and nothing else, so metronome/dynamics/wedge/pedal/rehearsal directions are excluded. outText is the combined words
//! text; outItalic is set when any <words> carries font-style="italic".
static bool directionWordsOnly(const XmlNode* dir, QString& outText, bool& outItalic)
{
    bool anyWords = false;
    outText.clear();
    outItalic = false;
    for (const std::unique_ptr<XmlNode>& k : dir->kids)
    {
        if (k->kind != XmlNode::Element || k->name != "direction-type")
        {
            continue;
        }

        for (const std::unique_ptr<XmlNode>& dt : k->kids)
        {
            if (dt->kind != XmlNode::Element)
            {
                continue;
            }

            if (dt->name != "words")
            {
                return false;                           // a non-words direction-type -> not a pure tempo-word direction
            }

            anyWords = true;
            outText += innerText(dt.get());
            if (attrValue(dt.get(), "font-style") == "italic")
            {
                outItalic = true;
            }
        }
    }

    return anyWords;
}

//! Mirror MuseScore's tempo-text inference so the re-anchor moves EXACTLY what import will then promote:
//!  - isLikelyTempoText: a pure, NON-italic <words> direction whose plain text contains one of 31 substrings (the 29
//!    upstream terms + Reprise's "tempo primo"/"tempo prima") -> a TempoText; AND
//!  - isLikelyTempoLine (gradual tempo): a pure <words> direction (italic ALLOWED -- rit./accel. are often italic)
//!    whose text WORD-matches accel/faster/mosso/rit/rubato/slower/stretto -> a GradualTempoChange.
//! Shared guards: not placement="below", no curly quotes, non-empty. (The track2staff==0 gate is satisfied by moving
//! the direction into the first part.)
static bool isTempoWordDirection(const XmlNode* dir)
{
    if (dir->kind != XmlNode::Element || dir->name != "direction")
    {
        return false;
    }

    if (attrValue(dir, "placement") == "below")
    {
        return false;
    }

    QString text;
    bool italic = false;
    if (!directionWordsOnly(dir, text, italic))
    {
        return false;
    }

    const QString plain = text.simplified();
    if (plain.isEmpty() || plain.contains(QChar(0x201C)) || plain.contains(QChar(0x201D)))
    {
        return false;                                   // fancy quotes -> MuseScore treats as expression, not tempo
    }

    //! Tempo WORDS (isLikelyTempoText: case-insensitive substring, NON-italic only).
    if (!italic)
    {
        static const QString kTempoTerms[] = {
            QStringLiteral("adag"), QStringLiteral("alleg"), QStringLiteral("andant"), QStringLiteral("a tempo"),
            QStringLiteral("ballad"), QStringLiteral("brisk"), QStringLiteral("determination"), QStringLiteral("dolce"),
            QStringLiteral("expressive"), QStringLiteral("fast"), QStringLiteral("free"), QStringLiteral("gently"),
            QStringLiteral("grave"), QStringLiteral("larg"), QStringLiteral("lento"), QStringLiteral("stesso tempo"),
            QStringLiteral("lively"), QStringLiteral("maestoso"), QStringLiteral("moderat"), QStringLiteral("mosso"),
            QStringLiteral("prest"), QStringLiteral("rubato"), QStringLiteral("slow"), QStringLiteral("straight"),
            QStringLiteral("tango"), QStringLiteral("tempo i"), QStringLiteral("tempo primo"), QStringLiteral("tempo prima"),
            QStringLiteral("tenderly"), QStringLiteral("triumphant"), QStringLiteral("vivace")
        };

        for (const QString& term : kTempoTerms)
        {
            if (plain.contains(term, Qt::CaseInsensitive))
            {
                return true;
            }
        }
    }

    //! Gradual-tempo LINES (isLikelyTempoLine: word-boundary match, italic allowed).
    static const QRegularExpression kTempoLineRe(
        QStringLiteral("(^|\\s|\\x{00A0})(accel|faster|mosso|rit|rubato|slower|stretto)"),
        QRegularExpression::CaseInsensitiveOption);
    if (kTempoLineRe.match(plain).hasMatch())
    {
        return true;
    }

    return false;
}

//! Remove any <staff> element child (so a moved tempo lands on staff 1 of the single-staff first part).
static void dropStaffChild(XmlNode* dir)
{
    std::vector<std::unique_ptr<XmlNode> > kept;
    for (std::unique_ptr<XmlNode>& k : dir->kids)
    {
        if (k->kind == XmlNode::Element && k->name == "staff")
        {
            continue;
        }

        kept.push_back(std::move(k));
    }
    dir->kids = std::move(kept);

    return;
}

//! Insert `dir` into `measure` just before its first <note> (a direction must precede the note it attaches to); if the
//! measure has no note, append. A leading indent text node keeps the output pretty.
static void insertDirectionBeforeFirstNote(XmlNode* measure, std::unique_ptr<XmlNode> dir)
{
    std::vector<std::unique_ptr<XmlNode> > rebuilt;
    bool inserted = false;
    for (std::unique_ptr<XmlNode>& k : measure->kids)
    {
        if (!inserted && k->kind == XmlNode::Element && k->name == "note")
        {
            rebuilt.push_back(makeText("\n      "));
            rebuilt.push_back(std::move(dir));
            inserted = true;
        }

        rebuilt.push_back(std::move(k));
    }

    if (!inserted)
    {
        rebuilt.push_back(makeText("\n      "));
        rebuilt.push_back(std::move(dir));
    }

    measure->kids = std::move(rebuilt);

    return;
}

//! Re-anchor pass (see the block comment above). Moves qualifying tempo-word directions from any non-first part into
//! the first part's same-numbered measure; a first-part tempo on a lower staff just has its <staff> dropped.
static void reanchorTempoDirections(XmlNode* scoreRoot)
{
    XmlNode* firstPart = nullptr;
    for (const std::unique_ptr<XmlNode>& k : scoreRoot->kids)
    {
        if (k->kind == XmlNode::Element && k->name == "part")
        {
            firstPart = k.get();
            break;
        }
    }

    if (!firstPart)
    {
        return;
    }

    //! Qualifying tempo directions pulled from non-first parts, each paired with its source measure number.
    std::vector<std::pair<QString, std::unique_ptr<XmlNode> > > moved;

    for (const std::unique_ptr<XmlNode>& part : scoreRoot->kids)
    {
        if (part->kind != XmlNode::Element || part->name != "part")
        {
            continue;
        }

        const bool isFirst = (part.get() == firstPart);
        for (const std::unique_ptr<XmlNode>& measure : part->kids)
        {
            if (measure->kind != XmlNode::Element || measure->name != "measure")
            {
                continue;
            }

            const QString measNum = attrValue(measure.get(), "number");
            std::vector<std::unique_ptr<XmlNode> > keptKids;
            for (std::unique_ptr<XmlNode>& child : measure->kids)
            {
                if (isTempoWordDirection(child.get()))
                {
                    dropStaffChild(child.get());
                    if (isFirst)
                    {
                        keptKids.push_back(std::move(child));       // already on the top part -> staff dropped, leave it
                    }
                    else
                    {
                        moved.emplace_back(measNum, std::move(child));
                    }

                    continue;
                }

                keptKids.push_back(std::move(child));
            }
            measure->kids = std::move(keptKids);
        }
    }

    //! Insert each moved tempo direction into the first part's same-numbered measure (fallback: its first measure).
    for (std::pair<QString, std::unique_ptr<XmlNode> >& m : moved)
    {
        XmlNode* target = nullptr;
        XmlNode* firstMeasure = nullptr;
        for (const std::unique_ptr<XmlNode>& measure : firstPart->kids)
        {
            if (measure->kind != XmlNode::Element || measure->name != "measure")
            {
                continue;
            }

            if (!firstMeasure)
            {
                firstMeasure = measure.get();
            }

            if (attrValue(measure.get(), "number") == m.first)
            {
                target = measure.get();
                break;
            }
        }

        if (!target)
        {
            target = firstMeasure;
        }

        if (target)
        {
            insertDirectionBeforeFirstNote(target, std::move(m.second));
        }
    }

    return;
}

//! ==== Reprise 0.18.8: convert OCR'd dynamic "lyrics" into first-class dynamics ====
//! Audiveris routinely mis-files a staff dynamic (e.g. "mf" on a cello part) as a sung <lyric>: a <lyric placement="below">
//! <syllabic>single</syllabic><text>mf</text></lyric> hung on the note. MuseScore then imports it as lyric text, so the
//! dynamic is lost. This pass rewrites a qualifying dynamic-lyric into a FIRST-CLASS MusicXML dynamic -- <direction
//! placement="below"><direction-type><dynamics><mf/></dynamics></direction-type></direction> inserted immediately before
//! the note (keeping its onset), carrying the note's <staff> -- and drops the <lyric>. A first-class <dynamics> imports as
//! a real Dynamic REGARDLESS of the inferTextType setting (importmusicxmlpass2 dynamics()/parseDynamicsChildren), unlike
//! the <words>+textToDynamic path.
//!
//! GATING (conservative, mirrors TConv::dynamicValid, kept self-contained so the reprise module needs no engraving dep):
//! the WHOLE trimmed lyric text must be a recognised dynamic token (case-sensitive lowercase). A MULTI-char dynamic
//! (mf, pp, sfz, fp, ...) is never a real sung syllable, so it converts unconditionally. A SINGLE-char dynamic is only
//! "f" or "p" (bare "m"/"n"/"r"/"s"/"z" are NOT valid stand-alone dynamics and real lyrics like "a"/"m" must stay lyrics);
//! a single "f"/"p" converts ONLY when its <syllabic> is "single" (or absent -> single), i.e. a stand-alone one-letter
//! "word", never the begin/middle/end fragment of a hyphenated word. (Measured on the fixtures: hardtimes' 274 lyrics hold
//! 8 real bare-"m" and 0 "f"/"p" singles, and 0 real lyric across the fixtures collides with any dynamic token.)

//! The recognised dynamic tokens (the genuine-dynamic subset of the engraving DYNAMIC_TYPES xml strings). Every token is
//! built only from the characters MuseScore's dynamics importer accepts (f/m/n/p/r/s/z), so each round-trips through
//! <dynamics> to a real Dynamic. Stand-alone "m"/"n"/"r"/"s"/"z" are deliberately absent (not valid stand-alone dynamics,
//! and common as real single-letter lyrics).
static bool isDynamicToken(const QString& t)
{
    static const QString kDynamics[] = {
        QStringLiteral("pppppp"), QStringLiteral("ppppp"), QStringLiteral("pppp"), QStringLiteral("ppp"),
        QStringLiteral("pp"), QStringLiteral("p"), QStringLiteral("mp"), QStringLiteral("mf"),
        QStringLiteral("f"), QStringLiteral("ff"), QStringLiteral("fff"), QStringLiteral("ffff"),
        QStringLiteral("fffff"), QStringLiteral("ffffff"), QStringLiteral("fp"), QStringLiteral("pf"),
        QStringLiteral("sf"), QStringLiteral("sfz"), QStringLiteral("sff"), QStringLiteral("sffz"),
        QStringLiteral("sfff"), QStringLiteral("sfffz"), QStringLiteral("sfp"), QStringLiteral("sfpp"),
        QStringLiteral("rfz"), QStringLiteral("rf"), QStringLiteral("fz")
    };

    for (const QString& d : kDynamics)
    {
        if (t == d)                                     // case-SENSITIVE: a capitalised "F"/"P" stays a lyric
        {
            return true;
        }
    }

    return false;
}

//! The lyric's combined visible text (its <text> children concatenated), trimmed.
static QString lyricText(const XmlNode* lyric)
{
    QString out;
    for (const std::unique_ptr<XmlNode>& k : lyric->kids)
    {
        if (k->kind == XmlNode::Element && k->name == "text")
        {
            out += innerText(k.get());
        }
    }

    return out.trimmed();
}

//! The <syllabic> value (single/begin/middle/end); empty when absent (MusicXML's default is "single").
static QString lyricSyllabic(const XmlNode* lyric)
{
    for (const std::unique_ptr<XmlNode>& k : lyric->kids)
    {
        if (k->kind == XmlNode::Element && k->name == "syllabic")
        {
            return innerText(k.get()).trimmed();
        }
    }

    return QString();
}

//! Build <direction placement="below"><direction-type><dynamics><TOKEN/></dynamics></direction-type></direction>,
//! carrying the source note's <staff> (if any) so a multi-staff part lands the dynamic on the right staff. No geometry is
//! added (placement only), so the later stripGeometry pass leaves it untouched.
static std::unique_ptr<XmlNode> makeDynamicsDirection(const QString& token, const QString& staff)
{
    std::unique_ptr<XmlNode> direction = makeElement("direction");
    direction->attrs.emplace_back(QStringLiteral("placement"), QStringLiteral("below"));

    std::unique_ptr<XmlNode> dirType = makeElement("direction-type");
    std::unique_ptr<XmlNode> dynamics = makeElement("dynamics");
    dynamics->kids.push_back(makeElement(token));

    dirType->kids.push_back(makeText("\n          "));
    dirType->kids.push_back(std::move(dynamics));
    dirType->kids.push_back(makeText("\n        "));

    direction->kids.push_back(makeText("\n        "));
    direction->kids.push_back(std::move(dirType));
    direction->kids.push_back(makeText("\n      "));

    if (!staff.isEmpty())
    {
        std::unique_ptr<XmlNode> staffNode = makeElement("staff");
        staffNode->kids.push_back(makeText(staff));
        direction->kids.push_back(std::move(staffNode));
        direction->kids.push_back(makeText("\n      "));
    }

    return direction;
}

//! Convert pass (see the block comment). Walks every note in every part/measure; a note whose <lyric> is a dynamic token
//! (with the single-char syllabic guard) has that <lyric> dropped and a dynamics <direction> spliced in just before it.
static void convertDynamicLyrics(XmlNode* scoreRoot)
{
    for (const std::unique_ptr<XmlNode>& part : scoreRoot->kids)
    {
        if (part->kind != XmlNode::Element || part->name != "part")
        {
            continue;
        }

        for (const std::unique_ptr<XmlNode>& measure : part->kids)
        {
            if (measure->kind != XmlNode::Element || measure->name != "measure")
            {
                continue;
            }

            std::vector<std::unique_ptr<XmlNode> > rebuilt;
            for (std::unique_ptr<XmlNode>& child : measure->kids)
            {
                if (child->kind != XmlNode::Element || child->name != "note")
                {
                    rebuilt.push_back(std::move(child));
                    continue;
                }

                //! The note's staff (if it declares one), copied onto the new direction.
                QString staff;
                for (const std::unique_ptr<XmlNode>& nk : child->kids)
                {
                    if (nk->kind == XmlNode::Element && nk->name == "staff")
                    {
                        staff = innerText(nk.get()).trimmed();
                        break;
                    }
                }

                //! Drop the FIRST qualifying dynamic <lyric> on this note (any later verse is left untouched).
                QString token;
                std::vector<std::unique_ptr<XmlNode> > keptNoteKids;
                for (std::unique_ptr<XmlNode>& nk : child->kids)
                {
                    if (token.isEmpty() && nk->kind == XmlNode::Element && nk->name == "lyric")
                    {
                        const QString t = lyricText(nk.get());
                        if (isDynamicToken(t))
                        {
                            const QString syl = lyricSyllabic(nk.get());
                            const bool singleSyllable = syl.isEmpty() || syl == "single";
                            if (t.size() >= 2 || singleSyllable)    // multi-char: always; single "f"/"p": only syllabic=single
                            {
                                token = t;                          // qualifies -> do NOT keep this lyric
                                continue;
                            }
                        }
                    }

                    keptNoteKids.push_back(std::move(nk));
                }
                child->kids = std::move(keptNoteKids);

                if (!token.isEmpty())
                {
                    rebuilt.push_back(makeText("\n      "));
                    rebuilt.push_back(makeDynamicsDirection(token, staff));
                }

                rebuilt.push_back(std::move(child));
            }
            measure->kids = std::move(rebuilt);
        }
    }

    return;
}
}

QByteArray ScanGeometryStripper::stripBytes(const QByteArray& xml)
{
    if (xml.isEmpty())
    {
        return QByteArray();
    }

    //! Parse the whole document into the node tree, preserving text verbatim and capturing the DOCTYPE so it can be
    //! written back out unchanged.
    auto document = std::make_unique<XmlNode>();
    document->kind = XmlNode::Element;
    document->name = "#document";

    QString doctype;
    std::vector<XmlNode*> stack;
    stack.push_back(document.get());

    QXmlStreamReader reader(xml);
    while (!reader.atEnd())
    {
        const QXmlStreamReader::TokenType token = reader.readNext();
        if (token == QXmlStreamReader::StartElement)
        {
            auto node = std::make_unique<XmlNode>();
            node->kind = XmlNode::Element;
            node->name = reader.name().toString();
            for (const QXmlStreamAttribute& a : reader.attributes())
            {
                node->attrs.emplace_back(a.qualifiedName().toString(), a.value().toString());
            }

            XmlNode* raw = node.get();
            stack.back()->kids.push_back(std::move(node));
            stack.push_back(raw);
        }
        else if (token == QXmlStreamReader::EndElement)
        {
            if (stack.size() > 1)
            {
                stack.pop_back();
            }
        }
        else if (token == QXmlStreamReader::Characters)
        {
            stack.back()->kids.push_back(makeText(reader.text().toString()));
        }
        else if (token == QXmlStreamReader::DTD)
        {
            doctype = reader.text().toString();
        }
    }

    if (reader.hasError())
    {
        LOGW() << "Reprise scan-geometry strip: XML parse error: " << reader.errorString();
        return QByteArray();
    }

    //! Locate the score root (partwise; timewise handled the same way).
    XmlNode* scoreRoot = nullptr;
    for (const std::unique_ptr<XmlNode>& k : document->kids)
    {
        if (k->kind == XmlNode::Element && (k->name == "score-partwise" || k->name == "score-timewise"))
        {
            scoreRoot = k.get();
            break;
        }
    }

    if (!scoreRoot)
    {
        LOGW() << "Reprise scan-geometry strip: no <score-partwise> root found";
        return QByteArray();
    }

    //! The page WIDTH and HEIGHT the scan declared (defaults/page-layout/page-width + /page-height). Width is used to
    //! classify credits by column (title/subtitle in the middle, composer at right, lyricist at left) the same way
    //! MuseScore does. Height (Reprise 0.19.6 A1) is used to drop bottom-of-page FOOTER credits: in MusicXML credit
    //! default-y is measured UPWARD from the bottom of the page, so a footer (default-y small, e.g. ~140) sits below the
    //! midline while a page header/title (default-y large, e.g. ~1900) sits above it. Both are read from the INPUT here,
    //! BEFORE the geometry strip removes page-layout from the output. A sensible default covers a file that declares no page width; the footer drop is applied
    //! ONLY when a real page-height was found (havePageHeight), so a file without one never has credits wrongly dropped.
    double pageWidth = 1536.0;
    double pageHeight = 0.0;
    bool havePageHeight = false;
    for (const std::unique_ptr<XmlNode>& k : scoreRoot->kids)
    {
        if (k->kind != XmlNode::Element || k->name != "defaults")
        {
            continue;
        }

        for (const std::unique_ptr<XmlNode>& dk : k->kids)
        {
            if (dk->kind == XmlNode::Element && dk->name == "page-layout")
            {
                for (const std::unique_ptr<XmlNode>& pk : dk->kids)
                {
                    if (pk->kind == XmlNode::Element && pk->name == "page-width")
                    {
                        bool ok = false;
                        const double pw = innerText(pk.get()).trimmed().toDouble(&ok);
                        if (ok && pw > 0.0)
                        {
                            pageWidth = pw;
                        }
                    }
                    else if (pk->kind == XmlNode::Element && pk->name == "page-height")
                    {
                        bool ok = false;
                        const double ph = innerText(pk.get()).trimmed().toDouble(&ok);
                        if (ok && ph > 0.0)
                        {
                            pageHeight = ph;
                            havePageHeight = true;
                        }
                    }
                }
            }
        }
    }

    //! Does the file already carry a work-title? If not, we add one from the promoted title (for the score's Title
    //! property). MuseScore builds the on-page title FRAME from the credits below, so this never double-prints.
    bool hasWorkTitle = false;
    for (const std::unique_ptr<XmlNode>& k : scoreRoot->kids)
    {
        if (k->kind == XmlNode::Element && k->name == "work")
        {
            for (const std::unique_ptr<XmlNode>& wk : k->kids)
            {
                if (wk->kind == XmlNode::Element && wk->name == "work-title"
                    && !innerText(wk.get()).trimmed().isEmpty())
                {
                    hasWorkTitle = true;
                }
            }
        }
    }

    //! Collect every scan credit (in document order), dropping scan artifacts (a lone quote, "*", a page number -- any
    //! text with no letter) and the organ "Great"-manual "Gt" registration marks (behind the toggle).
    std::vector<CreditData> kept;
    bool anyCredit = false;
    for (const std::unique_ptr<XmlNode>& k : scoreRoot->kids)
    {
        if (k->kind != XmlNode::Element || k->name != "credit")
        {
            continue;
        }

        anyCredit = true;

        CreditData data;
        for (const std::pair<QString, QString>& a : k->attrs)
        {
            if (a.first == "page")
            {
                data.page = a.second;
            }
        }

        bool haveX = false;
        collectCredit(k.get(), data, haveX);

        const QString t = data.text.trimmed();
        if (t.isEmpty() || !hasLetter(t))
        {
            continue;                                   // scan artifact
        }

        if (t == "Gt" && kStripOrganManualCredits)
        {
            continue;                                   // organ "Great"-manual registration mark
        }

        //! Reprise 0.19.6 (A1): drop bottom-of-page FOOTER credits (e.g. the Mutopia/typesetter footer) so they never
        //! reflow into the title frame. default-y is measured upward from the bottom of the page; a footer sits below the
        //! page midline (default-y < pageHeight/2). Applied only when a real page-height was read and the credit carries a
        //! default-y, so a credit with no position is never dropped on a guess.
        if (havePageHeight && !data.rawY.isEmpty() && data.defaultY < pageHeight / 2.0)
        {
            continue;                                   // page footer -> not a title-frame credit
        }

        //! Reprise 0.19.6 (A2): drop typesetter / engraving / rights boilerplate (LilyPond / Mutopia / "public domain").
        if (isBoilerplateCredit(t))
        {
            continue;
        }

        data.text = t;
        kept.push_back(std::move(data));
    }

    //! Classify each kept credit into a title-frame slot, then merge all credits in the same slot into one multi-line
    //! credit (document order). This yields at most one TITLE / SUBTITLE / COMPOSER / LYRICIST text, so MuseScore never
    //! overprints two texts in the same slot -- the fix for the doubled/overlapping title -- while every real title,
    //! subtitle, composer and arranger line is preserved.
    static const char* const kSlotOrder[] = { "title", "subtitle", "composer", "lyricist" };
    std::vector<CreditSlot> creditSlots;
    for (const char* const slotName : kSlotOrder)
    {
        CreditSlot slot;
        slot.name = QString::fromLatin1(slotName);
        bool found = false;
        for (const CreditData& c : kept)
        {
            if (classifyCredit(c, kept, pageWidth) != slot.name)
            {
                continue;
            }

            if (!found)
            {
                slot.page = c.page;
                slot.rawX = c.rawX;
                slot.rawY = c.rawY;
                slot.mergedText = c.text;
                found = true;
            }
            else if (slot.mergedText != c.text && !slot.mergedText.contains(c.text))
            {
                slot.mergedText += "\n";
                slot.mergedText += c.text;              // same slot, different line -> stack within one text
            }
        }

        if (found)
        {
            creditSlots.push_back(std::move(slot));
        }
    }

    //! The promoted title text (for the optional work-title). Empty if no title slot was found.
    QString promotedTitle;
    for (const CreditSlot& s : creditSlots)
    {
        if (s.name == "title")
        {
            promotedTitle = s.mergedText;
        }
    }

    //! Rebuild the score-root children: drop every old credit, insert the merged credits where the first credit was,
    //! and inject <work> at the very front when the file had no work-title.
    if (anyCredit || (!hasWorkTitle && !promotedTitle.isEmpty()))
    {
        std::vector<std::unique_ptr<XmlNode> > rebuilt;

        if (!hasWorkTitle && !promotedTitle.isEmpty())
        {
            rebuilt.push_back(makeText("\n  "));
            rebuilt.push_back(makeWork(promotedTitle));
        }

        bool insertedCredits = false;
        for (std::unique_ptr<XmlNode>& k : scoreRoot->kids)
        {
            if (k->kind == XmlNode::Element && k->name == "credit")
            {
                if (!insertedCredits)
                {
                    insertedCredits = true;
                    for (const CreditSlot& s : creditSlots)
                    {
                        rebuilt.push_back(makeText("\n  "));
                        rebuilt.push_back(makeCredit(s.page, s.name, s.rawX, s.rawY, s.mergedText));
                    }
                }

                continue;                               // drop the original credit
            }

            rebuilt.push_back(std::move(k));
        }

        scoreRoot->kids = std::move(rebuilt);
    }

    //! Reprise 0.18.6: re-anchor inner-staff tempo-word directions (e.g. "Moderato" on the Piano) to the top staff so
    //! MuseScore's text-type inference promotes them to proper TempoText (see reanchorTempoDirections above).
    reanchorTempoDirections(scoreRoot);

    //! Reprise 0.18.8: convert OCR'd dynamic "lyrics" (e.g. "mf" mis-filed as a sung syllable) into first-class dynamics so
    //! the dynamic is preserved instead of becoming lyric text (see convertDynamicLyrics above). Runs before stripGeometry.
    convertDynamicLyrics(scoreRoot);

    //! Now strip the scan geometry (position/bezier attrs, measure width, print breaks, layout blocks, empty
    //! print/defaults). Credit subtrees are left untouched -- they were rebuilt above with their position intact.
    stripGeometry(scoreRoot);

    //! Serialize. The DOCTYPE (if any) is written back verbatim; the body keeps the source whitespace, so the result
    //! reads just like the original minus the stripped geometry.
    QByteArray out;
    QXmlStreamWriter writer(&out);
    writer.setAutoFormatting(false);
    writer.writeStartDocument("1.0");
    if (!doctype.isEmpty())
    {
        writer.writeDTD(doctype);
    }

    writeNode(writer, scoreRoot);
    writer.writeEndDocument();

    if (writer.hasError() || out.isEmpty())
    {
        LOGW() << "Reprise scan-geometry strip: XML serialize failed";
        return QByteArray();
    }

    return out;
}

QString ScanGeometryStripper::stripToSibling(const QString& mxlOrXmlPath)
{
    //! Read the raw MusicXML: a .mxl is a ZIP whose real MusicXML is the rootfile named in META-INF/container.xml
    //! (the same extraction MuseScore's own importer uses); a plain .xml/.musicxml is read directly.
    QByteArray xml;

    const muse::io::path_t path(mxlOrXmlPath);
    const std::string suffix = muse::io::suffix(path);
    if (suffix == "mxl")
    {
        muse::ZipReader zip(path);
        if (!zip.exists() || zip.hasError())
        {
            LOGW() << "Reprise scan-geometry strip: cannot open .mxl: " << mxlOrXmlPath;
            return QString();
        }

        const muse::ByteArray container = zip.fileData("META-INF/container.xml");
        std::string rootfile;
        QXmlStreamReader e(container.toQByteArrayNoCopy());
        while (e.readNextStartElement())
        {
            if (e.name() != QLatin1String("container"))
            {
                break;
            }

            while (e.readNextStartElement())
            {
                if (e.name() != QLatin1String("rootfiles"))
                {
                    break;
                }

                while (e.readNextStartElement())
                {
                    if (e.name() == QLatin1String("rootfile"))
                    {
                        rootfile = e.attributes().value("full-path").toString().toStdString();
                        break;
                    }
                    else
                    {
                        e.skipCurrentElement();
                    }
                }
            }
        }

        if (rootfile.empty())
        {
            LOGW() << "Reprise scan-geometry strip: no rootfile in .mxl container: " << mxlOrXmlPath;
            return QString();
        }

        xml = zip.fileData(rootfile).toQByteArray();
    }
    else
    {
        QFile file(mxlOrXmlPath);
        if (!file.open(QIODevice::ReadOnly))
        {
            LOGW() << "Reprise scan-geometry strip: cannot read: " << mxlOrXmlPath;
            return QString();
        }

        xml = file.readAll();
        file.close();
    }

    const QByteArray stripped = stripBytes(xml);
    if (stripped.isEmpty())
    {
        return QString();
    }

    //! Write the cleaned MusicXML to a sibling plain .musicxml next to the input (the Audiveris output lives in a temp
    //! working folder, so this stays in temp and never touches the repo). Opening a plain .musicxml is fully supported.
    const QFileInfo fileInfo(mxlOrXmlPath);
    const QString outPath = fileInfo.absolutePath() + "/" + fileInfo.completeBaseName() + ".reprise-stripped.musicxml";

    QFile outFile(outPath);
    if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate))
    {
        LOGW() << "Reprise scan-geometry strip: cannot write sibling: " << outPath;
        return QString();
    }

    const qint64 written = outFile.write(stripped);
    outFile.close();
    if (written != static_cast<qint64>(stripped.size()))
    {
        LOGW() << "Reprise scan-geometry strip: short write to sibling: " << outPath;
        return QString();
    }

    return outPath;
}
