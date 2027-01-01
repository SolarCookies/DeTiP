// entity_avatar_pinata_signpost, native: the signposts that lead to the other garden scenes: their class, their
// construction and end, their tick and messages, the texture their sign shows (its own, one it is given, or one opened
// by asset id), the scene switch (the sub garden border opened) and what selecting a trap area's signpost does.
// Stage 1 calls the trap area signposts (Pinarctic 2168, Dessert Desert 2169) house interiors: docs/re/trap_areas.md.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/traps_manager/traps_manager.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "platform/platform_log.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;

constexpr uint32_t kMsgInserted = 163;
constexpr const char* kAnimDefault = "default";  // 0x82115BCC

// The garden's signposts to the trap areas (by tag) and the sub garden's signpost back to the garden; the co-op service
// slot of each trap area, whose player key says who is there (254: nobody), and the slot of no area.
constexpr int32_t kTagArctic = 2168;
constexpr int32_t kTagDesert = 2169;
constexpr int32_t kTagBackToGarden = 2167;
constexpr uint32_t kSlotArctic = 10;
constexpr uint32_t kSlotDesert = 11;
constexpr uint32_t kSlotNone = 12;
constexpr uint8_t kSlotEmpty = 254;

// The follow question: the character line table (383) and its lines for Pinarctic (160), Dessert Desert (161) and the
// way back (162), answered yes in player stat 9052.
constexpr uint32_t kEventSignpost = 383;
constexpr uint32_t kLineFollowArctic = 160;
constexpr uint32_t kLineFollowDesert = 161;
constexpr uint32_t kLineFollowBack = 162;
constexpr uint32_t kStatFollowAnswered = 9052;

constexpr uint32_t kAbilityUseSign = 194;
constexpr uint32_t kAbilitySwitchScene = 173;

// The player stats set on a visit to Pinarctic (9349) and Dessert Desert (9348).
constexpr uint32_t kStatVisitedArctic = 9349;
constexpr uint32_t kStatVisitedDesert = 9348;

// The splash screens uiGameViewHouseInterior shows instead of the question (only when tag 103 is not usable).
constexpr uint32_t kSplashArctic = 1;
constexpr uint32_t kSplashDesert = 2;

// Message 714, sent to every scene controller when a sub garden border opens, with the scene thread it goes to (0 back
// to the garden). The sub garden controller reads the thread as a word at +4.
constexpr uint32_t kMsgSubGardenSignpostFollowed = 714;

struct SubGardenSignpostFollowedMsg {
  obj::objMsg_s head;
  int32_t threadId;  // +4
};

// The garden's three signposts (0x83DBDA34 on the guest).
Ptr<avatarInst_s> g_signposts[3];

// The signpost's stats, null without a stats unit.
const stats::statsAvatarSignpost_s* Stats(avatarInst_s* sign) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(sign)->juice.statsUnit;
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarSignpost_s>(unit->common.get()) : nullptr;
}

// The co-op slot of the area a sign in the garden leads to, kSlotNone for a sign that leads to none. The slots come in twos, so
// a mod's area has that of the game's it is like.
uint32_t SlotOf(int32_t tag) {
  if (tag == kTagArctic) {
    return kSlotArctic;
  }
  if (tag == kTagDesert) {
    return kSlotDesert;
  }
  if (const modding::worlds::ModWorld* const world = modding::worlds::ModWorldOfSign(tag)) {
    return world->from->like == app::kAppSceneIdPinarctic ? kSlotArctic : kSlotDesert;
  }
  return kSlotNone;
}

// Whether a mod's sign can be followed: a session has no message for a mod's area.
bool IsWayOpen(const modding::worlds::ModWorld& world) {
  if (live::liveSessionInstIsMultiplayerGame(0u) == 0) {
    return true;
  }
  platform::LogInfo("mods: {} can't be entered in a shared garden", world.path);
  return false;
}

