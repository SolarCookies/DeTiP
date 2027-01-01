// support_pinata_avatar_eat, native: an avatar being eaten: its bits (or the whole avatar) drawn to the eater's mouth,
// the eat modes it goes through, its messages, and the serialisers of its eat data.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/avatar/avatar.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_vec_b3.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kExplodeSpeed = 10.0f;                                    // 0x8210A9F4
constexpr float kExplodeSpread = 5.0f;                                    // 0x820E6E90
constexpr float kBitsTime = 3.0f;                                         // 0x8212B3DC
constexpr float kRemoveTime = 15.0f;                                      // 0x82109684
constexpr float kApproachRate = std::bit_cast<float>(0x3DCCCCCDu);        // 0.1, 0x8215C720
constexpr float kApproachLeast = std::bit_cast<float>(0x3F333333u);       // 0.7, 0x8204E438
constexpr float kShrink = std::bit_cast<float>(0x3F666666u);              // 0.9, 0x82048198
constexpr float kEatenBitScale = std::bit_cast<float>(0x3A83126Fu);       // 0.001, 0x8204A4A0

// How far one tick draws food to the mouth: the share of the way it moves, the least it moves, the turn added to each of
// its angles and the factor on its scale.
struct EatStep_s {
  float share;
  float least;
  float turn;
  float shrink;
};

// The step of a tick of `seconds`. Frame rate fix: the original takes a whole step each frame, whatever its length, so
// above 30 fps food flew into the mouth too fast to be seen.
EatStep_s StepOver(float seconds) {
  if (!frame_rate::Enabled()) {
    return {kApproachRate, kApproachLeast, kApproachRate, kShrink};
  }
  const float frames = frame_rate::ConsoleFrames(seconds);
  return {frame_rate::ShareOver(kApproachRate, seconds), kApproachLeast * frames, kApproachRate * frames, frame_rate::KeepOver(kShrink, seconds)};
}

// The explosion the eat makes: its kind.
constexpr uint32_t kExplodeKind = 21;

// The messages the eat handler answers.
constexpr uint32_t kMsgExplosionGone = 160;
constexpr uint32_t kMsgEaten = 263;
constexpr uint32_t kMsgGetFood = 269;
constexpr uint32_t kMsgIsDone = 285;
constexpr uint32_t kMsgStopBeingFood = 286;
constexpr uint32_t kMsgIsBeingEaten = 343;
constexpr uint32_t kMsgClear = 487;

// The mouth locators: id 33 for tag 62, else 5.
constexpr int32_t kTagBigMouth = 62;
constexpr uint32_t kLocatorBigMouth = 33;
constexpr uint32_t kLocatorMouth = 5;

// The node types of the eat data's structures in a save.
constexpr uint32_t kNodeIndividualBit = static_cast<uint32_t>(-19464);
constexpr uint32_t kNodeFoodBits = static_cast<uint32_t>(-19465);

// What 269 is answered with: the food source the avatar is.
struct MsgFood_s {
  obj::objMsg_s head;
  Ptr<scene::scenePinataFoodSource_s> food;
};

// The explode state of an explosion avatar: the explode parts effect class, built on the avatar alone, keeps a
// supportAvatarExplode_s as its own part (guest +0x960; its mode at +0x974 is nonzero once the bits are out).
const supportAvatarExplode_s* ExplodeOf(const avatar::avatarInst_s* explosion) {
  return reinterpret_cast<const supportAvatarExplode_s*>(reinterpret_cast<const uint8_t*>(explosion) + entity::avatar_support::AvatarPartOffset<supportAvatarExplode_s>());
}

// The eat timer stepped down by an avatar's tick, held at 0 (fsel on its negation, so a NaN stays). True when the timer
// was running and has just run out. A timer whose bits are 0 is not stepped.
bool StepTimer(float* timer, const avatar::avatarInst_s* stepOwner) {
  if (!HasBits(*timer)) {
    return false;
  }
  return CountDown(timer, stepOwner->_timer.secs);
}

// The mouth locator of an avatar (id 33 for tag 62, else 5), null when its model has none.
const db::dbLocatorUnit_s* MouthLocator(const avatar::avatarInst_s* avatar) {
  const uint32_t id = avatar->_pinata.tag == kTagBigMouth ? kLocatorBigMouth : kLocatorMouth;
  return FindLocator(avatar->_model.model.get(), id);
}

