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
#include "appmenumodel.h"

#include "log.h"
#include "rcommand/commandtypes.h"
#include "types/translatablestring.h"

#include "muse_framework_config.h"

#ifdef MUSE_MODULE_WORKSPACE
#include "workspace/qml/Muse/Workspace/workspacesmenumodel.h"
#endif

#include "notation/inotation.h"
#include "notation/inotationundostack.h"
#include "notation/notationcommands.h"
#include "notationscene/notationmenus.h"

#include "appshell/appshellcommands.h"
#include "project/projectcommands.h"
#include "reprise/reprisecommands.h"
#include "playback/playbackcommands.h"
#include "palette/palettecommands.h"
#include "dockwindow/dockcommands.h"
#include "update/updatecommands.h"
#include "diagnostics/diagnosticscommands.h"
#include "musesampler/musesamplercommands.h"
#include "vst/vstcommands.h"
#include "audio/main/audiocommands.h"
#include "multiwindows/multiwindowscommands.h"
#include "extensions/extensionscommands.h"
#include "testflow/testflowcommands.h"

using namespace muse;
using namespace mu::appshell;
using namespace muse::ui;
using namespace muse::uicomponents;
using namespace mu::project;
using namespace mu::reprise;
using namespace muse::workspace;
using namespace muse::extensions;
using namespace mu::notation;
using namespace mu::playback;
using namespace mu::palette;
using namespace muse::dock;
using namespace muse::update;
using namespace muse::diagnostics;
using namespace muse::musesampler;
using namespace muse::vst;
using namespace muse::audio;
using namespace muse::mi;
using namespace muse::testflow;

AppMenuModel::AppMenuModel(QObject* parent)
    : AbstractMenuModel(parent)
{
    setObjectName("AppMenuModel");

#ifdef MUSE_MODULE_WORKSPACE
    m_workspacesMenuModel = std::make_shared<WorkspacesMenuModel>(this);
#endif
}

void AppMenuModel::load()
{
    TRACEFUNC;

    AbstractMenuModel::load();

#ifdef MUSE_MODULE_WORKSPACE
    m_workspacesMenuModel->load();
#endif

    MenuItemList items {
        makeFileMenu(),
        makeEditMenu(),
        makeViewMenu(),
        makeAddMenu(),
        makeFormatMenu(),
        makeToolsMenu(),
        makeExtensionsMenu(),
        makePreferencesMenu()
    };

    if (globalConfiguration()->devModeEnabled()) {
        items << makeHelpMenu(false);
        items << makeDiagnosticsMenu();
    } else {
        items << makeHelpMenu(true);
    }

    setItems(items);

    setupConnections();

    //! NOTE: removes some undesired platform-specific items
    //! (such as "Start Dictation" and "Special Characters" on macOS)
    appMenuModelHook()->onAppMenuInited();
}

bool AppMenuModel::isGlobalMenuAvailable()
{
    return uiConfiguration()->isGlobalMenuAvailable();
}

void AppMenuModel::setupConnections()
{
    recentFilesController()->recentFilesListChanged().onReceive(this, [this](const RecentFilesChange&) {
        MenuItem& recentMenuItem = findMenu("menu-file-open");
        MenuItemList recentSubMenuItems = makeRecentSubMenuItems();
        recentMenuItem.setSubitems(recentSubMenuItems);
        recentMenuItem.setEnabled(!recentSubMenuItems.empty());
    });

#ifdef MUSE_MODULE_WORKSPACE
    connect(m_workspacesMenuModel.get(), &WorkspacesMenuModel::itemsChanged, this, [this]() {
        MenuItem& workspacesItem = findMenu("menu-workspaces");
        workspacesItem.setSubitems(m_workspacesMenuModel->items());
    });
#endif

    extensionsRegister()->manifestListChanged().onNotify(this, [this]() {
        MenuItem& pluginsMenu = findMenu("menu-extensions");
        pluginsMenu.setSubitems(makeExtensionsSubitems());
    });

    extensionsRegister()->enabledChanged().onReceive(this, [this](const ExtensionUri&) {
        MenuItem& pluginsItem = findMenu("menu-extensions");
        pluginsItem.setSubitems(makeExtensionsSubitems());
    });

    projectSession()->currentNotationChanged().onNotify(this, [this]() {
        auto stack = undoStack();
        if (stack) {
            stack->stackChanged().onNotify(this, [this]() {
                updateUndoRedoItems();
            }, Asyncable::Mode::SetReplace /* FIXME */);
        }

        updateUndoRedoItems();
    });
}

