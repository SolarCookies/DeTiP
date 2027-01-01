// cursor_netsync, native: the cursor's net sync (stage 1 game/cursor/cursor_netsync.cpp): its packs and message handler
// set up; the sizes, packing, unpacking and executing of its create and update messages; the owning box's flag and the
// other boxes' stick cleared each tick; the cursor and scene compressed as a session key; the cursor's own live
// messages (an ignore list removal, a tool cycle, the cursor locks, a tool action, a bag callout, the spade's position
// and event) and their handlers; and the live message handler that passes each cursor message to its handler, the
// marker's net sync among them.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/cursor/cursor_netsync_support.h"
#include "game/cursor/cursor_netsync_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_packet_types.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliser_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile/entity_avatar_pinata_fertiliserpile_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick/entity_avatar_pinata_trickstick_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_avatar/entity_avatar_types_pending.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"
#include "game/entity/entity_body_types.h"
#include "game/net/net_pack_init.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_control.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cursor {

namespace {

namespace online = platform::online;
namespace fpu = ml::fpu;
using avatar::avatarInst_s;
using online::netPackInst_s;
using namespace netsync;

// The cursor's live messages (261 to 307 come to its handler).
constexpr uint32_t kFirstMsg = 261;
constexpr uint32_t kLastMsg = 307;
constexpr uint32_t kMsgMarkerReset = 263;
constexpr uint32_t kMsgSelectRequest = 264;
constexpr uint32_t kMsgSelectReply = 265;
constexpr uint32_t kMsgSelect = 266;
constexpr uint32_t kMsgMarkerMode = 267;
constexpr uint32_t kMsgRotateItem = 268;
constexpr uint32_t kMsgCycleTool = 269;
constexpr uint32_t kMsgTargetListAdd = 270;
constexpr uint32_t kMsgIgnoreListRemove = 271;
constexpr uint32_t kMsgPickUpRequest = 272;
constexpr uint32_t kMsgPickUpReply = 273;
constexpr uint32_t kMsgPickUp = 274;
constexpr uint32_t kMsgDrop = 275;
constexpr uint32_t kMsgPlantSeedRequest = 276;
constexpr uint32_t kMsgPlantSeedReply = 277;
constexpr uint32_t kMsgPlantSeed = 278;
constexpr uint32_t kMsgPackIntoCrateRequest = 279;
constexpr uint32_t kMsgUndoPackingRequest = 280;
constexpr uint32_t kMsgPlaceRequest = 281;
constexpr uint32_t kMsgPlaceReply = 282;
constexpr uint32_t kMsgDropUnpackedItemRequest = 283;
constexpr uint32_t kMsgUnpackCrateRequest = 284;
constexpr uint32_t kMsgUnpackCrateReply = 285;
constexpr uint32_t kMsgUnpackItemRequest = 286;
constexpr uint32_t kMsgUnpackItemReply = 287;
constexpr uint32_t kMsgFinishUnpackingRequest = 288;
constexpr uint32_t kMsgFinishUnpackingReply = 289;
constexpr uint32_t kMsgUndoUnpackRequest = 290;
constexpr uint32_t kMsgUndoUnpackReply = 291;
constexpr uint32_t kMsgClearUnpackedRequest = 293;
constexpr uint32_t kMsgClearUnpackedReply = 294;
constexpr uint32_t kMsgAck = 295;
constexpr uint32_t kMsgCursorLocks = 296;
constexpr uint32_t kMsgFertiliserPileRequest = 297;
constexpr uint32_t kMsgFertiliserPileReply = 298;
constexpr uint32_t kMsgToolAction = 299;
constexpr uint32_t kMsgBagUseRequest = 300;
constexpr uint32_t kMsgBagUseReply = 301;
constexpr uint32_t kMsgBagCallout = 302;
constexpr uint32_t kMsgSpadePos = 303;
constexpr uint32_t kMsgSpadeEvent = 304;
constexpr uint32_t kMsgSparkleOrCloseTool = 305;
constexpr uint32_t kMsgAreaAction = 306;

// The ids the original's jump table covers: 262 to 306.
constexpr uint32_t kFirstTableMsg = 262;
constexpr uint32_t kTableMsgs = 44;

// The bag callout goes on channel 2.
constexpr uint32_t kBagCalloutChannel = 2;

// The cursor's packs (0x83DBD5DC, netPackInst_s of 16 bytes each): the create pack (4 entries: the position's bit, the
// control scheme, whether it is a couch cursor and the cookie cutter's state), the update pack (5: the mode, the tool,
// whether the tool has an avatar, the position's bit and whether it is still) and the tool pack (1: the tool avatar's
// argument).
struct CursorPacks {
  netPackInst_s create;
  netPackInst_s update;
  netPackInst_s tool;
};

CursorPacks& Packs() {
  static CursorPacks packs{};
  return packs;
}

// The cursor of an object of the cursor class.
cursorInst_s* AsCursor(obj::objInst_s* inst) {
  return reinterpret_cast<cursorInst_s*>(inst);
}

const cursorInst_s* AsCursor(const obj::objInst_s* inst) {
  return reinterpret_cast<const cursorInst_s*>(inst);
}

// The dirty flag the owning box sets while its pad's flags 0x104 are up (objNetSyncInst_s.actualDirtyFlags, the
// cursor's +88).
constexpr uint32_t kDirtyPadFlags = 0x100000;
constexpr uint32_t kPadFlagsSynced = 0x104;

// The tool kinds whose level goes with the update.
bool ToolKindWithLevel(int32_t kind) {
  return kind == 4 || kind == 3;
}

// Whether the cursor's move this tick is zero.
bool IsStill(const cursorInst_s* cursor) {
  return cursor->positionDelta.x == 0.0f && cursor->positionDelta.y == 0.0f && cursor->positionDelta.z == 0.0f;
}

// The objparams the cursor's create message names (0x820E8988).
constexpr char kCursorObjParams[] = "aid_objparams_pinata_scenecontrol_cursor";

// The cursor's mode while hidden (another box's cursor follows it).
constexpr int32_t kModeHidden = 6;

}  // namespace

// cursorNetSyncInit(): the cursor packs set up on their entries and the cursor's messages (261 to 307) given their
// handler.
void cursorNetSyncInit() {
  CursorPacks& packs = Packs();
  net::InitPack(&packs.create, online::netPackGetCursorEntries(online::netPackCursorEntries::kCreate), 4);
  net::InitPack(&packs.update, online::netPackGetCursorEntries(online::netPackCursorEntries::kUpdate), 5);
  net::InitPack(&packs.tool, online::netPackGetCursorEntries(online::netPackCursorEntries::kTool), 1);
  // The inbox passes the sender's address and the context too; the handler reads neither. The cursor names the sender
  // and the message bytes with its own platform::online records.
  auto handler = [](live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset, [[maybe_unused]] const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) -> uint32_t {
    return cursorNetSync_meMsgHandler(reinterpret_cast<online::liveSessionUser_s*>(sender), reinterpret_cast<online::liveMsg_s*>(const_cast<uint8_t*>(msg)), offset);
  };
  live::liveMsgsInboxRegisterHandler(handler, kFirstMsg, kLastMsg, 1, nullptr);
}
DETIP_NATIVE(sub_822E1088, cursorNetSyncInit);

// cursorNetSyncGetCreateParamsSize(params): the bytes of the create params (680 on the guest).
uint32_t cursorNetSyncGetCreateParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(cursorNetSyncCreateParams_s));
}
DETIP_NATIVE(sub_822E1AA0, cursorNetSyncGetCreateParamsSize);

// cursorNetSyncGetCreateSize(inst): the bits of the create data: the create pack, the point count and, per point, 15
// bits and a session key, twice.
uint32_t cursorNetSyncGetCreateSize(const obj::objInst_s* inst) {
  const cursorInst_s* cursor = AsCursor(inst);
  const uint32_t points = cursor->area.count;
  const uint32_t perPoints = points * 16 - points + FirstEntryBits(KeyPack());
  return perPoints * 2 + PackBits(PinataPack(kVertexCountPack)) + PackBits(&Packs().create);
}
DETIP_NATIVE(sub_822E1AA8, cursorNetSyncGetCreateSize);

// cursorNetSyncGetUpdateSize(inst): the bits of the update data: the update pack, the tool pack with a tool avatar, the
// tool level for tool kinds 3 and 4, and 30 for the move when it is not zero.
uint32_t cursorNetSyncGetUpdateSize(const obj::objInst_s* inst) {
  const cursorInst_s* cursor = AsCursor(inst);
  uint32_t size = PackBits(&Packs().update);
  const cursorTool_s* tool = cursor->tool;
  if (tool != nullptr && tool->avatar != nullptr) {
    size += PackBits(&Packs().tool);
  }
  const int32_t kind = cursor->openKind;
  if (kind == 4 || kind == 3) {
    size += FirstEntryBits(PinataPack(kToolLevelPack));
  }
  if (!IsStill(cursor)) {
    return size + 30;
  }
  return size;
}
DETIP_NATIVE(sub_822E2090, cursorNetSyncGetUpdateSize);

