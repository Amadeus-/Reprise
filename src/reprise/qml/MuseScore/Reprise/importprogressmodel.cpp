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

#include "importprogressmodel.h"

#include <cstdint>
#include <set>
#include <vector>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QtPdf/QPdfDocument>

#include "global/translation.h"
#include "global/log.h"
#include "global/types/val.h"
#include "global/types/bytearray.h"
#include "global/io/path.h"
#include "global/serialization/zipreader.h"
#include "global/serialization/xmlstreamreader.h"
#include "global/serialization/json.h"

#include "async/notifylist.h"

#include "notation/imasternotation.h"
#include "notation/inotation.h"
#include "notation/inotationparts.h"
#include "notation/inotationelements.h"

#include "engraving/dom/masterscore.h"
#include "engraving/dom/part.h"
#include "engraving/dom/instrument.h"
#include "engraving/dom/score.h"
#include "engraving/dom/measurebase.h"
#include "engraving/dom/box.h"
#include "engraving/dom/property.h"
#include "engraving/style/style.h"
#include "engraving/style/styledef.h"

#include "reprise/reprisecommands.h"
#include "project/iopenprojectscenario.h"
#include "project/inotationproject.h"
#include "project/types/projecttypes.h"
#include "project/types/recentfile.h"

#include "internal/audiverisrunner.h"
#include "internal/scangeometrystripper.h"
#include "internal/proofingmapbuilder.h"

using namespace mu;
using namespace mu::reprise;
using namespace muse;

//! Minimum time (ms) the deskew "Straightening..." banner must stay up so it is perceptible. On a single-page scan the
//! straighten is a few ms, so without this floor the banner flashes sub-perceptibly and the user never sees it. When the
//! chunked deskew loop finishes faster than this, startRecognition is deferred by the remainder via a timer (NOT a sleep,
//! so the UI thread stays live and Cancel keeps working) -- see stepDeskew().
static constexpr int DESKEW_MIN_VISIBLE_MS = 700;

//! Backstop deadline (ms) for the import open -- purely a safety net, NOT how failure is normally detected. The open
//! outcome is taken from the open-scenario promise owned in openImported(): a declined open reports its error Ret the
//! instant it resolves, and a successful open is finalized by masterNotationChanged -- so a slow-but-valid open is never
//! a race, it is just a promise that has not resolved yet (the popup stays on "Opening score..." for exactly as long as
//! the open genuinely takes). This deadline exists only for the pathological case where the promise resolves ok yet no
//! master ever becomes current, so the popup can never hang forever. It is success-aware (reportOpenFailed() re-checks
//! masterNotation()) and deliberately far longer than any real open, so it can never mis-flag a legitimately slow import.
static constexpr int32_t OPEN_BACKSTOP_TIMEOUT_MS = 120000;

ImportProgressModel::ImportProgressModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: Nothing that resolves the IoC context may run here. iocCtxForQmlObject(this) is lazy: it reads
    //! qmlContext(this), which QML only attaches AFTER this C++ ctor returns. Touching a ContextInject (e.g.
    //! projectSession()) or iocContext() now trips the "QQmlContext is not set" assert, resolves to a null
    //! service, and crashes on first use. All context-dependent setup is deferred to initContext(), run from
    //! load() (driven by the popup's Component.onCompleted, by which point the context is live).
}

ImportProgressModel::~ImportProgressModel() = default;

void ImportProgressModel::initContext()
{
    if (m_runner)
    {
        return;
    }

    m_runner = std::make_shared<AudiverisRunner>(iocContext());

    QObject::connect(m_runner.get(), &AudiverisRunner::progressChanged, this, &ImportProgressModel::onRunnerProgress);
    QObject::connect(m_runner.get(), &AudiverisRunner::finished, this, &ImportProgressModel::onRunnerFinished);
    QObject::connect(m_runner.get(), &AudiverisRunner::outputLine, this, &ImportProgressModel::appendLog);
    QObject::connect(m_runner.get(), &AudiverisRunner::retryingAfterError, this, &ImportProgressModel::onRunnerRetrying);
    QObject::connect(m_runner.get(), &AudiverisRunner::preprocessing, this, &ImportProgressModel::onRunnerPreprocessing);

    //! Once the imported score becomes the current master (the open is async): fill the Done line with the real
    //! measure count.
    projectSession()->masterNotationChanged().onNotify(this, [this]()
    {
        if (!projectSession()->masterNotation())
        {
            return;
        }

        if (m_pendingDoneCounts)
        {
            m_pendingDoneCounts = false;
            updateDoneLine();
        }

        //! The imported score definitively opened -- this is the only reliable success signal (see OPEN_RESOLVE_TIMEOUT_MS).
        //! Finalize the Done state here, which also cancels the pending open-decline fallback (it checks m_awaitingOpen).
        if (m_awaitingOpen)
        {
            m_awaitingOpen = false;

            //! B3 (0.19.0, Reprise-local): collapse the title-frame gap. The MusicXML importer pads the title VBox height
            //! (resizeTitleBox + pass2 "add some height"), which can leave the frame taller than the scan's title area. Ensure
            //! the frame autosizes to its content and reset the padded stored height to the style default -- done BEFORE the
            //! auto-save so the .repr persists the tight frame. (Upstream importer untouched; this is a post-import fix-up.)
            tightenTitleFrame();

            //! 0.22.8 IMPORT-ONLY LYRICS FONT: if the user configured a non-default lyrics font in Reprise Preferences, overwrite
            //! THIS imported score's lyrics style (all verses) with it. A no-op at the default (Edwin/10pt), so muse's imported-
            //! lyrics behaviour is otherwise unchanged. Like tightenTitleFrame: a direct, non-undoable import-setup fix-up applied
            //! BEFORE the auto-save, so the .repr persists it; the global default style and every other score are untouched.
            applyImportLyricsFont();

            //! Reprise Phase C: the imported score is now open + current in THIS window -- persist the whole session
            //! as a .repr bundle before flipping to Done.
            autoSaveImportedAsRepr();

            setStatus("done");
            importProgressTracker()->reportFinished(true, std::string(), std::string());

            //! 0.17.2 generic-parts nudge: the imported score is now the current master in THIS window, so inspect its parts
            //! for Audiveris placeholders (read-only, O(parts)). Must run BEFORE surfaceImportConfirm() below, since the
            //! result is recorded into the snapshot (partialGenericParts) for the Confirm-the-basics dialog.
            m_genericParts = detectGenericParts();

            //! 0.19.0 "Confirm the basics": on EVERY successful import, record the partial facts (skipped pages / split /
            //! OCR dropped / generic parts) into the snapshot for the dialog's later tabs and open the confirm window now
            //! that the score is confirmed open + auto-saved. This REPLACES both the old "Import finished" notice and the
            //! clean-import auto-close below: the controller's showImportConfirm() DISMISSES this popup (settled) as part of
            //! opening the confirm dialog, so there is no separate auto-close here to race that teardown (the ticked-checkbox
            //! suppression bug). m_genericParts was just computed above; the other facts were captured at onRunnerFinished.
            surfaceImportConfirm();
        }
    });
}