bool AppMenuModel::isMuseSamplerModuleAdded() const
{
#ifdef MUSE_MODULE_MUSESAMPLER
    return museSamplerInfo() != nullptr;
#else
    return false;
#endif
}

MenuItem* AppMenuModel::makeMenuItem(const muse::rcommand::Command& command, MenuItemRole role)
{
    MenuItem* item = makeMenuItem(command);
    item->setRole(role);
    return item;
}

MenuItem* AppMenuModel::makeFileMenu()
{
    MenuItemList recentSubMenuItems = makeRecentSubMenuItems();
    bool openRecentEnabled = !recentSubMenuItems.isEmpty();

    MenuItemList fileItems {
        makeMenuItem(REPRISE_IMPORT_PDF_COMMAND, TranslatableString("appshell/menu/file", "&New…")),
        makeMenuItem(OpenCommand::id),
        makeMenu(TranslatableString("appshell/menu/file", "Open &recent"), recentSubMenuItems, "menu-file-open", openRecentEnabled),
        makeMenuItem(CloseCommand::id),
        makeSeparator(),
        makeMenuItem(SaveCommand::id),
        makeMenuItem(SaveAsCommand::id),
        makeMenuItem(SaveACopyCommand::id),
        makeSeparator(),
        makeMenuItem(ExportCommand::id),
        makeSeparator(),
        makeMenuItem(PropertiesCommand::id),
        makeSeparator(),
        makeMenuItem(PrintCommand::id),
        makeSeparator(),
        makeMenuItem(QuitCommand::id, MenuItemRole::QuitRole)
    };

    return makeMenu(TranslatableString("appshell/menu/file", "&File"), fileItems, "menu-file");
}

MenuItem* AppMenuModel::makeEditMenu()
{
    MenuItemList editItems {
        makeMenuItem(UndoCommand::id),
        makeMenuItem(RedoCommand::id),
        makeMenuItem(ToggleUndoHistoryDockCommand::id),
        makeSeparator(),
        makeMenuItem(CutCommand::id),
        makeMenuItem(CopyCommand::id),
        makeMenuItem(PasteDefaultCommand::id),
        makeMenuItem(PasteHalfCommand::id),
        makeMenuItem(PasteDoubleCommand::id),
        makeMenuItem(CopyPasteSwapCommand::id),
        makeMenuItem(DeleteCommand::id),
        makeSeparator(),
        makeMenuItem(SelectAllCommand::id),
        makeMenuItem(SelectSectionCommand::id),
        makeMenuItem(ShowSearchCommand::id),
        makeSeparator(),
        makeMenuItem(PreferencesCommand::id, MenuItemRole::PreferencesRole)
    };

    return makeMenu(TranslatableString("appshell/menu/edit", "&Edit"), editItems, "menu-edit");
}

mu::notation::INotationUndoStackPtr AppMenuModel::undoStack() const
{
    mu::notation::INotationPtr notation = projectSession()->currentNotation();
    return notation ? notation->undoStack() : nullptr;
}

