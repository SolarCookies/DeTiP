// support_pinata_create_ida, native: the general creators, a pinata of a tag made in a scene through
// meCreatePinataAvatar with the garden's played time as its creation time and a model scale of 1. Retail 0x82575AB8
// and 0x82575C30, hooked by the tools overlay and so never decompiled in stage 1
// game/support/support_pinata/support_pinata_create.cpp; converted straight from the IDB.

#include "game/support/support_pinata/support_pinata_create_ida.h"

#include "core/native.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_access.h"
#include "game/support/support_pinata_garden.h"

namespace detip::native::spawn {

namespace {

constexpr float kModelScale = 1.0f;  // 0x8215C734

// The scene's garden's played seconds, 0 without a garden.
float CreationPlayedTime(const app::appScene_s* scene) {
  const garden::gardenMain_s* garden = app::appSceneGetGarden(scene);
  return garden != nullptr ? garden->playedSecs : 0.0f;
}

// meCreatePinataAvatar with what both creators pass: not remote, no game id, model aid or stream.
avatar::avatarInst_s* Create(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float age, avatar::avatarInst_s* creator, int32_t owner) {
  avatar::avatarInst_s* made = nullptr;
  const float creationPlayedTime = CreationPlayedTime(scene);
  support::meCreatePinataAvatar(&made, scene, pos, rot, gameScale, tag, creationPlayedTime, age, kModelScale, creator, owner, 0, nullptr, nullptr, nullptr);
  return made;
}

}  // namespace

// spawn_supportPinataCreateGeneral(scene, pos, rot, gameScale, tag, age, creator): a pinata of the tag, owned by
// nobody (0).
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float age, avatar::avatarInst_s* creator) {
  return Create(scene, pos, rot, gameScale, tag, age, creator, 0);
}
DETIP_NATIVE(sub_82575AB8, spawn_supportPinataCreateGeneral);

// spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, creator, owner, gameScale, age): the same with an owner.
avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, avatar::avatarInst_s* creator, uint32_t owner, float gameScale, float age) {
  return Create(scene, pos, rot, gameScale, tag, age, creator, static_cast<int32_t>(owner));
}
DETIP_NATIVE(sub_82575C30, spawn_supportPinataCreateGeneralEx);

avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float gameScale, int32_t tag, float age, uint32_t creator) {
  static_cast<void>(creator);
  return spawn_supportPinataCreateGeneral(scene, pos, rot, gameScale, tag, age, static_cast<avatar::avatarInst_s*>(nullptr));
}

avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, int32_t tag, uint32_t creator, uint32_t owner, float gameScale, float age) {
  static_cast<void>(creator);
  return spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, static_cast<avatar::avatarInst_s*>(nullptr), owner, gameScale, age);
}

avatar::avatarInst_s* spawn_supportPinataCreateGeneralEx(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, uint32_t unusedR6, int32_t tag, uint32_t unusedR8, uint32_t creator, uint32_t owner, float gameScale, float age) {
  static_cast<void>(unusedR6);
  static_cast<void>(unusedR8);
  static_cast<void>(creator);
  return spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, static_cast<avatar::avatarInst_s*>(nullptr), owner, gameScale, age);
}

}  // namespace detip::native::spawn
