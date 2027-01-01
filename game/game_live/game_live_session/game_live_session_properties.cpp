// game_live_session_properties, native: the game's Live session properties and contexts (stage 1
// game/game_live/game_live_session/game_live_session_properties.cpp): the game type and mode, the join code, the NAT
// type, the garden's value and level, the open slots, refreshed once a minute while a session is up, their system link
// packing, the session properties' modes (joining an invite, ending, finishing), the join requests and replies a box
// joining a session swaps with the host, and the steps of a joining box's record (the "join") until its garden is in.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/budget/budget.h"
#include "game/cursor/cursor_couchsocial.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/ds/ds_bitarray.h"
#include "game/ds/ds_list2.h"
#include "game/game_event/game_event_send.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_pending.h"
#include "game/game_live/game_live_support.h"
#include "game/garden/garden.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/garden/garden_types.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/obj/obj_id.h"
#include "game/player/player.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_competition.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::game {

namespace {

constexpr uint32_t kContextGameType = 0x800A;
constexpr uint32_t kContextGameMode = 0x800B;
constexpr uint32_t kContextJoinCode = 0;
constexpr uint32_t kContextValueBand = 2;
constexpr uint32_t kContextLevelBand = 3;
constexpr uint32_t kPropertyGameId = 0x10000006;
constexpr uint32_t kPropertyNat = 0x10000011;
// The host's player level (a 64 bit value) and its garden value, as gameLiveSessionPropertiesSetDynamic... sets them and
// the Live unpack reads them back (to the session info's level at +0x38 and garden value at +0x40, as the system link
// pack and unpack place the same two words).
constexpr uint32_t kPropertyLevel = 0x20000002;
constexpr uint32_t kPropertyGardenValue = 0x10000003;
constexpr uint32_t kPropertyOpenSlots = 0x10000010;
constexpr uint32_t kGameId = 0xB1FE;
constexpr uint32_t kPrivilegeMultiplayer = 254;
constexpr uint32_t kVisitingValue = 9999;
constexpr uint32_t kVisitingValueBand = 9;
constexpr uint32_t kJoinNotAllowed = 0x700;
constexpr uint32_t kJoinFriendsOnly = 0x800;

constexpr uint32_t kMsgSessionEnding = 135;  // objMsg: the session ending, with its key; +12 cleared by a scene that objects
constexpr uint32_t kMsgSessionEnd = 137;     // objMsg: the session is ending, with its key
constexpr uint32_t kMsgSessionLeft = 138;    // objMsg: the session was left, with its key and reason
constexpr uint32_t kMsgOtherUser = 139;      // objMsg: an invite for another user than the ui's
constexpr uint32_t kMsgPropertiesFinished = 670;
constexpr uint32_t kReasonLeft = 0x8014061Cu;

constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0
constexpr float kRefreshInterval = 60.0f;                       // 0x821611C0
constexpr float kServicesTimeout = 30.0f;                       // 0x820E74F4
constexpr float kLeaveTime = 15.0f;                             // 0x82109684
constexpr float kRetryTime = 0.5f;                              // 0x820CC70C
constexpr float kSecondsPerDay = 86400.0f;                      // 0x821611B0

constexpr uint32_t kChannel = 4;  // the properties' messages go with properties 4 (an ack required)
constexpr uint32_t kMsgFirstProperties = 58;

// A join's states (avatarNetSyncScene_s's state word): 0 starts, 1 requested, 2 accepted and waiting for the player, 3
// and 4 for its flags, 5 the terrain, 6 the garden scene, 7 to 9 the join's flags, 10 the garden received, 11 the
// avatars, 12 waiting for services (or the host to change), 13 the services received, 14 the service avatars, 15 ended.
constexpr uint32_t kJoinStart = 0;
constexpr uint32_t kJoinRequested = 1;
constexpr uint32_t kJoinAccepted = 2;
constexpr uint32_t kJoinPlayerFlag2 = 3;
constexpr uint32_t kJoinPlayerFlag4 = 4;
constexpr uint32_t kJoinTerrain = 5;
constexpr uint32_t kJoinGardenScene = 6;
constexpr uint32_t kJoinFlag80 = 7;
constexpr uint32_t kJoinFlag100 = 8;
constexpr uint32_t kJoinFlagGarden = 9;
constexpr uint32_t kJoinGardenReceived = 10;
constexpr uint32_t kJoinAvatars = 11;
constexpr uint32_t kJoinHostChange = 12;
constexpr uint32_t kJoinServicesReceived = 13;
constexpr uint32_t kJoinServiceAvatars = 14;
constexpr uint32_t kJoinEnded = 15;

// A join's flags.
constexpr uint32_t kJoinFlagEnds = 0x4000;
constexpr uint32_t kJoinFlagServices = 0x800;
constexpr uint32_t kJoinFlagGardenIn = 0x200;
constexpr uint32_t kJoinFlag100Bit = 0x100;
constexpr uint32_t kJoinFlag80Bit = 0x80;
constexpr uint32_t kFriendsListFlags = 16;  // kFriendsListOnlyKeepAcceptedFriends
constexpr uint32_t kFriendsListDone = 2;

// The message a join's state asks the host for (the guest's half words at 0x820E6608; 51 sends nothing).
constexpr uint16_t kJoinStateMessages[] = {51, 84, 86, 92, 94, 51, 98, 100, 102, 104, 106, 51, 108, 110, 51, 112};
constexpr uint32_t kNoMessage = 51;
constexpr uint32_t kMsgWithHeader = 90;

// The terrain blocks a join receives: 129 of them, counted with the pinata pack at +0x1F0.
constexpr uint32_t kTerrainBlocksTotal = 129;
constexpr uint32_t kPinataPackTerrainBlocks = 0x1F0;
constexpr uint32_t kMaxRequested = 10;
constexpr uint32_t kMsgRequestTerrain = 96;

constexpr int32_t kSurfaceKind = 23;
constexpr int32_t kAppSceneMain = 1;
constexpr int32_t kAppSceneShop = 5;

// The join record's words the stage 1 record type leaves unnamed (avatar_netsync_support.h): its state, flags,
// terrain cursor and the request header words of message 90 (+56 to +104).
uint32_t& JoinState(gameLiveJoin_s* join) {
  return join->unknown_04;
}

uint32_t& JoinFlags(gameLiveJoin_s* join) {
  return join->unknown_14;
}

uint32_t& JoinCursor(gameLiveJoin_s* join) {
  return join->unknown_1C;
}

uint32_t JoinWord(const gameLiveJoin_s* join, uint32_t offset) {
  uint32_t value = 0;
  std::memcpy(&value, join->unknown_38 + (offset - 0x38), sizeof(value));
  return value;
}

live::liveFriendsList_s* JoinFriends(gameLiveJoin_s* join) {
  return static_cast<live::liveFriendsList_s*>(static_cast<void*>(join->friendsList));
}

// The join's friends list made by the host for the ui's user.
void MakeJoinFriends(gameLiveJoin_s* join) {
  live::liveFriendsList_s* list = nullptr;
  live::liveFriendsListInit(&list, ui::uiSystemGetInst()->user, kFriendsListFlags);
  join->friendsList = list;
}

// The scene's diggable surface (the scene's surface avatar, of kind 23), null when there is none.
diggablesurface::diggablesurfaceInst_s* SceneDiggableSurface(const garden::gardenMain_s* garden) {
  if (garden == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(garden->scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != kSurfaceKind) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The join's state moved to `state` with its timers restarted (0 and 30 seconds); a join in state 11 or 14 empties its
// list first.
void SetJoinState(gameLiveJoin_s* join, uint32_t state) {
  const uint32_t current = JoinState(join);
  if (current == kJoinAvatars || current == kJoinServiceAvatars) {
    join->ids.listSize = 0;
    join->ids.top = join->ids.base;
  }
  JoinState(join) = state;
  join->timer = 0.0f;
  join->wait = kServicesTimeout;
}

bool HasPropertyPlayer() {
  return player::playerInstGetCurrentPlayer() != nullptr;
}

// Whether the described player is the visiting one of a just for fun game.
bool ShowsVisitor(const player::playerInst_s* player) {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  return players->justForFunFlag != 0 && players->tutorialPlayer == player;
}

// The app scene with the id, null for none.
app::appSceneUnit_s* AppSceneOfId(int32_t id) {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == id) {
      return &unit;
    }
  }
  return nullptr;
}

app::appScene_s* MainScene() {
  app::appSceneUnit_s* unit = AppSceneOfId(kAppSceneMain);
  return unit != nullptr ? static_cast<app::appScene_s*>(unit->scene) : nullptr;
}

// Every scene's objects told, from the top of the app scene stack down.
void SendToScenes(obj::objMsg_s* msg) {
  app::appSceneWorkspace_s* scenes = app::appSceneGetWorkspace();
  for (int32_t i = app::kAppSceneUnitCount - 1; i >= 0; --i) {
    app::appScene_s* scene = scenes->scenes[i].scene;
    if (scene != nullptr) {
      scene::sceneObjMsgSendToAllInScene(scene, msg);
    }
  }
}

// The message sent to a member of the instance's session when it runs and the member is in use (the send retail
// inlines).
void SendToMember(live::liveSessionInst_s* inst, uint32_t member, uint32_t msgId, const void* data, const uint8_t* extra, uint32_t extraBits) {
  if (inst == nullptr || !live::IsConnected(inst) || static_cast<int8_t>(member) == -1) {
    return;
  }
  if (!live::MemberInUse(live::GroupMember(&inst->group, member))) {
    return;
  }
  const live::liveNetworkAddress_s* address = live::liveSessionGroupGetAddress(&inst->group, member);
  if (address != nullptr) {
    live::liveMsgsOutboxSendEx(nullptr, live::kSessionKeyCurrent, live::kChannelVoiceAndData, msgId, kChannel, data, extra, extraBits, address, 0, 1, 0, 0);
  }
}

// A gamertag of a message (16 big endian characters) read, and one written.
void GetName(const uint8_t* bytes, char16_t* name) {
  for (uint32_t i = 0; i < kGameLiveTagLength; ++i) {
    name[i] = static_cast<char16_t>((bytes[i * 2] << 8) | bytes[i * 2 + 1]);
  }
}

void PutName(uint8_t* bytes, const char16_t* name) {
  char16_t tag[kGameLiveTagLength] = {};
  for (uint32_t i = 0; i < kGameLiveTagLength - 1 && name[i] != 0; ++i) {
    tag[i] = name[i];
  }
  for (uint32_t i = 0; i < kGameLiveTagLength; ++i) {
    bytes[i * 2] = static_cast<uint8_t>(tag[i] >> 8);
    bytes[i * 2 + 1] = static_cast<uint8_t>(tag[i]);
  }
}

}  // namespace

// gameLiveSessionPropertiesReceiveServices(join, msg, msgOffset) (name proposed): for a join waiting for services
// (state 12), the services message unpacked and each pinata service but 8 given the slot key the host has for it; then
// the join is marked as having its services and moves on to state 13 with its timers restarted.
void gameLiveSessionPropertiesReceiveServices(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  constexpr uint32_t kServiceNotSent = 8;
  if (JoinState(join) != kJoinHostChange) {
    return;
  }
  uint8_t services[support::kServiceCount] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, services, nullptr, nullptr, msgOffset);
  for (uint32_t service = 0; service < support::kServiceCount; ++service) {
    if (service != kServiceNotSent) {
      support::supportPinataService_meSetSlotKey(service, services[service]);
    }
  }
  JoinFlags(join) = JoinFlags(join) | kJoinFlagServices;
  if (JoinState(join) >= kJoinServicesReceived) {
    return;
  }
  SetJoinState(join, kJoinServicesReceived);
}
DETIP_NATIVE(sub_824D3008, gameLiveSessionPropertiesReceiveServices);