// A locator's position on an avatar: the avatar's matrix built and copied, and the locator placed by it and the pose of
// its model (none without a model).
void LocatorPosition(avatar::avatarInst_s* avatar, const db::dbLocatorUnit_s* locator, ml::mlVec* pos) {
  avatar::avatarMtxBuild(avatar);
  const ml::mlMtx44 mtx = avatar->_mtx.basis;
  db::dbLocatorGetPosition(locator, &mtx, ModelPose(avatar), pos);
}

// The bits cleared: their positions zeroed and none eaten.
void ClearBits(supportPinataAvatarEatData_s* eat) {
  supportPinataAvatarEatFoodBits_s& bits = eat->foodBits;
  for (int32_t i = 0; i < bits.numBits; ++i) {
    supportPinataAvatarEatFoodBit_s& bit = bits.bits[i];
    bit.pos = {};
    bits.bits[i].finishedMoving = 0;
  }
}

// The food source of the avatar disabled: its enabled flag cleared and the scene's partition told.
void DisableFoodSource(scene::scenePinataFoodSource_s* food) {
  app::appScene_s* scene = food->manager->scene.get();
  food->flags &= ~scene::kFoodSourceEnabled;
  scene::_scenePartitionCubeRemoveOccupancy(app::appSceneGetPartition(scene), &food->partition, &food->partition.occupiedMin, &food->partition.occupiedMax);
}

// The joint matrices of the model's pose the bits update against, null for a pose without them.
ml::mlMtx44* PoseMatrices(model::modelInst_s* model) {
  anim::animPose_s* pose = gl::glModelGetPose(model);
  return pose->noMtxBuffer == 0 ? reinterpret_cast<ml::mlMtx44*>(pose + 1) : nullptr;
}

}  // namespace

// supportPinataAvatarEatRelease(eat): the explosion avatar removed from the scene (unless it is already going) and the
// bits freed.
void supportPinataAvatarEatRelease(supportPinataAvatarEatData_s* eat) {
  avatar::avatarInst_s* explosion = eat->explodeAvatar.get();
  if (explosion != nullptr) {
    if (explosion->deleteListNode.prevPtr == nullptr) {
      scene::meRecursiveRemove(explosion->tickTreeNode.childPtr.get(), explosion);
      scene::meRemoveInst(explosion);
    }
    eat->explodeAvatar = nullptr;
  }
  if (eat->foodBits.bits != nullptr) {
    gl::glMemFree(eat->foodBits.bits.get());
    eat->foodBits.bits = nullptr;
  }
}
DETIP_NATIVE(sub_825610E0, supportPinataAvatarEatRelease);

// supportPinataAvatarEatTick(avatar, eat, food): the eat mode stepped: an explosion whose bits are out starts the
// eating, eating ends when the bits or the avatar reach the mouth, and once done the avatar is removed when its timer
// runs out. Natively it is done at once without the explosion or the eater its mode needs, which a save made with a mod
// that is missing now has lost: nothing comes to finish it.
void supportPinataAvatarEatTick(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food) {
  const int32_t mode = eat->mode;
  const bool lostExplosion = mode == kEatModeExplode && eat->explodeAvatar == nullptr;
  const bool lostEater = mode == kEatModeEating && food->claimedBy == nullptr;
  if (lostExplosion || lostEater) {
    supportPinataAvatarEat_meSetMode(avatar, eat, food, kEatModeDone);
  } else if (mode == kEatModeExplode) {
    if (ExplodeOf(eat->explodeAvatar.get())->mode != 0) {
      supportPinataAvatarEat_meSetMode(avatar, eat, food, kEatModeEating);
    }
  } else if (mode == kEatModeEating) {
    avatar::avatarInst_s* explosion = eat->explodeAvatar.get();
    uint32_t eating;
    if (explosion != nullptr) {
      eating = meBitsBeingEaten(avatar, explosion, food->claimedBy.get(), &eat->foodBits, &eat->timer);
    } else {
      eating = meAvatarBeingEaten(avatar, food->claimedBy.get(), &eat->foodBits, &eat->timer);
    }
    if (eating == 0) {
      supportPinataAvatarEat_meSetMode(avatar, eat, food, kEatModeDone);
    }
  } else if (mode == kEatModeDone) {
    if (!HasBits(eat->timer)) {
      return;
    }
    if (StepTimer(&eat->timer, avatar)) {
      scene::sceneAvatarRemoveInstX(avatar);
    }
  }
}
DETIP_NATIVE(sub_82561148, supportPinataAvatarEatTick);

