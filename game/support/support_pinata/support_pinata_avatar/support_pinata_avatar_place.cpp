// support_pinata_avatar_place, native: an avatar placed in the garden from the player's hands or a menu: a new instance
// made for it where its kind calls for one, and the defaults each kind of placed avatar starts with.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/hit/hit_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_constants.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kUnset = -1.0f;                                    // 0x820F5ABC
constexpr float kDropFrom = 41.0f;                                 // 0x8216173C
constexpr float kDropTo = -31.0f;                                  // 0x82161740
constexpr float kAboveGround = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01

// The juice's owner kind (+28) when the avatar has no juice.
constexpr int32_t kOwnerNoJuice = 7;

// The new instance flags meCreateNewInst passes on.
constexpr uint32_t kNewInstPlain = 0;
constexpr uint32_t kNewInstKind11 = 12;

// The tag classes meCreateNewInst ages by itself (fully grown, and new), and those a new avatar gets a random yaw for.
constexpr int32_t kClassGrown = 10;
constexpr int32_t kClassNew = 18;
constexpr int32_t kClassRandomYawFirst = 5;
constexpr int32_t kClassRandomYawLast = 6;

// The hit masks of the drop onto the background: every surface, nothing ignored.
constexpr uint32_t kDropMask = 0xFFFFFFFFu;

// The fields of the entity classes' own parts the defaults set (guest offsets from +3776, the first after the pinata
// avatar's part), by the tag class they belong to.
constexpr uint32_t kFieldFoodSource = 3776;  // class 17's food source; class 35's sweet
constexpr uint32_t kFieldAction = 3784;      // class 16's action; class 21's sweet
constexpr uint32_t kField3788 = 3788;
constexpr uint32_t kField3792 = 3792;
constexpr uint32_t kField3796 = 3796;
constexpr uint32_t kField3800 = 3800;        // class 17's word, class 16's float
constexpr uint32_t kFieldAnimName = 3820;    // class 36's idle anim label
constexpr uint32_t kField3832 = 3832;
constexpr uint32_t kField4692 = 4692;
constexpr uint32_t kField4724 = 4724;
constexpr uint32_t kField4768 = 4768;
constexpr uint32_t kField5276 = 5276;

// mlVecConstOrigin (0x820EB760).
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

uint32_t& Word(avatar::avatarInst_s* avatar, uint32_t offset) {
  return *ClassField<uint32_t>(avatar, offset);
}

}  // namespace

// supportPinataAvatarPlace(avatar, pos): the avatar placed at pos (its instance made anew where its kind needs it) and
// the new instance given its defaults; returns the new instance, or null.
avatar::avatarInst_s* supportPinataAvatarPlace(avatar::avatarInst_s* avatar, const ml::mlVec* pos) {
  avatar::avatarInst_s* placed = supportPinataAvatarPlaceEx(avatar, kUnset, kUnset, pos);
  if (placed == nullptr) {
    return nullptr;
  }
  supportPinataAvatarPlaceApplyDefaults(placed, avatar->scene);
  return placed;
}
DETIP_NATIVE(sub_82565BA8, supportPinataAvatarPlace);

// supportPinataAvatarPlaceEx(avatar, a, b, pos): by the owner kind of the avatar's juice: kinds 1, 8 and 11 get a new
// instance at pos (kind 11 with flags 12), kinds 2 and 15 lose their owner instead. The float arguments are not used
// (the new instance always gets -1 for both). Returns the new instance, or null.
avatar::avatarInst_s* supportPinataAvatarPlaceEx(avatar::avatarInst_s* avatar, [[maybe_unused]] float a, [[maybe_unused]] float b, const ml::mlVec* pos) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  const int32_t kind = juice != nullptr ? juice->owner : kOwnerNoJuice;
  switch (kind) {
    case 11:
      return meCreateNewInst(avatar, kUnset, kUnset, pos, 0, kNewInstKind11);
    case 1:
    case 8:
      return meCreateNewInst(avatar, kUnset, kUnset, pos, 0, kNewInstPlain);
    case 2:
    case 15:
      supportPinataMsg_Send_SetOwner(avatar, 0);
      return nullptr;
    default:
      return nullptr;
  }
}
DETIP_NATIVE(sub_82565C10, supportPinataAvatarPlaceEx);