// cursorNetSyncGetToolActionParamsSize(params) (the stage 1 name; the update set's params size): the bytes of the
// update params (72 on the guest).
uint32_t cursorNetSyncGetToolActionParamsSize([[maybe_unused]] const obj::objNetSyncCreateParams_s* params) {
  return static_cast<uint32_t>(sizeof(cursorNetSyncUpdateParams_s));
}
DETIP_NATIVE(sub_822E2118, cursorNetSyncGetToolActionParamsSize);

// cursorNetSyncCompressCursorAndSceneTo(buffer, cursor, bit): the cursor's session key packed at bit 0 (bit is not
// read). Returns its bits.
uint32_t cursorNetSyncCompressCursorAndSceneTo(uint8_t* buffer, cursorInst_s* cursor, [[maybe_unused]] uint32_t bit) {
  const uint32_t key = KeyWord(cursor->sessionKey);
  CompressTo(KeyPack(), buffer, &key, 0u, 0u);
  return FirstEntryBits(KeyPack());
}
DETIP_NATIVE(sub_822E3DB8, cursorNetSyncCompressCursorAndSceneTo);

// cursorNetSyncCompressCursorAndSceneFrom(buffer, bit, cursor): the session key read at bit 0 (bit is not read) and the
// active scene's cursor of that key put in *cursor (null without an active scene). Returns the bits read.
uint32_t cursorNetSyncCompressCursorAndSceneFrom(const uint8_t* buffer, [[maybe_unused]] uint32_t bit, cursorInst_s** cursor) {
  uint8_t key = 0;
  const uint32_t bits = net::netPackCommonCompressSessionKeyFrom(buffer, &key, 0u);
  app::appScene_s* scene = ActiveScene();
  if (scene == nullptr) {
    *cursor = nullptr;
    return bits;
  }
  *cursor = cursorMainGetCursor(util::SceneCursors(scene), key);
  return bits;
}
DETIP_NATIVE(sub_822E3E10, cursorNetSyncCompressCursorAndSceneFrom);

// cursorNetSyncInstTick(cursor): the owning box flags the cursor dirty while its pad's flags 0x104 are up; on another
// box the pad's current sticks are cleared when the cursor is nearer the second tracked point than the first.
void cursorNetSyncInstTick(cursorInst_s* cursor) {
  if (util::IsLocal(cursor)) {
    if ((pad::padInfoGetFlags(cursor->controls->pad) & kPadFlagsSynced) != 0) {
      obj::objNetSyncInst_s& netsync = cursor->base.objInstance._netsync;
      netsync.actualDirtyFlags |= kDirtyPadFlags;
    }
    return;
  }
  const ml::mlVec first = cursor->netPointA;
  const ml::mlVec second = cursor->netPointB;
  const float toFirst = DistanceSq(cursor->position, first);
  const float toSecond = DistanceSq(cursor->position, second);
  if (!(toSecond < toFirst)) {
    return;
  }
  float* sticks = pad::padInfoGetCurrentFrameSticks(cursor->controls->pad);
  sticks[0] = 0.0f;
  sticks[1] = 0.0f;
}
DETIP_NATIVE(sub_822E1180, cursorNetSyncInstTick);

// cursorNetSyncSendIgnoreListRemove(cursor, gameId): the cursor and a game id taken off its ignore list sent to the
// session's group (271), when the cursor is in the active scene. Retail quirk: the session is sent to without a test.
void cursorNetSyncSendIgnoreListRemove(cursorInst_s* cursor, const obj::gameIdComplete_s* gameId) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, cursor);
  PackGameId(buffer, gameId, bits);
  online::liveSessionGroupSendMessage(online::liveSessionsGetByKey(0u), 2u, 0xFFFFFFFFu, 1u, kMsgIgnoreListRemove, kChannel, 0u, buffer, bits + kGameIdBits, 0u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E1290, cursorNetSyncSendIgnoreListRemove);

// cursorNetSyncSendCycleTool(cursor, forward): the cursor and the way it cycles its tools sent to every member (269),
// when the cursor is in the active scene.
void cursorNetSyncSendCycleTool(cursorInst_s* cursor, uint32_t forward) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(0u);
  const uint32_t bits = PackCursor(buffer, cursor);
  SendToMembers(kMsgCycleTool, buffer, PackBool(buffer, forward, bits) + bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E1398, cursorNetSyncSendCycleTool);

// cursorNetSyncPackCreate(inst, buffer, pos): the create data written at *pos, which moves past it: the cursor's session
// key, the session key of the ui's user (-1 for none), its position, the create pack (the control scheme, whether it is
// a couch cursor, the cookie cutter's state), the area's point count and each point.
void cursorNetSyncPackCreate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* pos) {
  cursorInst_s* cursor = AsCursor(inst);
  const netPackInst_s* create = &Packs().create;
  uint32_t word = KeyWord(cursor->sessionKey);
  CompressTo(KeyPack(), buffer, &word, 0u, *pos);
  const uint32_t afterKey = FirstEntryBits(KeyPack()) + *pos;
  *pos = afterKey;
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  uint32_t userKey = 0xFFFFFFFFu;
  if (live::liveUserGroupIsUserSet(user) != 0) {
    userKey = live::liveUserGroupGetSessionKey(user, 0u);
  }
  word = KeyWord(static_cast<int8_t>(userKey));
  CompressTo(KeyPack(), buffer, &word, 0u, afterKey);
  *pos += FirstEntryBits(KeyPack());
  ml::mlNetPosXZCompressTo(buffer, &cursor->position, EntryBit(create, 0) + *pos, cursor->base.scene, 0);
  word = cursor->controls != nullptr ? cursor->controls->type : 0u;
  CompressTo(create, buffer, &word, 1u, *pos);
  word = cursor->couch != 0 ? 1u : 0u;
  CompressTo(create, buffer, &word, 2u, *pos);
  CompressTo(create, buffer, &cursor->cutterState, 3u, *pos);
  const uint32_t afterCreate = *pos + PackBits(create);
  *pos = afterCreate;
  word = cursor->area.count;
  CompressTo(PinataPack(kVertexCountPack), buffer, &word, 0u, afterCreate);
  *pos += PackBits(PinataPack(kVertexCountPack));
  for (uint32_t point = 0; point < cursor->area.count; ++point) {
    const uint32_t bits = ml::mlNetPosXZCompressTo(buffer, &cursor->area.vertices[point].pos, *pos, cursor->base.scene, 0);
    *pos += bits;
  }
}
DETIP_NATIVE(sub_822E1538, cursorNetSyncPackCreate);

// cursorNetSyncUnpackCreate(inst, params, buffer, pos): the create data read at *pos into the create params, positions
// in the scene of the app scene id the params name.
void cursorNetSyncUnpackCreate([[maybe_unused]] obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos) {
  cursorNetSyncCreateParams_s* create = reinterpret_cast<cursorNetSyncCreateParams_s*>(params);
  const netPackInst_s* pack = &Packs().create;
  app::appScene_s* scene = appSceneGetSceneInState(create->base.sceneId);
  *pos += net::netPackCommonCompressSessionKeyFrom(buffer, &create->sessionKey, *pos);
  const uint32_t afterKeys = net::netPackCommonCompressSessionKeyFrom(buffer, &create->playerKey, *pos) + *pos;
  *pos = afterKeys;
  ml::mlNetPosXZCompressFrom(buffer, &create->position, EntryBit(pack, 0) + afterKeys, scene, 0);
  CompressFrom(pack, buffer, &create->controlsType, 1u, *pos);
  CompressFrom(pack, buffer, &create->couch, 2u, *pos);
  CompressFrom(pack, buffer, &create->cutterState, 3u, *pos);
  const uint32_t afterCreate = *pos + PackBits(pack);
  *pos = afterCreate;
  CompressFrom(PinataPack(kVertexCountPack), buffer, &create->vertexCount, 0u, afterCreate);
  *pos += PackBits(PinataPack(kVertexCountPack));
  for (uint32_t point = 0; point < create->vertexCount; ++point) {
    const uint32_t bits = ml::mlNetPosXZCompressFrom(buffer, &create->vertices[point], *pos, scene, 0);
    *pos += bits;
  }
}
DETIP_NATIVE(sub_822E1728, cursorNetSyncUnpackCreate);