// supportPinataAvatarEatMessageHandler(avatar, eat, food, msg): the eat messages: the food asked for (269), eaten (263,
// the callback told and the avatar removed), the explosion gone (160), whether it is done (285) or being eaten (343),
// cleared (487), and no longer food (286, not on a client: the food source disabled and the avatar removed).
void supportPinataAvatarEatMessageHandler(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgGetFood:
      reinterpret_cast<MsgFood_s*>(msg)->food = food;
      return;
    case kMsgEaten: {
      supportPinataAvatarEatenFunc callback = eat->variable.get();
      if (callback != nullptr) {
        callback(avatar, food->claimedBy.get());
      }
      scene::sceneAvatarRemoveInstX(avatar);
      return;
    }
    case kMsgExplosionGone:
      if (reinterpret_cast<const MsgAvatar_s*>(msg)->avatar == eat->explodeAvatar) {
        eat->explodeAvatar = nullptr;
        supportPinataAvatarEat_meSetMode(avatar, eat, food, kEatModeDone);
      }
      return;
    case kMsgIsDone:
      if (eat->mode == kEatModeDone) {
        reinterpret_cast<MsgWord_s*>(msg)->value = 1;
      }
      return;
    case kMsgStopBeingFood:
      if (!IsClient()) {
        DisableFoodSource(food);
        supportPinataAvatarEat_meSetMode(avatar, eat, food, kEatModeRemove);
      }
      return;
    case kMsgIsBeingEaten:
      if (eat->mode == kEatModeEating || eat->mode == kEatModeExplode) {
        reinterpret_cast<MsgWord_s*>(msg)->value = 1;
      }
      return;
    case kMsgClear:
      reinterpret_cast<MsgWord_s*>(msg)->value = 0;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82561230, supportPinataAvatarEatMessageHandler);

// meFindMouthLocator(eater, bits) (name proposed): the eater's mouth locator kept in the food bits, null for none.
void meFindMouthLocator(avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits) {
  bits->mouthLocator = MouthLocator(eater);
}
DETIP_NATIVE(sub_82561388, meFindMouthLocator);

// supportPinataAvatarEatGetMouthWp(avatar, pos): the world position of the avatar's mouth locator, or of the avatar
// itself when it has none.
void supportPinataAvatarEatGetMouthWp(avatar::avatarInst_s* avatar, ml::mlVec* pos) {
  const db::dbLocatorUnit_s* locator = MouthLocator(avatar);
  if (locator == nullptr) {
    avatar::avatarPosGet(avatar, pos);
    return;
  }
  LocatorPosition(avatar, locator, pos);
}
DETIP_NATIVE(sub_825613E8, supportPinataAvatarEatGetMouthWp);

// supportPinataAvatarEat_meSetMode(avatar, eat, food, mode): the eat mode changed and each mode's entry run, until a
// mode settles: the avatar explodes into bits (or, when it cannot, is eaten whole), the bits (one per scene graph bit of
// the explosion, or a single one) are cleared and given 3 seconds, a finished avatar gets 15 before it goes, and a
// removed one goes at once.
void supportPinataAvatarEat_meSetMode(avatar::avatarInst_s* avatar, supportPinataAvatarEatData_s* eat, scene::scenePinataFoodSource_s* food, int32_t mode) {
  if (eat->mode == mode) {
    return;
  }
  for (;;) {
    eat->mode = mode;
    switch (mode) {
      case kEatModeExplode: {
        ml::mlVec pos;
        avatar::avatarPosGet(avatar, &pos);
        avatar::avatarInst_s* explosion = supportAvatarFxExplodeFrom(avatar, kExplodeSpeed, kExplodeSpread, 0, 0, &pos, kExplodeKind);
        eat->explodeAvatar = explosion;
        if (explosion != nullptr) {
          avatar->_deflect.surfaceMask = 0;
          ++avatar->_draw.hide;
          return;
        }
        mode = kEatModeEating;
        break;
      }
      case kEatModeEating: {
        if (food == nullptr || food->claimedBy == nullptr) {  // no food natively: a crate a photo brought may ask for it
          mode = kEatModeDone;
          break;
        }
        avatar::avatarInst_s* explosion = eat->explodeAvatar.get();
        meFindMouthLocator(food->claimedBy.get(), &eat->foodBits);
        int32_t count = 1;
        if (explosion != nullptr) {
          count = gl::glModelGetScenegraphInst(explosion->_model.draw.get())->bitParamsSize;
        }
        eat->foodBits.numBits = count;
        eat->foodBits.bits = static_cast<supportPinataAvatarEatFoodBit_s*>(gl::glMemAllocCleared(static_cast<uint32_t>(count) * static_cast<uint32_t>(sizeof(supportPinataAvatarEatFoodBit_s))));
        ClearBits(eat);
        eat->timer = kBitsTime;
        return;
      }
      case kEatModeRemove:
        scene::sceneAvatarRemoveInstX(avatar);
        return;
      case kEatModeWait:
        return;
      case kEatModeDone:
        eat->timer = kRemoveTime;
        return;
      default:
        return;
    }
    if (eat->mode == mode) {
      return;
    }
  }
}
DETIP_NATIVE(sub_825614D0, supportPinataAvatarEat_meSetMode);

