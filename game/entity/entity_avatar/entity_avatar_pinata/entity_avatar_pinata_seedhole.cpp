// entity_avatar_pinata_seedhole, native: the holes the spade digs for seeds: their class, their timers (a hole fills
// itself in and shrinks away), their messages, the shop seed planted in them, their save and the fill message (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole.cpp).

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_produce_net.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole_pending.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_msg_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_scalar.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

constexpr int32_t kDefIdSeedHole = 41;

constexpr int32_t kCalloutTrails = 140;
constexpr uint16_t kLiveMsgFill = 212;

// The messages the seed hole answers.
constexpr uint32_t kMsgSquash = 19;
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAbilityQuery = 292;
constexpr uint32_t kMsgRePos = 336;
constexpr uint32_t kMsgFillFx = 369;
constexpr uint32_t kMsgWater = 381;
constexpr uint32_t kAbilityPlant = 9;     // the ability query a hole answers yes to
constexpr int32_t kTagClassSeed = 6;      // supportPinataTagClassify's class of a seed
constexpr int32_t kDefIdPinataBackground = 23;  // the class of the avatar that holds the diggable surface
constexpr uint32_t kNodeTrail = 9057;

// 19: the avatar squashed into the hole, and the hole's answer at +36.
struct SquashMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t unknown_08[28];
  uint32_t handled;
};

// 124: a live message from another box, its offset and its id (the halfword at +16).
struct LiveMsg {
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

// 160: the avatar that is gone.
struct AvatarGoneMsg {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;
};

// 336: whether the hole is kept where it is (+4), and whether the host keeps it (+8).
struct RePosMsg {
  obj::objMsg_s head;
  uint32_t keep;
  uint32_t hostKeeps;
};

// 381: the water level at +20; below -1 it closes the hole.
struct WaterMsg {
  obj::objMsg_s head;
  uint8_t unknown_04[16];
  float level;
};

constexpr float kNoScale = 0.0f;                                // 0x8215C724: the volume scale a reposition uses
constexpr float kEndScale = std::bit_cast<float>(0x3DCCCCCDu);  // 0x8215C720: 0.1
constexpr float kWaterLimit = -1.0f;                            // 0x820F5ABC

// The original tests a timer's word, so a negative zero counts as running.
bool IsRunning(float timer) {
  return std::bit_cast<uint32_t>(timer) != 0;
}

// The hole's timer run down by the frame's time step and held at 0 (fsel: a NaN stays). Returns whether it reached 0.
bool RunDownTimer(avatarInst_s* hole) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  const float left = part->timer - hole->_timer.secs;
  part->timer = std::max(left, 0.0f);
  return part->timer == 0.0f;
}

// Whether the running session takes interactions from this box: no session, an idle one, or one this box hosts.
bool SessionTakesInteractions() {
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0);
  return session == nullptr || platform::online::liveSessionInstGetState(session) == 0 || platform::online::liveSessionInstGetIsHost(session) != 0;
}

// Message 160: the shop seed that is gone forgotten; the juice can no longer be interacted with, which is sent unless
// the running session takes no interactions.
void ForgetShopSeed(avatarInst_s* hole, const AvatarGoneMsg* msg) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  if (part->shopSeed.get() != msg->avatar.get()) {
    return;
  }
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(hole->_teamData.get());
  part->shopSeed = nullptr;
  if (juice == nullptr) {
    return;
  }
  juice->interactionPossible = 1;
  if (!SessionTakesInteractions()) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
}

// Message 336: a hole the message keeps is put back on the surface by its scaled volume. An idle hole the host keeps
// stays while the diggable surface is not below it, else it is removed, as it is when the host does not keep it.
void Reposition(avatarInst_s* hole, const RePosMsg* msg) {
  if (msg->keep != 0) {
    if (SeedHoleOf(hole)->mode != kSeedHoleModeIdle || live::liveSessionInstIsClient(0) != 0) {
      return;
    }
    if (msg->hostKeeps == 0) {
      scene::sceneAvatarRemoveInstX(hole);
      return;
    }
    ml::mlVec pos;
    avatar::avatarPosGet(hole, &pos);
    app::appScene_s* scene = garden::gardenMainGetScene(avatar_support::PinataAvatarOf(hole)->juice.garden);
    avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
    diggablesurface::diggablesurfaceInst_s* surface = nullptr;
    if (background != nullptr && static_cast<int32_t>(background->objectInstance.defId) == kDefIdPinataBackground) {
      surface = avatar::avatarInstGetDiggableSurface(background);
    }
    const float height = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
    if (height < pos.y) {
      scene::sceneAvatarRemoveInstX(hole);
      return;
    }
  }
  support::supportPinataAvatarPosRePosOnDiggSurfByScaledVolume(hole, kNoScale);
}

