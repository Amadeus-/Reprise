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

#include "reprisemodule.h"

#include "modularity/ioc.h"
#include "rcommand/icommandsregister.h"
#include "rcommand/icommandsstate.h"
#include "interactive/iinteractiveuriregister.h"

#include "internal/reprisecommandsregister.h"
#include "internal/reprisecommandsstate.h"
#include "internal/importpdfcontroller.h"
#include "internal/screenshotcontroller.h"
#include "internal/automationcontroller.h"
#include "internal/irepriseconfiguration.h"
#include "internal/repriseconfiguration.h"
#include "internal/ilanguagepackservice.h"
#include "internal/languagepackservice.h"
#include "internal/iimportprogresstracker.h"
#include "internal/importprogresstracker.h"
#include "internal/iproofingmapservice.h"
#include "internal/proofingmapservice.h"
#include "internal/inavigatorstateservice.h"
#include "internal/navigatorstateservice.h"
#include "internal/iproofingviewstateservice.h"
#include "internal/proofingviewstateservice.h"
#include "internal/iproofingviewcontrol.h"
#include "internal/proofingviewcontrol.h"
#include "internal/iaudiverisinfo.h"
#include "internal/audiverisinfoservice.h"
#include "internal/ifeedbacksubmitservice.h"
#include "internal/feedbacksubmitservice.h"
#include "internal/ifeedbackqueueservice.h"
#include "internal/feedbackqueueservice.h"
#include "internal/feedbackcontroller.h"
#include "internal/mcpcuration.h"

using namespace mu::reprise;
using namespace muse;
using namespace muse::modularity;

static const std::string mname("reprise");

std::string RepriseModule::moduleName() const
{
    return mname;
}

void RepriseModule::registerExports()
{
    m_configuration = std::make_shared<RepriseConfiguration>();
    globalIoc()->registerExport<IRepriseConfiguration>(mname, m_configuration);

    //! NOTE: OCR language-pack manager, exported globally so the Preferences pack manager, the intake dialog (via
    //! AudiverisRunner::installedOcrLanguages), and the MCP helper commands all share one install/remove/enumerate
    //! code path. Given the configuration so it can refuse removing the current default OCR language.
    m_languagePackService = std::make_shared<LanguagePackService>(m_configuration);
    globalIoc()->registerExport<ILanguagePackService>(mname, m_languagePackService);

    //! NOTE: Persistent Import-PDF progress snapshot, shared between the transient progress popup (writer) and the
    //! reprise.get-import-progress / reprise.get-import-errors MCP queries (readers). Exported globally so the
    //! QML-instantiated ImportProgressModel can reach it via GlobalInject.
    m_importProgressTracker = std::make_shared<ImportProgressTracker>();
    globalIoc()->registerExport<IImportProgressTracker>(mname, m_importProgressTracker);

    //! NOTE: Two-Pane Proofing (Phase A) coordinate map. The import flow builds the scan<->score measure-rect map from
    //! Audiveris's .omr the instant recognition succeeds and stores it here; the reprise.get-proofing-map MCP query (and
    //! later the top strip + follow loop) read it back. Exported globally so the QML-instantiated ImportProgressModel
    //! and the ImportPdfController both reach it via GlobalInject.
    m_proofingMapService = std::make_shared<ProofingMapService>();
    globalIoc()->registerExport<IProofingMapService>(mname, m_proofingMapService);

    //! NOTE: Two-Pane Proofing bad-timing NAVIGATOR per-record state (0.18.0 two-line navigator). Holds the current
    //! document's collapse/ignore state for each timing-problem record, bridging the QML-instantiated
    //! BadTimingNavigatorModel (the live editor) to the .repr persistence in NotationProject (which has no QML handle to
    //! the transient model). Exported globally so the model reaches it via GlobalInject and NotationProject can read/write it.
    m_navigatorStateService = std::make_shared<NavigatorStateService>();
    globalIoc()->registerExport<INavigatorStateService>(mname, m_navigatorStateService);

    //! NOTE: Two-Pane Proofing per-document VIEW STATE (0.18.2). Holds the followed measure + follow band's + floating
    //! magnifier's user zoom for the current document, bridging the QML-instantiated ProofingStripModel/ProofingMagnifierModel
    //! (the live owners) to the .repr persistence in NotationProject. Exported globally so the models reach it via GlobalInject
    //! and NotationProject can read it on save / write it on open. Same single-owner app-lifetime + document-claim pattern.
    m_proofingViewStateService = std::make_shared<ProofingViewStateService>();
    globalIoc()->registerExport<IProofingViewStateService>(mname, m_proofingViewStateService);

    //! NOTE: Two-Pane Proofing LIVE view-model bridge. The follow band + magnifier view-models are QML-instantiated and
    //! transient, so they self-register here (as bare QObject*) on load and unregister in their dtors; the dev
    //! reprise.proofing-debug-set-zoom handler reaches them through this to drive their userZoom Q_PROPERTY headlessly.
    //! Exported globally so both the QML-instantiated models and the ImportPdfController reach it via GlobalInject.
    m_proofingViewControl = std::make_shared<ProofingViewControl>();
    globalIoc()->registerExport<IProofingViewControl>(mname, m_proofingViewControl);

    //! NOTE: Async Audiveris-version probe for the Help > About "Components" block. Exported globally so the appshell
    //! AboutModel (a different module) can read the cached engine version via GlobalInject and kick the non-blocking
    //! probe on dialog open. App-lifetime so the version, once probed, is cached for the whole session.
    m_audiverisInfoService = std::make_shared<AudiverisInfoService>();
    globalIoc()->registerExport<IAudiverisInfo>(mname, m_audiverisInfoService);

    //! NOTE: 0.20.0 Feedback Client submit service, exported globally so the transient QML Feedback dialog view-model (QML in
    //! this module) and the dev --test submit hook both drive the one multipart POST path. App-lifetime; not a QObject (the
    //! QNetworkAccessManager + reply live on the stack inside submit()).
    m_feedbackSubmitService = std::make_shared<FeedbackSubmitService>();
    globalIoc()->registerExport<IFeedbackSubmitService>(mname, m_feedbackSubmitService);

    //! NOTE: 0.20.1 Feedback Client (Phase 2) offline queue, exported globally so the transient QML Feedback dialog view-model
    //! (saves a failed-while-offline report), the reprise module's launch drain, and the dev --test hook all share the one queue.
    //! App-lifetime; a QObject (it owns a backoff QTimer that runs only while reports are queued).
    m_feedbackQueueService = std::make_shared<FeedbackQueueService>();
    globalIoc()->registerExport<IFeedbackQueueService>(mname, m_feedbackQueueService);
}