// gameLiveSessionPropertiesReceiveTerrain(join, msg, msgOffset) (name proposed): a message of terrain blocks for a
// joining box: each block unpacked into the garden's diggable surface and marked received; when the unpack reports the
// terrain done while fewer than 129 blocks are marked, the missing ones are asked for. Retail quirk: the garden is not
// tested for none; natively the blocks are not unpacked without a surface.
void gameLiveSessionPropertiesReceiveTerrain(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  diggablesurface::diggablesurfaceInst_s* surface = SceneDiggableSurface(garden::gardenMainGetGarden());
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  uint8_t fixed[4] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, fixed, buffer, nullptr, msgOffset);
  uint32_t done = 0;
  uint32_t count = 0;
  net::netPackInst_s* pack = net::netPackPinataGetPack(kPinataPackTerrainBlocks);
  net::netPackInstCompressFrom(pack, buffer, &count, 0, 0);
  uint32_t bitOffset = net::netPackInstGetSizeInBits(pack);
  ds::dsBitArray_s* blocks = join->bits;
  for (; count != 0 && surface != nullptr; --count) {
    const uint32_t block = diggablesurface::diggablesurfaceNetUnpack(surface, buffer, &bitOffset, 1, &done, blocks);
    uint8_t* bits = static_cast<uint8_t*>(blocks->base) + (block >> 3);
    *bits = static_cast<uint8_t>((1u << (block & 7)) | *bits);
  }
  if (done != 0 && ds::dsBitArrayCountBits(blocks) < kTerrainBlocksTotal) {
    gameLiveSessionPropertiesRequestTerrainBlocks(join);
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D28F0, gameLiveSessionPropertiesReceiveTerrain);

// gameLiveSessionPropertiesRequestTerrainBlocks(join) (name proposed): up to ten terrain blocks the join still lacks,
// looked for from its cursor (wrapping at 129) over at most one pass, asked of the host the join belongs to (its
// member key) in message 96, when session 0 runs and that member is in use. The list of blocks is padded with -1.
void gameLiveSessionPropertiesRequestTerrainBlocks(gameLiveJoin_s* join) {
  // The words as the message packs them: in the program's own order (the host unpacks them into 32 bit words).
  uint32_t requested[kMaxRequested];
  for (uint32_t i = 0; i < kMaxRequested; ++i) {
    requested[i] = 0xFFFFFFFFu;
  }
  uint32_t count = 0;
  uint32_t looked = 0;
  const ds::dsBitArray_s* blocks = join->bits;
  do {
    if (looked >= kTerrainBlocksTotal) {
      break;
    }
    const uint32_t block = JoinCursor(join);
    const uint8_t* bits = static_cast<const uint8_t*>(blocks->base);
    if ((bits[block >> 3] & (1u << (block & 7))) == 0) {
      requested[count] = block;
      ++count;
    }
    JoinCursor(join) = block + 1 < kTerrainBlocksTotal ? block + 1 : 0;
    ++looked;
  } while (count < kMaxRequested);
  SendToMember(live::liveSessionGetWorkspace()->instances[0], join->memberKey, kMsgRequestTerrain, requested, nullptr, 0);
}
DETIP_NATIVE(sub_824D3638, gameLiveSessionPropertiesRequestTerrainBlocks);

// gameLiveSessionPropertiesFinish() (name proposed): the property state's run ends. By its session key: for key 0 the
// scene controllers are told (message 670 with 8 and the owner) and the loading border opens; for key 1, unless the
// shop scene is up, the competition scene opens for the owner and the competition start goes out. Then the state is
// reset: its QoS released when its mode was 2, stopped, its host argument flag set, its timers 15 and 1 seconds, and its
// ui scene closed.
void gameLiveSessionPropertiesFinish() {
  constexpr uint32_t kCompetitionScene = 108;
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  const uint32_t owner = state->owner;
  support::supportPinataCompetitionGetWorkspace()->invite = 0;
  const uint32_t key = state->sessionKey;
  if (key == 0) {
    gameLiveWordsMsg_s msg{};
    obj::objMsgInit(&msg.header, kMsgPropertiesFinished);
    msg.second = owner;
    msg.first = 8;
    app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
    ui::uiGameOpenLoadingBorder();
  } else if (key == 1) {
    if (AppSceneOfId(kAppSceneShop) == nullptr) {
      ui::uiXuiSystemOpenScene(ui::uiSystemGetInst()->xuiSystem, kCompetitionScene, nullptr, owner, nullptr, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
      support::supportPinataMsg_Send_CompetitionStart();
    }
  }
  const int32_t mode = state->mode;
  if (mode == 0) {
    return;
  }
  if (mode == 2) {
    live::liveQosInstRelease(&state->qos);
  }
  const uint32_t scene = state->uiScene;
  state->mode = 0;
  state->hostArgument = 1;
  state->stateTimer = kLeaveTime;
  state->resendTimer = 1.0f;
  if (static_cast<int32_t>(scene) != -1) {
    ui::uiGamePlayBackScene(0, scene);
    state->uiScene = 0xFFFFFFFFu;
  }
}
DETIP_NATIVE(sub_824CFD00, gameLiveSessionPropertiesFinish);

namespace {

// The join's list refilled from a message of packed avatar ids: each of the join's box that objIdIsLocal places is
// added. The data buffer is let go afterwards.
void FillJoinAvatars(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  ds::dsList2_s* list = &join->ids;
  list->listSize = 0;
  list->top = list->base;
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  // The message's word is the sender's count of game ids (avatar_netsync.cpp SendSceneInstIds), a word in the program's
  // own order.
  uint32_t header = 0;
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &header, buffer, nullptr, msgOffset);
  uint32_t bitOffset = 0;
  for (uint32_t count = header; count != 0; --count) {
    obj::gameIdComplete_s id{};
    bitOffset += net::netPackCommonAvatarFrom(buffer, &id, bitOffset, 1);
    if (static_cast<int8_t>(id.key) != static_cast<int8_t>(join->memberKey)) {
      continue;
    }
    if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1) {
      continue;
    }
    *static_cast<obj::gameIdComplete_s*>(ds::dsList2Insert(list)) = id;
  }
  live::ReleaseDataBuffer(buffer);
}

}  // namespace

// gameLiveSessionPropertiesReceiveJoinAvatars(join, msg, msgOffset) (name proposed): for a join with its garden (state
// 10), its list refilled from the message; a join still before state 11 then moves to it with its timers restarted,
// and the inbox's white noise is handled for session 0.
void gameLiveSessionPropertiesReceiveJoinAvatars(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  if (JoinState(join) != kJoinGardenReceived) {
    return;
  }
  FillJoinAvatars(join, msg, msgOffset);
  if (JoinState(join) >= kJoinAvatars) {
    return;
  }
  SetJoinState(join, kJoinAvatars);
  live::liveMsgsInboxGetWorkspace()->handleWhiteNoise |= 1u;
}
DETIP_NATIVE(sub_824D2CA8, gameLiveSessionPropertiesReceiveJoinAvatars);

// gameLiveSessionPropertiesReceiveJoinServiceAvatars(join, msg, msgOffset) (name proposed): for a join with its
// services (state 13), its list refilled from the message; a join still before state 14 then moves to it.
void gameLiveSessionPropertiesReceiveJoinServiceAvatars(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  if (JoinState(join) != kJoinServicesReceived) {
    return;
  }
  FillJoinAvatars(join, msg, msgOffset);
  if (JoinState(join) >= kJoinServiceAvatars) {
    return;
  }
  SetJoinState(join, kJoinServiceAvatars);
}
DETIP_NATIVE(sub_824D2E60, gameLiveSessionPropertiesReceiveJoinServiceAvatars);

// gameLiveSessionPropertiesGameModeMessageHandler(user, msg, msgOffset, address, context) (name proposed): the game
// mode messages. 458 asks for it: the ui user's game mode context read and sent back, after the request's word, in 459
// to the member the request names (its byte at +4), when the current session runs and the member is in use. 459
// answers: its context (+4, the id and value) kept as the property state's game mode, and the state set to mode 8
// unless it is in it. Returns 0.
uint32_t gameLiveSessionPropertiesGameModeMessageHandler([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* msg, uint32_t msgOffset, [[maybe_unused]] const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  constexpr uint32_t kMsgAskGameMode = 458;
  constexpr uint32_t kMsgGameMode = 459;
  constexpr uint32_t kModeGameModeKnown = 8;
  uint32_t header = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), msg, &header, 0, msgOffset);
  const uint32_t id = header & 0xFFFF;
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  if (id == kMsgGameMode) {
    uint8_t answer[12] = {};
    live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, answer, nullptr, nullptr, msgOffset);
    state->gameMode.contextId = live::LoadMsgWord(answer + 4);
    state->gameMode.value = live::LoadMsgWord(answer + 8);
    if (state->mode != static_cast<int32_t>(kModeGameModeKnown)) {
      gameLiveSessionPropertiesSetMode(kModeGameModeKnown);
    }
    return 0;
  }
  if (id != kMsgAskGameMode) {
    return 0;
  }
  uint8_t request[8] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, request, nullptr, nullptr, msgOffset);
  uint32_t gameMode[2] = {kContextGameMode, 0};
  platform::online::UserGetContext(ui::uiSystemGetInst()->user, gameMode);
  uint8_t reply[12];
  std::memcpy(reply, request, 4);
  live::StoreMsgWord(reply + 4, gameMode[0]);
  live::StoreMsgWord(reply + 8, gameMode[1]);
  SendToMember(live::liveSessionGetWorkspace()->current, request[4], kMsgGameMode, reply, nullptr, 0);
  return 0;
}
DETIP_NATIVE(sub_824CFB18, gameLiveSessionPropertiesGameModeMessageHandler);

// gameLiveSessionPropertiesReceiveMember(msg, msgOffset, from) (name proposed), message 62: a member of a session
// announced. The session (by the message's key) takes the message's four slot words (+98 to +110) and has its update
// timer cleared, both session instances refresh their flags, and unless the member's slot is in use already it joins
// the session's group: its address from the sender's when the message's flags (+78) have bit 1, else the message's own
// (+42, 36 bytes), as kind 2 when its XUID (+2) is the first local user's. Retail quirk: a key with no session writes
// the slot words at guest address 136; natively nothing happens.
void gameLiveSessionPropertiesReceiveMember(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from) {
  constexpr uint32_t kMsgFlagFromSender = 0x2;
  constexpr uint32_t kKindLocalUser = 2;
  uint8_t header[118] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, nullptr, nullptr, msgOffset);
  live::liveSessionInst_s* session = live::SessionInst(header[0]);
  if (session == nullptr) {
    return;
  }
  live::liveSessionGroup_s* group = &session->group;
  session->publicFilled = live::LoadMsgWord(header + 110);
  session->updateTimer = 0.0f;
  session->publicSlots = live::LoadMsgWord(header + 106);
  session->privateFilled = live::LoadMsgWord(header + 102);
  session->privateSlots = live::LoadMsgWord(header + 98);
  for (const Ptr<live::liveSessionInst_s>& inst : live::liveSessionGetWorkspace()->instances) {
    if (inst != nullptr) {
      live::liveSessionInstRefreshFlags(inst);
    }
  }
  const int32_t member = static_cast<int8_t>(header[1]);
  const live::liveSessionUser_s* slot = live::GroupMember(group, header[1]);
  if (slot != nullptr && member > -1 && (slot->properties & live::kUserInUse) != 0) {
    return;
  }
  platform::online::XnAddr_s address{};
  if ((live::LoadMsgWord(header + 78) & kMsgFlagFromSender) != 0) {
    live::liveSessionInst_s* current = live::liveSessionGetWorkspace()->current;
    platform::online::InAddrToXnAddr(from->address.address, &address, current != nullptr ? &current->info.sessionId : nullptr);
  } else {
    std::memcpy(&address, header + 42, sizeof(address));
  }
  const uint64_t xuid = live::LoadMsg64(header + 2);
  const uint32_t kind = xuid == live::liveUserGroupGetWorkspace()->users[0].userId ? kKindLocalUser : 0u;
  char16_t name[kGameLiveTagLength];
  GetName(header + 10, name);
  live::liveSessionGroupAdd(group, header[1], kind, &xuid, name, live::LoadMsgWord(header + 82), live::LoadMsgWord(header + 114), &address, 0, live::LoadMsgWord(header + 90), live::LoadMsgWord(header + 86), from, live::LoadMsgWord(header + 94));
}
DETIP_NATIVE(sub_824D14A8, gameLiveSessionPropertiesReceiveMember);

