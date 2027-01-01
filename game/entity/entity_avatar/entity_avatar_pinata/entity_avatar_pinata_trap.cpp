// entity_avatar_pinata_trap, native: the traps that catch pinatas for the traps manager (their class, construction,
// tick and messages), and the toy code the linker placed before them (entityAvatarPinataToy...): the train's save, the
// toy's mode, tick, destruction and abilities, its yaw snapped to a quarter turn, and what it asks of the pinatas that
// play with it; the train's speed, state, blockers, the train next to it and its sweet drop.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/db/db.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trap/entity_avatar_pinata_trap_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "game/tags/tags.h"
#include "ml/ml_constants.h"
#include "ml/ml_scalar.h"
#include "ml/ml_fpu.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using avatar::avatarInst_s;
using avatar_support::ConstructSlot;
using avatar_support::DestructSlot;
using avatar_support::MessageSlot;
namespace fpu = ml::fpu;

// The trap's messages.
constexpr uint32_t kMsgInserted = 163;
constexpr uint32_t kMsgRemoved = 260;
constexpr uint32_t kMsgActionExecute = 295;
constexpr const char* kAnimDefault = "default";

// The toy's modes.
constexpr uint32_t kToyModeSquashed = 1;
constexpr uint32_t kToyModeParked = 5;  // the mode in which the toy does not block path finding

// The toy's messages.
constexpr uint32_t kMsgQueryPlay = 19;         // the toy, three zero floats, the meeting point, -1 (half), the answer
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgGetFearImmunity = 452;  // a float answered, positive while the animal cannot be scared
constexpr uint32_t kMsgReact = 517;            // the reaction and its priority
constexpr uint32_t kReactPlayed = 39;
constexpr uint32_t kReactPriority = 32000;
constexpr uint32_t kActionPlay = 3;
constexpr uint32_t kPlayOn = 171;              // the play action offered while on (172 while off)

// The abilities the toy's state switches together (10 is the one some toys keep off).
constexpr uint32_t kToyAbilities[] = {3, 4, 10, 9, 122, 5, 6, 58, 64, 65, 2};
constexpr uint32_t kToyAbilityRestricted = 10;
constexpr int32_t kToyClass2225 = 2225;  // the kind 2 toy that keeps ability 10

// The quarter turns a yaw within 30 degrees snaps to.
constexpr float kSnapMinus30 = std::bit_cast<float>(0xBF060A92u);  // 0x8216148C: -pi/6
constexpr float kSnap30 = std::bit_cast<float>(0x3F060A92u);       // 0x821613CC: pi/6
constexpr float kSnap60 = std::bit_cast<float>(0x3F860A92u);       // 0x82161488: pi/3
constexpr float kSnap120 = std::bit_cast<float>(0x40060A92u);      // 0x82161484: 2pi/3
constexpr float kSnap90 = std::bit_cast<float>(0x3FC90FDBu);       // 0x82161234: pi/2
constexpr float kSnap150 = std::bit_cast<float>(0x40278D36u);      // 0x82161480: 5pi/6
constexpr float kSnap210 = std::bit_cast<float>(0x406A9280u);      // 0x8216147C: 7pi/6
constexpr float kSnap180 = std::bit_cast<float>(0x40490FDBu);      // 0x8216123C: pi
constexpr float kSnap240 = std::bit_cast<float>(0x40860A92u);      // 0x82161478: 4pi/3
constexpr float kSnap300 = std::bit_cast<float>(0x40A78D36u);      // 0x82161474: 5pi/3
constexpr float kSnap270 = std::bit_cast<float>(0x4096CBE4u);      // 0x82161470: 3pi/2
constexpr float kSnap330 = std::bit_cast<float>(0x40B84E89u);      // 0x8216146C: 11pi/6
constexpr float kSnap390 = std::bit_cast<float>(0x40D9D12Du);      // 0x82161468: 13pi/6
constexpr float kSnapTolerance = 2.0f;                            // 0x820E6F80

// The message layouts the trap and the toy read or send (guest offsets in the comments).
struct QueryPlayMsg {  // 19: the toy, three floats, the meeting point, a halfword of -1, the answer
  obj::objMsg_s head;
  Ptr<avatarInst_s> toy;    // +0x04
  float unknown[3];         // +0x08
  ml::mlVec meeting;        // +0x14
  uint16_t minusOne;        // +0x20
  uint8_t unknown_22[2];
  uint32_t answer;          // +0x24
};

struct FloatMsg {  // 452: a float answered at +4
  obj::objMsg_s head;
  float value;
};

struct ReactMsg {  // 517: the reaction and its priority
  obj::objMsg_s head;
  uint32_t reaction;
  uint32_t priority;
};

struct AnswerMsg {  // 270, 271 (answered at +4), 479 (+8 and +12)
  obj::objMsg_s head;
  uint32_t first;
  uint32_t second;
  uint32_t third;
};

struct LiveMsg {  // 124: a live message from another box, its offset and its id (the halfword at +16)
  obj::objMsg_s head;
  Ptr<platform::online::liveMsg_s> msg;
  uint32_t offset;
  const void* sender;  // the address of the box that sent it
  uint16_t id;
};

// The stats record of an avatar (its pinata avatar juice's stats unit's), null without a unit: a toy's or a trap's.
// The original reads from guest address 0 on without one; a native toy and trap always have their stats.
const stats::statsCommon_s* StatsData(const avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? unit->common.get() : nullptr;
}

const stats::statsAvatarToy_s* ToyStats(const avatarInst_s* toy) {
  return stats::StatsAs<stats::statsAvatarToy_s>(StatsData(toy));
}

const stats::statsAvatarTrap_s* TrapStats(const avatarInst_s* trap) {
  return stats::StatsAs<stats::statsAvatarTrap_s>(StatsData(trap));
}

// The controller of an avatar's first anim stream, null without a mixer or one.
anim::animCtrl_s* FirstController(avatarInst_s* avatar) {
  anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer == nullptr) {
    return nullptr;
  }
  return mixer->streamUnits.get()[0].anCtrl;
}

// Whether an avatar's first anim controller is paused (its mixer and controller may be missing).
bool FirstControllerPaused(avatarInst_s* avatar) {
  const anim::animCtrl_s* controller = FirstController(avatar);
  return controller != nullptr && controller->paused != 0;
}

// The first anim controller's pause count moved by `delta` and the mixer marked changed.
void AdjustControllerPause(anim::animMixer_s* mixer, int32_t delta) {
  anim::animCtrl_s* controller = mixer->streamUnits.get()[0].anCtrl;
  if (controller != nullptr) {
    controller->paused = static_cast<uint8_t>(controller->paused + delta);
  }
  mixer->dirty = 1;
  mixer->blendThresholdIsDirty = 1;
}

// The trap's timer run down by the frame's time step and held at 0. Returns whether it reached 0.
bool RunDownTimer(avatarInst_s* trap) {
  entityAvatarPinataTrapInst_s* part = TrapOf(trap);
  const float left = part->timer - trap->_timer.secs;
  part->timer = std::max(left, 0.0f);
  return part->timer == 0.0f;
}

// The play action (3) changed to `action` unless the query result (16 bytes, its +12 marking the change) already has
// it.
void SetPlayAction(avatarInst_s* toy, uint32_t* result, uint32_t action) {
  if (result[0] != action) {
    result[0] = action;
    result[3] = 1;
    support::supportPinataMsg_Send_ActionModify(toy, kActionPlay, 0u, result);
  }
}

// The play action a toy offers while on (171) or off (172).
uint32_t PlayAction(uint32_t on) {
  return (on == 0 ? 1u : 0u) + kPlayOn;
}

// The surface snapping an avatar's garden places with (the juice's garden, as the original passes it).
const garden::gardenMain_s* Placement(avatarInst_s* avatar) {
  return avatar_support::PinataAvatarOf(avatar)->juice.garden.get();
}

// The place check a toy of another kind than 1 or 2 is given: anything may be put on it (ReturnOne, 0x8237ACF8, typed
// as the juice's place check).
uint32_t PlaceAnything([[maybe_unused]] avatarInst_s* object, [[maybe_unused]] const ml::mlVec* pos, [[maybe_unused]] const ml::mlRot_s* rot) {
  return 1;
}

// The tick slots of the class tables (void ticks of the avatar).
void TrapTick(avatarInst_s* trap) {
  entityAvatarPinataTrap_meInstTick(trap);
}

void ToyTick(avatarInst_s* toy) {
  entityAvatarPinataToy_meInstTick(toy);
}

// The trap's destructor slot: a trap has nothing to destroy (nullsub_1 on the guest).
void DestructNothing([[maybe_unused]] avatarInst_s* avatar) {
}

}  // namespace

