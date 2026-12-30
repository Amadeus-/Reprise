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

#include <functional>
#include <vector>

#include <QString>

namespace mu::reprise {
//! Reprise 0.35.1 REUSABLE BRANDED CONFIRMATION DIALOG -- the plain-C++ configuration a consumer builds to drive the generic
//! RepriseConfirmDialog (RepriseConfirmDialogModel + RepriseConfirmDialog.qml). It is deliberately NOT a QObject and carries no
//! Qt meta-object: it holds the per-button bound ACTIONS as std::function, which cannot cross QML/MCP. A consumer fills one of
//! these, hands it to IProofingViewControl::setPendingConfirmDialog (which stores it APP-LIFETIME), then opens the dialog URI;
//! the freshly-created QML model TAKES it in load() and owns it for the dialog's life. THIS is the lifetime fix: the config +
//! callbacks live on the app-lifetime control, independent of whoever opened the dialog, so the opener can be destroyed the
//! instant it returns (e.g. the post-import Confirm dialog's synchronous root.hide()) without stranding the callbacks.

//! One button on the branded confirm dialog. `label` is the visible text; `id` is the stable identifier QML buttons AND the MCP
//! confirm-dialog-invoke tool pass to RepriseConfirmDialogModel::invoke(); `isDefault` renders it as the accented primary action
//! (exactly one should be the default); `isDestructive` renders it in the destructive (red) style. `onInvoke` is the bound action
//! run when the button is chosen -- captured BY VALUE by the consumer (e.g. shared_ptr copies that keep their targets alive past
//! the opener). Never exposed to QML/MCP (only label/id/isDefault/isDestructive are).
struct RepriseConfirmButton
{
    QString label;
    QString id;
    bool isDefault = false;
    bool isDestructive = false;
    std::function<void()> onInvoke;
};

//! The whole dialog configuration: a title, a body message, and the ordered buttons. `valid` distinguishes a real pending
//! request from a default-constructed (empty) one returned by takePendingConfirmDialog() when nothing is pending.
struct RepriseConfirmDialogConfig
{
    QString title;
    QString message;
    std::vector<RepriseConfirmButton> buttons;
    bool valid = false;
};
}
