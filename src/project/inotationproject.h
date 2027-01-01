/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-Studio-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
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

#include "global/async/channel.h"
#include "global/async/notification.h"
#include "global/io/path.h"
#include "global/types/ret.h"

#include "notation/inotation_fwd.h"

#include "reprise/internal/importconfirmstate.h"

#include "inotationproject_fwd.h"
#include "types/projecttypes.h"

namespace mu::project {
struct ProjectCreateOptions;
struct ProjectMeta;

class INotationProject
{
public:
    virtual ~INotationProject() = default;

    virtual muse::io::path_t path() const = 0;
    virtual void setPath(const muse::io::path_t& path) = 0;
    virtual muse::async::Notification pathChanged() const = 0;

    virtual QString displayName() const = 0;
    virtual muse::async::Notification displayNameChanged() const = 0;

    virtual muse::Ret load(const muse::io::path_t& path, const OpenParams& params = {}, const std::string& format = "") = 0;
    virtual muse::Ret createNew(const ProjectCreateOptions& projectInfo) = 0;

    virtual bool isCloudProject() const = 0;
    virtual const CloudProjectInfo& cloudInfo() const = 0;
    virtual void setCloudInfo(const CloudProjectInfo& info) = 0;

    virtual const CloudAudioInfo& cloudAudioInfo() const = 0;
    virtual void setCloudAudioInfo(const CloudAudioInfo& audioInfo) = 0;

    virtual bool isNewlyCreated() const = 0;
    virtual void markAsNewlyCreated() = 0;

    virtual bool isImported() const = 0;

    virtual void markAsUnsaved() = 0;

    virtual bool isNeedSave() const = 0;
    virtual muse::async::Notification needSaveChanged() const = 0;
    virtual muse::Ret canSave() const = 0;

    virtual bool needAutoSave() const = 0;
    virtual void setNeedAutoSave(bool val) = 0;

    virtual muse::Ret save(const muse::io::path_t& path = muse::io::path_t(), SaveMode saveMode = SaveMode::Save,
                           bool createBackup = true) = 0;
    virtual muse::Ret savePage(const muse::io::path_t& path, const size_t pageNum) = 0;
    virtual muse::async::Channel<muse::io::path_t, SaveMode> saveComplited() const = 0;

    virtual muse::Ret writeToDevice(QIODevice* device) = 0;

    virtual ProjectMeta metaInfo() const = 0;
    virtual void setMetaInfo(const ProjectMeta& meta, bool undoable = false) = 0;

    virtual notation::IMasterNotationPtr masterNotation() const = 0;
    virtual IProjectAudioSettingsPtr audioSettings() const = 0;

    // Reprise .repr: record the source scan + manifest provenance so Save/Save-As can (re)assemble the bundle. The
    // optional proofingScanPath/Suffix carry the deskewed render Audiveris consumed (stored alongside the literal original).
    virtual void setReprBundleInfo(const muse::io::path_t& originalScanPath, const std::string& originalSuffix,
                                   const std::string& importProvenanceJson,
                                   const muse::io::path_t& proofingScanPath = {},
                                   const std::string& proofingScanSuffix = {},
                                   const std::vector<double>& skewAnglesDeg = {}) = 0;

    // Reprise 0.35.0: read back the original source-scan path recorded by setReprBundleInfo (empty when none). Used by the
    // post-import Confirm dialog's "Save and Continue" to name the first .repr from the scan's base name (import no longer
    // auto-persists at recognition, so the save path is built at confirm time -- see ImportConfirmModel::saveConfirmedProject).
    virtual muse::io::path_t reprOriginalScanPath() const = 0;

    // Reprise 0.37.0: fires when setReprBundleInfo records the scan provenance. A fresh import records it AFTER projectChanged
    // and with no pathChanged pre-save, so consumers that gate on "is an imported scan" (the Edit-import-details button /
    // command) subscribe to this to recompute the instant provenance is recorded, not only at the later save-as to .repr.
    virtual muse::async::Notification reprBundleInfoChanged() const = 0;

    // Reprise 0.19.0: record the "Confirm the basics" result so the NEXT save embeds importconfirm.json. Called by the confirm
    // dialog's apply (Save and Continue) BEFORE save(); never on Cancel. Idempotent; carried verbatim across later saves.
    virtual void setImportConfirmState(const reprise::ImportConfirmState& state) = 0;

    // Reprise 0.19.9: read back the import-confirm provenance already on this project (parsed from the .repr on open, or set by a
    // prior Save and Continue this session). hasImportConfirmState() is false for a plain import / pre-0.19 bundle. Used by the
    // confirm dialog's RE-APPLY so it can PRESERVE the original detected (Audiveris) baseline rather than clobber it.
    virtual bool hasImportConfirmState() const = 0;
    virtual reprise::ImportConfirmState importConfirmState() const = 0;
};

using INotationProjectPtr = std::shared_ptr<INotationProject>;
}