// entityAvatarPinataToyTrain_Serialise(stream, train): a toy train: trackX, trackZ, oldtrainmode, trainmode,
// trackmode, interactToy, storedPrevWp, trainSpeed, targetSpeed, nextTurnRight, createSweet, sweetCreateTimer,
// numTracksPercherHasPassed.
int32_t entityAvatarPinataToyTrain_Serialise(serialise::serialiseStream_s* stream, entityAvatarPinataToyTrain_s* train) {
  using namespace serialise;
  constexpr uint32_t kNodeVec = 1014;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(entityAvatarPinataToyTrain_s)));
  RWInt(stream, &train->trackX, "trackX");
  RWInt(stream, &train->trackZ, "trackZ");
  RWIntLeaveSuccess(stream, &train->oldtrainmode, "oldtrainmode");
  RWIntLeaveSuccess(stream, &train->trainmode, "trainmode");
  RWIntLeaveSuccess(stream, &train->trackmode, "trackmode");
  RWPointer(stream, &train->interactToy, "interactToy");
  RWStructure(stream, &train->storedPrevWp, "storedPrevWp", kNodeVec, 1u, ml::mlVec_Serialise);
  RWFloat(stream, &train->trainSpeed, "trainSpeed");
  RWFloat(stream, &train->targetSpeed, "targetSpeed");
  RWBool(stream, &train->nextTurnRight, "nextTurnRight");
  RWBool(stream, &train->createSweet, "createSweet");
  RWFloat(stream, &train->sweetCreateTimer, "sweetCreateTimer");
  RWByte(stream, &train->numTracksPercherHasPassed, "numTracksPercherHasPassed");
  return 1;
}
DETIP_NATIVE(sub_82374808, entityAvatarPinataToyTrain_Serialise);

// entityAvatarPinataToy_meGetSize(sizeInfo): a toy's instance and parameter sizes (4352 and 872 bytes on the guest).
void entityAvatarPinataToy_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataToyInst_s>();
  sizeInfo->parameters = avatar_support::EntityParamsSize<entityAvatarPinataToyParams_s>();
}
DETIP_NATIVE(sub_82374C08, entityAvatarPinataToy_meGetSize);

// entityAvatarPinataToyClassFuncGet() (IDA: entityAvatarPinataToy_ClassFuncInit): the toy's function table, the
// pinata avatar's with the toy's own functions, its create net sync and its move call over it, filled on the first call
// (the init is inlined).
obj::objFunc_s* entityAvatarPinataToyClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataToyInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataToy_meGetSize;
    objFuncs.constructor = ConstructSlot<entityAvatarPinataToy_meInstConstruct>;
    objFuncs.destructor = DestructSlot<entityAvatarPinataToy_meInstDestruct>;
    objFuncs.message = MessageSlot<entityAvatarPinataToy_meInstMessage>;
    avatar_support::SetNetSync(objFuncs.netsync[obj::kSetCreate], entityAvatarPinataToyNetSyncPackCreate, entityAvatarPinataToyNetSyncUnpackCreate, entityAvatarPinataToyNetSyncGetCreateSize, entityAvatarPinataToyNetSyncGetCreateParamsSize, entityAvatarPinataToyNetSyncCreateExecute);
    funcs->avatar.tickX = ToyTick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
    // The extra slot's native type takes the avatar alone; the guest calls it with the move's arguments, so the toy's
    // move call goes in through a plain function pointer until the pinata avatar types the slot.
    funcs->extra = reinterpret_cast<pinataavatar::pinataavatarExtraFunc>(reinterpret_cast<void (*)()>(entityAvatarPinataToy_meGetMovePosRot));
  });
}
DETIP_NATIVE(sub_82374C20, entityAvatarPinataToyClassFuncGet);

// The trap's sizes (native only, see entity_avatar_pinata_trap.h).
void entityAvatarPinataTrap_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataTrapInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataTrapClassFuncGet(): the trap's function table, the pinata avatar's with the trap's own functions
// over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataTrapClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataTrapInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataTrap_meGetSize;  // the camera target's (8231FB10) on the guest
    objFuncs.constructor = ConstructSlot<entityAvatarPinataTrap_meInstConstruct>;
    objFuncs.destructor = DestructSlot<DestructNothing>;  // nullsub_1 on the guest
    objFuncs.message = MessageSlot<entityAvatarPinataTrap_meInstMessage>;
    funcs->avatar.tickX = TrapTick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82376578, entityAvatarPinataTrapClassFuncGet);

// entityAvatarPinataTrap_meInstConstruct(trap, params, loading): a new trap shown fully; mode 1. Returns 1.
uint32_t entityAvatarPinataTrap_meInstConstruct(avatarInst_s* trap, [[maybe_unused]] const obj::objParams_s* params, int32_t loading) {
  if (loading == 0) {
    trap->_timer.scalar = 1.0f;
  }
  entityAvatarPinataTrap_meSetMode(trap, kTrapModeNew);
  return 1;
}
DETIP_NATIVE(sub_82376610, entityAvatarPinataTrap_meInstConstruct);

// entityAvatarPinataTrap_meInstTick(trap): (not for a decoy) a new trap (1) is set (2); a baited trap (3) closes when
// its timer runs out and the traps manager says so (4), or waits its stats' time again; a closing trap (4) is caught
// (5) when its animation ends; a caught trap (5) is collected (7) or escaped from (6) when its timer runs out. Then the
// pinata avatar's tick.
void entityAvatarPinataTrap_meInstTick(avatarInst_s* trap) {
  if (support::supportPinataObjIsDecoy(trap) == 0) {
    entityAvatarPinataTrapInst_s* part = TrapOf(trap);
    int32_t next = 0;
    switch (part->mode) {
      case kTrapModeNew:
        next = kTrapModeSet;
        break;
      case kTrapModeBaited:
        if (std::bit_cast<uint32_t>(part->timer) != 0 && RunDownTimer(trap)) {
          if (traps::trapsManagerTrapClosing(trap) != 0) {
            next = kTrapModeClosing;
          } else {
            part->timer = TrapStats(trap)->wibbleTime;
          }
        }
        break;
      case kTrapModeClosing:
        if (avatar::avatarAnimIsStreamAtEnd(trap, 0u) != 0) {
          next = kTrapModeCaught;
        }
        break;
      case kTrapModeCaught:
        if (std::bit_cast<uint32_t>(part->timer) != 0 && RunDownTimer(trap)) {
          next = traps::trapsManagerTrapReadyToBeSent(trap, 0u, 0u) != 0 ? kTrapModeCollected : kTrapModeEscaped;
        }
        break;
      default:
        break;
    }
    if (next != 0) {
      entityAvatarPinataTrap_meSetMode(trap, next);
    }
  }
  pinataavatar::pinataavatarInstTick(trap);
}
DETIP_NATIVE(sub_82376650, entityAvatarPinataTrap_meInstTick);

// entityAvatarPinataTrap_meInstMessage(trap, msg): put in a scene (163), it plays its default animation and joins the
// traps manager when it is on a floor (its juice's owner 0); removed (260, a removal of no one) while in a scene, it
// joins it again; an action executed on it (295) is handled. Then the pinata avatar's handler, whose result it returns.
uint32_t entityAvatarPinataTrap_meInstMessage(avatarInst_s* trap, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgInserted: {
      avatar::PlayAnim(trap, kAnimDefault);
      const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(trap);
      if (juice != nullptr && juice->owner == 0) {
        traps::trapsManagerAddTrap(trap);
      }
      break;
    }
    case kMsgRemoved:
      if (reinterpret_cast<support::supportPinataMsgWord_s*>(msg)->value == 0 && trap->scene.get() != nullptr) {
        traps::trapsManagerAddTrap(trap);
      }
      break;
    case kMsgActionExecute:
      entityAvatarPinataTrap_meHandleActionExecuteMessage(trap, msg);
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(trap, msg);
}
DETIP_NATIVE(sub_823767C0, entityAvatarPinataTrap_meInstMessage);

// entityAvatarPinataToySnapYaw(yaw, snapped): the yaw snapped to the nearest quarter turn when it is within 30 degrees
// of one: the yaw is first brought to 0 or more, and *snapped is set when it was moved (wrapped or snapped). Returns the
// yaw. Retail quirk: a NaN yaw fails every "below" and "above" test, so it snaps to a quarter turn (pi/2) like a yaw in
// that window.
float entityAvatarPinataToySnapYaw(float yaw, uint32_t* snapped) {
  *snapped = 0;
  if (!(yaw >= 0.0f)) {
    do {
      yaw += ml::kTwoPi;
    } while (yaw < 0.0f);
    *snapped = 1;
  }
  if (!(yaw < kSnapMinus30) && yaw <= kSnap30) {
    *snapped = 1;
    return 0.0f;
  }
  auto inWindow = [&](float low, float high) { return !(yaw < low) && !(yaw > high); };
  if (inWindow(kSnap60, kSnap120)) {
    *snapped = 1;
    return kSnap90;
  }
  if (inWindow(kSnap150, kSnap210)) {
    *snapped = 1;
    return kSnap180;
  }
  if (inWindow(kSnap240, kSnap300)) {
    *snapped = 1;
    return kSnap270;
  }
  if (inWindow(kSnap330, kSnap390)) {
    *snapped = 1;
    return 0.0f;
  }
  return yaw;
}
DETIP_NATIVE(sub_82373978, entityAvatarPinataToySnapYaw);

// entityAvatarPinataToySnapRotation(toy): the toy turned to the nearest quarter turn when it is close to one, its
// matrix rebuilt.
void entityAvatarPinataToySnapRotation(avatarInst_s* toy) {
  uint32_t snapped = 0;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(toy, &rot);
  rot.y = entityAvatarPinataToySnapYaw(rot.y, &snapped);
  if (snapped != 0) {
    avatar::avatarRotSetPYR(toy, &rot);
    avatar::avatarMtxBuild(toy);
  }
}
DETIP_NATIVE(sub_82373918, entityAvatarPinataToySnapRotation);

