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

#include <memory>

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QPair>
#include <QString>
#include <qqmlintegration.h>

#include "modularity/ioc.h"
#include "async/asyncable.h"
#include "rcommand/commandtypes.h"
#include "project/iprojectsession.h"
#include "project/iopenprojectscenario.h"
#include "project/iprojectconfiguration.h"
#include "project/irecentfilescontroller.h"
#include "importexport/musicxml/imusicxmlconfiguration.h"

#include "internal/irepriseconfiguration.h"
#include "internal/iimportprogresstracker.h"
#include "internal/iproofingmapservice.h"

namespace mu::reprise {
class AudiverisRunner;

//! View-model behind the Reprise recognition progress popup. Owns the async Audiveris run: it starts the runner,
//! streams its parsed progress into bindable properties, and on success performs the import (opens the recognised
//! MusicXML with its native template-matched instruments), then flips to the Done state (and auto-closes if the user asked).
//! On failure it exposes the error state (message + a tail of Audiveris output). Cancel kills Audiveris and aborts.
class ImportProgressModel : public QObject, public muse::Contextable, public muse::async::Asyncable
{
    Q_OBJECT

    Q_PROPERTY(QString title READ title NOTIFY titleChanged)
    //! Gray sub-line parts (filename is `title`): "pages 1-3" style label and the scan dpi.
    Q_PROPERTY(QString pagesLabel READ pagesLabel NOTIFY titleChanged)
    Q_PROPERTY(int dpi READ dpi NOTIFY titleChanged)
    Q_PROPERTY(QString stageText READ stageText NOTIFY progressChanged)
    Q_PROPERTY(int percent READ percent NOTIFY progressChanged)
    Q_PROPERTY(bool indeterminate READ indeterminate NOTIFY progressChanged)
    //! "Page X of N" caption shown beneath the progress bar (empty until the page count is known).
    Q_PROPERTY(QString progressCaption READ progressCaption NOTIFY progressChanged)
    //! One of "running" | "done". (Failure no longer shows in-place: it is routed to the dedicated error window.)
    Q_PROPERTY(QString status READ status NOTIFY statusChanged)
    //! The streamed Audiveris stdout/stderr, surfaced in the popup's "Details" recognition-log expander.
    Q_PROPERTY(QString logText READ logText NOTIFY logTextChanged)
    //! FIX 1: a persistent recovery banner. Empty on a normal run; set non-empty once AudiverisRunner hits the #711
    //! edge-probe crash and re-runs on a white-margin-padded copy (a full SECOND pass), so the popup can explain WHY
    //! the progress bar restarts instead of it reading as a silent duplicate run.
    Q_PROPERTY(QString retryNotice READ retryNotice NOTIFY retryNoticeChanged)

    QML_ELEMENT

    muse::ContextInject<mu::project::IProjectSession> projectSession = { this };
    muse::ContextInject<mu::project::IOpenProjectScenario> openProjectScenario = { this };
    muse::ContextInject<mu::project::IRecentFilesController> recentFilesController = { this };
    muse::GlobalInject<mu::project::IProjectConfiguration> projectConfiguration;
    muse::GlobalInject<mu::reprise::IRepriseConfiguration> repriseConfiguration;
    muse::GlobalInject<mu::reprise::IImportProgressTracker> importProgressTracker;
    muse::GlobalInject<mu::reprise::IProofingMapService> proofingMapService;
    muse::GlobalInject<mu::iex::musicxml::IMusicXmlConfiguration> musicXmlConfiguration;

public:
    explicit ImportProgressModel(QObject* parent = nullptr);
    ~ImportProgressModel() override;

    QString title() const { return m_title; }
    QString pagesLabel() const { return m_pagesLabel; }
    int dpi() const { return m_dpi; }
    QString stageText() const { return m_stageText; }
    int percent() const { return m_percent; }
    bool indeterminate() const { return m_indeterminate; }
    QString progressCaption() const;
    QString status() const { return m_status; }
    QString logText() const { return m_logText; }
    QString retryNotice() const { return m_retryNotice; }

