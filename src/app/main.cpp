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

#include <csignal>

#include <QApplication>
#include <QStyleHints>
#include <QQuickWindow>
#include <QSslSocket>

#include "appfactory.h"
#include "internal/commandlineparser.h"
#include "internal/testmodewindowsuppressor.h"
#include "global/iapplication.h"
#include "global/internal/applicationeventcontroller.h"

#include "muse_framework_config.h"
#include "app_config.h"

#include "log.h"

// C++20 check
// #include <concepts>
// #include <type_traits>
// consteval int square(int n) { return n * n; }
// static_assert(square(5) == 25);
// ========================

#ifndef MUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT
static void crashCallback(int signum)
{
    const char* signame = "UNKNOWN SIGNAME";
    const char* sigdescript = "";
    switch (signum) {
    case SIGILL:
        signame = "SIGILL";
        sigdescript = "Illegal Instruction";
        break;
    case SIGSEGV:
        signame = "SIGSEGV";
        sigdescript =  "Invalid memory reference";
        break;
    }
    LOGE() << "Oops! Application crashed with signal: [" << signum << "] " << signame << "-" << sigdescript;
    exit(EXIT_FAILURE);
}

#endif

static void app_init_qrc()
{
    Q_INIT_RESOURCE(app);

#ifdef Q_OS_WIN
    Q_INIT_RESOURCE(app_win);
#endif
}

