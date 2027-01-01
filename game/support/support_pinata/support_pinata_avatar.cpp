// support_pinata_avatar, native: what the pinata code asks of any avatar: turning it into another, the garden region
// it is in, whether it is an obstruction, where it is interacted with, its pitch and fade, its availability, the sweets
// an avatar holds and the animals told about them, and the garden's edges keeping it in.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_strategy_types.h"
#include "game/avatar/avatar.h"
#include "game/budget/budget.h"
#include "game/db/db.h"
#include "game/ds/ds_list2.h"
#include "game/ml/ml_angle.h"
#include "game/modding/avatars/item_fall.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/tags/tags.h"
#include "math/math_pow.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rotate.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kFull = 255.0f;                                        // 0x82161110
constexpr float kDropRadius = 48.0f;                                   // 0x82161844
constexpr float kOneThird = std::bit_cast<float>(0x3EAAAAABu);         // 0x821612D0
constexpr float kFourPi = std::bit_cast<float>(0x41490FDBu);           // 0x821616BC
constexpr float kLaunchUp = 90.0f;                                     // 0x82133594
constexpr float kItemMinSpeed = std::bit_cast<float>(0x3F4CCCCDu);     // 0.8, 0x8204CCD0
constexpr float kItemMaxSpeed = std::bit_cast<float>(0x3FB33333u);     // 1.4, 0x8212D028
constexpr float kCursorRadius = std::bit_cast<float>(0x4128F5C3u);     // 10.56, 0x821618D4
constexpr float kCursorReach = std::bit_cast<float>(0x40E66666u);      // 7.2, 0x821618D8

constexpr int32_t kTagGoodSweet = 1353;
constexpr uint32_t kRegionHole = 3;

// The cursor offsets by direction (0x820E6260): the point ahead of a carried item.
constexpr ml::mlVec kCursorOffsets[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};

// The volume unit flag of an interact volume, the house's bounding cylinder mask and the body state of a flattened
// actor.
constexpr uint32_t kVolumeInteract = 0x400;
constexpr uint32_t kCylinderMaskHouse = 1024;
constexpr uint32_t kBodyStateFlat = 147;

// The tag classes of the avatars the pinata code tells apart (the avatar's _pinata.tagClass).
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassSleepingAnimal = 2;
constexpr int32_t kClassItem = 12;
constexpr int32_t kClassCarried = 13;
constexpr int32_t kClassHome = 18;
constexpr int32_t kClassHouse = 19;
constexpr int32_t kClassPlaced = 27;

// The obstruction tests: the pests that break through obstructions ("pest" animals of strategy 1171), the obstruction
// state and block kind (+3820) no ordinary pinata breaks, the body flag of an animal that can break things (+1114) and
// the size table of what breaks what (a byte per logical size, ten a row).
constexpr uint32_t kStrategyPest = 1171;
constexpr uint32_t kObjDefAnimal = 5;
constexpr int32_t kTagTotemBase = 859;
constexpr int32_t kClassBlocked = 6;
constexpr int32_t kBlockedHard = 12;
constexpr uint32_t kBodyFlagCanBreak = 74;
constexpr uint32_t kSearchFlagsAll = 0x80000;
constexpr uint32_t kBreakTableRow = 10;

// The life sweet of a species ("supportPinataTag_LifeSweet_<name>", 0x82149A84) and the class the garden budget counts
// it as.
constexpr const char* kLifeSweetFormat = "supportPinataTag_LifeSweet_%s";
constexpr int32_t kClassLifeSweet = 21;

// The item classes meAddItemsToVolume sets up: sweets launched, eggs and the like resting once landed.
constexpr int32_t kClassSweet = 28;
constexpr int32_t kClassEgg = 35;

// The messages: an avatar dropped (588) and sweets burst nearby (483).
constexpr uint32_t kMsgAvatarDropped = 588;
constexpr uint32_t kMsgSweetExplosion = 483;

// The animal class mask of the dropped search (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kAnimalSearchFlags = {0x800, 4, 0};

// What a burst of sweets tells the animals (483): where and how many.
struct MsgSweetExplosion_s {
  obj::objMsg_s head;
  float x;
  float y;
  float z;
  uint32_t count;
};

// The fields of the entity classes' own parts these functions reach (by their guest offsets): the block kind of an
// obstruction, the cursor carrying an item and how, the action state and mode of a launched sweet, and the spin and
// resting action of a life sweet (its class's part) and of an egg.
constexpr uint32_t kClassEggAction = 3776;
constexpr uint32_t kClassCarryMode = 3780;
constexpr uint32_t kClassSweetAction = 3784;
constexpr uint32_t kClassActionState = 3792;
constexpr uint32_t kClassActionMode = 3796;
constexpr uint32_t kClassBlockKind = 3820;
constexpr uint32_t kClassCarryingCursor = 3828;
constexpr uint32_t kClassEggSpin = 3836;
constexpr uint32_t kClassSweetSpin = 3844;

// mlVecConstOrigin (0x820EB760).
constexpr ml::mlVec kOrigin = {0.0f, 0.0f, 0.0f};

// The next pinata avatar of the scene's list (linked by the actor part's list node, guest +2400), null after the last.
avatar::avatarInst_s* NextPinata(avatar::avatarInst_s* animal) {
  ds::dsLinkedListNode_s* next = ActorPartOf(animal)->actorListNode.nextPtr.get();
  return next != nullptr ? AvatarOfActorPart(reinterpret_cast<actor::actorInst_s*>(next)) : nullptr;
}

// A shop helper tag: 390 to 393 or 403.
bool IsShopHelper(int32_t tag) {
  return (tag >= 390 && tag <= 393) || tag == 403;
}