// cursorNetSyncExecuteCreate(inst, params): another box's cursor made from its create params: the cursor's objparams,
// whether it is a couch cursor, its owner and player (a couch cursor's cookie cutter set up), its positions, parts and
// control scheme, and its area's points. Returns the cursor, null when it could not be made.
obj::objInst_s* cursorNetSyncExecuteCreate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  cursorNetSyncCreateParams_s* create = reinterpret_cast<cursorNetSyncCreateParams_s*>(params);
  app::appScene_s* scene = appSceneGetSceneInState(create->base.sceneId);
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag(kCursorObjParams, aid);
  std::memcpy(create->base.objParamsAid, aid, sizeof(aid));
  cursorInst_s* cursor = reinterpret_cast<cursorInst_s*>(scene::_sceneControlNetSyncCreateExecute(inst, params));
  if (cursor == nullptr) {
    return nullptr;
  }
  cursor->couch = create->couch;
  cursorInstSetOwner(cursor, scene, create->sessionKey);
  cursor->playerKey = static_cast<int8_t>(create->playerKey);
  if (cursor->couch != 0) {
    // The cookie cutter's state goes to the parameters' word at +1300 (cursorParams_s names it playerSlot).
    cursor->params.playerSlot = static_cast<uint32_t>(create->cutterState);
    cursorCookieCutterInit(cursor);
  }
  ml::mlVec* const copies[] = {&cursor->position, &cursor->destination, &cursor->drawPos, &cursor->start};
  for (ml::mlVec* copy : copies) {
    *copy = create->position;
  }
  cursorInstInitParts(cursor, scene);
  cursor->base.scene = scene;
  cursor->params.controlsType = create->controlsType;
  for (uint32_t point = 0; point < create->vertexCount; ++point) {
    ml::mlVec* vertex = &create->vertices[point];
    vertex->y = 0.0f;
    cursorAreaPushVertex(&cursor->area, vertex, 0.0f);
  }
  cursor->base.scene = nullptr;
  return &cursor->base.objInstance;
}
DETIP_NATIVE(sub_822E18A8, cursorNetSyncExecuteCreate);

// cursorNetSyncPackUpdate(inst, buffer, pos): the update data written at *pos, which moves past it: the update pack
// (the mode, with 3 and 4 sent as 5; the tool open; whether the tool has an avatar; the position; whether the move is
// zero), the tool level for tool kinds 3 and 4, the tool avatar's argument (asked of it, 310), and the move when it is
// not zero.
void cursorNetSyncPackUpdate(obj::objInst_s* inst, uint8_t* buffer, uint32_t* pos) {
  cursorInst_s* cursor = AsCursor(inst);
  CursorPacks& packs = Packs();
  int32_t mode = cursor->mode;
  if (!(mode < 3) && !(mode > 4)) {
    mode = 5;
  }
  uint32_t word = static_cast<uint32_t>(mode);
  CompressTo(&packs.update, buffer, &word, 0u, *pos);
  CompressTo(&packs.update, buffer, &cursor->openKind, 1u, *pos);
  const cursorTool_s* tool = cursor->tool;
  avatarInst_s* toolAvatar = nullptr;
  uint32_t hasToolAvatar = 0;
  if (tool != nullptr) {
    toolAvatar = tool->avatar;
    hasToolAvatar = toolAvatar != nullptr ? 1u : 0u;
  }
  CompressTo(&packs.update, buffer, &hasToolAvatar, 2u, *pos);
  ml::mlNetPosXZCompressTo(buffer, &cursor->position, EntryBit(&packs.update, 3) + *pos, cursor->base.scene, 0);
  word = IsStill(cursor) ? 1u : 0u;
  CompressTo(&packs.update, buffer, &word, 4u, *pos);
  const uint32_t afterUpdate = *pos + PackBits(&packs.update);
  *pos = afterUpdate;
  if (ToolKindWithLevel(cursor->openKind)) {
    const uint32_t level = static_cast<uint32_t>(cursor->openSub);
    CompressTo(PinataPack(kToolLevelPack), buffer, &level, 0u, afterUpdate);
    *pos += FirstEntryBits(PinataPack(kToolLevelPack));
  }
  if (hasToolAvatar != 0) {
    cursorNetSyncToolArgMsg_s msg{};
    obj::objMsgInit(&msg.head, kMsgToolGetArg);
    msg.value = 0;
    msg.extra = 0;
    obj::objInstSendMsg(&toolAvatar->objectInstance, &msg.head);
    const uint32_t value = msg.value;
    CompressTo(&packs.tool, buffer, &value, 0u, EntryBit(&packs.tool, 0) + *pos);
    *pos += PackBits(&packs.tool);
  }
  if (word == 0) {
    const uint32_t bits = ml::mlNetPosXZCompressTo(buffer, &cursor->positionDelta, *pos, cursor->base.scene, 0);
    *pos += bits;
  }
}
DETIP_NATIVE(sub_822E1AE8, cursorNetSyncPackUpdate);

// cursorNetSyncUnpackUpdate(inst, params, buffer, pos): the update data read at *pos into the update params; a zero
// move clears the cursor's move, else the move is read into it.
void cursorNetSyncUnpackUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params, const uint8_t* buffer, uint32_t* pos) {
  cursorInst_s* cursor = AsCursor(inst);
  cursorNetSyncUpdateParams_s* update = reinterpret_cast<cursorNetSyncUpdateParams_s*>(params);
  CursorPacks& packs = Packs();
  uint32_t still = 0;
  CompressFrom(&packs.update, buffer, &update->mode, 0u, *pos);
  CompressFrom(&packs.update, buffer, &update->toolKind, 1u, *pos);
  CompressFrom(&packs.update, buffer, &update->hasToolAvatar, 2u, *pos);
  ml::mlNetPosXZCompressFrom(buffer, &update->position, EntryBit(&packs.update, 3) + *pos, cursor->base.scene, 0);
  update->unknown_2C = 0;
  CompressFrom(&packs.update, buffer, &still, 4u, *pos);
  const uint32_t afterUpdate = *pos + PackBits(&packs.update);
  *pos = afterUpdate;
  if (ToolKindWithLevel(update->toolKind)) {
    CompressFrom(PinataPack(kToolLevelPack), buffer, &update->toolLevel, 0u, afterUpdate);
    *pos += FirstEntryBits(PinataPack(kToolLevelPack));
  }
  if (update->hasToolAvatar != 0) {
    CompressFrom(&packs.tool, buffer, &update->toolArg, 0u, EntryBit(&packs.tool, 0) + *pos);
    *pos += PackBits(&packs.tool);
  }
  update->unknown_30 = 0;
  if (still != 0) {
    cursor->positionDelta = {};
    return;
  }
  const uint32_t bits = ml::mlNetPosXZCompressFrom(buffer, &cursor->positionDelta, *pos, cursor->base.scene, 0);
  *pos += bits;
}
DETIP_NATIVE(sub_822E1D38, cursorNetSyncUnpackUpdate);

// cursorNetSyncExecuteUpdate(inst, params): another box's cursor updated: its position dead reckoned; a changed tool (or
// tool level) opened at the player's level for it, else the hidden mode followed; the tool avatar given its argument
// (311). Returns the cursor, null for a cursor out of a scene.
obj::objInst_s* cursorNetSyncExecuteUpdate(obj::objInst_s* inst, obj::objNetSyncCreateParams_s* params) {
  cursorInst_s* cursor = AsCursor(inst);
  cursorNetSyncUpdateParams_s* update = reinterpret_cast<cursorNetSyncUpdateParams_s*>(params);
  if (cursor->base.scene == nullptr) {
    return nullptr;
  }
  net::netDeadReckoningUpdate(reinterpret_cast<net::netDeadReckoningInst_s*>(&cursor->start), &update->position, &cursor->position, &cursor->positionDelta);
  const int32_t kind = update->toolKind;
  bool toolChanged = cursor->openKind != kind;
  if (!toolChanged && ToolKindWithLevel(kind)) {
    toolChanged = cursor->openSub != update->toolLevel;
  }
  if (toolChanged && cursor->mode != kModeHidden) {
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    if (player != nullptr) {
      uint32_t level;
      if (kind == 4 || kind == 3) {
        level = static_cast<uint32_t>(update->toolLevel);
      } else {
        level = player::playerGetToolLevel(player, kind, static_cast<uint32_t>(cursor->couch));
        if (static_cast<int32_t>(level) < 1) {
          level = 1;
        }
      }
      cursorInstOpenToolEx(cursor, static_cast<uint32_t>(update->toolKind), level, 1u, nullptr, 0u);
    }
  } else {
    const int32_t mode = cursor->mode;
    const int32_t wanted = update->mode;
    if (mode != wanted) {
      if (mode != kModeHidden && wanted == kModeHidden) {
        update->mode = kModeHidden;
        cursor_meSetCursorMode(cursor, static_cast<uint32_t>(kModeHidden), 0u);
      }
      if (cursor->mode == kModeHidden && update->mode != kModeHidden) {
        cursor_meSetCursorMode(cursor, 0u, 0u);
      }
    }
  }
  if (update->hasToolAvatar != 0) {
    const cursorTool_s* tool = cursor->tool;
    if (tool != nullptr) {
      const uint32_t arg = update->toolArg;
      if (arg != 0) {
        avatarInst_s* toolAvatar = tool->avatar;
        if (toolAvatar != nullptr) {
          cursorNetSyncToolArgMsg_s msg{};
          obj::objMsgInit(&msg.head, kMsgToolSetArg);
          msg.value = arg;
          msg.extra = 0;
          obj::objInstSendMsg(&toolAvatar->objectInstance, &msg.head);
        }
      }
    }
  }
  return &cursor->base.objInstance;
}
DETIP_NATIVE(sub_822E1EE8, cursorNetSyncExecuteUpdate);

