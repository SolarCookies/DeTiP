// bif_part_vegetable, native: the vegetable part (a retail addition, absent from the beta): it grows, is stunted or
// fully grown by its owner's messages, and once fully grown and picked grows a vegetable avatar between two of its
// owner's locators.
//
#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/bif/bif_serialise.h"
#include "game/net/net_sync/net_sync_bif_classes.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/serialise/serialise.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::bif {

namespace {

// The vegetable's function table (0x83EDCCF8) and whether bifPartVegetableClassFuncInit has filled it (the byte at
// 0x83EDCDBC).
ClassFuncTable<bifPartFunc_s>& VegetableFuncTable() {
  static ClassFuncTable<bifPartFunc_s> table{New<bifPartFunc_s>(), false};
  return table;
}

// The vegetable's sizes. The guest's slot holds another class's meGetSize the linker folded with it
// (entitySceneControlPinataProfileShopLoad_meGetSize, 0x823F6920: 168 and 208 bytes), so it is unmarked here.
void GetSize(obj::objSizeInfo_s* size) {
  size->instance = sizeof(bifPartVegetableInst_s);
  size->parameters = sizeof(bifPartVegetableParams_s);
}

// The vegetable's constructor and message handler in the obj slots' types.
int32_t Construct(obj::objInst_s* inst, const obj::objParams_s* params, int32_t fromStream) {
  return bifPartVegetable_meInstConstruct(AsPart<bifPartVegetableInst_s>(inst), reinterpret_cast<const bifPartVegetableParams_s*>(params), fromStream);
}

uint32_t Message(obj::objInst_s* inst, obj::objMsg_s* msg) {
  bifPartVegetable_meInstMessage(AsBifPart(inst), msg);
  return 0;
}

constexpr uint32_t kMsgGrow = 44;
constexpr uint32_t kMsgAction = 11;
constexpr uint32_t kActionPick = 70;
constexpr uint32_t kMsgFullyGrownA = 393;
constexpr uint32_t kMsgFullyGrownB = 434;

// What the garden budget counts a vegetable as, and the game event its growth sends.
constexpr int32_t kBudgetVegetable = 36;
constexpr uint32_t kGameEventGrown = 14;

// How the grown vegetable avatar starts (its +3792, +3796 and +4768).
constexpr uint32_t kGrownStartA = 1;
constexpr uint32_t kGrownStartB = 3;
constexpr uint32_t kGrownStartC = 0;

// The no rotation (zeroRot, 0x8211A2EC).
constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};

// The game event the vegetable sends: its kind and the tag; the rest of the support module's event stays cleared
// (the original's frame holds whatever it held there).
struct VegetableGameEvent {
  uint32_t event;
  int32_t tag;
  uint8_t unknown_08[68];
};

using NotifyFunc = void (*)(bifPartInst_s* part);

// The fully grown and stunted modes, once each, and the owner told; not while the part is already grown or stunted.
void SetGrownMode(bifPartVegetableInst_s* part, int32_t mode, NotifyFunc notify) {
  bifPartInst_s* inst = &part->__bifPart;
  if (inst->isFullyGrown != 0 || inst->isStunted != 0) {
    return;
  }
  if (part->mode == mode) {
    return;
  }
  part->mode = mode;
  notify(inst);
}

// The position of the owner's first locator of an id, on its posed model.
void LocatorPosition(avatar::avatarInst_s* owner, const db::dbLocatorUnit_s* locator, ml::mlVec* position) {
  model::modelInst_s* model = avatar::avatarInstGetModel(owner);
  anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  db::dbLocatorGetPosition(locator, avatar::avatarInstGetMtx(owner), pose, position);
}

// The part's table with the vegetable's slots over it: its size, constructor and message handler, no destructor or
// tick (nullsub_1), its create net sync sets the net module's, as the guest fills them.
void FillVegetableSlots(bifPartFunc_s* funcs) {
  funcs->__objFunc.getSize = GetSize;
  funcs->__objFunc.constructor = Construct;
  funcs->__objFunc.destructor = obj::objNullDestructor;
  funcs->__objFunc.message = Message;
  funcs->tick = bifPartNullTick;
  net::netSyncBifSetClassCreateNetSync(&funcs->__objFunc, 98, {net::_netSyncBifVegetablePackCreate, net::_netSyncBifVegetableUnpackCreate, net::_netSyncBifVegetableGetCreateSize, net::_netSyncBifVegetableCreateExecute}, {net::_netSyncBifDOV1VegetablePackCreate, net::_netSyncBifDOV1VegetableUnpackCreate, net::_netSyncBifDOV1VegetableGetCreateSize, net::_netSyncBifVegetableCreateExecute}, {net::_netSyncBifDOV2VegetablePackCreate, net::_netSyncBifDOV2VegetableUnpackCreate, net::_netSyncBifDOV2VegetableGetCreateSize, net::_netSyncBifVegetableCreateExecute});
}

}  // namespace

// bifPartVegetableClassFuncGet(): the vegetable's function table, filled on the first call (IDA:
// rex_class_bifPartVegetable_ClassFuncInit).
obj::objFunc_s* bifPartVegetableClassFuncGet() {
  return ClassFuncGet(VegetableFuncTable(), bifPartVegetableClassFuncInit);
}
DETIP_NATIVE(sub_822BC6E8, bifPartVegetableClassFuncGet);