// Asks whether to follow a sign: the game's by its line, a mod's by its own question, which leaves the answer in the same stat.
uint32_t AskToFollow(int32_t tag, uint32_t line, avatarInst_s* speaker, uint32_t padUser) {
  const modding::worlds::ModWorld* const world = modding::worlds::ModWorldOfSign(tag);
  if (world == nullptr) {
    return game::gameEventSendCharacterFromTableWithArgs(kEventSignpost, line, 0u, speaker, 0u, 1u, nullptr, nullptr, 0u, padUser);
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatFollowAnswered, 0u);
  uint8_t aid[8] = {};
  asset::statsCommonGetStatsAidFromTag(world->question.c_str(), aid);
  return game::gameEventSendCharacterPip(kEventSignpost, aid, speaker, padUser);
}

// The shown cursor of a scene (its pinata workspace's cursor targets), null without a scene.
cursor::cursorInst_s* SceneCursor(app::appScene_s* scene) {
  return scene != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
}

// A cursor's marker recoiled and its tool put away (tool 0).
void ResetCursor(cursor::cursorInst_s* cursor) {
  cursor::cursorMarkerRecoil(cursor::cursorInstGetMarker(cursor), 1u, 1u);
  cursor::cursorInstOpenToolEx(cursor, 0u, 1u, 1u, nullptr, 0u);
}

// The sign's override moved on to the avatar's step (0 out of a scene).
void UpdateOverride(avatarInst_s* sign) {
  gl::glModelTexOverride_s* texOverride = SignpostOf(sign)->texOverride;
  if (texOverride == nullptr) {
    return;
  }
  const float time = sign->scene.get() != nullptr ? sign->_timer.secs : 0.0f;
  gl::glModelTexOverrideUpdate(texOverride, time);
}

// The other texture closed when the sign shows it.
void CloseOtherTexture(avatarInst_s* sign) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  if (part->state == kSignpostStateOther) {
    asset::assetManCloseData(part->otherTexture);
    part->otherTexture = nullptr;
  }
}

void Tick(avatarInst_s* sign) {
  entityAvatarPinataSignpost_meInstTick(sign);
}

}  // namespace

// entityAvatarPinataSignpostClassFuncGet(): the signpost's function table, the pinata avatar's with the signpost's own
// functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataSignpostClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSignpostInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataSignpost_meGetSizeNative;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarPinataSignpost_meInstConstruct>;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataSignpost_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataSignpost_meInstMessage>;
    table.funcs->avatar.tickX = Tick;
    table.funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82361360, entityAvatarPinataSignpostClassFuncGet);

// The signpost's size (native only: the guest's slot is the store's getSize, 8236E7F0, 3800 and 616 bytes).
void entityAvatarPinataSignpost_meGetSizeNative(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSignpostInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataSignpost_meInstConstruct(sign, params, switchable): a sign with an override name in its stats gets
// the override, showing its own texture (opened from the stats). A trap area's sign in the active scene (Pinarctic
// 2168, Dessert Desert 2169) fills the garden's first or second signpost slot, a sub garden's sign back (2167) the
// third. On a client a trap area's sign whose service slot holds a player cannot switch scenes; a switchable sign can.
// Returns 1. (Without stats the original reads the override name from guest memory near 0, which holds zero: no
// override.)
uint32_t entityAvatarPinataSignpost_meInstConstruct(avatarInst_s* sign, const obj::objParams_s* params, int32_t switchable) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(sign->_teamData.get());
  const stats::statsManagerUnit_s* unit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  const auto* stats = unit != nullptr ? stats::StatsAs<stats::statsAvatarSignpost_s>(unit->common.get()) : nullptr;
  part->event = -1;
  part->state = kSignpostStateNone;
  const char* overrideName = stats != nullptr ? stats->textureOverride : nullptr;
  part->texOverride = overrideName != nullptr && overrideName[0] != 0 ? gl::glModelTexOverrideAlloc(sign->_model.draw, overrideName) : nullptr;
  if (part->texOverride.get() != nullptr) {
    uint8_t aid[8];
    std::memcpy(aid, stats->texture, sizeof(aid));
    part->texture = asset::assetManOpen_821D1CD0(aid);
    CloseOtherTexture(sign);
    part->state = kSignpostStateOwn;
    gl::glModelTexOverrideReplaceTexture(part->texOverride, part->texture, 0u);
    UpdateOverride(sign);
  }
  part->otherTexture = nullptr;
  app::appScene_s* scene = app::appSceneGetSceneInState(1);
  app::appScene_s* paramsScene = params->scene;
  bool trapArea = false;
  uint32_t slot = kSlotNone;
  if (paramsScene == scene) {
    const int32_t tag = sign->_pinata.tag;
    if (tag == kTagArctic) {
      g_signposts[0] = sign;
      slot = kSlotArctic;
      trapArea = true;
    } else if (tag == kTagDesert) {
      g_signposts[1] = sign;
      slot = kSlotDesert;
      trapArea = true;
    }
  }
  if (support::supportSceneIsThisASubGardenScene(paramsScene) != 0 && sign->_pinata.tag == kTagBackToGarden) {
    trapArea = false;
    g_signposts[2] = sign;
  }
  if (live::liveSessionInstIsClient(0u) != 0 && trapArea && garden::gardenMainGetPlayerKeys()[slot] != kSlotEmpty) {
    support::supportPinataMsg_Send_AbilityModify(sign, kAbilitySwitchScene, 0u);
  }
  if (switchable != 0) {
    support::supportPinataMsg_Send_AbilityModify(sign, kAbilitySwitchScene, 1u);
  }
  return 1;
}
DETIP_NATIVE(sub_823613F8, entityAvatarPinataSignpost_meInstConstruct);

