// support_pinata_impact, native: what an impact does to an avatar: the impact sound a remote box played, and an avatar
// exploding into parts and booty when hit hard enough (or when the host tells it to).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_fx/entity_avatar_fx_explodeparts.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"

namespace detip::native::support {

using namespace pinata_label;

namespace {

// The explode parts' timings: 0.7, 1.0, a cleared word, 0.2 and 0.3; and their type.

constexpr int32_t kStateHoleDug = 10;
constexpr int32_t kStateBuried = 27;
constexpr int32_t kStateInWater = 39;
constexpr int32_t kStateFloating = 40;
constexpr int32_t kRegionGarden = 3;
constexpr int32_t kTagTotem = 859;

// The pinata's state (+136).
int32_t StateOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// The avatar's model has parts to explode into: its model's scenegraph has extended joints.
bool HasExplodeParts(const avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model.get();
  if (model == nullptr) {
    return false;
  }
  const scenegraph::dbScenegraph_s* scenegraph = model->runtime->scenegraph.get();
  return scenegraph != nullptr && scenegraph->numExtendedJoints != 0;
}

// The explode parts fx made for the avatar with the common burst (the original builds its params in its own frame).
void SpawnExplodeParts(avatar::avatarInst_s* avatar) {
  auto* params = static_cast<entity::entityAvatarFxExplodePartsParams_s*>(gl::glMemAllocCleared(entity::entityAvatarFxExplodePartsParamsSize()));
  entity::entityAvatarFxExplodePartsParamsInit(params, avatar);
  entity::ExplodePartsSetBurst(params, avatar->_model.scale.z);
  obj::objFactoryNewInstX(reinterpret_cast<obj::objParams_s*>(params));
  gl::glMemFree(params);
}

// The loud noise an explosion makes at the avatar's position.
void SendLoudNoise(avatar::avatarInst_s* avatar) {
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  supportPinataMsg_Send_LoudNoise(&pos, avatar->scene.get());
}

}  // namespace

// supportPinataImpactNetSyncHandleImpactSfx(avatar, msg, offset) (name proposed): a received impact sound played on the
// avatar for its session key.
void supportPinataImpactNetSyncHandleImpactSfx(avatar::avatarInst_s* avatar, live::liveMsg_s* msg, uint32_t offset) {
  uint8_t key = 0;
  uint32_t sfx = 0;
  uint8_t* buffer = UnpackLiveMsg(msg, offset);
  live::netPackInst_s* pack = net::netPackGetPinataImpactSfxPack();
  net::netPackInstCompressFrom(pack, buffer, &sfx, 0u, kGameIdBits);
  net::netPackCommonCompressSessionKeyFrom(buffer, &key, net::netPackInstGetBits(pack) + kGameIdBits);
  pinataavatar::pinataavatarImpactPlayImpactSfx(avatar, sfx, key, nullptr);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8257ECE0, supportPinataImpactNetSyncHandleImpactSfx);

// supportPinataImpactHandleImpact(avatar, other, pos, dir, b, force, threshold): an impact of at least the threshold
// explodes the avatar (buried, in a hole or in water only inside the garden): its parts fly, the host tells the other
// boxes, a loud noise goes out, its booty drops and it leaves the scene. Always 1.
uint32_t supportPinataImpactHandleImpact(avatar::avatarInst_s* avatar, [[maybe_unused]] avatar::avatarInst_s* other, const ml::mlVec* pos, [[maybe_unused]] const ml::mlVec* dir, [[maybe_unused]] uint32_t b, uint32_t force, uint32_t threshold) {
  if (force < threshold) {
    return 1;
  }
  const int32_t state = StateOf(avatar);
  if (state == kStateBuried || state == kStateHoleDug || state == kStateInWater || state == kStateFloating) {
    if (supportPinataAvatarGetGardenRegionAtPosition(avatar) != kRegionGarden) {
      return 1;
    }
  }
  // The original tests the parts three times over; nothing changes between the tests.
  if (HasExplodeParts(avatar)) {
    SpawnExplodeParts(avatar);
    if (IsHosting()) {
      supportPinataImpactNetSyncSendExplode(avatar, pos);
    }
  }
  SendLoudNoise(avatar);
  supportPinataBootyCreateForAvatar(avatar);
  scene::sceneAvatarRemoveInstX(avatar);
  return 1;
}
DETIP_NATIVE(sub_8257EDB0, supportPinataImpactHandleImpact);

// supportPinataImpactDoExplodeByRemote(avatar): the explosion another box reported, played here: the parts fly and a
// loud noise goes out (totem pieces and the totem do not explode).
void supportPinataImpactDoExplodeByRemote(avatar::avatarInst_s* avatar) {
  if (supportPinataTagIsTotemPiece(avatar->_pinata.tag) != 0) {
    return;
  }
  if (avatar->_pinata.tag == kTagTotem) {
    return;
  }
  if (HasExplodeParts(avatar)) {
    SpawnExplodeParts(avatar);
  }
  SendLoudNoise(avatar);
}
DETIP_NATIVE(sub_8257EF38, supportPinataImpactDoExplodeByRemote);

}  // namespace detip::native::support