// entityAvatarPinataToy_meGetMovePosRot(toy, a, pos, b, c, keep): a toy that snaps to the ground has `pos` snapped to
// its surface, unless `keep`. Returns 1.
uint32_t entityAvatarPinataToy_meGetMovePosRot(avatarInst_s* toy, [[maybe_unused]] uint32_t a, ml::mlVec* pos, [[maybe_unused]] uint32_t b, [[maybe_unused]] uint32_t c, int32_t keep) {
  if (ToyStats(toy)->snapsToSurface != 0 && keep == 0) {
    support::supportPinataSurfaceSnapPosition(Placement(toy), pos);
  }
  return 1;
}
DETIP_NATIVE(sub_82376050, entityAvatarPinataToy_meGetMovePosRot);

// entityAvatarPinataToyIsOnSurface(toy, pos): whether `pos` suits a toy: always for a toy that does not snap to the
// ground, never while its juice turns it, else when `pos` snapped to its surface moves less than 2 units.
uint32_t entityAvatarPinataToyIsOnSurface(avatarInst_s* toy, const ml::mlVec* pos) {
  if (ToyStats(toy)->snapsToSurface == 0) {
    return 1;
  }
  if (pinatajuice::JuiceOf(toy)->rotate.flags != 0) {
    return 0;
  }
  ml::mlVec snapped = *pos;
  support::supportPinataSurfaceSnapPosition(Placement(toy), &snapped);
  return ml::mlVecIsNearlyEqual(pos, &snapped, kSnapTolerance) ? 1u : 0u;
}
DETIP_NATIVE(sub_823760A8, entityAvatarPinataToyIsOnSurface);

// entityAvatarPinataToyCanBePlayedWith(toy, actor, toyData): whether the pinata may play with the toy (toyData its
// stats): the toy has a size limit and the pinata is below it, the toy's first anim controller is not paused, the toy's
// user state allows it (not 0 or 5), and the pinata is not immune to fear (its answer to message 452 is not positive).
int32_t entityAvatarPinataToyCanBePlayedWith(avatarInst_s* toy, avatarInst_s* actor, void* toyData) {
  const auto* stats = static_cast<const stats::statsAvatarToy_s*>(toyData);
  const int32_t maxSize = stats->maxUserSize;
  if (maxSize == 0) {
    return 0;
  }
  if (!(static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor)) < maxSize)) {
    return 0;
  }
  if (FirstControllerPaused(toy)) {
    return 0;
  }
  const int32_t state = ToyOf(toy)->data.train.trackmode;  // the user state every kind keeps at this place
  if (state == 0 || state == 5) {
    return 0;
  }
  FloatMsg msg{};
  obj::objMsgInit(&msg.head, kMsgGetFearImmunity);
  avatar::SendMsg(actor, &msg.head);
  return msg.value <= 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_823742C0, entityAvatarPinataToyCanBePlayedWith);

// entityAvatarPinataToyQueryPlay(toy, other): asks `other` whether it plays with the toy (message 19, with the point
// halfway between them): its answer, or 1 when there is no other or it has no class or no surface mask.
uint32_t entityAvatarPinataToyQueryPlay(avatarInst_s* toy, avatarInst_s* other) {
  if (other == nullptr || other->_pinata.tagClass == 0 || other->_deflect.surfaceMask == 0) {
    return 1;
  }
  QueryPlayMsg msg{};
  obj::objMsgInit(&msg.head, kMsgQueryPlay);
  msg.toy = toy;
  msg.minusOne = 0xFFFF;
  msg.answer = 0;
  msg.unknown[0] = 0.0f;
  msg.unknown[1] = 0.0f;
  msg.unknown[2] = 0.0f;
  ml::mlVec toyPos;
  ml::mlVec otherPos;
  avatar::avatarPosGet(toy, &toyPos);
  avatar::avatarPosGet(other, &otherPos);
  msg.meeting = (otherPos + toyPos) * 0.5f;
  avatar::SendMsg(other, &msg.head);
  return msg.answer;
}
DETIP_NATIVE(sub_82374378, entityAvatarPinataToyQueryPlay);

// entityAvatarPinataToyTickReaction(toy): off a client, a toy that makes the pinatas react counts a turn while the
// avatar of its target group is found; every so many turns (its stats') that avatar gets reaction 39 at priority 32000.
// Without it the count starts again.
void entityAvatarPinataToyTickReaction(avatarInst_s* toy) {
  if (live::IsClient()) {
    return;
  }
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  if (stats->pinatasReact == 0) {
    return;
  }
  entityAvatarPinataToyTrain_s& count = ToyOf(toy)->data.train;
  avatarInst_s* owner = support::meFindFlaggedEntryValue(pinataavatar::pinataavatarInstGetTargetGroup(toy));
  if (owner == nullptr) {
    count.numTracksPercherHasPassed = 0;
    return;
  }
  const uint8_t turns = static_cast<uint8_t>(count.numTracksPercherHasPassed + 1);
  count.numTracksPercherHasPassed = turns;
  if (turns < stats->reactTurns) {
    return;
  }
  count.numTracksPercherHasPassed = 0;
  ReactMsg msg{};
  obj::objMsgInit(&msg.head, kMsgReact);
  msg.reaction = kReactPlayed;
  msg.priority = kReactPriority;
  avatar::SendMsg(owner, &msg.head);
}
DETIP_NATIVE(sub_82374480, entityAvatarPinataToyTickReaction);

// entityAvatarPinataToy_meInstDestruct(toy): its game id patch up cancelled (when its stats squash it); a train leaves
// the toys' list, a pod stops its sound.
void entityAvatarPinataToy_meInstDestruct(avatarInst_s* toy) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  Ptr<game::gameIdPatchupTask_s>* task = &part->squashEffect.patchupTask;
  if (stats->canBeSquashed != 0 && task->get() != nullptr) {
    game::gameIdPatchupCancelTask(*task);
    *task = nullptr;
  }
  const int32_t kind = stats->kind;
  if (kind == kToyKindTrain) {
    ds::dsList2_s* toys = entityAvatarPinataToyGetToyList();
    auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(toys->top.get());
    for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(toys->base.get()); entry < end; ++entry) {
      if (entry->get() == toy) {
        ds::dsList2RemoveBlockQuick(toys, entry);
        return;
      }
    }
  } else if (kind == kToyKindPod && part->data.pod.sound != 0) {
    audio::audioCueStop(part->data.pod.sound, 0u);
    part->data.pod.sound = 0;
  }
}
DETIP_NATIVE(sub_82374F68, entityAvatarPinataToy_meInstDestruct);

// entityAvatarPinataToySetAbilities(toy, allowed): the toy's abilities allowed or not together. Ability 10 stays off
// for a toy whose juice has its avatar and whose stats give it a kind other than 0, except the kind 2 toy of tag 2225.
void entityAvatarPinataToySetAbilities(avatarInst_s* toy, uint32_t allowed) {
  uint32_t restricted = allowed;
  const pinatajuice::pinatajuiceInst_s& juice = avatar_support::PinataAvatarOf(toy)->juice;
  const stats::statsManagerUnit_s* unit = juice.statsUnit;
  if (juice.avatar.get() != nullptr && unit != nullptr && unit->common.get() != nullptr) {
    const int32_t kind = stats::StatsAs<stats::statsAvatarToy_s>(unit->common.get())->kind;
    if (kind != 0 && !(kind == kToyKindProp && tags::BehaviourTag(toy->_pinata.tag) == kToyClass2225)) {
      restricted = 0;
    }
  }
  for (const uint32_t ability : kToyAbilities) {
    support::supportPinataMsg_Send_AbilityModify(toy, ability, ability == kToyAbilityRestricted ? restricted : allowed);
  }
}
DETIP_NATIVE(sub_82376220, entityAvatarPinataToySetAbilities);

// entityAvatarPinataToySetMode(toy, mode): leaving the squashed mode undoes a squash still showing; entering it ends at
// once when the squash is already over (else the toy loses its surface mask and abilities); a toy of kind 1 or 2
// updates path finding (it blocks it in every mode but 5); the abilities follow; then its kind's own mode change.
void entityAvatarPinataToySetMode(avatarInst_s* toy, uint32_t mode) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  const uint32_t previous = static_cast<uint32_t>(part->mode);
  if (mode == previous) {
    return;
  }
  uint32_t allowed = 1;
  if (previous == kToyModeSquashed) {
    const int32_t squash = part->squashEffect.mode;
    if (squash == 2 || squash == 3 || squash == 4) {
      support::supportPinataAvatarSquashUndoSquash(&part->squashEffect, toy);
    }
  }
  part->mode = static_cast<int32_t>(mode);
  if (mode == kToyModeSquashed) {
    if (support::supportPinataAvatarSquashUpdateSquashEffect(toy, &part->squashEffect) != 0) {
      entityAvatarPinataToyFinishSquash(toy);
    } else {
      allowed = 0;
      toy->_deflect.surfaceMask = 0;
    }
  }
  if (stats->kind != 0) {
    pinataobj::pinataobjAffectAStar(toy, static_cast<uint32_t>(part->mode) != kToyModeParked ? 1u : 0u);
  }
  entityAvatarPinataToySetAbilities(toy, allowed);
  const int32_t kind = stats->kind;
  if (kind == kToyKindTrain) {
    entityAvatarPinataToyTrainOnModeChange(toy, previous, static_cast<uint32_t>(part->mode));
  } else if (kind == kToyKindPod) {
    entityAvatarPinataToyPod_meOnToyEvent(toy, previous, static_cast<uint32_t>(part->mode));
  } else if (kind == kToyKindProp) {
    entityAvatarPinataToyProp_meOnToyEvent(toy, previous, static_cast<uint32_t>(part->mode));
  }
}
DETIP_NATIVE(sub_82375E10, entityAvatarPinataToySetMode);