int32_t TagClassOf(const avatar::avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// The volume of a sphere of the radius: 4 pi r^3 / 3.
float SphereVolume(float radius) {
  const float cube = math::mathPow(radius, 3.0f);
  return cube * kFourPi * kOneThird;
}

// The share of `count` a part of the volume takes, rounded: share * count + 0.5, toward zero.
uint32_t ShareOf(float part, float whole, uint32_t count) {
  const float share = part / whole;
  const float countF = static_cast<float>(count);
  return static_cast<uint32_t>(ml::ConvertToInt32TowardZero(share * countF + 0.5f));
}

// The diggable surface of an avatar's garden (its juice's +8), null when it has none.
diggablesurface::diggablesurfaceInst_s* AvatarDiggableSurface(const avatar::avatarInst_s* avatar) {
  return DiggableSurfaceOfGarden(JuiceOf(avatar)->garden.get());
}

}  // namespace

// supportPinataGetCursorOffsets() (native only): g_supportPinataCursorOffsets (0x820E6260, constant data), a unit vector
// per fence and carry direction: +x, -z, -x, +z.
const ml::mlVec* supportPinataGetCursorOffsets() {
  return kCursorOffsets;
}

// supportPinataAvatarCanBreakThroughObstruction(actor, obstruction): whether the actor breaks through the
// obstruction: never a decoy or a totem piece. A host's pest breaks through any obstruction, or a blocking one not of
// the hard kind. Otherwise the obstruction must be one (a shop helper passes any its owner may search), the actor an
// animal whose body can break things, and for an ordinary pinata the obstruction not in classes 6, 18, 19 or 41, nor in
// class 27 with tags 733, 757 or 849 to 853 (other tags only inside the garden). Then the size table answers; a shop
// helper with no entry still passes what it may search, and a blocking obstruction unless of the hard kind.
uint32_t supportPinataAvatarCanBreakThroughObstruction(avatar::avatarInst_s* actor, avatar::avatarInst_s* obstruction) {
  uint32_t searched = 0;
  if (supportPinataObjIsDecoy(actor) != 0) {
    return 0;
  }
  if (TagClassOf(actor) == kClassPlaced) {
    const int32_t tag = actor->_pinata.tag;
    if (supportPinataTagIsTotemPiece(tag) != 0 || tag == kTagTotemBase) {
      return 0;
    }
  }
  if (TagClassOf(actor) == kClassAnimal) {
    const int32_t tag = actor->_pinata.tag;
    if (supportPinataTagClassify(tag) == 0) {
      if (tags::IsSour(tag) && !IsClient() && StrategyOf(actor)->strategyId == kStrategyPest) {
        if (supportPinataAvatarIsObstruction(obstruction) != 0) {
          return 1;
        }
        if (TagClassOf(obstruction) == kClassBlocked && *ClassField<int32_t>(obstruction, kClassBlockKind) != kBlockedHard) {
          return 1;
        }
      }
    }
  }
  if (!IsShopHelper(actor->_pinata.tag) && supportPinataAvatarIsObstruction(obstruction) == 0) {
    return 0;
  }
  if (obj::objInstIsDerivedFrom(AsObj(actor), kObjDefAnimal) == 0) {
    return 0;
  }
  if (BodyFlags(BodyOf(actor))[kBodyFlagCanBreak] == 0) {
    return 0;
  }
  if (IsShopHelper(actor->_pinata.tag)) {
    const scene::scenePinataSearchFlags_s flags = {kSearchFlagsAll, 0, 0};
    player::playerInst_s* host = player::playerMainGetHost();
    searched = scene::scenePinataSearchFlagsTestAvatarAgainst(obstruction, &flags, 0, host);
    if (searched == 0) {
      return 0;
    }
  } else if (TagClassOf(actor) == kClassAnimal) {
    bool regionCheck = false;
    switch (TagClassOf(obstruction)) {
      case 6:
      case 18:
      case 19:
      case 41:
        return 0;
      case kClassPlaced:
        switch (obstruction->_pinata.tag) {
          case 733:
          case 757:
          case 849:
          case 850:
          case 851:
          case 852:
          case 853:
            return 0;
          default:
            regionCheck = true;
            break;
        }
        break;
      default:
        break;
    }
    if (regionCheck && static_cast<int32_t>(supportPinataAvatarGetGardenRegionAtPosition(actor)) != static_cast<int32_t>(kRegionHole)) {
      return 0;
    }
  }

  // Retail quirk: an obstruction without stats reads its size from address 0 + 672.
  const stats::statsCommon_s* stats = StatsOf(obstruction);
  const uint8_t* table = scene::scenePinataGetBreakTable(app::appSceneGetPinata(actor->scene.get()));
  const uint32_t size = stats::statsCommonGetBreakSize(stats);
  const uint32_t logical = supportPinataMsg_Send_GetLogicalSize(actor);
  const uint32_t breaks = table[size * kBreakTableRow + logical - 1];
  if (breaks != 0) {
    return breaks;
  }
  if (!IsShopHelper(actor->_pinata.tag)) {
    return 0;
  }
  if (TagClassOf(obstruction) == kClassBlocked) {
    return *ClassField<int32_t>(obstruction, kClassBlockKind) != kBlockedHard ? 1u : 0u;
  }
  return searched != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8256F450, supportPinataAvatarCanBreakThroughObstruction);