void ImportProgressModel::load(const QString& pdfPath, const QString& pages, int dpi,
                               bool recognizeText, const QString& language, bool chordSymbols, bool lyricsAboveStaff)
{
    //! Resolve the IoC context + build the runner now (first call only) -- the QQmlContext is attached by the
    //! time Component.onCompleted calls load(), so this is safe here where the ctor was not.
    initContext();

    m_title = QFileInfo(pdfPath).fileName();
    m_sourcePath = pdfPath;
    m_pages = pages;
    m_dpi = dpi;
    m_pagesLabel = formatPagesLabel(pages, sourcePageCount(pdfPath));
    //! Retain the recognition options for the .repr manifest's import-provenance block (auto-save-on-import).
    m_recognizeText = recognizeText;
    m_language = language.trimmed().isEmpty() ? QString("eng") : language.trimmed();
    m_chordSymbols = chordSymbols;
    m_lyricsAboveStaff = lyricsAboveStaff;
    emit titleChanged();

    //! Reset ALL per-import state so every run starts independent of any earlier one (idempotent).
    m_currentPage = -1;
    m_totalPages = -1;
    m_logText.clear();
    emit logTextChanged();
    m_pendingDoneCounts = false;
    m_awaitingOpen = false;
    m_skippedPages.clear();
    m_multiMovement = false;
    m_textDropped = false;
    m_genericParts = false;

    //! PART 1 deskew: reset the chunk-loop state so each fresh import starts independent of any earlier one.
    m_deskewTotal = 0;
    m_deskewNext = 0;
    m_deskewAborted = false;

    //! Min-visible-duration: invalidate the banner timer so this run measures the "Straightening..." dwell from its own
    //! first preprocessing stage, not a stale earlier run's.
    m_deskewBannerTimer.invalidate();

    //! FIX 1: clear any recovery banner left from a prior run so each fresh import starts without it.
    m_retryNotice.clear();
    emit retryNoticeChanged();

    setStatus("running");
    m_indeterminate = true;
    m_percent = -1;
    m_stageText = muse::qtrc("reprise", "Starting Audiveris...");
    emit progressChanged();

    //! PART 1 deskew: before recognition, straighten each selected page. beginDeskew() opens the input and arms the
    //! per-page state; when it has at least one page to process, drive it CHUNKED (one page per event-loop turn via a
    //! single-shot timer) so the popup stays responsive and Cancel works between pages. The loop (stepDeskew) finishes by
    //! starting recognition on the straightened PDF, or on the original when the regression gate left it a no-op. When
    //! beginDeskew() returns false (nothing to process), start recognition directly on the original, exactly as before.
    if (m_runner->beginDeskew(io::path_t(pdfPath), pages, dpi))
    {
        m_deskewTotal = m_runner->deskewPageCount();
        m_deskewNext = 0;
        //! Kick the first step on the next event-loop turn so the popup paints before any page is straightened.
        QTimer::singleShot(0, this, [this]() { stepDeskew(); });
        return;
    }

    startRecognition(pdfPath);
}

void ImportProgressModel::startRecognition(const QString& inputPath)
{
    RecognitionOptions options;
    options.recognizeText = m_recognizeText;
    options.language = m_language.trimmed().isEmpty() ? QString("eng") : m_language.trimmed();
    options.chordSymbols = m_chordSymbols;
    options.lyricsAboveStaff = m_lyricsAboveStaff;

    //! PART 2 smart-deskew ladder: tell the runner the RAW original scan + whether THIS input is the pre-deskewed render, so a
    //! deskewed-input failure can retry on the raw original (which Audiveris self-deskews). inputPath differs from m_sourcePath
    //! exactly when the deskew loop produced a straightened PDF (finishDeskew returned non-empty); for a no-op deskew or an
    //! image import inputPath == m_sourcePath, so inputWasDeskewed is correctly false.
    m_runner->setRetryContext(io::path_t(m_sourcePath), inputPath != m_sourcePath);

    //! PART A fix: a DESKEWED selected-pages PDF already contains ONLY the selected pages, renumbered 1..n -- so passing the
    //! ORIGINAL page numbers via '-sheets' (e.g. "5" on a now-1-page render) would select a sheet that no longer exists and
    //! recognise the wrong page / nothing. Feed Audiveris 'all' for a deskewed input (process every page it holds, which ARE
    //! the selected pages); the original input keeps the real page selection. Same deskew test as setRetryContext above.
    const bool inputIsDeskewed = (inputPath != m_sourcePath);
    const QString recognitionPages = inputIsDeskewed ? QString("all") : m_pages;

    const bool started = m_runner->start(io::path_t(inputPath), recognitionPages, m_dpi, options);
    if (!started)
    {
        //! FIX 2: route to the dedicated error window (deferred, so the popup finishes constructing first).
        const QString message = muse::qtrc("reprise", "Audiveris was not found.");
        importProgressTracker()->reportFinished(false, message.toStdString(), std::string());
        importProgressTracker()->requestErrorWindow();
    }
}

void ImportProgressModel::stepDeskew()
{
    //! Cancelled mid-deskew -> abort before touching the runner again. cancel() set the flag and already reported aborted,
    //! so there is nothing more to do here (no recognition is started).
    if (m_deskewAborted || !m_runner)
    {
        return;
    }

    if (m_deskewNext >= m_deskewTotal)
    {
        //! Every selected page processed. finishDeskew() returns the straightened multi-page PDF, or EMPTY when no page
        //! actually needed correction (the regression gate) -> feed Audiveris the ORIGINAL untouched (byte-identical).
        const muse::io::path_t deskewed = m_runner->finishDeskew();
        const QString nextInput = deskewed.empty() ? m_sourcePath : deskewed.toQString();

        //! Min-visible-duration: a single-page deskew can finish in a few ms, so the "Straightening..." banner would flash
        //! sub-perceptibly. Hold it up for at least DESKEW_MIN_VISIBLE_MS measured from when it first appeared; if less has
        //! elapsed, defer startRecognition by the remainder via a single-shot timer (NOT a UI-thread sleep -- the popup
        //! stays live and Cancel still works). The deferred turn re-checks m_deskewAborted so a Cancel during the hold
        //! aborts cleanly instead of starting recognition. Applies only to a deskew run: this branch is reached solely via
        //! the chunk loop (load() enters it only when beginDeskew armed pages), and the timer is started only by the deskew
        //! preprocessing signal -- a no-deskew import never gets here.
        const qint64 elapsed = m_deskewBannerTimer.isValid() ? m_deskewBannerTimer.elapsed() : DESKEW_MIN_VISIBLE_MS;
        const int remaining = static_cast<int>(DESKEW_MIN_VISIBLE_MS - elapsed);
        if (remaining > 0)
        {
            QTimer::singleShot(remaining, this, [this, nextInput]()
            {
                if (m_deskewAborted || !m_runner)
                {
                    return;
                }

                startRecognition(nextInput);
            });
            return;
        }

        startRecognition(nextInput);
        return;
    }

    //! Process one page, then yield to the event loop so the bar + stage text repaint and Cancel stays responsive.
    m_runner->deskewStep(m_deskewNext);
    ++m_deskewNext;
    QTimer::singleShot(0, this, [this]() { stepDeskew(); });
}

