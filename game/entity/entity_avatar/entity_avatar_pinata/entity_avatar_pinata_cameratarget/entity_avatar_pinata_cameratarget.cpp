// entity_avatar_pinata_cameratarget, native: the camera target, an invisible pinata avatar the camera looks at.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_shopkeeper/entity_avatar_pinata_shopkeeper.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using avatar::avatarInst_s;

namespace {

constexpr int32_t kDefIdCameraTarget = 26;  // objDefId_e of the class
constexpr int32_t kOwnerCamera = 7;         // supportPinataOwner: the camera
constexpr uint32_t kNodeVec = 1014;

// The construct slot: the guest's constructor takes the instance alone.
int32_t ConstructSlot(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return static_cast<int32_t>(entityAvatarPinataCameraTarget_meInstConstruct(avatar_support::AsAvatar(inst)));
}

void Tick(avatarInst_s* inst) {
  entityAvatarPinataCameraTarget_meInstTick(inst);
}

}  // namespace

// entityAvatarPinataCameraTarget_meGetSize(sizeInfo): a camera target's instance and parameter sizes (3792 and 616
// bytes on the guest; the trick stick's and the shop keeper's tables share this function there).
void entityAvatarPinataCameraTarget_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::EntityInstanceSize<entityAvatarPinataCameraTargetInst_s>();
  sizeInfo->parameters = avatar_support::PinataAvatarParamsSize();
}
DETIP_NATIVE(sub_8231FB10, entityAvatarPinataCameraTarget_meGetSize);

// entityAvatarPinataCameraTargetClassFuncGet(): the camera target's function table, the pinata avatar's with its own
// slots over it: its size, constructor and tick, the shared empty destructor, the jump to the pinata avatar's messages
// and the avatar's own draw.
obj::objFunc_s* entityAvatarPinataCameraTargetClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<entityAvatarPinataCameraTargetInst_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    pinataavatar::pinataavatarFunc_s* funcs = table.funcs;
    pinataavatar::pinataavatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->avatar.objFunctions;
    objFuncs.getSize = entityAvatarPinataCameraTarget_meGetSize;
    objFuncs.constructor = ConstructSlot;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<j__pinataavatarMessageHandler>;
    funcs->avatar.tickX = Tick;
    funcs->avatar.draw = avatar::_avatarDrawInst;
  });
}
DETIP_NATIVE(sub_8231FB28, entityAvatarPinataCameraTargetClassFuncGet);

// entityAvatarPinataCameraTarget_meInstConstruct(inst): the camera owns the target. Returns 1.
uint32_t entityAvatarPinataCameraTarget_meInstConstruct(avatarInst_s* inst) {
  support::supportPinataMsg_Send_SetOwner(inst, kOwnerCamera);
  return 1;
}
DETIP_NATIVE(sub_8231FBC0, entityAvatarPinataCameraTarget_meInstConstruct);

// entityAvatarPinataCameraTarget_meInstTick(inst): the avatar's tick.
void entityAvatarPinataCameraTarget_meInstTick(avatarInst_s* inst) {
  avatar::_avatarTickInst(inst);
}
DETIP_NATIVE(sub_8231FBE8, entityAvatarPinataCameraTarget_meInstTick);

// entityAvatarPinataCameraTargetInst_Serialise(stream, inst): where the camera looks.
int32_t entityAvatarPinataCameraTargetInst_Serialise(serialise::serialiseStream_s* stream, avatarInst_s* inst) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, avatar_support::EntityInstanceSize<entityAvatarPinataCameraTargetInst_s>());
  serialise::RWStructure(stream, &CameraTargetOf(inst)->wp, "wp", kNodeVec, 1u, ml::mlVec_Serialise);
  return 1;
}
DETIP_NATIVE(sub_8231FBF0, entityAvatarPinataCameraTargetInst_Serialise);

// The camera target's class getter put on the native object factory (native only: the guest's class table has it from
// the start). Runs once before the first camera target is made.
void entityAvatarPinataCameraTargetInstall() {
  obj::objDefSetClassFuncGet(kDefIdCameraTarget, entityAvatarPinataCameraTargetClassFuncGet);
}

}  // namespace detip::native::entity