// meAddLifeSweetToVolume(avatar, sphere): the life sweet of the avatar's species made in the sphere (when the tag
// exists, is usable and the garden budget allows it): resting on the floor with a random turn of -2 pi to 2 pi about
// each axis, worth what the avatar is.
void meAddLifeSweetToVolume(avatar::avatarInst_s* avatar, const ml::mlVec* sphere) {
  char name[256];
  const int32_t baseTag = supportPinataAnimalGetBaseTag(avatar->_pinata.tag);
  libcmt::sprintf_s(name, sizeof(name), kLifeSweetFormat, supportPinataTagGetResourceName(baseTag));
  const int32_t tag = supportPinataTagGetFromName(name);
  if (tag == kTagNull) {
    return;
  }
  if (supportPinataTagIsUsable(tag) == 0) {
    return;
  }
  // The original inlines the space check for the life sweet here (budget::CheckTag runs its rules).
  if (budget::CheckTag(tag, kClassLifeSweet, budget::CheckFrom::kSpaceCheck) == 0) {
    return;
  }

  // Four draws: the first is dropped, the second turns z, the third y and the fourth x.
  NextRandomSeed();
  const float second = OneToTwoOf(NextRandomSeed());
  const float third = OneToTwoOf(NextRandomSeed());
  const uint32_t fourth = NextRandomSeed();
  ml::mlRot_s rot;
  rot.y = (third - 1.0f) * kFourPi - ml::kTwoPi;
  rot.r = (second - 1.0f) * kFourPi - ml::kTwoPi;
  rot.p = RandomUnit(fourth) * kFourPi - ml::kTwoPi;
  avatar::avatarInst_s* sweet = spawn::spawn_supportPinataCreateGeneral(avatar->scene.get(), sphere, &rot, 1.0f, tag, 1.0f, avatar);
  ml::mlVec& velocity = entity::avatar_support::PinataAvatarOf(sweet)->velocity;
  velocity = {};
  ml::mlRot_s& spin = *ClassField<ml::mlRot_s>(sweet, kClassSweetSpin);
  spin = rot;
  supportPinataAvatarSweetSetInitialActionRestOnFloor(sweet, ClassField<supportPinataAvatarSweet_s>(sweet, kClassSweetAction), &kOrigin, 1, 0);
  const int32_t value = supportPinataMsg_Send_CalculateValue(avatar, 0, 0);
  const float valueFloat = static_cast<float>(value);
  pinatajuice::pinatajuiceSetBasicValue(JuiceOf(sweet), ml::ConvertToInt32TowardZero(valueFloat));
}
DETIP_NATIVE(sub_82570CB0, meAddLifeSweetToVolume);

// supportPinataAvatarTransmute(avatar, tag): the avatar replaced by a new one of `tag` at its place (set on the
// diggable surface) and rotation, when the garden budget has room for the tag; the new avatar is told what it was made
// from and the old one removed. Returns the new avatar, null when none was made (or tag is the null tag).
avatar::avatarInst_s* supportPinataAvatarTransmute(avatar::avatarInst_s* avatar, int32_t tag) {
  if (tag == kTagNull) {
    return nullptr;
  }
  app::appScene_s* scene = avatar->scene.get();
  diggablesurface::diggablesurfaceInst_s* surface = nullptr;
  if (garden::gardenBudgetGetIsTagAvailable(tag, supportPinataTagClassify(tag)) == 0) {
    return nullptr;
  }
  surface = AvatarDiggableSurface(avatar);
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(avatar, &pos);
  pos.y = diggablesurface::diggablesurfaceInstGetSurfaceHeightFromWorldPosition(surface, &pos);
  avatar::avatarRotGetPYR(avatar, &rot);
  avatar::avatarInst_s* created = spawn::spawn_supportPinataCreateGeneral(scene, &pos, &rot, 1.0f, tag, 1.0f, avatar);
  supportPinataMsg_Send_CreatedByTransmute(created, JuiceOf(avatar)->tag);
  scene::sceneAvatarRemoveInstX(avatar);
  return created;
}
DETIP_NATIVE(sub_8256F158, supportPinataAvatarTransmute);

// supportPinataAvatarGetGardenRegionAtPosition(avatar): the id of the garden region the avatar stands in (the garden
// of its juice), 0 outside every region or without a garden.
uint32_t supportPinataAvatarGetGardenRegionAtPosition(avatar::avatarInst_s* avatar) {
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  if (garden == nullptr || garden::gardenRegionContainsPosition(app::appSceneGetRegions(garden::gardenMainGetScene(garden)), &pos, 1) == 0) {
    return 0;
  }
  return static_cast<uint32_t>(garden::gardenRegionGetClosestRegionId(garden, &pos));
}
DETIP_NATIVE(sub_8256F248, supportPinataAvatarGetGardenRegionAtPosition);

// supportPinataAvatarIsObstruction(avatar): whether the avatar blocks the animals' way: never a decoy; an animal
// (class 0) that has a cocoon and can be destroyed; houses, homes and the like (classes 13, 18, 19, 41, 42); a placed
// object (class 27) when it is no totem piece, not tag 859, 733 or 849 to 853, and stands in a hole region (3).
uint32_t supportPinataAvatarIsObstruction(avatar::avatarInst_s* avatar) {
  if (supportPinataObjIsDecoy(avatar) != 0) {
    return 0;
  }
  switch (avatar->_pinata.tagClass) {
    case 0:
      return supportPinataMsg_Send_HasCocoonAndCanBeDestroyed(avatar);
    case 27: {
      const int32_t tag = avatar->_pinata.tag;
      if (supportPinataTagIsTotemPiece(tag) != 0 || tag == kTagTotemBase) {
        return 0;
      }
      const int32_t again = avatar->_pinata.tag;
      if (again == 733 || (again > 848 && again <= 853)) {
        return 0;
      }
      return supportPinataAvatarGetGardenRegionAtPosition(avatar) == kRegionHole ? 1u : 0u;
    }
    case 13:
    case 18:
    case 19:
    case 41:
    case 42:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8256F2D8, supportPinataAvatarIsObstruction);

// supportPinataAvatarLogPlayerEvent(avatar, event): the event logged in the current player's history with the
// avatar's species tag.
void supportPinataAvatarLogPlayerEvent(avatar::avatarInst_s* avatar, uint32_t event) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const int32_t tag = supportPinataAnimalGetBaseTag(avatar->_pinata.tag);
  player::playerHistoryAddEventEx(player::playerInstGetHistory(player), event, tag, 1);
}
DETIP_NATIVE(sub_8256FC88, supportPinataAvatarLogPlayerEvent);