// entityAvatarPinataSignpost_meInstTick(sign): once the player has seen the follow question of the sign's event and
// answered yes (stat 9052), a trap area's sign shows its service in use when its slot holds a player, else switches
// the scene (on a client, the switch asked of the host with the cursor waiting for its reply); the sign back switches
// the scene with the second cursor pending. With no event left and the happy meter not frozen the sign can be used. A
// sign showing a passed in texture has its override moved on; then it ticks as a pinata avatar.
void entityAvatarPinataSignpost_meInstTick(avatarInst_s* sign) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  if (part->event != -1 && ui::uiGameAlertCheckViewed(static_cast<uint32_t>(part->event)) != 0) {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFollowAnswered, player::playerInstGetCurrentPlayer()) != 0) {
      const uint32_t slot = SlotOf(sign->_pinata.tag);
      if (slot != kSlotNone) {
        if (garden::gardenMainGetPlayerKeys()[slot] != kSlotEmpty) {
          support::supportPinataServiceNetSync_meShowServiceInUse(slot);
        } else if (live::liveSessionInstIsClient(0u) == 0) {
          entityAvatarPinataSignpost_meSwitchGardenScene(sign);
        } else {
          support::supportPinataServiceNetSyncRequestUseService(slot);
          // Without a scene the original reads the marker from guest memory near 0; natively the marker is null.
          cursor::cursorInst_s* cursor = SceneCursor(sign->scene);
          cursor::cursorMarkerSetWaitingForLiveReply(cursor != nullptr ? cursor::cursorInstGetMarker(cursor) : nullptr, 1u, 0u);
        }
      } else {
        entityAvatarPinataSignpost_meSwitchGardenScene(sign);
        ui::uiXuiGetSecondCursorPending() = 1;
      }
    }
    part->event = -1;
  }
  if (part->event == -1 && support::supportPinataGetHappyMeterEventsFrozen() == 0) {
    support::supportPinataMsg_Send_AbilityModify(sign, kAbilityUseSign, 1u);
  }
  if (part->state == kSignpostStateGiven) {
    UpdateOverride(sign);
  }
  pinataavatar::pinataavatarInstTick(sign);
}
DETIP_NATIVE(sub_82361700, entityAvatarPinataSignpost_meInstTick);

