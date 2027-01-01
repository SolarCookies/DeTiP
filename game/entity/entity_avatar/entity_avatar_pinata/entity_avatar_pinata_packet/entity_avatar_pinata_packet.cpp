// entity_avatar_pinata_packet, native: the seed and fertiliser packets the player pours onto the garden: their class,
// their pouring (a tool action sent for each pour while a cursor holds them), their target and their save.

#include <bit>
#include <cstdint>
#include <optional>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_packet/entity_avatar_pinata_packet_pending.h"
#include "game/ml/ml_serialise.h"
#include "game/modding/packets/ground_layer.h"
#include "game/modding/packets/packet_choice.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/tags/tags_save.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdPacket = 44;  // objDefId_e of the class

constexpr int32_t kToolActionPour = 12;
constexpr int32_t kToolActionUnpour = 13;

constexpr uint32_t kSurfaceExclude = 667;
constexpr uint32_t kSurfaceHardSoil = 677;  // dried ground: nothing pours on it

constexpr float kTargetArea = 3.0f;                               // 0x8212B3DC
constexpr float kPourCycle = 0.25f;                               // 0x8212F904
constexpr float kPourRate = std::bit_cast<float>(0x3E99999Au);    // 0x8210AA10: 0.3
constexpr float kLoopCycle = std::bit_cast<float>(0x3F7FBE77u);   // 0x821618F8: 0.999

constexpr uint32_t kDirtyModeChanged = 0x00200000;  // the dirty flag a mode change sets on the packet and its cursor
constexpr const char* kPacketName = "Packet of %s";  // 0x8212DFE0

// The packet's animations.
constexpr const char* kAnimRest = "rest";              // 0x8212D034
constexpr const char* kAnimEmptyInto = "emptyinto";    // 0x8212DFA0
constexpr const char* kAnimEmpty = "empty";            // 0x8212DFAC
constexpr const char* kAnimEmptyOutOf = "emptyoutof";  // 0x8212DFB4
constexpr const char* kAnimSuckInto = "suckinto";      // 0x8212DFC0
constexpr const char* kAnimSuck = "suck";              // 0x8212DFCC
constexpr const char* kAnimSuckOutOf = "suckoutof";    // 0x8212DFD4

// The abilities the packet's modes switch.
constexpr uint32_t kAbilityPour = 120;
constexpr uint32_t kAbilityUnpour = 121;
constexpr uint32_t kAbilityUse = 27;
constexpr uint32_t kAbilityStop = 28;
constexpr uint32_t kAbilityCanUse = 169;  // 170 while the packet's +0xEC8 word is clear

constexpr uint32_t kActionGroupUse = 3;
constexpr uint32_t kActionNone = 220;  // what a message without action data is taken as

// The messages the packet handles.
constexpr uint32_t kMsgTarget = 163;
constexpr uint32_t kMsgGetName = 261;
constexpr uint32_t kMsgActionExecute = 295;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgGetMode = 310;
constexpr uint32_t kMsgSetMode = 311;
constexpr uint32_t kMsgPutDown = 313;
constexpr uint32_t kMsgSetCursor = 631;
constexpr uint32_t kMsgDropped = 660;

constexpr uint32_t kNodeVec = 1014;

// GetTickCount when the last pour started, -1 when none is running (the guest word at 0x82BA04EC, which starts at -1).
// Native only: the module's own state.
uint32_t& PourStartTick() {
  static uint32_t tick = 0xFFFFFFFFu;
  return tick;
}

obj::objInst_s* CursorObj(cursor::cursorInst_s* cursor) {
  return reinterpret_cast<obj::objInst_s*>(cursor);
}

// The juice's garden of an avatar (its +2428).
garden::gardenMain_s* JuiceGarden(const avatarInst_s* avatar) {
  return avatar_support::PinataAvatarOf(avatar)->juice.garden;
}