// supportPinataAvatarGetInteractPosAndRadius(avatar, pos, radius, useCursor): where an animal interacts with the avatar
// and how close: a house (class 19) its bounding cylinder, a carried item (class 13, carried by a cursor in mode 1, 4
// or 7) a point ahead of it, else its first interact volume (flag 0x400, flattened for class 12 and for an animal
// whose body is in state 147). Nonzero for those; otherwise the avatar's position and its scaled first volume's
// radius, and 0.
int32_t supportPinataAvatarGetInteractPosAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* pos, float* radius, uint32_t useCursor) {
  float fallback = 0.0f;
  *radius = 0.0f;
  const db::dbModel_s* model = avatar->_model.model.get();
  if (model != nullptr) {
    const int32_t tagClass = TagClassOf(avatar);
    bool walk = true;
    if (tagClass == kClassCarried) {
      if (useCursor != 0 && *ClassField<uint32_t>(avatar, kClassCarryingCursor) != 0) {
        const int32_t mode = *ClassField<int32_t>(avatar, kClassCarryMode);
        if (mode == 1 || mode == 4 || mode == 7) {
          ml::mlVec at;
          avatar::avatarPosGet(avatar, &at);
          *radius = kCursorRadius;
          const ml::mlVec& offset = kCursorOffsets[JuiceOf(avatar)->rotate.axis];
          *pos = at + offset * kCursorReach;
          return 1;
        }
      }
    } else if (tagClass == kClassHouse) {
      walk = false;
      prim::PrimCylinder_s cylinder;
      if (static_cast<int32_t>(avatar::avatarVolumeCalculateBoundingCylinderX(avatar, &cylinder, kCylinderMaskHouse, 1, 1)) > 0) {
        *pos = cylinder.base;
        *radius = cylinder.radius;
        return 1;
      }
    }
    if (walk) {
      const avatar::avatarVolumeUnit_s* unit = FirstVolumeUnit(model);
      while (unit != nullptr) {
        if ((unit->surfaceMask & kVolumeInteract) != 0) {
          break;
        }
        unit = NextVolumeUnit(unit);
      }
      if (unit != nullptr) {
        *radius = SphereTransform(unit, &avatar->_mtx.basis, ModelPose(avatar), pos);
        const bool flat = tagClass == kClassAnimal ? BodyOf(avatar)->_state.id == kBodyStateFlat : tagClass == kClassItem;
        if (flat) {
          pos->y = 0.0f;
        }
        return 1;
      }
    }
  }
  avatar::avatarPosGet(avatar, pos);
  const db::dbModel_s* holder = avatar->_model.model.get();
  if (holder != nullptr) {
    const db::dbExtent_s* first = db::dbModelGetExtent(holder);
    if (first != nullptr) {
      fallback = std::fabs(avatar->_model.scale.z * first->boundingSphereRadius * avatar->scale.z);
    }
  }
  *radius = fallback;
  return 0;
}
DETIP_NATIVE(sub_8256FCF8, supportPinataAvatarGetInteractPosAndRadius);

// supportPinataAvatarGetInteractOffsetAndRadius(avatar, offset, radius, a): for homes, houses and placed objects
// (classes 18, 19, 27) the XZ offset from the avatar to its interact point and the radius there; nonzero then.
// Otherwise the offset is zero. The fourth argument is not read.
int32_t supportPinataAvatarGetInteractOffsetAndRadius(avatar::avatarInst_s* avatar, ml::mlVec* offset, float* radius, [[maybe_unused]] uint32_t a) {
  const int32_t tagClass = TagClassOf(avatar);
  if ((tagClass >= kClassHome && tagClass <= kClassHouse) || tagClass == kClassPlaced) {
    ml::mlVec interact;
    if (supportPinataAvatarGetInteractPosAndRadius(avatar, &interact, radius, 1) != 0) {
      ml::mlVec at;
      avatar::avatarPosGet(avatar, &at);
      *offset = {interact.x - at.x, 0.0f, interact.z - at.z};
      return 1;
    }
  }
  *offset = {};
  return 0;
}
DETIP_NATIVE(sub_8256FF50, supportPinataAvatarGetInteractOffsetAndRadius);

// supportPinataAvatarApplyInteractOffsetToPos(avatar, pos): pos moved back by the avatar's interact offset and raised
// by its pickup offset (the juice's +580, while something has picked it up: the id at +552).
void supportPinataAvatarApplyInteractOffsetToPos(avatar::avatarInst_s* avatar, ml::mlVec* pos) {
  ml::mlVec offset;
  float radius = 0.0f;
  if (supportPinataAvatarGetInteractOffsetAndRadius(avatar, &offset, &radius, 1) != 0) {
    *pos -= offset;
  }
  const pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  const float height = (juice != nullptr && juice->pickup.pickedUpBy.id.id != 0) ? juice->pickup.offset : 0.0f;
  pos->y += height;
}
DETIP_NATIVE(sub_82570010, supportPinataAvatarApplyInteractOffsetToPos);