// entityAvatarPinataToyFinishSquash(toy): a squash over: the toy goes to mode 0, takes surface mask 4 again, its squash
// is reset (the original gives the squash no avatar), its abilities come back and it settles on the ground.
void entityAvatarPinataToyFinishSquash(avatarInst_s* toy) {
  entityAvatarPinataToySetMode(toy, 0u);
  toy->_deflect.surfaceMask = 4;
  support::supportPinataAvatarSquash_meSetMode(nullptr, &ToyOf(toy)->squashEffect, 1);
  entityAvatarPinataToySetAbilities(toy, 1u);
  entityAvatarPinataToy_meSnapToGround(toy, 0u);
}
DETIP_NATIVE(sub_82375FF0, entityAvatarPinataToyFinishSquash);

// entityAvatarPinataToySetPlayAction(toy, on): the toy's play action (3) offered as 171 while on, 172 while off: asked
// of the toy (message 296, the query inlined) and changed when it differs.
void entityAvatarPinataToySetPlayAction(avatarInst_s* toy, uint32_t on) {
  const uint32_t action = PlayAction(on);
  uint32_t result[4] = {};
  support::supportPinataMsgActionQuery_s msg{};
  obj::objMsgInit(&msg.head, kMsgActionQuery);
  msg.slot = 0;
  msg.group = kActionPlay;
  msg.action = result;
  msg.answer = 0;
  avatar::SendMsg(toy, &msg.head);
  SetPlayAction(toy, result, action);
}
DETIP_NATIVE(sub_82375F48, entityAvatarPinataToySetPlayAction);

// entityAvatarPinataToySetActions(toy, on): a toy with actions allows both play abilities (171 and 172) and offers the
// play action as 171 while on, 172 while off.
void entityAvatarPinataToySetActions(avatarInst_s* toy, uint32_t on) {
  if (ToyStats(toy)->hasActions == 0) {
    return;
  }
  support::supportPinataMsg_Send_AbilityModify(toy, kPlayOn, 1u);
  support::supportPinataMsg_Send_AbilityModify(toy, kPlayOn + 1, 1u);
  const uint32_t action = PlayAction(on);
  uint32_t result[4] = {};
  support::supportPinataMsg_Send_ActionQuery(toy, kActionPlay, 0u, result);
  SetPlayAction(toy, result, action);
}
DETIP_NATIVE(sub_82376158, entityAvatarPinataToySetActions);

// entityAvatarPinataToy_meInstTick(toy): a squashed toy whose squash is over comes back; then its kind's tick (kind 2,
// when not a decoy, moves on from anim states 1 and 3 once their anim ends); then the pinata avatar's tick.
void entityAvatarPinataToy_meInstTick(avatarInst_s* toy) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  if (static_cast<uint32_t>(part->mode) == kToyModeSquashed && support::supportPinataAvatarSquashUpdateSquashEffect(toy, &part->squashEffect) != 0) {
    entityAvatarPinataToyFinishSquash(toy);
  }
  const int32_t kind = stats->kind;
  if (kind == kToyKindTrain) {
    entityAvatarPinataToyTrainTick(toy);
  } else if (kind == kToyKindPod) {
    entityAvatarPinataToyPod_meTick(toy);
  } else if (kind == kToyKindProp && support::supportPinataObjIsDecoy(toy) == 0) {
    const int32_t state = part->data.prop.animState;
    if ((state == 1 || state == 3) && avatar::avatarAnimIsStreamAtEnd(toy, 0u) != 0) {
      entityAvatarPinataToyProp_meSetMode(toy, state == 1 ? 2u : 4u);
    }
  }
  pinataavatar::pinataavatarInstTick(toy);
}
DETIP_NATIVE(sub_82375030, entityAvatarPinataToy_meInstTick);

namespace {

constexpr const char* kAnimWibble = "wibble";
constexpr const char* kAnimClose = "close";
constexpr const char* kAnimWobble = "wobble";
constexpr const char* kAnimMove = "move";
constexpr const char* kAnimTurnRight = "turnright";
constexpr const char* kAnimTurnLeft = "turnleft";
constexpr const char* kAnimTurntableSpin = "turntablespin";
constexpr const char* kCueTrapEscape = "XACT_CUE_ALERTS_TRAP_ESCAPE";
constexpr const char* kCueConveyorToy = "XACT_CUE_CONVEYORTOY_ACTIVE";
constexpr uint32_t kCueNameSize = 128;
constexpr const char* kSliderTrainSpeed = "trainspeed";

// The trap's actions.
constexpr uint32_t kActionSet = 176;      // set the trap (bait it)
constexpr uint32_t kActionRelease = 177;
constexpr uint32_t kActionCollect = 178;
constexpr uint32_t kMsgCaught = 713;      // sent to the animal a released trap held

// The train's sound channel and the classes it meets.
constexpr uint32_t kChannelToy = 4;
constexpr int32_t kClassTrainStation = 2235;
constexpr int32_t kClassPavingFirst = 1428;  // the track pavings
constexpr int32_t kClassPavingLast = 1432;
constexpr float kRiderValueScale = std::bit_cast<float>(0x37422E45u);  // 0x82161198
constexpr float kMinusEighthTurn = std::bit_cast<float>(0xBF490FDBu);  // 0x82161510
constexpr float kEighthTurn = std::bit_cast<float>(0x3F490FDBu);       // 0x821613E4
constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0

// The traps manager's trap whose avatar is `trap`, null when it has none.
traps::trapsManagerTrap_s* FindTrapData(avatarInst_s* trap) {
  ds::dsList2_s* list = traps::trapsManagerGetTraps();
  auto* end = reinterpret_cast<traps::trapsManagerTrap_s*>(list->top.get());
  for (auto* data = reinterpret_cast<traps::trapsManagerTrap_s*>(list->base.get()); data < end; ++data) {
    if (data->avatar.get() == trap) {
      return data;
    }
  }
  return nullptr;
}

// Whether `avatar` is one of the track pavings.
bool IsTrackPaving(const avatarInst_s* avatar) {
  if (avatar == nullptr) {
    return false;
  }
  const int32_t tag = avatar->_pinata.tag;
  return tag >= kClassPavingFirst && tag <= kClassPavingLast;
}

// The position of an avatar's first model locator of `id`, through its matrix and pose.
void LocatorPosition(avatarInst_s* avatar, uint32_t id, ml::mlVec* pos) {
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(avatar, id);
  model::modelInst_s* draw = avatar->_model.draw;
  const anim::animPose_s* pose = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
  db::dbLocatorGetPosition(locator, &avatar->_mtx.basis, pose, pos);
}

// A cue name in a 128 byte buffer, the rest cleared (the original copies the string and sets the rest).
struct CueName {
  char name[kCueNameSize];
};

CueName MakeCueName(const char* text) {
  CueName cue{};
  std::memcpy(cue.name, text, std::strlen(text) + 1);
  return cue;
}

}  // namespace

// entityAvatarPinataTrap_meSetMode(trap, mode): leaving mode 5 takes the collect and release actions away; then by the
// new mode: 2 plays "default"; 3 (baited) takes the set action away, waits its stats' time and plays "wibble"; 4 plays
// "close"; 5 (caught) waits its stats' caught time, offers the play action as 177 and both actions, and plays "wobble"
// when it holds an animal; 6 (escaped) plays the escape alert through the scene.
void entityAvatarPinataTrap_meSetMode(avatarInst_s* trap, int32_t mode) {
  entityAvatarPinataTrapInst_s* part = TrapOf(trap);
  const stats::statsAvatarTrap_s* stats = TrapStats(trap);
  if (part->mode == kTrapModeCaught) {
    support::supportPinataMsg_Send_AbilityModify(trap, kActionCollect, 0u);
    support::supportPinataMsg_Send_AbilityModify(trap, kActionRelease, 0u);
  }
  part->mode = mode;
  switch (mode) {
    case kTrapModeSet:
      avatar::PlayAnim(trap, kAnimDefault);
      break;
    case kTrapModeBaited:
      support::supportPinataMsg_Send_AbilityModify(trap, kActionSet, 0u);
      part->timer = stats->wibbleTime;
      avatar::PlayAnim(trap, kAnimWibble);
      break;
    case kTrapModeClosing:
      avatar::PlayAnim(trap, kAnimClose);
      break;
    case kTrapModeCaught: {
      part->timer = stats->wobbleTime;
      uint32_t result[4] = {};
      support::supportPinataMsg_Send_ActionQuery(trap, kActionPlay, 1u, result);
      result[0] = kActionRelease;
      result[3] = 1;
      support::supportPinataMsg_Send_ActionModify(trap, kActionPlay, 1u, result);
      support::supportPinataMsg_Send_AbilityModify(trap, kActionCollect, 1u);
      support::supportPinataMsg_Send_AbilityModify(trap, kActionRelease, 1u);
      if (part->animalTrapped != 0) {
        avatar::PlayAnim(trap, kAnimWobble);
      }
      break;
    }
    case kTrapModeEscaped: {
      const CueName cue = MakeCueName(kCueTrapEscape);
      app::appScene_s* scene = trap->scene;
      const uint32_t token = audio::audioCueIdGetToken(cue.name);
      scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
      break;
    }
    default:
      break;
  }
}
DETIP_NATIVE(sub_82376A50, entityAvatarPinataTrap_meSetMode);