// What meCreateContents and meRemoveContents share: while the parent cursor's player is in the session, the host makes
// the change here at once; a client sends a tool action each time its pour timer runs out, from the cursor's last
// position, and sets the timer again.
void Pour(avatarInst_s* packet, void (*here)(avatarInst_s*), int32_t action) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (live::liveSessionInstIsUserLocal(0u, cursor::cursorInstGetSessionKey(cursor)) == 0) {
    return;
  }
  if (live::liveSessionInstIsClient(0u) == 0) {
    here(packet);
    return;
  }
  part->pourTimer -= packet->_timer.secs;
  if (part->pourTimer > 0.0f) {
    return;
  }
  cursor::cursorNetSyncSendToolAction(cursor, action, nullptr, &part->target, &part->pourFrom, 0u, 0u);
  const ml::mlVec* from = cursor::cursorInstGetPos(part->parentCursor);
  part->pourFrom = *from;
  part->pourTimer = kPourRate - live::liveGetIntervalScale() * kPourCycle;
}

// The use abilities a mode leaves: the given one and 169 (170 while the +0xEC8 word is clear) switched on or off.
void SetAbilities(avatarInst_s* packet, uint32_t ability, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(packet, ability, on);
  const uint32_t canUse = kAbilityCanUse + (PacketOf(packet)->unknown_EC8 == 0 ? 1u : 0u);
  support::supportPinataMsg_Send_AbilityModify(packet, canUse, on);
}

// The pour timer cleared and the pour started from the cursor's position, when a cursor holds the packet.
void StartPourFromCursor(avatarInst_s* packet) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  cursor::cursorInst_s* cursor = part->parentCursor;
  part->pourTimer = 0.0f;
  if (cursor == nullptr) {
    return;
  }
  const ml::mlVec* from = cursor::cursorInstGetPos(cursor);
  part->pourFrom = *from;
}

// One paint of the diggable surface at the packet's target and its net sync send, with the same radius.
void PaintAndSend(avatarInst_s* packet, diggablesurface::diggablesurfaceInst_s* diggable, uint32_t layer, uint32_t kind, uint32_t sendFlag) {
  const entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  const float radius = part->targetArea;
  diggablesurface::meApplyGrassBrush(diggable, part->target.x, part->target.z, radius, layer, kind, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(part->target.x, part->target.z, radius, layer, kind, sendFlag);
}

// A seed or fertiliser paint at the packet's target, which sends itself.
void PaintAtTarget(avatarInst_s* packet, diggablesurface::diggablesurfaceInst_s* diggable, uint32_t layer, uint32_t kind) {
  const entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(diggable, &part->target, part->targetArea, layer, kind, 1u);
}

// The surface marked to count its tags again after a paint (its +0x10BAB4). The original writes it even without a
// surface (at guest address 0x10BAB4); natively a missing surface is skipped.
void MarkPainted(diggablesurface::diggablesurfaceInst_s* diggable) {
  if (diggable != nullptr) {
    diggable->tagCountCacheInvalid = 1;
  }
}

// What message 295's action data asks of the packet (27 starts a pour, timed from GetTickCount; 28 ends it; 120 sucks
// the contents back, 121 stops): its mode set, the data answered with the opposite action and marked handled, and the
// message too. Other actions leave all three alone.
void HandleActionExecute(avatarInst_s* packet, support::supportPinataMsgAction_s* msg) {
  support::supportPinataActionExec_s* data = msg->action;
  const uint32_t action = data != nullptr ? data->action : kActionNone;
  int32_t mode;
  uint32_t answer;
  switch (action) {
    case kAbilityUse:
      PourStartTick() = platform::TickCount();
      mode = kPacketModePickedUp;
      answer = kAbilityStop;
      break;
    case kAbilityStop:
      if (static_cast<int32_t>(PourStartTick()) != -1) {
        PourStartTick() = 0xFFFFFFFFu;
      }
      mode = kPacketModeEmptyOutOf;
      answer = kAbilityUse;
      break;
    case kAbilityPour:
      mode = kPacketModeSuckInto;
      answer = kAbilityUnpour;
      break;
    case kAbilityUnpour:
      mode = kPacketModeSuckOutOf;
      answer = kAbilityPour;
      break;
    default:
      return;
  }
  entityAvatarPinataPacket_meSetMode(packet, mode);
  data->unknown_0C = 1;
  data->action = answer;
  msg->answer = 1;
}

// A packet put down (313, or 660 with +12 set) while it is picked up or pouring ends its pour (mode 4, and its use
// action set back to 27); while it sucks, it stops (mode 7, and its action 2 set back to 120). Otherwise nothing.
void HandlePutDown(avatarInst_s* packet) {
  switch (PacketOf(packet)->mode) {
    case kPacketModePickedUp:
    case kPacketModePouring:
      entityAvatarPinataPacket_meSetMode(packet, kPacketModeEmptyOutOf);
      entityAvatarPinataPacketSetThinOrFat(packet, kAbilityUse, 0u);
      break;
    case kPacketModeSuckInto:
    case kPacketModeSucking:
      entityAvatarPinataPacket_meSetMode(packet, kPacketModeSuckOutOf);
      entityAvatarPinataPacketSetThinOrFat(packet, kAbilityPour, 2u);
      break;
    default:
      break;
  }
}

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataPacket_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* packet) {
  entityAvatarPinataPacket_meInstTick(packet);
}

}  // namespace

