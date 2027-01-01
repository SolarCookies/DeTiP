// ui_game_avatar, native: the ui for avatars (stage 1 game/ui/ui_game/ui_game_avatar.cpp): their displays (name, meter,
// hit counter and the list display), their information scene, the new resident and visit flows (and their messages to
// the other boxes), the renames, and the can do holds the avatar displays take.

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/award/award.h"
#include "game/cursor/cursor_access.h"
#include "game/cursor/cursor_tool/cursor_tool_spade.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_houseblock/entity_avatar_pinata_houseblock_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/garden/garden_main_ida.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/table/table.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_cando.h"
#include "game/ui/ui_game/ui_game_pending.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

// The avatar ui workspace (0x83D1E058) and the entry of its mode pack (the guest's table at 0x82BA1850: an unsigned
// value, at most 9).
uiGameAvatarUi_s g_avatarUi = {};
live::netPackEntry_s g_modeEntry = {1, 0, 0, 0, {}, {0.0f, 0, 9}, {}};

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The scenes the displays open (XuiSystem_c::OpenScene's id).
constexpr uint32_t kSceneMeter = 1;
constexpr uint32_t kSceneHitCounter = 2;
constexpr uint32_t kSceneName = 3;
constexpr uint32_t kSceneListDisplay = 4;
constexpr uint32_t kSceneInfo = 30;

// The tags and tag classes the displays and the residence handle on their own.
constexpr int32_t kTagNoDisplay = 173;
constexpr int32_t kTagResidenceExtraEvent = 136;
constexpr uint32_t kClassAnimal = 0;
constexpr uint32_t kClassHelper = 2;
constexpr uint32_t kClassTree = 6;
constexpr uint32_t kClassNoHitCounterA = 9;
constexpr uint32_t kClassHouseBlock = 19;
constexpr uint32_t kClassNoHitCounterB = 29;

// The happiness meter (kind 1) shows only until the player has seen it (stat 9129).
constexpr int32_t kMeterHappiness = 1;
constexpr uint32_t kStatHappinessMeterSeen = 9129;

// The hit counter: the spade's tool, the stat of the spade's level and the tag of a level 0 handle's stats.
constexpr int32_t kSpadeTool = cursor::kCursorToolSpade;
constexpr uint32_t kStatSpadeLevel = 9028;
constexpr int32_t kTagSpadeHandles = 1133;
constexpr uint32_t kMsgQueryBreak = 357;

// The new resident and visit messages to the other boxes, the channel they go on, and the answer for an avatar not
// known here (lis 0x14, ori 2565).
constexpr uint32_t kMsgNewResident = 399;
constexpr uint32_t kMsgNewVisit = 401;
constexpr uint32_t kChannelPinata = 6;
constexpr uint32_t kEUnknownAvatar = 0x00140A05u;

// The stats the residences and visits count.
constexpr uint32_t kStatVisits = 2;
constexpr uint32_t kStatResidents = 3;
constexpr uint32_t kStatSpeciesCount = 4;
constexpr uint32_t kStatRomanceResidents = 28;
constexpr uint32_t kStatFirstResident = 9042;
constexpr uint32_t kStatRenamed = 9315;
constexpr uint32_t kMsgVisited = 478;

// The residence's game event (11) and the extra event of tag 136 (17).
constexpr uint32_t kEventResidence = 11;
constexpr uint32_t kEventExtra = 17;

// The award event of an animal's first visit (31) found in the player's awards.
constexpr uint32_t kEventVisit = 31;

// The labels the ui reads, and the formats of a default name.
constexpr const char* kAvatarParamsRef = "uiAvatarParams";
constexpr const char* kLoctextRef = "avatarGameLoctextRef";
constexpr const char* kKeyRename = "rename";
constexpr const char* kKeyAnimalRename = "animal_rename";
constexpr const char* kKeyAnimalDescription = "animal_description";
constexpr const char* kKeyHelperRename = "helper_rename";
constexpr const char* kKeyHelperDescription = "helper_description";

// The keyboard's title and description buffers (128 characters each).
constexpr uint32_t kKeyboardTextChars = 128;

// A message with one word after its id (the visit's and the break query's).
struct WordMsg {
  obj::objMsg_s head;
  int32_t value;
};

// A hit counter's init data: the count display's, and the level the count was looked up for, which the original keeps
// in the word after it.
struct HitCounterInit {
  uiAvatarCountInit_s count;
  int32_t level;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(HitCounterInit) == 24);
#endif

uiXuiSystem_s* XuiSystem() {
  return uiSystemGetInst()->xuiSystem;
}

// XuiSystem_c::OpenScene of a display for an avatar: the scene's init data given, owned by the cursor, for the ui
// system's user. Returns the scene's handle.
uint32_t OpenAvatarScene(uiXuiSystem_s* root, uint32_t id, const void* init, cursor::cursorInst_s* cursor) {
  return uiXuiSystemOpenScene(root, id, init, uiSystemGetInst()->user, cursor, 0, kNoHandle, 0, 0, 0, 0);
}

// A display of the avatar closed: its handle copied out (the close takes it by address), and when there is one the
// scene closed and the handle forgotten. Stage 1 passes the cursor (or, without one, the owner of the handle's scene)
// as the close's third word, which the close does not read.
void CloseAvatarScene(uiXuiSystem_s* root, uint32_t& field, uint32_t flags) {
  uint32_t handle = field;
  if (handle == kNoHandle) {
    return;
  }
  uiXuiSystemSceneCloseEx(root, &handle, 0, flags);
  field = kNoHandle;
}

// Whether a running session holds back the new resident messages: the current session in a state, with its flag at
// +484 clear.
bool SessionBlocksMessages() {
  const live::liveSessionInst_s* session = live::liveSessionsGetCurrent();
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetHosting(session) == 0;
}

// The extra event of tag 136 sits 16 bytes (4 words) below the residence event in the original's frame, which sets only
// its first two words: its word w is the residence event's word w - 4 (the two words between are never set; natively
// 0). The residence event's word at `index`, counting its type as word 0.
constexpr uint32_t kExtraEventShift = 4;

uint32_t EventWord(const support::supportPinataGameEvent_s& event, uint32_t index) {
  if (index == 0) {
    return event.type;
  }
  if (index <= support::kGameEventAlertWords) {
    return event.alert[index - 1];
  }
  return event.fields[index - 1 - support::kGameEventAlertWords].word;
}

}  // namespace