// cursorNetSyncSendCursorLocks(cursor, locked, avatar): the cursor, whether it locks and the avatar it locks on (when it
// does and there is one) sent to the cursor's box (296), when the cursor is in the active scene.
void cursorNetSyncSendCursorLocks(cursorInst_s* cursor, uint32_t locked, avatarInst_s* avatar) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  uint32_t bits = PackCursor(buffer, cursor);
  bits += PackBool(buffer, locked, bits);
  if (locked != 0 && avatar != nullptr) {
    PackGameId(buffer, &avatar->objectInstance._id.complete, bits);
    bits += kGameIdBits;
  }
  SendToMember(cursor->sessionKey, kMsgCursorLocks, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E2C50, cursorNetSyncSendCursorLocks);

// cursorNetSync_meHandleCursorLocks(cursor, buffer, offset): the host's lock answer: unlocked ends the cursor's lock;
// locked starts it, and with an avatar the cursor moves to the avatar's cylinder and the avatar is sent to the host at
// the position of the avatar the cursor points with (the partner's for a couch cursor).
void cursorNetSync_meHandleCursorLocks(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  const uint32_t bit = UnpackBool(buffer, &flag, offset) + offset;
  if (flag == 0) {
    if (cursor->locks.locked != 0) {
      const int32_t count = cursor->holdCount;
      cursor->locks.locked = 0;
      cursor->holdCount = count - 1;
    }
    return;
  }
  const uint32_t avatarBit = UnpackBool(buffer, &flag, bit) + bit;
  if (flag != 0) {
    UnpackGameId(buffer, &gameId, avatarBit);
    avatarInst_s* avatar = FindOwner(&gameId);
    if (avatar != nullptr) {
      float radius = 0.0f;
      ml::mlVec pos{};
      avatar::avatarExtentGetAnimatedCylinderRadiusAndPosition(avatar, &radius, &pos);
      cursorInstSetPosAndRot(cursor, &pos, nullptr, 0u);
      const cursorCamera_s* camera = cursor->couch != 0 ? cursorInstGetPartnerCursor(cursor)->camera.get() : cursor->camera.get();
      avatar::avatarPosGet(cursorCameraGetAvatar(camera), &pos);
      pinataactor::pinataactorNetSyncSendPosToHost(avatar, &pos);
    }
  }
  if (cursor->locks.locked == 0) {
    const int32_t count = cursor->holdCount;
    cursor->locks.locked = 1;
    cursor->holdCount = count + 1;
  }
}
DETIP_NATIVE(sub_822E2E00, cursorNetSync_meHandleCursorLocks);

namespace {

// The tool actions cursorNetSyncSendToolAction sends.
constexpr int32_t kActionSpadeHit = 0;
constexpr int32_t kActionSpadeTap = 1;       // a tap, with a flick when the target is a sweet
constexpr int32_t kActionSpadeWhack = 2;
constexpr int32_t kActionSpadeDig = 3;       // with the depth, sent scaled by 100
constexpr int32_t kActionSpadeFill = 4;
constexpr int32_t kActionSpadeDigTarget = 5;
constexpr int32_t kActionSpadeFillTarget = 6;
constexpr int32_t kActionTrickImpact = 7;
constexpr int32_t kActionTrickLearn = 8;
constexpr int32_t kActionTrickFirst = 9;
constexpr int32_t kActionTrickSecond = 10;
constexpr int32_t kActionPour = 11;          // the fertiliser's pour, or the bag's with its two values
constexpr int32_t kActionPacketPour = 12;    // to a position, along the way from the cursor's
constexpr int32_t kActionPacketUnpour = 13;

// The tag classes a tap flicks.
constexpr uint32_t kClassSweet = 35;
constexpr uint32_t kClassSweetOther = 21;

constexpr uint32_t kImpactTrickStick = 9;

constexpr float kActionScale = 100.0f;                            // 0x8215C72C

bool IsSweetClass(const avatarInst_s* avatar) {
  return avatar->_pinata.tagClass == kClassSweet || avatar->_pinata.tagClass == kClassSweetOther;
}

// The avatar of the cursor's tool, read afresh each time as the original does.
avatarInst_s* ToolAvatarOf(const cursorInst_s* cursor) {
  return cursor->tool->avatar;
}

template <typename Part>
Part* PartOf(avatarInst_s* avatar) {
  return entity::avatar_support::EntityPartOf<Part>(avatar);
}

// The garden of a tool avatar (its juice's).
garden::gardenMain_s* GardenOf(avatarInst_s* avatar) {
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.garden;
}

using PacketStepFunc = void (*)(avatarInst_s* packet);

// The packet's pour or unpour (`step`) at every packet target area from pos to end: the way split in whole steps (at
// least one), the packet's target set at pos before each step and pos moved on after it.
void PacketWalk(const cursorInst_s* cursor, ml::mlVec* pos, const ml::mlVec* end, PacketStepFunc step) {
  const ml::mlVec way = *end - *pos;
  const float spacing = PartOf<entity::entityAvatarPinataPacketInst_s>(ToolAvatarOf(cursor))->targetArea;
  const float steps = std::max(Length(way) / spacing, 1.0f);  // a NaN keeps the quotient
  int32_t count = fpu::ConvertToInt32TowardZero(steps);
  const ml::mlVec stride = way * (1.0f / static_cast<float>(count));
  if (!(count > 0)) {
    return;
  }
  do {
    entity::entityAvatarPinataPacketSetTargetEx(ToolAvatarOf(cursor), pos, 1u);
    step(ToolAvatarOf(cursor));
    --count;
    *pos += stride;
  } while (count != 0);
}

// The bag callout every box plays (0x83EA04C0): its runtime with the bag's rotation.
avatar::dbOpCodeRunTime_s& BagCalloutRunTime() {
  static avatar::dbOpCodeRunTime_s runTime{};
  return runTime;
}

}  // namespace

// cursorNetSyncSendToolAction(cursor, action, target, pos, data, a, b): a tool action sent to the host (299), when the
// cursor is in the active scene: the target's game id or the position, the action, then by action: a flick of a sweet
// target (action 1, data the flick's direction), the depth scaled by 100 (action 3, data a float), a position (actions
// 12 and 13, data the end of the pour), and for action 11 with a bag tool the two values.
void cursorNetSyncSendToolAction(cursorInst_s* cursor, int32_t action, avatarInst_s* target, const ml::mlVec* pos, const void* data, uint32_t a, uint32_t b) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  const netPackInst_s* actionPack = PinataPack(kToolActionPack);
  uint32_t bits = PackCursor(buffer, cursor);
  bits += PackBool(buffer, target != nullptr ? 1u : 0u, bits);
  if (target != nullptr) {
    PackGameId(buffer, &target->objectInstance._id.complete, bits);
    bits += kGameIdBits;
  } else {
    bits += ml::mlNetPosCompressTo(buffer, pos, bits, cursor->base.scene, 0);
  }
  uint32_t word = static_cast<uint32_t>(action);
  CompressTo(actionPack, buffer, &word, 0u, bits);
  bits += PackBits(actionPack);
  bool withValues = false;
  if (target != nullptr && IsSweetClass(target) && action == kActionSpadeTap) {
    ml::mlVec velocity{};
    support::meGetFlickVelocity(target, ToolAvatarOf(cursor), static_cast<const ml::mlVec*>(data), &velocity, &word);
    bits += net::netPackPinataCompressAvatarMoveVecTo(buffer, &velocity, bits);
    bits += PackBool(buffer, word, bits);
  } else if (action == kActionSpadeDig) {
    const float scaled = *static_cast<const float*>(data) * kActionScale;
    word = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(scaled));  // the low word of the 64 bit conversion
    CompressTo(PinataPack(kToolActionScalePack), buffer, &word, 0u, bits);
    bits += PackBits(PinataPack(kToolActionScalePack));
  } else {
    if (action == kActionPacketPour || action == kActionPacketUnpour) {
      bits += ml::mlNetPosCompressTo(buffer, static_cast<const ml::mlVec*>(data), bits, cursor->base.scene, 0);
    }
    withValues = action == kActionPour && cursor->tool->type == kCursorToolBag;
  }
  bits += PackBool(buffer, withValues ? 1u : 0u, bits);
  if (withValues) {
    const netPackInst_s* valuePack = PinataPack(kToolActionValuePack);
    word = a;
    CompressTo(valuePack, buffer, &word, 0u, bits);
    word = b;
    bits += PackBits(valuePack);
    CompressTo(valuePack, buffer, &word, 0u, bits);
    bits += PackBits(valuePack);
  }
  SendToHost(kMsgToolAction, buffer, bits);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E2F28, cursorNetSyncSendToolAction);