// gameLiveSessionPropertiesMessageHandler(user, msg, msgOffset, from, context) (name proposed): a session properties
// message (58 to 63) to its handler. The result of the handlers of 58 and 59, else 0.
uint32_t gameLiveSessionPropertiesMessageHandler([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from, [[maybe_unused]] void* context) {
  uint32_t header = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), msg, &header, 0, msgOffset);
  switch ((header & 0xFFFF) - kMsgFirstProperties) {
    case 0:
      return gameLiveSessionPropertiesReceiveJoinRequest(msg, msgOffset, from);
    case 1:
      return gameLiveSessionPropertiesReceiveJoinReply(msg, msgOffset, from);
    case 2:
      gameLiveSessionPropertiesAnnounceVisit(msg, msgOffset, from);
      break;
    case 3:
      gameLiveSessionPropertiesSendMembers(msg, msgOffset, from);
      break;
    case 4:
      gameLiveSessionPropertiesReceiveMember(msg, msgOffset, from);
      break;
    case 5:
      player::meHandlePermissions(reinterpret_cast<live::liveMsg_s*>(const_cast<uint8_t*>(msg)), msgOffset);
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_824D0358, gameLiveSessionPropertiesMessageHandler);

// gameLiveSessionPropertiesReceiveJoinAccepted(msg, msgOffset) (name proposed): the join of the message's session key,
// while requested (state 1), accepted: announced to the wait, moved on to state 2, and on the host given a friends list
// of the ui's user.
void gameLiveSessionPropertiesReceiveJoinAccepted(const uint8_t* msg, uint32_t msgOffset) {
  uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, nullptr, msgOffset);
  uint8_t key = 0;
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, 0);
  gameLiveJoin_s* join = avatar::avatarNetSyncGetSceneFromParams(key);
  if (join != nullptr && JoinState(join) == kJoinRequested) {
    gameLiveMainAnnounce(join->memberKey);
    if (JoinState(join) < kJoinAccepted) {
      SetJoinState(join, kJoinAccepted);
      if (live::liveSessionInstIsHosting(0) != 0) {
        MakeJoinFriends(join);
      }
    }
  }
  live::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824D27B8, gameLiveSessionPropertiesReceiveJoinAccepted);

// gameLiveSessionPropertiesStart(owner) (name proposed; the live module's propertiesStart callback, called with the
// user who accepted an invite): when the property state may start for the owner, it is taken over (an old run stopped
// first), the game session's flag 1 cleared and it set going.
void gameLiveSessionPropertiesStart(uint32_t owner) {
  if (gameLiveSessionPropertiesCanAcceptInvite(owner) == 0) {
    return;
  }
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  int32_t mode = state->mode;
  state->owner = owner;
  state->hosted = 0;
  if (mode != 0) {
    gameLiveSessionPropertiesSetMode(0);
    mode = state->mode;
  }
  gameSessionGetWorkspace()->flags &= ~1u;
  if (mode != 1) {
    gameLiveSessionPropertiesSetMode(1);
  }
}
DETIP_NATIVE(sub_824CF1B8, gameLiveSessionPropertiesStart);

// gameLiveSessionPropertiesLeave(force) (name proposed): once the state timer has run out (or when forced) the scenes
// are told the session was left (objMsg 138), the property state stopped, and an active session of key 1 shut down.
// Returns 1, or 0 when it waited.
uint32_t gameLiveSessionPropertiesLeave(uint32_t force) {
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  if (!(state->stateTimer < kExpired) && force == 0) {
    return force;
  }
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgSessionLeft);
  msg.keyA = state->sessionKey;
  msg.extra = 0;
  msg.value = kReasonLeft;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  if (state->mode != 0) {
    gameLiveSessionPropertiesSetMode(0);
  }
  const uint32_t sessionKey = state->sessionKey;
  if (live::liveSessionInstIsActive(sessionKey) != 0 && sessionKey == 1) {
    gameLiveSessionShutdown(1);
  }
  return 1;
}
DETIP_NATIVE(sub_824D0220, gameLiveSessionPropertiesLeave);

// gameLiveSessionPropertiesSendEnd() (name proposed): the scene controllers and every scene's objects (the last unit
// first) told the session is ending (objMsg 137), and the resend timer set to a second.
void gameLiveSessionPropertiesSendEnd() {
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgSessionEnd);
  msg.keyA = state->sessionKey;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  SendToScenes(&msg.header);
  state->resendTimer = 1.0f;
}
DETIP_NATIVE(sub_824D02E0, gameLiveSessionPropertiesSendEnd);

// gameLiveSessionPropertiesAnnounceVisit(msg, msgOffset, address) (name proposed): with two session users at the
// address, the game's character announces the second visiting the first (line 91 of table 383, with both gamertags),
// and the first's player is marked as visited.
void gameLiveSessionPropertiesAnnounceVisit([[maybe_unused]] const uint8_t* msg, [[maybe_unused]] uint32_t msgOffset, const live::liveNetworkAddress_s* address) {
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  constexpr uint32_t kTagArgLength = 17;
  live::liveSessionUser_s* host = live::liveSessionEntryFindMember(address, 0, nullptr);
  if (host == nullptr) {
    return;
  }
  live::liveSessionUser_s* visitor = live::liveSessionEntryFindMember(address, 0, host);
  if (visitor == nullptr) {
    return;
  }
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  const int8_t visitorKey = visitor->memberKeys[0];
  ui::uiLocTextArgListAddTextArg(args, visitor->name, kTagArgLength);
  ui::uiLocTextArgListAddTextArg(args, host->name, kTagArgLength);
  gameEventSendCharacterFromTableEx(383, 91, kNone, nullptr, nullptr, nullptr, nullptr, nullptr, args, 0, 0, 0, 1, kNone, static_cast<uint32_t>(static_cast<int32_t>(visitorKey)), kNone);
  ui::uiLocTextArgListRelease(args);
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(host->memberKeys[0]));
  if (player != nullptr) {
    player->syncedFlag = 1;
  }
}
DETIP_NATIVE(sub_824D1660, gameLiveSessionPropertiesAnnounceVisit);

// gameLiveSessionPropertiesRefresh() (name proposed): while a session is up and there is a player to describe, the
// dynamic properties and contexts set again once a minute.
void gameLiveSessionPropertiesRefresh() {
  if (live::liveSessionInstIsActiveOrInLobbyByKey(live::kSessionKeyCurrent) == 0 || !HasPropertyPlayer()) {
    return;
  }
  float& timer = gameLiveSessionGetNet()->refreshTimer;
  float left = timer;
  bool due = false;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    timer = left;
    if (!(left > 0.0f)) {
      timer = 0.0f;
      due = true;
    }
  }
  if (!due && !(left < kExpired)) {
    return;
  }
  gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  timer = kRefreshInterval;
}
DETIP_NATIVE(sub_824D1758, gameLiveSessionPropertiesRefresh);

// gameLiveSessionPropertiesUnpackForSystemLink(owner, buffer, info) (the search's system link parse callback): a
// system link session's data unpacked from a search reply: game type 1 and mode 0, the five values of the session pack
// (the join kind, the value band, the garden value, the level and the open slots), then the host's gamertag.
void gameLiveSessionPropertiesUnpackForSystemLink([[maybe_unused]] void* owner, const void* buffer, void* info) {
  gameLiveSessionInfo_s* found = static_cast<gameLiveSessionInfo_s*>(info);
  net::netPackInst_s* pack = &gameLiveSessionGetNet()->sessionPack;
  found->gameMode = 0;
  found->gameType = 1;
  const uint8_t* data = static_cast<const uint8_t*>(buffer);
  net::netPackInstCompressFrom(pack, data, &found->joinKind, 0, 0);
  net::netPackInstCompressFrom(pack, data, &found->valueBand, 3, 0);
  found->xuid = 0;
  net::netPackInstCompressFrom(pack, data, &found->level, 1, 0);
  net::netPackInstCompressFrom(pack, data, &found->gardenValue, 2, 0);
  net::netPackInstCompressFrom(pack, data, &found->openSlots, 4, 0);
  uint32_t bits = net::netPackInstGetSizeInBits(pack);
  net::netPackCommonStringUnicodeFrom(found->tag, kGameLiveTagLength, data, &bits);
}
DETIP_NATIVE(sub_824D1A48, gameLiveSessionPropertiesUnpackForSystemLink);

// gameLiveSessionPropertiesPackForSystemLink(buffer, bits) (the live module's packForSystemLink callback): the current
// session's data for a system link search reply, the counterpart of the unpack: the five values of the session pack
// (the game session's join kind, the value band, the garden value, the level and the session's open public slots), then
// the default user's gamertag. The player described is the tutorial's in the tutorial or a just for fun game, else the
// local one; with none the value and band are 1 and the level 0, and a visitor shows value 9999 in band 9. Retail
// quirk: without a current session (or game session) the words are read from low guest addresses; natively they are 0.
void gameLiveSessionPropertiesPackForSystemLink(uint8_t* buffer, uint32_t* bits) {
  *bits = 0;
  live::liveSessionInst_s* session = live::liveSessionGetWorkspace()->current;
  live::liveSessionInstCanBeJoined(session);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t key = session != nullptr ? live::ResolveKey(session->key) & 0xFF : live::kSessionKeyNone;
  const gameLiveSession_s* gameSession = key < kGameLiveSessions ? &gameLiveSessionGetSessions()[key] : nullptr;
  const bool showVisitor = player != nullptr && ShowsVisitor(player);
  uint32_t values[5];
  values[0] = gameSession != nullptr ? gameSession->joinKind : 0u;
  values[2] = player == nullptr ? 1u : (showVisitor ? kVisitingValue : player->level);
  values[3] = player != nullptr ? player->gardenValue : 0u;
  values[1] = player == nullptr ? 1u : (showVisitor ? kVisitingValueBand : player->category);
  values[4] = session != nullptr ? session->publicSlots : 0u;
  const live::meLiveUserGroup_s* users = live::liveUserGroupGetWorkspace();
  const char16_t* tag = users->users[static_cast<uint32_t>(users->defaultUser) & 3].tag;
  net::netPackInst_s* pack = &gameLiveSessionGetNet()->sessionPack;
  net::netPackInstCompressTo(pack, buffer, &values[0], 0, *bits);
  net::netPackInstCompressTo(pack, buffer, &values[1], 3, *bits);
  net::netPackInstCompressTo(pack, buffer, &values[2], 1, *bits);
  net::netPackInstCompressTo(pack, buffer, &values[3], 2, *bits);
  net::netPackInstCompressTo(pack, buffer, &values[4], 4, *bits);
  *bits += net::netPackInstGetSizeInBits(pack);
  net::netPackCommonStringUnicodeTo(tag, kGameLiveTagLength, buffer, bits);
}
DETIP_NATIVE(sub_824D1828, gameLiveSessionPropertiesPackForSystemLink);

// gameLiveSessionPropertiesJoinSendRequest(join) (name proposed): once the join's timer has run out and the outbox may
// send this frame, the message its state asks the host for (51 sends nothing) goes to the join's member of its session,
// with the join's box packed as the session key. Message 90 carries a header: the box, the words at +88, +104 and
// +100, then 32 bytes from +56. The timer restarts at 0.5 seconds.
void gameLiveSessionPropertiesJoinSendRequest(gameLiveJoin_s* join) {
  if (join->timer > kExpired) {
    return;
  }
  if (live::liveMsgsOutboxCanSendThisFrame() == 0) {
    return;
  }
  const uint32_t msgId = JoinState(join) < std::size(kJoinStateMessages) ? kJoinStateMessages[JoinState(join)] : kNoMessage;
  if (msgId != kNoMessage) {
    uint8_t header[45] = {};
    const uint8_t* data = nullptr;
    if (msgId == kMsgWithHeader) {
      header[0] = join->memberKey;
      live::StoreMsgWord(header + 1, JoinWord(join, 88));
      live::StoreMsgWord(header + 5, JoinWord(join, 104));
      live::StoreMsgWord(header + 9, JoinWord(join, 100));
      for (uint32_t i = 0; i < 8; ++i) {
        live::StoreMsgWord(header + 13 + i * 4, JoinWord(join, 56 + i * 4));
      }
      data = header;
    }
    uint8_t* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
    net::netPackInst_s* pack = &net::netPackCommonGetWorkspace()->sessionKey;
    uint32_t value = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(join->memberKey)));
    net::netPackInstCompressTo(pack, buffer, &value, 0, 0);
    const uint32_t bits = net::netPackInstGetSizeInBits(pack);
    live::liveSessionInst_s* session = live::SessionInst(join->sessionKey);
    if (session != nullptr && live::IsConnected(session) && static_cast<int8_t>(join->memberKey) != -1 && live::MemberInUse(live::GroupMember(&session->group, join->memberKey))) {
      const live::liveNetworkAddress_s* address = live::liveSessionGroupGetAddress(&session->group, join->memberKey);
      if (address != nullptr) {
        live::liveMsgsOutboxSendEx(nullptr, live::kSessionKeyCurrent, live::kChannelVoiceAndData, msgId, kChannel, data, buffer, bits, address, 0, 1, 0, 0);
      }
    }
    live::ReleaseDataBuffer(buffer);
  }
  join->timer = kRetryTime;
}
DETIP_NATIVE(sub_824D30E8, gameLiveSessionPropertiesJoinSendRequest);