    //! Called from the popup's Component.onCompleted with the params handed in by the controller. The recognition
    //! options (text/lyric OCR master, language code, chord symbols, lyrics-above-staff) are forwarded verbatim to
    //! AudiverisRunner::start(), which turns them into the per-run '-constant' switches.
    Q_INVOKABLE void load(const QString& pdfPath, const QString& pages, int dpi,
                          bool recognizeText, const QString& language, bool chordSymbols, bool lyricsAboveStaff);

    //! Cancel button / the header X during a run: kill Audiveris, abort the import, request the popup to close.
    Q_INVOKABLE void cancel();

    //! Register this popup's own QQuickWindow (passed from QML as root.window) with the app-lifetime progress tracker,
    //! so ImportPdfController can close it DIRECTLY and settled on the success auto-close path -- see onRunnerFinished /
    //! the masterNotationChanged handler. Closing the fire-and-forget popup via the controller's forceCloseAndSettle
    //! (which only closes while the dialog is still on the interactive stack, then pumps until the window is destroyed)
    //! avoids the bare root.hide() auto-close racing the project-open's stack churn and double-delivering onClose.
    Q_INVOKABLE void registerPopupWindow(QObject* window);

signals:
    void titleChanged();
    void progressChanged();
    void statusChanged();
    void logTextChanged();
    void retryNoticeChanged();

    //! Ask the popup QML to hide() itself -- emitted from cancel() after the import is aborted.
    void closeRequested();

private:
    //! Deferred IoC-context setup (runner + signal wiring + master-notation subscription + settings default),
    //! run from load() -- NOT the ctor, where qmlContext(this) is still null. Idempotent (first call only).
    void initContext();

    void onRunnerProgress(int percent, int sheet, int total, const QString& stageHuman);
    void onRunnerFinished(bool ok, const QString& outputPath, const QString& error, const QString& tail);

    //! PART 1 deskew progress: the runner straightened one page -- mirror its stage label into the popup as a determinate
    //! per-page bar ("Straightening page N of M..."), shown before recognition. Wired to AudiverisRunner::preprocessing.
    void onRunnerPreprocessing(int page, int total, const QString& stageHuman);

    //! Launch Audiveris on `inputPath` (the deskewed PDF, or the original when nothing was straightened), rebuilding the
    //! RecognitionOptions from the retained per-import fields. The single place load() and the deskew loop converge on.
    void startRecognition(const QString& inputPath);

    //! One turn of the CHUNKED deskew loop: process the next selected page via the runner, then re-arm itself on the next
    //! event-loop turn so the popup repaints and Cancel stays responsive between pages. When every page is done it calls
    //! finishDeskew() and starts recognition on the result (or the original when the regression gate left it a no-op).
    void stepDeskew();

    //! FIX 1: the runner hit the #711 edge-probe crash and is starting the padded recovery pass -- set the persistent
    //! recovery banner (m_retryNotice) so the popup explains the restart. Wired to AudiverisRunner::retryingAfterError.
    void onRunnerRetrying();

    //! Append one streamed Audiveris output line to the recognition log (capped).
    void appendLog(const QString& line);

    //! Build the sub-line page label from the free-form page range, reflecting the REAL selected source page(s): one page ->
    //! "Page: N", a contiguous range -> "Pages: A-B", all pages -> "Pages: 1-N" (N = totalPages; "All pages" if unknown), a
    //! sparse list -> "Pages: a, b, c". totalPages is the source's page count (sourcePageCount), needed only for the all case.
    QString formatPagesLabel(const QString& pages, int totalPages) const;

    //! Count the pages in the source scan (PDF via QPdfDocument; multi-frame image/TIFF via QImageReader) so the "all pages"
    //! label can read "Pages: 1-N". Best-effort: 0 when the source cannot be opened (the label then falls back to "All pages").
    int sourcePageCount(const QString& path) const;

    //! Once the imported score is open, fill the Done line with the real measure + page counts.
    void updateDoneLine();

    void setStatus(const QString& status);

    //! Open the recognised MusicXML through MuseScore's native import (template-matched instruments + transposition stand).
    void openImported(const QString& outputPath);

    //! Reprise 0.35.0: once the imported score is open in THIS window, record the .repr bundle provenance (source scan +
    //! import options) on the IN-MEMORY project so an explicit Save bundles it. Does NOT write a .repr -- import now opens as
    //! an unsaved working project; the first on-disk write is the Confirm dialog's "Save and Continue" (the path-build +
    //! de-dupe + recent-list repoint moved to ImportConfirmModel::saveConfirmedProject). Only meaningful for the in-window
    //! open -- a new-window import lives in a separate instance whose project is not current here.
    void recordReprBundleInfo();