// cursorNetSync_meHandleCursorToolAction(cursor, buffer, offset): on the host, a tool action another box sent (299),
// done with that box's cursor here. The message holds a target avatar (one in a scene and not being deleted, else
// nothing is done) or a position, the action, its data (a flick for a tap on a sweet, the depth for a dig, the end of a
// packet's pour) and two values for the bag. The cursor moves to the target or the position (not for a packet's pour),
// and the action runs on the tool avatar when the cursor's tool is the type it needs.
void cursorNetSync_meHandleCursorToolAction(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t firstValue = 0;
  uint32_t secondValue = 0;
  uint32_t flickWord = 1;
  uint32_t word = 0;
  obj::gameIdComplete_s gameId{};
  ml::mlVec pos{};
  ml::mlVec data{};  // the flick's move, or the end of a packet's pour
  float depth = 0.0f;
  avatarInst_s* target = nullptr;
  bool flicked = false;
  uint32_t flickFlag = 1;

  uint32_t bits = UnpackBool(buffer, &word, offset) + offset;
  if (word != 0) {
    UnpackGameId(buffer, &gameId, bits);
    target = FindOwner(&gameId);
    bits += kGameIdBits;
    if (target == nullptr || target->scene == nullptr || avatar::IsBeingDeleted(target)) {
      return;
    }
  } else {
    bits += ml::mlNetPosCompressFrom(buffer, &pos, bits, cursor->base.scene, 0);
  }
  const netPackInst_s* actionPack = PinataPack(kToolActionPack);
  CompressFrom(actionPack, buffer, &word, 0u, bits);
  bits += PackBits(actionPack);
  const int32_t action = static_cast<int32_t>(word);
  if (action == kActionSpadeTap) {
    if (target != nullptr && IsSweetClass(target)) {
      bits += net::netPackPinataCompressAvatarMoveVecFrom(buffer, &data, bits);
      const uint32_t flagBits = UnpackBool(buffer, &flickWord, bits);
      flickFlag = flickWord;
      flicked = true;
      bits += flagBits;
    }
  } else if (action == kActionSpadeDig) {
    const netPackInst_s* scalePack = PinataPack(kToolActionScalePack);
    CompressFrom(scalePack, buffer, &word, 0u, bits);
    const uint32_t scaled = word;
    bits += PackBits(scalePack);
    depth = static_cast<float>(scaled) * 0.01f;
  } else if (action == kActionPacketPour || action == kActionPacketUnpour) {
    bits += ml::mlNetPosCompressFrom(buffer, &data, bits, cursor->base.scene, 0);
  }
  bits += UnpackBool(buffer, &word, bits);
  if (word != 0) {
    const netPackInst_s* valuePack = PinataPack(kToolActionValuePack);
    CompressFrom(valuePack, buffer, &firstValue, 0u, bits);
    CompressFrom(valuePack, buffer, &secondValue, 0u, PackBits(valuePack) + bits);
  }

  // A target only counts while the tool avatar is in a scene and the target is not being deleted. Retail reads the
  // tool avatar's scene without testing the avatar, and the tool's type without testing the tool (guest addresses 248
  // and 4, both zero); here a missing avatar counts as out of a scene and a missing tool as type 0, which no action
  // takes.
  const cursorTool_s* tool = cursor->tool;
  const bool toolInScene = tool != nullptr && tool->avatar != nullptr && tool->avatar->scene != nullptr;
  if (target != nullptr && !(toolInScene && !avatar::IsBeingDeleted(target))) {
    return;
  }
  const int32_t toolType = tool != nullptr ? tool->type : 0;
  if (target != nullptr) {
    avatar::avatarPosGet(target, &pos);
  }
  if (action != kActionPacketPour && action != kActionPacketUnpour) {
    cursorInstSetPosAndRot(cursor, &pos, nullptr, 0u);
  }

  switch (action) {
    case kActionSpadeHit:
      if (target != nullptr && toolType == kCursorToolSpade) {
        avatarInst_s* spade = ToolAvatarOf(cursor);
        entity::entityAvatarPinataSpadeInst_s* part = PartOf<entity::entityAvatarPinataSpadeInst_s>(spade);
        part->target = target;
        part->hitPrep.target = target;
        entity::_entityAvatarPinataSpadeSendHit(spade, 1u);
      }
      return;
    case kActionSpadeTap: {
      if (target == nullptr || toolType != kCursorToolSpade) {
        return;
      }
      support::supportPinataAvatarSweet_s* sweet = nullptr;
      const bool sweetClass = IsSweetClass(target);
      avatarInst_s* spade = ToolAvatarOf(cursor);
      entity::entityAvatarPinataSpadeInst_s* part = PartOf<entity::entityAvatarPinataSpadeInst_s>(spade);
      part->target = target;
      part->hitPrep.target = target;
      if (flicked && sweetClass) {
        sweet = static_cast<support::supportPinataAvatarSweet_s*>(support::supportPinataMsg_Send_GetSweetData(target));
        if (sweet != nullptr) {
          sweet->isGolfChip = flickFlag;
        }
      }
      entity::_entityAvatarPinataSpadeSendTap(spade, 1u, 0u);
      if (!flicked) {
        return;
      }
      if (sweet != nullptr) {
        sweet->isGolfChip = flickFlag;
      }
      entity::avatar_support::PinataAvatarOf(target)->velocity = data;
      cursorInst_s* spadeCursor = PartOf<entity::entityAvatarPinataSpadeInst_s>(ToolAvatarOf(cursor))->parentCursor;
      const uint32_t key = static_cast<uint8_t>(spadeCursor->sessionKey);
      support::supportPinataAvatarSweetNetSyncSendFlick(target, sweet, &data, key, flickFlag);
      return;
    }
    case kActionSpadeWhack:
      if (toolType == kCursorToolSpade) {
        entity::_entityAvatarPinataSpadeWhackSurface(ToolAvatarOf(cursor), &pos);
      }
      return;
    case kActionSpadeDig:
      if (toolType == kCursorToolSpade) {
        avatarInst_s* spade = ToolAvatarOf(cursor);
        entity::entityAvatarPinataSpadeInst_s* part = PartOf<entity::entityAvatarPinataSpadeInst_s>(spade);
        part->pondHole.growth = depth - part->pondHole.radius;
        entity::_entityAvatarPinataSpadeDigHole(spade, 1u, &pos);
      }
      return;
    case kActionSpadeFill:
      if (toolType == kCursorToolSpade) {
        entity::_entityAvatarPinataSpadeFillHole(ToolAvatarOf(cursor), 1u, &pos);
      }
      return;
    case kActionSpadeDigTarget:
      if (toolType == kCursorToolSpade) {
        entity::_entityAvatarPinataSpadeDigHole(ToolAvatarOf(cursor), 0u, &pos);
      }
      return;
    case kActionSpadeFillTarget:
      if (target != nullptr && toolType == kCursorToolSpade) {
        avatarInst_s* spade = ToolAvatarOf(cursor);
        entity::entityAvatarPinataSpadeInst_s* part = PartOf<entity::entityAvatarPinataSpadeInst_s>(spade);
        part->target = target;
        part->hitPrep.target = target;
        entity::_entityAvatarPinataSpadeFillHole(spade, 0u, nullptr);
      }
      return;
    case kActionTrickImpact:
      if (target != nullptr && toolType == kCursorToolTrickStick) {
        const uint32_t key = static_cast<uint8_t>(cursor->sessionKey);
        support::supportPinataMsg_Send_Impact(target, ToolAvatarOf(cursor), nullptr, 0u, kImpactTrickStick, 0u, key, cursor);
      }
      return;
    case kActionTrickLearn:
      if (target != nullptr && toolType == kCursorToolTrickStick) {
        entity::entityBodyPinataAnimalInst_s* body = entity::EntityAnimalBodyOf(actor::ActorOf(target)->body.get());
        avatarInst_s* stick = ToolAvatarOf(cursor);
        PartOf<entity::entityAvatarPinataTrickStickInst_s>(stick)->animal = target;
        entity::meSetAbilitiesDueToNewTargetOrModeChangeOrWhatever(stick);
        if (body->_tricks.learningWindowActive != 0) {
          entity::entityBodyPinataAnimalTricksLearnTrick(body, static_cast<uint8_t>(cursor->sessionKey), -1);
        }
      }
      return;
    case kActionTrickFirst:
    case kActionTrickSecond:
      if (target != nullptr && toolType == kCursorToolTrickStick) {
        // The original passes a third argument (1), which the native definition does not take.
        const int32_t trick = action == kActionTrickFirst ? entity::kTrickPrimary : entity::kTrickSecondary;
        entity::entityBodyPinataAnimalTricksRequestTrick(entity::EntityAnimalBodyOf(actor::ActorOf(target)->body.get()), trick);
      }
      return;
    case kActionPour:
      if (toolType == kCursorToolFertiliser) {
        avatarInst_s* fertiliser = ToolAvatarOf(cursor);
        entity::entityAvatarPinataFertiliserInst_s* part = PartOf<entity::entityAvatarPinataFertiliserInst_s>(fertiliser);
        support::supportPinataFertiliseArea(GardenOf(fertiliser), &part->pour, 0u, part->effectA, part->effectB, part->target, part->pourTime);
        ++part->pourCount;
      } else if (toolType == kCursorToolBag) {
        avatarInst_s* bag = ToolAvatarOf(cursor);
        const float radius = PartOf<entity::entityAvatarPinataBagInst_s>(bag)->fertiliseRadius;
        support::supportPinataFertiliseArea(GardenOf(bag), &pos, 0u, firstValue, secondValue, cursor, radius);
      }
      return;
    case kActionPacketPour:
      if (toolType == kCursorToolPacket) {
        PacketWalk(cursor, &pos, &data, entity::entityAvatarPinataPacketCreateContentsHere);
      }
      return;
    case kActionPacketUnpour:
      if (toolType == kCursorToolPacket) {
        PacketWalk(cursor, &pos, &data, entity::entityAvatarPinataPacketRemoveContentsHere);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_822E3238, cursorNetSync_meHandleCursorToolAction);

// cursorNetSyncSendBagCallout(cursor, callout, tag) (name proposed): the cursor, a count and a tag sent to every member
// (302, on channel 2), when the cursor is in the active scene.
void cursorNetSyncSendBagCallout(cursorInst_s* cursor, int32_t callout, int32_t tag) {
  if (!InActiveScene(cursor)) {
    return;
  }
  const netPackInst_s* countPack = PinataPack(kCalloutCountPack);
  const netPackInst_s* tagPack = PinataPack(kCalloutTagPack);
  uint8_t* buffer = GetDataBuffer(0u);
  uint32_t bits = PackCursor(buffer, cursor);
  uint32_t word = static_cast<uint32_t>(callout);
  CompressTo(countPack, buffer, &word, 0u, bits);
  word = static_cast<uint32_t>(tag);
  bits += PackBits(countPack);
  CompressTo(tagPack, buffer, &word, 0u, bits);
  SendToMembers(kMsgBagCallout, buffer, FirstEntryBits(tagPack) + bits, kBagCalloutChannel);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E3AE0, cursorNetSyncSendBagCallout);

// cursorNetSyncHandleBagCallout(cursor, buffer, offset) (name proposed): another box's bag callout: with a count and a
// bag tool avatar in the scene and not being deleted, the bag callout takes the bag's rotation and plays from the tag
// read. Retail quirk: the cursor's tool is read without a test.
void cursorNetSyncHandleBagCallout(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  const netPackInst_s* countPack = PinataPack(kCalloutCountPack);
  uint32_t countWord = 0;
  uint32_t tagWord = 0;
  CompressFrom(countPack, buffer, &countWord, 0u, offset);
  CompressFrom(PinataPack(kCalloutTagPack), buffer, &tagWord, 0u, PackBits(countPack) + offset);
  const int32_t count = static_cast<int32_t>(countWord);
  if (!(count > 0)) {
    return;
  }
  const cursorTool_s* tool = cursor->tool;
  avatarInst_s* avatar = tool->avatar;
  if (avatar == nullptr || tool->type != kCursorToolBag || avatar->scene == nullptr || avatar::IsBeingDeleted(avatar)) {
    return;
  }
  ml::mlRot_s pyr{};
  avatar::avatarRotGetPYR(avatar, &pyr);
  avatar::dbOpCodeRunTime_s& runTime = BagCalloutRunTime();
  runTime.flags = avatar::kRunTimeHasPYR;
  runTime.pyr = pyr;
  entity::entityAvatarPinataBag_meSetCalloutFromTag(tool->avatar, static_cast<int32_t>(tagWord));
  avatarInst_s* bag = tool->avatar;
  avatar::avatarCalloutExec(&bag->_callout, count, nullptr, &runTime, bag, bag);
}
DETIP_NATIVE(sub_822E3CC0, cursorNetSyncHandleBagCallout);

// cursorNetSyncSendSpadePos(cursor) (name proposed): the cursor and its position sent to every member (303), when the
// cursor is in the active scene.
void cursorNetSyncSendSpadePos(cursorInst_s* cursor) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  const uint32_t bits = PackCursor(buffer, cursor);
  const uint32_t total = ml::mlNetPosXZCompressTo(buffer, &cursor->position, bits, cursor->base.scene, 0) + bits;
  SendToMembers(kMsgSpadePos, buffer, total);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E3EA8, cursorNetSyncSendSpadePos);

// cursorNetSyncSendSpadeEvent(cursor) (name proposed): the cursor sent to every member (304), when the cursor is in the
// active scene.
void cursorNetSyncSendSpadeEvent(cursorInst_s* cursor) {
  if (!InActiveScene(cursor)) {
    return;
  }
  uint8_t* buffer = GetDataBuffer(1u);
  SendToMembers(kMsgSpadeEvent, buffer, PackCursor(buffer, cursor));
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_822E4048, cursorNetSyncSendSpadeEvent);

namespace {

// The marker modes that keep the tool's level in the cursor and mark the tool level 3.
constexpr uint32_t kMarkerModeKeepLevelFirst = 9;
constexpr uint32_t kMarkerModeKeepLevelLast = 10;
constexpr int32_t kToolLevelMarked = 3;

// The ability asked of a crate before its last packed item comes out again.
constexpr uint32_t kAbilityUndoPacking = 129;

// The action a rotated item's carrier runs (command 14, any trigger).
constexpr uint32_t kActionRotate = 14;
constexpr uint32_t kTriggerAny = 255;

// The flags a fertiliser pile reply and a cycled tool open their tool with.
constexpr uint32_t kOpenFertiliserFlags = 16;
constexpr uint32_t kOpenCycleFlags = 4;

// The scene type a cleared target is reported with.
constexpr uint32_t kSceneTypeNone = 29;

// The fertiliser pile modes a request finds it ready in and puts it in.
constexpr int32_t kPileModeReady = entity::kFertiliserPileModeFresh;
constexpr int32_t kPileModeInUse = entity::kFertiliserPileModePickedUp;

// Whether the cursor of a message can take it: a cursor in a scene that has a cursor block, with a marker.
bool CursorTakesMessages(const cursorInst_s* cursor) {
  if (cursor == nullptr) {
    return false;
  }
  app::appScene_s* scene = cursor->base.scene;
  return scene != nullptr && util::SceneCursors(scene) != nullptr && cursor->marker != nullptr;
}

// The cursor's crate patch up slot, the avatar slot the patch up fills.
Ptr<avatarInst_s>* PatchupSlot(cursorInst_s* cursor) {
  return &cursor->patchupData;
}

// 265, 273 and 277: the marker's processing reply: the flag read passed to the marker.
void HandleProcessingReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  UnpackBool(buffer, &flag, offset);
  cursorMarkerHandleProcessingReply(cursor->marker, flag);
}

// 267: the marker's mode from another box. Modes 9 and 10 keep the tool's level in the cursor and mark the tool level
// 3; the cursor's target is reset, the mode set and the cursor told it has no target.
void HandleMarkerMode(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  cursorMarker_s* marker = cursor->marker;
  uint32_t mode = 0;
  CompressFrom(cursorMarkerNetSyncGetModePack(), buffer, &mode, 0u, offset);
  if (mode >= kMarkerModeKeepLevelFirst && mode <= kMarkerModeKeepLevelLast) {
    cursorInst_s* owner = cursorMarkerGetCursor(marker);
    owner->openSub = owner->tool->level;
    cursorMarkerGetCursor(marker)->tool->level = kToolLevelMarked;
  }
  cursorTargetReset(cursorMarkerGetCursor(marker)->target);
  cursorMarkerSetMarkerMode(marker, mode, 0u);
  support::supportPinataMsg_Send_CursorHasNewTargetEx(cursorMarkerGetCursor(marker), nullptr, nullptr, 0u, kSceneTypeNone);
}

// 268: the item the marker's active token carries rotated: the avatar picking it up runs the rotate action. Retail
// reads the token's juice without testing the token (guest address 120, zero); a missing token does nothing here.
void HandleRotateItem(cursorInst_s* cursor) {
  cursorMarker_s* marker = cursor->marker;
  support::supportPinataActionExec_s action{};
  action.unknown_08 = 0;
  action.action = kActionRotate;
  action.unknown_04 = 0;
  action.unknown_0C = 1;
  if (marker == nullptr) {
    return;
  }
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  if (token == nullptr) {
    return;
  }
  pinatajuice::pinatajuiceInst_s* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(token->_teamData.get());
  if (juice == nullptr) {
    return;
  }
  avatarInst_s* carrier = pinatajuice::pinatajuiceGetPickingUp(juice);
  if (carrier == nullptr) {
    return;
  }
  support::meSendActionExecuteMessageWithTrigger(carrier, &action, nullptr, 0u, kTriggerAny, 0u);
}

// 269: the way another box cycles its tools: with a packet tool whose size differs, the tool is opened again at the new
// size.
void HandleCycleTool(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  cursorTool_s* tool = cursor->tool;
  if (tool == nullptr || tool->type != kCursorToolPacket) {
    return;
  }
  uint32_t word = 0;
  UnpackBool(buffer, &word, offset);
  cursorTool_s* cycled = cursor->tool;
  const uint32_t forward = word != 0 ? 1u : 0u;
  word = forward;
  if (PacketToolOf(cycled)->size == static_cast<int32_t>(forward)) {
    return;
  }
  cursorInstOpenToolEx(cycled->cursor, static_cast<uint32_t>(cycled->type), static_cast<uint32_t>(cycled->level), 1u, &word, kOpenCycleFlags);
}

// 270: an avatar put at the head of its scene's first ignore list for the cursor. Retail uses the avatar found without
// a test (and reads the list from guest address 52 without a scene); here a missing avatar or scene does nothing.
void HandleTargetListAdd(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar == nullptr || avatar->scene == nullptr) {
    return;
  }
  cursorMain_s* cursors = util::SceneCursors(avatar->scene);
  // The original passes three more words (0 and two zero floats), which the native definition does not take.
  cursorTargetListAddAvatarToHead(cursors->ignoreLists[0], avatar, cursor);
}

