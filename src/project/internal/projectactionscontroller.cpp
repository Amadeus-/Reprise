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

#include "projectactionscontroller.h"

#include <QBuffer>
#include <QFileInfo>
#include <QTemporaryFile>
#include <QUrl>
#include <QUrlQuery>
#include <QTimer>
#include <qobject.h>

#include "async/async.h"
#include "defer.h"
#include "types/ret.h"
#include "rcommand/commandtypes.h"

#include "notation/imasternotation.h"
#include "notation/inotationinteraction.h"
#include "notation/inotationselection.h"

#include "inotationproject.h"
#include "types/projecturis.h"

#include "../projectcommands.h"
#include "appshell/appshellcommands.h"

#include "log.h"

using namespace mu::project;
using namespace mu::notation;
using namespace muse;

void ProjectActionsController::init()
{
    auto d = commandDispatcher();

    d->onRequest<NewCommand>(this, [this]() { return newProject(); });
    d->onRequest<OpenCommand>(this, [this](const OpenCommand& command) { return openProject(command); });
    d->onRequest<CloseCommand>(this, [this]() { return closeProject(); });

    d->onRequest<SaveCommand>(this, [this](const SaveCommand& command) {
        switch (command.kind) {
            case SaveKind::Save:
                return runAsync(saveProject(SaveMode::Save));
            case SaveKind::As:
                return runAsync(saveProject(SaveMode::SaveAs));
            case SaveKind::At:
                return runAsync(saveProjectAt(command.path));
            case SaveKind::Copy:
                return runAsync(saveProject(SaveMode::SaveCopy));
            case SaveKind::Selection:
                return runAsync(saveProject(SaveMode::SaveSelection, SaveLocationType::Local));
            case SaveKind::Cloud:
                return runAsync(saveProject(SaveMode::Save, SaveLocationType::Cloud));
        }

        return make_ret(Ret::Code::NotSupported);
    });

    // Reprise §8 divergence (re-check on +Update): direct handlers (no SaveCommand redirect) so these work on a clean project; see projectcommands.h.
    d->onRequest<SaveAsCommand>(this, [this]() { return runAsync(saveProject(SaveMode::SaveAs)); });
    d->onRequest<SaveAtCommand>(this, [this](const SaveAtCommand& command) { return runAsync(saveProjectAt(command.path)); });
    d->onRequest<SaveACopyCommand>(this, [this]() { return runAsync(saveProject(SaveMode::SaveCopy)); });
    d->onRequest<SaveSelectionCommand>(this, [this]() { return runAsync(saveProject(SaveMode::SaveSelection, SaveLocationType::Local)); });
    d->onRequest<SaveToCloudCommand>(this, [this]() { return runAsync(saveProject(SaveMode::Save, SaveLocationType::Cloud)); });

    d->onRequest<PublishCommand>(this, [this]() { return runAsync(publish()); });
    d->onRequest<ShareAudioCommand>(this, [this]() { return runAsync(sharedAudio()); });

    d->onRequest<ExportCommand>(this, [this]() { return exportScore(); });
    d->onRequest<ConvertToScoreCommand>(this, [this]() { return convertFileToScore(); });

    d->onRequest<PrintCommand>(this, [this]() { return printScore(); });
    d->onRequest<ClearRecentCommand>(this, [this]() { return clearRecentScores(); });
    d->onRequest<ContinueLastSessionCommand>(this, [this]() { return continueLastSession(); });
    d->onRequest<PropertiesCommand>(this, [this]() { return openProjectProperties(); });

    //! NOTE Read-only MCP/API query; no commands-state gating, so always callable (reports isOpen = false when idle).
    d->onRequest<GetProjectStateCommand>(this, std::function<muse::RetVal<GetProjectStateCommand::Output>()>(
                                             [this]() { return getProjectState(); }));

    saveProjectScenario()->busyChanged().onNotify(this, [this]() {
        m_busyChanged.notify();
    });

    openProjectScenario()->busyChanged().onNotify(this, [this]() {
        m_busyChanged.notify();
    });

    closeProjectScenario()->busyChanged().onNotify(this, [this]() {
        m_busyChanged.notify();
    });

    // listen changes
    projectSession()->projectChanged().onNotify(this, [this]() {
        auto project = projectSession()->project();
        if (project) {
            project->needSaveChanged().onNotify(this, [this]() {
                m_needSaveChanged.notify();
            });
        }

        auto notation = projectSession()->currentNotation();
        if (notation) {
            notation->interaction()->selectionChanged().onNotify(this, [this]() {
                m_hasSelectionChanged.notify();
            });
        }
    });
}

