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
#include <memory>
#include <set>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"

#include "project/iprojectsession.h"

#include "internal/iproofingmapservice.h"
#include "internal/iproofingviewcontrol.h"
#include "internal/iproofingviewstateservice.h"
#include "internal/badtimingcheck.h"

class QImage;
class QTimer;
class QPdfDocument;

namespace mu::reprise {
//! View-model behind the Reprise Two-Pane Proofing READABLE FOLLOWING BAND (Phase A3): the view-only band above the
//! notation editor that renders the ORIGINAL scanned page(s) the current score was recognised from, at a READABLE size,
//! and AUTO-FOLLOWS the score. It reads the latest import's ProofingMap (sourcePath + per-page dims + per-measure rects)
//! from IProofingMapService and renders each page once to a PNG in a per-instance temp dir (PDF via QPdfDocument, images
//! via QImageReader). It then observes the current notation's selection: on every selection change it derives the
//! selected element's GLOBAL MEASURE INDEX (positional, pickup = 0 -- MeasureBase::measureIndex(), which matches the map's
//! gm), looks up that measure's {pageIndex, rect} in the map, and exposes currentPageIndex + the rect (in sheet-image
//! pixels) so the QML band can switch to that page, scroll the matching system into view, and draw a highlight box over
//! the current measure. In ADDITION to selection follow, the band also HOVER-FOLLOWS: it subscribes to the notation's
//! hoveredMeasureChanged (ungated hover from NotationViewInputController) and, debounced ~100ms, drives the same follow
//! from the measure under the mouse (only when a map exists; a hover that resolves to no measure is ignored). One-way: the
//! band never moves the score cursor. Note-level highlight + the magnifier (selection-driven, not hover) are Phase B.
class ProofingStripModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    //! true once at least one source page rendered from the current map -> the strip should be shown.
    Q_PROPERTY(bool hasMap READ hasMap NOTIFY changed)
    //! One entry per rendered page, left-to-right: { url: "file:///...png", width, height, sheetWidth, sheetHeight }.
    //! width/height are the rendered PNG pixel size; sheetWidth/sheetHeight are the Audiveris sheet-image pixel space the
    //! measure rects live in (they share the page aspect, so the band scales a rect by bandWidth / sheetWidth).
    Q_PROPERTY(QVariantList pages READ pages NOTIFY changed)

    //! 0-based index into pages of the page the current measure sits on (-1 when nothing is followed yet). The band binds
    //! its Image source to pages[currentPageIndex].
    Q_PROPERTY(int currentPageIndex READ currentPageIndex NOTIFY followChanged)
    //! true when the current selection maps to a measure rect in the held map (the band draws its highlight + scrolls).
    Q_PROPERTY(bool hasCurrent READ hasCurrent NOTIFY followChanged)
    //! The followed measure's pixel rect in its page's SHEET-IMAGE space (valid only while hasCurrent).
    Q_PROPERTY(int rectX READ rectX NOTIFY followChanged)
    Q_PROPERTY(int rectY READ rectY NOTIFY followChanged)
    Q_PROPERTY(int rectW READ rectW NOTIFY followChanged)
    Q_PROPERTY(int rectH READ rectH NOTIFY followChanged)
    //! The followed global measure index (0-based, pickup = 0), or -1 when nothing is selected. The STABLE positional key
    //! (problem-set matching + geometry), NOT the user-facing label.
    Q_PROPERTY(int currentMeasure READ currentMeasure NOTIFY followChanged)
    //! Reprise (0.32.2): the EDITOR's displayed number for the followed measure (excludes a leading pickup; pickup = 0), so the
    //! band header reads the SAME bar number the editor + navigator show -- not the positional index. -1 when nothing followed.
    Q_PROPERTY(int currentMeasureDisplay READ currentMeasureDisplay NOTIFY followChanged)

    //! true when the currently-followed measure is a bad-timing PROBLEM measure (it appears in scanScoreForBadTiming, the
    //! SAME read-only walk that feeds the navigator) -> the band draws its highlight RED instead of the normal accent blue,
    //! so a problem measure is visually distinct while proofing. Refreshed on every follow + on undo-stack change.
    Q_PROPERTY(bool currentMeasureIsProblem READ currentMeasureIsProblem NOTIFY followChanged)