// entityAvatarPinataTrap_meHandleActionExecuteMessage(trap, msg): the action executed is handled and marked done:
// collect (178) sends the trap and closes it (7); release (177) makes a crate of the trap's tag in the top garden scene
// at its position, tells the animal it held (713), tells the traps manager (on a client) and lets it escape (6); set
// (176) clears the trap's catch, scares the animal walking in and baits it (3). Retail quirk: a trap the manager does
// not know works on its data at guest address 0; natively that data is null.
void entityAvatarPinataTrap_meHandleActionExecuteMessage(avatarInst_s* trap, obj::objMsg_s* msg) {
  auto* execute = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
  const uint32_t action = execute->action->action;
  if (action == kActionCollect) {
    traps::trapsManagerTrapReadyToBeSent(trap, 0u, 1u);
    entityAvatarPinataTrap_meSetMode(trap, kTrapModeCollected);
    execute->answer = 1;
    return;
  }
  if (action == kActionRelease) {
    traps::trapsManagerTrap_s* data = FindTrapData(trap);
    app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
    avatarInst_s* crate = support::supportPinataCrateCreateRegular(scene, data->trapTag);
    data->crate = crate;
    avatar::avatarPosSet(crate, &data->pos);
    avatarInst_s* animal = data->animal;
    if (animal != nullptr) {
      support::supportPinataMsgEmpty_s caught{};
      obj::objMsgInit(&caught.head, kMsgCaught);
      avatar::SendMsg(animal, &caught.head);
    }
    if (live::IsClient()) {
      traps::trapsManagerNetSendTrapCatch(data->trapTag, 1, data->sceneId, &data->pos, 1u);
    }
    entityAvatarPinataTrap_meSetMode(trap, kTrapModeEscaped);
    execute->answer = 1;
    return;
  }
  if (action == kActionSet) {
    traps::trapsManagerTrap_s* data = FindTrapData(trap);
    data->animalTrapped = 0;
    data->trapTriggered = 1;
    data->animalEscape = 0;
    avatarInst_s* animal = data->animal;
    if (animal != nullptr) {
      support::supportPinataMsg_Send_SetScared(animal, &data->pos, data->avatar, 1u, 1.0f);
    }
    TrapOf(trap)->animalTrapped = data->animalTrapped;
    entityAvatarPinataTrap_meSetMode(trap, kTrapModeBaited);
    execute->answer = 1;
  }
}
DETIP_NATIVE(sub_82376898, entityAvatarPinataTrap_meHandleActionExecuteMessage);

// entityAvatarPinataToyTrainSetSpeed(toy, avatar) (name proposed): the train's speed. Running (not in state 0 or 5), a
// found owner sets it from the garden's played time against its juice's (mapped into the stats' speed range, less a
// share per rider, no lower than the lowest), and the engine's sound follows it (a cue's "trainspeed" slider, or the
// sound started when none plays); stopped, its sound is released. Off a client the speed scale becomes 1 over the
// speed; the avatar's anim cycle follows it.
void entityAvatarPinataToyTrainSetSpeed(avatarInst_s* toy, avatarInst_s* avatar) {
  entityAvatarPinataToyTrain_s& train = ToyOf(toy)->data.train;
  const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(avatar);
  const stats::statsAvatarToy_s* toyStats = ToyStats(toy);
  const stats::statsAvatarToySpeeds_s& speeds = toyStats->speeds;
  avatarInst_s* owner = support::meFindFlaggedEntryValue(pinataavatar::pinataavatarInstGetTargetGroup(avatar));
  float speed = speeds.base;
  avatar::avatarSfxChannel_s& channel = avatar->_sfx.channelData[kChannelToy];
  const int32_t state = train.trackmode;
  if (state == 0 || state == 5) {
    if (channel.sfxUnit.sfxRef != 0) {
      scene::sceneSfxUnitRelease(&avatar->scene->sfx, &channel.sfxUnit);
    }
  } else {
    if (owner != nullptr) {
      const ds::dsList_s* accessories = pinataactor::pinataactorGetAccessoryList(owner);
      const int32_t count = accessories != nullptr ? static_cast<int32_t>(accessories->listSize) : 0;
      const garden::gardenMain_s* garden = owner->scene->game->garden;
      const float value = (garden::gardenMainGetPlayedSeconds(garden) - pinatajuice::JuiceOf(owner)->creationPlayedTime) * kRiderValueScale;
      const float mapped = ml::mlMap(value, 0.0f, speeds.gardenValueTop, speeds.base, speeds.highest);
      train.targetSpeed = mapped;
      const float riderShare = speeds.riderShare * static_cast<float>(count);
      train.targetSpeed = mapped - riderShare * mapped;
      speed = std::max(train.targetSpeed, speeds.lowest);
      train.targetSpeed = speed;
    }
    app::appScene_s* scene = avatar->scene;
    if (scene != nullptr) {
      const uint32_t cue = channel.sfxUnit.sfxRef;
      if (cue != 0) {
        const float highest = speeds.highest;
        const float lowest = speeds.lowest;
        float slider = 1.0f;
        if (!(highest == lowest)) {
          const float share = (speed - lowest) / (highest - lowest);
          if (!(share > 1.0f)) {
            slider = std::max(0.0f, share);
          }
        }
        audio::audioCueSetSliderValue(cue, kSliderTrainSpeed, slider);
      } else {
        const uint32_t* sound = &toyStats->engineCue;
        if (*sound != 0 && scene::sceneSfxUnitIsActiveOrPending(&scene->sfx, &channel.sfxUnit) == 0) {
          ml::mlVec pos;
          avatar::avatarPosGet(avatar, &pos);
          avatar::avatarSfxRequestExec(avatar, kChannelToy, sound, &pos, 0u, 0u, 1.0f);
        }
      }
    }
  }
  if (!live::IsClient()) {
    train.targetSpeed = 1.0f / speed;
    train.trainSpeed = train.targetSpeed;
  }
  anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0u, train.trainSpeed * cycle);
  }
}
DETIP_NATIVE(sub_823736E0, entityAvatarPinataToyTrainSetSpeed);

// entityAvatarPinataToyTrainSetState(toy, state, force) (name proposed): unless forced, the first anim controller is
// paused while stopped (state 0) and let go otherwise; then the state's anim: "default" when stopped (unless an anim
// is on the controller, and paused then) or parked (5), "move" when it starts moving (from another state),
// "turnright", "turnleft" or "turntablespin" while turning, those four after the train is snapped to a quarter turn.
// Then the state is kept and the speed set.
void entityAvatarPinataToyTrainSetState(avatarInst_s* toy, int32_t state, int32_t force) {
  entityAvatarPinataToyTrain_s& train = ToyOf(toy)->data.train;
  if (force == 0) {
    anim::animMixer_s* mixer = toy->_anim.mixer;
    if (state != 0) {
      if (mixer != nullptr && FirstControllerPaused(toy)) {
        AdjustControllerPause(mixer, -1);
      }
    } else if (mixer != nullptr && !FirstControllerPaused(toy)) {
      AdjustControllerPause(mixer, 1);
    }
  }
  switch (state) {
    case 0: {
      const anim::animCtrl_s* controller = FirstController(toy);
      if (controller != nullptr && std::bit_cast<uint64_t>(controller->state.animAid) != 0) {
        break;
      }
      avatar::PlayAnim(toy, kAnimDefault);
      anim::animMixer_s* after = toy->_anim.mixer;
      if (after != nullptr && !FirstControllerPaused(toy)) {
        AdjustControllerPause(after, 1);
      }
      break;
    }
    case 1:
      entityAvatarPinataToySnapRotation(toy);
      if (train.trackmode != 1) {
        avatar::PlayAnim(toy, kAnimMove);
      }
      break;
    case 2:
      entityAvatarPinataToySnapRotation(toy);
      avatar::PlayAnim(toy, kAnimTurnRight);
      break;
    case 3:
      entityAvatarPinataToySnapRotation(toy);
      avatar::PlayAnim(toy, kAnimTurnLeft);
      break;
    case 4:
      entityAvatarPinataToySnapRotation(toy);
      avatar::PlayAnim(toy, kAnimTurntableSpin);
      break;
    case 5:
      avatar::PlayAnim(toy, kAnimDefault);
      break;
    default:
      break;
  }
  train.trackmode = state;
  entityAvatarPinataToyTrainSetSpeed(toy, toy);
}
DETIP_NATIVE(sub_82373440, entityAvatarPinataToyTrainSetState);