// 271: an avatar taken off the ignore lists of its scene's cursors.
void HandleIgnoreListRemove(const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar == nullptr) {
    return;
  }
  cursorMainRemoveAvatarFromIgnoreList(util::SceneCursors(avatar->scene), avatar);
}

// 280: on the host, a crate's last packed item taken out again when the crate allows it for the cursor's player; the
// cursor's box gets an ack either way.
void HandleUndoPackingRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* crate = FindOwner(&gameId);
  if (crate != nullptr) {
    player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
    if (support::supportPinataMsg_Send_AbilityQuery(crate, kAbilityUndoPacking, static_cast<uint32_t>(cursor->couch), player) != 0) {
      entity::entityAvatarPinataCrateStorageRemoveLast(crate);
    }
  }
  cursorMarkerNetSyncSendAck(cursor);
}

// 282: the host's answer to a place request: the marker stops waiting; granted, the placed avatar's info is shown (when
// it is found) and the crate's next item unpacked, else the access denied sound plays.
void HandlePlaceReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  cursorMarker_s* marker = cursor->marker;
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  avatarInst_s* avatar = nullptr;
  const uint32_t bit = UnpackBool(buffer, &flag, offset) + offset;
  const int32_t granted = static_cast<int32_t>(flag);
  if (granted != 0) {
    UnpackGameId(buffer, &gameId, bit);
    avatar = FindOwner(&gameId);
  }
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  if (granted == 0) {
    player::mePlayAccessDeniedSound();
    return;
  }
  if (avatar != nullptr) {
    cursorMarkerCrateShowTargetInfo(marker, avatar);
  }
  cursorMarkerCrateUnpackNext(marker);
}

