// entity_avatar_misc_animdelete, native: an avatar that plays its animation once and removes itself at its end, fading
// out over a set time when it has one.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_misc/entity_avatar_misc_animdelete.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_avatar/support_avatar.h"
#include "lib/anim/anim.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

constexpr uint32_t kMsgSetScene = 44;  // objMsg_e: the avatar is put in a scene

// The class's function table (0x83EDEF58 on the guest, its ready byte at 0x83EDF018): the avatar's.
struct AnimDeleteTag {};

// The play mode or direction of the mixer's first controller set, the mixer marked changed (as
// animMixerSetStreamPlayMode inlines it).
template <typename Set>
void SetFirstController(avatar::avatarInst_s* inst, Set set) {
  anim::animMixer_s* mixer = inst->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
  if (ctrl != nullptr) {
    set(&ctrl->state.header);
  }
  mixer->dirty = 1;
}

void Tick(avatar::avatarInst_s* inst) {
  entityAvatarMiscAnimDelete_meInstTick(inst);
}

}  // namespace

// entityAvatarMiscAnimDelete_meGetSize(sizeInfo): the avatar with its part, and its parameters (2408 and 472 bytes on
// the guest).
void entityAvatarMiscAnimDelete_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = avatar_support::AvatarPartOffset<entityAvatarMiscAnimDeleteInst_s>() + static_cast<uint32_t>(sizeof(entityAvatarMiscAnimDeleteInst_s));
  sizeInfo->parameters = avatar_support::AvatarParamsPartOffset<entityAvatarMiscAnimDeleteParams_s>() + static_cast<uint32_t>(sizeof(entityAvatarMiscAnimDeleteParams_s));
}
DETIP_NATIVE(sub_8220D7D0, entityAvatarMiscAnimDelete_meGetSize);

// entityAvatarMiscAnimDeleteClassFuncGet(): the class's function table, the avatar's with its own slots over it (the
// destructor stays the shared empty one).
obj::objFunc_s* entityAvatarMiscAnimDeleteClassFuncGet() {
  auto& table = avatar_support::ClassFuncs<AnimDeleteTag, avatar::avatarFunc_s>();
  return avatar_support::ClassFuncGet(table, [&table] {
    avatar::avatarFunc_s* funcs = table.funcs;
    avatar::avatarClassFuncInit(funcs);
    obj::objFunc_s& objFuncs = funcs->objFunctions;
    objFuncs.getSize = entityAvatarMiscAnimDelete_meGetSize;
    objFuncs.constructor = avatar_support::ConstructSlot<entityAvatarMiscAnimDelete_meInstConstruct>;
    objFuncs.destructor = obj::objNullDestructor;  // nullsub_1 on the guest
    objFuncs.message = avatar_support::MessageSlot<entityAvatarMiscAnimDelete_meInstMessage>;
    funcs->tickX = Tick;
  });
}
DETIP_NATIVE(sub_8220D7E8, entityAvatarMiscAnimDeleteClassFuncGet);

// entityAvatarMiscAnimDelete_meInstConstruct(inst, params, fromStream): the animation played once from its cycle over
// the rate's size, backwards for a negative rate; the fade time kept.
uint32_t entityAvatarMiscAnimDelete_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  const entityAvatarMiscAnimDeleteParams_s* own = AnimDeleteParamsOf(params);
  SetFirstController(inst, [](anim::animState* state) { anim::animSetPlayMode(state, 1u); });
  if (inst->_anim.mixer != nullptr) {
    avatar::animMixerSetStreamCycle(inst->_anim.mixer, 0u, own->cycle);
  }
  if (inst->_anim.mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(inst->_anim.mixer, 0u, std::fabs(own->rate));
  }
  const uint32_t backwards = own->rate < 0.0f ? 1u : 0u;
  SetFirstController(inst, [backwards](anim::animState* state) { anim::animSetPlayDirection(state, backwards); });
  AnimDeleteOf(inst)->fadeTime = own->fadeTime;
  return 1;
}
DETIP_NATIVE(sub_8220D870, entityAvatarMiscAnimDelete_meInstConstruct);

// entityAvatarMiscAnimDelete_meInstTick(inst): the avatar's tick; once the animation is at its end the fade out starts
// (when there is one) and the avatar leaves the scene, unless it is already on its way out.
void entityAvatarMiscAnimDelete_meInstTick(avatar::avatarInst_s* inst) {
  avatar::_avatarTickInst(inst);
  if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) == 0) {
    return;
  }
  const float fadeTime = AnimDeleteOf(inst)->fadeTime;
  if (fadeTime > 0.0f) {
    // The original passes the zero it compared with in f1 and the fade time truncated to an integer as the flags.
    support::supportAvatarFxInsertCheapFadeOut(inst, 0.0f, static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(fadeTime)));
  }
  if (inst->deleteListNode.prevPtr != nullptr) {
    return;
  }
  scene::meRecursiveRemove(inst->tickTreeNode.childPtr, inst);
  scene::meRemoveInst(inst);
}
DETIP_NATIVE(sub_8220D940, entityAvatarMiscAnimDelete_meInstTick);

// entityAvatarMiscAnimDelete_meInstMessage(inst, msg): the avatar's handler; in a scene the avatar stops colliding.
// Returns the avatar handler's answer, which the original leaves in r3.
uint32_t entityAvatarMiscAnimDelete_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg) {
  const uint32_t result = avatar::_avatarMessageHandler(inst, msg);
  if (msg->id == kMsgSetScene) {
    inst->_hit.hitMask = 0u;
    inst->_deflect.surfaceMask = 0u;
  }
  return result;
}
DETIP_NATIVE(sub_8220D9C8, entityAvatarMiscAnimDelete_meInstMessage);

// entityAvatarMiscAnimDeleteInst_Serialise(stream, inst): the fade time.
int32_t entityAvatarMiscAnimDeleteInst_Serialise(serialise::serialiseStream_s* stream, avatar::avatarInst_s* inst) {
  obj::objSizeInfo_s sizes{};
  entityAvatarMiscAnimDelete_meGetSize(&sizes);
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizes.instance);
  serialise::RWFloat(stream, &AnimDeleteOf(inst)->fadeTime, "fadeTime");
  return 1;
}
DETIP_NATIVE(sub_8220DA18, entityAvatarMiscAnimDeleteInst_Serialise);

// The anim delete class getter put on the native object factory (native only: the guest's class table has it from the
// start). Runs once before the first anim delete is made.
void entityAvatarMiscAnimDeleteInstall() {
  obj::objDefSetClassFuncGet(13, entityAvatarMiscAnimDeleteClassFuncGet);
}

}  // namespace detip::native::entity