// entityAvatarPinataPacket_meGetSize(sizeInfo): a packet's instance and parameter sizes (3856 and 616 bytes on the
// guest). Native only: the guest's table holds the fence's meGetSize (82338FB8), which reports the same sizes there;
// natively the fence's struct is not the packet's, so the packet sizes itself.
void entityAvatarPinataPacket_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataPacketInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataPacketClassFuncGet() (IDA: entityAvatarPinataPacket_ClassFuncInit): the packet's function table,
// the pinata avatar's with the packet's own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataPacketClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataPacketInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataPacket_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataPacket_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_8234F5A0, entityAvatarPinataPacketClassFuncGet);

// entityAvatarPinataPacket_meCreateContents(packet): a pour while a cursor holds a packet whose target takes it.
void entityAvatarPinataPacket_meCreateContents(avatarInst_s* packet) {
  if (PacketOf(packet)->canPour == 0) {
    return;
  }
  Pour(packet, entityAvatarPinataPacketCreateContentsHere, kToolActionPour);
}
DETIP_NATIVE(sub_8234F638, entityAvatarPinataPacket_meCreateContents);

// entityAvatarPinataPacket_meRemoveContents(packet): an unpour (what the packet poured taken back).
void entityAvatarPinataPacket_meRemoveContents(avatarInst_s* packet) {
  Pour(packet, entityAvatarPinataPacketRemoveContentsHere, kToolActionUnpour);
}
DETIP_NATIVE(sub_8234F728, entityAvatarPinataPacket_meRemoveContents);

// entityAvatarPinataPacket_meInstConstruct(packet): its contents and uses from its stats, no target yet, a target area
// of 3, and mode 1. The original reads the stats from guest address 0 on when there are none. Returns 1.
uint32_t entityAvatarPinataPacket_meInstConstruct(avatarInst_s* packet) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  const stats::statsAvatarPacket_s* stats = PacketStats(packet);
  part->contents = stats->contentsTagDb;
  part->usesLeft = stats->uses;
  part->unknown_EC8 = 1;
  part->target = {};
  part->lastTarget = {};
  part->canPour = 0;
  part->targetArea = kTargetArea;
  part->parentCursor = nullptr;
  entityAvatarPinataPacket_meSetMode(packet, kPacketModeRest);
  return 1;
}
DETIP_NATIVE(sub_8234FC78, entityAvatarPinataPacket_meInstConstruct);