namespace {

// The value of a search result's context, and whether it has it.
bool SearchResultContext(const platform::online::SessionSearchResult_s* result, uint32_t contextId, uint32_t* value) {
  const platform::online::UserContext_s* contexts = result->contexts;
  for (uint32_t i = 0; i < result->contextCount; ++i) {
    if (contexts[i].contextId == contextId) {
      *value = contexts[i].value;
      return true;
    }
  }
  return false;
}

}  // namespace

// gameLiveSessionPropertiesUnpackForLive(owner, result, info) (the search's Live parse callback): a Live session's data
// from a search result, as the system link unpack leaves it: the game type and game mode contexts (0 without them), the
// join code context made a join kind (2 is 0, 3 is 1, 4 is 2, else 3), the value band context, and from the properties
// the host's gamertag, its XUID, the open slots, the level's low word and the garden value. Retail quirk: a missing
// property is read through a null result, from guest address 8; natively it reads 0.
void gameLiveSessionPropertiesUnpackForLive([[maybe_unused]] void* owner, const void* result, void* info) {
  constexpr uint32_t kPropertyHostTag = 0x40008109;
  constexpr uint32_t kPropertyHostXuid = 0x20008107;
  const auto* search = static_cast<const platform::online::SessionSearchResult_s*>(result);
  gameLiveSessionInfo_s* found = static_cast<gameLiveSessionInfo_s*>(info);
  uint32_t value = 0;
  found->gameType = SearchResultContext(search, kContextGameType, &value) ? value : 0u;
  found->gameMode = SearchResultContext(search, kContextGameMode, &value) ? value : 0u;
  uint32_t joinKind = 3;
  if (SearchResultContext(search, kContextJoinCode, &value)) {
    joinKind = value == 2 ? 0u : value == 3 ? 1u : value == 4 ? 2u : 3u;
  }
  found->joinKind = joinKind;
  found->valueBand = SearchResultContext(search, kContextValueBand, &value) ? value : 0u;
  const platform::online::UserData_s* tag = live::liveSearchResultGetProperty(search, kPropertyHostTag);
  std::memset(found->tag, 0, sizeof(found->tag));
  if (tag != nullptr && tag->string.data != nullptr) {
    const char16_t* text = tag->string.data;
    for (uint32_t i = 0; i < kGameLiveTagLength - 1 && text[i] != 0; ++i) {
      found->tag[i] = text[i];
    }
  }
  const platform::online::UserData_s* xuid = live::liveSearchResultGetProperty(search, kPropertyHostXuid);
  found->xuid = xuid != nullptr ? static_cast<uint64_t>(xuid->i64Data) : 0u;
  const platform::online::UserData_s* slots = live::liveSearchResultGetProperty(search, kPropertyOpenSlots);
  found->openSlots = slots != nullptr ? static_cast<uint32_t>(slots->nData) : 0u;
  const platform::online::UserData_s* level = live::liveSearchResultGetProperty(search, kPropertyLevel);
  found->level = level != nullptr ? static_cast<uint32_t>(level->i64Data) : 0u;
  const platform::online::UserData_s* gardenValue = live::liveSearchResultGetProperty(search, kPropertyGardenValue);
  found->gardenValue = gardenValue != nullptr ? static_cast<uint32_t>(gardenValue->nData) : 0u;
}
DETIP_NATIVE(sub_824D1B10, gameLiveSessionPropertiesUnpackForLive);

// gameLiveSessionPropertiesReceiveGarden(join, msg, msgOffset) (name proposed; IDA's gardenPerimeterConstruct): the
// host's garden for a joining box. With a garden: its clock's time of day set from the message's day fraction (+0)
// times 86400 seconds and sent to the main scene's weather, the clock marked set; a width (+4) other than the garden's
// rebuilds the garden at it (the old width and half width kept, the area, half width, forest half width and perimeter
// set, the stones and white line redone, the ignored player points reset and the diggable surface's tag counts
// recounted); then the garden takes the message's turntable count (+8) and the join its garden flag; natively the
// garden's budget type is the host's (+12, docs/native_budget.md 11.4). A join before state 10 then moves to it with its
// timers restarted. Retail quirk: without a diggable surface the recount mark goes
// to guest address 0x10BAB4; natively nothing is recounted.
void gameLiveSessionPropertiesReceiveGarden(gameLiveJoin_s* join, const uint8_t* msg, uint32_t msgOffset) {
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  uint8_t header[16] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, header, nullptr, nullptr, msgOffset);
  if (garden != nullptr) {
    pinata::pinataClockState_s* clock = garden->time;
    const float fraction = live::LoadMsgFloat(header);
    clock->time = fraction * kSecondsPerDay;
    support::supportPinataMsg_Send_WeatherSetTime(MainScene(), fraction);
    const int32_t width = static_cast<int32_t>(live::LoadMsgWord(header + 4));
    clock->hasInitialNetSync = 1;
    if (width != garden->gardenWidth) {
      garden::meDeleteStones(garden, MainScene(), 1);
      const int32_t prevWidth = garden->gardenWidth;
      const int32_t prevHalfWidth = garden->gardenHalfWidth;
      garden->gardenWidth = width;
      garden->prevGardenWidth = prevWidth;
      garden->prevGardenHalfWidth = prevHalfWidth;
      const int32_t area = width * width;
      garden->gardenArea = static_cast<float>(area);
      garden->gardenHalfWidth = static_cast<int32_t>(static_cast<float>(width) * 0.5f);
      garden->forestHalfWidth = garden::meCalculateForestHalfWidth(garden);
      garden::gardenPerimeterSetParameters(garden, width);
      garden->perimeter.mode = 0;
      garden->perimeter.wantedMode = 0;
      garden::meCreateStones(garden, MainScene());
      garden::terrain_meUpdateWhiteLine(garden);
      garden::gardenMainResetIgnorePlayerPoints(garden);
      diggablesurface::diggablesurfaceInst_s* surface = SceneDiggableSurface(garden);
      if (surface != nullptr) {
        surface->tagCountCacheInvalid = 1;
        diggablesurface::meTickTagCountCache(surface);
      }
    }
    garden->paving.numTurntables = static_cast<int32_t>(live::LoadMsgWord(header + 8));
    budget::TakeHostGardenType(live::LoadMsgWord(header + 12));  // native only
    JoinFlags(join) = JoinFlags(join) | kJoinFlagGardenIn;
  }
  if (JoinState(join) >= kJoinGardenReceived) {
    return;
  }
  SetJoinState(join, kJoinGardenReceived);
}
DETIP_NATIVE(sub_824D2A50, gameLiveSessionPropertiesReceiveGarden);

namespace {

// A join request (465 bytes): +0 the session key, unaligned words +1 the player count, +5 the kind (1 private) and +9
// the level, and from +13 four player records of 113 bytes: the XUID, the member key byte at +8, the gamertag at +9,
// unaligned words +41 the user, +45 the slot, +49 the private member flag, +53 the session flag and +57 the local only
// flag, the XNADDR at +61 (36 bytes) and four member words at +97.
constexpr uint32_t kRequestCount = 1;
constexpr uint32_t kRequestJoinKind = 5;
constexpr uint32_t kRequestLevel = 9;
constexpr uint32_t kRequestPlayers = 13;
constexpr uint32_t kRequestPlayerSize = 113;
constexpr uint32_t kPlayerKey = 8;
constexpr uint32_t kPlayerTag = 9;
constexpr uint32_t kPlayerUser = 41;
constexpr uint32_t kPlayerSlot = 45;
constexpr uint32_t kPlayerPrivateMember = 49;
constexpr uint32_t kPlayerSessionFlag = 53;
constexpr uint32_t kPlayerLocalOnly = 57;
constexpr uint32_t kPlayerXnaddr = 61;
constexpr uint32_t kPlayerWords = 97;
constexpr uint32_t kKindPrivateRequest = 1;
constexpr uint32_t kPrivateMemberKind = 512;
constexpr uint32_t kStatJoined = 9295;

// The reply (message 59, 926 bytes): the answer word, the session's host key, the request, then a flag word and a 110
// byte member record for each of the four member slots.
constexpr uint32_t kReplyHost = 4;
constexpr uint32_t kReplyRequest = 5;
constexpr uint32_t kReplyMemberFlags = 470;
constexpr uint32_t kReplyMemberInfos = 486;
constexpr uint32_t kMemberInfoSize = 110;
constexpr uint32_t kReplySize = kReplyMemberInfos + live::kGroupSlots * kMemberInfoSize;
constexpr uint32_t kMsgJoinReply = 59;
constexpr uint32_t kAnswerAccepted = 0;
constexpr uint32_t kAnswerInSession = 2;
constexpr uint32_t kAnswerCannotJoin = 7;
constexpr uint32_t kReplyKindMember = 4;

// The reply's answers that make a request with a player of slot 0 leave, with the reason each gives.
constexpr uint32_t kLeaveReasons[8] = {0, 0x80140616u, 0, 0x80140618u, 0x80140619u, 0x8014061Au, 0x8014061Bu, 0x8014061Du};

constexpr uint32_t kMsgMemberJoined = 60;
constexpr uint32_t kMsgMemberJoinedProperties = 6;
constexpr uint32_t kMsgMembersAsk = 61;
constexpr uint32_t kMsgMember = 62;
constexpr uint32_t kAddKindReply = 2;
constexpr uint32_t kCursorTool = 8;
constexpr uint32_t kCursorToolSub = 60;

// The reply's member flags and records: each of the four slots in use flagged and described.
void FillReplyMembers(uint8_t* reply, live::liveSessionGroup_s* group, uint32_t key) {
  for (uint32_t slot = 0; slot < live::kGroupSlots; ++slot) {
    uint8_t* flag = reply + kReplyMemberFlags + slot * 4;
    if (live::MemberInUse(group->slots[slot].member)) {
      live::StoreMsgWord(flag, 1);
      live::liveSessionGroupFillMemberInfo(key, &group->slots[slot], reply + kReplyMemberInfos + slot * kMemberInfoSize);
    } else {
      live::StoreMsgWord(flag, 0);
    }
  }
}

// An accepted request's players added to the session's group (the rest of the four records marked with no key): each
// with its XNADDR, as a private member when flagged, private to the session for a private request, at the request's
// level; the member's muting words copied back when it is a talker, its session flag set when asked, and its gamertag
// copied back from the session of the request's key.
void AddRequestPlayers(uint8_t* request, live::liveSessionGroup_s* group) {
  for (uint32_t i = 0; i < live::kGroupSlots; ++i) {
    uint8_t* player = request + kRequestPlayers + i * kRequestPlayerSize;
    if (i >= live::LoadMsgWord(request + kRequestCount)) {
      player[kPlayerKey] = 0xFF;
      continue;
    }
    platform::online::XnAddr_s address{};
    std::memcpy(&address, player + kPlayerXnaddr, sizeof(address));
    const uint32_t kind = live::LoadMsgWord(player + kPlayerPrivateMember) != 0 ? kPrivateMemberKind : 0u;
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatJoined);
    const uint32_t isPrivate = live::LoadMsgWord(request + kRequestJoinKind) == kKindPrivateRequest ? 1u : 0u;
    const uint64_t xuid = live::LoadMsg64(player);
    char16_t name[kGameLiveTagLength];
    GetName(player + kPlayerTag, name);
    const uint32_t key = live::liveSessionGroupAdd(group, 0xFFFFFFFFu, kind, &xuid, name, live::LoadMsgWord(player + kPlayerUser), live::LoadMsgWord(player + kPlayerSlot), &address, 0, 0, isPrivate, nullptr, live::LoadMsgWord(request + kRequestLevel));
    player[kPlayerKey] = static_cast<uint8_t>(key);
    live::liveSessionUser_s* member = live::GroupMember(group, key);
    if (member == nullptr) {
      continue;
    }
    if ((member->properties & live::kUserTalker) != 0) {
      for (uint32_t w = 0; w < live::kLocalUsers; ++w) {
        live::StoreMsgWord(player + kPlayerWords + w * 4, member->remoteTalker.mutedBy[w][0]);
      }
    }
    if (live::LoadMsgWord(player + kPlayerSessionFlag) != 0 && request[0] < live::kSessionKeys) {
      member->inSession[request[0]] = 1;
    }
    // Retail quirk: without a session for the key the gamertag is read from the slots of a group at guest address 176.
    const live::liveSessionUser_s* named = live::GroupMember(live::GroupOf(live::SessionInst(request[0])), player[kPlayerKey]);
    if (named != nullptr) {
      PutName(player + kPlayerTag, named->name);
    }
  }
}

}  // namespace