// meBitsBeingEaten(avatar, explosion, eater, bits, timer): the explosion's bits drawn into the eater's mouth while the
// timer (stepped by the explosion's tick) runs: each bit not yet eaten approaches the mouth and shrinks, and a bit that
// reaches it is marked eaten and scaled to nothing. Nonzero while any bit is still on its way.
uint32_t meBitsBeingEaten(avatar::avatarInst_s* avatar, avatar::avatarInst_s* explosion, avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits, float* timer) {
  if (StepTimer(timer, explosion)) {
    return 0;
  }
  if (!(*timer > 0.0f)) {
    return 0;
  }
  ml::mlVec mouth{};
  meGetMouthPos(bits, eater, &mouth);
  model::modelInst_s* model = explosion->_model.draw.get();
  ml::mlMtx44* lodPose = PoseMatrices(model);
  scenegraph::scenegraphInst_s* scenegraph = gl::glModelGetScenegraphInst(model);
  const EatStep_s step = StepOver(avatar->_timer.secs);
  uint32_t moving = 0;
  for (int32_t i = 0; i < bits->numBits; ++i) {
    supportPinataAvatarEatFoodBit_s& bit = bits->bits[i];
    if (bit.finishedMoving != 0) {
      continue;
    }
    scenegraph::scenegraphInstGetBitPositionWorldSpace(scenegraph, i, &avatar->_mtx.basis, &bit.pos);
    ml::mlVecMeApproach(&bits->bits[i].pos, &mouth, step.share, step.least);
    supportPinataAvatarEatFoodBit_s& current = bits->bits[i];
    if (!ml::mlVecIsNearlyEqual(&current.pos, &mouth, kApproachRate)) {
      const scenegraph::scenegraphInstBitParams_s& params = scenegraph->bitParams[i];
      const float scale = params.scale * step.shrink;
      scenegraph::scenegraphInstSetBitPositionWorldSpace(scenegraph, i, &avatar->_mtx.invBasis, &current.pos);
      scenegraph->bitParams[i].scale = scale;
      scenegraph::scenegraphInstBitParams_s& moved = scenegraph->bitParams[i];
      moved.pyr = {params.pyr.p + step.turn, params.pyr.y + step.turn, params.pyr.r + step.turn};
      scenegraph::scenegraphInstUpdateBit(scenegraph, i, lodPose);
      moving = 1;
    } else {
      current.finishedMoving = 1;
      scenegraph->bitParams[i].scale = kEatenBitScale;
      scenegraph::scenegraphInstUpdateBit(scenegraph, i, lodPose);
    }
  }
  return moving;
}
DETIP_NATIVE(sub_82561740, meBitsBeingEaten);

// meAvatarBeingEaten(avatar, eater, bits, timer): the whole avatar drawn into the eater's mouth while the timer (stepped
// by the eater's tick) runs: its position (the single food bit) approaches the mouth, its scale shrinks and it turns a
// little each tick. When it reaches the mouth the bit is marked eaten. Nonzero while it is still on its way.
uint32_t meAvatarBeingEaten(avatar::avatarInst_s* avatar, avatar::avatarInst_s* eater, supportPinataAvatarEatFoodBits_s* bits, float* timer) {
  constexpr uint32_t kDirtyScale = 0x100;
  if (StepTimer(timer, eater)) {
    return 0;
  }
  if (!(*timer > 0.0f)) {
    return 0;
  }
  if (bits->bits[0].finishedMoving != 0) {
    return 0;
  }
  ml::mlVec work{};
  meGetMouthPos(bits, eater, &work);
  const EatStep_s step = StepOver(avatar->_timer.secs);
  avatar::avatarPosGet(avatar, &bits->bits[0].pos);
  ml::mlVecMeApproach(&bits->bits[0].pos, &work, step.share, step.least);
  supportPinataAvatarEatFoodBit_s& bit = bits->bits[0];
  if (ml::mlVecIsNearlyEqual(&bit.pos, &work, kApproachRate)) {
    bit.finishedMoving = 1;
    return 0;
  }
  const float scale = avatar->scale.z * step.shrink;
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  rot = {rot.p + step.turn, rot.y + step.turn, rot.r + step.turn};
  avatar::avatarPosSet(avatar, &bits->bits[0].pos);
  // avatarScaleSet, inlined: a new uniform scale invalidates the matrix and marks the scale dirty.
  if (!(avatar->scale.x == scale) || !(avatar->scale.y == scale) || !(avatar->scale.z == scale)) {
    const uint32_t dirty = avatar->objectInstance._netsync.actualDirtyFlags;
    avatar->scale.x = scale;
    avatar->scale.y = scale;
    avatar->_mtx.isValid = 0;
    avatar->scale.z = scale;
    avatar->objectInstance._netsync.actualDirtyFlags = dirty | kDirtyScale;
  }
  avatar::avatarRotSetPYR(avatar, &rot);
  return 1;
}
DETIP_NATIVE(sub_82561948, meAvatarBeingEaten);