void RepriseModule::resolveImports()
{
    auto cr = globalIoc()->resolve<muse::rcommand::ICommandsRegister>(mname);
    if (cr)
    {
        cr->reg(std::make_shared<RepriseCommandsRegister>());
    }

    //! NOTE: Register the Import-PDF intake dialog (pages + resolution). Mirrors project's registerQmlUri pattern.
    auto ir = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>(mname);
    if (ir)
    {
        //! NOTE (0.22.22): the Import-Scan options URI is bound LATER, in onAllInited -- NOT here. It ships in TWO forms,
        //! the branded FRAMELESS card (ImportPdfOptionsDialogFramed) and the original NATIVE OS-framed dialog
        //! (ImportPdfOptionsDialog, kept intact), chosen by the reprise/ui/importPdfOptionsFrameless pref. That pref cannot
        //! be read here: Settings::load() populates the in-memory items AFTER module resolveImports, so a persisted value is
        //! not yet visible (it would always read the default). onAllInited runs after settings load, so the choice is read
        //! correctly there. See RepriseModule::onAllInited. REPRISE DIVERGENCE (src\reprise).

        //! NOTE: Register the recognition progress popup, shown while Audiveris runs asynchronously.
        ir->registerQmlUri(Uri("musescore://reprise/importpdf/progress"), "MuseScore.Reprise", "ImportProgressDialog");

        //! NOTE: Register the dedicated "Recognition failed" window (FIX 2), opened by the controller on a failed run
        //! after the progress popup is closed -- so the progress popup never doubles as the error view.
        ir->registerQmlUri(Uri("musescore://reprise/importpdf/error"), "MuseScore.Reprise", "ImportErrorDialog");

        //! NOTE: Register the 0.19.0 "Confirm the basics" dialog, opened by the controller after EVERY successful import
        //! -- it replaces the clean-import auto-close and the old "Import finished" notice.
        ir->registerQmlUri(Uri("musescore://reprise/importpdf/confirm"), "MuseScore.Reprise", "ImportConfirmDialog");

        //! NOTE: Register the 0.35.1 REUSABLE branded confirmation dialog, a generic Yes/No-style confirm that a consumer
        //! configures (title + message + buttons, each with a bound C++ action) via RepriseConfirmDialogModel's pending-config
        //! handoff. Its first consumer is the re-import name-collision prompt (Save as new copy / Replace / Cancel).
        ir->registerQmlUri(Uri("musescore://reprise/confirm-dialog"), "MuseScore.Reprise", "RepriseConfirmDialog");

        //! NOTE: Register the 0.20.0 Feedback dialog, opened by the FeedbackController's "Report a bug" / "Send feedback"
        //! Help-menu handlers with a `mode` query param that presets its Bug/Suggestion toggle.
        ir->registerQmlUri(Uri("musescore://reprise/feedback"), "MuseScore.Reprise", "FeedbackDialog");
    }
}

