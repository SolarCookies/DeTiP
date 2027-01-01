// entity_avatar_pinata_contract, native: the contract, a pinata avatar that appears, plays its anims through its modes
// and leaves when its last one ends.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_contract/entity_avatar_pinata_contract_pending.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdContract = 56;  // objDefId_e of the class

constexpr const char* kAnimStand = "stand";          // 0x8212D0D4
constexpr const char* kAnimStandWind = "standwind";  // 0x8212D0DC
constexpr const char* kAnimDisappear = "disappear";  // 0x8212D0E8

// The messages the contract answers, named for what it does with them.
constexpr uint32_t kMsgLive = 124;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgBegin = 163;
constexpr uint32_t kMsgQueryRemove = 167;
constexpr uint32_t kMsgAppear = 335;
constexpr uint32_t kMsgSetOwner = 362;
constexpr uint32_t kMsgHasOwner = 363;
constexpr uint32_t kMsgCollect = 381;
constexpr uint16_t kLiveMsgCollect = 209;

// The anim table's entry of `name` played, when the contract has a table and the entry. Returns the entry, or null.
const anim::animTableEntry_s* StartAnim(avatarInst_s* inst, const char* name) {
  if (inst->_anim.table == nullptr) {
    return nullptr;
  }
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(inst, name, nullptr);
  if (entry != nullptr) {
    avatar::avatarAnimTableSetAnimFromExternTableEntry(inst, inst->_anim.table, entry);
  }
  return entry;
}

// The mixer's first controller paused once more (`pause`) when it is not paused, or once less when it is; the mixer is
// marked changed either way that it changes.
void SetPaused(avatarInst_s* inst, bool pause) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  const bool paused = ctrl != nullptr && ctrl->paused != 0;
  if (pause == paused) {
    return;
  }
  if (ctrl != nullptr) {
    ctrl->paused = static_cast<uint8_t>(ctrl->paused + (pause ? 1 : 255));
  }
  mixer->blendThresholdIsDirty = 1u;
  mixer->dirty = 1u;
}

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataContract_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* inst) {
  entityAvatarPinataContract_meInstTick(inst);
}

}  // namespace

// entityAvatarPinataContract_meGetSize(sizeInfo): a contract's instance and parameter sizes (3784 and 616 bytes on the
// guest).
void entityAvatarPinataContract_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataContractInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_82327B68, entityAvatarPinataContract_meGetSize);

// entityAvatarPinataContractClassFuncGet(): the contract's function table, the pinata avatar's with its own slots over
// it.
obj::objFunc_s* entityAvatarPinataContractClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataContractInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataContract_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarPinataContract_meInstMessage>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = pinataavatar::pinataavatarInstDraw;  // j_pinataavatarInstDraw on the guest
  });
}
DETIP_NATIVE(sub_82327B80, entityAvatarPinataContractClassFuncGet);

// entityAvatarPinataContract_meInstConstruct(inst): the contract starts in mode 0 without an owner.
uint32_t entityAvatarPinataContract_meInstConstruct(avatarInst_s* inst) {
  entityAvatarPinataContractSetMode(inst, 0);
  ContractOf(inst)->ownerAvatar = nullptr;
  return 1;
}
DETIP_NATIVE(sub_82327C18, entityAvatarPinataContract_meInstConstruct);

// entityAvatarPinataContract_meInstTick(inst): once the appearing anim ends the contract stands; once the leaving anim
// ends it leaves the scene; then the pinata avatar's tick.
void entityAvatarPinataContract_meInstTick(avatarInst_s* inst) {
  const int32_t mode = ContractOf(inst)->mode;
  if (mode == kContractModeAppearing) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
      entityAvatarPinataContractSetMode(inst, kContractModeStanding);
    }
  } else if (mode == kContractModeLeaving) {
    if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0) {
      scene::sceneAvatarRemoveInstX(inst);
    }
  }
  pinataavatar::pinataavatarInstTick(inst);
}
DETIP_NATIVE(sub_82327C58, entityAvatarPinataContract_meInstTick);