// meCreateNewInst(avatar, a, b, pos, c, flags): a new instance of the avatar's tag made at pos (or where the avatar is)
// with the avatar's rotation and its juice's game scale, aged 1 for grown tag classes, 0 for new ones, else as old as
// the avatar. a, b and c are not used. Returns the new instance.
avatar::avatarInst_s* meCreateNewInst(avatar::avatarInst_s* avatar, [[maybe_unused]] float a, [[maybe_unused]] float b, const ml::mlVec* pos, [[maybe_unused]] uint32_t c, uint32_t flags) {
  const int32_t tag = avatar->_pinata.tag;
  app::appScene_s* scene = avatar->scene;
  const int32_t tagClass = supportPinataTagClassify(tag);
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  ml::mlVec at;
  if (pos != nullptr) {
    at = *pos;
  } else {
    avatar::avatarPosGet(avatar, &at);
  }
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  // Retail reads the scale through a null juice too (guest address 416); natively that gives 0.
  const float scale = juice != nullptr ? juice->gameScale : 0.0f;
  float age = 0.0f;
  if (tagClass == kClassGrown) {
    age = 1.0f;
  } else if (tagClass == kClassNew) {
    age = 0.0f;
  } else {
    age = supportPinataMsg_Send_GetAge(avatar);
  }
  return meSupportAvatarPlaceCreateAvatarCommon(scene, tag, tagClass, age, &at, &rot, scale, flags);
}
DETIP_NATIVE(sub_82565D08, meCreateNewInst);

// meCreateNewInstFromTag(tag, a, b, pos, rot, c, scene): a new grown instance of tag made at pos, dropped onto the
// scene's background just above where a ray from 41 down to -31 hits it, with rot. a, b and c are not used.
avatar::avatarInst_s* meCreateNewInstFromTag(int32_t tag, [[maybe_unused]] uint32_t a, [[maybe_unused]] uint32_t b, const ml::mlVec* pos, const ml::mlRot_s* rot, [[maybe_unused]] uint32_t c, app::appScene_s* scene) {
  const int32_t tagClass = supportPinataTagClassify(tag);
  avatar::avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  ml::mlVec at = *pos;
  if (background != nullptr) {
    ml::mlVec from{pos->x, kDropFrom, pos->z};
    ml::mlVec to{pos->x, kDropTo, pos->z};
    hit::HitResult_s hit;
    if (pinatabg::pinatabgClassHitTestMovingPoint(background, &from, &to, kDropMask, 0, &hit) != 0) {
      at.y = hit.point.y + kAboveGround;
    }
  }
  ml::mlRot_s turned = *rot;
  return meSupportAvatarPlaceCreateAvatarCommon(scene, tag, tagClass, 1.0f, &at, &turned, 1.0f, 0);
}
DETIP_NATIVE(sub_82565DD8, meCreateNewInstFromTag);

// meSupportAvatarPlaceCreateAvatarCommon(scene, tag, tagClass, age, pos, rot, scale, flags): the new avatar made (tag
// classes 5 and 6 get a random yaw first, written to rot) and its journal entry unlocked. Returns the new avatar.
avatar::avatarInst_s* meSupportAvatarPlaceCreateAvatarCommon(app::appScene_s* scene, int32_t tag, int32_t tagClass, float age, const ml::mlVec* pos, ml::mlRot_s* rot, float scale, uint32_t flags) {
  if (!(tagClass < kClassRandomYawFirst) && !(tagClass > kClassRandomYawLast)) {
    const float random = RandomUnit();
    rot->y = random * ml::kTwoPi - ml::kPi;
  }
  avatar::avatarInst_s* avatar = spawn::spawn_supportPinataCreateGeneralEx(scene, pos, rot, tag, 0u, flags, scale, age);
  supportPinataMsg_Send_JournalEntryUnlock(tag);
  return avatar;
}
DETIP_NATIVE(sub_82565ED0, meSupportAvatarPlaceCreateAvatarCommon);