void ImportProgressModel::onRunnerPreprocessing(int page, int total, const QString& stageHuman)
{
    //! PART 1 deskew progress: a determinate per-page bar with the already-localised straighten stage (mirrors
    //! onRunnerRetrying's banner idiom). Shown before the recognition stage; recognition's own progressChanged replaces it
    //! once Audiveris starts.
    //! Min-visible-duration: start the dwell clock the FIRST time the banner is shown, so stepDeskew() can hold it up for
    //! at least DESKEW_MIN_VISIBLE_MS even when a single-page deskew finishes in a few ms.
    if (!m_deskewBannerTimer.isValid())
    {
        m_deskewBannerTimer.start();
    }

    m_stageText = stageHuman;
    if (total > 0)
    {
        m_percent = (page * 100) / total;
        m_indeterminate = false;
    }
    else
    {
        m_percent = -1;
        m_indeterminate = true;
    }

    emit progressChanged();
}

void ImportProgressModel::cancel()
{
    if (m_runner)
    {
        m_runner->cancel();
    }

    //! PART 1 deskew: abort a chunked straighten in flight -- the next scheduled stepDeskew() turn returns immediately
    //! instead of processing another page or starting recognition.
    m_deskewAborted = true;

    m_pendingDoneCounts = false;
    m_awaitingOpen = false;

    //! FIX 1: clear the single-import guard. Cancel does NOT go through reportFinished (it is not an error) nor the
    //! success popup-close path, so without this the tracker's active flag -- and thus the greyed New-Scan command --
    //! would stick set after a cancel. reportAborted clears active without recording an error.
    importProgressTracker()->reportAborted();

    emit closeRequested();
}

void ImportProgressModel::registerPopupWindow(QObject* window)
{
    //! Called from the popup QML's Component.onCompleted with root.window (the dialog's QQuickWindow). Hand it to the
    //! app-lifetime tracker so the controller can close + settle this window on the success auto-close (see the
    //! masterNotationChanged handler). Held as a QPointer in the tracker, so it safely auto-nulls if closed elsewhere.
    importProgressTracker()->setProgressWindow(window);
}

void ImportProgressModel::onRunnerProgress(int percent, int sheet, int total, const QString& stageHuman)
{
    m_percent = percent;
    m_indeterminate = (percent < 0);

    if (total > 0)
    {
        m_totalPages = total;
    }

    if (sheet > 0)
    {
        m_currentPage = sheet;
    }

    if (total > 0 && sheet > 0)
    {
        //: %1 = current page number, %2 = total pages; an em-dash + a friendly step label (e.g. "reading notes...") follow.
        m_stageText = muse::qtrc("reprise", "Analyzing page %1 of %2").arg(sheet).arg(total)
                      + " " + QChar(0x2014) + " " + stageHuman;
    }
    else
    {
        m_stageText = stageHuman;
    }

    //! Mirror into the app-lifetime tracker so reprise.get-import-progress can report it after this popup is gone.
    importProgressTracker()->reportProgress(percent, m_currentPage > 0 ? m_currentPage : 0,
                                            m_totalPages > 0 ? m_totalPages : 0, stageHuman.toStdString());

    emit progressChanged();
}

QString ImportProgressModel::progressCaption() const
{
    if (m_status == "error")
    {
        return QString();
    }

    const int total = m_totalPages;
    int current = m_currentPage > 0 ? m_currentPage : (total > 0 ? 1 : -1);

    //! Defensive: never display current > total (the runner already clamps, but guard the caption too).
    if (total > 0 && current > total)
    {
        current = total;
    }

    if (total > 0 && current > 0)
    {
        return muse::qtrc("reprise", "Page %1 of %2").arg(current).arg(total);
    }

    return QString();
}

void ImportProgressModel::appendLog(const QString& line)
{
    if (!m_logText.isEmpty())
    {
        m_logText += '\n';
    }
    m_logText += line;

    //! Cap the retained log so a very long run cannot grow it without bound (keep the most recent output).
    static const int MAX_LOG_CHARS = 40000;
    if (m_logText.size() > MAX_LOG_CHARS)
    {
        m_logText = m_logText.right(MAX_LOG_CHARS);
    }

    emit logTextChanged();
}

void ImportProgressModel::onRunnerRetrying()
{
    //! FIX 1: the #711 edge-probe crash was hit and the runner is re-running on a white-margin-padded copy -- a full
    //! SECOND recognition pass. Surface a persistent banner so the restart reads as a recovery step, not a silent
    //! duplicate run. The em-dash is injected via QChar(0x2014) to keep this source ASCII (matching this file's idiom).
    const QString dash = QString(QChar(0x2014));
    m_retryNotice = muse::qtrc("reprise", "A page had trouble %1 retrying to recover your music...").arg(dash);
    emit retryNoticeChanged();
}