void AppMenuModel::updateUndoRedoItems()
{
    auto stack = undoStack();

    MenuItem& undoItem = findItem(UndoCommand::id);
    const TranslatableString undoActionName = stack ? stack->topMostUndoActionName() : TranslatableString();
    undoItem.setTitle(undoActionName.isEmpty()
                      ? TranslatableString("action", "Undo")
                      : TranslatableString("action", "Undo ‘%1’").arg(undoActionName));

    MenuItem& redoItem = findItem(RedoCommand::id);
    const TranslatableString redoActionName = stack ? stack->topMostRedoActionName() : TranslatableString();
    redoItem.setTitle(redoActionName.isEmpty()
                      ? TranslatableString("action", "Redo")
                      : TranslatableString("action", "Redo ‘%1’").arg(redoActionName));
}

MenuItem* AppMenuModel::makeViewMenu()
{
    MenuItemList viewItems {
#ifndef Q_OS_MAC
        makeMenuItem(FullScreenCommand::id),
#endif
        makeMenuItem(TogglePalettesDockCommand::id),
        makeMenuItem(ToggleMasterPaletteCommand::id),
        makeMenuItem(TogglePropertiesDockCommand::id),
        makeMenuItem(ToggleSelectionFilterDockCommand::id),
        makeMenuItem(ToggleUndoHistoryDockCommand::id),
        makeMenuItem(ToggleNavigatorDockCommand::id),
        makeSeparator(),
        makeMenu(TranslatableString("appshell/menu/view", "&Toolbars"), {
            makeMenuItem(TogglePlaybackDockCommand::id),
            makeMenuItem(ToggleNoteInputDockCommand::id),
            makeMenuItem(ToggleStatusBarDockCommand::id)
        }, "menu-toolbars"),
        makeSeparator(),
        makeMenu(TranslatableString("appshell/menu/view", "&Show"), {
            makeMenuItem(ShowInvisibleCommand::id),
            makeMenuItem(ShowUnprintableCommand::id),
            makeMenuItem(ShowFramesCommand::id),
            makeMenuItem(ShowPageBordersCommand::id),
            makeMenuItem(ShowIrregularCommand::id),
        }, "menu-show"),
        makeSeparator(),
        makeMenuItem(RestoreDefaultLayoutCommand::id),
    };

    return makeMenu(TranslatableString("appshell/menu/view", "&View"), viewItems, "menu-view");
}

MenuItem* AppMenuModel::makeAddMenu()
{
    MenuItemList addItems {
        makeMenu(TranslatableString("appshell/menu/add", "&Notes"), makeNotesItems(), "menu-notes"),
        makeMenu(TranslatableString("appshell/menu/add", "&Intervals"), makeIntervalsItems(), "menu-intervals"),
        makeMenu(TranslatableString("appshell/menu/add", "T&uplets"), makeTupletsItems(), "menu-tuplets"),
        makeSeparator(),
        makeMenu(TranslatableString("appshell/menu/add", "&Measures"), makeMeasuresItems(), "menu-measures"),
        makeMenu(TranslatableString("appshell/menu/add", "&Frames"), makeFramesItems(), "menu-frames"),
        makeMenu(TranslatableString("appshell/menu/add", "&Text"), makeTextItems(), "menu-text"),
        makeMenu(TranslatableString("appshell/menu/add", "&Lines"), makeLinesItems(), "menu-lines"),
    };

    return makeMenu(TranslatableString("appshell/menu/add", "&Add"), addItems, "menu-add");
}

MenuItem* AppMenuModel::makeFormatMenu()
{
    MenuItemList formatItems {
        makeMenuItem(OpenEditStyleCommand::id),
        makeMenuItem(OpenPageSettingsCommand::id),
        makeSeparator(),
        makeMenuItem(OpenBreaksCommand::id),
        makeMenu(TranslatableString("appshell/menu/format", "Str&etch"), {
            makeMenuItem(IncreaseStretchCommand::id),
            makeMenuItem(DecreaseStretchCommand::id),
            makeMenuItem(ResetStretchCommand::id)
        }, "menu-stretch"),
        makeSeparator(),
        makeMenuItem(ResetTextStyleOverridesCommand::id),
        makeMenuItem(ResetBeamsCommand::id),
        makeMenuItem(ResetShapesAndPositionsCommand::id),
        makeMenuItem(ResetToDefaultLayoutCommand::id),
        makeSeparator(),
        makeMenuItem(LoadStyleCommand::id),
        makeMenuItem(SaveStyleCommand::id)
    };

    return makeMenu(TranslatableString("appshell/menu/format", "F&ormat"), formatItems, "menu-format");
}

