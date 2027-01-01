#pragma once

// ui_xui_frontend_starmenu, native: the star menu's front end part (stage 1 ui_xui_frontend_starmenu.cpp): the front
// end menu and its save game slots, the pause menu's set up and clean up, the items those menus enable, name and run,
// and the quick search's status and result the link placed in the same file. Functions are named after their stage 1
// symbols and marked with them where they are defined. StarMenu___MeFrontendTransToFinished, the attract sequence's
// video end callback, is declared in ui_xui_frontend.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_frontend.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::ui {

// The quick search (SearchQuick, scene 112): its status shown and the result it picks. _MeSaveSlotMatches is named
// after the star menu but only the quick search calls it, on its own list of result indices.
void SearchQuick___MeSetStatus(uiSearchQuick_s* self, uint32_t status);
void SearchQuick___MeCollectNear(uiSearchQuick_s* self, ds::dsList2_s* list, uint32_t unused, uint32_t value, uint32_t range);
int32_t SearchQuick___MePickResult(uiSearchQuick_s* self);
uint32_t StarMenu___MeSaveSlotMatches(uiSearchQuick_s* self, const ds::dsList2_s* list, uint32_t count);

// The front end menu (StarMenu of type kStarMenuFrontend): its set up, tick, refresh, back press and first press, and
// the menu scene it opens over itself.
void StarMenu___MeSetupFrontend(uiStarMenu_s* self, void* control, uint32_t mode, uint32_t title, uint32_t slot, void* list, uint32_t selected);
void StarMenu___MeFrontendTick(uiStarMenu_s* self, float dt);
void StarMenu___MeFrontendRefresh(uiStarMenu_s* self, uint32_t focus);
uint32_t StarMenu___MeFrontendProcessBack(uiStarMenu_s* self, uint32_t force);
void StarMenu___MeFrontendButtonPressed(uiStarMenu_s* self);
void StarMenu__PanicButton(uiStarMenu_s* self);
uint32_t StarMenu__TransToFrontendMenu(uiStarMenu_s* self, uint32_t menu);

// The front end's save game slots: their set up, the device and enumeration steps, their clean up and the slot of a
// leaf.
void StarMenu___MeFrontendInitSaveGame2(uiStarMenu_s* self, uint32_t title, uint32_t firstSlot, ds::dsList2_s* list, uint32_t selected);
void StarMenu___MeFrontendSetSaveGameMode2(uiStarMenu_s* self, uint32_t mode);
void StarMenu___MeFrontendTickSaveGames2(uiStarMenu_s* self);
void StarMenu___MeFrontendResetSaveGames(uiStarMenu_s* self);
void StarMenu___MeFrontendCleanUpSaveGame(uiStarMenu_s* self);
uint32_t StarMenu___MeFrontendMapLeafToSaveGameSlot(uiStarMenu_s* self, uint32_t leaf);

// The pause menu (StarMenu of type kStarMenuPause): its set up and clean up, a save tried and a warning shown.
void StarMenu___MeSetupPause(uiStarMenu_s* self, uint32_t mode);
void StarMenu___MePauseCleanUp(uiStarMenu_s* self);
uint32_t StarMenu___MeTryToSaveGame(uiStarMenu_s* self, uint32_t a, uint32_t autoSave, uint32_t fromPause, uint32_t* outQuit);
void StarMenu___MeAddSubjectLineWarning(uiStarMenu_s* self, const char* text);

// The items of both menus: whether one is enabled, the text it shows instead of its own and what it does.
uint32_t StarMenu___MeGetFrontendItemEnabled(uiStarMenu_s* self, uint32_t item, uint32_t leaf);
const char16_t* StarMenu___MeGetFrontendCustomItemText(uiStarMenu_s* self, uint32_t item, const char* locText, const void* record, uint32_t leaf, uint32_t* outShown, int32_t* outPlain);
uint32_t StarMenu___MeHandleFrontendAction(uiStarMenu_s* self, uint32_t item);

// Native only. The pause menu's control options, shared with the PC settings (game/settings/settings_game_options.h):
// the item's option in the current player's profile (0 or 1), and the item run as _MeHandleFrontendAction runs it, on
// the garden cursor of `scene` (the ui system's scene; null for none). The items: 150 camera look across, 151 camera
// look up and down, 152 camera controls (the control style), 167 cursor controls.
uint32_t StarMenuControlOption(uint32_t item);
void StarMenuToggleControlOption(app::appScene_s* scene, uint32_t item);

}  // namespace detip::native::ui