bool ProjectActionsController::hasProject() const
{
    return currentNotationProject() != nullptr;
}

muse::async::Notification ProjectActionsController::hasProjectChanged() const
{
    return projectSession()->projectChanged();
}

bool ProjectActionsController::needSave() const
{
    return currentNotationProject() ? currentNotationProject()->isNeedSave() : false;
}

muse::async::Notification ProjectActionsController::needSaveChanged() const
{
    return m_needSaveChanged;
}

bool ProjectActionsController::isBusy(BusyStatus status) const
{
    return m_busyStatuses.contains(status)
           || saveProjectScenario()->isBusy(status)
           || openProjectScenario()->isBusy(status)
           || closeProjectScenario()->isBusy(status);
}

void ProjectActionsController::setBusy(BusyStatus status, bool isBusy)
{
    bool wasBusy = m_busyStatuses.contains(status);
    if (wasBusy == isBusy) {
        return;
    }

    if (isBusy) {
        m_busyStatuses.insert(status);
    } else {
        m_busyStatuses.erase(status);
    }

    m_busyChanged.notify();
}

muse::async::Notification ProjectActionsController::busyChanged() const
{
    return m_busyChanged;
}

bool ProjectActionsController::hasSelection() const
{
    return currentNotationSelection() ? !currentNotationSelection()->isNone() : false;
}

muse::async::Notification ProjectActionsController::hasSelectionChanged() const
{
    return m_hasSelectionChanged;
}

INotationProjectPtr ProjectActionsController::currentNotationProject() const
{
    return projectSession()->project();
}

muse::RetVal<GetProjectStateCommand::Output> ProjectActionsController::getProjectState() const
{
    GetProjectStateCommand::Output output;

    INotationProjectPtr project = projectSession()->project();
    if (!project) {
        return muse::RetVal<GetProjectStateCommand::Output>::make_ok(output);
    }

    output.isOpen = true;
    output.displayName = project->displayName().toStdString();
    output.path = project->path().toString().toStdString();
    output.isDirty = project->isNeedSave();
    output.isCloud = project->isCloudProject();
    output.isNewlyCreated = project->isNewlyCreated();

    return muse::RetVal<GetProjectStateCommand::Output>::make_ok(output);
}

IMasterNotationPtr ProjectActionsController::currentMasterNotation() const
{
    return currentNotationProject() ? currentNotationProject()->masterNotation() : nullptr;
}

INotationPtr ProjectActionsController::currentNotation() const
{
    return currentMasterNotation() ? currentMasterNotation()->notation() : nullptr;
}

INotationInteractionPtr ProjectActionsController::currentInteraction() const
{
    return currentNotation() ? currentNotation()->interaction() : nullptr;
}

INotationSelectionPtr ProjectActionsController::currentNotationSelection() const
{
    return currentNotation() ? currentInteraction()->selection() : nullptr;
}

muse::Ret ProjectActionsController::openPageIfNeed(muse::Uri pageUri)
{
    if (!interactive()->isOpened(pageUri).val) {
        interactive()->open(pageUri);
    }
    return make_ret(Ret::Code::Ok);
}

muse::Ret ProjectActionsController::openProject(const muse::io::path_t& path, const QString& displayNameOverride)
{
    return runAsync(openProjectScenario()->openProject(path, displayNameOverride));
}