MenuItem* AppMenuModel::makeToolsMenu()
{
    MenuItemList toolsItems {
        makeMenuItem(OpenTransposeCommand::id),
        makeSeparator(),
        makeMenu(TranslatableString("appshell/menu/tools", "&Voices"), {
            makeMenuItem(SwapVoice12Command::id),
            makeMenuItem(SwapVoice13Command::id),
            makeMenuItem(SwapVoice14Command::id),
            makeMenuItem(SwapVoice23Command::id),
            makeMenuItem(SwapVoice24Command::id),
            makeMenuItem(SwapVoice34Command::id)
        }, "menu-voices"),
        makeMenu(TranslatableString("appshell/menu/tools", "&Measures"), {
            makeMenuItem(SplitMeasureCommand::id),
            makeMenuItem(JoinMeasuresCommand::id)
        }, "menu-tools-measures"),
        makeMenuItem(RemoveSelectedRangeCommand::id),
        makeSeparator(),
        makeMenuItem(RespellPitchesSharpsCommand::id),
        makeMenuItem(RespellPitchesFlatsCommand::id),
        makeMenu(TranslatableString("appshell/menu/tools", "Enharmonic spelling"), {
            makeMenuItem(ChangeEnharmonicSpellingBothCommand::id),
            makeMenuItem(ChangeEnharmonicSpellingCurrentCommand::id),
            makeMenuItem(OptimizeEnharmonicSpellingCommand::id),
        }, "menu-enharmonic-spelling"),
        makeSeparator(),
        makeMenuItem(RegroupRhythmsCommand::id),
        makeSeparator(),
        makeMenuItem(RemoveEmptyTrailingMeasuresCommand::id),
        makeSeparator(),
        //! Reprise (0.19.9): re-open the "Confirm import details" dialog on the current scan. Greys out off a .repr (its enable
        //! rule is in reprisecommandsstate.cpp). Title comes from the command's CommandInfo ("Edit import details…").
        makeMenuItem(REPRISE_EDIT_IMPORT_DETAILS_COMMAND),
    };

    return makeMenu(TranslatableString("appshell/menu/tools", "&Tools"), toolsItems, "menu-tools");
}

muse::uicomponents::MenuItemList AppMenuModel::makeExtensionsSubitems()
{
    MenuItemList subitems {
        makeMenuItem(ExtensionsCommand::id),
    };

    MenuItemList extensions = makeExtensionsItems();

    if (!extensions.empty()) {
        subitems << makeSeparator();
    }

    subitems << extensions;
    return subitems;
}

MenuItem* AppMenuModel::makeExtensionsMenu()
{
    return makeMenu(TranslatableString("appshell/menu/plugins", "E&xtensions"), makeExtensionsSubitems(), "menu-extensions");
}

MenuItem* AppMenuModel::makePreferencesMenu()
{
    //! Reprise (0.22.12): new top-level "Preferences" menu-bar entry, positioned between Extensions
    //! and Help. It REUSES the existing PreferencesCommand (command://app/preferences) that already
    //! backs Edit ▸ Preferences — no new action is defined. Edit ▸ Preferences is left untouched.
    //!
    //! Form: a single-item DROPDOWN, not a direct-action top-level item. The in-window menu bar
    //! (platform/AppMenuBar.qml, used on Windows per the Q_OS_WIN QML_ANONYMOUS path in appmenumodel.h)
    //! renders each top-level row as a FlatButton whose onClicked unconditionally calls
    //! appMenuModel.openMenu(menuId) -> prv.openMenu() -> menuLoader.open(item.item.subitems). There is
    //! no code path that dispatches a command for a childless top-level entry, so a direct-action
    //! top-level item would render its label but open an empty dropdown and never fire the command.
    //! Making it fire directly would require editing the menu-bar delegate (out of this change's scope),
    //! so we use the clean app-side fallback: a "Preferences" dropdown with one child that fires the
    //! command. The child's DISPLAY title is overridden app-side to "Edit Preferences/Settings" via the
    //! makeMenuItem(command, title) overload — the action stays PreferencesCommand::id and the command's
    //! own CommandInfo is untouched; only the visible MenuItem title differs from the default "Preferences…".
    MenuItemList preferencesItems {
        makeMenuItem(PreferencesCommand::id, TranslatableString("appshell/menu/preferences", "&Edit Preferences/Settings"))
    };

    return makeMenu(TranslatableString("appshell/menu/preferences", "&Preferences"), preferencesItems, "menu-preferences");
}