void RepriseModule::onInit(const IApplication::RunMode&)
{
    m_configuration->init();
}

void RepriseModule::onAllInited(const IApplication::RunMode& mode)
{
    //! NOTE (0.22.22): bind the Import-Scan options URI to the branded FRAMELESS card (ImportPdfOptionsDialogFramed) or the
    //! original NATIVE OS-framed dialog (ImportPdfOptionsDialog), chosen by the reprise/ui/importPdfOptionsFrameless pref
    //! (default true = frameless). BOTH QML files ship intact; reverting to the native dialog is just flipping the pref +
    //! relaunch -- NO rebuild. Done HERE (not resolveImports) because Settings::load() populates the in-memory settings
    //! items AFTER module resolveImports, so a persisted pref is not visible there yet (it would always read the default);
    //! by onAllInited settings are loaded, so the choice is read correctly. Registered before the GuiApp gate below so the
    //! URI is bound in every run mode that could open the dialog. REPRISE DIVERGENCE (src\reprise).
    if (auto ir = globalIoc()->resolve<muse::interactive::IInteractiveUriRegister>(mname))
    {
        const bool optionsFrameless = m_configuration ? m_configuration->importPdfOptionsFrameless() : true;
        ir->registerQmlUri(Uri("musescore://reprise/importpdf/options"), "MuseScore.Reprise",
                           optionsFrameless ? "ImportPdfOptionsDialogFramed" : "ImportPdfOptionsDialog");
    }

    //! The MCP server only runs in GuiApp; curate there. By onAllInited every module's command register has been
    //! registered (in its resolveImports), so we can wrap them all -- src\ and pristine muse\ alike -- fork-side.
    if (IApplication::RunMode::GuiApp != mode)
    {
        return;
    }

    curateMcpToolset(globalIoc()->resolve<muse::rcommand::ICommandsRegister>(mname));

    //! NOTE (0.20.1): best-effort LAUNCH DRAIN of the offline feedback queue. If any reports were saved while offline in a
    //! previous run, kickRetry() schedules a drain just after the window is up (off the init critical path) and keeps the
    //! backoff loop running until the queue empties. A no-op (no timer, no network) when the queue is empty.
    if (m_feedbackQueueService)
    {
        m_feedbackQueueService->kickRetry();
    }
}

IContextSetup* RepriseModule::newContext(const ContextPtr& ctx) const
{
    return new RepriseContext(ctx);
}

void RepriseContext::registerExports()
{
    m_importPdfController = std::make_shared<ImportPdfController>(iocContext());
    m_screenshotController = std::make_shared<ScreenshotController>(iocContext());
    m_automationController = std::make_shared<AutomationController>(iocContext());
    m_feedbackController = std::make_shared<FeedbackController>(iocContext());
}

void RepriseContext::resolveImports()
{
    //! NOTE: Register the reprise command enable-states so "Import PDF" is enabled with no score open. The command
    //! metadata is registered globally (RepriseModule::resolveImports); the enable-STATE is context-scoped, like project.
    auto cs = ioc()->resolve<muse::rcommand::ICommandsState>(mname);
    if (cs)
    {
        cs->reg(std::make_shared<RepriseCommandsState>(iocContext()));
    }
}

void RepriseContext::onInit(const IApplication::RunMode& mode)
{
    if (IApplication::RunMode::GuiApp != mode)
    {
        return;
    }

    m_importPdfController->init();
    m_screenshotController->init();
    m_automationController->init();
    m_feedbackController->init();
}
