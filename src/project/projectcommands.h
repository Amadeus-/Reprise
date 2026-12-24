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

#include <string>
#include <tuple>

#include "rcommand/typedcommand.h"
#include "projectcommandsenums.h" // IWYU pragma: export

namespace mu::project {
using muse::MnemonicString;
using muse::TranslatableString;
using muse::rcommand::Command;
using muse::rcommand::FieldsScheme;
using muse::rcommand::Field;
using muse::rcommand::Presence;
using muse::rcommand::Availability;
using muse::rcommand::Decoration;

struct NewCommand {
    cprop_decl id = Command("command://project/new");
    cprop_decl title = MnemonicString("project", "&New…");
    cprop_decl description = TranslatableString("project", "Create a new project");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::NEW_FILE);
    cprop_decl availabilities = Availability::UI;
};

struct OpenCommand {
    cprop_decl id = Command("command://project/open");
    cprop_decl title = MnemonicString("project", "&Open…");
    cprop_decl description = TranslatableString("project", "Open a project");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::OPEN_FILE);
    cprop_decl availabilities = Availability::All;

    std::string url;
    std::string displayName;

    cprop_decl input = FieldsScheme {
        Field{ "url", &OpenCommand::url, "URL of the project to open (optional)", Presence::Optional },
        Field{ "display_name", &OpenCommand::displayName, "Display name of the project (optional)", Presence::Optional },
    };
};

struct CloseCommand {
    cprop_decl id = Command("command://project/close");
    cprop_decl title = MnemonicString("project", "&Close");
    cprop_decl description = TranslatableString("project", "Close the project");
    cprop_decl availabilities = Availability::All;
};

struct SaveCommand {
    cprop_decl id = Command("command://project/save");
    cprop_decl title = MnemonicString("project", "&Save");
    cprop_decl description = TranslatableString("project", "Save the project");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::SAVE);
    cprop_decl availabilities = Availability::All;

    SaveKind kind = SaveKind::Save;
    std::string path;

    cprop_decl input = FieldsScheme {
        Field{ "kind", &SaveCommand::kind, "Save kind", Presence::Optional },
        Field{ "path", &SaveCommand::path, "Path of the project to save", Presence::Optional },
    };
};

// Reprise §8 divergence (re-check on +Update): upstream declares these as `redirect = SaveCommand(SaveKind::X)` aliases. The dispatcher
// re-checks command state under SaveCommand::id, which is gated on NeedSave, so Save As / Save a Copy / Save Selection / Save to Cloud were
// silently rejected on a clean project. They are direct commands here (own handler + own gate in projectcommandsstate.cpp); SaveCommand
// stays plain Save (NeedSave). SaveAt is new (it was only reachable as SaveCommand{kind=at}).

struct SaveAsCommand {
    cprop_decl id = Command("command://project/save/as");
    cprop_decl title = MnemonicString("project", "Save &as…");
    cprop_decl description = TranslatableString("project", "Save the project as");
    cprop_decl availabilities = Availability::All;
};

struct SaveAtCommand {
    cprop_decl id = Command("command://project/save/at");
    cprop_decl title = MnemonicString("project", "Save a&t path");
    cprop_decl description = TranslatableString("project", "Save the project at the given path");
    cprop_decl availabilities = Availability::API;

    std::string path;

    cprop_decl input = FieldsScheme {
        Field{ "path", &SaveAtCommand::path, "Path to save the project at", Presence::Required },
    };
};

struct SaveACopyCommand {
    cprop_decl id = Command("command://project/save/copy");
    cprop_decl title = MnemonicString("project", "Save a &copy…");
    cprop_decl description = TranslatableString("project", "Save a copy of the project");
    cprop_decl availabilities = Availability::UI;
};

struct SaveSelectionCommand {
    cprop_decl id = Command("command://project/save/selection");
    cprop_decl title = MnemonicString("project", "Save &selection…");
    cprop_decl description = TranslatableString("project", "Save the selection of the project");
    cprop_decl availabilities = Availability::UI;
};

struct SaveToCloudCommand {
    cprop_decl id = Command("command://project/save/cloud");
    cprop_decl title = MnemonicString("project", "Save to clo&ud…");
    cprop_decl description = TranslatableString("project", "Save the project to cloud");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::CLOUD_FILE);
    cprop_decl availabilities = Availability::UI;
};

