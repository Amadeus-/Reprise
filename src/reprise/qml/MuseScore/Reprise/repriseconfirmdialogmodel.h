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
#include <vector>

#include <QObject>
#include <QString>
#include <QVariantList>
#include <qqmlintegration.h>

#include "modularity/ioc.h"

#include "ui/imainwindow.h"

#include "internal/iproofingviewcontrol.h"
#include "internal/repriseconfirmdialogconfig.h"

namespace muse {
class IInteractive;
}

namespace mu::reprise {
//! View-model behind the Reprise 0.35.1 REUSABLE branded confirmation dialog (RepriseConfirmDialog.qml). It is GENERIC: it knows
//! nothing about any particular use (the re-import collision is merely its first consumer). A consumer builds a
//! RepriseConfirmDialogConfig (title + message + buttons, each button carrying a bound std::function action captured BY VALUE),
//! hands it to IProofingViewControl::setPendingConfirmDialog(), then opens musescore://reprise/confirm-dialog; this QML-
//! instantiated transient model TAKES the pending config in load() (Component.onCompleted) and OWNS it for the dialog's life.
//!
//! LIFETIME FIX: the config + its callbacks live on the app-lifetime IProofingViewControl until load() moves them into THIS model,
//! so the opener may be destroyed the instant it returns (the post-import Confirm dialog runs root.hide() synchronously right after
//! calling open(), destroying ImportConfirmModel) without stranding the callbacks -- which is exactly why the old
//! interactive()->question() prompt failed (its promise's onResolve was orphaned when the opener's transient parent died). The
//! QML buttons AND the dev reprise.confirm-dialog-invoke MCP tool both call invoke(id), which runs that id's bound action.
//!
//! Follows the CorrectionKeypadModel ctor/init deferral idiom (iocCtxForQmlObject is lazy; the QQmlContext is attached only AFTER
//! the ctor), so nothing context-dependent runs in the ctor -- it is all deferred to load(). REPRISE DIVERGENCE (src\reprise).
class RepriseConfirmDialogModel : public QObject, public muse::Contextable
{
    Q_OBJECT

    //! The dialog title + body message, read from the pending config in load(). Read-only to QML.
    Q_PROPERTY(QString title MEMBER m_title NOTIFY loaded)
    Q_PROPERTY(QString message MEMBER m_message NOTIFY loaded)

    //! The buttons, as a QVariantList of { label, id, isDefault, isDestructive } maps (the bound std::function actions are NOT
    //! exposed -- they stay C++-side in m_buttons). A Repeater in the QML binds to this; each delegate renders accent when
    //! isDefault and destructive when isDestructive, and calls invoke(id). Read-only to QML, refreshed by load() via NOTIFY.
    Q_PROPERTY(QVariantList buttons READ buttons NOTIFY loaded)

    QML_ELEMENT

    //! App-lifetime bridge to the LIVE view-models. This transient dialog self-registers its model here on load() and
    //! unregisters on invoke()/in its dtor, so the dev reprise.confirm-dialog-get-state / confirm-dialog-invoke handlers can reach
    //! it with no concrete-type coupling. It is ALSO the config-handoff channel (setPendingConfirmDialog/takePendingConfirmDialog).
    //! GlobalInject (not context-scoped). Resolved only from load() onward (never in the ctor), per the deferral idiom above.
    muse::GlobalInject<mu::reprise::IProofingViewControl> proofingViewControl;

