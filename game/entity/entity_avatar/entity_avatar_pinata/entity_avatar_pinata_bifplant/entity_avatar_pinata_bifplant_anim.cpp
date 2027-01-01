// entity_avatar_pinata_bifplant_anim, native: the reactions a plant plays over its growth animation: being watered
// (react, then out of it) and being hit.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

// entityAvatarPinataBifPlantInst_s.animMode.
constexpr int32_t kModeNone = 0;
constexpr int32_t kModeWaterReact = 1;
constexpr int32_t kModeWaterReactWait = 2;
constexpr int32_t kModeWaterReactOutOf = 3;

constexpr float kReactTime = 10.0f;  // 0x8210A9F4
constexpr uint32_t kFoundNameSize = 256;

// Whether the avatar's stream 0 plays the water react anim of its table: the name of the anim the table's entry holds
// (found by its hash, the empty name when unknown or when the table lacks it) against the stream's.
bool PlaysWaterReact(avatar::avatarInst_s* inst) {
  const char* playing = avatar::avatarAnimGetStreamAnimationName(inst, 0u);
  const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(inst, ReactAnimName(kAnimWaterReact), nullptr);
  // assetDbFindByHash fills a buffer of its own (0x83EB0740 on the guest); a miss gives the empty name.
  static char found[kFoundNameSize];
  const char* name = asset::assetDbFindByHash(found, entry != nullptr ? entry->animName : nullptr) != 0 ? found : "";
  return gl::glStringCompare(playing, name) == 0;
}

// Stream 0's cycle back to its start once it ends.
void RestartAtEnd(avatar::avatarInst_s* inst) {
  if (avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0 && inst->_anim.mixer.get() != nullptr) {
    avatar::animMixerSetStreamCycle(inst->_anim.mixer, 0u, 0.0f);
  }
}

}  // namespace

// _entityAvatarPinataBifPlantInstSetAnimMode(inst, mode): a new reaction mode: water react (restarted when it plays
// already, with the reaction timer set) or out of it.
void _entityAvatarPinataBifPlantInstSetAnimMode(avatar::avatarInst_s* inst, int32_t mode) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  if (plant->animMode == mode) {
    return;
  }
  plant->animMode = mode;
  if (mode == kModeWaterReact) {
    if (PlaysWaterReact(inst)) {
      RestartAtEnd(inst);
    } else {
      plant->animID = 1;
      PlayAnim(inst, ReactAnimName(kAnimWaterReact));
    }
    plant->stuntedAlertTimer = kReactTime;
  } else if (mode == kModeWaterReactOutOf) {
    plant->animID = 2;
    PlayAnim(inst, ReactAnimName(kAnimWaterReactOutOf));
  }
}
DETIP_NATIVE(sub_823079C0, _entityAvatarPinataBifPlantInstSetAnimMode);

// _entityAvatarPinataBifPlantInstAnimTick(inst): water this tick starts the water react; it loops while the plant is
// watered, then waits for its end and plays out of it, and the mode ends with that anim. The watered flag is cleared.
void _entityAvatarPinataBifPlantInstAnimTick(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(inst);
  if (plant->isBeingWatered != 0) {
    _entityAvatarPinataBifPlantInstSetAnimMode(inst, kModeWaterReact);
  }
  const int32_t mode = plant->animMode;
  if (mode == kModeWaterReact) {
    if (PlaysWaterReact(inst)) {
      if (plant->isBeingWatered == 0) {
        if (plant->animMode != kModeWaterReactWait) {
          plant->isBeingWatered = 0;
          plant->animMode = kModeWaterReactWait;
          return;
        }
      } else {
        RestartAtEnd(inst);
      }
    }
  } else if (mode == kModeWaterReactWait) {
    if (PlaysWaterReact(inst) && avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0 && plant->animMode != kModeWaterReactOutOf) {
      plant->animMode = kModeWaterReactOutOf;
      plant->animID = 2;
      PlayAnim(inst, ReactAnimName(kAnimWaterReactOutOf));
    }
  } else if (mode == kModeWaterReactOutOf) {
    if (PlaysWaterReact(inst) && avatar::avatarAnimIsStreamAtEnd(inst, 0u) != 0 && plant->animMode != kModeNone) {
      plant->animMode = kModeNone;
    }
  }
  plant->isBeingWatered = 0;
}
DETIP_NATIVE(sub_82307B30, _entityAvatarPinataBifPlantInstAnimTick);

}  // namespace detip::native::entity