// entityAvatarPinataContract_meInstMessage(inst, msg): a live collect message (209) makes the contract disappear and is
// finished here (0: the original returns what the mode change leaves), as is a remove query (167) on a client while it
// disappears (the client test's answer). 160 forgets an owner that is gone, 163 makes it stand, 335 appear (stand in
// the wind), 362 sets its owner, 363 asks whether it has one, 381 collects it. The pinata avatar's handler runs after
// the rest, its answer returned.
uint32_t entityAvatarPinataContract_meInstMessage(avatarInst_s* inst, obj::objMsg_s* msg) {
  entityAvatarPinataContractInst_s* part = ContractOf(inst);
  switch (msg->id) {
    case kMsgLive:
      if (reinterpret_cast<const entityAvatarPinataContractMsgLive_s*>(msg)->liveId == kLiveMsgCollect) {
        entityAvatarPinataContractSetMode(inst, kContractModeLeaving);
        return 0;
      }
      break;
    case kMsgAvatarGone:
      if (part->ownerAvatar.get() == reinterpret_cast<const entityAvatarPinataContractMsgAvatar_s*>(msg)->avatar.get()) {
        part->ownerAvatar = nullptr;
      }
      break;
    case kMsgBegin:
      entityAvatarPinataContractSetMode(inst, kContractModeStanding);
      break;
    case kMsgQueryRemove: {
      const uint32_t client = live::liveSessionInstIsClient(0u);
      if (client != 0 && part->mode == kContractModeLeaving) {
        return client;
      }
      break;
    }
    case kMsgAppear:
      entityAvatarPinataContractSetMode(inst, kContractModeAppearing);
      break;
    case kMsgSetOwner:
      part->ownerAvatar = reinterpret_cast<const entityAvatarPinataContractMsgAvatar_s*>(msg)->avatar;
      break;
    case kMsgHasOwner:
      reinterpret_cast<entityAvatarPinataContractMsgAnswer_s*>(msg)->answer = part->ownerAvatar != nullptr ? 1u : 0u;
      break;
    case kMsgCollect:
      if (part->mode != kContractModeLeaving) {
        entityAvatarPinataContractSetMode(inst, kContractModeLeaving);
      }
      break;
    default:
      break;
  }
  return pinataavatar::_pinataavatarMessageHandler(inst, msg);
}
DETIP_NATIVE(sub_82327CD8, entityAvatarPinataContract_meInstMessage);

// entityAvatarPinataContractSetMode(inst, mode): the contract into a new mode, unless it is in it or leaving. Standing
// plays "stand", appearing "standwind" and leaving "disappear" (the host sending the collect). A mode whose animation
// plays has the animation unpaused if it was paused; any other has it paused if it was not.
void entityAvatarPinataContractSetMode(avatarInst_s* inst, int32_t mode) {
  entityAvatarPinataContractInst_s* part = ContractOf(inst);
  const int32_t current = part->mode;
  if (current == mode || current == kContractModeLeaving) {
    return;
  }
  part->mode = mode;
  const anim::animTableEntry_s* entry = nullptr;
  switch (mode) {
    case kContractModeStanding:
      entry = StartAnim(inst, kAnimStand);
      break;
    case kContractModeAppearing:
      entry = StartAnim(inst, kAnimStandWind);
      break;
    case kContractModeLeaving:
      entry = StartAnim(inst, kAnimDisappear);
      if (live::liveSessionInstIsHosting(0u) != 0) {
        entityAvatarPinataContractNetSyncSendCollect(inst);
      }
      break;
    default:
      break;
  }
  SetPaused(inst, entry == nullptr);
}
DETIP_NATIVE(sub_82327EC8, entityAvatarPinataContractSetMode);

// entityAvatarPinataContractInst_Serialise(stream, inst): the mode and the owner avatar.
int32_t entityAvatarPinataContractInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst) {
  using namespace serialise;
  entityAvatarPinataContractInst_s* part = ContractOf(inst);
  serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataContractInst_s>());
  RWIntLeaveSuccess(stream, &part->mode, "mode");
  RWPointer(stream, &part->ownerAvatar, "ownerAvatar");
  return 1;
}
DETIP_NATIVE(sub_82328088, entityAvatarPinataContractInst_Serialise);

// The contract's class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first contract is made.
void entityAvatarPinataContractInstall() {
  obj::objDefSetClassFuncGet(kDefIdContract, entityAvatarPinataContractClassFuncGet);
}

}  // namespace detip::native::entity
