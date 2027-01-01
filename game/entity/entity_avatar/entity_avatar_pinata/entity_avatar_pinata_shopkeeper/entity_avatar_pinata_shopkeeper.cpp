// entity_avatar_pinata_shopkeeper, native: the shop keepers of the garden's stores: their class, their construction
// and their drawing (the water container's, else the pinata avatar's), their idle, greeting and gossip anims through
// their tick and modes, with the jump to the pinata avatar's message handler the linker placed here.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper/entity_avatar_pinata_shopkeeper.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper/entity_avatar_pinata_shopkeeper_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_watercontainer.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdShopKeeper = 55;  // objDefId_e of the class

// The keepers whose anims differ: one rests for longer, one calls and points where the others greet and bid farewell.
constexpr int32_t kTagLongRest = 1835;
constexpr int32_t kTagCaller = 384;

constexpr const char* kAnimStand1 = "stand1";                    // 0x8212D958
constexpr const char* kAnimStand = "stand";                      // 0x8212D0D4
constexpr const char* kAnimRestFormat = "rest%i";                // 0x8212E454
constexpr const char* kAnimGreeting = "greeting";                // 0x8212E45C
constexpr const char* kAnimCall = "call";                        // 0x8212E468
constexpr const char* kAnimFarewell = "farewell";                // 0x8212E470
constexpr const char* kAnimPoint = "point";                      // 0x8210E4D8
constexpr const char* kAnimChuffed = "chuffed";                  // 0x8212E47C
constexpr const char* kAnimDance = "dance";                      // 0x8212E484
constexpr const char* kAnimShifty = "shifty";                    // 0x8212E48C
constexpr const char* kAnimSlotMachineHit = "slotmachinehit";    // 0x8212E494
constexpr const char* kAnimSlotMachinePull = "slotmachinepull";  // 0x8212E4A4
constexpr const char* kAnimWheelMoveMax = "wheelmovemax";        // 0x8212E4B4
constexpr const char* kAnimIntoGossip = "intogossip";            // 0x8212E4C4
constexpr const char* kAnimGossip = "gossip";                    // 0x8212E4D0
constexpr const char* kAnimOutOfGossip = "outofgossip";          // 0x8212E4D8

constexpr float kAlmostCycle = std::bit_cast<float>(0x3F7FBE77u);  // 0.999, 0x821618F8
constexpr uint32_t kNameSize = 2048;   // what sprintf_s is told the name buffer holds
constexpr uint32_t kNameBuffer = 40;   // the bytes it really has (the original's frame)

// A random whole number: a random 0 to 1 times scale plus offset, toward zero.
int32_t RandomWhole(float scale, float offset) {
  const float unit = ml::RandomUnit();
  return ml::fpu::ConvertToInt32TowardZero(offset + unit * scale);
}

const void* SetAnim(avatarInst_s* avatar, const char* name) {
  return avatar::avatarAnimTableSetAnimSafe(avatar, name, nullptr);
}

// The anim on the keeper's partner, when it has one. Returns what the original leaves in r3.
const void* PlayOnPartner(avatarInst_s* keeper, const char* name) {
  avatarInst_s* partner = ShopKeeperOf(keeper)->partner;
  if (partner == nullptr) {
    return nullptr;
  }
  return SetAnim(partner, name);
}

// The anim on the keeper and its partner; a keeper without the anim stays in its old mode.
const void* PlayOnBoth(avatarInst_s* keeper, const char* name, int32_t oldMode) {
  if (SetAnim(keeper, name) == nullptr) {
    ShopKeeperOf(keeper)->mode = oldMode;
    return nullptr;
  }
  return PlayOnPartner(keeper, name);
}

// The anim on the keeper and its partner; the caller keeper, without it, plays its own anim alone instead.
const void* PlayOnBothOr(avatarInst_s* keeper, const char* name, const char* callerName, int32_t oldMode) {
  if (SetAnim(keeper, name) != nullptr) {
    return PlayOnPartner(keeper, name);
  }
  if (keeper->_pinata.tag == kTagCaller) {
    const void* played = SetAnim(keeper, callerName);
    if (played != nullptr) {
      return played;
    }
  }
  ShopKeeperOf(keeper)->mode = oldMode;
  return nullptr;
}

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataShopKeeper_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* keeper) {
  entityAvatarPinataShopKeeper_meInstTick(keeper);
}

}  // namespace