    //! true when the band is following the SCORE HEADER region (the area above the first measure/system on page 1 -- the
    //! title/composer frame), driven by hovering/selecting an element in that frame. In this mode the highlight rect spans
    //! the whole page-1 header strip, the header label reads "Page 1 · header" instead of "· measure M", and the problem
    //! (red) colour is forced off. Mutually exclusive with a measure follow: followMeasure() clears it, followHeaderRegion() sets it.
    Q_PROPERTY(bool currentIsHeader READ currentIsHeader NOTIFY followChanged)

    //! Reprise 0.37.0: true when the band is following the SCORE FOOTER region (the area BELOW the last measure/system on the
    //! last page -- the bottom margin/footer), driven by hovering an element in that region (the HOVERED_MEASURE_FOOTER
    //! sentinel). The bottom-edge MIRROR of currentIsHeader: in this mode the highlight rect spans the whole last-page footer
    //! strip, the header label reads "Page N · footer", and the problem (red) colour is forced off. Mutually exclusive with a
    //! measure follow AND with the header region: followMeasure() clears it, followHeaderRegion() clears it, followFooterRegion() sets it.
    Q_PROPERTY(bool currentIsFooter READ currentIsFooter NOTIFY followChanged)

    //! User-driven zoom factor for the band (mouse-wheel follow-centered zoom). 1.0 = fit-to-width; the setter clamps to
    //! [0.5, 4.0]. A Q_PROPERTY (not a plain QML property) so it survives a model rebuild and can later be driven by a dev
    //! tool; QML binds to model.userZoom and folds it into imgScale + the page width.
    Q_PROPERTY(double userZoom READ userZoom WRITE setUserZoom NOTIFY userZoomChanged)

    QML_ELEMENT

    muse::GlobalInject<mu::reprise::IProofingMapService> proofingMapService;
    muse::GlobalInject<mu::reprise::IProofingViewControl> proofingViewControl;
    muse::GlobalInject<mu::reprise::IProofingViewStateService> proofingViewStateService;
    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };

public:
    explicit ProofingStripModel(QObject* parent = nullptr);
    ~ProofingStripModel() override;

    bool hasMap() const { return m_hasMap; }
    QVariantList pages() const { return m_pages; }

    int currentPageIndex() const { return m_currentPageIndex; }
    bool hasCurrent() const { return m_hasCurrent; }
    int rectX() const { return m_rectX; }
    int rectY() const { return m_rectY; }
    int rectW() const { return m_rectW; }
    int rectH() const { return m_rectH; }
    int currentMeasure() const { return m_currentMeasure; }
    int currentMeasureDisplay() const;
    bool currentMeasureIsProblem() const { return m_currentMeasureIsProblem; }
    bool currentIsHeader() const { return m_currentIsHeader; }
    bool currentIsFooter() const { return m_currentIsFooter; }
    double userZoom() const { return m_userZoom; }

    //! Clamp zoom to [0.5, 4.0] and, if it changed, store it + emit userZoomChanged (the QML folds it into imgScale and
    //! re-centers the followed measure). The Q_PROPERTY WRITE accessor for model.userZoom.
    void setUserZoom(double zoom);

    //! Called from the band's Component.onCompleted: subscribe to map + notation changes (once) and render + follow.
    Q_INVOKABLE void load();

signals:
    void changed();
    void followChanged();
    void userZoomChanged();