// entityAvatarPinataSignpost_meSwitchGardenScene(signpost): the sub garden border of the sign's stats opened with the
// stats' script aid and scene thread. A trap area's sign needs a current player past stage 0, whose visit stat it sets;
// then both cursors are reset and the area's service marked in use for the local user's session (-1 without a signed
// in user).
void entityAvatarPinataSignpost_meSwitchGardenScene(avatarInst_s* signpost) {
  const stats::statsAvatarSignpost_s* stats = Stats(signpost);
  const int32_t xuiScene = ui::uiXuiSceneDbGetScene(stats->xuiScene.scene);
  uint8_t aid[8];
  std::memcpy(aid, stats->subGardenScriptAid, sizeof(aid));
  const int32_t tag = signpost->_pinata.tag;
  const int32_t threadId = static_cast<int32_t>(stats->threadId);
  const uint32_t slot = SlotOf(tag);
  if (slot != kSlotNone) {
    player::playerInst_s* current = player::playerInstGetCurrentPlayer();
    if (current == nullptr || player::playerInstGetStage(current) == 0) {
      return;
    }
    if (tag == kTagArctic || tag == kTagDesert) {
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(tag == kTagArctic ? kStatVisitedArctic : kStatVisitedDesert);
    }
  }
  entityAvatarPinataSignpostOpenSubGardenBorder(threadId, aid, static_cast<uint32_t>(xuiScene));
  if (slot == kSlotNone) {
    return;
  }
  // Without a cursor the original reads its marker from guest memory near 0; natively the reset is skipped.
  cursor::cursorInst_s* cursor = SceneCursor(app::appSceneGetSceneInState(1));
  if (cursor != nullptr) {
    ResetCursor(cursor);
    cursor::cursorInst_s* second = cursor::cursorInstGetPartnerCursor(cursor);
    if (second != nullptr) {
      ResetCursor(second);
    }
  }
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsSignedIn(user) != 0) {
    const uint32_t key = live::liveUserGroupGetSessionKey(user, 0u);
    support::supportPinataServiceSetServiceInUse(1u, slot, key);
  } else {
    support::supportPinataServiceSetServiceInUse(1u, slot, 0xFFFFFFFFu);
  }
}
DETIP_NATIVE(sub_82361D88, entityAvatarPinataSignpost_meSwitchGardenScene);

// entityAvatarPinataSignpostOpenSubGardenBorder(threadId, aid, scene) (name proposed; the tail of the beta's
// meSwitchGardenScene, which IDA names entityAvatarPinataSlotMachineOpenScene): the sub garden border scene opened
// over the in game scene for the ui's user with its init block, the script aid (zero without one) and the scene thread
// to push it on (0 back to the garden); the traps manager's mode cleared; and every scene controller told the sign was
// followed (message 714 with the thread). The sign hands it its stats' thread, a mail alert in a sub garden the main
// border with no aid and thread 0.
void entityAvatarPinataSignpostOpenSubGardenBorder(int32_t threadId, const uint8_t* aid, uint32_t scene) {
  ui::uiSubGardenBorderInit_s init{};
  if (aid != nullptr) {
    std::memcpy(init.scriptAid, aid, sizeof(init.scriptAid));
  }
  init.threadId = threadId;
  ui::uiXuiSystemOpenScene(ui::uiSystemInstGetXuiSystem(), scene, &init, ui::uiSystemInstGetUserIndex(), ui::uiGameGetIngameAllsObj(), 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
  traps::trapsManagerWorkspace_s* const traps = traps::trapsManagerGetWorkspace();
  if (traps->mode != 0) {
    traps->mode = 0;
  }
  SubGardenSignpostFollowedMsg msg{};
  obj::objMsgInit(&msg.head, kMsgSubGardenSignpostFollowed);
  msg.threadId = threadId;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.head);
}
DETIP_NATIVE(sub_82362000, entityAvatarPinataSignpostOpenSubGardenBorder);