// entityAvatarPinataPacket_meInstTick(packet): the packet's animations followed: 2 (picked up) ends in 3, 3 (pouring)
// pours each frame once it passed a quarter cycle and notes the first loop, 4 and 7 end in 1, 5 ends in 6, 6 unpours,
// 8 goes back to 1 at once. Then the pinata avatar's tick.
void entityAvatarPinataPacket_meInstTick(avatarInst_s* packet) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  int32_t next = 0;
  switch (part->mode) {
    case kPacketModePickedUp:
      if (avatar::avatarAnimIsStreamAtEnd(packet, 0u) != 0) {
        next = kPacketModePouring;
      }
      break;
    case kPacketModePouring:
      if (avatar::avatarAnimHasStreamJustPassedCycle(packet, 0u, kPourCycle) != 0) {
        part->on = 1;
      }
      if (part->on != 0) {
        entityAvatarPinataPacket_meCreateContents(packet);
      }
      if (avatar::avatarAnimHasStreamJustPassedCycle(packet, 0u, kLoopCycle) != 0) {
        part->loopedOnce = 1;
      }
      break;
    case kPacketModeEmptyOutOf:
    case kPacketModeSuckOutOf:
      if (avatar::avatarAnimIsStreamAtEnd(packet, 0u) != 0) {
        next = kPacketModeRest;
      }
      break;
    case kPacketModeSuckInto:
      if (avatar::avatarAnimIsStreamAtEnd(packet, 0u) != 0) {
        next = kPacketModeSucking;
      }
      break;
    case kPacketModeSucking:
      entityAvatarPinataPacket_meRemoveContents(packet);
      break;
    case kPacketModeDone:
      next = kPacketModeRest;
      break;
    default:
      break;
  }
  if (next != 0) {
    entityAvatarPinataPacket_meSetMode(packet, next);
  }
  pinataavatar::pinataavatarInstTick(packet);
}
DETIP_NATIVE(sub_8234FD08, entityAvatarPinataPacket_meInstTick);

// entityAvatarPinataPacketSetThinOrFat(packet, thinOrFat, action): the packet's action asked for its thin or fat
// setting (message 296), and told to change it when it differs.
void entityAvatarPinataPacketSetThinOrFat(avatarInst_s* packet, uint32_t thinOrFat, uint32_t action) {
  // The action the query fills (the original's frame slot, which it does not clear first).
  support::supportPinataActionExec_s value{};
  support::supportPinataMsgActionQuery_s query{};
  obj::objMsgInit(&query.head, kMsgActionQuery);
  query.slot = action;
  query.group = kActionGroupUse;
  query.action = &value.action;
  query.answer = 0;
  avatar_support::AsObj(packet)->func->message(avatar_support::AsObj(packet), &query.head);
  if (static_cast<int32_t>(value.action) == static_cast<int32_t>(thinOrFat)) {
    return;
  }
  value.action = thinOrFat;
  value.unknown_0C = 1;
  support::supportPinataMsg_Send_ActionModify(packet, kActionGroupUse, action, &value.action);
}
DETIP_NATIVE(sub_8234FE48, entityAvatarPinataPacketSetThinOrFat);

// entityAvatarPinataPacketSetTargetEx(packet, target, force): a new target unless it is near the old one (always when
// forced); the garden's surface says whether the packet can be poured there, and the last target becomes the old one
// (or the new one when forced).
void entityAvatarPinataPacketSetTargetEx(avatarInst_s* packet, const ml::mlVec* target, uint32_t force) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  ml::mlVec* current = &part->target;
  app::appScene_s* scene = packet->scene;
  if (ml::mlNetVecIsNear(target, current, scene) != 0 && force == 0) {
    return;
  }
  if (scene != nullptr) {
    const diggablesurface::diggablesurfaceInst_s* diggable = garden::gardenMainGetLinkedDiggableSurface(scene->game->garden);
    if (diggable != nullptr) {
      const uint32_t type = diggablesurface::diggablesurfaceInstGetSurfaceTypeAtWorldPositionWithExclusions(diggable, target, kSurfaceExclude);
      part->canPour = type != kSurfaceHardSoil ? 1u : 0u;
    }
  }
  const ml::mlVec* from = force != 0 ? target : current;
  part->lastTarget = *from;
  *current = *target;
}
DETIP_NATIVE(sub_823505F8, entityAvatarPinataPacketSetTargetEx);

// entityAvatarPinataPacketInst_Serialise(stream, packet): mode, contents, usesLeft, loopedOnce, on, target, targetArea,
// canPour, parentCursor.
int32_t entityAvatarPinataPacketInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* packet) {
  using namespace serialise;
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataPacketInst_s>());
  RWInt(stream, &part->mode, "mode");
  RWTagLeaveSuccess(stream, &part->contents, "contents");
  RWInt(stream, &part->usesLeft, "usesLeft");
  RWBool(stream, &part->loopedOnce, "loopedOnce");
  RWBool(stream, &part->on, "on");
  RWStructure(stream, &part->target, "target", kNodeVec, 1u, ml::mlVec_Serialise);
  RWFloat(stream, &part->targetArea, "targetArea");
  RWBool(stream, &part->canPour, "canPour");
  RWPointer(stream, &part->parentCursor, "parentCursor");
  return 1;
}
DETIP_NATIVE(sub_823509F0, entityAvatarPinataPacketInst_Serialise);