// 283: on the host, an unpacked item dropped on an avatar: the accessory of the two values sent (its tag and colour) is
// bought for the avatar; when it is, the crate cashes in the marker token's credits and the marker recoils. The
// cursor's box gets an ack either way.
void HandleDropUnpackedItemRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  obj::gameIdComplete_s gameId{};
  uint32_t tag = 0;
  uint32_t colour = 0;
  uint32_t available = 0;
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* avatar = FindOwner(&gameId);
  const uint32_t afterId = offset + kGameIdBits;
  const netPackInst_s* tagPack = PinataPack(kCalloutTagPack);
  CompressFrom(tagPack, buffer, &tag, 0u, afterId);
  CompressFrom(PinataPack(kAccessoryColourPack), buffer, &colour, 0u, FirstEntryBits(tagPack) + afterId);
  if (support::supportPinataShopNetSyncPetShop_meBuyAccessory(avatar, static_cast<int32_t>(tag), colour, &available) != 0) {
    support::supportPinataCrateCashInCredits(cursor->crate, cursorMarkerGetWedge(cursor->marker, 0u));
    cursorMarkerNetSyncSendRecoil(cursor->marker, 1u);
  }
  cursorMarkerNetSyncSendAck(cursor);
}

// 291: the host's answer to an undo unpack request: granted, the item's game id is patched up into the cursor's crate
// data (cursorMarkerNetSyncTakeUnpackReply takes it once the item exists); else the unpacked items are asked to be
// cleared and the marker recoils.
void HandleUndoUnpackReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  const uint32_t bit = UnpackBool(buffer, &flag, offset) + offset;
  if (flag != 0) {
    UnpackGameId(buffer, &gameId, bit);
    game::gameIdPatchupTask_s* task = game::gameIdPatchupAddTask(&gameId, PatchupSlot(cursor), cursorMarkerNetSyncTakeUnpackReply, cursor);
    cursor->patchupTask = task;
    return;
  }
  // The original leaves the bit after the flag in a third register, which the request does not read.
  cursorMarkerNetSyncRequestClearUnpacked(cursor->marker, cursor->crate);
  cursorMarkerRecoil(cursor->marker, 1u, 0u);
}

// 294: the host cleared the unpacked items: the marker recoils and stops waiting, and the cursor forgets its crate.
void HandleClearUnpackedReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  cursorMarker_s* marker = cursor->marker;
  obj::gameIdComplete_s gameId{};
  UnpackGameId(buffer, &gameId, offset);
  FindOwner(&gameId);
  cursorMarkerRecoil(marker, 1u, 0u);
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  cursor->crate = nullptr;
  cursor->patchupData = nullptr;
  cursor->patchupTask = nullptr;
}

// 297: on the host, a fertiliser pile asked for: granted when the pile is ready and the cursor's player has
// permissions, which picks the pile up; the reply carries the tool level the pile's stats give. Retail reads a missing
// pile's stats and a missing stats unit's level from guest addresses 2468 and 840 (zero); here both give level 0.
void HandleFertiliserPileRequest(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t granted = 0;
  obj::gameIdComplete_s gameId{};
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  UnpackGameId(buffer, &gameId, offset);
  avatarInst_s* pile = FindOwner(&gameId);
  uint32_t item = 0;
  if (pile != nullptr) {
    granted = PartOf<entity::entityAvatarPinataFertiliserPileInst_s>(pile)->mode == kPileModeReady ? 1u : 0u;
    if (granted != 0 && player != nullptr && player->permissions != 0) {
      entity::entityAvatarPinataFertiliserPileSetMode(pile, kPileModeInUse, cursor);
    } else {
      granted = 0;
    }
    const stats::statsManagerUnit_s* unit = entity::avatar_support::PinataAvatarOf(pile)->juice.statsUnit;
    if (unit != nullptr) {
      item = static_cast<uint32_t>(stats::StatsAs<stats::statsAvatarFertiliserPile_s>(unit->common.get())->fertiliserToolLevel);
    }
  }
  cursorMarkerNetSyncSendFertiliserPileUseReply(cursor, granted, item);
}

// 298: the host's answer to a fertiliser pile request: the marker stops waiting and, granted, the fertiliser opens at
// the level sent.
void HandleFertiliserPileReply(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  uint32_t level = 0;
  const uint32_t bits = UnpackBool(buffer, &flag, offset);
  CompressFrom(PinataPack(kToolLevelPack), buffer, &level, 0u, bits + offset);
  cursorMarkerSetWaitingForLiveReply(cursor->marker, 0u, 0u);
  if (flag == 0) {
    return;
  }
  const uint32_t open[4] = {0u, 0u, 0u, 1u};
  cursorInstOpenToolEx(cursor, static_cast<uint32_t>(kCursorToolFertiliser), level, 1u, open, kOpenFertiliserFlags);
}

