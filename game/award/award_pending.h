#pragma once

// award, native: what the native award code calls that has no native version yet. Declared only, with the guest symbol
// each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads inline from structures that have no native layout yet
// (the app's scene units, the scene's garden, the player award workspaces). They are declared as accessors, with the
// address or offset the original reads. The player, the asset ids and the strings come from the requirements and
// stats pending headers.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/award/award_types.h"
#include "game/requirements/requirements_pending.h"  // player::*, asset::*, asset::assetManOpen, libcmt::strncpy_s and sprintf_s, gl::glStringCompare, app::appSceneGetActiveScene

namespace detip::native::app {

// The scene of the scene workspace's really active unit (+0xC64 of g_appSceneWorkspace, 0x83D26F70), the drawn one;
// null without one. Read inline.
appScene_s* appSceneGetReallyActiveScene();

// The garden of a scene: the word at +2276 of its pinata workspace at +18944. Read inline (through a null scene too).
garden::gardenMain_s* appSceneGetGarden(const appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::libcmt {

// strchr(string, character) (sub_82ADE630): the guest CRT's own.
char* strchr(char* string, int32_t character);

}  // namespace detip::native::libcmt

namespace detip::native::player {

// meExecuteAwardScript(player, id) (sub_8252B500): nonzero while a script runs for the award.
int32_t meExecuteAwardScript(playerInst_s* player, const award::awardId_s* id);

// meAcceptAward(player, id) (sub_8252B128): nonzero when the award was given.
int32_t meAcceptAward(playerInst_s* player, const award::awardId_s* id);

// playerInstSendMessage(player, msg) (sub_8252C6B8).
uint32_t playerInstSendMessage(playerInst_s* player, void* msg);

// The award being shown (Me_280.pendingAward, the word at 0x83DBECC0), null for none. Read inline.
const void* playerAwardsGetPendingAward();

}  // namespace detip::native::player

namespace detip::native::support {

// supportSceneIsThisTheMainGardenScene(scene) (sub_8228D090).
int32_t supportSceneIsThisTheMainGardenScene(const app::appScene_s* scene);

}  // namespace detip::native::support

namespace detip::native::ui {

// uiStateGetWord(offset): a counter of the can do set in use, by its byte offset. Native in ui_game.h, declared here as
// defined: that header brings in support types that clash with requirements_pending.h.
int32_t uiStateGetWord(uint32_t offset);

// uiSystemMessageHandler(msg) (sub_8228E258).
uint32_t uiSystemMessageHandler(void* msg);

}  // namespace detip::native::ui