// gameLiveSessionPropertiesCheckJoinRequest(request) (name proposed): whether a join request may join its session, as
// the code the host answers with: 4 a requester was kicked (its XUID on the kicked list, unless the request is private),
// 5 its level is not allowed, 6 it is not for the current session, 1 it has no players, 2 one of them is in the session
// already, 3 there is no room (a private request takes private slots first, then public ones as a public request, or
// swaps public slots for private as needed), 7 the session cannot be joined, 0 it may join.
uint32_t gameLiveSessionPropertiesCheckJoinRequest(uint8_t* request) {
  const uint32_t key = request[0];
  live::liveSessionInst_s* session = live::SessionInst(key);
  if (session == nullptr) {
    return 6;
  }
  live::liveSessionGroup_s* group = &session->group;
  const uint32_t currentKey = live::CurrentKey();
  if (live::LoadMsgWord(request + kRequestJoinKind) != kKindPrivateRequest) {
    const uint32_t count = live::LoadMsgWord(request + kRequestCount);
    const ds::dsList2_s* kicked = live::liveSessionGetTimedUnits();
    for (uint32_t i = 0; i < count && i < live::kGroupSlots; ++i) {
      const uint64_t xuid = live::LoadMsg64(request + kRequestPlayers + i * kRequestPlayerSize);
      for (const uint8_t* unit = kicked->base; unit < kicked->top; unit += sizeof(live::liveSessionTimedUnit_s)) {
        uint64_t listed = 0;
        std::memcpy(&listed, unit, sizeof(listed));
        if (listed == xuid) {
          return 4;
        }
      }
    }
  }
  if (live::liveSessionMembersAllowLevel(session, live::LoadMsgWord(request + kRequestLevel)) == 0) {
    return 5;
  }
  if ((currentKey & 0xFF) != (key & 0xFF)) {
    return 6;
  }
  if (live::LoadMsgWord(request + kRequestCount) == 0) {
    return 1;
  }
  for (uint32_t i = 0; i < live::LoadMsgWord(request + kRequestCount) && i < live::kGroupSlots; ++i) {
    const uint8_t* record = request + kRequestPlayers + i * kRequestPlayerSize;
    if (static_cast<int8_t>(live::liveSessionGroupGetSessionKeyFromIdAndSlot(group, live::LoadMsg64(record), live::LoadMsgWord(record + kPlayerSlot))) > -1) {
      return 2;
    }
  }
  const uint32_t kind = live::LoadMsgWord(request + kRequestJoinKind);
  if (kind == kKindPrivateRequest) {
    const uint32_t count = live::LoadMsgWord(request + kRequestCount);
    const uint32_t privateSlots = session->privateSlots;
    if (privateSlots < count) {
      const uint32_t publicSlots = session->publicSlots;
      if (publicSlots >= count) {
        live::StoreMsgWord(request + kRequestJoinKind, 0);
      } else if (publicSlots + privateSlots < count) {
        return 3;
      } else {
        do {
          live::liveSessionInstSwapPublicForPrivate(request[0]);
        } while (session->privateSlots < live::LoadMsgWord(request + kRequestCount));
      }
    }
  } else if (kind >= 3) {
    return 3;
  } else if (session->publicSlots < live::LoadMsgWord(request + kRequestCount)) {
    return 3;
  }
  return live::liveSessionInstCanBeJoined(session) == 0 ? 7u : 0u;
}
DETIP_NATIVE(sub_824D0898, gameLiveSessionPropertiesCheckJoinRequest);

// gameLiveSessionPropertiesSendMembers(msg, msgOffset, from) (name proposed), message 61: a box asks for members of a
// session. When the sender is in it, each of the four member slots the request marks with -1 that holds a member in
// use is described in a message 62 (what gameLiveSessionPropertiesReceiveMember unpacks) to the member the request
// names (+0), while the current session runs: the session key and the member's key, its XUID, gamertag and XNADDR
// (zeroed when it has no address), its flags without bit 0, its user index and NAT type, the slot's private flag and
// added by all word and the member's slot user, and the session's four slot words.
void gameLiveSessionPropertiesSendMembers(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from) {
  uint8_t request[18] = {};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, request, nullptr, nullptr, msgOffset);
  const uint32_t key = request[1];
  live::liveSessionInst_s* session = live::SessionInst(key);
  if (session == nullptr || live::liveSessionEntryFindMember(from, key, nullptr) == nullptr) {
    return;
  }
  live::liveSessionGroup_s* group = &session->group;
  const uint32_t answerTo = request[0];
  for (uint32_t i = 0; i < live::kGroupSlots; ++i) {
    if (static_cast<int32_t>(live::LoadMsgWord(request + 2 + i * 4)) != -1) {
      continue;
    }
    const live::liveSessionGroupSlot_s& slot = group->slots[i];
    const live::liveSessionUser_s* member = slot.member;
    if (!live::MemberInUse(member)) {
      continue;
    }
    uint8_t header[118] = {};
    header[0] = static_cast<uint8_t>(key);
    const live::liveNetworkAddress_s* entry = live::liveSessionGroupGetAddress(group, i);
    const platform::online::XnAddr_s* address = live::liveSessionGroupGetSessionEntry(group, i);
    header[1] = static_cast<uint8_t>(i);
    live::StoreMsg64(header + 2, member->id);
    live::StoreMsgWord(header + 82, member->valueA);
    live::StoreMsgWord(header + 86, slot.privateSlot);
    live::StoreMsgWord(header + 94, member->valueB);
    live::StoreMsgWord(header + 98, session->privateSlots);
    live::StoreMsgWord(header + 102, session->privateFilled);
    live::StoreMsgWord(header + 106, session->publicSlots);
    live::StoreMsgWord(header + 110, session->publicFilled);
    live::StoreMsgWord(header + 78, member->properties & ~1u);
    if (entry != nullptr && entry->addressSet != 0 && address != nullptr) {
      std::memcpy(header + 42, address, sizeof(*address));
    }
    PutName(header + 10, member->name);
    live::StoreMsgWord(header + 90, slot.addedByAll);
    live::StoreMsgWord(header + 114, member->slot);
    SendToMember(session, answerTo, kMsgMember, header, nullptr, 0);
  }
}
DETIP_NATIVE(sub_824D0B00, gameLiveSessionPropertiesSendMembers);

// gameLiveSessionPropertiesCanAcceptInvite(userIndex) (name proposed; the start test): 1 when the user's invite (its
// slot in the session workspace) may be taken now: it is for this title (0x4D53085F), the user has the multiplayer
// privilege, the invite's session is none the box is in (by its id), its inviter is no member of the current session
// (by XUID), the content privilege allows it (or, friends only, the inviter is a friend) and the property state's mode
// is 3 or below. While a player is described and the ui belongs to another user, the scene controllers are told
// instead (message 139 with the user) and it answers 0.
uint32_t gameLiveSessionPropertiesCanAcceptInvite(uint32_t userIndex) {
  constexpr uint32_t kInviteInviter = 8;
  constexpr uint32_t kInviteTitleId = 16;
  constexpr uint32_t kInviteSessionId = 20;
  constexpr uint32_t kTitleId = 0x4D53085F;
  constexpr int32_t kContentRefused = 1;
  constexpr int32_t kContentFriendsOnly = 2;
  constexpr int32_t kLastStartMode = 3;
  if (userIndex >= live::kLocalUsers) {
    return 0;
  }
  const live::liveSessionInvite_s& invite = live::liveSessionGetWorkspace()->invites[userIndex];
  uint32_t titleId = 0;
  std::memcpy(&titleId, invite.info + kInviteTitleId, sizeof(titleId));
  if (titleId != kTitleId) {
    return 0;
  }
  if (HasPropertyPlayer() && ui::uiSystemGetInst()->user != userIndex) {
    gameLiveWordsMsg_s msg{};
    obj::objMsgInit(&msg.header, kMsgOtherUser);
    msg.first = userIndex;
    msg.second = 0;
    app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
    return 0;
  }
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(userIndex, kPrivilegeMultiplayer, &allowed);
  if (allowed == 0) {
    return 0;
  }
  for (const Ptr<live::liveSessionInst_s>& inst : live::liveSessionGetWorkspace()->instances) {
    if (inst != nullptr && inst->created != 0 && std::memcmp(invite.info + kInviteSessionId, &inst->info.sessionId, 8) == 0) {
      return 0;
    }
  }
  uint64_t inviter = 0;
  std::memcpy(&inviter, invite.info + kInviteInviter, sizeof(inviter));
  live::liveSessionInst_s* current = live::liveSessionGetWorkspace()->current;
  if (current != nullptr) {
    for (uint32_t key = 0; key < live::kGroupSlots; ++key) {
      const live::liveSessionUser_s* member = live::GroupMember(&current->group, key);
      if (live::MemberInUse(member) && member->id == inviter) {
        return 0;
      }
    }
  }
  const int32_t content = live::liveUserPrivilegeCanViewUserCreateContent(userIndex);
  if (content == kContentRefused) {
    return 0;
  }
  if (content == kContentFriendsOnly && live::liveFriendsListAreUsersFriends(userIndex, inviter) == 0) {
    return 0;
  }
  return gameLiveSessionPropertiesGetState()->mode > kLastStartMode ? 0u : 1u;
}
DETIP_NATIVE(sub_824CF240, gameLiveSessionPropertiesCanAcceptInvite);

namespace {

// Whether an app scene still loaded is of the id (the scene units whose unload word is clear).
bool AnyAppSceneIn(int32_t id) {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.unload == 0 && unit.id == id) {
      return true;
    }
  }
  return false;
}

// Whether a trap area is still loaded.
bool AnyTrapAreaIn() {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.unload == 0 && app::IsTrapArea(unit.id)) {
      return true;
    }
  }
  return false;
}

// Whether an XUI scene of the id is open: its handle list has an entry whose handle is not -1.
bool UiSceneOpen(const ui::uiXuiHandleManager_s* manager, uint32_t id) {
  const ui::uiXuiHandleList_s* handles = manager->lists[id];
  if (handles == nullptr) {
    return false;
  }
  const ds::dsList_s* list = handles->list;
  return list != nullptr && list->listSize != 0 && static_cast<int32_t>(reinterpret_cast<const ui::uiXuiHandleNode_s*>(static_cast<uint8_t*>(list->base))->handle) != -1;
}

}  // namespace