// uiGameAvatarInit: the avatar ui parameters copied from their asset ("uiAvatarParams", raw in stage 1; the native
// loader fills uiGameAvatarParams_s from the installed json), and the net pack of the new resident messages set up.
void uiGameAvatarInit() {
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kAvatarParamsRef, aid);
  const auto* params = static_cast<const uiGameAvatarParams_s*>(asset::assetManOpen_821D1CD0(aid));
  g_avatarUi.params = *params;
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
  g_avatarUi.modePack.numOfEntries = 1;
  g_avatarUi.modePack.sizeInBits = 0;
  g_avatarUi.modePack.firstEntry = &g_modeEntry;
  g_avatarUi.modePack.sizeInBytes = 0;
  net::meNetPackSetValues(&g_modeEntry);
  net::meNetPackRecalculateBitOffsets(&g_avatarUi.modePack);
}
DETIP_NATIVE(sub_825AD9A8, uiGameAvatarInit);

// meShowAvatarName(cursor, avatar): the avatar's name display opened (scene 3) when it is wanted and not open. Stage 1
// passes three more words, which it does not read.
void meShowAvatarName(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceDisplay_s& display = pinatajuice::JuiceOf(avatar)->display;
  if (static_cast<uint32_t>(display.nameIndex) != kNoHandle || display.shown == 0) {
    return;
  }
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  uiAvatarNameInit_s init;
  init.display.owner = cursor;
  init.display.avatar = avatar;
  init.display.followAvatar = 0;
  init.display.onlyInScene = 0;
  init.playerName = 0;
  display.nameIndex = static_cast<int32_t>(OpenAvatarScene(root, kSceneName, &init, cursor));
}
DETIP_NATIVE(sub_825ADEB0, meShowAvatarName);