QString ImportProgressModel::formatPagesLabel(const QString& pages, int totalPages) const
{
    const QString trimmed = pages.trimmed();

    //! ALL pages -> "Pages: 1-N" once the source page count is known; a plain "All pages" when it could not be read.
    if (trimmed.isEmpty() || trimmed.compare("all", Qt::CaseInsensitive) == 0)
    {
        if (totalPages > 0)
        {
            return muse::qtrc("reprise", "Pages: 1-%1").arg(totalPages);
        }

        return muse::qtrc("reprise", "All pages");
    }

    //! Parse the selection into a sorted, unique set of 1-based page numbers so the label reflects the REAL selected source
    //! page(s) -- singular "Page: N" for one, "Pages: A-B" for a contiguous run, a comma list otherwise -- not a 0-based ordinal.
    std::set<int32_t> pageSet;
    const QStringList tokens = trimmed.split(',', Qt::SkipEmptyParts);
    for (const QString& rawToken : tokens)
    {
        const QString token = rawToken.trimmed();
        if (token.isEmpty())
        {
            continue;
        }

        const int32_t dash = token.indexOf('-');
        if (dash > 0)
        {
            bool okLo = false;
            bool okHi = false;
            const int32_t lo = token.left(dash).trimmed().toInt(&okLo);
            const int32_t hi = token.mid(dash + 1).trimmed().toInt(&okHi);
            if (okLo && okHi && lo >= 1 && hi >= lo)
            {
                for (int32_t n = lo; n <= hi; ++n)
                {
                    pageSet.insert(n);
                }
            }
        }
        else
        {
            bool ok = false;
            const int32_t n = token.toInt(&ok);
            if (ok && n >= 1)
            {
                pageSet.insert(n);
            }
        }
    }

    //! Unparseable selection -> show it verbatim with the plural label (never crash on a hand-typed range).
    if (pageSet.empty())
    {
        return muse::qtrc("reprise", "Pages: %1").arg(trimmed);
    }

    if (pageSet.size() == 1)
    {
        return muse::qtrc("reprise", "Page: %1").arg(*pageSet.begin());
    }

    const int32_t lo = *pageSet.begin();
    const int32_t hi = *pageSet.rbegin();
    //! A contiguous ascending run -> "Pages: A-B"; a sparse set -> an explicit "Pages: a, b, c" list.
    if (static_cast<int32_t>(pageSet.size()) == (hi - lo + 1))
    {
        return muse::qtrc("reprise", "Pages: %1-%2").arg(lo).arg(hi);
    }

    QStringList parts;
    for (int32_t p : pageSet)
    {
        parts << QString::number(p);
    }

    return muse::qtrc("reprise", "Pages: %1").arg(parts.join(", "));
}

int ImportProgressModel::sourcePageCount(const QString& path) const
{
    if (path.isEmpty())
    {
        return 0;
    }

    const QString suffix = QFileInfo(path).suffix().toLower();
    if (suffix == "pdf")
    {
        QPdfDocument doc;
        if (doc.load(path) == QPdfDocument::Error::None && doc.status() == QPdfDocument::Status::Ready)
        {
            const int n = doc.pageCount();

            return n > 0 ? n : 0;
        }

        return 0;
    }

    //! Image (incl. multi-frame TIFF): imageCount() primes qtiff's directory count and returns the frame count (1 for a
    //! plain single-frame image). 0 reported -> treat a real file as a single page.
    QImageReader reader(path);
    const int n = reader.imageCount();

    return n > 0 ? n : 1;
}

void ImportProgressModel::updateDoneLine()
{
    const int pages = m_runner ? m_runner->pageCount() : m_totalPages;

    int measures = 0;
    const notation::IMasterNotationPtr master = projectSession()->masterNotation();
    if (master && master->masterScore())
    {
        measures = static_cast<int>(master->masterScore()->nmeasures());
    }

    if (measures > 0 && pages > 0)
    {
        const QString measuresText = (measures == 1)
                                     ? muse::qtrc("reprise", "%1 measure").arg(measures)
                                     : muse::qtrc("reprise", "%1 measures").arg(measures);
        const QString pagesText = (pages == 1)
                                  ? muse::qtrc("reprise", "%1 page").arg(pages)
                                  : muse::qtrc("reprise", "%1 pages").arg(pages);

        //: Done line, e.g. "Done - recognized 21 measures across 3 pages." (%1 = measures, %2 = pages); the dash is an em-dash.
        m_stageText = muse::qtrc("reprise", "Done") + " " + QChar(0x2014) + " "
                      + muse::qtrc("reprise", "recognized %1 across %2").arg(measuresText).arg(pagesText);
    }
    else
    {
        m_stageText = muse::qtrc("reprise", "Done");
    }

    emit progressChanged();
}

void ImportProgressModel::onRunnerFinished(bool ok, const QString& outputPath, const QString& error, const QString& tail)
{
    if (!ok)
    {
        //! FIX 2: route failure to the dedicated "Recognition failed" window instead of showing it in-place. Record the
        //! message + a tail of Audiveris output in the snapshot, then ask the app-lifetime controller to close this popup
        //! and open the error window (it reads the snapshot back). The popup never doubles as the error view.
        const QString message = error.isEmpty() ? muse::qtrc("reprise", "Audiveris could not recognise this scan.") : error;
        const QString fullLog = m_runner ? m_runner->fullLog() : tail;
        const QString logPath = m_runner ? m_runner->logFilePath() : QString();
        importProgressTracker()->reportFinished(false, message.toStdString(), fullLog.toStdString(), logPath.toStdString());
        importProgressTracker()->requestErrorWindow();
        return;
    }

    //! Reprise degenerate-scan guard: a scan that recognised no usable parts yields MusicXML with zero <score-part>
    //! entries. Opening it lays out a score with zero visible parts, which the engraving instrument-name layout has
    //! no valid position to compute. Refuse GRACEFULLY here with a clear message (surfaced in the popup AND via
    //! reprise.get-import-errors) instead. A count of -1 means "could not inspect the file" -> fail open (proceed to
    //! open; the engraving layout guard still prevents a hard crash if such a score ever reaches it).
    const int partCount = recognizedPartCount(outputPath);
    if (partCount == 0)
    {
        //! FIX 2: degenerate scan (no recognised parts) -> the dedicated error window, not an in-place error state.
        const QString message = muse::qtrc("reprise", "No music could be recognised in this scan. Try a clearer or higher-resolution scan.");
        const QString fullLog = m_runner ? m_runner->fullLog() : QString();
        const QString logPath = m_runner ? m_runner->logFilePath() : QString();
        importProgressTracker()->reportFinished(false, message.toStdString(), fullLog.toStdString(), logPath.toStdString());
        importProgressTracker()->requestErrorWindow();
        return;
    }

    //! Capture the skip-invalid result from the runner NOW (before the score opens): the pages Audiveris could not read (and
    //! why), and whether the survivors were split into movements. Recorded into the snapshot later by surfaceImportConfirm()
    //! at the Done site, after the score is confirmed open, for the Confirm-the-basics dialog.
    if (m_runner)
    {
        m_skippedPages = m_runner->skippedPages();
        m_multiMovement = m_runner->producedMultipleMovements();
        //! PART 2 smart-deskew ladder: capture whether OCR was dropped by the notes-only retry, so the Done site surfaces the
        //! "imported the notes only" notice.
        m_textDropped = m_runner->droppedTextOnRetry();
    }

    //! Recognition succeeded: show a full determinate bar and open the score. The score is NOT "Done" until it actually
    //! opens, so keep the status "running" with an interim "Opening score..." line -- the popup then neither flashes the
    //! gold check nor auto-closes before the open resolves. The Done state (with the real measure + page counts filled
    //! by updateDoneLine) and the auto-close are finalized on the next master-notation change once the imported score
    //! becomes the current master; a declined open (score too corrupt/incomplete to open) is caught by the bounded
    //! fallback armed in openImported() and surfaced as a graceful error instead of a silent "Done".
    m_percent = 100;
    m_indeterminate = false;
    const int pages = m_runner ? m_runner->pageCount() : m_totalPages;
    if (pages > 0)
    {
        m_totalPages = pages;
        m_currentPage = pages;
    }
    m_stageText = muse::qtrc("reprise", "Opening score...");
    emit progressChanged();

    openImported(outputPath);
}