// supportPinataAvatarSetPosAndApplyInteractOffset(avatar, pos): the avatar placed so that its interact point is at pos;
// an actor (class 0 or 2) through actorPosSet, anything else through avatarPosSet and a new matrix.
void supportPinataAvatarSetPosAndApplyInteractOffset(avatar::avatarInst_s* avatar, const ml::mlVec* pos) {
  ml::mlVec at = *pos;
  supportPinataAvatarApplyInteractOffsetToPos(avatar, &at);
  const int32_t tagClass = TagClassOf(avatar);
  if (tagClass == kClassAnimal || tagClass == kClassSleepingAnimal) {
    actor::actorPosSet(avatar, &at);
    return;
  }
  avatar::avatarPosSet(avatar, &at);
  avatar::avatarMtxBuild(avatar);
}
DETIP_NATIVE(sub_825700C0, supportPinataAvatarSetPosAndApplyInteractOffset);

// supportPinataAvatarAdjustPitch(avatar, amount, blend, height, pitch, roll): with amount below 0, either the avatar's
// height, pitch and roll recorded (blend not below 0: the angles wrapped into one turn), or its pitch and roll blended
// back from the recorded ones as it rises to the recorded height (mlMap from height to 0) and set.
void supportPinataAvatarAdjustPitch(avatar::avatarInst_s* avatar, float amount, float blend, float* height, float* pitch, float* roll) {
  ml::mlVec pos;
  ml::mlRot_s pyr;
  avatar::avatarPosGet(avatar, &pos);
  avatar::avatarRotGetPYR(avatar, &pyr);
  if (!(amount < 0.0f)) {
    return;
  }
  if (!(blend < 0.0f)) {
    *height = pos.y;
    *pitch = ml::angle::ModPI(pyr.p);
    *roll = ml::angle::ModPI(pyr.r);
    return;
  }
  const float recorded = *height;
  const float now = pos.y;
  pyr.p = ml::mlMap(now, recorded, 0.0f, *pitch, 0.0f);
  pyr.r = ml::mlMap(now, recorded, 0.0f, *roll, 0.0f);
  avatar::avatarRotSetPYR(avatar, &pyr);
}
DETIP_NATIVE(sub_82570158, supportPinataAvatarAdjustPitch);