// entityAvatarPinataShopKeeper_meGetSize(sizeInfo): a keeper's instance and parameter sizes (3792 and 616 bytes on the
// guest). Native only: the guest's table holds the camera target's meGetSize (8231FB10), which reports the same sizes
// there; natively the camera target's struct is not the keeper's, so the keeper sizes itself.
void entityAvatarPinataShopKeeper_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataShopKeeperInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}

// entityAvatarPinataShopKeeperClassFuncGet(): the shop keeper's function table, the pinata avatar's with the keeper's
// own functions over it, filled on the first call (the init is inlined).
obj::objFunc_s* entityAvatarPinataShopKeeperClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataShopKeeperInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataShopKeeper_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<j__pinataavatarMessageHandler>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = entityAvatarPinataShopKeeper_meInstDraw;
  });
}
DETIP_NATIVE(sub_82360C20, entityAvatarPinataShopKeeperClassFuncGet);

// entityAvatarPinataShopKeeper_meInstConstruct(keeper): no partner and no move data from its anims. Returns 1.
uint32_t entityAvatarPinataShopKeeper_meInstConstruct(avatarInst_s* keeper) {
  ShopKeeperOf(keeper)->partner = nullptr;
  keeper->_anim.applyMoveData = 0;
  return 1;
}
DETIP_NATIVE(sub_82360CB8, entityAvatarPinataShopKeeper_meInstConstruct);

// j__pinataavatarMessageHandler(avatar, msg): a jump to the pinata avatar's message handler (the journal's table and the
// keeper's hold it).
uint32_t j__pinataavatarMessageHandler(avatarInst_s* avatar, obj::objMsg_s* msg) {
  return pinataavatar::_pinataavatarMessageHandler(avatar, msg);
}
DETIP_NATIVE(sub_82360F28, j__pinataavatarMessageHandler);

// entityAvatarPinataShopKeeper_meInstDraw(keeper, params): the water container's drawing (its answer; asked with 1),
// else the pinata avatar's.
int32_t entityAvatarPinataShopKeeper_meInstDraw(avatarInst_s* keeper, const scene::sceneObjDrawParams_s* params) {
  int32_t result = 0;  // the original's frame slot, which the water container fills when it draws
  if (entityAvatarPinataWaterContainerDraw(keeper, params, &result, 1u) == 0) {
    return pinataavatar::pinataavatarInstDraw(keeper, params);
  }
  return result;
}
DETIP_NATIVE(sub_82360F30, entityAvatarPinataShopKeeper_meInstDraw);

// entityAvatarPinataShopKeeperSetMode(keeper, mode): the mode's anim on the keeper and its partner. Standing picks how
// many loops it stands before a rest (5 to 10, or 3 to 5 for the long resting keeper) and plays "stand1" (its partner
// "stand"); resting plays one of "rest1" to "rest3". The greeting, farewell and chuffed anims fall back to the caller
// keeper's own. A keeper without the anim stays in its old mode. Returns what the original leaves in r3: the last anim
// entry played, null, or the keeper for a mode without an anim.
const void* entityAvatarPinataShopKeeperSetMode(avatarInst_s* keeper, int32_t mode) {
  entityAvatarPinataShopKeeperInst_s* part = ShopKeeperOf(keeper);
  const int32_t oldMode = part->mode;
  part->mode = mode;
  switch (mode) {
    case kShopKeeperModeStand: {
      const bool longRest = keeper->_pinata.tag == kTagLongRest;
      part->restLoops = static_cast<uint32_t>(longRest ? RandomWhole(3.0f, 3.0f) : RandomWhole(6.0f, 5.0f));
      if (SetAnim(keeper, kAnimStand1) == nullptr) {
        part->mode = oldMode;
        return nullptr;
      }
      return PlayOnPartner(keeper, kAnimStand);
    }
    case kShopKeeperModeRest: {
      char name[kNameBuffer];
      libcmt::sprintf_s(name, kNameSize, kAnimRestFormat, RandomWhole(3.0f, 1.0f));
      return PlayOnBoth(keeper, name, oldMode);
    }
    case kShopKeeperModeGreeting:
      return PlayOnBothOr(keeper, kAnimGreeting, kAnimCall, oldMode);
    case kShopKeeperModeFarewell:
      return PlayOnBothOr(keeper, kAnimFarewell, kAnimPoint, oldMode);
    case kShopKeeperModeChuffed:
      return PlayOnBothOr(keeper, kAnimChuffed, kAnimDance, oldMode);
    case kShopKeeperModeShifty:
      return PlayOnBoth(keeper, kAnimShifty, oldMode);
    case kShopKeeperModeSlotMachineHit:
    case kShopKeeperModeSlotMachineHit + 1:
      return PlayOnBoth(keeper, kAnimSlotMachineHit, oldMode);
    case kShopKeeperModeSlotMachinePull:
    case kShopKeeperModeSlotMachinePull + 1:
      return PlayOnBoth(keeper, kAnimSlotMachinePull, oldMode);
    case kShopKeeperModeWheelMoveMax:
      return PlayOnBoth(keeper, kAnimWheelMoveMax, oldMode);
    case kShopKeeperModeIntoGossip:
      return PlayOnBoth(keeper, kAnimIntoGossip, oldMode);
    case kShopKeeperModeGossip:
      return PlayOnBoth(keeper, kAnimGossip, oldMode);
    case kShopKeeperModeOutOfGossip:
      return PlayOnBoth(keeper, kAnimOutOfGossip, oldMode);
    default:
      return keeper;
  }
}
DETIP_NATIVE(sub_82360F90, entityAvatarPinataShopKeeperSetMode);