// entityAvatarPinataPacket_meSetMode(packet, mode): a new mode marks the packet and its cursor changed, then plays its
// animation and sets its abilities: 1 rests, 2 picks up (a use spent), 3 pours, 4 ends the pour, 5 to 7 suck the
// contents back, and 8 fades a used up packet out and removes it.
void entityAvatarPinataPacket_meSetMode(avatarInst_s* packet, int32_t mode) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  if (mode == part->mode) {
    return;
  }
  packet->objectInstance._netsync.actualDirtyFlags |= kDirtyModeChanged;
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (cursor != nullptr) {
    CursorObj(cursor)->_netsync.actualDirtyFlags |= kDirtyModeChanged;
  }
  part->mode = mode;
  switch (mode) {
    case kPacketModeRest:
      avatar::PlayAnim(packet, kAnimRest);
      support::supportPinataMsg_Send_AbilityModify(packet, kAbilityPour, 1u);
      SetAbilities(packet, kAbilityUnpour, 1u);
      break;
    case kPacketModePickedUp:
      part->loopedOnce = 0;
      if (part->usesLeft > 0) {
        --part->usesLeft;
      }
      avatar::PlayAnim(packet, kAnimEmptyInto);
      SetAbilities(packet, kAbilityPour, 0u);
      break;
    case kPacketModePouring:
      part->on = 0;
      avatar::PlayAnim(packet, kAnimEmpty);
      StartPourFromCursor(packet);
      break;
    case kPacketModeEmptyOutOf:
      // A step over one makes the last pour first (a NaN step too: the original's ble falls through on it).
      if (!(packet->_timer.secs <= 1.0f)) {
        entityAvatarPinataPacket_meCreateContents(packet);
      }
      avatar::PlayAnim(packet, kAnimEmptyOutOf);
      SetAbilities(packet, kAbilityPour, 1u);
      break;
    case kPacketModeSuckInto:
      avatar::PlayAnim(packet, kAnimSuckInto);
      SetAbilities(packet, kAbilityUse, 0u);
      break;
    case kPacketModeSucking:
      avatar::PlayAnim(packet, kAnimSuck);
      StartPourFromCursor(packet);
      break;
    case kPacketModeSuckOutOf:
      avatar::PlayAnim(packet, kAnimSuckOutOf);
      SetAbilities(packet, kAbilityUse, 1u);
      break;
    case kPacketModeDone:
      if (part->usesLeft == 0) {
        support::supportAvatarFxInsertCheapFadeOut(packet, 0.0f, 0u);
        scene::sceneAvatarRemoveInstX(packet);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8234F810, entityAvatarPinataPacket_meSetMode);

// entityAvatarPinataPacket_meInstMessage(packet, msg): 163 retargets the packet on its own target and adds it to its
// cursor's target tools; 261 names it ("Packet of %s" with its stats' name); 295 runs an action; 310 and 311 get and
// set its mode; 313 and 660 put it down; 631 gives it its cursor. Then the pinata avatar's handler, whose answer is
// returned.
uint32_t entityAvatarPinataPacket_meInstMessage(avatarInst_s* packet, obj::objMsg_s* msg) {
  entityAvatarPinataPacketInst_s* part = PacketOf(packet);
  switch (msg->id) {
    case kMsgTarget: {
      entityAvatarPinataPacketSetTargetEx(packet, &part->target, 1u);
      cursor::cursorTool_s* tool = cursor::cursorInstGetTool(part->parentCursor);
      cursor::cursorTarget_s* list = cursor::cursorInstGetTarget(cursor::cursorToolGetCursor(tool));
      if (list != nullptr) {
        cursor::cursorTargetToolListAddAvatar(list, cursor::cursorToolGetAvatar(tool));
      }
      break;
    }
    case kMsgGetName: {
      auto* name = reinterpret_cast<entityAvatarPinataPacketMsgName_s*>(msg);
      const stats::statsAvatarPacket_s* stats = PacketStats(packet);
      // Without stats the original prints from guest address 4; natively nothing.
      libcmt::sprintf_s(name->buffer, name->size, kPacketName, stats != nullptr ? stats->avatarCommon.common.name : "");
      break;
    }
    case kMsgActionExecute:
      HandleActionExecute(packet, reinterpret_cast<support::supportPinataMsgAction_s*>(msg));
      break;
    case kMsgGetMode: {
      auto* mode = reinterpret_cast<entityAvatarPinataPacketMsgMode_s*>(msg);
      mode->handled = 1;
      mode->mode = part->mode;
      break;
    }
    case kMsgSetMode: {
      auto* mode = reinterpret_cast<entityAvatarPinataPacketMsgMode_s*>(msg);
      mode->handled = 1;
      entityAvatarPinataPacket_meSetMode(packet, mode->mode);
      break;
    }
    case kMsgPutDown:
      HandlePutDown(packet);
      break;
    case kMsgSetCursor:
      part->parentCursor = reinterpret_cast<entityAvatarPinataPacketMsgCursor_s*>(msg)->cursor;
      break;
    case kMsgDropped:
      if (reinterpret_cast<const entityAvatarPinataPacketMsgDropped_s*>(msg)->inUse != 0) {
        HandlePutDown(packet);
      }
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(packet, msg);
}
DETIP_NATIVE(sub_8234FED8, entityAvatarPinataPacket_meInstMessage);

// entityAvatarPinataPacketCreateContentsHere(packet) (name proposed): the packet's contents poured onto the garden's
// diggable surface at its target: 665 and 666 as the two kinds of seed paint, 667 and 669 as two layer paints each
// sent to the session, 668 nothing.
void entityAvatarPinataPacketCreateContentsHere(avatarInst_s* packet) {
  garden::gardenMain_s* garden = JuiceGarden(packet);
  if (garden == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* diggable = garden::gardenMainGetLinkedDiggableSurface(garden);
  // Native only: the cursor's packet is a mod's, and what the ground gains of its base is that one's.
  std::optional<modding::packets::PourScope> pouring;
  if (const modding::packets::Packet* const chosen = modding::packets::ChosenBy(PacketOf(packet)->parentCursor)) {
    pouring.emplace(*chosen);
  }
  switch (PacketOf(packet)->contents) {
    case 665:
      PaintAtTarget(packet, diggable, 1u, 0u);
      break;
    case 666:
      PaintAtTarget(packet, diggable, 1u, 1u);
      break;
    case 667:
      PaintAndSend(packet, diggable, 3u, 2u, 0u);
      MarkPainted(diggable);
      PaintAndSend(packet, diggable, 1u, 1u, 0u);
      MarkPainted(diggable);
      break;
    case 669:
      PaintAndSend(packet, diggable, 1u, 1u, 0u);
      MarkPainted(diggable);
      PaintAndSend(packet, diggable, 1u, 2u, 1u);
      MarkPainted(diggable);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_823506F0, entityAvatarPinataPacketCreateContentsHere);

// entityAvatarPinataPacketRemoveContentsHere(packet) (name proposed): what a packet poured at its target taken back:
// layer 3 painted and sent, then both kinds of seed paint cleared there.
void entityAvatarPinataPacketRemoveContentsHere(avatarInst_s* packet) {
  garden::gardenMain_s* garden = JuiceGarden(packet);
  if (garden == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* diggable = garden::gardenMainGetLinkedDiggableSurface(garden);
  PaintAndSend(packet, diggable, 3u, 3u, 0u);
  MarkPainted(diggable);
  PaintAtTarget(packet, diggable, 3u, 0u);
  PaintAtTarget(packet, diggable, 3u, 1u);
}
DETIP_NATIVE(sub_82350900, entityAvatarPinataPacketRemoveContentsHere);

// The packet's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first packet is made.
void entityAvatarPinataPacketInstall() {
  obj::objDefSetClassFuncGet(kDefIdPacket, entityAvatarPinataPacketClassFuncGet);
}

// The pour's start as the packet tool shares it (native only).
uint32_t& entityAvatarPinataPacketPourStartTick() {
  return PourStartTick();
}

}  // namespace detip::native::entity