int main(int argc, char** argv)
{
#ifndef MUSE_MODULE_DIAGNOSTICS_CRASHPAD_CLIENT
    signal(SIGSEGV, crashCallback);
    signal(SIGILL, crashCallback);
    signal(SIGFPE, crashCallback);
#endif

    // ====================================================
    // Setup global Qt application variables
    // ====================================================

    app_init_qrc();

    qputenv("QT_STYLE_OVERRIDE", "Fusion");
    qputenv("QML_DISABLE_DISK_CACHE", "true");

    // HACK: Workaround for crash #28840. This disables the incremental GC
    if (!qEnvironmentVariableIsSet("MU_QV4_GC_TIMELIMIT")) {
        qputenv("QV4_GC_TIMELIMIT", "0");
    }

    if (!qEnvironmentVariableIsSet("QT_QUICK_FLICKABLE_WHEEL_DECELERATION")) {
        qputenv("QT_QUICK_FLICKABLE_WHEEL_DECELERATION", "5000");
    }

#ifdef Q_OS_LINUX
    if (qEnvironmentVariable("MU_QT_QPA_PLATFORM") != "offscreen") {
        qputenv("QT_QPA_PLATFORMTHEME", "gtk3");
    }

    //! NOTE Forced X11, with Wayland there are a number of problems now
    if (qEnvironmentVariable("MU_QT_QPA_PLATFORM") == "") {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
#endif

#ifdef Q_OS_WIN
    // NOTE: There are some problems with rendering the application window on some integrated graphics processors
    //       see https://github.com/musescore/MuseScore/issues/8270
    if (!qEnvironmentVariableIsSet("QT_OPENGL_BUGLIST")) {
        qputenv("QT_OPENGL_BUGLIST", ":/resources/win_opengl_buglist.json");
    }
#endif

    //! Reprise dev test mode: a single --test (alias --headless-capture) flag that makes this a NON-DISRUPTIVE, lock-screen-capable
    //! capture instance. It (1) forces the SOFTWARE Qt Quick scenegraph backend (CPU raster -- no GPU swapchain, so QQuickWindow
    //! grabs work even while the Windows session is locked / the display is off), and (2) sets REPRISE_TEST_MODE, which signals
    //! GuiApplication::loadMainWindow to create the main window FULLY HIDDEN + no-activate (never steals focus, never appears over the
    //! user's work). The app stays a GuiApp, so the in-process MCP server + the OMR import pipeline + the fork dialogs all run
    //! unchanged. Scanned from RAW argv here because QT_QUICK_BACKEND must be set BEFORE the QApplication / Qt Quick init -- earlier
    //! than CommandLineParser runs. The flag is ALSO registered with CommandLineParser (so it is a known option, not reported as
    //! unknown, and shows in --help); the env vars set here are what actually drive the behavior.
    for (int i = 1; i < argc; ++i) {
        const QString testArg = QString::fromUtf8(argv[i]);
        if (testArg == "--test" || testArg == "-test" || testArg == "--headless-capture" || testArg == "-headless-capture") {
            qputenv("QT_QUICK_BACKEND", "software");
            qputenv("REPRISE_TEST_MODE", "1");
            break;
        }
    }

    QGuiApplication::styleHints()->setMousePressAndHoldInterval(250);

    //! NOTE This "application name" determines where user settings (the QSettings ini) are stored. Changing it
    //!      orphans every existing user setting (e.g. the remembered last-import folder), which is why older identity
    //!      changes reset them. It is therefore PINNED to a version-independent constant and must NOT be derived from
    //!      the version or the rebrandable machine-readable name, so a future rebrand/version change can never reset
    //!      user settings again. These literals equal the current derived names, so the existing ini is NOT moved.
    //!      (Mirrors upstream commit ccc3a38a8f.)
#ifdef MUSE_APP_UNSTABLE
    QCoreApplication::setApplicationName("RepriseDevelopment");
#else
    QCoreApplication::setApplicationName("Reprise");
#endif
    QCoreApplication::setOrganizationName("MuseScore");
    QCoreApplication::setOrganizationDomain("musescore.org");
    QCoreApplication::setApplicationVersion(MUSE_APP_VERSION);

#if !defined(Q_OS_WIN) && !defined(Q_OS_DARWIN) && !defined(Q_OS_WASM)
    // Any OS that uses Freedesktop.org Desktop Entry Specification (e.g. Linux, BSD)
#ifndef MUSE_APP_INSTALL_SUFFIX
#define MUSE_APP_INSTALL_SUFFIX ""
#endif
    QGuiApplication::setDesktopFileName("org.musescore.MuseScore" MUSE_APP_INSTALL_SUFFIX);
#endif

    using namespace muse;
    using namespace mu::app;

    auto fixSslBackend = []() {
#ifdef Q_OS_WIN
        // NOTE: Force schannel backend. Qt prefers OpenSSL when qopensslbackend.dll
        //       is present, which can crash on ABI mismatch with bundled OpenSSL.
        //       see https://github.com/musescore/MuseScore/issues/33401
        QSslSocket::setActiveBackend("schannel");
#endif
    };

    // ====================================================
    // Parse command line options
    // ====================================================
#ifdef MUE_ENABLE_CONSOLEAPP
    CommandLineParser commandLineParser;
    commandLineParser.init();
    commandLineParser.parse(argc, argv);

    IApplication::RunMode runMode = commandLineParser.runMode();
    QCoreApplication* qapp = nullptr;

    if (runMode == IApplication::RunMode::AudioPluginRegistration) {
        qapp = new QCoreApplication(argc, argv);
    } else {
        qapp = new QApplication(argc, argv);
    }

    fixSslBackend();

    commandLineParser.processBuiltinArgs(*qapp);
    std::shared_ptr<MuseScoreCmdOptions> opt = commandLineParser.options();

#else
    QCoreApplication* qapp = new QApplication(argc, argv);

    fixSslBackend();

    std::shared_ptr<MuseScoreCmdOptions> opt = std::make_shared<MuseScoreCmdOptions>();
    opt->runMode = IApplication::RunMode::GuiApp;
#endif

    //! Reprise dev test mode: a headless capture instance shows NO top-level window on screen -- the main window is hidden
    //! (REPRISE_TEST_MODE, acted on in startupwindowmodel.cpp), the splash is suppressed (guiapp.cpp showSplash) and the fork
    //! dialogs are parked off any physical screen the instant they open (in their QML). With nothing ever visibly shown, Qt's default
    //! quit-on-last-window-closed would terminate the instance shortly after startup, so it is disabled here to keep the
    //! instance alive for an MCP/capture session to drive (the controlling session shuts it down explicitly). Guarded by the
    //! same env var, so a normal launch keeps Qt's standard quit-on-last-window-closed behaviour.
    if (qEnvironmentVariableIsSet("REPRISE_TEST_MODE")) {
        QGuiApplication::setQuitOnLastWindowClosed(false);
    }

    //! Reprise dev test mode: install the GLOBAL top-level-window suppressor (no-op unless REPRISE_TEST_MODE is set). It auto-handles
    //! EVERY non-main top-level window (About, Preferences, fork dialogs, and any future un-gated window) with one application-global
    //! event filter -- parked off-screen, no-activate, content-hidden -- so nothing ever pops on the user's screen during a headless
    //! MCP capture session. This replaces the need to gate each new window by hand; the existing per-window gates stay as a safety net.
    //! Reprise-own (src\app); muse\ is never edited. REPRISE DIVERGENCE (src\app).
    TestModeWindowSuppressor::installIfTestMode(qapp);

    // ====================================================
    // Setup application
    // ====================================================

    //! NOTE: We immediately launch the application's event loop
    // to be able to show a splash screen (on Linux, splash screen won't show without event loop).
    // All subsequent initialization steps will be executed as events in the event loop.

    //! NOTE On macOS files and urls (e.g. from a browser) are opened with QEvent::FileOpen.
    //! It may come on the first iterations of the event loop, before the application is set up,
    //! so the controller is created before the loop starts and keeps the event until the context can handle it
    auto eventController = std::make_shared<ApplicationEventController>();
    eventController->setPendingEventTypes({ QEvent::FileOpen });

    std::shared_ptr<muse::IApplication> app;
    QMetaObject::invokeMethod(qapp, [qapp, &app, &opt, &eventController]() {
        AppFactory f;
        app = f.newApp(opt, eventController);
        IF_ASSERT_FAILED(app) {
            return;
        }
        app->showSplash();
        QMetaObject::invokeMethod(qapp, [qapp, &app]() {
            app->setup();
            QMetaObject::invokeMethod(qapp, [&app]() {
                app->setupNewContext();

#ifndef QT_NO_SSL
                LOGI() << QString("SSL Info: supported: %1, build: %2, runtime: %3, active backend: %4, available backends: %5")
                    .arg(QSslSocket::supportsSsl())
                    .arg(QSslSocket::sslLibraryBuildVersionString())
                    .arg(QSslSocket::sslLibraryVersionString())
                    .arg(QSslSocket::activeBackend())
                    .arg(QSslSocket::availableBackends().join(", "));
#endif
            }, Qt::QueuedConnection);
        }, Qt::QueuedConnection);
    }, Qt::QueuedConnection);

    // ====================================================
    // Run main loop
    // ====================================================
    int code = qapp->exec();

    // ====================================================
    // Quit
    // ====================================================

    if (app) {
        app->finish();
    }

    delete qapp;

    LOGI() << "Goodbye!! code: " << code;
    return code;
}