// supportPinataAvatarFadeOut(avatar, time, duration): the avatar's juice faded by time over duration (fully at 0 or past
// the end): its colour white with that alpha, and the alpha kept as its blend.
void supportPinataAvatarFadeOut(avatar::avatarInst_s* avatar, float time, float duration) {
  float alpha = 1.0f;
  if (!(duration == 0.0f)) {
    const float share = time / duration;
    if (!(share > 1.0f)) {
      alpha = std::max(0.0f, share);
    }
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(avatar);
  if (juice != nullptr) {
    const uint32_t level = static_cast<uint32_t>(ml::ConvertToInt64TowardZero(static_cast<double>(alpha * kFull))) & 0xFFu;
    juice->colour.rgb = 0xFFFFFF00u | level;
  }
  pinatajuice::pinatajuiceInst_s* again = JuiceOf(avatar);
  if (again != nullptr) {
    again->colour.blend = alpha;
  }
}
DETIP_NATIVE(sub_82570268, supportPinataAvatarFadeOut);

// supportPinataAvatarCreateGoodSweetsAndLifeSweet(avatar): good sweets (tag 1353) made inside the avatar, its stats'
// count of them (halved when the avatar is not mature), and a life sweet.
void supportPinataAvatarCreateGoodSweetsAndLifeSweet(avatar::avatarInst_s* avatar) {
  int32_t tag = kTagGoodSweet;
  ds::dsList2_s tags;
  ds::dsList2ConstructX(&tags, sizeof(int32_t), 1, 0);
  ds::dsList2InsertAndSetBlock(&tags, &tag);
  // Retail quirk: without stats the count is read from address 0 + 664.
  int32_t count = stats::statsCommonGetGoodSweetCount(StatsOf(avatar));
  if (avatar->_pinata.isMature == 0) {
    count /= 2;
  }
  meCreateItemsInsideAvatar(avatar, 1, 0, &tags, static_cast<uint32_t>(count));
  ds::dsList2Destruct(&tags);
}
DETIP_NATIVE(sub_825702E8, supportPinataAvatarCreateGoodSweetsAndLifeSweet);

// supportPinataAvatarSetupAvailability(avatar, available): an avatar in a scene made available (looked at, hit tests
// set up, flag 4 set on its model's 40 sections) or unavailable (the reverse).
void supportPinataAvatarSetupAvailability(avatar::avatarInst_s* avatar, uint32_t available) {
  if (avatar->scene == nullptr) {
    return;
  }
  if (available != 0) {
    avatar::avatarLookAtSceneInsert(avatar);
    avatar->_hit.hitMask = 0;
    avatar::avatarHit_meInitialiseHits(avatar);
  } else {
    avatar->_hit.hitMask = 0;
    avatar::avatarLookAtRemoveAll(avatar);
  }
  model::modelInst_s* model = avatar->_model.draw.get();
  if (model == nullptr) {
    return;
  }
  constexpr uint32_t kSectionAvailable = 4;
  constexpr int32_t kSections = 40;
  uint32_t* sections = gl::glModelGetSectionFlags(model);
  for (int32_t i = 0; i < kSections; ++i) {
    sections[i] = available != 0 ? (sections[i] | kSectionAvailable) : (sections[i] & ~kSectionAvailable);
  }
}
DETIP_NATIVE(sub_825703A0, supportPinataAvatarSetupAvailability);

// supportPinataAvatarSendAvatarDroppedToNearestAnimal(avatar): the closest pinata animal within 48 units told the
// avatar was dropped (message 588).
void supportPinataAvatarSendAvatarDroppedToNearestAnimal(avatar::avatarInst_s* avatar) {
  app::appScene_s* scene = avatar->scene.get();
  if (scene == nullptr) {
    return;
  }
  uint32_t data = 0;
  avatar::avatarInst_s* animal = scene::meFindClose(scene, avatar, nullptr, 1, &scene::meMatchPinataClass, &data, &kAnimalSearchFlags, 0, kDropRadius, nullptr, 1, nullptr, nullptr, nullptr);
  if (animal == nullptr) {
    return;
  }
  MsgStorage storage;
  MsgAvatar_s* message = NewMsg<MsgAvatar_s>(storage, kMsgAvatarDropped);
  message->avatar = avatar;
  SendMsg(animal, &message->head);
}
DETIP_NATIVE(sub_82570478, supportPinataAvatarSendAvatarDroppedToNearestAnimal);

// meTellNearbyAnimalsAboutSweetExplosion(avatar, count): every pinata of the scene that is an animal (class 0) within
// its stats' search radius of the avatar told sweets burst there (message 483: the position and the count).
void meTellNearbyAnimalsAboutSweetExplosion(avatar::avatarInst_s* avatar, uint32_t count) {
  ml::mlVec pos;
  ml::mlVec other;
  avatar::avatarPosGet(avatar, &pos);
  avatar::avatarInst_s* animal = app::appSceneGetFirstPinata(avatar->scene.get());
  if (animal == nullptr) {
    return;
  }
  const ml::mlVec origin = pos;
  do {
    if (TagClassOf(animal) == kClassAnimal) {
      avatar::avatarPosGet(avatar, &pos);
      avatar::avatarPosGet(animal, &other);
      const float distance = DistanceSq(pos, other);
      const stats::statsCommon_s* stats = StatsOf(animal);
      if (stats != nullptr) {
        const float hearing = stats::statsCommonGetSearchRadius(stats);
        if (!(distance > hearing * hearing)) {
          MsgStorage storage;
          MsgSweetExplosion_s* message = NewMsg<MsgSweetExplosion_s>(storage, kMsgSweetExplosion);
          message->x = origin.x;
          message->y = origin.y;
          message->z = origin.z;
          message->count = count;
          SendMsg(animal, &message->head);
        }
      }
    }
    animal = NextPinata(animal);
  } while (animal != nullptr);
}
DETIP_NATIVE(sub_82570538, meTellNearbyAnimalsAboutSweetExplosion);

// meCreateItemsInsideAvatar(avatar, lifeSweet, seedFromGarden, tags, count): count items of the tags made inside the
// avatar, shared between its outer and inner volumes (types 0 and 1) by their volumes, or all in its bounding sphere
// when it has neither; a life sweet in the inner volume (or at the avatar) when asked. The animals around are told.
void meCreateItemsInsideAvatar(avatar::avatarInst_s* avatar, uint32_t lifeSweet, uint32_t seedFromGarden, const ds::dsList2_s* tags, uint32_t count) {
  ml::mlVec sphere;
  const avatar::avatarVolumeUnit_s* outer = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, 0xFFFFFFFFu, 0, 0, 1);
  const avatar::avatarVolumeUnit_s* inner = avatar::avatarVolumeGetFirstVolumeUnitMatching(avatar, 0xFFFFFFFFu, 0, 1, 1);
  const anim::animPose_s* pose = ModelPose(avatar);
  const ml::mlMtx44* mtx = &avatar->_mtx.basis;
  float total = 0.0f;
  float outerVolume = 0.0f;
  if (outer != nullptr) {
    const float r = SphereTransform(outer, mtx, pose, &sphere);
    outerVolume = SphereVolume(r);
    total = outerVolume;
  }
  if (inner != nullptr) {
    const float r = SphereTransform(inner, mtx, pose, &sphere);
    const float innerVolume = SphereVolume(r);
    total += innerVolume;
    const float radius = SphereTransform(inner, mtx, ModelPose(avatar), &sphere);
    if (lifeSweet != 0) {
      meAddLifeSweetToVolume(avatar, &sphere);
    }
    meAddItemsToVolume(avatar, &sphere, radius, seedFromGarden, tags, ShareOf(innerVolume, total, count), kItemMinSpeed, kItemMaxSpeed);
  }
  if (outer != nullptr) {
    const float radius = SphereTransform(outer, mtx, ModelPose(avatar), &sphere);
    meAddItemsToVolume(avatar, &sphere, radius, seedFromGarden, tags, ShareOf(outerVolume, total, count), kItemMinSpeed, kItemMaxSpeed);
  }
  if (total == 0.0f) {
    float radius = 0.0f;
    avatar::avatarExtentGetBoundingSphereTransformed(avatar, &sphere, &radius);
    meAddItemsToVolume(avatar, &sphere, radius, seedFromGarden, tags, count, kItemMinSpeed, kItemMaxSpeed);
  }
  if (lifeSweet != 0 && inner == nullptr) {
    avatar::avatarPosGet(avatar, &sphere);
    meAddLifeSweetToVolume(avatar, &sphere);
  }
  meTellNearbyAnimalsAboutSweetExplosion(avatar, count);
}
DETIP_NATIVE(sub_82570660, meCreateItemsInsideAvatar);

