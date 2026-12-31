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

#include <utility>

#include <QObject>
#include <QPointer>

#include "iproofingviewcontrol.h"

namespace mu::reprise {
//! NOTE: Trivial in-memory holder of the two live Two-Pane Proofing view-models (follow band + magnifier). All access
//! is on the Qt UI thread (both the model self-registration and the command-handler reads run there), so no locking is
//! needed. The pointers are QPointers so a model destroyed without unregistering auto-nulls -- unregister only clears
//! the slot when it still points at the departing model, so a newer model that registered after is never dropped.
class ProofingViewControl : public IProofingViewControl
{
public:
    ProofingViewControl() = default;

    void registerBand(QObject* model) override
    {
        m_band = model;
    }

    void unregisterBand(QObject* model) override
    {
        if (m_band.data() == model)
        {
            m_band = nullptr;
        }
    }

    QObject* bandModel() const override
    {
        return m_band.data();
    }

    void registerMagnifier(QObject* model) override
    {
        m_magnifier = model;
    }

    void unregisterMagnifier(QObject* model) override
    {
        if (m_magnifier.data() == model)
        {
            m_magnifier = nullptr;
        }
    }

    QObject* magnifierModel() const override
    {
        return m_magnifier.data();
    }

    void registerNavigator(QObject* model) override
    {
        m_navigator = model;
    }

    void unregisterNavigator(QObject* model) override
    {
        if (m_navigator.data() == model)
        {
            m_navigator = nullptr;
        }
    }

    QObject* navigatorModel() const override
    {
        return m_navigator.data();
    }

    void registerEditorView(QObject* view) override
    {
        m_editorView = view;
    }

    void unregisterEditorView(QObject* view) override
    {
        if (m_editorView.data() == view)
        {
            m_editorView = nullptr;
        }
    }

    QObject* editorView() const override
    {
        return m_editorView.data();
    }

    void registerEditorCueSink(QObject* model) override
    {
        m_editorCueSink = model;
    }

    void unregisterEditorCueSink(QObject* model) override
    {
        if (m_editorCueSink.data() == model)
        {
            m_editorCueSink = nullptr;
        }
    }

    QObject* editorCueSink() const override
    {
        return m_editorCueSink.data();
    }

    void registerConfirm(QObject* model) override
    {
        m_confirm = model;
    }

    void unregisterConfirm(QObject* model) override
    {
        if (m_confirm.data() == model)
        {
            m_confirm = nullptr;
        }
    }

    QObject* confirmModel() const override
    {
        return m_confirm.data();
    }

    void registerKeypad(QObject* model) override
    {
        m_keypad = model;
    }

    void unregisterKeypad(QObject* model) override
    {
        if (m_keypad.data() == model)
        {
            m_keypad = nullptr;
        }
    }

    QObject* keypadModel() const override
    {
        return m_keypad.data();
    }

    void registerConfirmDialog(QObject* model) override
    {
        m_confirmDialog = model;
    }

    void unregisterConfirmDialog(QObject* model) override
    {
        if (m_confirmDialog.data() == model)
        {
            m_confirmDialog = nullptr;
        }
    }

    QObject* confirmDialogModel() const override
    {
        return m_confirmDialog.data();
    }

    void setPendingConfirmDialog(RepriseConfirmDialogConfig config) override
    {
        m_pendingConfirmDialog = std::move(config);
    }

    RepriseConfirmDialogConfig takePendingConfirmDialog() override
    {
        RepriseConfirmDialogConfig out = std::move(m_pendingConfirmDialog);
        m_pendingConfirmDialog = RepriseConfirmDialogConfig();

        return out;
    }

private:
    //! The live follow band + magnifier view-models (held as QPointers so they auto-null if a model is destroyed by some
    //! other path first). Driven by the dev reprise.proofing-debug-set-zoom handler through the Qt property system.
    QPointer<QObject> m_band;
    QPointer<QObject> m_magnifier;

    //! The live bad-timing navigator view-model (BadTimingNavigatorModel), held as a QPointer so it auto-nulls if the model
    //! is destroyed by some other path first. Driven by the dev reprise.proofing-debug-navigator handler by meta-call.
    QPointer<QObject> m_navigator;

    //! The main notation editor paint view (notationscene AbstractNotationPaintView), published by the editor-side model so
    //! the bad-timing navigator -- in a different dock -- can map a measure to global screen coords and warp the cursor onto
    //! it. QPointer so it auto-nulls if the editor view is torn down (page reload) before the model unregisters.
    QPointer<QObject> m_editorView;

    //! The editor-side cue sink (ProblemMeasureHighlightModel), published by the editor-side model so the bad-timing
    //! navigator -- in a different dock -- can request the pulse/flash focus cue on the editor overlays at warp time.
    //! QPointer so it auto-nulls if the model is torn down (page reload) before it unregisters.
    QPointer<QObject> m_editorCueSink;

    //! The live post-import Confirm dialog view-model (ImportConfirmModel), held as a QPointer so it auto-nulls if the
    //! modal dialog is destroyed by some other path first. Driven by the dev reprise.confirm-set-field / confirm-get-state /
    //! dismiss-dialog handlers. Only one confirm dialog exists at a time (it is modal), so a single slot suffices.
    QPointer<QObject> m_confirm;

    //! The live Correction keypad view-model (CorrectionKeypadModel), held as a QPointer so it auto-nulls if the proofing
    //! tab is torn down before the model unregisters. Driven by the dev reprise.keypad-action handler by meta-call.
    QPointer<QObject> m_keypad;

    //! Reprise 0.35.1 REUSABLE BRANDED CONFIRMATION DIALOG. The live generic confirm dialog view-model (RepriseConfirmDialogModel),
    //! held as a QPointer so it auto-nulls if the dialog is destroyed by some other path first. Driven by the dev
    //! reprise.confirm-dialog-get-state / confirm-dialog-invoke handlers. Only one generic confirm dialog is up at a time.
    QPointer<QObject> m_confirmDialog;

    //! Reprise 0.35.1 -- the APP-LIFETIME pending config handed over by a consumer (setPendingConfirmDialog) and taken by the
    //! freshly-created QML model in its load() (takePendingConfirmDialog). Holds the per-button std::function actions, so it lives
    //! here -- not on the transient opener -- which is the lifetime fix (the opener may be gone before the model's load() runs).
    RepriseConfirmDialogConfig m_pendingConfirmDialog;
};
}
