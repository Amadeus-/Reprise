# SPDX-License-Identifier: GPL-3.0-only
# MuseScore-Studio-CLA-applies
#
# MuseScore Studio
# Music Composition & Notation
#
# Copyright (C) 2026 MuseScore Limited and others
#
# This program is free software: you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 3 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License
# along with this program.  If not, see <https://www.gnu.org/licenses/>.

muse_create_qml_module(reprise_qml FOR reprise)

qt_add_qml_module(reprise_qml
    URI MuseScore.Reprise
    VERSION 1.0
    SOURCES
        importprogressmodel.cpp
        importprogressmodel.h
        importerrormodel.cpp
        importerrormodel.h
        importconfirmmodel.cpp
        importconfirmmodel.h
        repriseconfirmdialogmodel.cpp
        repriseconfirmdialogmodel.h
        feedbackmodel.cpp
        feedbackmodel.h
        repriseeditimportdetailsmodel.cpp
        repriseeditimportdetailsmodel.h
        proofingstripmodel.cpp
        proofingstripmodel.h
        proofingmagnifiermodel.cpp
        proofingmagnifiermodel.h
        badtimingnavigatormodel.cpp
        badtimingnavigatormodel.h
        partinstrumentlistmodel.cpp
        partinstrumentlistmodel.h
        problemmeasurehighlightmodel.cpp
        problemmeasurehighlightmodel.h
        startupwindowmodel.cpp
        startupwindowmodel.h
        repriseexportmodel.cpp
        repriseexportmodel.h
        reprisestatusbarexportmodel.cpp
        reprisestatusbarexportmodel.h
        correctionkeypadmodel.cpp
        correctionkeypadmodel.h
        reprisetestmode.cpp
        reprisetestmode.h
    QML_FILES
        ImportPdfOptionsDialog.qml
        ImportPdfOptionsDialogFramed.qml
        ImportProgressDialog.qml
        ImportErrorDialog.qml
        ImportConfirmDialog.qml
        RepriseConfirmDialog.qml
        FeedbackDialog.qml
        RepriseDialogSurface.qml
        ConfirmField.qml
        MultiLineConfirmField.qml
        ProofingStrip.qml
        ProofingMagnifier.qml
        ProofingCorrectionPanel.qml
        ProofingZoomReadout.qml
        BadTimingNavigator.qml
        CorrectionKeypad.qml
    RESOURCES
        resources/titlebar-mark.svg
    IMPORTS
        TARGET muse_ui_qml
        TARGET muse_uicomponents_qml
)

fixup_qml_module_dependencies(reprise_qml)

#! NOTE: ImportProgressModel reaches into project (ICommandDispatcher, IProjectSession, PROJECT_OPEN_COMMAND) and
#! notation/engraving (IMasterNotation + the engraving Score API) for the async import + Done-line measure count.
#! NOTE (Reprise S1 keystone): ImportConfirmModel wires the context-scoped notation::ISelectInstrumentsScenario (declared
#! in notationscene/iselectinstrumentscenario.h) so the instrument picker can be invoked from the Confirm dialog's model
#! context (keystone K1). Linking notationscene brings its include dir + the interface; notationscene depends on notation
#! (not reprise), so there is no dependency cycle.
target_link_libraries(reprise_qml PRIVATE
    muse::uicomponents_qml
    project
    notation
    notationscene
    engraving
)

#! NOTE: ProofingStripModel renders the original scan page(s) for the Two-Pane Proofing top strip -- PDFs via
#! QPdfDocument (Qt::Pdf). The parent src/reprise/CMakeLists.txt already finds Qt::Pdf GLOBAL (promoted to global
#! scope), so this link just resolves that imported target for the reprise_qml compilation unit.
target_link_libraries(reprise_qml PRIVATE Qt::Pdf)
