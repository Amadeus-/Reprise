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
import QtQuick

import Muse.UiComponents
import MuseScore.Preferences

import "internal"

PreferencesPage {
    id: root

    Component.onCompleted: {
        reprisePreferencesModel.load()

        //! Audiveris is REQUIRED, so it self-heals: auto-detect on open when the path is blank OR no longer a real Audiveris launcher
        //! (file moved/uninstalled). A found path is persisted at once (the model's setter writes the shared setting immediately).
        if (!Boolean(reprisePreferencesModel.audiverisPath) || !reprisePreferencesModel.isAudiverisPathValid()) {
            var audiveris = reprisePreferencesModel.detectAudiveris()
            if (Boolean(audiveris)) {
                reprisePreferencesModel.audiverisPath = audiveris
                recognitionSection.showAudiverisStatus(qsTrc("preferences", "Found: %1").arg(audiveris), true)
            } else {
                recognitionSection.showAudiverisStatus(qsTrc("preferences", "Not detected. Set the path manually."), false)
            }
        }

        textRecognitionSection.reload()

        //! The four OPTIONAL notation apps auto-detect exactly ONCE (first run); after that a cleared field stays cleared and only
        //! the explicit Detect button fills it. The model owns the per-app done-sentinel; it returns {appId: path} for what it just found.
        var firstRun = JSON.parse(reprisePreferencesModel.firstRunDetectNotationApps())
        for (var appId in firstRun) {
            notationSoftwareSection.showStatus(appId, qsTrc("preferences", "Found: %1").arg(firstRun[appId]), true)
        }
    }

    //! Space above/below a section separator, 35% tighter than the shared sectionsSpacing (PreferencesPage.qml is untouched).
    readonly property int dividerGap: Math.round(root.sectionsSpacing * 0.65)

    ReprisePreferencesModel {
        id: reprisePreferencesModel
    }
    Column {
        width: parent.width
        spacing: root.dividerGap

        RepriseRecognitionSection {
            id: recognitionSection

            audiverisPath: reprisePreferencesModel.audiverisPath
            audiverisDir: reprisePreferencesModel.fileDirectory(reprisePreferencesModel.audiverisPath)

            scanResolution: reprisePreferencesModel.scanResolution

            navigation.section: root.navigationSection
            navigation.order: root.navigationOrderStart + 1

            onAudiverisPathChangeRequested: function(path) {
                reprisePreferencesModel.audiverisPath = path
                recognitionSection.showAudiverisStatus("", false)
            }

            onScanResolutionChangeRequested: function(dpi) {
                reprisePreferencesModel.scanResolution = dpi
            }

            onDetectAudiverisRequested: {
                var found = reprisePreferencesModel.detectAudiveris()
                if (Boolean(found)) {
                    reprisePreferencesModel.audiverisPath = found
                    recognitionSection.showAudiverisStatus(qsTrc("preferences", "Found: %1").arg(found), true)
                } else {
                    recognitionSection.showAudiverisStatus(qsTrc("preferences", "Audiveris was not found. Set the path manually."), false)
                }
            }

            onFocusChanged: {
                if (activeFocus) {
                    root.ensureContentVisibleRequested(Qt.rect(x, y, width, height))
                }
            }
        }

        //! Full-width section separator between top-level sections -- muse's standard CanvasPreferencesPage idiom (a bare
        //! SeparatorLine in the sections Column, getting sectionsSpacing above + below). STANDING convention: every new
        //! top-level Reprise-Prefs section gets its own separator before it.
        SeparatorLine {}

        RepriseTextRecognitionSection {
            id: textRecognitionSection

            model: reprisePreferencesModel

            navigation.section: root.navigationSection
            navigation.order: root.navigationOrderStart + 2

            onFocusChanged: {
                if (activeFocus) {
                    root.ensureContentVisibleRequested(Qt.rect(x, y, width, height))
                }
            }
        }

        SeparatorLine {}

        RepriseImportStylingSection {
            id: importStylingSection

            model: reprisePreferencesModel

            navigation.section: root.navigationSection
            navigation.order: root.navigationOrderStart + 3

            onFocusChanged: {
                if (activeFocus) {
                    root.ensureContentVisibleRequested(Qt.rect(x, y, width, height))
                }
            }
        }

        SeparatorLine {}

        RepriseNotationSoftwareSection {
            id: notationSoftwareSection

            sibeliusPath: reprisePreferencesModel.sibeliusPath
            sibeliusDir: reprisePreferencesModel.fileDirectory(reprisePreferencesModel.sibeliusPath)
            finalePath: reprisePreferencesModel.finalePath
            finaleDir: reprisePreferencesModel.fileDirectory(reprisePreferencesModel.finalePath)
            musescorePath: reprisePreferencesModel.musescorePath
            musescoreDir: reprisePreferencesModel.fileDirectory(reprisePreferencesModel.musescorePath)
            doricoPath: reprisePreferencesModel.doricoPath
            doricoDir: reprisePreferencesModel.fileDirectory(reprisePreferencesModel.doricoPath)

            navigation.section: root.navigationSection
            navigation.order: root.navigationOrderStart + 4

            onSibeliusPathChangeRequested: function(path) { reprisePreferencesModel.sibeliusPath = path }
            onFinalePathChangeRequested: function(path) { reprisePreferencesModel.finalePath = path }
            onMusescorePathChangeRequested: function(path) { reprisePreferencesModel.musescorePath = path }
            onDoricoPathChangeRequested: function(path) { reprisePreferencesModel.doricoPath = path }

            onDetectSibeliusRequested: {
                var found = reprisePreferencesModel.detectSibelius()
                if (Boolean(found)) {
                    reprisePreferencesModel.sibeliusPath = found
                    notationSoftwareSection.showStatus("sibelius", qsTrc("preferences", "Found: %1").arg(found), true)
                } else {
                    notationSoftwareSection.showStatus("sibelius", qsTrc("preferences", "Sibelius was not found. Set the path manually."), false)
                }
            }

            onDetectFinaleRequested: {
                var found = reprisePreferencesModel.detectFinale()
                if (Boolean(found)) {
                    reprisePreferencesModel.finalePath = found
                    notationSoftwareSection.showStatus("finale", qsTrc("preferences", "Found: %1").arg(found), true)
                } else {
                    notationSoftwareSection.showStatus("finale", qsTrc("preferences", "Finale was not found. Set the path manually."), false)
                }
            }

            onDetectMuseScoreRequested: {
                var found = reprisePreferencesModel.detectMuseScore()
                if (Boolean(found)) {
                    reprisePreferencesModel.musescorePath = found
                    notationSoftwareSection.showStatus("musescore", qsTrc("preferences", "Found: %1").arg(found), true)
                } else {
                    notationSoftwareSection.showStatus("musescore", qsTrc("preferences", "MuseScore was not found. Set the path manually."), false)
                }
            }

            onDetectDoricoRequested: {
                var found = reprisePreferencesModel.detectDorico()
                if (Boolean(found)) {
                    reprisePreferencesModel.doricoPath = found
                    notationSoftwareSection.showStatus("dorico", qsTrc("preferences", "Found: %1").arg(found), true)
                } else {
                    notationSoftwareSection.showStatus("dorico", qsTrc("preferences", "Dorico was not found. Set the path manually."), false)
                }
            }

            onFocusChanged: {
                if (activeFocus) {
                    root.ensureContentVisibleRequested(Qt.rect(x, y, width, height))
                }
            }
        }
    }
}