void ImportProgressModel::openImported(const QString& outputPath)
{
    //! Reprise Two-Pane Proofing (Phase A1): capture the scan<->score coordinate map from Audiveris's .omr book NOW,
    //! while the recognition temp dir still exists and before the score opens. Keyed by global measure index (positional,
    //! 0-based, pickup included) -> its pixel rect on the scan page; the read-only reprise.get-proofing-map MCP query and
    //! (later, A2/A3) the top strip + follow loop consume it. BEST-EFFORT: any failure leaves no map (the proofing view
    //! simply stays unavailable) and never blocks the import. It uses the Audiveris .omr geometry, independent of the
    //! scan-geometry strip below (which only affects the MuseScore score's own re-engraved layout).
    if (m_runner)
    {
        const QString omrPath = m_runner->omrPath().toQString();
        if (!omrPath.isEmpty())
        {
            //! Pass the pre-strip Audiveris MusicXML (outputPath) too, so the per-NOTE head boxes are captured
            //! alongside the measure rects (Phase B1): its note order == the score about to open (the strip below
            //! preserves every musical value), giving each note box a runtime-computable key for B2's magnifier.
            //! PART 1 LIVE PROOFING: the band/magnifier must render the page the boxes are actually in -- that is the
            //! input Audiveris consumed (the deskewed PDF when a page was straightened, else the original), NOT the
            //! literal m_sourcePath. consumedInputPath() is exactly that post-preprocessing input; fall back to
            //! m_sourcePath only if it is somehow empty. (The .repr save path below is PART 2 and still uses m_sourcePath.)
            const QString scanPath = m_runner->consumedInputPath().toQString();
            const QString proofingSource = scanPath.isEmpty() ? m_sourcePath : scanPath;
            //! PART A fix: a DESKEWED selected-pages render holds ONLY the selected pages (renumbered 0..n-1), the ORIGINAL
            //! holds every page -- so buildFromOmr must know which, to set each sheet's sourcePage (render ordinal vs real
            //! sheet#-1). The deskew case is exactly consumedInputPath != the original m_sourcePath (same test as the .repr
            //! dual-storage + setRetryContext below).
            const bool sourceIsDeskewedSubset = (!scanPath.isEmpty() && scanPath != m_sourcePath);
            const ProofingMap pmap = ProofingMapBuilder::buildFromOmr(omrPath, proofingSource, m_dpi, outputPath,
                                                                      sourceIsDeskewedSubset);
            if (pmap.valid)
            {
                proofingMapService()->setMap(pmap);
                ProofingMapBuilder::logMap(pmap);
            }
            else
            {
                LOGW() << "Reprise: proofing-map capture produced no measures from " << omrPath;
            }
        }
        else
        {
            LOGW() << "Reprise: proofing-map capture skipped; no .omr book found for this import";
        }
    }

    //! Reprise scan-geometry strip: Audiveris bakes the SCAN's layout into its MusicXML (per-measure widths,
    //! system/page breaks, absolute positions, page/system/staff layout, slur beziers) and emits the title as
    //! scan-positioned <credit>s that overprint the metadata-built title frame -- so MuseScore mirrors the scan
    //! (stretched sparse bars, a doubled title) instead of engraving its own clean layout. Post-process the produced
    //! MusicXML to strip that geometry + de-duplicate the title credits, then open the cleaned SIBLING file instead.
    //! Applied UNCONDITIONALLY to every import. SAFE: on ANY failure stripToSibling returns empty and we fall back to
    //! opening the ORIGINAL unmodified file (a layout nicety must never block an import).
    QString pathToOpen = outputPath;
    const QString strippedPath = ScanGeometryStripper::stripToSibling(outputPath);
    if (!strippedPath.isEmpty())
    {
        pathToOpen = strippedPath;
        LOGI() << "Reprise: opening scan-geometry-stripped MusicXML: " << strippedPath;
    }

    else
    {
        LOGW() << "Reprise: scan-geometry strip failed; opening original unmodified file: " << outputPath;
    }

    //! Remember the temp file actually opened: the open adds it to the recent list, and the .repr auto-save removes it
    //! again in favour of the saved .repr.
    m_strippedOpenPath = pathToOpen;

    //! Hand the produced MusicXML to MuseScore's native open path; a .mxl/.xml routes through MusicXmlReader.
    //! Arm the Done-line measure count for the score about to open, mark the open as awaited, then open it.
    m_pendingDoneCounts = true;
    m_awaitingOpen = true;

    //! Was a score already open in THIS instance before this import opened? If so, MuseScore routes the open to a SEPARATE
    //! instance (OpenProjectScenario::openProject step 4 -> openNewWindow -> QProcess::startDetached), so setProject() is
    //! never called here and masterNotationChanged never fires in this instance -- the only signal the in-window success
    //! path relies on. That case is finalized off the resolved promise below (finalizeOpenedInNewWindow). When no score was
    //! open, the import opens in-window, setProject() fires masterNotationChanged synchronously, and that handler finalizes
    //! Done (real counts) exactly as before -- so the promise path leaves it alone.
    const bool hadProjectBefore = (projectSession()->project() != nullptr);

    //! Open through MuseScore's own open scenario and OWN the resulting promise, so the REAL open outcome is visible
    //! here. The equivalent command://project/open dispatch swallows that outcome (its dispatch Ret is always ok --
    //! ProjectActionsController::runAsync discards the async result), which is why 0.12.3 had to INFER failure from a
    //! fixed wall-clock timer. A large multi-sheet score can take far longer to open than any fixed window (the #711
    //! pad+retry alone is two Audiveris passes), so that 8s timer false-flagged slow-but-valid opens as failures. With
    //! the promise owned, a declined open (MusicXML too corrupt/incomplete for the reader to accept -> an error Ret, or
    //! the user declining the force-load prompt) reports its error the INSTANT it resolves -- no race -- while a
    //! successful open is still finalized by masterNotationChanged (Done counts). A slow open is
    //! simply a promise that has not resolved yet, so it can never be mistaken for a failure however long it takes.
    //! Reprise Phase 1: suppress the "file is corrupted" dialog for THIS scan-import open. OMR routinely produces
    //! incomplete / over-long measures, and the Bad-timing navigator now surfaces every one of them as a clickable
    //! worklist row -- so the modal corruption dialog on open would be a duplicate notification. One-shot, honoured only
    //! by this open (ordinary File > Open of a .repr/.mscz still shows the dialog). See OpenProjectScenario::loadWithFallback.
    //! Reprise 0.18.4: force MuseScore's DEFAULT typefaces for this scan import, so Audiveris's declared fonts -- notably a
    //! sans-serif lyric-font in its MusicXML <defaults>, which would otherwise bake into lyricsOdd/EvenFontFace and leave
    //! lyrics mismatched against the Edwin used everywhere else -- are IGNORED, and lyrics/text use the clean style defaults
    //! (Edwin). The font analog of the scan-geometry strip above. Import-scoped override (does NOT write the user's global
    //! MusicXML preference); mirrors consoleapp.cpp's --import useDefaultFont path.
    musicXmlConfiguration()->setNeedUseDefaultFontOverride(true);

    //! Reprise 0.18.5: infer text TYPE from content for this scan import. Audiveris exports tempo words (Moderato, Allegro,
    //! ...) as generic staff-text <words> directions; MuseScore's text-type inference reclassifies those to proper TempoText
    //! (bold, system-anchored), infers credits/subtitles, converts metronome fraction glyphs, and drops the "legally
    //! downloaded" notice. Import-scoped override (does NOT write the user's global MusicXML preference).
    musicXmlConfiguration()->setInferTextTypeOverride(true);

    const QUrl url = QUrl::fromLocalFile(pathToOpen);
    openProjectScenario()->openProject(muse::rcommand::Params{
        { "url", muse::Val(url.toString()) },
        { "reprise_suppress_corruption_prompt", muse::Val(true) }
    })
    .onResolve(this, [this, hadProjectBefore](const muse::Ret& ret)
    {
        //! A genuine open failure: reportOpenFailed() (it re-checks master-presence, so an ok-looking resolve can never
        //! mis-flag a score that is in fact present).
        if (!ret)
        {
            reportOpenFailed();
            return;
        }

        //! Open succeeded. In-window (no score was open): setProject() already fired masterNotationChanged synchronously,
        //! which finalized Done and cleared m_awaitingOpen -- nothing to do here. New-window (a score was already open):
        //! the import opened in a SEPARATE instance, masterNotationChanged never fires here, so finalize Done off this
        //! resolved promise. m_awaitingOpen keeps it exactly-once (and no-ops if the in-window handler already finalized).
        if (hadProjectBefore && m_awaitingOpen)
        {
            finalizeOpenedInNewWindow();
        }
    });

    //! Backstop ONLY (see OPEN_BACKSTOP_TIMEOUT_MS): the owned promise above is the normal success/failure signal. This
    //! generous, success-aware deadline exists solely for the pathological case where the promise resolves ok yet no
    //! master ever becomes current, so the popup can never hang on the interim "Opening score..." forever. Deliberately
    //! far longer than any real open, so it can never race a legitimately slow import.
    QTimer::singleShot(OPEN_BACKSTOP_TIMEOUT_MS, this, [this]() { reportOpenFailed(); });

    return;
}