// meShowAvatarMeter(cursor, avatar): the avatar's meter opened (scene 1) when it is wanted and not open; the happiness
// meter (kind 1) only until the player has seen it (stat 9129). The juice's display words +0x08 and +0x10 are the
// meter's kind and its scene's handle.
void meShowAvatarMeter(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceDisplay_s& display = pinatajuice::JuiceOf(avatar)->display;
  if (static_cast<uint32_t>(display.unknown_10) != kNoHandle || display.showMeter == 0) {
    return;
  }
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  const int32_t kind = static_cast<int32_t>(display.unknown_08);
  if (kind == 0) {
    return;
  }
  if (kind == kMeterHappiness && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatHappinessMeterSeen, player::playerInstGetCurrentPlayer()) != 0) {
    return;
  }
  uiAvatarMeterInit_s init;
  init.display.owner = cursor;
  init.display.avatar = avatar;
  init.display.followAvatar = 0;
  init.display.onlyInScene = 0;
  init.kind = kind;
  init.min = display.meterMin;
  init.max = display.meterMax;
  display.unknown_10 = static_cast<int32_t>(OpenAvatarScene(root, kSceneMeter, &init, cursor));
}
DETIP_NATIVE(sub_825ADB60, meShowAvatarMeter);

// meShowAvatarHitCounter(cursor, avatar): the hit counter opened (scene 2) while the cursor holds the spade, with the
// spade handle's level (or, for level 0, the level of the current player's spade handle stats) and the hits the
// avatar takes at it: none for a tree the spade cannot cut, one for a breakable that answers so (none at all while it
// is in mode 10), and no counter at all for classes 9 and 29. The juice's display word +0x28 is its scene's handle.
// Without the handle's stats the original reads guest address 844 and drops a use count at address 8; natively the
// level reads 0 and no count is dropped.
void meShowAvatarHitCounter(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  const cursor::cursorTool_s* tool = cursor->tool;
  pinatajuice::pinatajuiceDisplay_s& display = pinatajuice::JuiceOf(avatar)->display;
  if (tool == nullptr || tool->type != kSpadeTool || static_cast<uint32_t>(display.unknown_28) != kNoHandle) {
    return;
  }
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  HitCounterInit init;
  init.count.display.owner = cursor;
  init.count.display.avatar = avatar;
  init.count.display.followAvatar = 0;
  init.count.display.onlyInScene = 0;
  int32_t level = entity::SpadeOf(tool->avatar.get())->parts.handle.level;
  init.level = level;
  if (level == 0) {
    player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player == nullptr) {
      return;
    }
    uint32_t handle = 1;
    if (player->toolConfiscated[kSpadeTool].downGraded == 0) {
      handle = pinatascript::pinatascriptPlayerStatInstGetStat(player->profile->stats, kStatSpadeLevel);
    }
    stats::statsManagerUnit_s* unit = stats::meLoadStats(static_cast<int32_t>(handle) + kTagSpadeHandles);
    init.level = unit != nullptr ? static_cast<int32_t>(stats::statsCommonGetToolLevel(unit->common)) : 0;
    if (unit != nullptr) {
      unit->refCount -= 1;
    }
    level = init.level;
  }
  init.count.count = table::tableBreakCountGetBreakAttempts(&root->scene->game->tables.breakCount, avatar->_pinata.tag, level);
  switch (avatar->_pinata.tagClass) {
    case kClassTree:
      if (cursor::cursorToolSpadeCanCutTrees(cursor) == 0) {
        init.count.count = 0;
      }
      break;
    case kClassNoHitCounterA:
    case kClassNoHitCounterB:
      return;
    case kClassHouseBlock: {
      WordMsg msg = {};
      obj::objMsgInit(&msg.head, kMsgQueryBreak);
      avatar->objectInstance.func->message(&avatar->objectInstance, &msg.head);
      if (msg.value != 0) {
        init.count.count = 1;
      }
      if (entity::HouseBlockOf(avatar)->mode == entity::kHouseBlockModeGone) {
        return;
      }
      break;
    }
    default:
      break;
  }
  display.unknown_28 = static_cast<int32_t>(OpenAvatarScene(root, kSceneHitCounter, &init, cursor));
}
DETIP_NATIVE(sub_825ADC60, meShowAvatarHitCounter);