// entityAvatarPinataSignpost_meInstDestruct(sign): its textures closed and its override freed, and the garden's
// signpost slot it fills (the first of three that is it) cleared.
void entityAvatarPinataSignpost_meInstDestruct(avatarInst_s* sign) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  if (part->texOverride.get() != nullptr) {
    asset::assetManCloseData(part->texture);
    void* other = part->otherTexture;
    part->texture = nullptr;
    if (other != nullptr) {
      asset::assetManCloseData(other);
      part->otherTexture = nullptr;
    }
    gl::glModelTexOverride_s* texOverride = part->texOverride;
    gl::glModelTexOverrideReplaceTexture(texOverride, nullptr, 0u);
    gl::glMemFree(texOverride);
    part->texOverride = nullptr;
  }
  for (Ptr<avatarInst_s>& slot : g_signposts) {
    if (slot.get() == sign) {
      slot = nullptr;
      return;
    }
  }
}
DETIP_NATIVE(sub_82361638, entityAvatarPinataSignpost_meInstDestruct);

// entityAvatarPinataSignpost_meInstMessage(sign, msg): an animated signpost put in a scene (163) plays its default
// animation; then the pinata avatar's handler, whose result it returns. (Without stats the original reads the flag from
// guest memory near 0, which holds zero.)
uint32_t entityAvatarPinataSignpost_meInstMessage(avatarInst_s* sign, obj::objMsg_s* msg) {
  if (msg->id == kMsgInserted) {
    const stats::statsAvatarSignpost_s* stats = Stats(sign);
    if (stats != nullptr && stats->playsDefaultAnim != 0) {
      store::PlayAnim(sign, kAnimDefault);
    }
  }
  return pinataavatar::_pinataavatarMessageHandler(sign, msg);
}
DETIP_NATIVE(sub_823618D8, entityAvatarPinataSignpost_meInstMessage);

// entityAvatarPinataSignpostShowTexture(sign, texture) (name proposed): the sign shows the texture it is given (the
// other texture it had closed).
void entityAvatarPinataSignpostShowTexture(avatarInst_s* sign, void* texture) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  if (part->texOverride.get() == nullptr) {
    return;
  }
  gl::glModelTexOverrideReplaceTexture(part->texOverride, texture, 0u);
  UpdateOverride(sign);
  const int32_t state = part->state;
  if (state == kSignpostStateGiven) {
    return;
  }
  if (state == kSignpostStateOther) {
    asset::assetManCloseData(part->otherTexture);
    part->otherTexture = nullptr;
  }
  part->state = kSignpostStateGiven;
}
DETIP_NATIVE(sub_82361980, entityAvatarPinataSignpostShowTexture);

// entityAvatarPinataSignpostShowOwnTexture(signpost) (name proposed): the sign back on its own texture (the other
// texture it had closed).
void entityAvatarPinataSignpostShowOwnTexture(avatarInst_s* signpost) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(signpost);
  if (part->texOverride.get() == nullptr) {
    return;
  }
  const int32_t state = part->state;
  if (state == kSignpostStateOwn) {
    return;
  }
  if (state == kSignpostStateOther) {
    asset::assetManCloseData(part->otherTexture);
    part->otherTexture = nullptr;
  }
  part->state = kSignpostStateOwn;
  gl::glModelTexOverrideReplaceTexture(part->texOverride, part->texture, 0u);
  UpdateOverride(signpost);
}
DETIP_NATIVE(sub_82361AE8, entityAvatarPinataSignpostShowOwnTexture);

// entityAvatarPinataSignpostShowAssetTexture(signpost, aid) (name proposed): the sign shows the texture of an asset id,
// opened as its other texture (the previous one closed). The original returns what it leaves in r3 (the override
// update's); natively nothing.
void entityAvatarPinataSignpostShowAssetTexture(avatarInst_s* signpost, const char* aid) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(signpost);
  if (part->texOverride.get() == nullptr) {
    return;
  }
  CloseOtherTexture(signpost);
  part->state = kSignpostStateNone;
  gl::glModelTexOverrideReplaceTexture(part->texOverride, nullptr, 0u);
  part->otherTexture = asset::assetManOpen(aid);
  CloseOtherTexture(signpost);  // never closes: the state is 1 here, as in the original
  part->state = kSignpostStateOther;
  gl::glModelTexOverrideReplaceTexture(part->texOverride, part->otherTexture, 0u);
  UpdateOverride(signpost);
}
DETIP_NATIVE(sub_82361A18, entityAvatarPinataSignpostShowAssetTexture);