    //! Declare the import a graceful failure because the recognised score never opened -- the open-scenario promise
    //! resolved with an error Ret, or the generous backstop elapsed with no master ever becoming current. Guarded by
    //! m_awaitingOpen (fires at most once, never after a successful open) and re-checks masterNotation() so a
    //! slow-but-valid open that landed first is never mis-flagged. Surfaces the error in the popup AND via
    //! reprise.get-import-errors, consistent with the zero-part guard -- never a silent "Done".
    void reportOpenFailed();

    //! Finalize "Done" for a NEW-WINDOW open (a second import while a score is already open). MuseScore routes such an
    //! open to a separate instance (OpenProjectScenario::openProject step 4 -> openNewWindow -> QProcess::startDetached),
    //! so masterNotationChanged never fires in THIS instance and the imported score never becomes the current master
    //! here. Called off the resolved open-scenario promise (success) when a project was already open at import time, so
    //! the popup still reaches Done + auto-closes. Guarded by m_awaitingOpen so it fires at most once per import. Because
    //! the imported score lives in another instance, the real measure count is NOT applied here (the current master is the
    //! previously-open score and must never be touched) -- the Done line is plain "Done".
    void finalizeOpenedInNewWindow();

    //! Count the <score-part> declarations in the produced MusicXML (.mxl ZIP or plain .xml). Used to detect a
    //! degenerate scan (zero recognised parts) so it can be refused GRACEFULLY before opening, instead of handing
    //! the engraving layout a zero-part / zero-visible-part score. Returns the part count, or -1 when the file
    //! cannot be read/parsed -- in which case the caller must NOT refuse (fail open: proceed with the normal open).
    int recognizedPartCount(const QString& outputPath) const;

    //! 0.19.0 "Confirm the basics": on EVERY successful import, build the blessed newline-joined per-page skipped report (empty
    //! when nothing was skipped; the interior "some pages in the middle..." line is NOT prepended -- it renders as its own gated
    //! paragraph in the dialog), UNCONDITIONALLY record it plus the multi-movement / text-dropped / generic-parts facts into the
    //! tracker via reportPartialImport (so the dialog's later tabs can surface them), then ask the controller to open the confirm
    //! window (requestConfirmWindow). Called at each Done site INSTEAD of the former notice + clean-import auto-close -- the
    //! confirm dialog now replaces both, so this always fires once the score is confirmed open + auto-saved.
    void surfaceImportConfirm();

    //! 0.17.2 generic-parts nudge: inspect the just-opened score's parts and return true when they look like Audiveris
    //! placeholders rather than recognised instruments -- (1) ANY part whose instrument musicXmlId is a placeholder
    //! ("voice.oohs"/"voice.aahs", equivalently channel[0] MIDI program 53/54), OR (2) 2+ parts that ALL share one identical
    //! musicXmlId (Audiveris fell back to a single generic instrument for every part). Read-only and O(parts). Computed at the
    //! in-window Done site (the current master is the imported score there); a single part is never flagged by rule 2.
    bool detectGenericParts() const;

    //! B3 (0.19.0): collapse the title-frame gap at the Done site -- re-enable autosize on the head title VBox and reset the
    //! importer's padded stored height to the style default, so the frame is tight (upstream importer untouched).
    void tightenTitleFrame();

    //! 0.22.8 IMPORT-ONLY LYRICS FONT: at the in-window Done site, if the user configured a non-default lyrics font in Reprise
    //! Preferences, overwrite THIS imported score's lyrics style (odd + even verses, face + size) with it, then relayout. A no-op
    //! at the muse baseline (Edwin/10pt). Direct style setters before the auto-save (like tightenTitleFrame); never touches the
    //! global default style or any other score. In-window only -- a new-window import lives in a separate instance (its own open).
    void applyImportLyricsFont();

    std::shared_ptr<AudiverisRunner> m_runner;