// uiGameAvatarShowDisplay(cursor, avatar): the avatar's name, meter and hit counter shown, and its list display (scene
// 4) when wanted; nothing for tag 173 or while the happy meter's events are held (stage 1 reads that word as
// MeUiSystemInst +20784). The juice's display word +0x24 is the list display's handle.
void uiGameAvatarShowDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tag == kTagNoDisplay || entity::entityBodyPinataGetHappyMeterEventsHeld() != 0) {
    return;
  }
  meShowAvatarName(cursor, avatar);
  meShowAvatarMeter(cursor, avatar);
  meShowAvatarHitCounter(cursor, avatar);
  pinatajuice::pinatajuiceDisplay_s& display = pinatajuice::JuiceOf(avatar)->display;
  if (static_cast<uint32_t>(display.unknown_24) != kNoHandle || display.showList == 0) {
    return;
  }
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  uiAvatarCountInit_s init;
  init.display.owner = cursor;
  init.display.avatar = avatar;
  init.display.followAvatar = 0;
  init.display.onlyInScene = 0;
  init.count = static_cast<uint32_t>(display.maxListItems);
  display.unknown_24 = static_cast<int32_t>(OpenAvatarScene(root, kSceneListDisplay, &init, cursor));
}
DETIP_NATIVE(sub_825ADA88, uiGameAvatarShowDisplay);

// uiGameAvatarCloseDisplay(cursor, avatar, flags): the avatar's meter, name, hit counter and list display closed;
// nothing while the happy meter's events are held.
void uiGameAvatarCloseDisplay(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t flags) {
  if (entity::entityBodyPinataGetHappyMeterEventsHeld() != 0) {
    return;
  }
  uiXuiSystem_s* root = XuiSystem();
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (root != nullptr && juice != nullptr) {
    CloseAvatarScene(root, reinterpret_cast<uint32_t&>(juice->display.unknown_10), flags);
  }
  meCloseAvatarName(cursor, avatar, flags);
  root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  CloseAvatarScene(root, reinterpret_cast<uint32_t&>(pinatajuice::JuiceOf(avatar)->display.unknown_28), flags);
  root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  CloseAvatarScene(root, reinterpret_cast<uint32_t&>(pinatajuice::JuiceOf(avatar)->display.unknown_24), flags);
}
DETIP_NATIVE(sub_825ADF50, uiGameAvatarCloseDisplay);

// uiGameAvatarRefreshDisplay(avatar): the displays of an avatar one of its scene's two cursors targets closed and
// opened again for that cursor (the main cursor first).
void uiGameAvatarRefreshDisplay(avatar::avatarInst_s* avatar) {
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return;
  }
  const cursor::cursorMain_s* cursors = reinterpret_cast<const cursor::cursorMain_s*>(&scene->game->cursorTargets);
  const auto targeted = [](const cursor::cursorInst_s* cursor) -> const avatar::avatarInst_s* {
    if (cursor == nullptr) {
      return nullptr;
    }
    const cursor::cursorTarget_s* target = cursor->target;
    return target != nullptr ? target->info.avatar.get() : nullptr;
  };
  cursor::cursorInst_s* cursor = nullptr;
  if (targeted(cursors->main) == avatar) {
    cursor = cursors->main;
  } else if (targeted(cursors->couch) == avatar) {
    cursor = cursors->couch;
  } else {
    return;
  }
  uiGameAvatarCloseDisplay(cursor, avatar, 1);
  uiGameAvatarShowDisplay(cursor, avatar);
}
DETIP_NATIVE(sub_825AE088, uiGameAvatarRefreshDisplay);