void TickSlot(avatarInst_s* hole) {
  entityAvatarPinataSeedHole_meInstTick(hole);
}

int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataSeedHole_meInstConstruct(avatar_support::AsAvatar(inst)));
}

}  // namespace

// entityAvatarPinataSeedHole_meGetSize(sizeInfo): a seed hole's instance and parameter sizes (3840 and 616 bytes on
// the guest).
void entityAvatarPinataSeedHole_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataSeedHoleInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_82360110, entityAvatarPinataSeedHole_meGetSize);

// entityAvatarPinataSeedHoleClassFuncGet(): the seed hole's function table, the pinata avatar's with the hole's own
// functions over it (size, constructor, destructor, message and tick), filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataSeedHoleClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataSeedHoleInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarClassFuncInit(table.funcs);
    obj::objFunc_s& objFuncs = table.funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataSeedHole_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = avatar_support::DestructSlot<entityAvatarPinataSeedHole_meInstDestruct>;
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataSeedHole_meInstMessage>;
    table.funcs->avatar.tickX = TickSlot;
  });
}
DETIP_NATIVE(sub_82360128, entityAvatarPinataSeedHoleClassFuncGet);

// entityAvatarPinataSeedHole_meInstConstruct(hole): usable, no timer, and idle. Returns 1.
uint32_t entityAvatarPinataSeedHole_meInstConstruct(avatarInst_s* hole) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  const int32_t mode = part->mode;
  part->usable = 1;
  part->timer = 0.0f;
  if (mode != kSeedHoleModeIdle) {
    part->mode = kSeedHoleModeIdle;
  }
  return 1;
}
DETIP_NATIVE(sub_823601B8, entityAvatarPinataSeedHole_meInstConstruct);

// entityAvatarPinataSeedHole_meInstDestruct(hole): its trail released when the avatar still has any of its emitters.
void entityAvatarPinataSeedHole_meInstDestruct(avatarInst_s* hole) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  support::supportAvatarTrailLayout_s* trail = support::AsAvatarTrailLayout(&part->trail);
  const int32_t count = trail->count;
  ds::dsLinkedListNode_s* emitters = hole->_emitter.activeList.nextPtr;
  for (int32_t i = 0; i < count; ++i) {
    const uint32_t id = trail->refs[i] & 0xFFFFu;
    for (ds::dsLinkedListNode_s* node = emitters; node != nullptr; node = node->nextPtr) {
      if (reinterpret_cast<const avatar::avatarEmitterUnit_s*>(node)->uniqueId == id) {
        support::supportAvatarTrailRelease(hole, &part->trail);
        return;
      }
    }
  }
}
DETIP_NATIVE(sub_823601E8, entityAvatarPinataSeedHole_meInstDestruct);

// entityAvatarPinataSeedHole_meInstTick(hole): a hole that is gone leaves its scene; a filling hole starts shrinking
// when its timer runs out; a shrinking one shrinks from its start height towards a tenth over its shrink time, and goes
// (its trail released) when the timer runs out. Then the pinata avatar's tick.
void entityAvatarPinataSeedHole_meInstTick(avatarInst_s* hole) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  const int32_t mode = part->mode;
  if (mode == kSeedHoleModeGone) {
    scene::sceneAvatarRemoveInstX(hole);
    return;
  }
  if (mode == kSeedHoleModeShrinking) {
    if (IsRunning(part->timer) && RunDownTimer(hole)) {
      support::supportAvatarTrailRelease(hole, &part->trail);
      scene::sceneAvatarRemoveInstX(hole);
    } else {
      ml::mlVec scale;
      scale.x = hole->scale.x;
      scale.z = hole->scale.z;
      scale.y = ml::mlMap(part->timer, 0.0f, part->originalDuration, kEndScale, part->originalYScale);
      avatar::avatarScaleSetVec(hole, &scale);
    }
  } else if (mode == kSeedHoleModeFilling) {
    if (IsRunning(part->timer) && RunDownTimer(hole)) {
      entityAvatarPinataSeedHole_meSetMode(hole, kSeedHoleModeShrinking);
    }
  }
  pinataavatar::pinataavatarInstTick(hole);
}
DETIP_NATIVE(sub_82360248, entityAvatarPinataSeedHole_meInstTick);

