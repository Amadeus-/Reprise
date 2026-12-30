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

#include "modularity/imoduleinterface.h"

#include "repriseconfirmdialogconfig.h"

class QObject;

namespace mu::reprise {
//! NOTE: App-lifetime bridge from the MCP/API layer to the LIVE Two-Pane Proofing view-models. The follow band
//! (ProofingStripModel) and the floating magnifier (ProofingMagnifierModel) are QML-instantiated and transient, so a
//! C++ command handler cannot reach them directly. Each model registers ITSELF here (as a bare QObject*) when it loads
//! and unregisters in its destructor; this control holds those two pointers (as QPointers, so they auto-null if a model
//! is destroyed without unregistering). The dev reprise.proofing-debug-set-zoom handler looks up the requested panel's
//! model and drives its `userZoom` Q_PROPERTY via the Qt property system -- no concrete-type coupling, mirroring how
//! IImportProgressTracker holds the transient progress popup's QQuickWindow as a QObject*. GUI-thread only (both the
//! model registration and the handler reads run on the Qt UI thread).
class IProofingViewControl : MODULE_GLOBAL_INTERFACE
{
    INTERFACE_ID(IProofingViewControl)

public:
    virtual ~IProofingViewControl() = default;

    //! The follow band (ProofingStripModel) registers itself on load() and unregisters in its dtor. Passed as a bare
    //! QObject* so this interface carries no dependency on the concrete QML view-model type.
    virtual void registerBand(QObject* model) = 0;
    virtual void unregisterBand(QObject* model) = 0;
    virtual QObject* bandModel() const = 0;

    //! The floating magnifier (ProofingMagnifierModel) registers itself on load() and unregisters in its dtor.
    virtual void registerMagnifier(QObject* model) = 0;
    virtual void unregisterMagnifier(QObject* model) = 0;
    virtual QObject* magnifierModel() const = 0;

    //! The bad-timing NAVIGATOR (BadTimingNavigatorModel) registers itself on load() and unregisters in its dtor. Held as a
    //! bare QObject* so the dev reprise.proofing-debug-navigator handler can drive its setCollapsed/setIgnored Q_INVOKABLEs
    //! by meta-call (the same decoupled idiom set-zoom uses for userZoom) with no concrete-type coupling to the QML model.
    virtual void registerNavigator(QObject* model) = 0;
    virtual void unregisterNavigator(QObject* model) = 0;
    virtual QObject* navigatorModel() const = 0;

    //! The MAIN notation EDITOR paint view (a notationscene AbstractNotationPaintView, itself a QQuickItem) publishes
    //! ITSELF here so reprise view-models that live in OTHER docks -- the bad-timing navigator in the right column -- can
    //! reach the editor's geometry without a QML reference to it (the navigator is in a different QML scope and cannot see
    //! notationView.paintView). Held as a bare QObject* so this interface carries NO notationscene dependency: the navigator
    //! maps a measure's logical (canvas) rect to global screen coords via the view's fromLogicalRect() (a meta-call, no
    //! concrete type -- the same decoupled idiom the set-zoom handler uses to drive userZoom) plus QQuickItem::mapToGlobal(),
    //! then QCursor::setPos to warp the OS cursor onto the measure in the editor. Registered by the editor-side reprise model
    //! (ProblemMeasureHighlightModel, which already lives next to the paint view in NotationPage.qml) and QPointer-guarded.
    virtual void registerEditorView(QObject* view) = 0;
    virtual void unregisterEditorView(QObject* view) = 0;
    virtual QObject* editorView() const = 0;

    //! The editor-side CUE SINK -- the ProblemMeasureHighlightModel, which lives next to the editor overlays in
    //! NotationPage.qml. The bad-timing navigator (a different dock) uses this to request a FOCUS CUE on the editor
    //! measure at the moment its cursor-warp fires: a PULSE of the existing red problem-overlay (navigator double-click,
    //! the measure is still a problem) or a transient accent-blue FLASH box (post-Fix, the measure is no longer a problem
    //! so the red overlay is gone). Reached as a bare QObject* and driven by meta-call (requestPulse / requestFlashForSelection),
    //! the same decoupled idiom editorView() uses for the warp. Registered by ProblemMeasureHighlightModel::load() and
    //! QPointer-guarded; the model emits pulseRequested()/flashRequested() which the QML overlays animate.
    virtual void registerEditorCueSink(QObject* model) = 0;
    virtual void unregisterEditorCueSink(QObject* model) = 0;
    virtual QObject* editorCueSink() const = 0;