// uiGameAvatarShowInfo(cursor, avatar): the avatar's information scene (30) opened for an animal (1), a helper (2) or
// classes 5, 6, 16 and 36 (3), for the cursor's user; a couch cursor's warns on the subject line first.
void uiGameAvatarShowInfo(cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar) {
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  int32_t mode = 0;
  switch (avatar->_pinata.tagClass) {
    case 0:
      mode = 1;
      break;
    case 2:
      mode = 2;
      break;
    case 5:
    case 6:
    case 16:
    case 36:
      mode = 3;
      break;
    default:
      return;
  }
  uiAvatarInfoInit_s init;
  init.avatar = avatar;
  init.kind = mode;
  if (cursor->couch != 0) {
    uiGameAddSubjectLineWarning();
  }
  const uint32_t user = cursor::cursorInstGetUserIndex(cursor);
  uiXuiSystemOpenScene(root, kSceneInfo, &init, user, cursor, 0, kNoHandle, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_825AE1E8, uiGameAvatarShowInfo);

// uiGameAvatarNewResident(avatar, mode): the avatar becomes a resident here, and the other boxes of a game in progress
// are told (message 399 with its game id, whether it was counted and the mode). The original packs the mode from its
// argument's home slot; natively from a local.
void uiGameAvatarNewResident(avatar::avatarInst_s* avatar, uint32_t mode) {
  const uint32_t modeWord = mode;
  const uint32_t resident = meUiGameAvatarNewResidentLocal(avatar, mode, 0);
  if (SessionBlocksMessages()) {
    return;
  }
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  const uint32_t idBits = net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  const uint32_t bits = net::netPackPinataCompressBoolTo(buffer, resident, idBits) + idBits;
  net::netPackInstCompressTo(&g_avatarUi.modePack, buffer, &modeWord, 0, bits);
  live::SendToSessionMembers(kMsgNewResident, buffer, g_avatarUi.modePack.sizeInBits + bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825AE360, uiGameAvatarNewResident);

// uiGameAvatarNewResidentRemote(msg, offset): message 399 from another box: its avatar becomes a resident here. S_OK,
// or 0x00140A05 when the avatar is not known.
uint32_t uiGameAvatarNewResidentRemote(live::liveMsg_s* msg, uint32_t offset) {
  uint32_t resident = 0;
  uint32_t mode = 0;
  obj::gameIdComplete_s gameId = {};
  uint8_t* buffer = live::UnpackLiveMsg(msg, offset);
  const uint32_t idBits = net::netPackCommonAvatarFrom(buffer, &gameId, 0, 1);
  const uint32_t bits = net::netPackPinataCompressBoolFrom(buffer, &resident, idBits) + idBits;
  net::netPackInstCompressFrom(&g_avatarUi.modePack, buffer, &mode, 0, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  avatar::avatarInst_s* avatar = game::gameIdFindOwner(&gameId, 1, 1);
  if (avatar == nullptr) {
    return kEUnknownAvatar;
  }
  meUiGameAvatarNewResidentLocal(avatar, mode, resident);
  return 0;
}
DETIP_NATIVE(sub_825AE518, uiGameAvatarNewResidentRemote);

// uiGameAvatarNewVisit(avatar): the avatar's visit taken in, and the other boxes of a game in progress told (message
// 401 with its game id and tag) when it visits the active scene.
void uiGameAvatarNewVisit(avatar::avatarInst_s* avatar) {
  meUiGameAvatarNewVisitLocal(avatar);
  if (SessionBlocksMessages()) {
    return;
  }
  if (avatar->scene.get() != garden::gardenMainGetGardenScene()) {
    return;
  }
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  const int32_t tag = avatar->_pinata.tag;
  const uint32_t idBits = net::netPackCommonAvatarTo(buffer, &avatar->objectInstance._id.complete, 0, 1);
  const uint32_t bits = net::netPackPinataCompressSupportPinataTagTo(buffer, tag, idBits) + idBits;
  live::liveSessionSendMessage(0, 2, 0xFFFFFFFFu, 1, kMsgNewVisit, kChannelPinata, 0, buffer, bits);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825AE618, uiGameAvatarNewVisit);

// uiGameAvatarNewVisitRemote(msg, offset): message 401 from another box: the visit of its avatar taken in here when the
// avatar is in a scene. S_OK, or 0x00140A05 when it is not.
uint32_t uiGameAvatarNewVisitRemote(live::liveMsg_s* msg, uint32_t offset) {
  obj::gameIdComplete_s gameId = {};
  uint8_t* buffer = live::UnpackLiveMsg(msg, offset);
  net::netPackCommonAvatarFrom(buffer, &gameId, 0, 1);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  avatar::avatarInst_s* avatar = game::gameIdFindOwner(&gameId, 1, 1);
  if (avatar == nullptr || avatar->scene == nullptr) {
    return kEUnknownAvatar;
  }
  meUiGameAvatarNewVisitLocal(avatar);
  return 0;
}
DETIP_NATIVE(sub_825AE740, uiGameAvatarNewVisitRemote);

// uiGameAvatarNewVisitTest(avatar): an animal's first visit outside a sub garden: the award in the current player's
// list whose requirement is the visit (31, the animal's auto stat) is tested. Stage 1 passes the list's head as a third
// word to the auto stat, which it does not read.
void uiGameAvatarNewVisitTest(avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tagClass != kClassAnimal || support::supportSceneIsThisASubGardenScene(avatar->scene) != 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  award::awardManager_s* awMan = player->awMan;
  if (awMan == nullptr) {
    return;
  }
  ds::dsLinkedListNode_s* head = awMan->awardListSentinel.nextPtr;
  const int32_t id = static_cast<int32_t>(pinatascript::pinatascriptPlayerStatInstGetAutoStat(kStatVisits, avatar->_pinata.tag));
  for (ds::dsLinkedListNode_s* node = head; node != nullptr; node = node->nextPtr) {
    auto* award = reinterpret_cast<award::awardInst_s*>(node);
    const auto* event = reinterpret_cast<const uint32_t*>(award->req.get());
    if (static_cast<int32_t>(event[0]) == static_cast<int32_t>(kEventVisit) && static_cast<int32_t>(event[1]) == id) {
      award::meTestAward(awMan, player, award);
      return;
    }
  }
}
DETIP_NATIVE(sub_825AE810, uiGameAvatarNewVisitTest);

// uiGameAvatarRenameNewResident(avatar): a new resident not named yet gets its default name (on the host). Returns 1,
// 0 when it has a name.
uint32_t uiGameAvatarRenameNewResident(avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice->userDefinedName != nullptr) {
    return 0;
  }
  const char16_t* name = uiGameAvatarGetDefaultNameForAvatar(avatar, 0);
  if (live::liveSessionInstIsClient(0) == 0) {
    pinatajuice::pinatajuiceSetUserDefinedName(juice, name);
    pinatajuice::pinatajuiceNetSyncSendRenamed(avatar, name);
  }
  return 1;
}
DETIP_NATIVE(sub_825AE8F8, uiGameAvatarRenameNewResident);

// uiGameAvatarRenameStart(avatar): the keyboard opened to rename the avatar: an animal's or a helper's title and
// description from the avatar loc text (each printed with itself as the format, as the original does), the current
// name (or the species' name) as the start text, into the rename buffer. Returns 1.
int32_t uiGameAvatarRenameStart(avatar::avatarInst_s* avatar) {
  uint8_t aid[asset::kAidSize];
  char16_t description[kKeyboardTextChars];
  char16_t title[kKeyboardTextChars];
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  game::gameAssetRefGetAid(kLoctextRef, aid);
  const uint32_t kind = avatar->_pinata.tagClass;
  if (kind == kClassAnimal || kind == kClassHelper) {
    const char* titleKey = kind == kClassAnimal ? kKeyAnimalRename : kKeyHelperRename;
    const char* descriptionKey = kind == kClassAnimal ? kKeyAnimalDescription : kKeyHelperDescription;
    gl::glStringUnicodePrintf(title, kKeyboardTextChars, uiLocTextGetTextById(aid, kKeyRename, titleKey));
    gl::glStringUnicodePrintf(description, kKeyboardTextChars, uiLocTextGetTextById(aid, kKeyRename, descriptionKey));
  } else {
    title[0] = 0;
    description[0] = 0;
  }
  const char16_t* name = juice->userDefinedName;
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
  }
  app::appMainGuideRunKeyboard(0xFFFFFFFFu, 0, name, title, description, g_avatarUi.rename, kRenameChars, nullptr, nullptr, 1);
  return 1;
}
DETIP_NATIVE(sub_825AE978, uiGameAvatarRenameStart);

// uiGameAvatarRenameTick(avatar): once the keyboard is down the new name (the rename buffer) given to the avatar: on
// the host directly, on a client as a proposal when the player has permissions; stat 9315 set. Returns 1, 0 while the
// keyboard is up. Stage 1 passes the stat's set flag (1) too, which the native stat setter takes no more.
int32_t uiGameAvatarRenameTick(avatar::avatarInst_s* avatar) {
  if ((app::appMainGuideGetActiveBlades() & app::kBladeKeyboard) != 0) {
    return 0;
  }
  if (live::liveSessionInstIsClient(0) == 0) {
    pinatajuice::pinatajuiceRenameAvatar(avatar, g_avatarUi.rename);
    pinatajuice::pinatajuiceNetSyncSendRenamed(avatar, g_avatarUi.rename);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRenamed);
    return 1;
  }
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr && player->permissions != 0) {
    pinatajuice::pinatajuiceNetSyncSendRenameProposal(avatar, g_avatarUi.rename);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRenamed);
  }
  return 1;
}
DETIP_NATIVE(sub_825AEAA0, uiGameAvatarRenameTick);