// meAddItemsToVolume(avatar, sphere, radius, seedFromGarden, tags, count, minSpeed, maxSpeed): count items made at
// random points of the sphere above the ground, each of a tag picked at random from the tags list (or the garden's seed
// generator's seed) that the garden budget has room for, launched upwards at a random speed between the two and turned
// at random. Sweets (class 28) get their launch mode set, eggs and the like (class 35) rest on the floor once landed.
void meAddItemsToVolume(avatar::avatarInst_s* avatar, const ml::mlVec* sphere, float radius, uint32_t seedFromGarden, const ds::dsList2_s* tags, uint32_t count, float minSpeed, float maxSpeed) {
  if (static_cast<int32_t>(count) <= 0) {
    return;
  }
  uint32_t left = count;
  do {
    int32_t tag;
    if (seedFromGarden != 0) {
      garden::gardenMain_s* garden = pinataobj::pinataobjGetGarden(avatar);
      // The current player's points seed the garden's seed generator (stage 1 reads its +8 and +16).
      const player::playerInst_s* player = ui::XuiClass_Scene_Pinata__GetCurrentPlayer();
      const uint32_t seed = player->pointsValid != 0 ? player->points : 0u;
      tag = generator::generatorSeedGeneratorGetSeedTag(reinterpret_cast<const garden::gardenMain_s*>(garden), static_cast<int32_t>(seed), 1);
    } else {
      const float countF = static_cast<float>(static_cast<int32_t>(tags->listSize));
      const float pick = RandomUnit();
      const uint32_t index = static_cast<uint32_t>(ml::ConvertToInt32TowardZero(pick * countF));
      std::memcpy(&tag, tags->base.get() + index * tags->blockSize, sizeof(tag));
    }
    if (garden::gardenBudgetGetIsTagAvailable(tag, supportPinataTagClassify(tag)) != 0) {
      const float speed = minSpeed + (maxSpeed - minSpeed) * RandomUnit();
      ml::mlVec velocity{speed * 0.0f, speed * kLaunchUp, speed * 0.0f};
      ml::mlRot_s tilt;
      const float tiltY = RandomUnit() * ml::kPi - ml::kHalfPi;
      tilt.r = 0.0f;
      tilt.y = tiltY;
      tilt.p = RandomUnit() * ml::kPi - ml::kHalfPi;
      const float spinZ = RandomUnit();
      const float spinY = RandomUnit();
      const float spinX = RandomUnit();
      ml::mlRot_s spin{spinX * kFourPi - ml::kTwoPi, spinY * kFourPi - ml::kTwoPi, spinZ * kFourPi - ml::kTwoPi};
      ml::mlVecRotateByRotMtx(&velocity, &tilt, &velocity);
      ml::mlVec pos;
      meGetRandomPosInSphereAboveGround(sphere, radius, &pos);
      avatar::avatarInst_s* item = spawn::spawn_supportPinataCreateGeneral(avatar->scene.get(), &pos, &spin, 1.0f, tag, 1.0f, avatar);
      const int32_t itemClass = supportPinataTagClassify(tag);
      if (itemClass == kClassSweet) {
        *ClassField<uint32_t>(item, kClassActionState) = 2;
        *ClassField<uint32_t>(item, kClassActionMode) = 4;
        entity::avatar_support::PinataAvatarOf(item)->velocity = velocity;
      } else if (itemClass == kClassEgg) {
        entity::avatar_support::PinataAvatarOf(item)->velocity = velocity;
        *ClassField<ml::mlRot_s>(item, kClassEggSpin) = spin;
        supportPinataAvatarSweetSetInitialActionRestOnFloor(item, ClassField<supportPinataAvatarSweet_s>(item, kClassEggAction), nullptr, 1, 0);
      }
    }
    --left;
  } while (left != 0);
}
DETIP_NATIVE(sub_825708F8, meAddItemsToVolume);

// meUpdateVelocityForGardenBoundaries(avatar, pos, velocity, bounced): an avatar within 5 units of the garden's edge in
// X or Z bounced back in: that velocity turned inwards and kept at 5 or more (an outward bounce at the far edge to -5
// when it is slower), the bounced flag set to 1. Returns 1 when it bounced now or the flag was already 1.
uint32_t meUpdateVelocityForGardenBoundaries(avatar::avatarInst_s* avatar, const ml::mlVec* pos, ml::mlVec* velocity, float* bounced) {
  const float x = pos->x;
  const garden::gardenMain_s* garden = scene::scenePinataGetGardenMain(app::appSceneGetPinata(avatar->scene.get()));
  const float size = static_cast<float>(garden::gardenMainGetSize(garden));
  const float high = size - 5.0f;
  const float low = -high;
  if (!(x > low)) {
    const float v = velocity->x;
    const float sign = v >= 0.0f ? 1.0f : -1.0f;
    *bounced = 1.0f;
    const float bounce = sign * v;
    velocity->x = bounce;
    if (!(bounce >= 5.0f)) {
      velocity->x = 5.0f;
    }
  } else if (!(x < high)) {
    const float sign = velocity->x > 0.0f ? -1.0f : 1.0f;
    const float bounce = velocity->x * sign;
    velocity->x = bounce;
    *bounced = 1.0f;
    if (!(std::fabs(bounce) >= 5.0f)) {
      velocity->x = -5.0f;
    }
  }
  const float z = pos->z;
  if (!(z > low)) {
    const float v = velocity->z;
    const float sign = v >= 0.0f ? 1.0f : -1.0f;
    *bounced = 1.0f;
    const float bounce = sign * v;
    velocity->z = bounce;
    if (!(bounce >= 5.0f)) {
      velocity->z = 5.0f;
    }
    return 1;
  }
  if (!(z < high)) {
    const float sign = velocity->z > 0.0f ? -1.0f : 1.0f;
    const float bounce = velocity->z * sign;
    *bounced = 1.0f;
    velocity->z = bounce;
    if (!(std::fabs(bounce) >= 5.0f)) {
      velocity->z = -5.0f;
    }
    return 1;
  }
  return *bounced == 1.0f ? 1u : 0u;
}
DETIP_NATIVE(sub_825713D8, meUpdateVelocityForGardenBoundaries);