MenuItem* AppMenuModel::makeHelpMenu(bool addDiagnosticsSubMenu)
{
    MenuItemList helpItems;

    //! NOTE: Reprise keeps these online/update help items VISIBLE but DISABLED
    //! as a deliberate "revisit later" reminder. The online/ask-help items are
    //! null-guarded: a command whose module is compiled out of this fork is not
    //! registered, so makeMenuItem() returns nullptr and that item simply does
    //! not appear; the registered ones render disabled.
    //!
    //! The update module is compiled OUT of this fork, so command://update/check
    //! is unregistered and cannot back a menu item. We still want the "Check for
    //! update" reminder visible, so we hand-roll a non-command placeholder: a bare
    //! MenuItem with a unique id (so the model treats it as a real row and renders
    //! it) and an empty intent (so a click dispatches nothing and cannot null-deref),
    //! disabled so it is greyed and inert. Placed where the real item used to be.
    MenuItem* updateCheckPlaceholder = new MenuItem(this);
    updateCheckPlaceholder->setId("reprise-update-placeholder");
    updateCheckPlaceholder->setTitle(TranslatableString("update", "Check for update"));
    updateCheckPlaceholder->setEnabled(false);
    helpItems << updateCheckPlaceholder;
    helpItems << makeSeparator();

    if (addDiagnosticsSubMenu) {
        //! Reprise (0.22.11): the RELEASE Help ▸ Diagnostics submenu is trimmed to only
        //! "Save diagnostic files" (fullSet=false). The DEV-mode top-level Diagnostics
        //! menu keeps the full set via the default fullSet=true call in load().
        helpItems << makeDiagnosticsMenu(/*fullSet*/ false);
        helpItems << makeSeparator();
    }

    helpItems << makeMenuItem(AboutMuseScoreCommand::id, MenuItemRole::AboutRole);
    helpItems << makeMenuItem(AboutQtCommand::id, MenuItemRole::AboutQtRole);
    helpItems << makeMenuItem(AboutMusicXmlCommand::id);
    helpItems << makeMenuItem(AccessibilityStatementCommand::id);
    helpItems << makeSeparator();

    //! Reprise 0.20.0 Feedback Client (Phase 1): Report a bug / Send feedback, their own section between the About group and
    //! Revert to factory settings. Both commands live in the reprise module (always enabled); the titles come from
    //! their CommandInfo.
    helpItems << makeMenuItem(REPRISE_REPORT_BUG_COMMAND);
    helpItems << makeMenuItem(REPRISE_SEND_FEEDBACK_COMMAND);
    helpItems << makeSeparator();

    helpItems << makeMenuItem(RevertToFactoryCommand::id);

    return makeMenu(TranslatableString("appshell/menu/help", "&Help"), helpItems, "menu-help");
}