// 303: another box's spade position pushed onto the cursor's area.
void HandleSpadePos(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  ml::mlVec pos{};
  ml::mlNetPosXZCompressFrom(buffer, &pos, offset, cursor->base.scene, 0);
  cursorAreaPushVertex(&cursor->area, &pos, 0.0f);
}

// 305: without the flag, the cookie cutter's cells spawned round the avatar sent (at its interaction position and
// radius); with it, the cursor's tool closed.
void HandleSparkleOrCloseTool(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t flag = 0;
  obj::gameIdComplete_s gameId{};
  const uint32_t bit = UnpackBool(buffer, &flag, offset) + offset;
  if (flag != 0) {
    cursorInstCloseTool(cursor);
    return;
  }
  UnpackGameId(buffer, &gameId, bit);
  avatarInst_s* avatar = FindOwner(&gameId);
  if (avatar == nullptr) {
    return;
  }
  ml::mlVec pos{};
  float radius = 0.0f;
  support::supportPinataAvatarGetInteractPosAndRadius(avatar, &pos, &radius, 1u);
  cursorCookieCutterSpawnCells(cursor, &pos, radius);
}

// 306: another box's area action applied to the cursor's area, which is then cleared.
void HandleAreaAction(cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  uint32_t command = 0;
  uint32_t ability = 0;
  net::netPackPinataCompressActionCommandAndAbilityFrom(buffer, &command, &ability, offset);
  cursorAreaApplyRemoteAction(&cursor->area, command);
  cursorAreaClear(&cursor->area);
}

// One cursor message to its handler. Returns what a pick up (274) or drop (275) handler returned, 0 for the others.
uint32_t DispatchCursorMsg(online::liveSessionUser_s* sender, uint32_t msgId, cursorInst_s* cursor, const uint8_t* buffer, uint32_t offset) {
  switch (msgId) {
    case kMsgMarkerReset:
      cursorMarkerNetSyncHandleMarkerReset(cursor->marker, buffer, offset);
      break;
    case kMsgSelectRequest:
      cursorMarkerNetSyncHandleSelectRequest(cursor, buffer, offset);
      break;
    case kMsgSelectReply:
    case kMsgPickUpReply:
    case kMsgPlantSeedReply:
      HandleProcessingReply(cursor, buffer, offset);
      break;
    case kMsgSelect:
      cursorMarkerNetSyncHandleSelect(cursor, buffer, offset);
      break;
    case kMsgMarkerMode:
      HandleMarkerMode(cursor, buffer, offset);
      break;
    case kMsgRotateItem:
      HandleRotateItem(cursor);
      break;
    case kMsgCycleTool:
      HandleCycleTool(cursor, buffer, offset);
      break;
    case kMsgTargetListAdd:
      HandleTargetListAdd(cursor, buffer, offset);
      break;
    case kMsgIgnoreListRemove:
      HandleIgnoreListRemove(buffer, offset);
      break;
    case kMsgPickUpRequest:
      cursorMarkerNetSyncHandlePickUpRequest(cursor, buffer, offset);
      break;
    case kMsgPickUp:
      return cursorMarkerNetSyncHandlePickUp(cursor->marker, buffer, offset);
    case kMsgDrop:
      return cursorMarkerNetSyncHandleDrop(cursor->marker, buffer, offset);
    case kMsgPlantSeedRequest:
      cursorMarkerNetSyncHandlePlantSeedRequest(cursor, buffer, offset);
      break;
    case kMsgPlantSeed:
      cursorMarkerNetSyncHandlePlantSeed(cursor, buffer, offset);
      break;
    case kMsgPackIntoCrateRequest:
      cursorMarkerNetSyncHandlePackIntoCrateRequest(cursor, buffer, offset);
      break;
    case kMsgUndoPackingRequest:
      HandleUndoPackingRequest(cursor, buffer, offset);
      break;
    case kMsgPlaceRequest:
      cursorMarkerNetSyncHandlePlaceAvatarRequest(cursor->marker, buffer, offset);
      break;
    case kMsgPlaceReply:
      HandlePlaceReply(cursor, buffer, offset);
      break;
    case kMsgDropUnpackedItemRequest:
      HandleDropUnpackedItemRequest(cursor, buffer, offset);
      break;
    case kMsgUnpackCrateRequest:
      cursorMarkerNetSyncHandleUnpackCrateRequest(sender, cursor, buffer, offset);
      break;
    case kMsgUnpackCrateReply:
      cursorMarkerNetSyncHandleUnpackCrateReply(cursor, buffer, offset);
      break;
    case kMsgUnpackItemRequest:
      cursorMarkerNetSyncHandleUnpackItemRequest(sender, cursor, buffer, offset);
      break;
    case kMsgUnpackItemReply:
      cursorMarkerNetSyncHandleUnpackReply(cursor, buffer, offset);
      break;
    case kMsgFinishUnpackingRequest:
      cursorMarkerNetSyncHandleFinishUnpackingRequest(sender, cursor, buffer, offset);
      break;
    case kMsgFinishUnpackingReply:
      cursorMarkerNetSyncHandleFinishUnpackingReply(cursor, buffer, offset);
      break;
    case kMsgUndoUnpackRequest:
      cursorMarkerNetSyncHandleUndoUnpackRequest(cursor, buffer, offset);
      break;
    case kMsgUndoUnpackReply:
      HandleUndoUnpackReply(cursor, buffer, offset);
      break;
    case kMsgClearUnpackedRequest:
      cursorMarkerNetSyncHandleClearUnpackedRequest(sender, cursor, buffer, offset);
      break;
    case kMsgClearUnpackedReply:
      HandleClearUnpackedReply(cursor, buffer, offset);
      break;
    case kMsgAck:
      cursorMarkerNetSyncHandleShopReply(cursor->marker);
      break;
    case kMsgCursorLocks:
      cursorNetSync_meHandleCursorLocks(cursor, buffer, offset);
      break;
    case kMsgFertiliserPileRequest:
      HandleFertiliserPileRequest(cursor, buffer, offset);
      break;
    case kMsgFertiliserPileReply:
      HandleFertiliserPileReply(cursor, buffer, offset);
      break;
    case kMsgToolAction:
      cursorNetSync_meHandleCursorToolAction(cursor, buffer, offset);
      break;
    case kMsgBagUseRequest:
      cursorMarkerNetSyncHandleBagUseRequest(cursor, buffer, offset);
      break;
    case kMsgBagUseReply:
      cursorMarkerNetSyncHandleFertiliserUseReply(cursor, buffer, offset);
      break;
    case kMsgBagCallout:
      cursorNetSyncHandleBagCallout(cursor, buffer, offset);
      break;
    case kMsgSpadePos:
      HandleSpadePos(cursor, buffer, offset);
      break;
    case kMsgSpadeEvent:
      cursorAreaPopVertex(&cursor->area);
      break;
    case kMsgSparkleOrCloseTool:
      HandleSparkleOrCloseTool(cursor, buffer, offset);
      break;
    case kMsgAreaAction:
      HandleAreaAction(cursor, buffer, offset);
      break;
    default:
      break;
  }
  return 0;
}

}  // namespace

// cursorNetSync_meMsgHandler(sender, msg, msgOffset): a cursor message from another box (261 to 307): the message id read
// from its header, the message unpacked into a data buffer and the cursor it names (this box's cursor of that session
// key in the active scene) found. For a cursor in a scene with a cursor block and with a marker, the message goes to its
// handler: the marker's net sync, the tool action, the cursor locks, the bag callout or the cursor's area. The buffer
// is let go. Returns 0, or what the pick up (274) and drop (275) handlers returned.
uint32_t cursorNetSync_meMsgHandler(online::liveSessionUser_s* sender, online::liveMsg_s* msg, uint32_t msgOffset) {
  uint32_t word = 0;
  CompressFrom(online::liveMsgsInstGetOnlineHeaderPack(), reinterpret_cast<const uint8_t*>(msg), &word, 0u, msgOffset);
  const uint32_t msgId = word & 0xFFFFu;
  uint8_t* buffer = UnpackLiveMsg(msg, msgOffset);
  cursorInst_s* cursor = nullptr;
  const uint32_t offset = cursorNetSyncCompressCursorAndSceneFrom(buffer, 0u, &cursor);
  uint32_t result = 0;
  if (CursorTakesMessages(cursor) && msgId - kFirstTableMsg <= kTableMsgs) {
    result = DispatchCursorMsg(sender, msgId, cursor, buffer, offset);
  }
  ReleaseDataBuffer(buffer);
  return result;
}
DETIP_NATIVE(sub_822E2120, cursorNetSync_meMsgHandler);

}  // namespace detip::native::cursor