// supportPinataAvatarTickFall(avatar, step, gravity, pitch, height, pitchAngle, roll, bounce, drag, hitData, mayBounce,
// keepInGarden, keepOnSurface): one step of a falling avatar. Gravity is added to its velocity and drag slows it across
// the ground (to a stop); with pitch set its pitch follows the fall (supportPinataAvatarAdjustPitch keeps the peak in
// the three floats given). Off the garden's region (or out of its boundaries when keepInGarden asks for them) it
// bounces; below the diggable surface it lands: it bounces off the ground when off the region, else stops falling (and
// stops altogether unless keepOnSurface keeps it sliding). Otherwise the hit test (hitData its data, mayBounce whether
// it may bounce) moves it, and with keepOnSurface set it is kept on top of the diggable surface. The velocity and
// position are stored. Returns 2 once it landed, the hit test's answer otherwise, and 0 for a zero step.
uint32_t supportPinataAvatarTickFall(avatar::avatarInst_s* avatar, float step, float gravity, uint32_t pitch, float* height, float* pitchAngle, float* roll, float bounce, float drag, void* hitData, int32_t mayBounce, int32_t keepInGarden, int32_t keepOnSurface) {
  constexpr uint32_t kLanded = 2;
  constexpr uint32_t kGroundVolumes = 4;
  static const ml::mlVec kGroundNormal = {0.0f, 1.0f, 0.0f};  // 0x820EB784
  if (step == 0.0f) {
    return 0;
  }
  if (modding::avatars::Fall* const own = modding::avatars::FallStepped(avatar); own != nullptr) {  // native only: an item with TiP/Physics
    gravity = own->gravity;
    bounce = own->bounce;
    drag = own->friction;
    pitch = own->rolls ? 1u : 0u;
    height = &own->peak_height;
    pitchAngle = &own->peak_pitch;
    roll = &own->peak_roll;
  }
  ml::mlVec& stored = entity::avatar_support::PinataAvatarOf(avatar)->velocity;
  ml::mlVec velocity = stored;
  velocity.y += step * gravity;
  const float fallSpeed = velocity.y;
  if (drag > 0.0f) {
    const float speed = LengthXZ(velocity) - step * drag;
    const float scale = speed > 0.0f ? ml::mlFastInvSqrt(LengthSqXZ(velocity)) * speed : 0.0f;
    velocity.x *= scale;
    velocity.z *= scale;
  }
  if (pitch != 0) {
    supportPinataAvatarAdjustPitch(avatar, fallSpeed, fallSpeed, height, pitchAngle, roll);
  }
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  float bounceLocal = bounce;
  uint32_t offRegion = 0;
  if (keepInGarden != 0) {
    offRegion = meUpdateVelocityForGardenBoundaries(avatar, &pos, &velocity, &bounceLocal);
    bounce = bounceLocal;
  } else {
    offRegion = supportPinataAvatarGetGardenRegionAtPosition(avatar) != kRegionHole ? 1u : 0u;
  }

  uint32_t result = 0;
  bool integrate = true;
  const bool below = supportPinataHitGetIsAvatarVolBelowDiggableSurface(avatar) != 0;
  float ground = 0.0f;
  if (below) {
    if (offRegion != 0) {
      supportHitBounce(&kGroundNormal, &velocity, bounce);
    } else {
      velocity.y = 0.0f;
      if (keepOnSurface == 0) {
        velocity.z = 0.0f;
        velocity.x = 0.0f;
      }
    }
    result = kLanded;
  } else {
    // The hit test moves the avatar itself: mode 3 when it may bounce, 2 when it is kept on the surface.
    const ml::mlVec saved = velocity;
    const uint32_t mode = mayBounce != 0 ? 3u : (keepOnSurface != 0 ? 2u : 0u);
    ground = saved.y;
    result = static_cast<uint32_t>(supportPinataHitTestForHitsCallback(avatar, &velocity, &ground, static_cast<const ds::dsList2_s*>(hitData), bounce, mode));
    if (mayBounce == 0 && keepOnSurface != 0) {
      const float drop = ground;
      ground = std::min(drop, 0.0f);
    }
    if (static_cast<int32_t>(result) > 0 && static_cast<int32_t>(result) < 3) {
      if (mayBounce == 0 && keepOnSurface != 0 && result == 2) {
        velocity = saved;
      }
      pos = {velocity.x * step + pos.x, pos.y + ground, pos.z + velocity.z * step};
      integrate = false;
    }
  }
  if (integrate) {
    pos += velocity * step;
  }
  if (keepOnSurface != 0) {
    const float above = meGetAvatarVolHeightAboveDiggableSurface(avatar, kGroundVolumes, 0xFFFFFFFFu, &pos);
    if (above < 0.0f) {
      result = kLanded;
      velocity.y = 0.0f;
      pos.y -= above;
    }
  }
  stored = velocity;
  avatar::avatarPosSet(avatar, &pos);
  avatar::avatarMtxBuild(avatar);
  return result;
}
DETIP_NATIVE(sub_8256F958, supportPinataAvatarTickFall);

}  // namespace detip::native::support