MenuItem* AppMenuModel::makeDiagnosticsMenu(bool fullSet)
{
    //! Reprise (0.22.11): shared builder for both the DEV-mode top-level Diagnostics menu
    //! and the RELEASE Help ▸ Diagnostics submenu. When fullSet is false (release help
    //! submenu) the menu is trimmed to only "Save diagnostic files"; the default true path
    //! (dev top-level) builds the complete diagnostics tree.
    if (!fullSet) {
        MenuItemList releaseItems {
            makeMenuItem(SaveFilesCommand::id),
        };

        return makeMenu(TranslatableString("appshell/menu/diagnostics", "&Diagnostics"), releaseItems, "menu-diagnostic");
    }

    MenuItemList items {
        makeMenuItem(SaveFilesCommand::id),
        makeMenuItem(ReloadPlaybackCacheCommand::id),
        makeMenu(TranslatableString("appshell/menu/diagnostics", "&System"), makeItems({
            ShowPathsCommand::id,
            ShowGraphicsInfoCommand::id,
            ShowProfilerCommand::id
        }), "menu-system")
    };

    if (isMuseSamplerModuleAdded()) {
        MenuItemList museSamplerItems {
            makeMenuItem(CheckCommand::id),
        };

        if (globalConfiguration()->devModeEnabled()) {
            museSamplerItems << makeMenuItem(ReloadCommand::id);
        }

        items << makeMenu(TranslatableString("appshell/menu/diagnostics", "&MuseSampler"), museSamplerItems, "menu-musesampler");
    }

    if (globalConfiguration()->devModeEnabled()) {
        MenuItemList actionsItems = makeItems({
            ShowActionsCommand::id,
            ShowRCommandsCommand::id
        });

        MenuItemList accessibilityItems = makeItems({
            ShowNavigationTreeCommand::id,
            ShowAccessibleTreeCommand::id,
            DumpAccessibleTreeCommand::id
        });

        MenuItemList engravingItems = makeItems({
            {
                ShowEngravingElementsCommand::id,
                ShowEngravingUndoStackCommand::id,
                ShowEngravingStyleCommand::id
            },
            {
                SHOW_ELEMENT_BOUNDING_RECTS_COMMAND,
                COLOR_ELEMENT_SHAPES_COMMAND,
                SHOW_SEGMENT_SHAPES_COMMAND,
                COLOR_SEGMENT_SHAPES_COMMAND,
                SHOW_SKYLINES_COMMAND,
                SHOW_SYSTEM_BOUNDING_RECTS_COMMAND,
                SHOW_ELEMENT_MASKS_COMMAND,
                SHOW_GAP_RESTS_COMMAND,
                SHOW_LINE_ATTACH_POINTS_COMMAND,
                MARK_EMPTY_STAFF_COMMAND,
                SHOW_ORIGIN_AND_COMBINED_COMMAND,
                MARK_CORRUPTED_MEASURES_COMMAND,
                CheckForScoreCorruptionsCommand::id
            }
        });

        MenuItemList extensionsItems {
            makeMenuItem(OPEN_APIDUMP_COMMAND),
        };

        MenuItemList testflowItems {
            makeMenuItem(OpenScriptsCommand::id),
        };

#ifdef MUSE_MODULE_VST
        MenuItemList vstItems = makeItems({
            UseOldViewCommand::id,
            UseNewViewCommand::id
        });
#endif

        MenuItemList audioItems = makeItems({
            UseDriverModeCommand::id,
            UseHybridModeCommand::id
        });

        items << makeMenu(TranslatableString("appshell/menu/diagnostics", "A&ctions"), actionsItems, "menu-diagnostics-actions")
              << makeMenu(TranslatableString("appshell/menu/diagnostics",
                                       "&Accessibility"), accessibilityItems, "menu-diagnostics-accessibility")
              << makeMenu(TranslatableString("appshell/menu/diagnostics", "&Engraving"), engravingItems, "menu-diagnostics-engraving")
              << makeMenu(TranslatableString("appshell/menu/diagnostics", "E&xtensions"), extensionsItems, "menu-diagnostics-extensions")
              << makeMenu(TranslatableString("appshell/menu/diagnostics", "&Testflow"), testflowItems, "menu-diagnostics-testflow");

#ifdef MUSE_MODULE_VST
        items << makeMenu(TranslatableString("appshell/menu/diagnostics", "&VST"), vstItems, "menu-diagnostics-vst");
#endif

        items << makeMenu(TranslatableString("appshell/menu/diagnostics", "&Audio"), audioItems, "menu-diagnostics-audio")
              << makeMenuItem(MULTIWINDOWS_DEV_SHOW_INFO_COMMAND);
    }

    return makeMenu(TranslatableString("appshell/menu/diagnostics", "&Diagnostics"), items, "menu-diagnostic");
}