    //! The post-import "Confirm the basics" dialog's view-model (ImportConfirmModel). It is QML-instantiated and transient
    //! (created when the dialog opens, destroyed when it closes), so a C++ command handler cannot reach the live instance.
    //! The model self-registers here on load() and unregisters in its dtor; the dev reprise.confirm-set-field /
    //! confirm-get-state / dismiss-dialog handlers reach it as a bare QObject* and drive its field Q_PROPERTYs (by the Qt
    //! property system) and its applyAndContinue()/cancel() Q_INVOKABLEs (by meta-call) -- the same decoupled idiom the
    //! proofing-debug handlers use, with no concrete-type coupling to the QML model. QPointer-guarded (see the dtor note).
    virtual void registerConfirm(QObject* model) = 0;
    virtual void unregisterConfirm(QObject* model) = 0;
    virtual QObject* confirmModel() const = 0;

    //! The Correction keypad's view-model (CorrectionKeypadModel). It is QML-instantiated and transient (created when the
    //! Correction keypad proofing tab loads, destroyed when it unloads), with NO objectName -- so a C++ command handler
    //! cannot reach the live instance any other way. The model self-registers here on init() and unregisters in its dtor;
    //! the dev reprise.keypad-action handler reaches it as a bare QObject* and drives its dispatch()/removeSelectedBeats()/
    //! setInsertMode()/togglePenRest()/placeAtInputCursorForTest() Q_INVOKABLEs by meta-call and reads its canEdit/
    //! canRemoveBeats/insertMode Q_PROPERTYs -- the same decoupled idiom the navigator/confirm handlers use. QPointer-guarded.
    virtual void registerKeypad(QObject* model) = 0;
    virtual void unregisterKeypad(QObject* model) = 0;
    virtual QObject* keypadModel() const = 0;

    //! Reprise 0.35.1 REUSABLE BRANDED CONFIRMATION DIALOG. The generic RepriseConfirmDialog's view-model (RepriseConfirmDialogModel)
    //! is QML-instantiated and transient, so a C++ command handler cannot reach the live instance; it self-registers here on load()
    //! and unregisters in its dtor (and on invoke). The dev reprise.confirm-dialog-get-state / confirm-dialog-invoke handlers reach
    //! it as a bare QObject* and read its title/message/buttons Q_PROPERTYs + drive its invoke() by meta-call -- the same decoupled
    //! idiom registerConfirm() uses for the post-import Confirm dialog, with no concrete-type coupling. QPointer-guarded in the impl.
    virtual void registerConfirmDialog(QObject* model) = 0;
    virtual void unregisterConfirmDialog(QObject* model) = 0;
    virtual QObject* confirmDialogModel() const = 0;

    //! Reprise 0.35.1 REUSABLE BRANDED CONFIRMATION DIALOG -- the config HANDOFF. A consumer builds a RepriseConfirmDialogConfig
    //! (title + message + buttons, each button carrying a bound std::function action captured BY VALUE), stashes it here with
    //! setPendingConfirmDialog(), then opens musescore://reprise/confirm-dialog. The freshly-created QML model TAKES it in load()
    //! via takePendingConfirmDialog() and owns it for the dialog's life. Stored here (APP-LIFETIME) rather than on the transient
    //! opener so the opener can be destroyed the instant it returns (the post-import Confirm dialog's synchronous root.hide())
    //! without stranding the callbacks -- THIS is the lifetime fix. take...() clears the slot and returns an invalid config when
    //! nothing is pending. GUI-thread only (both the set from the opener and the take from the QML model run on the Qt UI thread).
    virtual void setPendingConfirmDialog(RepriseConfirmDialogConfig config) = 0;
    virtual RepriseConfirmDialogConfig takePendingConfirmDialog() = 0;
};
}