muse::Ret ProjectActionsController::openProject(const OpenCommand& command)
{
    //! Reprise (0.20.x): refuse an MCP/programmatic open while the post-import "Confirm import details" dialog is up. That
    //! dialog is modal, so a GUI open can never reach here -- only an MCP agent that fired project/open without realising the
    //! modal still owns the just-imported score; letting it through reaches OpenProjectScenario Step 4 (a project IS open) and
    //! spawns a DETACHED new window the agent cannot drive. Checked HERE (the synchronous command handler) rather than inside
    //! the scenario because the scenario runs behind runAsync(), which returns make_ok() immediately -- an error raised there is
    //! only logged, never seen by the caller. Returning the Ret here delivers a clear, readable message to the MCP caller. This
    //! supersedes the old reprise preDispatch veto, which could only cancel with an EMPTY message (the agent saw just "[3]").
    //! Scoped to the confirm dialog being open (read loosely via the URI + the already-injected interactive service), so
    //! legitimate multi-window opens are unaffected.
    if (interactive()->isOpened(Uri("musescore://reprise/importpdf/confirm")).val) {
        return make_ret(Ret::Code::NotSupported, "Finish or cancel the \"Confirm import details\" dialog before opening another score");
    }

    //! Reprise (0.22.x): under --test (REPRISE_TEST_MODE), refuse an MCP open while a project is already open. The shared
    //! OpenProjectScenario Step 4 would openNewWindow() -> a DETACHED, visible, non---test Reprise instance an agent cannot
    //! drive (the instance-multiplication bug). Gated on REPRISE_TEST_MODE so production GUI multi-window File>Open is intact.
    if (qEnvironmentVariableIsSet("REPRISE_TEST_MODE") && isAnyProjectOpened()) {
        return make_ret(Ret::Code::NotSupported, "A score is already open -- call project/close first, then open another");
    }

    return runAsync(openProjectScenario()->openProject(rcommand::toInputParams(command)));
}

bool ProjectActionsController::isProjectOpened(const muse::io::path_t& scorePath) const
{
    auto project = projectSession()->project();
    if (!project) {
        return false;
    }

    LOGD() << "project->path: " << project->path() << ", check path: " << scorePath;
    if (project->path() == scorePath) {
        return true;
    }

    return false;
}

bool ProjectActionsController::isAnyProjectOpened() const
{
    auto project = projectSession()->project();
    if (project) {
        return true;
    }
    return false;
}

muse::Ret ProjectActionsController::newProject()
{
    //! NOTE This method is synchronous,
    //! but inside `multiwindowsProvider` there can be an event loop
    //! to wait for the responses from other instances, accordingly,
    //! the events (like user click) can be executed and this method can be called several times,
    //! before the end of the current call.
    //! So we ignore all subsequent calls until the current one completes.
    if (isBusy(BusyStatus::Opening)) {
        return make_ret(Ret::Code::Busy);
    }
    setBusy(BusyStatus::Opening, true);

    DEFER {
        setBusy(BusyStatus::Opening, false);
    };

    if (projectSession()->project()) {
        if (multiwindowsProvider()->isHasWindowWithoutProject()) {
            multiwindowsProvider()->activateWindowWithoutProject({ QString::fromStdString(NewCommand::id.toString()) });
            return make_ok();
        }
        QStringList args;
        args << "--session-type" << "start-with-new";
        multiwindowsProvider()->openNewWindow(args);
        return make_ok();
    }

    auto promise = interactive()->open(NEW_SCORE_URI);
    promise.onResolve(this, [this](const Val&) {
        Ret ret = openProjectScenario()->finishOpening();

        if (!ret) {
            LOGE() << ret.toString();
        }
    });

    return make_ok();
}