struct PublishCommand {
    cprop_decl id = Command("command://project/publish");
    cprop_decl title = MnemonicString("project", "Publish to &MuseScore.com…");
    cprop_decl description = TranslatableString("project", "Publish the project to MuseScore.com");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::CLOUD_FILE);
    cprop_decl availabilities = Availability::All;
};

struct ShareAudioCommand {
    cprop_decl id = Command("command://project/share-audio");
    cprop_decl title = MnemonicString("project", "Share on &Audio.com…");
    cprop_decl description = TranslatableString("project", "Share the project on Audio.com");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::SHARE_AUDIO);
    cprop_decl availabilities = Availability::All;
};

struct ExportCommand {
    cprop_decl id = Command("command://project/export");
    cprop_decl title = MnemonicString("project", "&Export…");
    cprop_decl description = TranslatableString("project", "Export the project");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::SHARE_FILE);
    cprop_decl availabilities = Availability::All;
};

struct ConvertToScoreCommand {
    cprop_decl id = Command("command://project/convert-to-score");
    cprop_decl title = MnemonicString("project", "Convert &file…");
    cprop_decl description = TranslatableString("project", "Convert a file to a score");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::IMPORT);
    cprop_decl availabilities = Availability::All;
};

struct PropertiesCommand {
    cprop_decl id = Command("command://project/properties");
    cprop_decl title = MnemonicString("project", "Project propert&ies…");
    cprop_decl description = TranslatableString("project", "Project properties");
    cprop_decl availabilities = Availability::UI;
};

struct PrintCommand {
    cprop_decl id = Command("command://project/print");
    cprop_decl title = MnemonicString("project", "&Print…");
    cprop_decl description = TranslatableString("project", "Print the project");
    cprop_decl decoration = Decoration(muse::ui::IconCode::Code::PRINT);
    cprop_decl availabilities = Availability::UI;
};

struct ClearRecentCommand {
    cprop_decl id = Command("command://project/clear-recent");
    cprop_decl title = MnemonicString("project", "&Clear list of recent files");
    cprop_decl description = TranslatableString("project", "Clear list of recent files");
    cprop_decl availabilities = Availability::All;
};

struct ContinueLastSessionCommand {
    cprop_decl id = Command("command://project/continue-last-session");
    cprop_decl title = MnemonicString("project", "Continue last session");
    cprop_decl description = TranslatableString("project", "Continue the last session");
    cprop_decl availabilities = Availability::All;
};

//! NOTE Reprise read-only MCP/API query: current project state. Registered directly on the dispatcher (no
//! commands-state gating), so it is always callable and reports isOpen = false when nothing is loaded.
struct GetProjectStateCommand {
    static const inline auto id = muse::rcommand::Command("command://project/get-state");
    static const inline auto title = muse::MnemonicString("project", "Get project state");
    static const inline auto description = muse::TranslatableString("project", "Get the current project state (open, name, path, dirty, cloud)");
    static const inline auto availabilities = muse::rcommand::Availability::API;
    static const inline auto annotations = muse::rcommand::Annotation::ReadOnly;

    struct Output {
        bool isOpen = false;
        std::string displayName;
        std::string path;
        bool isDirty = false;
        bool isCloud = false;
        bool isNewlyCreated = false;
    };

    using O = GetProjectStateCommand::Output;
    static const inline auto output = std::tuple {
        muse::rcommand::Field{ "isOpen", &O::isOpen, "Whether a project is currently open" },
        muse::rcommand::Field{ "displayName", &O::displayName, "Display name of the open project" },
        muse::rcommand::Field{ "path", &O::path, "Filesystem path of the open project (empty if unsaved/new)" },
        muse::rcommand::Field{ "isDirty", &O::isDirty, "Whether the project has unsaved changes" },
        muse::rcommand::Field{ "isCloud", &O::isCloud, "Whether the project is a cloud project" },
        muse::rcommand::Field{ "isNewlyCreated", &O::isNewlyCreated, "Whether the project was newly created and not yet saved" },
    };
};
}