MenuItemList AppMenuModel::makeRecentSubMenuItems()
{
    MenuItemList items;
    const RecentFilesList& recentFiles = recentFilesController()->recentFilesList();

    for (const RecentFile& file : recentFiles) {
        OpenCommand openCommand;
        openCommand.url = file.path.toQUrl().toString().toStdString();
        openCommand.displayName = file.displayNameOverride.toStdString();
        rcommand::CommandQuery query = rcommand::make_query(OpenCommand::id, rcommand::toInputParams(openCommand));

        MenuItem* item = new MenuItem(this);
        item->setCommandQuery(query);
        item->setTitle(TranslatableString::untranslatable(file.displayName(/*includingExtension*/ true)));
        item->setSelectable(true);

        bool isCloud = projectConfiguration()->isCloudProject(file.path);
        if (isCloud) {
            item->setIcon(IconCode::Code::CLOUD);
        }

        items << item;
    }

    if (!items.empty()) {
        items << makeSeparator()
              << makeMenuItem(ClearRecentCommand::id);
    }

    return items;
}

MenuItemList AppMenuModel::makeNotesItems()
{
    return makeItems({
        {
            ToggleNoteInputDefaultCommand::id
        },
        {
            AddNoteC_ToNextChordCommand::id,
            AddNoteD_ToNextChordCommand::id,
            AddNoteE_ToNextChordCommand::id,
            AddNoteF_ToNextChordCommand::id,
            AddNoteG_ToNextChordCommand::id,
            AddNoteA_ToNextChordCommand::id,
            AddNoteB_ToNextChordCommand::id
        },
        {
            AddNoteC_ToCurrentChordCommand::id,
            AddNoteD_ToCurrentChordCommand::id,
            AddNoteE_ToCurrentChordCommand::id,
            AddNoteF_ToCurrentChordCommand::id,
            AddNoteG_ToCurrentChordCommand::id,
            AddNoteA_ToCurrentChordCommand::id,
            AddNoteB_ToCurrentChordCommand::id
        }
    });
}

MenuItemList AppMenuModel::makeIntervalsItems()
{
    return makeItems({
        {
            AddInterval1Command::id,
            AddInterval2Command::id,
            AddInterval3Command::id,
            AddInterval4Command::id,
            AddInterval5Command::id,
            AddInterval6Command::id,
            AddInterval7Command::id,
            AddInterval8Command::id,
            AddInterval9Command::id,
            AddInterval10Command::id
        },
        {
            AddIntervalMinus2Command::id,
            AddIntervalMinus3Command::id,
            AddIntervalMinus4Command::id,
            AddIntervalMinus5Command::id,
            AddIntervalMinus6Command::id,
            AddIntervalMinus7Command::id,
            AddIntervalMinus8Command::id,
            AddIntervalMinus9Command::id,
            AddIntervalMinus10Command::id
        }
    });
}

MenuItemList AppMenuModel::makeTupletsItems()
{
    return makeItems({
        AddDupletCommand::id,
        AddTripletCommand::id,
        AddQuadrupletCommand::id,
        AddQuintupletCommand::id,
        AddSextupletCommand::id,
        AddSeptupletCommand::id,
        AddOctupletCommand::id,
        AddNonupletCommand::id,
        OpenTupletConfigureCommand::id
    });
}

MenuItemList AppMenuModel::makeMeasuresItems()
{
    return makeItems(MEASURES_MENU_COMMANDS);
}