// uiGameAvatarGetDefaultNameForAvatar(avatar, plain): the avatar's default name: its species' name, numbered with the
// count of that species the current player has had plus one ("%s %u"), or with plain the name alone. Returns the
// shared text buffer it is printed to. Without stats the original drops a use count at guest address 8; natively no
// count is dropped.
const char16_t* uiGameAvatarGetDefaultNameForAvatar(avatar::avatarInst_s* avatar, uint32_t plain) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(avatar->_pinata.tag);
  const char16_t* species = pinataobj::pinataobjGetLocNameOfStats(unit != nullptr ? unit->common.get() : nullptr);
  if (unit != nullptr) {
    unit->refCount -= 1;
  }
  const uint32_t count = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatSpeciesCount, avatar->_pinata.tag, player::playerInstGetCurrentPlayer());
  char16_t* name = uiTextBuffer();
  if (plain == 0) {
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"%s %u", species, count + 1);
  } else {
    gl::glStringUnicodePrintf(name, kUiTextBufferSize, u"%s", species);
  }
  return name;
}
DETIP_NATIVE(sub_825AEBA8, uiGameAvatarGetDefaultNameForAvatar);

// meUiGameAvatarNewResidentLocal(avatar, mode, force): the avatar's residence taken in: named and counted (stats 3, or
// 28 for mode 8, and 4) unless it was not renamed and nothing forces it (mode 5 always counts); then for the residence
// modes the residence event raised (its first alert word telling whether it is the player's first, stat 9042) with
// tag 136's extra event, mode 4 the host's label, and the journal entry of its tag unlocked. Returns whether it was
// counted.
uint32_t meUiGameAvatarNewResidentLocal(avatar::avatarInst_s* avatar, uint32_t mode, uint32_t force) {
  uint32_t counted = 0;
  if (static_cast<int32_t>(mode) == 5 || uiGameAvatarRenameNewResident(avatar) != 0 || force != 0) {
    counted = 1;
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(static_cast<int32_t>(mode) == 8 ? kStatRomanceResidents : kStatResidents, avatar->_pinata.tag, 1);
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatSpeciesCount, avatar->_pinata.tag, 1);
  }
  switch (mode) {
    case 1:
      break;
    case 4:
      if (live::liveSessionInstIsClient(0) == 0) {
        support::supportPinataLabelApplyPlayersLabel(avatar);
      }
      break;
    case 2:
    case 3:
    case 5:
    case 6:
    case 7:
    case 8: {
      support::supportPinataGameEvent_s event = {};
      event.type = kEventResidence;
      event.alert[0] = 0;
      event.alert[1] = 1;
      event.alert[2] = 1;
      event.alert[3] = 1;
      event.alert[4] = 0;
      event.alert[5] = 0;
      event.alert[6] = 0;
      event.alert[7] = 0;
      event.fields[0].pointer = avatar;
      event.fields[1].word = 1;
      event.fields[2].word = 0;
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatFirstResident, player::playerInstGetCurrentPlayer()) == 0) {
        event.alert[0] = 1;
      }
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatFirstResident, 1);
      support::supportPinataMsg_Send_GameEvent(&event);
      if (avatar->_pinata.tag == kTagResidenceExtraEvent) {
        support::supportPinataGameEvent_s extra = {};
        extra.type = kEventExtra;
        extra.alert[0] = 6;
        for (uint32_t i = 3; i < support::kGameEventAlertWords; ++i) {
          extra.alert[i] = EventWord(event, 1 + i - kExtraEventShift);
        }
        for (uint32_t i = 0; i < support::kGameEventFields; ++i) {
          const uint32_t word = 1 + support::kGameEventAlertWords + i - kExtraEventShift;
          if (word == 1 + support::kGameEventAlertWords) {
            extra.fields[i].pointer = event.fields[0].pointer;
          } else {
            extra.fields[i].word = EventWord(event, word);
          }
        }
        support::supportPinataMsg_Send_GameEvent(&extra);
      }
      break;
    }
    default:
      return counted;
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(avatar->_pinata.tag);
  return counted;
}
DETIP_NATIVE(sub_825AEC90, meUiGameAvatarNewResidentLocal);