// gameLiveSessionPropertiesCanStart() (name proposed): 1 when the property state may start a run now: the ui belongs
// to the state's owner, the game profile is loaded (mode 14), a player is described, no app scene 20 is loaded, the
// tutorial has released nothing, the end request is set and session 1 has no instance. Then by the state's session
// key: key 0 needs the tutorial frozen; key 1 needs it not, an active session 0 (outside a just for fun game), no app
// scene 33, 34, 4 or 18, no competition join without the session hosted, no active session 1, no player in a shop and
// none of eight XUI scenes open; other keys may.
uint32_t gameLiveSessionPropertiesCanStart() {
  constexpr int32_t kGameProfileLoaded = 14;
  constexpr uint32_t kUiScenes[] = {116, 85, 115, 117, 118, 119, 124, 35};
  const gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  if (ui::uiSystemGetInst()->user != state->owner) {
    return 0;
  }
  if (gameProfileGetMode() != kGameProfileLoaded) {
    return 0;
  }
  const uint32_t justForFun = player::playerGetWorkspace()->justForFunFlag;
  if (!HasPropertyPlayer()) {
    return 0;
  }
  if (AnyAppSceneIn(20)) {
    return 0;
  }
  if (ui::uiTutorialGetReleased() != 0 || state->endRequested == 0 || live::liveSessionGetWorkspace()->instances[1] != nullptr) {
    return 0;
  }
  const uint32_t key = state->sessionKey;
  if (key == 0) {
    return ui::uiTutorialGetFrozen() == 0 ? 0u : 1u;
  }
  if (key != 1) {
    return 1;
  }
  if (ui::uiTutorialGetFrozen() != 0) {
    return 0;
  }
  if (justForFun == 0 && live::liveSessionInstIsActive(0) == 0) {
    return 0;
  }
  if (AnyTrapAreaIn() || AnyAppSceneIn(4) || AnyAppSceneIn(18)) {
    return 0;
  }
  if (support::supportPinataCompetitionGetWorkspace()->joining != 0 && state->hosted == 0) {
    return 0;
  }
  if (live::liveSessionInstIsActive(1) != 0 || support::supportPinataServiceIsAnyPlayerInShop() != 0) {
    return 0;
  }
  const ui::uiXuiSystem_s* xui = ui::uiSystemGetInst()->xuiSystem;
  if (xui == nullptr) {
    return 1;
  }
  for (const uint32_t id : kUiScenes) {
    if (UiSceneOpen(xui->handleManager, id)) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_824CFE38, gameLiveSessionPropertiesCanStart);

// gameLiveSessionPropertiesJoinSetState(join, state) (name proposed): the join moved on to a later state (never back),
// its list emptied when it leaves state 11 or 14 and its timers restarted, and the state's step: 0 and 2 have the host
// make the friends list of the ui user; 5 waits 15 seconds and, on a client of session 0 whose host is the join's
// member, asks for the terrain blocks it lacks; 11 handles the inbox's white noise for session 0; 15 announces the
// joining player (character 383): line 90 with its gamertag, or 93 when it is on the host's friends list (which then
// gives it friend permissions), and line 92 on a box that is not hosting. Retail quirk: line 92's call passes session
// 0's mode as a trailing word the function does not take.
void gameLiveSessionPropertiesJoinSetState(gameLiveJoin_s* join, int32_t state) {
  constexpr uint32_t kCharacterJoin = 383;
  constexpr uint32_t kLineJoined = 90;
  constexpr uint32_t kLineNotHosting = 92;
  constexpr uint32_t kLineFriendJoined = 93;
  constexpr uint32_t kTagArgLength = 17;
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  if (static_cast<int32_t>(JoinState(join)) >= state) {
    return;
  }
  SetJoinState(join, static_cast<uint32_t>(state));
  if (static_cast<uint32_t>(state) > kJoinEnded) {
    return;
  }
  switch (state) {
    case kJoinStart:
    case kJoinAccepted:
      if (live::liveSessionInstIsHosting(0) != 0) {
        MakeJoinFriends(join);
      }
      return;
    case kJoinTerrain: {
      join->timer = kLeaveTime;
      const live::liveSessionInst_s* first = live::liveSessionGetWorkspace()->instances[0];
      if (live::liveSessionInstIsClient(0) != 0 && first != nullptr && join->memberKey == static_cast<uint8_t>(first->hostKey)) {
        gameLiveSessionPropertiesRequestTerrainBlocks(join);
      }
      return;
    }
    case kJoinAvatars:
      live::liveMsgsInboxGetWorkspace()->handleWhiteNoise |= 1u;
      return;
    case kJoinEnded:
      break;
    default:
      return;
  }
  const uint32_t member = join->memberKey;
  if (live::liveSessionGroupUserIsSet(0, member) == 0) {
    return;
  }
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  const char16_t* tag = live::liveSessionGroupUserGetTag(0, member);
  if (static_cast<int8_t>(member) == 0) {
    ui::uiLocTextArgListRelease(args);
    return;
  }
  ui::uiLocTextArgListAddTextArg(args, tag, kTagArgLength);
  if (live::liveSessionInstIsHosting(0) == 0) {
    gameEventSendCharacterFromTableArgList(kCharacterJoin, kLineNotHosting, nullptr, nullptr, nullptr, args, 1);
    ui::uiLocTextArgListRelease(args);
    return;
  }
  player::playerInst_s* player = player::playerInstGetFromKey(join->memberKey);
  ui::uiLocTextArgListAddTextArg(args, tag, kTagArgLength);
  bool isFriend = false;
  const live::liveFriendsList_s* friends = JoinFriends(join);
  if (friends != nullptr && friends->mode == kFriendsListDone) {
    for (uint32_t i = 0; i < friends->numOfFriends && !isFriend; ++i) {
      char16_t name[32] = {};
      gl::glStringUnicodeConvertAnsi2Unicode(name, friends->friends[i].gamertag, 32);
      isFriend = std::char_traits<char16_t>::compare(tag, name, std::char_traits<char16_t>::length(name) + 1) == 0;
    }
  }
  const uint32_t sender = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(join->memberKey)));
  gameEventSendCharacterFromTableEx(kCharacterJoin, isFriend ? kLineFriendJoined : kLineJoined, kNone, nullptr, nullptr, nullptr, nullptr, nullptr, args, 0, 0, 0, 1, kNone, sender, kNone);
  if (player != nullptr) {
    player::playerInstSetPermissions(player, isFriend ? 1u : 0u);
  }
  ui::uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_824D3300, gameLiveSessionPropertiesJoinSetState);

// gameLiveSessionPropertiesSetDefaultSessionPropertiesAndContexts(unused) (the live module's setPropertiesAndContexts
// callback): with a player to describe, the ui user's game type context and game id property set, then the dynamic
// ones, and the refresh due at once.
void gameLiveSessionPropertiesSetDefaultSessionPropertiesAndContexts([[maybe_unused]] uint32_t unused) {
  if (!HasPropertyPlayer()) {
    return;
  }
  const uint32_t gameId = kGameId;
  const uint32_t user = ui::uiSystemGetInst()->user;
  platform::online::UserSetContext(user, kContextGameType, 1);
  platform::online::UserSetProperty(user, kPropertyGameId, sizeof(gameId), &gameId);
  gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  gameLiveSessionPropertiesGetJoinability();
  gameLiveSessionGetNet()->refreshTimer = 0.0f;
}
DETIP_NATIVE(sub_824D1D30, gameLiveSessionPropertiesSetDefaultSessionPropertiesAndContexts);

// gameLiveSessionPropertiesGetJoinability() (the live module's getJoinability callback): 0 when others may join the
// current session, 0x800 for friends only, 0x700 when no one may (not joinable, no multiplayer privilege, or the
// content privilege refused).
uint32_t gameLiveSessionPropertiesGetJoinability() {
  const uint32_t user = ui::uiSystemGetInst()->user;
  if (live::liveSessionInstCanBeJoined(live::liveSessionGetWorkspace()->current) == 0) {
    return kJoinNotAllowed;
  }
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(user, kPrivilegeMultiplayer, &allowed);
  const bool refused = allowed == 0;
  const int32_t content = live::liveUserPrivilegeCanViewUserCreateContent(user);
  if (refused || content == 1) {
    return kJoinNotAllowed;
  }
  return content == 2 ? kJoinFriendsOnly : 0u;
}
DETIP_NATIVE(sub_824D1DF0, gameLiveSessionPropertiesGetJoinability);

// gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts(): the described player's garden value calculated,
// then the ui user's contexts (whether session 1 is up, the join code, the value band and the level band) and
// properties (the NAT type, the level, the garden value and the open slots). A visiting player shows value 9999 in band
// 9. The level band is 1 to 4 below the search values' four thresholds, else 5.
void gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts() {
  const uint32_t user = ui::uiSystemGetInst()->user;
  live::liveSessionInstCanBeJoined(live::liveSessionGetWorkspace()->current);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  uint32_t openSlots = 0;
  player::playerInstCalculateGardenValue(player);
  const uint32_t inSession = live::liveSessionInstIsActiveOrInLobbyByKey(1) != 0 ? 1u : 0u;
  const uint32_t joinCode = gameLiveSessionPropertiesGetJoinCode();
  const bool showVisitor = ShowsVisitor(player);
  const uint64_t level = showVisitor ? kVisitingValue : player->level;
  const uint32_t nat = static_cast<uint32_t>(live::liveSessionGetNatType());
  const uint32_t gardenValue = player->gardenValue;
  const uint32_t valueBand = showVisitor ? kVisitingValueBand : player->category;
  const gameLiveSearchValues_s* search = gameLiveSearchGetWorkspace()->values;
  uint32_t levelBand = 5;
  for (uint32_t i = 0; i < kGameLiveLevelThresholds && search != nullptr; ++i) {
    if (gardenValue < search->thresholds[i]) {
      levelBand = i + 1;
      break;
    }
  }
  const live::liveSessionInst_s* current = live::liveSessionGetWorkspace()->current;
  if (current != nullptr) {
    openSlots = current->publicSlots;
  }
  platform::online::UserSetContext(user, kContextGameMode, inSession);
  platform::online::UserSetContext(user, kContextJoinCode, joinCode);
  platform::online::UserSetContext(user, kContextValueBand, valueBand);
  platform::online::UserSetContext(user, kContextLevelBand, levelBand);
  platform::online::UserSetProperty(user, kPropertyNat, sizeof(nat), &nat);
  platform::online::UserSetProperty(user, kPropertyLevel, sizeof(level), &level);
  platform::online::UserSetProperty(user, kPropertyGardenValue, sizeof(gardenValue), &gardenValue);
  platform::online::UserSetProperty(user, kPropertyOpenSlots, sizeof(openSlots), &openSlots);
}
DETIP_NATIVE(sub_824D1E90, gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts);

// gameLiveSessionPropertiesGetJoinCode() (name proposed): the join code context: in a session 2, or 3 and 4 while a
// competition join of either kind is under way; out of one whether the tutorial runs.
uint32_t gameLiveSessionPropertiesGetJoinCode() {
  if (live::liveSessionInstIsActiveOrInLobbyByKey(live::kSessionKeyCurrent) == 0) {
    return player::playerGetWorkspace()->tutorialFlag != 0 ? 1u : 0u;
  }
  const support::supportPinataCompetitionWorkspace_s* competition = support::supportPinataCompetitionGetWorkspace();
  if (competition->joining == 0) {
    return 2;
  }
  return (competition->mode != 0 ? 1u : 0u) + 3;
}
DETIP_NATIVE(sub_824D2088, gameLiveSessionPropertiesGetJoinCode);

// gameLiveSessionPropertiesRemoveRecord(record, params) (name proposed): every game id of the join's list equal to the
// create's (its id, box, third byte and save slot) removed.
void gameLiveSessionPropertiesRemoveRecord(gameLiveJoin_s* record, const obj::objNetSyncCreateParams_s* params) {
  constexpr uint32_t kRecordSize = sizeof(obj::gameIdComplete_s);
  ds::dsList2_s* list = &record->ids;
  const obj::gameIdComplete_s& wanted = params->gameId;
  uint8_t* top = list->top;
  for (uint8_t* unit = list->base; unit < top; unit += kRecordSize) {
    const obj::gameIdComplete_s* id = reinterpret_cast<const obj::gameIdComplete_s*>(unit);
    if (id->key != wanted.key || id->id != wanted.id || id->unknown_03 != wanted.unknown_03 || id->save != wanted.save) {
      continue;
    }
    uint8_t* const last = list->top - list->blockSize;
    if (unit < last) {
      std::memmove(unit, unit + list->blockSize, static_cast<size_t>(last - unit));
    }
    list->listSize = static_cast<uint16_t>(list->listSize - 1);
    list->top -= list->blockSize;
    unit -= kRecordSize;
    top -= kRecordSize;
  }
}
DETIP_NATIVE(sub_824D26F0, gameLiveSessionPropertiesRemoveRecord);

