// pinatascript_callback_live, native: the script commands that read the live session and its users (stage 1
// game/pinatascript/pinatascript_callback.cpp; kept apart because the live headers can not be included beside the
// pinata actor's and the ui game's yet).

#include "game/pinatascript/pinatascript_callback.h"

#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/game_live/game_live.h"
#include "game/live/live.h"
#include "game/live/live_types.h"
#include "game/loc/loc.h"
#include "game/pinatascript/pinatascript_callback/pinatascript_callback_support.h"
#include "game/pinatascript/pinatascript_callback_types.h"
#include "game/pinatascript/pinatascript_inst.h"
#include "game/pinatascript/pinatascript_pending.h"
#include "game/scene/scene_types.h"
#include "game/settings/settings.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::pinatascript {

using namespace callback;

namespace {

// The story intro a new garden plays (aid_scriptpinata_pinata_newgarden's UI_PlayLocVideo). The original lets it be
// skipped only from a profile's second new garden on (the script passes skippable once player stat 9163 is set, or
// whenever tag 73 is not usable); the cheat Skip Story Intro (settingsStoryIntroAlwaysSkippable) makes it skippable on
// the very first garden too.
constexpr char kStoryIntroLocMovie[] = "aid_misc_pinata_locmovie_newgarden";

// Whether this box is a client of a running network game (game session 0 active, its live session running and not
// hosted here), which leaves the garden's markers to the host.
bool IsNetworkClient() {
  const game::gameLiveSession_s& session = game::gameLiveSessionGetSessions()[0];
  if (session.mode != game::kGameLiveSessionActive) {
    return false;
  }
  const live::liveSessionInst_s* inst = session.session;
  return inst != nullptr && inst->mode != 0 && inst->hosting == 0;
}

}  // namespace

// pinatascriptCallback_Garden_AddMarkerList(op, inst): the scene's marker objects added (not on a network client).
uint32_t pinatascriptCallback_Garden_AddMarkerList([[maybe_unused]] pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  if (!IsNetworkClient()) {
    app::appScene_s* scene = inst->scene;
    support::supportPinataMarkerAddMarkerObjects(scene, scene->marker.list);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825241B0, pinatascriptCallback_Garden_AddMarkerList);

// pinatascriptCallback_Garden_AddBackgroundProps(op, inst): the command's background props added to the scene's
// markers (not on a network client).
uint32_t pinatascriptCallback_Garden_AddBackgroundProps(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  if (!IsNetworkClient()) {
    app::appScene_s* scene = inst->scene;
    support::supportPinataMarkerAddBackgroundProps(scene, scene->marker.list, static_cast<int32_t>(CommandOf<pinatascriptCmdWord_s>(op)->value));
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524218, pinatascriptCallback_Garden_AddBackgroundProps);

// pinatascriptCallback_Builder_NotifyHouseBlock(op, inst): the referenced house block bought, and the builder sent
// from the shop to the garden for the UI's user (with its session key, -1 when the user is not signed in).
uint32_t pinatascriptCallback_Builder_NotifyHouseBlock(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kHelperBuilder = 4;
  avatar::avatarInst_s* block = pinatascriptInstGetAvatar(inst, &CommandOf<pinatascriptCmdName_s>(op)->name);
  support::supportPinataMsg_Send_HouseBlockBought(block);
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupGetWorkspace()->users[user].set != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0u);
  }
  support::supportPinataMsg_Send_SendHelperFromShopToGarden(kHelperBuilder, key);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524A80, pinatascriptCallback_Builder_NotifyHouseBlock);