// entityAvatarPinataToyTrainFindBlocker(toy, stats, hit, count, from, rot, out) (name proposed): among the `count` hits
// (the hit workspace's contacts) the first pinata in front of the train (within an eighth of a turn of its yaw, seen
// from `from`) that is no decoy, not of classes 32, 37 or 44, carried by nobody and not one of the train's riders (its
// deflect ignore list) goes in *out; a station (2235) stops the search with 0. A pinata of class 35 is passed over
// after that; another one blocks (1) unless it can play with the toy and wants to (0); a pinata of tag 2225 standing
// off the track pavings does not block while the train is on them. Returns 0 when nothing blocks.
uint32_t entityAvatarPinataToyTrainFindBlocker(avatarInst_s* toy, const stats::statsAvatarToy_s* stats, scene::sceneObjHitWorkspace_s* hit, int32_t count, const ml::mlVec* from, const ml::mlRot_s* rot, avatarInst_s** out) {
  garden::gardenMain_s* surface = avatar_support::PinataAvatarOf(toy)->juice.garden;
  ml::mlVec pos;
  LocatorPosition(toy, 5u, &pos);
  const bool onTrack = IsTrackPaving(garden::gardenPavingIsPavingPresentAtPos(surface, &pos));
  for (int32_t i = 0; i < count; ++i) {
    avatarInst_s* pinata = hit->contacts[i].avatar;
    if (support::supportPinataObjIsDecoy(pinata) != 0) {
      continue;
    }
    const int32_t tagClass = static_cast<int32_t>(pinata->_pinata.tagClass);
    if (tagClass == 32 || tagClass == 44 || tagClass == 37) {
      continue;
    }
    if (tags::BehaviourTag(pinata->_pinata.tag) == kClassTrainStation) {
      return 0;
    }
    if (pinatajuice::JuiceOf(pinata)->pickup.pickedUpBy.id.id != 0) {
      continue;
    }
    bool rider = false;
    const ds::dsList_s* riders = toy->_deflect.ignoreList;
    if (riders != nullptr) {
      const auto* end = reinterpret_cast<const Ptr<avatarInst_s>*>(riders->top.get());
      for (const auto* entry = reinterpret_cast<const Ptr<avatarInst_s>*>(riders->base.get()); entry < end; ++entry) {
        if (entry->get() == pinata) {
          rider = true;
          break;
        }
      }
    }
    if (rider) {
      continue;
    }
    avatar::avatarPosGet(pinata, &pos);
    float yaw;
    ml::mlVecGetYawTo(from, &pos, &yaw);
    const float turns = (yaw - rot->y) * ml::kInverseTwoPi;
    const int64_t whole = fpu::ConvertToInt64(turns);
    const float wholeTurns = static_cast<float>(static_cast<double>(whole));
    const float offset = static_cast<float>((static_cast<double>(turns) - static_cast<double>(wholeTurns)) * kTwoPiDouble);
    if (offset < kMinusEighthTurn || offset > kEighthTurn) {
      continue;
    }
    *out = pinata;
    if (tagClass == 35) {
      continue;
    }
    if (entityAvatarPinataToyCanBePlayedWith(toy, pinata, const_cast<stats::statsAvatarToy_s*>(stats)) != 0 && entityAvatarPinataToyQueryPlay(toy, pinata) != 0) {
      return 0;
    }
    if (tags::BehaviourTag(pinata->_pinata.tag) != kToyClass2225) {
      return 1;
    }
    if (IsTrackPaving(garden::gardenPavingIsPavingPresentAtPos(avatar_support::PinataAvatarOf(pinata)->juice.garden, &pos))) {
      return 1;
    }
    return onTrack ? 0u : 1u;
  }
  return 0;
}
DETIP_NATIVE(sub_82374070, entityAvatarPinataToyTrainFindBlocker);

// entityAvatarPinataToyTrainIsBlocked(toy, otherwise, out) (name proposed): for each of the train's kind 4 volumes,
// moved with the train from its origin, the moving and the static sphere tests are run (the train itself listed to be
// ignored) and searched for a blocker (entityAvatarPinataToyTrainFindBlocker); the hit workspace is unlocked after. A
// station gives 0; while the train's world flag differs from the scene's tick parity it gives `otherwise`.
uint32_t entityAvatarPinataToyTrainIsBlocked(avatarInst_s* toy, uint32_t otherwise, avatarInst_s** out) {
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  if (tags::BehaviourTag(toy->_pinata.tag) == kClassTrainStation) {
    return 0;
  }
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const app::appScene_s* flagsScene = toy->scene->game->flagsScene;
  if (((flagsScene->timer.elapsedTicks ^ part->worldFlag) & 1u) != 0) {
    return otherwise;
  }
  const entityAvatarPinataToyTrain_s& train = part->data.train;
  ml::mlVec pos;
  ml::mlVec centre;
  ml::mlVec moved;
  ml::mlRot_s rot;
  avatar::avatarPosGet(toy, &pos);
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&toy->scene->objhit);
  model::modelInst_s* draw = toy->_model.draw;
  const anim::animPose_s* pose = draw != nullptr ? gl::glModelGetPose(draw) : nullptr;
  avatar::avatarRotGetPYR(toy, &rot);
  uint32_t result = 0;
  // The volumes as the db module types them (dbModelVolume_s is avatar::avatarVolumeUnit_s); the guest passes the
  // next search a sixth word, 1, unread.
  const auto* first = reinterpret_cast<const db::dbModelVolume_s*>(avatar::avatarVolumeGetFirstVolumeUnitMatching(toy, 4u, 0u, 0xFFFFFFFFu, 1u));
  for (const db::dbModelVolume_s* volume = first; volume != nullptr; volume = db::avatarVolumeFindUnit(toy, volume, 4u, 0u, 0xFFFFFFFFu)) {
    const float radius = db::meSphereTransform(volume, &toy->_mtx.basis, pose, &centre);
    const ml::mlVec copy = pos;
    moved = {centre.x + (pos.x - train.storedPrevWp.x), centre.y + (copy.y - train.storedPrevWp.y), centre.z + (copy.z - train.storedPrevWp.z)};
    *static_cast<Ptr<avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = toy;
    const int32_t moving = scene::sceneObjHitTestMovingSphereVol(hit, &centre, &moved, radius, 4u);
    if (entityAvatarPinataToyTrainFindBlocker(toy, stats, hit, moving, &pos, &rot, out) != 0) {
      result = 1;
      break;
    }
    const int32_t standing = scene::sceneObjHitTestStaticSphereVol(hit, &moved, radius, 4u);
    if (entityAvatarPinataToyTrainFindBlocker(toy, stats, hit, standing, &pos, &rot, out) != 0) {
      result = 1;
      break;
    }
  }
  scene::sceneObjHitUnlock(hit);
  return result;
}
DETIP_NATIVE(sub_82373DC0, entityAvatarPinataToyTrainIsBlocked);

namespace {

constexpr uint32_t kLocatorFront = 5;      // the model locator the train looks for pavings under
constexpr uint32_t kLocatorSweet = 19;     // the model locator the sweet drops from
constexpr int32_t kClassTrainFirst = 2225;  // the trains
constexpr int32_t kClassTrainLast = 2226;
constexpr int32_t kToyModeBlocked = 4;
constexpr int32_t kKindTrain = 42;         // the trains' class (meMatchPinataClass)
constexpr float kNeighbourRadius = 32.0f;  // 0x8210A9EC
constexpr float kThrowScale = 30.0f;       // 0x820E74F4
constexpr float kThrowHeight = 150.0f;     // 0x82161730
constexpr float kThrowSpread = 10.0f;      // 0x8210A9F4
constexpr float kThrowSpreadHalf = 5.0f;   // 0x820E6E90

// |a - b| as the original's subtract and negate, wrapping.
int32_t Distance(int32_t a, int32_t b) {
  const uint32_t d = static_cast<uint32_t>(a) - static_cast<uint32_t>(b);
  return static_cast<int32_t>(static_cast<int32_t>(d) < 0 ? 0u - d : d);
}

}  // namespace

// entityAvatarPinataToyTrainFindAdjacentTrain(toy) (name proposed): a moving train whose front is over a track paving
// other than the one it is on looks for another train one paving cell ahead of it or beside it: within 32 of it, not its
// last neighbour, not a decoy and not blocked. The one found becomes its neighbour and is returned; null when none is.
avatarInst_s* entityAvatarPinataToyTrainFindAdjacentTrain(avatarInst_s* toy) {
  entityAvatarPinataToyTrain_s& train = ToyOf(toy)->data.train;
  const scene::scenePinataSearchFlags_s search{0u, 4u, 0u};
  garden::gardenMain_s* garden = avatar_support::PinataAvatarOf(toy)->juice.garden;
  ml::mlVec pos;
  LocatorPosition(toy, kLocatorFront, &pos);
  avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(garden, &pos);
  if (!IsTrackPaving(paving) || paving == train.paving.get() || train.trackmode != 1) {
    return nullptr;
  }
  app::appScene_s* scene = toy->scene;
  const int32_t tag[2] = {kKindTrain, 1};
  ds::dsList2_s found{};
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 0, 0);
  // The original looks the kind up in the class types, since it is not 46 (any): only actors when its type is 1.
  const uint32_t onlyActors = scene::scenePinataClassType(kKindTrain) == 1 ? 1u : 0u;
  scene::meFindClose(scene, toy, nullptr, onlyActors, scene::meMatchPinataClass, tag, &search, 0u, kNeighbourRadius, nullptr, 1u, nullptr, nullptr, &found);
  if (found.top.get() == found.base.get()) {
    ds::dsList2Destruct(&found);
    return nullptr;
  }
  // The train's cell and the paving's cell, through the same position local (its rotation is read there first).
  int32_t column = 0;
  int32_t row = 0;
  int32_t otherColumn = 0;
  int32_t otherRow = 0;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(toy, &rot);
  avatar::avatarPosGet(toy, &pos);
  garden::gardenPaving_meGetPavingArrayIndicesForPos(garden, &pos, &column, &row);
  avatar::avatarPosGet(paving, &pos);
  garden::gardenPaving_meGetPavingArrayIndicesForPos(garden, &pos, &otherColumn, &otherRow);
  const int32_t trainColumn = column;
  const int32_t trainRow = row;
  const int32_t columnStep = Distance(trainColumn, otherColumn);
  const int32_t rowStep = Distance(trainRow, otherRow);
  auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(found.top.get());
  for (auto* entry = reinterpret_cast<Ptr<avatarInst_s>*>(found.base.get()); entry < end; ++entry) {
    avatarInst_s* other = *entry;
    if (other == train.interactToy.get() || support::supportPinataObjIsDecoy(other) != 0 || ToyOf(other)->mode == kToyModeBlocked) {
      continue;
    }
    const int32_t otherTag = tags::BehaviourTag(other->_pinata.tag);
    if (otherTag < kClassTrainFirst || otherTag > kClassTrainLast) {
      continue;
    }
    // The other train's cell, its column into the train's row local (the original reuses it) and its row into the
    // paving's.
    avatar::avatarPosGet(other, &pos);
    garden::gardenPaving_meGetPavingArrayIndicesForPos(garden, &pos, &row, &otherRow);
    const int32_t columnGap = Distance(trainColumn, row);
    const int32_t rowGap = Distance(trainRow, otherRow);
    if (rowGap + columnGap != 1) {
      continue;
    }
    // One cell away along the axis the train's paving lies off it, or across it.
    if ((columnStep != 0 && rowGap != 0) || (rowStep != 0 && columnGap != 0)) {
      avatar::avatarRotGetPYR(other, &rot);
      ds::dsList2Destruct(&found);
      train.interactToy = other;
      return other;
    }
  }
  ds::dsList2Destruct(&found);
  return nullptr;
}
DETIP_NATIVE(sub_82373A88, entityAvatarPinataToyTrainFindAdjacentTrain);