// meGetMouthPos(bits, eater, pos) (name proposed): the world position of the eater's mouth locator kept in the food
// bits, or of the eater itself when it has none. The eater's matrix is built either way.
void meGetMouthPos(const supportPinataAvatarEatFoodBits_s* bits, avatar::avatarInst_s* eater, ml::mlVec* pos) {
  avatar::avatarMtxBuild(eater);
  const ml::mlMtx44 mtx = eater->_mtx.basis;
  const db::dbLocatorUnit_s* locator = bits->mouthLocator.get();
  if (locator == nullptr) {
    avatar::avatarPosGet(eater, pos);
    return;
  }
  db::dbLocatorGetPosition(locator, &mtx, ModelPose(eater), pos);
}
DETIP_NATIVE(sub_82561AF8, meGetMouthPos);

// supportPinataAvatarEatIndividualBit_Serialise(stream, bit): a food bit's position and its eaten flag.
int32_t supportPinataAvatarEatIndividualBit_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatFoodBit_s* bit) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarEatFoodBit_s));
  serialise::RWStructure(stream, &bit->pos, "pos", ml::kTypeIdVec, 1, &ml::mlVec_Serialise);
  serialise::RWBool(stream, &bit->finishedMoving, "finishedMoving");
  return 1;
}
DETIP_NATIVE(sub_82561BA0, supportPinataAvatarEatIndividualBit_Serialise);

// supportPinataAvatarEatFoodBits_Serialise(stream, bits): the bit count, the mouth locator pointer and each bit (the
// array allocated on a read), serialised as a loop.
int32_t supportPinataAvatarEatFoodBits_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatFoodBits_s* bits) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarEatFoodBits_s));
  serialise::RWInt(stream, &bits->numBits, "numBits");
  serialise::RWPointer(stream, &bits->mouthLocator, "mouthLocator");
  if (stream->streamType == serialise::kStreamRead && bits->numBits > 0) {
    bits->bits = static_cast<supportPinataAvatarEatFoodBit_s*>(gl::glMemAlloc(static_cast<uint32_t>(bits->numBits) * static_cast<uint32_t>(sizeof(supportPinataAvatarEatFoodBit_s))));
  }
  if (bits->bits == nullptr) {
    return 1;
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t i = 0; i < bits->numBits; ++i) {
    serialise::RWStructure(stream, &bits->bits[i], "bits", kNodeIndividualBit, 1, &supportPinataAvatarEatIndividualBit_Serialise);
  }
  serialise::serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_82561CB8, supportPinataAvatarEatFoodBits_Serialise);

// supportPinataAvatarEatData_Serialise(stream, eat): the eat data: the explosion pointer, the food bits, the mode (its
// result not kept), the timer, the health and the eaten callback (a function a save points to, installed by its
// module).
int32_t supportPinataAvatarEatData_Serialise(serialise::serialiseStream_s* stream, supportPinataAvatarEatData_s* eat) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(supportPinataAvatarEatData_s));
  serialise::RWPointer(stream, &eat->explodeAvatar, "explodeAvatar");
  serialise::RWStructure(stream, &eat->foodBits, "foodBits", kNodeFoodBits, 1, &supportPinataAvatarEatFoodBits_Serialise);
  serialise::RWIntLeaveSuccess(stream, &eat->mode, "mode");
  serialise::RWFloat(stream, &eat->timer, "timer");
  serialise::RWFloat(stream, &eat->health, "health");
  serialise::RWFunction(stream, &eat->variable, "variable");
  return 1;
}
DETIP_NATIVE(sub_82561E50, supportPinataAvatarEatData_Serialise);

}  // namespace detip::native::support