muse::Ret ProjectActionsController::closeProject()
{
    //! Reprise (0.20.x): guard the MCP/programmatic project-close against the app-exit bug. ROOT CAUSE: with NO project open,
    //! closeOpenedProject() is a no-op make_ok, then the branch below sees anyInstanceWithoutProject == true -- the
    //! single-process provider (SingleProcessProvider::isHasWindowWithoutProject) counts THIS empty window -- and dispatches
    //! APP_QUIT, which EXITS the whole app. During an OMR import there is no project yet, so an MCP project.close mid-import
    //! takes the running import (and the app) down with it; but the SAME exit fires for ANY MCP close while no project is open.
    //! The GUI never reaches here (File > Close is PCondition::NotBusy -> enabled only when hasProject(); the normal quit path
    //! calls closeProjectScenario()->closeOpenedProject() DIRECTLY, not this command), so this is an MCP-only exit path.
    //! (1) Import running -> a clear BUSY result (the "importpdf/progress" dialog is on the interactive stack for exactly the
    //! duration of a run, so it is the reprise-side "import active" signal, read loosely via the URI + the already-injected
    //! interactive service, no reprise link dependency). (2) Otherwise, no project open -> a clean no-op instead of quitting.
    //! A real close (a project IS open) falls through to the unchanged flow, so the GUI multi-window close/quit UX is intact.
    if (interactive()->isOpened(Uri("musescore://reprise/importpdf/progress")).val) {
        return make_ret(Ret::Code::Busy, "An import is in progress -- wait for it to finish or cancel it before closing");
    }

    if (!isAnyProjectOpened()) {
        return make_ret(Ret::Code::Cancel, "No project is open");
    }

    bool anyInstanceWithoutProject = multiwindowsProvider()->isHasWindowWithoutProject();

    return runAsync(closeProjectScenario()->closeOpenedProject(true)
                    .then<Ret>(this, [this, anyInstanceWithoutProject](const Ret& ret, auto resolve) {
        if (ret && anyInstanceWithoutProject) {
            //! NOTE: we need to call `quit` in the next event loop due to controlling the lifecycle of this method
            async::Async::call(this, [this]() {
                commandDispatcher()->dispatch(appshell::QuitCommand { false, {} });
            });
            multiwindowsProvider()->activateWindowWithoutProject();
        }

        return resolve(ret);
    }));
}

//! Commands report that the flow has started; its outcome is shown to the user by the scenario itself
muse::Ret ProjectActionsController::runAsync(async::Promise<Ret> flow)
{
    flow.onResolve(this, [](const Ret& ret) {
        if (!ret) {
            LOGD() << ret.toString();
        }
    });

    return make_ok();
}

async::Promise<Ret> ProjectActionsController::saveProject(SaveMode saveMode, SaveLocationType saveLocationType, bool force)
{
    return saveProjectScenario()->saveProject(saveMode, saveLocationType, force);
}

async::Promise<Ret> ProjectActionsController::publish()
{
    return saveProjectScenario()->publish();
}

async::Promise<Ret> ProjectActionsController::sharedAudio()
{
    return saveProjectScenario()->shareAudio();
}

async::Promise<Ret> ProjectActionsController::saveProjectAt(const muse::io::path_t& path)
{
    return saveProjectScenario()->saveProjectAt(path);
}

muse::Ret ProjectActionsController::convertFileToScore()
{
    convertFileToScoreScenario()->convertFiles();
    return make_ok();
}

muse::Ret ProjectActionsController::clearRecentScores()
{
    recentFilesController()->clearRecentFiles();
    return make_ok();
}

muse::Ret ProjectActionsController::continueLastSession()
{
    const RecentFilesList& recentScorePaths = recentFilesController()->recentFilesList();

    if (recentScorePaths.empty()) {
        Ret ret = openPageIfNeed(HOME_PAGE_URI);
        if (!ret) {
            LOGE() << ret.toString();
        }
        return ret;
    }

    muse::io::path_t lastScorePath = recentScorePaths.front().path;
    return openProject(lastScorePath);
}

muse::Ret ProjectActionsController::exportScore()
{
    static const Uri EXPORT_URI("musescore://project/export");
    if (!interactive()->isOpened(EXPORT_URI).val) {
        interactive()->open(EXPORT_URI);
    }
    return make_ok();
}

muse::Ret ProjectActionsController::printScore()
{
    INotationPtr notation = projectSession()->currentNotation();
    if (!notation) {
        return make_ret(Ret::Code::InternalError);
    }

    printProvider()->printNotation(notation);
    return make_ok();
}

muse::Ret ProjectActionsController::openProjectProperties()
{
    interactive()->open(PROJECT_PROPERTIES_URI);
    return make_ok();
}