    QString m_title;
    //! Full path of the original scanned PDF/image being imported (m_title is only its basename). Kept so the proofing
    //! coordinate-map capture in openImported() can record the true source path alongside the Audiveris .omr geometry.
    QString m_sourcePath;
    QString m_pages;
    QString m_pagesLabel;
    int m_dpi = 300;

    //! Recognition options from the intake dialog, retained for the .repr manifest's import-provenance block.
    bool m_recognizeText = true;
    QString m_language;
    bool m_chordSymbols = false;
    bool m_lyricsAboveStaff = false;

    //! The scan-geometry-stripped MusicXML temp actually handed to the open scenario -- the recent entry the open adds
    //! references this path (it is also the imported project's path() until the first Save). Reprise 0.35.0: the recent-list
    //! cleanup (drop this temp, prepend the real .repr) now happens at Save-and-Continue in ImportConfirmModel::
    //! saveConfirmedProject, which reads the pre-save project->path() rather than this member.
    QString m_strippedOpenPath;
    QString m_stageText;
    int m_percent = -1;
    bool m_indeterminate = true;
    int m_currentPage = -1;
    int m_totalPages = -1;
    QString m_status = "running";
    QString m_logText;

    //! FIX 1: the recovery banner text. Set by onRunnerRetrying() when the #711 pad-retry begins; cleared per fresh
    //! import in load(). Persists through the (second) recovery pass so the user keeps seeing why the bar restarted.
    QString m_retryNotice;

    //! Set just before the imported score is opened; consumed to fill the Done line's measure + page counts.
    bool m_pendingDoneCounts = false;

    //! Set when the imported score's open is dispatched; cleared when the open resolves either way. On a successful
    //! open masterNotationChanged fires and finalizes the Done state; a declined open resolves the open-scenario
    //! promise with an error Ret and reportOpenFailed() surfaces a graceful error. Guards both the success
    //! finalization and the open-failure path so each fires exactly once per import.
    bool m_awaitingOpen = false;

    //! Captured from the runner on the success path (onRunnerFinished) BEFORE the score opens: the pages Audiveris skipped
    //! (1-based sheet -> reason code), and whether the survivors were split into multiple movements. Consumed by
    //! surfaceImportConfirm() at the Done site to record the partial facts into the snapshot. Reset per import in load().
    QList<QPair<int, QString> > m_skippedPages;
    bool m_multiMovement = false;

    //! PART 2 smart-deskew ladder: captured from the runner (droppedTextOnRetry) on the success path -- true when the import
    //! succeeded only after the notes-only retry dropped OCR. Drives the "imported the notes only" line in the Import-finished
    //! notice (and makes the import notice-worthy even with no skipped pages). Reset per import in load().
    bool m_textDropped = false;

    //! 0.17.2 generic-parts nudge: computed by detectGenericParts() at the in-window Done site -- true when the imported
    //! score's instruments look like Audiveris placeholders rather than recognised instruments. Drives the "instruments are a
    //! best guess -- open the Layout panel" nudge in the Import-finished notice (and makes the import notice-worthy on its own,
    //! so the gold notice opens even on an otherwise-clean import). Only meaningful for the in-window open (a new-window import
    //! lives in a separate instance whose score is not current here, so it stays false there). Reset per import in load().
    bool m_genericParts = false;

    //! PART 1 deskew chunk-loop state. m_deskewTotal is the selected page count beginDeskew() armed; m_deskewNext is the
    //! next page stepDeskew() will process; m_deskewAborted is set by cancel() so a pending step aborts instead of starting
    //! recognition. Reset per import in load().
    int m_deskewTotal = 0;
    int m_deskewNext = 0;
    bool m_deskewAborted = false;

    //! Minimum-visible-duration timer for the "Straightening..." banner. Started the first time the deskew preprocessing
    //! stage is shown (onRunnerPreprocessing) and read when the chunk loop finishes (stepDeskew): on an instant single-page
    //! deskew the banner would flash sub-perceptibly, so if less than DESKEW_MIN_VISIBLE_MS has elapsed, startRecognition is
    //! deferred by the remainder (via a timer, never a UI-thread sleep). Invalidated per import in load(); a no-deskew import
    //! never starts it (the chunk loop is only entered when beginDeskew armed pages), so it is inherently deskew-only.
    QElapsedTimer m_deskewBannerTimer;
};
}