void ImportProgressModel::autoSaveImportedAsRepr()
{
    const project::INotationProjectPtr project = projectSession()->project();
    if (!project || m_sourcePath.isEmpty())
    {
        return;
    }

    //! Target folder = the user's Scores folder; fall back to the scan's own folder if it is not configured.
    QString dir = projectConfiguration() ? projectConfiguration()->userProjectsPath().toQString() : QString();
    if (dir.isEmpty())
    {
        dir = QFileInfo(m_sourcePath).absolutePath();
    }
    QDir().mkpath(dir);

    //! De-dupe the name so repeated imports of the SAME scan never clobber an existing bundle: "<scan>.repr", then
    //! "<scan> (2).repr", "<scan> (3).repr", ... . The .repr suffix is defined canonically in project/internal/reprfile.h.
    const QString base = QFileInfo(m_sourcePath).completeBaseName();
    QString candidate = dir + "/" + base + ".repr";
    for (int n = 2; QFileInfo::exists(candidate); ++n)
    {
        candidate = dir + "/" + base + " (" + QString::number(n) + ").repr";
    }

    //! Build the manifest "import" provenance object (feeds the backlogged recent-list page-range display).
    muse::JsonObject import;
    import.set("pages", (m_pages.trimmed().isEmpty() ? QString("all") : m_pages).toStdString());
    import.set("dpi", m_dpi);
    import.set("recognizeText", m_recognizeText);
    import.set("language", m_language.toStdString());
    import.set("chordSymbols", m_chordSymbols);
    import.set("lyricsAboveStaff", m_lyricsAboveStaff);
    const muse::ByteArray importBytes = muse::JsonDocument(import).toJson(muse::JsonDocument::Format::Compact);
    const std::string importJson(importBytes.constChar(), importBytes.size());

    const QString suffix = QFileInfo(m_sourcePath).suffix().toLower();

    //! PART 2 dual-storage: also hand the deskewed render Audiveris actually consumed, so the .repr stores BOTH the
    //! literal original (m_sourcePath) AND the straightened render -- a reopen then reproduces the aligned band. Only when
    //! a page was really deskewed (consumedInputPath != m_sourcePath); otherwise the proofing-scan args stay empty and the
    //! bundle is byte-identical to today (original only).
    const QString consumed = m_runner ? m_runner->consumedInputPath().toQString() : m_sourcePath;
    const bool deskewed = (!consumed.isEmpty() && consumed != m_sourcePath);
    const io::path_t proofingScanPath = deskewed ? io::path_t(consumed) : io::path_t();
    const std::string proofingScanSuffix = deskewed ? QFileInfo(consumed).suffix().toLower().toStdString() : std::string();

    project->setReprBundleInfo(io::path_t(m_sourcePath), suffix.toStdString(), importJson,
                               proofingScanPath, proofingScanSuffix,
                               m_runner ? m_runner->deskewAnglesDeg() : std::vector<double>());

    const io::path_t reprPath(candidate);
    const muse::Ret ret = project->save(reprPath, project::SaveMode::SaveAs);
    if (!ret)
    {
        LOGW() << "Reprise: auto-save as .repr failed: " << ret.toString();
        return;
    }

    //! Point the recent list at the saved .repr (replace the throwaway stripped-MusicXML temp the open added).
    if (recentFilesController())
    {
        if (!m_strippedOpenPath.isEmpty())
        {
            recentFilesController()->removeRecentFile(io::path_t(m_strippedOpenPath));
        }
        recentFilesController()->prependRecentFile(project::RecentFile(reprPath));
    }

    LOGI() << "Reprise: imported scan auto-saved as .repr: " << candidate;

    return;
}