MenuItemList AppMenuModel::makeFramesItems()
{
    MenuItemList items {
        makeMenuItem(InsertHBoxCommand::id),
        makeMenuItem(InsertVBoxCommand::id),
        makeMenuItem(InsertTextFrameCommand::id),
        makeMenuItem(InsertFretFrameCommand::id),
        makeSeparator(),
        makeMenu(TranslatableString("notation", "Insert at end of score"), {
            makeMenuItem(AppendHBoxCommand::id),
            makeMenuItem(AppendVBoxCommand::id),
            makeMenuItem(AppendTextFrameCommand::id),
            makeMenuItem(AppendFretFrameCommand::id)
        })
    };

    return items;
}

MenuItemList AppMenuModel::makeTextItems()
{
    return makeItems({
        {
            AddTitleTextCommand::id,
            AddSubtitleTextCommand::id,
            AddComposerTextCommand::id,
            AddLyricistTextCommand::id,
            AddPartTextCommand::id
        },
        {
            AddSystemTextCommand::id,
            AddStaffTextCommand::id,
            AddDynamicCommand::id,
            AddExpressionTextCommand::id,
            AddRehearsalMarkTextCommand::id,
            AddFingeringTextCommand::id
        },
        {
            AddStickingTextCommand::id,
            AddLyricsCommand::id,
            AddFiguredBassCommand::id,
            AddTempoCommand::id
        }
    });
}

MenuItemList AppMenuModel::makeLinesItems()
{
    return makeItems({
        AddSlurCommand::id,
        AddHairpinCrescendoCommand::id,
        AddHairpinDiminuendoCommand::id,
        AddOttava8vaCommand::id,
        AddOttava8vbCommand::id,
        AddNoteLineCommand::id,
        AddBoxLineCommand::id
    });
}

MenuItemList AppMenuModel::makeExtensionsItems()
{
    MenuItemList result;

    KnownCategories categories = extensionsRegister()->knownCategories();
    ManifestList manifests = extensionsRegister()->manifestList(Filter::Enabled);

    auto makeMenuItem = [this](const Manifest& m, const Action& a) {
        rcommand::Command command = makeCommand(m.uri, a.code);
        return this->makeMenuItem(command);
    };

    auto addMenuItems = [this, makeMenuItem](MenuItemList& items, const Manifest& m) {
        MenuItemList sub;
        for (const muse::extensions::Action& a : m.actions) {
            if (!a.showOnAppmenu) {
                continue;
            }
            sub << makeMenuItem(m, a);
        }

        if (sub.empty()) {
            return;
        }

        if (sub.size() == 1) {
            items << sub.at(0);
            return;
        }

        items << makeMenu(TranslatableString::untranslatable(m.title), sub);
    };

    std::map<std::string, MenuItemList> categoriesMap;
    MenuItemList pluginsWithoutCategories;
    for (const Manifest& m : manifests) {
        std::string categoryStr = m.category.toStdString();
        if (!categoryStr.empty()) {
            if (!muse::contains(categories, categoryStr)) {
                categories[categoryStr] = TranslatableString("extensions", m.category);
            }
            MenuItemList& items = categoriesMap[categoryStr];
            addMenuItems(items, m);
        } else {
            addMenuItems(pluginsWithoutCategories, m);
        }
    }

    for (const auto& it : categoriesMap) {
        TranslatableString categoryTitle = muse::value(categories, it.first, {});
        result << makeMenu(categoryTitle, it.second);
    }

    std::sort(result.begin(), result.end(), [](const MenuItem& l, const MenuItem& r) {
        return l.translatedTitle() < r.translatedTitle();
    });

    std::sort(pluginsWithoutCategories.begin(), pluginsWithoutCategories.end(), [](const MenuItem& l, const MenuItem& r) {
        return l.translatedTitle() < r.translatedTitle();
    });

    for (MenuItem* plugin : pluginsWithoutCategories) {
        result << plugin;
    }

    return result;
}