// entityAvatarPinataShopKeeper_meInstTick(keeper): standing rests once its stand anim has looped enough; a rest ends
// at its cycle and a one shot anim at its end, back to standing; into gossip and gossip go on to gossip, and the gossip
// wait to out of gossip. Then the pinata avatar's tick.
void entityAvatarPinataShopKeeper_meInstTick(avatarInst_s* keeper) {
  entityAvatarPinataShopKeeperInst_s* part = ShopKeeperOf(keeper);
  switch (part->mode) {
    case kShopKeeperModeStand:
      if (static_cast<uint32_t>(avatar::avatarAnimGetStreamNumberOfLoops(keeper)) >= part->restLoops) {
        entityAvatarPinataShopKeeperSetMode(keeper, kShopKeeperModeRest);
      }
      break;
    case kShopKeeperModeRest:
      if (avatar::avatarAnimHasStreamJustPassedCycle(keeper, 0u, kAlmostCycle) != 0) {
        entityAvatarPinataShopKeeperSetMode(keeper, kShopKeeperModeStand);
      }
      break;
    case kShopKeeperModeGreeting:
    case kShopKeeperModeFarewell:
    case kShopKeeperModeChuffed:
    case kShopKeeperModeShifty:
    case kShopKeeperModeSlotMachineHit:
    case kShopKeeperModeSlotMachineHit + 1:
    case kShopKeeperModeSlotMachinePull:
    case kShopKeeperModeSlotMachinePull + 1:
    case kShopKeeperModeWheelMoveMax:
    case kShopKeeperModeOutOfGossip:
      if (avatar::avatarAnimIsStreamAtEnd(keeper, 0u) != 0) {
        entityAvatarPinataShopKeeperSetMode(keeper, kShopKeeperModeStand);
      }
      break;
    case kShopKeeperModeIntoGossip:
    case kShopKeeperModeGossip:
      if (avatar::avatarAnimIsStreamAtEnd(keeper, 0u) != 0) {
        entityAvatarPinataShopKeeperSetMode(keeper, kShopKeeperModeGossip);
      }
      break;
    case kShopKeeperModeGossipWait:
      if (avatar::avatarAnimIsStreamAtEnd(keeper, 0u) != 0) {
        entityAvatarPinataShopKeeperSetMode(keeper, kShopKeeperModeOutOfGossip);
      }
      break;
    default:
      break;
  }
  pinataavatar::pinataavatarInstTick(keeper);
}
DETIP_NATIVE(sub_82360CD0, entityAvatarPinataShopKeeper_meInstTick);

// The shop keeper's class getter put on the native object factory (native only: the guest's class table has it from
// the start). Runs once before the first keeper is made.
void entityAvatarPinataShopKeeperInstall() {
  obj::objDefSetClassFuncGet(kDefIdShopKeeper, entityAvatarPinataShopKeeperClassFuncGet);
}

// The keeper's mode (+3776) and its partner (+3788), which the shops' controller sets inline as it greets and serves
// (entity_scenecontrol_pinata_slotmachine.cpp); native only, they carry no marker.
int32_t* entityAvatarPinataShopKeeperGetMode(avatarInst_s* keeper) {
  return &ShopKeeperOf(keeper)->mode;
}

Ptr<avatarInst_s>* entityAvatarPinataShopKeeperGetPartner(avatarInst_s* keeper) {
  return &ShopKeeperOf(keeper)->partner;
}

}  // namespace detip::native::entity