// pinatascriptCallback_UI_PlayLocVideo(op, inst): the localised video of the command's asset (its name for the game's
// language, when that is an aid_ name) opened for the UI's user, skippable as the command says or while tag 73 is not
// usable; nothing in a multiplayer game. Not yet without the UI or without a name; again while the UI has no scene of
// id 125 open.
uint32_t pinatascriptCallback_UI_PlayLocVideo(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdPlayLocVideo_s>(op);
  if (live::liveSessionInstIsMultiplayerGame(0u) != 0) {
    return kOpResultDone;
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return kOpResultNotYet;
  }
  const ui::uiXuiHandleList_s* holder = system->handleManager->lists[kSceneLocVideoWait];
  if (holder == nullptr || FirstHandle(holder) == -1) {
    return kOpResultWait;
  }
  pinatascriptVideoSceneData_s data{};
  const auto* videos = static_cast<const pinatascriptLocVideos_s*>(asset::assetManOpen(cmd->aid));
  const char* name = videos->names[loc::locMainGetWorkspace().language].c_str();
  bool named = false;
  if (std::memcmp(name, kAidPrefix, kAidPrefixSize) == 0) {
    libcmt::strncpy_s(data.name, kPinataScriptVideoNameSize, name, kPinataScriptVideoNameSize - 1);
    named = true;
  }
  asset::assetManCloseData(videos);
  if (!named) {
    return kOpResultNotYet;
  }
  data.unknown_80 = 0;
  data.skippable = cmd->skippable;
  if (support::supportPinataTagIsUsable(kTag73) == 0) {
    data.skippable = 1;
  }
  if (settings::settingsStoryIntroAlwaysSkippable() && std::strcmp(cmd->aid, kStoryIntroLocMovie) == 0) {
    data.skippable = 1;
  }
  data.owner = nullptr;
  ui::uiXuiSystemOpenScene(system, kSceneVideo, &data, ui::uiSystemInstGetUserIndex(), inst->owner, 0u, kNoHandle, 0u, 0u, 0u, 0u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_82524D28, pinatascriptCallback_UI_PlayLocVideo);

// pinatascriptCallback_Cursor_PickupAvatar(op, inst): the cursor's hand opened and the referenced avatar carried by its
// marker (a client asks the host to pick it up); done at once without the avatar, not yet without a cursor.
uint32_t pinatascriptCallback_Cursor_PickupAvatar(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  const auto* cmd = CommandOf<pinatascriptCmdNameWords_s>(op);
  avatar::avatarInst_s* avatar = pinatascriptInstGetAvatar(inst, &cmd->name);
  if (avatar == nullptr) {
    return kOpResultDone;
  }
  cursor::cursorInst_s* cursor = Cursor(inst);
  if (cursor == nullptr) {
    return kOpResultNotYet;
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  cursor::cursorInstOpenToolEx(cursor, 0u, 1u, 1u, nullptr, 0u);
  if (live::liveSessionInstIsClient(0u) == 0) {
    cursor::cursorMarkerCarry(marker, avatar, cmd->first, 0u, 0u);
  } else {
    cursor::cursorMarkerNetSyncRequestPickUp(marker, avatar, cmd->first);
  }
  return kOpResultDone;
}
DETIP_NATIVE(sub_825270E8, pinatascriptCallback_Cursor_PickupAvatar);

// pinatascriptCallback_Cursor_SendCrate(op, inst) (name proposed): a crate (tag 171) of the command's contents and count
// sent at once to the UI's user (its gamertag and id, or an empty name without a signed in user), a gift that becomes
// resident.
uint32_t pinatascriptCallback_Cursor_SendCrate(pinatascriptOp_s* op, pinatascriptInst_s* inst) {
  constexpr uint32_t kCrateTag = 171;
  const auto* cmd = CommandOf<pinatascriptCmdWord_s>(op);
  const live::liveUserInst_s& user = live::liveUserGroupGetWorkspace()->users[ui::uiSystemInstGetUserIndex()];
  uint64_t id = 0;
  const char16_t* name = u"";  // 0x82119F44
  if (user.set != 0) {
    name = user.tag;
    id = user.userId;
  }
  support::supportPinataCrateSendInstantly(inst->scene, 0u, 0u, 1u, kCrateTag, static_cast<int32_t>(cmd->value), cmd->second, 1, 0u, 1, nullptr, id, name, 1u, 0u, 1u, 1u);
  return kOpResultDone;
}
DETIP_NATIVE(sub_825271E8, pinatascriptCallback_Cursor_SendCrate);

}  // namespace detip::native::pinatascript