// bifPartVegetableClassFuncInit() (name proposed): the part's table with the vegetable's slots over it.
void bifPartVegetableClassFuncInit() {
  bifPartFunc_s* funcs = VegetableFuncTable().funcs;
  bifPartClassFuncInit(funcs);
  FillVegetableSlots(funcs);
}
DETIP_NATIVE(sub_822BC748, bifPartVegetableClassFuncInit);

// bifPartVegetable_meInstConstruct(part, params, fromStream) (name proposed): a new vegetable starts in mode 0; its
// locators, switch and tag come from the params. Returns 1.
int32_t bifPartVegetable_meInstConstruct(bifPartVegetableInst_s* part, const bifPartVegetableParams_s* params, int32_t fromStream) {
  if (fromStream == 0) {
    part->mode = 0;
  }
  part->locatorFrom = params->locatorFrom;
  part->locatorTo = params->locatorTo;
  part->modelSwitch = params->modelSwitch;
  part->tag = params->tag;
  return 1;
}
DETIP_NATIVE(sub_822BC860, bifPartVegetable_meInstConstruct);

// bifPartVegetable_meInstMessage(part, msg) (name proposed): the growing, stunted and fully grown messages set its mode
// (the owner told of the last two); a pick of a fully grown vegetable grows it. Then the part's own messages.
void bifPartVegetable_meInstMessage(bifPartInst_s* inst, obj::objMsg_s* msg) {
  bifPartVegetableInst_s* part = AsPart<bifPartVegetableInst_s>(inst);
  const int32_t id = static_cast<int32_t>(msg->id);
  if (id > static_cast<int32_t>(kMsgPartStunted)) {
    if (id == static_cast<int32_t>(kMsgFullyGrownA) || id == static_cast<int32_t>(kMsgFullyGrownB)) {
      SetGrownMode(part, kVegetableModeFullyGrown, _bifPartInstNotifyOwnerIsFullyGrown);
    }
  } else if (id == static_cast<int32_t>(kMsgPartStunted)) {
    SetGrownMode(part, kVegetableModeStunted, _bifPartInstNotifyOwnerIsStunted);
  } else if (id == static_cast<int32_t>(kMsgAction)) {
    if (AsMsg<bifMsgAction_s>(msg)->action->type == kActionPick && part->mode == kVegetableModeFullyGrown) {
      bifPartVegetable_meGrowVegetable(part);
    }
  } else if (id == static_cast<int32_t>(kMsgGrow)) {
    if (part->mode != kVegetableModeGrowing) {
      part->mode = kVegetableModeGrowing;
    }
  }
  PartMessage(inst, msg);
}
DETIP_NATIVE(sub_822BC8A0, bifPartVegetable_meInstMessage);

// bifPartVegetable_meGrowVegetable(part) (name proposed): on the host, when the garden's budget has room, a vegetable
// avatar grown at the first locator, with its offset to the second, its journal entry unlocked (before and after) and
// a game event sent; then the part's model switch turned on, when the model has it.
void bifPartVegetable_meGrowVegetable(bifPartVegetableInst_s* part) {
  avatar::avatarInst_s* owner = part->__bifPart.owner;
  if (!IsClient()) {
    const db::dbLocatorUnit_s* from = avatar::avatarModelLocatorGetFirst(owner, part->locatorFrom);
    const db::dbLocatorUnit_s* to = avatar::avatarModelLocatorGetFirst(owner, part->locatorTo);
    ml::mlVec fromPos;
    ml::mlVec toPos;
    LocatorPosition(owner, from, &fromPos);
    LocatorPosition(owner, to, &toPos);
    if (garden::gardenBudgetGetIsTagAvailable(part->tag, kBudgetVegetable) != 0) {
      avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneral(avatar::avatarInstGetScene(owner), &fromPos, &kZeroRot, 1.0f, part->tag, 1.0f, 0u);
      support::supportPinataMsg_Send_JournalEntryUnlock(part->tag);
      VegetableGameEvent event{};
      event.event = kGameEventGrown;
      event.tag = part->tag;
      support::supportPinataMsg_Send_GameEvent(reinterpret_cast<const support::supportPinataGameEvent_s*>(&event));
      support::supportPinataMsg_Send_JournalEntryUnlock(event.tag);
      ml::mlVec* offset = entity::entityAvatarPinataVegetableGetOffset(avatar);
      *offset = toPos - fromPos;
      *entity::entityAvatarPinataVegetableGetStartA(avatar) = kGrownStartA;
      *entity::entityAvatarPinataVegetableGetStartB(avatar) = kGrownStartB;
      *entity::entityAvatarPinataVegetableGetStartC(avatar) = kGrownStartC;
    }
  }
  model::modelInst_s* model = avatar::avatarInstGetModel(owner);
  if (model == nullptr) {
    return;
  }
  const uint32_t modelSwitch = part->modelSwitch & 0xFFu;
  if (avatar::avatarModelIsSwitchPresent(model, modelSwitch) != 0) {
    avatar::avatarModelSetSwitchState(owner, modelSwitch, 1);
  }
}
DETIP_NATIVE(sub_822BC9F8, bifPartVegetable_meGrowVegetable);

// bifPartVegetableInst_Serialise(stream, part): a vegetable (168 bytes): mode (its result not kept). Always 1.
int32_t bifPartVegetableInst_Serialise(serialise::serialiseStream_s* stream, bifPartVegetableInst_s* part) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifPartVegetableInst_s)));
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  return 1;
}
DETIP_NATIVE(sub_822BCB80, bifPartVegetableInst_Serialise);

}  // namespace detip::native::bif