// entityAvatarPinataToyTrainTickSweetDrop(toy) (name proposed): off a client, a train due to drop a sweet counts its
// timer down; when it runs out a sweet of the stats' tag appears at the train's sweet locator, is thrown toward the
// track's origin side (30 times the offset, give or take 5, from a height of 150), remembers the train, and the stats'
// fx plays there.
void entityAvatarPinataToyTrainTickSweetDrop(avatarInst_s* toy) {
  entityAvatarPinataToyTrain_s& train = ToyOf(toy)->data.train;
  if (live::IsClient() || train.createSweet == 0 || std::bit_cast<uint32_t>(train.sweetCreateTimer) == 0) {
    return;
  }
  const float left = train.sweetCreateTimer - toy->_timer.secs;
  train.sweetCreateTimer = std::max(left, 0.0f);
  if (!(train.sweetCreateTimer == 0.0f)) {
    return;
  }
  const stats::statsAvatarToy_s* toyStats = ToyStats(toy);
  ml::mlRot_s rot{0.0f, 0.0f, 0.0f};
  ml::mlVec pos;
  const db::dbLocatorUnit_s* locator = avatar::avatarModelLocatorGetFirst(toy, kLocatorSweet);
  avatar::avatarModelLocatorGetPosition(toy, locator, &pos);
  avatarInst_s* sweet = spawn::spawn_supportPinataCreateGeneral(toy->scene, &pos, &rot, 1.0f, toyStats->sweetTag, 1.0f, 0u);
  const float dx = pos.x - train.storedPrevWp.x;
  const float dz = pos.z - train.storedPrevWp.z;
  const float throwX = dx * kThrowScale;
  const float throwZ = dz * kThrowScale;
  const float x = throwX + ml::RandomUnit() * kThrowSpread - kThrowSpreadHalf;
  const float z = throwZ + ml::RandomUnit() * kThrowSpread - kThrowSpreadHalf;
  const ml::mlVec throwAt{x, kThrowHeight, z};
  support::supportPinataAvatarSweet_s* part = avatar_support::EntityPartOf<support::supportPinataAvatarSweet_s>(sweet);
  support::supportPinataAvatarSweetSetInitialActionRestOnFloor(sweet, part, &throwAt, 1u, 0u);
  ml::mlVec& velocity = avatar_support::PinataAvatarOf(sweet)->velocity;
  velocity = {x, kThrowHeight, z};
  part->rotation = rot;
  part->trainToIgnore = toy;
  ds::dsList2_s* droppers = &part->avatarIgnoreHitsList;
  if (droppers->blockSize == 0) {  // the original also makes it when its base is -1, which a native list never holds
    ds::dsList2ConstructX(droppers, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 0, 0);
  }
  *static_cast<Ptr<avatarInst_s>*>(ds::dsList2Insert(droppers)) = toy;
  if (std::bit_cast<uint64_t>(toyStats->sweetDropFx) != 0) {
    support::supportFxNextGenQuickPos(toy->scene, toyStats->sweetDropFx, &pos);
  }
  train.createSweet = 0;
}
DETIP_NATIVE(sub_82374550, entityAvatarPinataToyTrainTickSweetDrop);

// entityAvatarPinataToy_meInstConstruct(toy, params, loading): the toy's juice calls (its surface check; a toy of kind 1
// or 2 keeps the place check it has, the others take anything; the impact handlers), no train or pod yet and its world
// flag clear, its squash set up when its stats ask for one; a new toy is snapped to its nearest axis when it snaps to
// the ground, goes to mode 0 and gets its abilities. Then by kind: 0 builds its train (and loses net property 2), 1
// offers its actions, keeps its pod in place, plays its conveyor sound (tag 2237) and goes to mode 2, 2 offers its
// actions, keeps its prop in place and goes to mode 2 (both new ones; both set net property 2). Its net sync's can
// update is worked out again. Returns 1.
uint32_t entityAvatarPinataToy_meInstConstruct(avatarInst_s* toy, const obj::objParams_s* params, int32_t loading) {
  constexpr int32_t kClassConveyor = 2237;
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const int32_t kind = ToyStats(toy)->kind;
  pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(toy);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstSetSurfaceCheck(juice, entityAvatarPinataToyIsOnSurface);
    const bool takesAnything = !(kind > 0 && kind <= 2);
    if (takesAnything) {
      pinatajuice::pinatajuiceInstSetPlaceCheck(juice, PlaceAnything);
    }
    juice->onImpact = meOnImpact_4;
    pinatajuice::pinatajuiceInstSetOnImpactHard(juice, meOnImpact_4);
  }
  part->train = nullptr;
  part->pod = nullptr;
  part->worldFlag = 0;
  const stats::statsAvatarToy_s* stats = ToyStats(toy);
  if (stats->canBeSquashed != 0) {
    const auto* own = avatar_support::EntityParamsOf<entityAvatarPinataToyParams_s>(params);
    support::supportPinataAvatarSquashInitSquashEffect(toy, &part->squashEffect, own->squashAsset);  // the guest also passes 140 and 139, unread
  }
  if (loading == 0) {
    if (ToyStats(toy)->snapsToSurface != 0) {
      pinataobj::pinataobjSnapToAxis(toy, pinatajuice::meGetAxisClosestToCurrentAngle(pinatajuice::JuiceOf(toy)));
    }
    entityAvatarPinataToySetMode(toy, 0u);
    entityAvatarPinataToySetAbilities(toy, 1u);
  }
  const int32_t toyKind = stats->kind;
  if (static_cast<uint32_t>(toyKind) >= 3) {
    return 1;
  }
  obj::objInst_s* inst = avatar_support::AsObj(toy);
  if (toyKind == kToyKindTrain) {
    entityAvatarPinataToyTrain_meInstConstruct(toy, params, loading);
    inst->_netsync.properties &= ~2u;
  } else {
    entityAvatarPinataToySetActions(toy, 0u);
    if (toyKind == kToyKindPod) {
      part->data.pod.user = nullptr;
      part->pod = &part->data.pod;
      if (tags::BehaviourTag(toy->_pinata.tag) == kClassConveyor) {
        const CueName cue = MakeCueName(kCueConveyorToy);
        part->data.pod.sound = static_cast<uint32_t>(avatar::avatarSfxRequestExecDefault(toy, kChannelToy, cue.name, 0u, 0u, 0u, 1.0f));
      }
      part->data.pod.flag = 0;
    } else {
      part->prop = &part->data.prop;
    }
    if (loading == 0) {
      entityAvatarPinataToySetMode(toy, 2u);
    }
    inst->_netsync.properties |= 2u;
  }
  inst->_netsync.canUpdate = obj::meObjNetSyncCanSyncAtAll(inst);
  return 1;
}
DETIP_NATIVE(sub_82374D00, entityAvatarPinataToy_meInstConstruct);

namespace {

// A structure the toy points to (its train, pod or prop): between a begin and an end (not checked) through its own
// serialiser; a failed begin on a read stream clears the pointer and leaves the stream's success as it was.
template <typename T>
void SerialiseToyPart(serialise::serialiseStream_s* stream, Ptr<T>* field, const char* name, uint32_t nodeType, int32_t (*serialise)(serialise::serialiseStream_s*, T*)) {
  if (serialise::serialiseStreamRW_BeginStructureX(stream, field->get(), name, nodeType, 1u) != 0) {
    serialise(stream, field->get());
    serialise::serialiseStreamRW_EndStructureX2(stream);
  } else if (stream->streamType == serialise::kStreamRead) {
    *field = nullptr;
  }
}

}  // namespace

// entityAvatarPinataToyInst_Serialise(stream, toy): a toy: mode, serialiseTrain, serialisePod, serialiseProp,
// squashEffect, timer.
int32_t entityAvatarPinataToyInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* toy) {
  using namespace serialise;
  constexpr uint32_t kNodeTrain = 9034;
  constexpr uint32_t kNodePod = 9032;
  constexpr uint32_t kNodeProp = 9033;
  constexpr uint32_t kNodeSquash = 0xFFFFB400u;  // -19456
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataToyInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  SerialiseToyPart(stream, &part->train, "serialiseTrain", kNodeTrain, entityAvatarPinataToyTrain_Serialise);
  SerialiseToyPart(stream, &part->pod, "serialisePod", kNodePod, entityAvatarPinataToyPod_Serialise);
  SerialiseToyPart(stream, &part->prop, "serialiseProp", kNodeProp, entityAvatarPinataToyProp_Serialise);
  RWStructure(stream, &part->squashEffect, "squashEffect", kNodeSquash, 1u, support::supportPinataAvatarSquashScaleEffect_Serialise);
  RWFloat(stream, &part->timer, "timer");
  return 1;
}
DETIP_NATIVE(sub_82376338, entityAvatarPinataToyInst_Serialise);