private:
    //! 0.18.2: apply a zoom RESTORED from the per-document zoom service (.repr open / document switch) WITHOUT pushing it back
    //! to the service or marking the project unsaved -- a restore is not a user edit (unlike setUserZoom, which does both).
    //! Still clamps to [0.25, 4.0] and emits userZoomChanged so the band re-scales.
    void applyRestoredZoom(double zoom);

    //! Re-point the band at whatever the service currently holds (clears the previous render first). LAZY: this only opens
    //! the source + sizes m_pages with one PLACEHOLDER entry per recognised page (geometry known from the map, pixels not
    //! rendered yet) and renders the FIRST page so the band shows immediately; the remaining pages render on demand the
    //! first time the follow lands on them (ensurePageRendered). This keeps a multi-page .repr open fast -- rendering +
    //! PNG-encoding every page here was the ~N x per-page cost that froze the UI on open, and the band only ever displays
    //! ONE page at a time, so pre-rendering the rest was pure waste. Then recompute the follow against the fresh map.
    void rebuild();

    //! Open the source (PDF via QPdfDocument kept alive for on-demand page renders; images re-opened per page) and fill
    //! m_pages with one placeholder entry per recognised page. Sets m_pageCount; leaves every entry's url empty.
    void prepareLazyPages(const ProofingMap& map);

    //! Render page `index` to a PNG and fill its m_pages entry if not already done (cached by a non-empty url). Returns true
    //! when the page has a rendered PNG after the call. Emits changed() when it fills a page so a bound QML Image re-reads.
    bool ensurePageRendered(int32_t index);

    //! Render a single source page to a QImage (PDF via the held m_pdfDoc; image via QImageReader frame-walk). Null on error.
    QImage renderPageImage(int32_t index) const;

    //! Scale (if needed), write <dir>/sheetN_gen.png, and return its { url, width, height, sheetWidth, sheetHeight } entry
    //! (empty map on failure). sheetW/sheetH are the Audiveris sheet-image dims for this page (0 -> fall back to render dims).
    QVariantMap savePageEntry(const QImage& image, int32_t index, int32_t sheetW, int32_t sheetH) const;

    //! Delete the PNGs written by the previous render (this instance's temp subdir only).
    void clearRendered();

    //! Per-instance temp subdir holding this strip's rendered page PNGs.
    QString renderDir() const;

    //! Drop + rebuild the per-notation selection subscription (called at load and whenever the current notation changes),
    //! then recompute the follow once for the now-current selection.
    void resubscribeSelection();

    //! Recompute currentPageIndex + the highlight rect from the current notation's selection against the held map, and
    //! emit followChanged. Safe to call with no selection / no map (clears hasCurrent).
    void updateFollow();

    //! Re-walk the current score read-only (scanScoreForBadTiming -- the SAME source the navigator uses) into the problem-
    //! measure set, then recompute the current-measure problem flag and emit followChanged if it flipped. Called on notation
    //! switch + on every undo-stack change, so fixing a measure drops its red the instant the walk no longer flags it.
    void rebuildProblemSet();

    //! Recompute m_currentMeasureIsProblem from m_currentMeasure against the cached problem set (no emit; the caller emits).
    void updateCurrentProblemFlag();

    //! Drive the band follow from a single POSITIONAL global measure index (pickup = 0): look it up in the held map and,
    //! if changed, update currentPageIndex + the highlight rect and emit followChanged. Shared tail of the selection path
    //! (updateFollow) and the hover path (the debounce timer). measure < 0 clears hasCurrent (selection cleared).
    void followMeasure(int32_t measure);

    //! Drive the band to the SCORE HEADER region on page 1: the rect [page-1 top -> first-measure scan top-Y], computed from the
    //! map's first measure (globalMeasureIndex == 0) -- page = that entry's pageIndex, rect = { x:0, y:0, w: pages[page].imageWidth,
    //! h: m0.y } in sheet-image pixel space. Sets m_currentIsHeader, forces the problem flag off, renders the page if needed, and
    //! emits followChanged so the band scrolls to the top and labels it "· header". No-op (clears nothing) when no map / no first
    //! measure is held. Reached from the hover sentinel (INotationInteraction::HOVERED_MEASURE_HEADER) and the selection path.
    void followHeaderRegion();

    //! Reprise 0.37.0: drive the band to the SCORE FOOTER region on the LAST page: the rect [last-measure scan bottom-Y -> page
    //! bottom], computed from the map's LAST measure (max globalMeasureIndex) -- page = that entry's pageIndex, rect = { x:0,
    //! y: m.y + m.h, w: pages[page].imageWidth, h: pages[page].imageHeight - (m.y + m.h) } in sheet-image pixel space. Sets
    //! m_currentIsFooter, forces the problem flag off, renders the page if needed, and emits followChanged so the band scrolls to
    //! the bottom and labels it "· footer". No-op (keeps the last follow) when no map / no measure / a degenerate (h <= 0) footer.
    //! The bottom-edge mirror of followHeaderRegion; reached from the hover sentinel (HOVERED_MEASURE_FOOTER).
    void followFooterRegion();

    //! Hover-follow entry (subscribed ALONGSIDE selectionChanged): a LEADING-edge + fixed-window throttle -- the first move
    //! applies immediately (snappy), then further moves within the window are latched and applied once per window (the
    //! trailing timeout), so a continuous sweep updates at a steady rate instead of only after the mouse fully stops.
    //! Ignores measure < 0 (empty canvas / non-measure) and no-map.
    void scheduleHoverFollow(int32_t measure);

    //! FIRST-MEASURE-ON-OPEN: as soon as BOTH the proofing map is held AND a notation is open, select the first note of
    //! measure 1 so selectionChanged fires and both proofing panels populate with NO hover required. Runs once per map
    //! generation and never overrides an existing selection; this is the ONE deliberate place the band drives the cursor.
    void maybeSelectFirstOnOpen();

    bool m_inited = false;
    bool m_hasMap = false;
    QVariantList m_pages;
    int32_t m_generation = 0;

    //! LAZY-RENDER state (set in rebuild, used by ensurePageRendered for on-demand per-page rendering). The band renders
    //! each page the first time the follow lands on it, not all up front -- so a multi-page .repr opens in one page's time.
    QString m_sourcePath;                       //! the proofing source (deskewed render if present, else the original scan)
    QString m_renderDir;                        //! this band's per-instance temp subdir for the rendered page PNGs
    bool m_sourceIsPdf = false;                 //! true -> render via m_pdfDoc; false -> QImageReader frame-walk
    int32_t m_pageCount = 0;                     //! recognised page count (== m_pages.size() once prepared)
    std::unique_ptr<QPdfDocument> m_pdfDoc;     //! kept alive across on-demand renders for a PDF source (null for images)
    bool m_inRebuild = false;                   //! guards ensurePageRendered from emitting changed() mid-rebuild (one emit at the end)

    int32_t m_currentPageIndex = -1;
    bool m_hasCurrent = false;
    int32_t m_rectX = 0;
    int32_t m_rectY = 0;
    int32_t m_rectW = 0;
    int32_t m_rectH = 0;
    int32_t m_currentMeasure = -1;

    //! POSITIONAL indices (pickup = 0) of every measure the bad-timing walk currently flags, so followMeasure can colour a
    //! followed problem measure red in O(log n). Rebuilt by rebuildProblemSet on notation switch + undo-stack change.
    std::set<int32_t> m_problemMeasures;
    //! true when m_currentMeasure is in m_problemMeasures (the QML binds currentMeasureIsProblem to pick red vs accent blue).
    bool m_currentMeasureIsProblem = false;

    //! true while the band is following the page-1 HEADER region (set by followHeaderRegion, cleared by followMeasure). Drives the
    //! "· header" label and forces the highlight blue (never red). See the currentIsHeader Q_PROPERTY.
    bool m_currentIsHeader = false;

    //! Reprise 0.37.0: true while the band is following the last-page FOOTER region (set by followFooterRegion, cleared by
    //! followMeasure + followHeaderRegion). Drives the "· footer" label and forces the highlight blue. See currentIsFooter.
    bool m_currentIsFooter = false;

    //! User-driven band zoom (mouse-wheel). 1.0 = fit-to-width; clamped to [0.25, 4.0] by setUserZoom. 0.18.2: the BAND
    //! DEFAULT is 0.5 (half fit-to-width) so a fresh import opens zoomed out; restored from the .repr per-document (0.18.2).
    double m_userZoom = 0.5;

    //! Receiver for the CURRENT notation's selectionChanged + hoveredMeasureChanged; reset (destroyed+recreated) on every
    //! notation switch so a previous notation's subscriptions never linger (the NotationSwitchListModel per-notation idiom).
    std::unique_ptr<muse::async::Asyncable> m_selectionReceiver;

    //! Debounce for hover-follow: a fast mouse sweep across measures fires many hoveredMeasureChanged notifications, so the
    //! band only applies the latest ~100ms after the mouse settles (prevents page/scroll thrash). Owned by this; one-shot.
    QTimer* m_hoverDebounce = nullptr;
    //! The most recent measure the mouse hovered (>= 0), latched for the debounce timer to apply; -1 = nothing pending.
    int32_t m_pendingHoverMeasure = -1;

    //! The map generation the FIRST-MEASURE-ON-OPEN auto-select has already run for (-1 = none yet). Guards it to once per
    //! map so switching scores / selecting elsewhere never re-yanks the cursor back to measure 1.
    int32_t m_autoSelectGeneration = -1;
};
}