// entityAvatarPinataSeedHole_meSetMode(hole, mode): a new mode: filling sets the timer to the stats' fill time;
// shrinking starts the hole's trail, its shrink from its current height over the stats' shrink time, and (on the host)
// tells the session it is filled. (The original reads the stats from guest address 0 when there are none; a native
// hole always has its stats.)
void entityAvatarPinataSeedHole_meSetMode(avatarInst_s* hole, int32_t mode) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  const stats::statsAvatarSeedHole_s* stats = SeedHoleStats(hole);
  if (part->mode == mode) {
    return;
  }
  part->mode = mode;
  if (mode == kSeedHoleModeFilling) {
    part->timer = stats->delayTimer;
    return;
  }
  if (mode != kSeedHoleModeShrinking) {
    return;
  }
  avatar::avatarCalloutExec(&hole->_callout, kCalloutTrails, support::meCreateEmittersCalloutCallback, nullptr, hole, reinterpret_cast<avatarInst_s*>(&part->trail));
  part->originalYScale = hole->scale.y;
  const float shrink = stats->fxTimer;
  part->timer = shrink;
  part->usable = 0;
  part->originalDuration = shrink;
  if (live::liveSessionInstIsHosting(0) != 0) {
    entityAvatarPinataSeedHoleNetSyncSendFill(hole);
  }
}
DETIP_NATIVE(sub_823606B0, entityAvatarPinataSeedHole_meSetMode);