namespace {

constexpr uint32_t kSceneConnecting = 143;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;
constexpr uint32_t kStatJoining = 9294;
constexpr uint32_t kJoinPort = 46;
constexpr uint32_t kJoinSlots = 4;
constexpr uint32_t kMsgCompetitionLeave = 458;
constexpr uint32_t kInviteXnkid = 20;
constexpr uint32_t kInviteXnaddr = 28;
constexpr uint32_t kInviteXnkey = 64;
constexpr uint32_t kInviteFlag = 80;
constexpr uint32_t kRequestKeepsNoArgument = 0x1;
constexpr uint32_t kRequestSet = 0x4;
constexpr uint32_t kMsgsFlagSession1 = 0x2;

// The ui scene closed when one is open.
void CloseUiScene(gameLiveSessionPropertiesState_s* state) {
  if (static_cast<int32_t>(state->uiScene) != -1) {
    ui::uiGamePlayBackScene(0, state->uiScene);
    state->uiScene = kNoScene;
  }
}

// The connecting scene opened for the ui user (its handle kept as the ui scene).
void OpenConnectingScene(gameLiveSessionPropertiesState_s* state) {
  const ui::uiSystemInst_s* system = ui::uiSystemGetInst();
  state->uiScene = ui::uiXuiSystemOpenScene(system->xuiSystem, kSceneConnecting, nullptr, system->user, nullptr, 0, kNoScene, 0, 0, 0, 0);
}

// The user an invite is joined for: the owner, or the default user for none.
uint32_t InviteUser(uint32_t owner) {
  return static_cast<int32_t>(owner) == -1 ? static_cast<uint32_t>(live::liveUserGroupGetWorkspace()->defaultUser) : owner;
}

// The invite's flag word, which picks the join's kind (3 with it, 4 without).
bool InviteFlagged(const live::liveSessionInvite_s& invite) {
  uint32_t flag = 0;
  std::memcpy(&flag, invite.info + kInviteFlag, sizeof(flag));
  return flag != 0;
}

// The session of an invite joined (key 1, game session 1): the kind and stat mode by the invite's flag, the timers
// cleared, the join from the invite started, the game session moved on and the instance taken; session 1's messages
// flagged.
void JoinInviteSession(uint32_t key, uint32_t owner, uint32_t kind, uint32_t statMode) {
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  gameLiveSession_s* session = gameLiveSessionGetCompetition();
  session->user = InviteUser(owner);
  session->key = static_cast<uint8_t>(key);
  session->kind = kind;
  session->checkPending = 0;
  session->booted = 0;
  session->network = state->hostArgument;
  session->timerA = 0.0f;
  session->value = 0xFFFFFFFFu;
  session->timerB = 0.0f;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatJoining);
  session->invite = statMode;
  live::liveSessionInstJoinFromInvite(session->network, session->key, session->user, kJoinPort, 0, kJoinSlots, 0, nullptr);
  session->invite = statMode;
  gameLiveSessionSetMode(session, kGameLiveSessionStarting);
  live::liveSessionInst_s* inst = live::SessionInst(session->key);
  session->session = inst;
  if (inst != nullptr) {
    inst->isMultiplayerGame = 1;
  }
  if (session->key == 1) {
    live::liveMsgsInboxGetWorkspace()->handleWhiteNoise |= kMsgsFlagSession1;
  }
}

// The game session asked to join the invite (key 0): the host argument (none when the game session keeps none), the
// kind by the invite's flag and the user, then the game session's preparing mode.
void RequestInviteJoin(const live::liveSessionInvite_s& invite, uint32_t owner) {
  gameSession_s* game = gameSessionGetWorkspace();
  game->kind = gameLiveSessionPropertiesGetState()->hostArgument;
  game->joinMode = InviteFlagged(invite) ? 3 : 4;
  game->user = InviteUser(owner);
  const uint32_t flags = game->flags;
  if ((flags & kRequestKeepsNoArgument) != 0) {
    game->kind = 0;
  }
  game->flags = flags | kRequestSet;
  meGameSessionSetMode(kGameSessionPreparing);
}

}  // namespace

// gameLiveSessionPropertiesSetMode(mode) (name proposed): the property state's mode, its QoS released when it leaves 2
// and its timers reset (15 and 1 seconds), and what the mode does: 0 stops (closing the ui scene); 2 starts the invite's
// QoS and opens the connecting scene; 3 ends the session (resending the end on a hosted session 1) or tells every scene
// it is ending, requesting the end unless one objected; 4 joins the invite's session (key 1) or asks the game session
// to (key 0), with the connecting scene open; 6 takes the instance and sends the competition lobby details; 7 tells
// session 0 the owner is leaving the competition; 9 finishes.
void gameLiveSessionPropertiesSetMode(uint32_t mode) {
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  if (state->mode == 2) {
    live::liveQosInstRelease(&state->qos);
  }
  state->mode = static_cast<int32_t>(mode);
  state->stateTimer = kLeaveTime;
  state->resendTimer = 1.0f;
  live::liveSessionWorkspace_s* sessions = live::liveSessionGetWorkspace();
  switch (mode) {
    case 0:
      state->hostArgument = 1;
      CloseUiScene(state);
      return;
    case 2: {
      const live::liveSessionInvite_s& invite = sessions->invites[state->owner];
      live::liveQosInstInit(&state->qos, 1, 0, reinterpret_cast<const platform::online::XnAddr_s*>(invite.info + kInviteXnaddr), reinterpret_cast<const platform::online::XnKid_s*>(invite.info + kInviteXnkid), reinterpret_cast<const platform::online::XnKey_s*>(invite.info + kInviteXnkey));
      OpenConnectingScene(state);
      return;
    }
    case 3: {
      if (state->hosted != 0 && state->sessionKey == 1) {
        state->endRequested = 1;
        gameLiveSessionPropertiesSendEnd();
        return;
      }
      CloseUiScene(state);
      gameLiveSessionMsg_s msg{};
      obj::objMsgInit(&msg.header, kMsgSessionEnding);
      msg.value = 0;
      msg.extra = 0;
      msg.keyA = state->sessionKey;
      app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
      SendToScenes(&msg.header);
      state->endRequested = msg.extra == 0 ? 1u : 0u;
      return;
    }
    case 4: {
      uint32_t owner = state->owner;
      const live::liveSessionInvite_s& invite = sessions->invites[owner];
      if (static_cast<int32_t>(state->uiScene) == -1) {
        OpenConnectingScene(state);
        owner = state->owner;
      }
      const uint32_t key = state->sessionKey;
      if (key == 0) {
        RequestInviteJoin(invite, owner);
      } else if (key == 1) {
        const bool flagged = InviteFlagged(invite);
        support::supportPinataCompetitionGetWorkspace()->state = 0;
        JoinInviteSession(key, owner, flagged ? 3u : 4u, flagged ? 1u : 2u);
      }
      return;
    }
    case 6: {
      live::liveSessionInst_s* inst = live::SessionInst(state->sessionKey);
      if (inst != nullptr) {
        inst->isMultiplayerGame = 1;
      }
      support::meSendCompetitionLobbyDetails();
      return;
    }
    case 7: {
      const uint32_t key = state->sessionKey;
      uint8_t data[5];
      live::StoreMsgWord(data, state->owner);
      const uint32_t user = ui::uiSystemGetInst()->user;
      const uint32_t userKey = live::liveUserGroupGetWorkspace()->users[user].set != 0 ? live::liveUserGroupGetSessionKey(user, key) : 0xFFFFFFFFu;
      data[4] = static_cast<uint8_t>(userKey);
      live::liveSessionSendMessage(key & 0xFF, 0, 0xFFFFFFFFu, 1, kMsgCompetitionLeave, kChannel, data, nullptr, 0);
      return;
    }
    case 9:
      gameLiveSessionPropertiesFinish();
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_824CF4E8, gameLiveSessionPropertiesSetMode);

// gameLiveSessionPropertiesReceiveJoinRequest(msg, msgOffset, from) (name proposed), message 58: a box asks to join.
// The request is checked and answered in message 59 to the sender (kind 4 when it is a member of the session):
// accepted, the session's members described and the players added to its group; with players in the session already,
// the members described and the answer 7 when one of them is not a member in use. Returns 0. Retail quirk: the session
// of the key is not tested for none; natively no answer goes out without one.
uint32_t gameLiveSessionPropertiesReceiveJoinRequest(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from) {
  uint8_t reply[kReplySize] = {};
  uint8_t* request = reply + kReplyRequest;
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, request, nullptr, nullptr, msgOffset);
  const uint32_t key = request[0];
  const gameLiveSession_s* gameSession = gameLiveSessionGet(key);
  live::liveSessionInst_s* session = live::SessionInst(key);
  if (session == nullptr) {
    return 0;
  }
  reply[kReplyHost] = static_cast<uint8_t>(session->hostKey);
  live::liveSessionGroup_s* group = &session->group;
  const uint32_t answer = gameLiveSessionPropertiesCheckJoinRequest(request);
  live::StoreMsgWord(reply, answer);
  if (answer == kAnswerAccepted) {
    FillReplyMembers(reply, group, request[0]);
    AddRequestPlayers(request, group);
  } else if (answer == kAnswerInSession) {
    FillReplyMembers(reply, group, request[0]);
    for (uint32_t i = 0; i < live::LoadMsgWord(request + kRequestCount) && i < live::kGroupSlots; ++i) {
      uint8_t* player = request + kRequestPlayers + i * kRequestPlayerSize;
      const uint32_t memberKey = live::liveSessionGroupGetSessionKeyFromIdAndSlot(group, live::LoadMsg64(player), live::LoadMsgWord(player + kPlayerSlot));
      player[kPlayerKey] = static_cast<uint8_t>(memberKey);
      if (static_cast<int8_t>(memberKey) == -1 || !live::MemberInUse(live::GroupMember(group, memberKey))) {
        live::StoreMsgWord(reply, kAnswerCannotJoin);
      }
    }
  }
  const uint32_t kind = live::liveSessionEntryFindMember(from, request[0], nullptr) != nullptr ? kReplyKindMember : 0u;
  const uint32_t sendKey = gameSession != nullptr ? gameSession->key : key;
  live::liveMsgsOutboxSendEx(nullptr, sendKey, live::kChannelVoiceAndData, kMsgJoinReply, kind, reply, nullptr, 0, from, 0, 1, 0, 0);
  return 0;
}
DETIP_NATIVE(sub_824D0478, gameLiveSessionPropertiesReceiveJoinRequest);

namespace {

// A player of the reply added to the session's group, unless it has no key, joins only with a local user its box does
// not have, or is in the group already with its XUID. Its muting words go into every member in use when it is a
// talker; on session 0, a player with the session flag gets its cursor in the top garden and is told to every member
// (message 60), and one without is the box's own player.
void AddReplyPlayer(uint8_t* reply, live::liveSessionInst_s* session, live::liveSessionGroup_s* group, uint8_t* player, int32_t userSet, const live::liveNetworkAddress_s* from, player::playerInst_s* localPlayer) {
  const uint32_t key = player[kPlayerKey];
  if (static_cast<int8_t>(key) == -1) {
    return;
  }
  if (live::LoadMsgWord(player + kPlayerLocalOnly) != 0 && userSet == 0) {
    return;
  }
  const uint64_t xuid = live::LoadMsg64(player);
  const live::liveSessionUser_s* existing = live::GroupMember(group, key);
  if (live::MemberInUse(existing) && existing->id == xuid) {
    return;
  }
  const uint8_t* request = reply + kReplyRequest;
  const uint32_t isPrivate = live::LoadMsgWord(request + kRequestJoinKind) == kKindPrivateRequest ? 1u : 0u;
  char16_t name[kGameLiveTagLength];
  GetName(player + kPlayerTag, name);
  live::liveSessionGroupAdd(group, key, kAddKindReply, &xuid, name, live::LoadMsgWord(player + kPlayerUser), live::LoadMsgWord(player + kPlayerSlot), nullptr, 0, 0, isPrivate, from, live::LoadMsgWord(request + kRequestLevel));
  live::liveSessionUser_s* member = live::GroupMember(group, key);
  if (member == nullptr) {
    return;
  }
  const uint32_t user = live::LoadMsgWord(player + kPlayerUser);
  if ((member->properties & live::kUserTalker) != 0 && user < live::kLocalUsers) {
    for (uint32_t slot = 0; slot < live::kGroupSlots; ++slot) {
      live::liveSessionUser_s* other = group->slots[slot].member;
      if (live::MemberInUse(other)) {
        other->remoteTalker.mutedBy[user][1] = live::LoadMsgWord(player + kPlayerWords + slot * 4);
      }
    }
  }
  if (session->key != 0) {
    return;
  }
  if (live::LoadMsgWord(player + kPlayerSessionFlag) == 0) {
    localPlayer->key = static_cast<uint8_t>(key);
    return;
  }
  const uint8_t cursorUser = static_cast<uint8_t>(user);
  cursor::cursorInstCreateForJoiningPlayer(garden::gardenMainGetTopMostGardenScene(), cursorUser, static_cast<uint8_t>(key), 0xFFFFFFFFu, kCursorTool, kCursorToolSub, 1, 0, 0, 0);
  member->inSession[session->key & 0xFF] = 1;
  if (live::IsConnected(session)) {
    live::SendToMembers(session, kMsgMemberJoined, kMsgMemberJoinedProperties, nullptr, nullptr, 0);
  }
}

}  // namespace