namespace {

constexpr int32_t kTagHeavy = 42;  // a pinata of this class sizes itself by its stats' byte +856

// Message 513 told to every rider (the toy's deflect ignore list). Retail quirk: an empty slot is removed only when
// the list's base is null, and the walk then steps back onto the same slot.
void TellRiders(avatarInst_s* toy) {
  ds::dsList_s* riders = toy->_deflect.ignoreList;
  auto* first = reinterpret_cast<Ptr<avatarInst_s>*>(riders->base.get());
  auto* end = reinterpret_cast<Ptr<avatarInst_s>*>(riders->top.get());
  support::supportPinataMsgEmpty_s msg{};
  obj::objMsgInit(&msg.head, 513u);
  for (Ptr<avatarInst_s>* entry = first; entry < end; ++entry) {
    avatarInst_s* rider = *entry;
    if (rider != nullptr) {
      avatar::SendMsg(rider, &msg.head);
    } else if (first == nullptr) {
      ds::dsListRemoveBlockQuick(riders, entry);
      --entry;
    }
  }
}

// The disable mask of the toy's target group (its handle's object), whose bit 1 marks it parked; null without one.
uint8_t* NetStateFlags(avatarInst_s* toy) {
  ds::dsHandleUnit_s* handle = *pinataavatar::pinataavatarInstGetTargetGroup(toy);
  if (handle == nullptr || handle->object.get() == nullptr) {
    return nullptr;
  }
  return &static_cast<scene::scenePinataTargetGroupUnit_s*>(handle->object.get())->disableMask;
}

}  // namespace

// entityAvatarPinataToy_meInstMessage(toy, msg): a toy of a kind with its own handler (kind 0 or 1, when its juice has
// its avatar) sees the message first. Then: a pinata asking to play (19) with a squashable toy and big enough squashes
// it (when the squash is ready) and is told yes; a squash message (160, 316, 317) from the squasher moves the squash on;
// 124 forwards its two kinds (235, 236) to the toy's handlers; put in a scene (163, 173) without a train it offers its
// actions by its mode (3 or 4); switched off (270) or on (271) it offers its actions and changes mode (also sent from
// the client's copy); parked (276) it marks its net state and tells its riders; unparked (279) on a surface it clears
// the mark, snaps to the surface when its stats ask and goes to mode 2; 355 ends a squash and, unless its model holds
// it in place, resettles it on the garden's diggable surface (without the pinata avatar's handler); 455 tells the
// riders; 479 answers whether its position suits it. Then the pinata avatar's handler, whose result it returns. (Where
// the original returns what a handler left in r3, natively 0.)
uint32_t entityAvatarPinataToy_meInstMessage(avatarInst_s* toy, obj::objMsg_s* msg) {
  entityAvatarPinataToyInst_s* part = ToyOf(toy);
  const stats::statsAvatarToy_s* stats = nullptr;
  const pinatajuice::pinatajuiceInst_s& juice = avatar_support::PinataAvatarOf(toy)->juice;
  if (juice.avatar.get() != nullptr && juice.statsUnit.get() != nullptr) {
    stats = stats::StatsAs<stats::statsAvatarToy_s>(juice.statsUnit->common.get());
    if (stats != nullptr) {
      if (stats->kind == kToyKindTrain) {
        entityAvatarPinataToyTrainMessage(toy, msg);
      } else if (stats->kind == kToyKindPod) {
        entityAvatarPinataToyPod_meMessage(toy, msg);
      }
    }
  }
  switch (msg->id) {
    case 19: {
      const stats::statsAvatarToy_s* toyStats = ToyStats(toy);
      if (toyStats->canBeSquashed == 0) {
        break;
      }
      auto* query = reinterpret_cast<QueryPlayMsg*>(msg);
      avatarInst_s* other = query->toy;
      const int32_t size = static_cast<int32_t>(other->_pinata.tagClass) == kTagHeavy ? static_cast<int32_t>(ToyStats(other)->maxUserSize) : static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(other));
      if (size < static_cast<int32_t>(toyStats->squashSize)) {
        break;
      }
      if (part->squashEffect.mode == 1) {
        part->squashEffect.squashingAvatar = query->toy;
        entityAvatarPinataToySetMode(toy, kToyModeSquashed);
      }
      query->answer = 1;
      break;
    }
    case 124: {
      auto* live = reinterpret_cast<LiveMsg*>(msg);
      if (live->id == 235) {
        entityAvatarPinataToyNetSyncHandleMode(toy, live->msg, live->offset);
      } else if (live->id == 236) {
        entityAvatarPinataToyNetSyncHandleParts(toy, live->msg, live->offset);
      }
      break;
    }
    case 160:
    case 316:
    case 317:
      if (reinterpret_cast<support::supportPinataMsgAvatar_s*>(msg)->avatar.get() == part->squashEffect.squashingAvatar.get()) {
        support::supportPinataAvatarSquash_meSetMode(toy, &part->squashEffect, 4);
      }
      break;
    case 163:
    case 173:
      if (part->train.get() == nullptr) {
        if (part->mode == 3) {
          entityAvatarPinataToySetActions(toy, 0u);
        } else if (part->mode == 4) {
          entityAvatarPinataToySetActions(toy, 1u);
        }
      }
      break;
    case 270:
    case 271: {
      const uint32_t on = msg->id == 271 ? 1u : 0u;
      const uint32_t mode = on != 0 ? 4u : 3u;
      reinterpret_cast<AnswerMsg*>(msg)->first = 1;
      entityAvatarPinataToySetActions(toy, on);
      entityAvatarPinataToySetMode(toy, mode);
      if (live::IsClient()) {
        entityAvatarPinataToyNetSyncSendMode(toy, mode);
      }
      break;
    }
    case 276: {
      entityAvatarPinataToySetMode(toy, kToyModeParked);
      uint8_t* flags = NetStateFlags(toy);
      if (flags != nullptr && (*flags & 2u) == 0) {
        *flags = static_cast<uint8_t>(*flags | 2u);
      }
      if (toy->_deflect.ignoreList.get() != nullptr) {
        TellRiders(toy);
      }
      break;
    }
    case 279: {
      if (avatar_support::PinataAvatarOf(toy)->juice.garden.get() == nullptr) {
        break;
      }
      uint8_t* flags = NetStateFlags(toy);
      if (flags != nullptr) {
        *flags = static_cast<uint8_t>(*flags & ~2u);
      }
      // Retail quirk: the stats are the ones the kind handlers were picked by, none when the juice has no avatar, so the
      // snap is then decided by guest address 852; natively it does not snap then.
      if (stats != nullptr && stats->snapsToSurface != 0) {
        ml::mlVec pos;
        avatar::avatarPosGet(toy, &pos);
        support::supportPinataSurfaceSnapPosition(Placement(toy), &pos);
        avatar::avatarPosSet(toy, &pos);
        avatar::avatarMtxBuild(toy);
      }
      entityAvatarPinataToySetMode(toy, 2u);
      break;
    }
    case 355: {
      if (static_cast<uint32_t>(part->mode) == kToyModeSquashed) {
        entityAvatarPinataToyFinishSquash(toy);
      }
      const db::dbModel_s* model = toy->_model.model;
      if (model->runtime->unit19.get() != nullptr) {
        return 0;
      }
      garden::gardenMain_s* surface = avatar_support::PinataAvatarOf(toy)->juice.garden;
      if (surface == nullptr) {
        surface = garden::gardenMainGetGarden();
      }
      const diggablesurface::diggablesurfaceInst_s* diggable = garden::gardenMainGetLinkedDiggableSurface(surface);
      ml::mlVec pos;
      avatar::avatarPosGet(toy, &pos);
      pos.y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(diggable, &pos);
      avatar::avatarPosSet(toy, &pos);
      avatar::avatarMtxBuild(toy);
      return 0;
    }
    case 455:
      if (toy->_deflect.ignoreList.get() != nullptr) {
        TellRiders(toy);
      }
      break;
    case 479: {
      ml::mlVec pos;
      ml::mlRot_s rot;
      avatar::avatarPosGet(toy, &pos);
      avatar::avatarRotGetPYR(toy, &rot);
      const uint32_t suits = entityAvatarPinataToyIsOnSurface(toy, &pos);  // the guest also passes the rotation, unread
      auto* answer = reinterpret_cast<AnswerMsg*>(msg);
      answer->second = suits;
      answer->third = suits;
      break;
    }
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(toy, msg);
}
DETIP_NATIVE(sub_82375140, entityAvatarPinataToy_meInstMessage);

// The toy's fields other modules read inline (native only, unmarked).
void* entityAvatarPinataToyGetFirstToy(const avatarInst_s* toy) {
  return const_cast<stats::statsCommon_s*>(StatsData(toy));
}

void* entityAvatarPinataToyGetActions(const avatarInst_s* toy) {
  return ToyOf(toy)->pod.get();
}

}  // namespace detip::native::entity