    //! LIFETIME DECOUPLE (Reprise 0.35.1): the app MAIN window, used to re-anchor this dialog so its lifetime is INDEPENDENT of
    //! whatever window was top when it opened. The re-import collision prompt is raised from INSIDE the import-confirm dialog's
    //! applyAndContinue(), so muse's InteractiveProvider both (a) QObject-parents it to the import-confirm window
    //! (createObject(topWindow())) and (b) transient-parents it there (WindowView::resolveParentWindow falls through to
    //! interactive()->topWindow()). Destroying the import-confirm window -- the GUI's root.hide() OR the MCP dismiss teardown's
    //! forceCloseAndSettle -- therefore cascade-destroys THIS dialog on BOTH links, nulling the registered model so the
    //! confirm-dialog-get-state/-invoke MCP tools report "no confirm dialog is open". Re-anchoring BOTH links to the (app-lifetime)
    //! main window makes it survive either teardown. Context-scoped (MODULE_CONTEXT_INTERFACE); resolved from
    //! load()/anchorDialogToMainWindow() onward (Component.onCompleted, after the QQmlContext attaches) -- never in the ctor.
    muse::ContextInject<muse::ui::IMainWindow> mainWindow = { this };

public:
    explicit RepriseConfirmDialogModel(QObject* parent = nullptr);
    ~RepriseConfirmDialogModel() override;

    //! The OPEN entry a consumer calls to CONFIGURE + SHOW the reusable dialog. It stashes `config` (title + message + buttons,
    //! each carrying a bound std::function action) on the app-lifetime IProofingViewControl -- so the config + callbacks OUTLIVE
    //! the opener -- then opens musescore://reprise/confirm-dialog through the given interactive surface; the freshly-created QML
    //! model TAKES the config in its load(). Static (no instance needed): the consumer passes its own injected control +
    //! interactive. A no-op if either is null. The consumer may then return immediately and be destroyed; the dialog stands alone.
    static void open(const std::shared_ptr<mu::reprise::IProofingViewControl>& control,
                     const std::shared_ptr<muse::IInteractive>& interactive,
                     RepriseConfirmDialogConfig config);

    //! Called from the dialog's Component.onCompleted: self-register for the MCP handlers, then TAKE the pending config from
    //! IProofingViewControl (title + message + buttons incl. their bound actions) and own it for the dialog's life. Emits
    //! loaded() so the title/message/buttons bindings refresh together. Safe with no pending config (leaves everything empty).
    Q_INVOKABLE void load();

    //! LIFETIME DECOUPLE: re-anchor the just-created dialog `dialog` (the StyledDialogView root) to the app MAIN window on BOTH
    //! parent links -- its QObject parent (setParent, to break muse's createObject(topWindow()) ownership cascade) AND its transient
    //! parent (the WindowView `parentWindow` property, to break both the Qt window-teardown cascade and WindowView's parent-
    //! visibleChanged->close() hook). Called from Component.onCompleted BEFORE the dialog shows, so WindowView::resolveParentWindow()
    //! already sees `parentWindow` set and skips its interactive()->topWindow() fallback (== the opener). A no-op (leaves the pre-fix
    //! muse parenting untouched, never worse) when the main window or `dialog` is unresolved. The opener is thus free to be hidden
    //! (GUI Save) or destroyed (the MCP dismiss teardown) without taking this dialog -- and its registered model -- down with it.
    Q_INVOKABLE void anchorDialogToMainWindow(QObject* dialog);

    //! Run the bound action for the button with this id, then unregister (the QML closes the window with root.hide() right after).
    //! Called by BOTH the QML buttons and the dev reprise.confirm-dialog-invoke MCP tool. The action owns its context by value
    //! (shared_ptr copies etc.), so it runs correctly even though whoever opened the dialog is long gone. A no-op (just closes)
    //! when the id is unknown -- so an unknown id still resolves the dialog rather than stranding it.
    Q_INVOKABLE void invoke(const QString& buttonId);

    //! Buttons accessor for the `buttons` Q_PROPERTY: a QVariantList of { label, id, isDefault, isDestructive } maps.
    QVariantList buttons() const;

signals:
    //! Fired once load() has filled the title/message/buttons, so the read-only bindings (and the buttons Repeater) refresh together.
    void loaded();

private:
    //! Drop the self-registration so the dev confirm-dialog handlers never reach a departed model. Idempotent (the control also
    //! QPointer-guards this), called from invoke() and the dtor.
    void unregister();

    QString m_title;
    QString m_message;

    //! The configured buttons, incl. each one's bound std::function action (never exposed to QML/MCP). Owned for the dialog's life;
    //! moved in from the pending config in load().
    std::vector<RepriseConfirmButton> m_buttons;
};
}