void ImportProgressModel::reportOpenFailed()
{
    if (!m_awaitingOpen)
    {
        return;   //! the open already resolved to success (masterNotationChanged finalized it) or failure fired once
    }

    if (projectSession()->masterNotation())
    {
        return;   //! a score is present -> the open succeeded; let the success path finalize it
    }

    //! Definitively no score opened -- refuse GRACEFULLY, consistent with the zero-part guard (status = error +
    //! reprise.get-import-errors), never a silent "Done".
    m_awaitingOpen = false;
    m_pendingDoneCounts = false;

    //! FIX 2: the produced score never opened -> the dedicated error window, not a silent "Done" and not an in-place error.
    const QString message = muse::qtrc("reprise", "Reprise could not produce a usable score from this scan - it may be too "
                                                  "incomplete or damaged to open.");
    importProgressTracker()->reportFinished(false, message.toStdString(), std::string());
    importProgressTracker()->requestErrorWindow();

    return;
}

void ImportProgressModel::finalizeOpenedInNewWindow()
{
    if (!m_awaitingOpen)
    {
        return;   //! already finalized (in-window success path) or failed once
    }

    //! The imported score opened in a SEPARATE instance (see finalizeOpenedInNewWindow's declaration). The current master
    //! in THIS instance is still the previously-open score, so the armed measure-count read must NOT run here -- it would
    //! report the wrong score. Drop the pending count and show a plain "Done".
    m_awaitingOpen = false;
    m_pendingDoneCounts = false;
    m_stageText = muse::qtrc("reprise", "Done");
    emit progressChanged();
    setStatus("done");
    importProgressTracker()->reportFinished(true, std::string(), std::string());

    //! 0.19.0 "Confirm the basics" (new-window open path): same as the in-window Done site -- record the partial facts and open
    //! the confirm window now that the import's open has resolved. The controller's showImportConfirm() dismisses this popup as
    //! part of opening the dialog, so (like the in-window site) there is no separate auto-close here. m_genericParts stays false
    //! on this path (the imported score is not the current master in THIS instance, so it is never inspected).
    surfaceImportConfirm();

    return;
}

int ImportProgressModel::recognizedPartCount(const QString& outputPath) const
{
    QByteArray xml;

    const muse::io::path_t path(outputPath);
    const std::string suffix = muse::io::suffix(path);
    if (suffix == "mxl")
    {
        //! A .mxl is a ZIP: the real MusicXML is the rootfile named in META-INF/container.xml -- the same extraction
        //! MuseScore's own MusicXML importer uses (importmusicxml.cpp::extractRootfile).
        muse::ZipReader zip(path);
        if (!zip.exists() || zip.hasError())
        {
            return -1;
        }

        const muse::ByteArray container = zip.fileData("META-INF/container.xml");
        std::string rootfile;
        muse::XmlStreamReader e(container);
        while (e.readNextStartElement())
        {
            if (e.name() != "container")
            {
                break;
            }

            while (e.readNextStartElement())
            {
                if (e.name() != "rootfiles")
                {
                    break;
                }

                while (e.readNextStartElement())
                {
                    if (e.name() == "rootfile")
                    {
                        rootfile = e.attribute("full-path").toStdString();
                        break;
                    }
                }
            }
        }

        if (rootfile.empty())
        {
            return -1;
        }

        xml = zip.fileData(rootfile).toQByteArray();
    }
    else
    {
        QFile f(outputPath);
        if (!f.open(QIODevice::ReadOnly))
        {
            return -1;
        }

        xml = f.readAll();
        f.close();
    }

    if (xml.isEmpty())
    {
        return -1;
    }

    //! Count <score-part id=...> declarations (the <part-list> entries). "<score-partwise" has no space after
    //! "score-part", so the root element is never miscounted; every real <score-part> carries its id attribute first.
    return static_cast<int>(xml.count("<score-part id"));
}

void ImportProgressModel::setStatus(const QString& status)
{
    if (status == m_status)
    {
        return;
    }

    m_status = status;
    emit statusChanged();
}

void ImportProgressModel::surfaceImportConfirm()
{
    //! 0.19.0: the confirm dialog opens on EVERY successful import, so (unlike the former notice) there is NO early-return
    //! guard -- a perfectly clean import still records an empty report and opens the dialog below.

    //! Build the blessed per-page report, one "Page N: <reason> -- skipped" line per skipped page. The em-dash is injected as
    //! %2 (QChar(0x2014)) to keep this source ASCII, matching the existing QChar(0x2014) idiom in this file. The interior
    //! "some pages in the middle..." paragraph is NOT prepended here: it is rendered as its own paragraph in the notice QML,
    //! gated on the multiMovement flag passed below, so it never double-renders alongside this per-page list.
    const QString dash = QString(QChar(0x2014));
    QStringList lines;
    for (const QPair<int, QString>& p : m_skippedPages)
    {
        const int page = p.first;
        const QString& reason = p.second;
        if (reason == "low-res")
        {
            lines << muse::qtrc("reprise", "Page %1: resolution too low %2 skipped").arg(page).arg(dash);
        }
        else if (reason == "too-large")
        {
            lines << muse::qtrc("reprise", "Page %1: too large %2 skipped").arg(page).arg(dash);
        }
        else
        {
            //! "no-music" (and any unrecognised code) -> cover/title page or staves not found.
            lines << muse::qtrc("reprise", "Page %1: no music / cover %2 skipped").arg(page).arg(dash);
        }
    }

    const QString report = lines.join('\n');
    //! PART 2 smart-deskew ladder: m_textDropped carries the "OCR was dropped by the notes-only retry" state into the notice,
    //! so it can show the "couldn't read the text/lyrics -- imported the notes only" line (with or without any skipped pages).
    //! 0.17.2: m_genericParts carries the "instruments look like placeholders" state, so the notice can show the "best guess --
    //! open the Layout panel" nudge (with or without any skipped pages).
    importProgressTracker()->reportPartialImport(report.toStdString(), m_multiMovement, m_textDropped, m_genericParts);

    //! 0.19.0 modal guard: engage the single-import guard for the Confirm dialog NOW -- right after the success
    //! reportFinished(true,...) cleared active, so there is no event-loop turn in between and the New-Scan command never
    //! flickers enabled. It is released when the dialog is dismissed (ImportConfirmModel). Then open the dialog.
    importProgressTracker()->setConfirmActive(true);
    importProgressTracker()->requestConfirmWindow();

    return;
}