// meUiGameAvatarNewVisitLocal(avatar): an animal's visit counted (stat 2), the avatar told (message 478 with 1) and the
// first visit test made.
void meUiGameAvatarNewVisitLocal(avatar::avatarInst_s* avatar) {
  if (avatar->_pinata.tagClass == kClassAnimal) {
    support::supportPinataMsg_Send_IncDecAutoPlayerStat(kStatVisits, avatar->_pinata.tag, 1);
  }
  WordMsg msg = {};
  obj::objMsgInit(&msg.head, kMsgVisited);
  msg.value = 1;
  avatar->objectInstance.func->message(&avatar->objectInstance, &msg.head);
  uiGameAvatarNewVisitTest(avatar);
}
DETIP_NATIVE(sub_825AEE40, meUiGameAvatarNewVisitLocal);

// meCloseAvatarName(cursor, avatar, flags): the avatar's name display closed and forgotten. The handle is passed from
// the original's frame.
void meCloseAvatarName([[maybe_unused]] cursor::cursorInst_s* cursor, avatar::avatarInst_s* avatar, uint32_t flags) {
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  uiXuiSystem_s* root = XuiSystem();
  if (root == nullptr) {
    return;
  }
  CloseAvatarScene(root, reinterpret_cast<uint32_t&>(juice->display.nameIndex), flags);
}
DETIP_NATIVE(sub_825AE178, meCloseAvatarName);

// uiGameCanDoTakeForScene0 (name proposed): a hold of counter +0x00 taken for the scene.
void uiGameCanDoTakeForScene0(app::appScene_s* scene) {
  cando::TakeCanDoForScene(scene, 0);
}
DETIP_NATIVE(sub_825AEEB8, uiGameCanDoTakeForScene0);

// uiGameCanDoReleaseForScene0 (name proposed): a hold of counter +0x00 released for the scene.
void uiGameCanDoReleaseForScene0(app::appScene_s* scene) {
  cando::ReleaseCanDoForScene(scene, 0);
}
DETIP_NATIVE(sub_825AEF18, uiGameCanDoReleaseForScene0);

// uiGameCanDoRelease14 (name proposed): a hold of counter +0x14 released.
void uiGameCanDoRelease14() {
  cando::ReleaseCanDo(20);
}
DETIP_NATIVE(sub_825AEF88, uiGameCanDoRelease14);

// The avatar ui workspace and the cheer a rename gives. Native only.
uiGameAvatarUi_s* uiGameAvatarGetUi() {
  return &g_avatarUi;
}

float uiGetRenameCheer() {
  return g_avatarUi.params.renameCheer;
}

}  // namespace detip::native::ui