// gameLiveSessionPropertiesReceiveJoinReply(msg, msgOffset, from) (name proposed), message 59: the host's answer to a
// join request, for the box's player (the tutorial's in the tutorial or a just for fun game). Nothing while the key's
// game session shuts down. The game session keeps the request's kind and the instance the host's key. Accepted (0) or
// in the session already (2): the members' lists are handled, each player added, the session's members asked about
// (message 61, with the ui user's key in the session and the slots of local members), the game session made active and
// the instance asked to start; any other answer makes a request with a player of slot 0 leave with its reason. Returns
// 0.
uint32_t gameLiveSessionPropertiesReceiveJoinReply(const uint8_t* msg, uint32_t msgOffset, const live::liveNetworkAddress_s* from) {
  player::playerInst_s* localPlayer = nullptr;
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  if (players->tutorialFlag != 0 || players->justForFunFlag != 0) {
    localPlayer = players->tutorialPlayer;
  }
  if (localPlayer == nullptr) {
    localPlayer = players->localPlayer;
  }
  if (localPlayer == nullptr) {
    return 0;
  }
  uint8_t reply[kReplySize] = {};
  uint8_t* request = reply + kReplyRequest;
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, reply, nullptr, nullptr, msgOffset);
  const uint32_t key = request[0];
  const uint32_t resolved = live::ResolveKey(key) & 0xFF;
  if (resolved < kGameLiveSessions && gameLiveSessionGetSessions()[resolved].mode == kGameLiveSessionShutdown) {
    return 0;
  }
  live::liveSessionInst_s* session = live::SessionInst(key);
  gameLiveSession_s* gameSession = gameLiveSessionGet(key);
  if (session == nullptr || gameSession == nullptr) {
    return 0;
  }
  live::liveSessionGroup_s* group = &session->group;
  gameSession->invite = live::LoadMsgWord(request + kRequestJoinKind);
  session->hostKey = static_cast<int8_t>(reply[kReplyHost]);
  bool slotZero = false;
  const uint32_t count = live::LoadMsgWord(request + kRequestCount);
  for (uint32_t i = 0; i < count && i < live::kGroupSlots; ++i) {
    slotZero = slotZero || live::LoadMsgWord(request + kRequestPlayers + i * kRequestPlayerSize + kPlayerSlot) == 0;
  }
  const uint32_t answer = live::LoadMsgWord(reply);
  if (answer > 7) {
    return 0;
  }
  if (answer != kAnswerAccepted && answer != kAnswerInSession) {
    if (slotZero) {
      gameLiveSessionLeaveWithReason(request[0], kLeaveReasons[answer]);
    }
    return 0;
  }
  for (uint32_t slot = 0; slot < live::kGroupSlots; ++slot) {
    if (live::LoadMsgWord(reply + kReplyMemberFlags + slot * 4) != 0) {
      live::liveSessionGroupHandleMemberList(reply + kReplyMemberInfos + slot * kMemberInfoSize, from);
    }
  }
  const live::meLiveUserGroup_s* users = live::liveUserGroupGetWorkspace();
  for (uint32_t i = 0; i < live::kGroupSlots; ++i) {
    AddReplyPlayer(reply, session, group, request + kRequestPlayers + i * kRequestPlayerSize, users->users[i].set, from, localPlayer);
  }
  const uint32_t replyKey = request[0];
  const uint32_t user = ui::uiSystemGetInst()->user;
  uint32_t userKey = 0xFFFFFFFFu;
  if (users->users[user].set != 0) {
    const uint32_t sessionKey = live::ResolveKey(replyKey & 0xFF) & 0xFF;
    if (sessionKey < live::kSessionKeys) {
      userKey = static_cast<uint8_t>(users->users[user].sessionKey[sessionKey]);
    }
  }
  uint8_t ask[18] = {};
  ask[1] = static_cast<uint8_t>(replyKey);
  ask[0] = static_cast<uint8_t>(userKey);
  for (uint32_t slot = 0; slot < live::kGroupSlots; ++slot) {
    const live::liveSessionUser_s* member = group->slots[slot].member;
    const bool asked = live::MemberInUse(member) && (member->properties & live::kUserLocal) != 0;
    live::StoreMsgWord(ask + 2 + slot * 4, asked ? slot : 0xFFFFFFFFu);
  }
  live::liveMsgsOutboxSendEx(nullptr, ask[1], live::kChannelVoiceAndData, kMsgMembersAsk, kChannel, ask, nullptr, 0, from, 0, 1, 0, 0);
  gameLiveSessionSetMode(gameSession, kGameLiveSessionActive);
  live::liveSessionInst_s* joined = live::SessionInst(request[0]);
  if (joined != nullptr) {
    joined->startRequested = 1;
  }
  return 0;
}
DETIP_NATIVE(sub_824D0D90, gameLiveSessionPropertiesReceiveJoinReply);

namespace {

// Session 0's host key, -1 without session 0.
int8_t HostKey() {
  const live::liveSessionInst_s* first = live::liveSessionGetWorkspace()->instances[0];
  return first != nullptr ? first->hostKey : static_cast<int8_t>(-1);
}

// A join timer counted down by `secs`, stopping at 0.
void CountDown(float& timer, float secs) {
  float left = timer;
  if (left > 0.0f) {
    left -= secs;
    timer = left;
    if (!(left > 0.0f)) {
      timer = 0.0f;
    }
  }
}

// The join moved on to `state` with its timers 0 and 30 seconds (SetJoinState inlined where the state it leaves is
// known).
void MoveJoinOn(gameLiveJoin_s* join, uint32_t state) {
  join->timer = 0.0f;
  JoinState(join) = state;
  join->wait = kServicesTimeout;
}

// The join moved on to `state` when it is before it, its list emptied first when it is in state 11 or 14.
void MoveJoinOnFromAny(gameLiveJoin_s* join, uint32_t state) {
  if (JoinState(join) >= state) {
    return;
  }
  SetJoinState(join, state);
}

// The join's step while its member is the host: it moves on once the join flag is set.
void MoveOnHostFlag(gameLiveJoin_s* join, uint32_t flag, uint32_t state) {
  if (static_cast<int8_t>(join->memberKey) == HostKey() && (JoinFlags(join) & flag) == 0) {
    return;
  }
  MoveJoinOn(join, state);
}

// The player a key belongs to, and whether its join flag is set (a missing player has none).
bool PlayerFlag(uint32_t key, uint32_t flag) {
  const player::playerInst_s* player = player::playerInstGetFromKey(key);
  return player != nullptr && (player->flags & flag) != 0;
}

// The terrain step: a join from the host that lacks terrain blocks asks for them while its wait runs, when its timer
// has run out and a message may go this frame. Otherwise a client ticks the garden's diggable surface and the join
// moves on to the garden scene.
void TickTerrain(gameLiveJoin_s* join) {
  if (static_cast<int8_t>(join->memberKey) == HostKey() && ds::dsBitArrayCountBits(join->bits) != kTerrainBlocksTotal) {
    if (!(join->wait < kExpired)) {
      if (!(join->timer > kExpired) && live::liveMsgsOutboxCanSendThisFrame() != 0) {
        gameLiveSessionPropertiesRequestTerrainBlocks(join);
      }
      return;
    }
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    diggablesurface::diggablesurfaceInst_s* surface = SceneDiggableSurface(garden::gardenMainGetGarden());
    if (surface != nullptr) {
      diggablesurface::diggablesurfaceNetTick(surface);
    }
  }
  MoveJoinOnFromAny(join, kJoinGardenScene);
}

}  // namespace

// gameLiveSessionPropertiesJoinTick(join, secs) (name proposed): a join's timers counted down by the seconds since its
// last tick (the original counts one frame however long ago that was, avatarNetSyncTick), its friends list ticked, and
// the join ended once its members are not connected; then its step: it moves on as the player, its flags, the terrain,
// the garden scene and the avatars arrive. Its request is then sent when due. Returns whether the join has ended.
int32_t gameLiveSessionPropertiesJoinTick(gameLiveJoin_s* join, float secs) {
  constexpr uint32_t kPlayerJoinFlag2 = 0x2;
  constexpr uint32_t kPlayerJoinFlag4 = 0x4;
  CountDown(join->timer, secs);
  CountDown(join->wait, secs);
  live::liveFriendsList_s* friends = JoinFriends(join);
  if (friends != nullptr) {
    live::liveFriendsListTick(friends);
  }
  if (avatar::avatarNetSyncRecordMembersConnected(join) == 0) {
    gameLiveSessionPropertiesJoinSetState(join, kJoinEnded);
  }
  switch (JoinState(join)) {
    case kJoinStart:
      MoveJoinOn(join, kJoinRequested);
      break;
    case kJoinAccepted:
      if (player::playerInstGetFromKey(join->memberKey) == nullptr && (JoinFlags(join) & kJoinFlagEnds) == 0) {
        break;
      }
      if ((JoinFlags(join) & kJoinFlagEnds) != 0) {
        gameLiveSessionPropertiesJoinSetState(join, kJoinEnded);
      } else {
        MoveJoinOn(join, kJoinPlayerFlag2);
      }
      break;
    case kJoinPlayerFlag2:
      if (HostKey() == static_cast<int8_t>(join->memberKey) && !PlayerFlag(join->memberKey, kPlayerJoinFlag2)) {
        break;
      }
      MoveJoinOn(join, kJoinPlayerFlag4);
      break;
    case kJoinPlayerFlag4: {
      const int8_t memberKey = static_cast<int8_t>(join->memberKey);
      if (HostKey() == memberKey && !PlayerFlag(join->memberKey, kPlayerJoinFlag4)) {
        break;
      }
      JoinState(join) = kJoinTerrain;
      join->wait = kServicesTimeout;
      join->timer = kLeaveTime;
      if (live::liveSessionInstIsClient(0) != 0 && memberKey == HostKey()) {
        gameLiveSessionPropertiesRequestTerrainBlocks(join);
      }
      break;
    }
    case kJoinTerrain:
      TickTerrain(join);
      break;
    case kJoinGardenScene: {
      const garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (static_cast<int8_t>(join->memberKey) == HostKey() && (garden == nullptr || garden->hiddenItems.items == nullptr)) {
        break;
      }
      MoveJoinOn(join, kJoinFlag80);
      break;
    }
    case kJoinFlag80:
      MoveOnHostFlag(join, kJoinFlag80Bit, kJoinFlag100);
      break;
    case kJoinFlag100:
      MoveOnHostFlag(join, kJoinFlag100Bit, kJoinFlagGarden);
      break;
    case kJoinFlagGarden:
      MoveOnHostFlag(join, kJoinFlagGardenIn, kJoinGardenReceived);
      break;
    case kJoinAvatars:
      if (avatar::avatarNetSyncSceneFlushIds(join) != 0) {
        MoveJoinOnFromAny(join, kJoinHostChange);
      }
      break;
    case kJoinHostChange:
      if (HostKey() != static_cast<int8_t>(join->memberKey)) {
        MoveJoinOn(join, kJoinServicesReceived);
      }
      break;
    case kJoinServiceAvatars:
      if (avatar::avatarNetSyncSceneFlushIdsToGarden(join) != 0) {
        gameLiveSessionPropertiesJoinSetState(join, kJoinEnded);
      }
      break;
    default:
      break;
  }
  gameLiveSessionPropertiesJoinSendRequest(join);
  return JoinState(join) == kJoinEnded ? 1 : 0;
}
DETIP_NATIVE(sub_824D2118, gameLiveSessionPropertiesJoinTick);

}  // namespace detip::native::game