void ImportProgressModel::tightenTitleFrame()
{
    //! B3 (0.19.2 fix): shrink the head title VBox to FIT its contents. The MusicXML importer pads the title frame
    //! (resizeTitleBox sums each text bbox + one spatium, then pass2 "add some height" piles more on), and in the GUI render
    //! MuseScore's VBox autosize does NOT override an explicit stored boxHeight -- so autosize-on alone left it bloated (a big
    //! gap, composer pushed to the bottom). So we RECOMPUTE the compact height (resizeTitleBox's base: sum of the laid-out text
    //! bboxes + one spatium pad each, WITHOUT pass2's extra) and set it explicitly (autosize off). This is the import/Cancel
    //! path; the Confirm dialog's Save re-fits again from the cleaned credits. Direct setters (import setup, before the
    //! auto-save). Any missing link / un-laid-out text (total 0) -> leave the importer's height (fail safe).
    const notation::IMasterNotationPtr master = projectSession() ? projectSession()->masterNotation() : nullptr;
    mu::engraving::Score* score = (master && master->notation() && master->notation()->elements())
                                  ? master->notation()->elements()->msScore() : nullptr;
    if (!score)
    {
        return;
    }

    for (mu::engraving::MeasureBase* mb = score->first(); mb && !mb->isMeasure(); mb = mb->next())
    {
        if (!mb->isVBox())
        {
            continue;
        }

        mu::engraving::VBox* vbox = mu::engraving::toVBox(mb);
        const double padding = vbox->style().spatium();
        double total = 0.0;
        for (const mu::engraving::EngravingItem* e : vbox->el())
        {
            if (e && e->isText())
            {
                total += e->height() + padding;
            }
        }

        if (total > 0.0)
        {
            const mu::engraving::Spatium def = vbox->propertyDefault(mu::engraving::Pid::BOX_HEIGHT).value<mu::engraving::Spatium>();
            const mu::engraving::Spatium fit = mu::engraving::Spatium::fromAbsolute(total, vbox->spatium());
            vbox->setAutoSizeEnabled(false);
            vbox->setBoxHeight(fit > def ? fit : def);
        }

        break;   //! only the head title frame
    }

    return;
}

void ImportProgressModel::applyImportLyricsFont()
{
    //! 0.22.8 IMPORT-ONLY LYRICS FONT. Gate on hasCustomImportLyricsFont(): at the muse baseline (Edwin/10pt) this is false and
    //! we leave the imported score exactly as muse produced it (the open already forced the default lyric font via
    //! setNeedUseDefaultFontOverride). Only a user-chosen font restyles -- and only THIS freshly imported score's style, never the
    //! global default style and never any other score. Direct style setters (import setup, before the auto-save), matching
    //! tightenTitleFrame; styleChanged() marks the relayout so the new lyric font lands in the live view before the .repr save.
    if (!repriseConfiguration()->hasCustomImportLyricsFont())
    {
        return;
    }

    const notation::IMasterNotationPtr master = projectSession() ? projectSession()->masterNotation() : nullptr;
    mu::engraving::Score* score = (master && master->notation() && master->notation()->elements())
                                  ? master->notation()->elements()->msScore() : nullptr;
    if (!score)
    {
        return;
    }

    const muse::String face = muse::String::fromStdString(repriseConfiguration()->importLyricsFontFace());
    const double size = repriseConfiguration()->importLyricsFontSize();

    //! Both verse parities (odd + even), face + size -- so every lyric line matches the chosen font.
    score->style().set(mu::engraving::Sid::lyricsOddFontFace, face);
    score->style().set(mu::engraving::Sid::lyricsOddFontSize, size);
    score->style().set(mu::engraving::Sid::lyricsEvenFontFace, face);
    score->style().set(mu::engraving::Sid::lyricsEvenFontSize, size);

    //! Propagate the style change to the elements + trigger a full relayout (scanElements(updateStyle) + setLayoutAll()).
    score->styleChanged();

    LOGI() << "Reprise: applied import-only lyrics font '" << face << "' " << size << "pt to the imported score.";

    return;
}

bool ImportProgressModel::detectGenericParts() const
{
    //! Read-only inspection of the just-opened score's parts (the current master in THIS window at the Done site). Never
    //! mutates anything and is O(parts). Any missing link (no master / no notation / no parts) -> not generic (fail safe:
    //! never surface the nudge on an uninspectable score).
    const notation::IMasterNotationPtr master = projectSession()->masterNotation();
    if (!master || !master->notation() || !master->notation()->parts())
    {
        return false;
    }

    const muse::async::NotifyList<const mu::engraving::Part*> parts = master->notation()->parts()->partList();

    std::vector<std::string> ids;
    std::vector<int32_t> programs;
    ids.reserve(parts.size());
    programs.reserve(parts.size());

    for (const mu::engraving::Part* part : parts)
    {
        if (!part)
        {
            continue;
        }

        const mu::engraving::Instrument* instr = part->instrument();
        if (!instr)
        {
            continue;
        }

        const std::string musicXmlId = instr->musicXmlId().toStdString();
        ids.push_back(musicXmlId);

        //! Record the channel[0] program alongside the id (kept aligned with `ids`), for rule 1b and the rule-2 piano
        //! carve-out below. -1 means "no channel" (never a real GM program, so it never reads as piano/program-0).
        const mu::engraving::InstrChannel* chan = instr->channel(0);
        const int32_t program = chan ? static_cast<int32_t>(chan->program()) : -1;
        programs.push_back(program);

        //! RULE 1a: an Audiveris placeholder id -> generic. These two ids are what Audiveris emits (and the MusicXML importer
        //! preserves) when it could not identify the instrument; they are not MuseScore template ids.
        if (musicXmlId == "voice.oohs" || musicXmlId == "voice.aahs")
        {
            return true;
        }

        //! RULE 1b: the equivalent MIDI-program fallback for the same two placeholders (channel[0] program 53/54), in case the
        //! id was normalised away but the program survived. program() is the raw 0-based GM program byte.
        if (program == 53 || program == 54)
        {
            return true;
        }
    }

    //! RULE 2: 2+ parts that ALL share one identical, non-empty musicXmlId -> Audiveris fell back to a single generic
    //! instrument for every part. A single part is never flagged here (partCount >= 2 required); an all-empty-id set is not
    //! flagged either (empty is not a recognisable "same generic instrument" signal).
    if (ids.size() >= 2)
    {
        const std::string& first = ids.front();
        if (!first.empty())
        {
            bool allSame = true;
            for (const std::string& id : ids)
            {
                if (id != first)
                {
                    allSame = false;
                    break;
                }
            }

            if (allSame)
            {
                //! PIANO CARVE-OUT (0.17.2): a legitimate 2+-part piano piece (a duet / four-hands / two-piano score) has
                //! every part sharing the keyboard.piano id (GM program 0) -- that is a REAL, correctly recognised instrument,
                //! not an Audiveris generic collapse, so rule 2 must NOT fire for it. A genuine fallback to one identical OTHER
                //! real instrument for every part still fires. Rules 1a/1b are unaffected: a part that is actually a
                //! voice.oohs/voice.aahs or program 53/54 placeholder already tripped rule 1 above and returned true before we
                //! got here (e.g. the Saint-Saens two-piano scan where both ids are keyboard.piano but one part carries
                //! program 53 -> caught by rule 1b, never reaching this carve-out).
                const bool sharedIsPiano = (first == "keyboard.piano") || (!programs.empty() && programs.front() == 0);
                if (!sharedIsPiano)
                {
                    return true;
                }
            }
        }
    }

    return false;
}