// entityAvatarPinataSeedHole_meInstMessage(hole, msg): a seed squashed into it (19) or a live fill (212) closes the
// hole (mode 3); water (381) fills it (mode 2, its stats' fill time) unless it is filling or closing, or closes it below
// -1; 369 plays the fill effect at it and leaves it gone (mode 4); 160 forgets a shop seed that is gone. It answers
// the plant ability query (292) and is repositioned (336) without the pinata avatar's handler, which answers the rest
// after them. (The original returns nothing of its own; the two early returns answer 0.)
uint32_t entityAvatarPinataSeedHole_meInstMessage(avatarInst_s* hole, obj::objMsg_s* msg) {
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  switch (msg->id) {
    case kMsgAvatarGone:
      ForgetShopSeed(hole, reinterpret_cast<const AvatarGoneMsg*>(msg));
      break;
    case kMsgLive:
      if (reinterpret_cast<const LiveMsg*>(msg)->id == kLiveMsgFill) {
        entityAvatarPinataSeedHole_meSetMode(hole, kSeedHoleModeShrinking);
      }
      break;
    case kMsgSquash: {
      auto* squash = reinterpret_cast<SquashMsg*>(msg);
      if (support::supportPinataTagClassify(squash->avatar->_pinata.tag) == kTagClassSeed) {
        entityAvatarPinataSeedHole_meSetMode(hole, kSeedHoleModeShrinking);
      }
      squash->handled = 1;
      break;
    }
    case kMsgAbilityQuery: {
      auto* query = reinterpret_cast<support::supportPinataMsgAbilityQuery_s*>(msg);
      if (query->ability == kAbilityPlant) {
        query->answer = 0;
        query->answered = 1;
        return 0;
      }
      break;
    }
    case kMsgRePos:
      Reposition(hole, reinterpret_cast<const RePosMsg*>(msg));
      return 0;
    case kMsgFillFx: {
      uint8_t aid[avatar::kAidSize];
      std::memcpy(aid, SeedHoleStats(hole)->golfHoleWonAid, sizeof(aid));
      support::supportFxNextGenQuickPos(hole->scene, aid, &hole->position);
      if (part->mode != kSeedHoleModeGone) {
        part->mode = kSeedHoleModeGone;
      }
      break;
    }
    case kMsgWater: {
      const int32_t mode = part->mode;
      if (mode == kSeedHoleModeShrinking || mode == kSeedHoleModeFilling) {
        break;
      }
      if (reinterpret_cast<const WaterMsg*>(msg)->level < kWaterLimit) {
        entityAvatarPinataSeedHole_meSetMode(hole, kSeedHoleModeShrinking);
        break;
      }
      // Retail quirk: without stats the fill time is read from guest address 844; a native hole always has its stats.
      part->mode = kSeedHoleModeFilling;
      part->timer = SeedHoleStats(hole)->delayTimer;
      break;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(hole, msg);
}
DETIP_NATIVE(sub_82360378, entityAvatarPinataSeedHole_meInstMessage);

// entityAvatarPinataSeedHoleInst_Serialise(stream, hole): mode, usable, timer, invMaxTimer, its trail (only its size;
// a read clears its count), originalYScale and originalDuration.
int32_t entityAvatarPinataSeedHoleInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* hole) {
  using namespace serialise;
  entityAvatarPinataSeedHoleInst_s* part = SeedHoleOf(hole);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataSeedHoleInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWBool(stream, &part->usable, "usable");
  RWFloat(stream, &part->timer, "timer");
  RWFloat(stream, &part->invMaxTimer, "invMaxTimer");
  support::supportAvatarTrail_s* trail = &part->trail;
  bool saved = false;
  if (serialiseStreamRW_BeginStructureX(stream, trail, "trail", kNodeTrail, 1) != 0) {
    serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(support::supportAvatarTrail_s)));
    if (stream->streamType == kStreamRead) {
      support::AsAvatarTrailLayout(trail)->count = 0;
    }
    saved = serialiseStreamRW_EndStructureX2(stream) != 0;
  }
  if (!saved) {
    serialiseStreamRW_Failed(stream, trail, static_cast<uint32_t>(sizeof(support::supportAvatarTrail_s)));
  }
  RWFloat(stream, &part->originalYScale, "originalYScale");
  RWFloat(stream, &part->originalDuration, "originalDuration");
  return 1;
}
DETIP_NATIVE(sub_82360970, entityAvatarPinataSeedHoleInst_Serialise);

// entityAvatarPinataSeedHoleSetShopSeed(hole, seed): the shop seed for the hole (null for none); the juice says whether
// it can be interacted with (not while it holds a shop seed), and tells the session unless the running session takes
// no interactions.
void entityAvatarPinataSeedHoleSetShopSeed(avatarInst_s* hole, avatarInst_s* seed) {
  auto* juice = static_cast<pinatajuice::pinatajuiceInst_s*>(hole->_teamData.get());
  SeedHoleOf(hole)->shopSeed = seed;
  if (juice == nullptr) {
    return;
  }
  const uint32_t possible = seed == nullptr ? 1u : 0u;
  juice->interactionPossible = possible;
  if (!SessionTakesInteractions()) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, possible, juice->floaticons.pulseActive);
}
DETIP_NATIVE(sub_82360778, entityAvatarPinataSeedHoleSetShopSeed);

// entityAvatarPinataSeedHoleNetSyncSendFill(hole): every session member told the hole was filled (live message 212).
void entityAvatarPinataSeedHoleNetSyncSendFill(avatarInst_s* hole) {
  uint8_t* buffer = produce_net::GetDataBuffer(1u);
  produce_net::PackGameId(buffer, hole);
  produce_net::SendToSessionMembers(kLiveMsgFill, buffer, produce_net::kGameIdBits);
  produce_net::ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_82360828, entityAvatarPinataSeedHoleNetSyncSendFill);

// The hole's class getter put on the native object factory, and its _Serialise on its node type (native only).
void entityAvatarPinataSeedHoleInstall() {
  obj::objDefSetClassFuncGet(kDefIdSeedHole, entityAvatarPinataSeedHoleClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(10000 + kDefIdSeedHole), serialise::SerialiseFuncOf<avatarInst_s, entityAvatarPinataSeedHoleInst_Serialise>);
}

}  // namespace detip::native::entity