// supportPinataAvatarPlaceApplyDefaults(avatar, scene): the avatar's juice marked placed (and placed while hosting),
// then the defaults of its tag class: a food source and maturity for class 17, the idle anim for class 36, the stats
// default for class 16, the resting action of buds and sweets, the preferred surfaces of bif trees and plants.
void supportPinataAvatarPlaceApplyDefaults(avatar::avatarInst_s* avatar, app::appScene_s* scene) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr) {
    juice->speechevents.unknown_1C[0] = 1;  // placed (+0x320)
    if (IsHosting()) {
      juice->speechevents.unknown_1C[1] |= 1u;  // placed while hosting (+0x324)
    }
  }
  switch (avatar->_pinata.tagClass) {
    case 17: {
      auto* source = ClassField<Ptr<scene::scenePinataFoodSource_s>>(avatar, kFieldFoodSource);
      const bool hasSource = *source != nullptr;
      Word(avatar, kField3796) = 6;
      Word(avatar, kField3800) = 8;
      if (!hasSource) {
        *source = scene::scenePinataFoodSourceInsert(scene::scenePinataGetFoodSources(app::appSceneGetPinata(scene)), avatar, avatar, nullptr, 0, 1);
      }
      avatar->_pinata.isMature = 1;
      Word(avatar, kField3832) = 4;
      pinataavatar::pinataavatarInstSetMature(avatar, 1);
      Word(avatar, kField4724) = 1;
      break;
    }
    case 36: {
      Word(avatar, kField3792) = 1;
      Word(avatar, kField3796) = 3;
      if (avatar->_anim.table != nullptr) {
        const anim::animTableEntry_s* entry = avatar::avatarAnimTableGetAnimTableEntry(avatar, ClassField<const char>(avatar, kFieldAnimName), nullptr);
        if (entry != nullptr) {
          avatar::avatarAnimTableSetAnimFromExternTableEntry(avatar, avatar->_anim.table, entry);
        }
      }
      anim::animMixer_s* mixer = avatar->_anim.mixer;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycle(mixer, 0, 1.0f);
      }
      avatar::avatarAnimPostAttachUpdate(avatar);
      Word(avatar, kField4768) = 1;
      break;
    }
    case 16: {
      float* current = ClassField<float>(avatar, kField3800);
      const float value = *current;
      Word(avatar, kFieldAction) = 1;
      if (value == 0.0f) {
        // The original reads the default through a null stats unit too (guest address 892); the accessor gets null.
        *current = stats::statsAvatarFlowerHeadGetTimer(StatsOf(avatar));
      }
      Word(avatar, kField4692) = 1;
      break;
    }
    case 28:
      Word(avatar, kField5276) = 1;
      Word(avatar, kField3792) = 4;
      break;
    case 7:
      entity::entityAvatarPinataBudSetInitialActionRestOnFloorEx(avatar, 0, 1, 1, scene);
      break;
    case 6:
      entity::entityAvatarPinataBifTreeInstSetPreferredSurfaces(avatar);
      break;
    case 5:
      entity::entityAvatarPinataBifPlantInstSetPreferredSurfaces(avatar);
      break;
    case 35:
      supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar, ClassField<supportPinataAvatarSweet_s>(avatar, kFieldFoodSource), nullptr, 1, 1);
      break;
    case 21:
      supportPinataAvatarSweetSetInitialActionRestOnFloor(avatar, ClassField<supportPinataAvatarSweet_s>(avatar, kFieldAction), &kOrigin, 1, 1);
      break;
    case 25:
      Word(avatar, kField3796) = 1;
      Word(avatar, kField3788) = 3;
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82565FC0, supportPinataAvatarPlaceApplyDefaults);

}  // namespace detip::native::support
