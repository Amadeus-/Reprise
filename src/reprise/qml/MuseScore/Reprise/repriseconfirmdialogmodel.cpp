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

#include "repriseconfirmdialogmodel.h"

#include <utility>

#include <QVariant>
#include <QVariantMap>
#include <QWindow>

#include "global/types/uri.h"
#include "interactive/iinteractive.h"
#include "ui/imainwindow.h"

#include "log.h"

using namespace mu::reprise;

void RepriseConfirmDialogModel::open(const std::shared_ptr<mu::reprise::IProofingViewControl>& control,
                                     const std::shared_ptr<muse::IInteractive>& interactive,
                                     RepriseConfirmDialogConfig config)
{
    if (!control || !interactive)
    {
        LOGW() << "Reprise confirm dialog (generic): open() with no control/interactive surface -- not shown";
        return;
    }

    //! Mark the config valid (so the QML model's load() distinguishes it from a default-constructed empty one) and stash it on
    //! the APP-LIFETIME control, then open the dialog URI. The model takes the config in load() and owns it for the dialog's life,
    //! so the caller may return + be destroyed immediately after this returns.
    config.valid = true;
    control->setPendingConfirmDialog(std::move(config));

    interactive->open(muse::UriQuery("musescore://reprise/confirm-dialog"));

    return;
}

RepriseConfirmDialogModel::RepriseConfirmDialogModel(QObject* parent)
    : QObject(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
    //! NOTE: Nothing that resolves the IoC context may run here -- iocCtxForQmlObject(this) is lazy and the QQmlContext is
    //! attached only after this ctor returns. All context-dependent wiring (registration + taking the pending config) happens
    //! in load(), called from the dialog's Component.onCompleted.
}

RepriseConfirmDialogModel::~RepriseConfirmDialogModel()
{
    //! Catch-all: drop the self-registration on EVERY dismiss path (a button invoke, the header X, Escape), not just invoke().
    //! Idempotent (the control also QPointer-guards this).
    unregister();
}

void RepriseConfirmDialogModel::load()
{
    //! Publish this live model so the dev confirm-dialog-get-state / confirm-dialog-invoke handlers can reach it by meta-call with
    //! no concrete-type coupling. Mirrors ImportConfirmModel::load / CorrectionKeypadModel::init.
    if (proofingViewControl())
    {
        proofingViewControl()->registerConfirmDialog(this);

        //! TAKE the pending config a consumer stashed before opening this dialog (title + message + buttons incl. their bound
        //! std::function actions). It lived on the app-lifetime control, not on the opener, so it is valid here even though the
        //! opener may already be destroyed (the post-import Confirm dialog's synchronous root.hide()). take...() clears the slot.
        RepriseConfirmDialogConfig cfg = proofingViewControl()->takePendingConfirmDialog();
        if (cfg.valid)
        {
            m_title = cfg.title;
            m_message = cfg.message;
            m_buttons = std::move(cfg.buttons);
        }
    }

    LOGI() << "Reprise confirm dialog (generic): loaded with " << int(m_buttons.size()) << " buttons, title=\"" << m_title << "\"";

    emit loaded();

    return;
}

void RepriseConfirmDialogModel::anchorDialogToMainWindow(QObject* dialog)
{
    //! Re-anchor the dialog to the app MAIN window on BOTH parent links so the opener (the import-confirm window that raised this
    //! collision prompt) can be hidden (GUI Save) or destroyed (the MCP dismiss teardown's forceCloseAndSettle) WITHOUT taking this
    //! dialog -- and its registered model -- down with it. mainWindow is a MODULE_CONTEXT_INTERFACE inject resolved here (called
    //! from Component.onCompleted, after the QQmlContext attaches -- never in the ctor). A null main window or null dialog leaves
    //! muse's default parenting untouched (the pre-fix fallback, never worse).
    QWindow* mw = mainWindow() ? mainWindow()->qWindow() : nullptr;
    if (!mw || !dialog)
    {
        LOGW() << "Reprise confirm dialog (generic): anchorDialogToMainWindow -- no main window / dialog; leaving default parenting";

        return;
    }

    //! LINK 1 -- QObject OWNERSHIP: muse's InteractiveProvider created this dialog as a QObject child of the top window
    //! (createObject(topWindow()) == the import-confirm window). Re-parent it to the main window so destroying the opener's
    //! QQuickView does not delete this dialog as a child. QWindow is a QObject, so it is a valid parent.
    dialog->setParent(mw);

    //! LINK 2 -- TRANSIENT PARENT: set the WindowView `parentWindow` property BEFORE the dialog shows, so
    //! WindowView::resolveParentWindow() uses the main window instead of falling through to interactive()->topWindow() (the opener).
    //! This also re-points WindowView's parent-visibleChanged->close() hook at the (always-visible, app-lifetime) main window, so the
    //! opener hiding/closing can no longer trigger a self-close. setProperty avoids coupling this Reprise code to the muse WindowView type.
    dialog->setProperty("parentWindow", QVariant::fromValue(mw));

    LOGI() << "Reprise confirm dialog (generic): re-anchored to the main window (QObject parent + transient parent)";

    return;
}

QVariantList RepriseConfirmDialogModel::buttons() const
{
    QVariantList out;
    for (const RepriseConfirmButton& b : m_buttons)
    {
        QVariantMap m;
        m["label"] = b.label;
        m["id"] = b.id;
        m["isDefault"] = b.isDefault;
        m["isDestructive"] = b.isDestructive;
        out.append(m);
    }

    return out;
}

void RepriseConfirmDialogModel::invoke(const QString& buttonId)
{
    //! Find this id's bound action (copy it out BEFORE unregistering, so the action can safely do anything -- even open another
    //! dialog -- without this model's state mattering).
    std::function<void()> action;
    for (const RepriseConfirmButton& b : m_buttons)
    {
        if (b.id == buttonId)
        {
            action = b.onInvoke;
            break;
        }
    }

    //! Unregister FIRST so a re-entrant MCP confirm-dialog-get-state during the action never resolves an already-resolving dialog,
    //! and so the dtor's catch-all unregister is a clean no-op once the QML runs root.hide().
    unregister();

    LOGI() << "Reprise confirm dialog (generic): invoke button id=" << buttonId << " (bound action=" << bool(action) << ")";

    if (action)
    {
        action();
    }

    return;
}

void RepriseConfirmDialogModel::unregister()
{
    if (proofingViewControl())
    {
        proofingViewControl()->unregisterConfirmDialog(this);
    }

    return;
}