// entityAvatarPinataSignpostReleaseTexture(sign, texture) (name proposed): a sign showing `texture` goes back to its
// own (its other texture closed). The original returns what it leaves in r3; natively nothing.
void entityAvatarPinataSignpostReleaseTexture(avatarInst_s* sign, const void* texture) {
  entityAvatarPinataSignpostInst_s* part = SignpostOf(sign);
  gl::glModelTexOverride_s* texOverride = part->texOverride;
  if (texOverride == nullptr || texture != gl::glModelTexOverrideGetTexture(texOverride)) {
    return;
  }
  CloseOtherTexture(sign);
  part->state = kSignpostStateOwn;
  gl::glModelTexOverrideReplaceTexture(part->texOverride, part->texture, 0u);
  UpdateOverride(sign);
}
DETIP_NATIVE(sub_82361B88, entityAvatarPinataSignpostReleaseTexture);

// entityAvatarPinataSignpostHandleActionPreExecute(sign, msg, cursor) (name proposed): selecting a trap area's signpost
// shows the area's splash screen when tag 103 is not usable (uiGameViewHouseInterior; the full game has it, so it never
// shows), and does nothing more while another player is in the area (its service slot's key is not 254). Otherwise, and
// for the sign back to the garden (2167), the player is asked whether to follow the sign (line 160 to 162 of event
// 383), which the sign keeps, and the sign's use ability goes off until the question is answered. The message's answer
// is set to say it was handled. Returns the splash's result while shown or turned away, the ability message's after the
// question, 0 for other signposts (the original returns the sign there).
uint32_t entityAvatarPinataSignpostHandleActionPreExecute(avatarInst_s* sign, obj::objMsg_s* msg, cursor::cursorInst_s* cursor) {
  auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  const int32_t tag = sign->_pinata.tag;
  const uint32_t user = action->flag;
  uint32_t character = 0;
  if (tag == kTagArctic || tag == kTagDesert) {
    const bool arctic = tag == kTagArctic;
    const uint32_t viewed = ui::uiGameViewHouseInterior(arctic ? kSplashArctic : kSplashDesert, user);
    if (viewed != 0 || garden::gardenMainGetPlayerKeys()[arctic ? kSlotArctic : kSlotDesert] != kSlotEmpty) {
      action->answer = 1;
      return viewed;
    }
    character = arctic ? kLineFollowArctic : kLineFollowDesert;
  } else if (tag == kTagBackToGarden) {
    character = kLineFollowBack;
  } else if (const modding::worlds::ModWorld* const world = modding::worlds::ModWorldOfSign(tag)) {
    if (!IsWayOpen(*world) || garden::gardenMainGetPlayerKeys()[SlotOf(tag)] != kSlotEmpty) {
      action->answer = 1;
      return 0;
    }
  } else {
    return 0;
  }
  uint32_t padUser = 0xFFFFFFFFu;
  avatarInst_s* speaker = sign;
  if (cursor != nullptr) {
    padUser = cursor::cursorInstGetPadUser(cursor);
    speaker = reinterpret_cast<avatarInst_s*>(cursor);  // the original hands the event the cursor itself
  }
  SignpostOf(sign)->event = static_cast<int32_t>(AskToFollow(tag, character, speaker, padUser));
  const uint32_t result = support::supportPinataMsg_Send_AbilityModify(sign, kAbilityUseSign, 0u);
  action->answer = 1;
  return result;
}
DETIP_NATIVE(sub_82361C30, entityAvatarPinataSignpostHandleActionPreExecute);

// The garden's signposts and the frontend's lighting of a signpost (native only, unmarked).
avatarInst_s* entityAvatarPinataSignpostGetSlot(uint32_t slot) {
  return g_signposts[slot];
}

void entityAvatarPinataSignpostSetLit(avatarInst_s* signpost) {
  static_cast<pinatajuice::pinatajuiceInst_s*>(signpost->_teamData.get())->display.shown = 1;
}

}  // namespace detip::native::entity
