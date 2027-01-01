// entity_avatar_pinata_biftree_bifpartmanager, native: the tree's bif parts (the collaboration of its part specs, built
// and let go with the tree), and the plant's functions the linker placed beside them: the anim played once, and the
// weeds' targets, the venus flytrap's eat and its attack direction.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_types.h"
#include "game/db/db.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_create.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree_pending.h"
#include "game/fx/fx.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "lib/anim/anim.h"
#include "math/math_trig.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace bifplant;

namespace {

constexpr char kAnimName[] = "aid_anim_pinata_avatar_biftree";  // 0x8212C884

// The weed's three attack directions: each runs from a locator of its model to another, whose id is also the attack
// anim the weed keeps when it picks that direction.
constexpr uint32_t kAttackDirections = 3;
constexpr uint16_t kAttackFromLocators[kAttackDirections] = {19, 20, 21};
constexpr uint16_t kAttackAnims[kAttackDirections] = {238, 239, 240};

// The widest angle from a direction to the target that attacks along it: pi / 3 either side (acos never gives the
// negative bound; the original tests it all the same).
constexpr float kAttackAngleMin = -1.0471976f;  // 0x8216172C
constexpr float kAttackAngleMax = 1.0471976f;   // 0x82161488

// The busy states (actor accessory bytes) a weed's target may not be in.
constexpr uint32_t kBusyStates[] = {8, 14, 2, 98, 123, 23};

// The pinata body flag byte that says the pinata is in the garden (+1139, flags[99]).
constexpr uint32_t kBodyFlagInGarden = 99;

// The venus flytrap's eat: the message the target is told (an avatar eaten), the tag whose eaten message also goes to
// the garden's Seedos controller and the callout (the sting's texture is the plant stats' stingTexture).
constexpr uint32_t kMsgEaten = 527;
constexpr int32_t kTagRelay = 387;
constexpr int32_t kCalloutEat = 10;

// Message 527: the plant's position and the plant.
struct EatenMsg {
  obj::objMsg_s head;
  ml::mlVec pos;                    // +0x04
  Ptr<avatar::avatarInst_s> eater;  // +0x10
};

// The first locator unit of the table whose id is `id`, else null.
const db::dbLocatorUnit_s* FindLocator(const db::dbLocator_s* table, uint16_t id) {
  const uint32_t count = db::dbLocatorGetNumUnits(table);
  for (uint32_t i = 0; i < count; ++i) {
    const db::dbLocatorUnit_s* unit = db::dbLocatorGetUnit(table, i);
    if (db::dbLocatorUnitGetId(unit) == id) {
      return unit;
    }
  }
  return nullptr;
}

// The direction from one point to another, normalised.
ml::mlVec DirectionBetween(const ml::mlVec& from, const ml::mlVec& to) {
  ml::mlVec direction = to - from;
  ml::mlVecMeNormalize(&direction);
  return direction;
}

}  // namespace

// entityAvatarPinataBifTree_meSetAnimPlayOnce(avatar) (name proposed): the mixer's first controller set to play once
// (the mixer marked changed), and the word at +4408 cleared. Its only callers are the plant's weeds, whose +4408 is the
// venus flytrap's attack target, so natively it is that field.
void entityAvatarPinataBifTree_meSetAnimPlayOnce(avatar::avatarInst_s* avatar) {
  anim::animMixer_s* mixer = avatar->_anim.mixer;
  if (mixer != nullptr) {
    anim::animCtrl_s* ctrl = mixer->streamUnits[0].anCtrl;
    if (ctrl != nullptr) {
      anim::animSetPlayMode(&ctrl->state.header, 1u);
    }
    mixer->dirty = 1;
  }
  BifPlantOf(avatar)->attackTarget = nullptr;
}
DETIP_NATIVE(sub_82312C70, entityAvatarPinataBifTree_meSetAnimPlayOnce);

// entityAvatarPinataBifTreeBifPartManagerCreateBifComponents(inst, owner): the tree's part collaboration built from its
// stats' bif spec, with its factory (whose stream is owner) and its cleared growth stage groups; without an owner the
// tree takes the factory's count of parts in existence.
void entityAvatarPinataBifTreeBifPartManagerCreateBifComponents(avatar::avatarInst_s* inst, serialise::serialiseStream_s* owner) {
  plant::CreateBifComponents(inst, BifTreeOf(inst), owner, BifTreeStats(inst)->specAid, kAnimName);
}
DETIP_NATIVE(sub_82313200, entityAvatarPinataBifTreeBifPartManagerCreateBifComponents);

// entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents(inst): the growth stage groups, the collaboration's part
// and the factory freed.
void entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents(avatar::avatarInst_s* inst) {
  entityAvatarPinataBifTreeInst_s* tree = BifTreeOf(inst);
  if (tree->partGrowthStages.get() != nullptr) {
    gl::glMemFree(tree->partGrowthStages);
    tree->partGrowthStages = nullptr;
  }
  if (tree->collaboration.get() != nullptr) {
    bif::bifFactoryDestroyPart(tree->factory, tree->collaboration);
    tree->collaboration = nullptr;
  }
  if (tree->factory.get() != nullptr) {
    gl::glMemFree(tree->factory);
    tree->factory = nullptr;
  }
}
DETIP_NATIVE(sub_82313388, entityAvatarPinataBifTreeBifPartManagerDestroyBifComponents);

// entityAvatarPinataBifPlantWeed_meCanTarget(specialAbility, candidate) (name proposed: the weeds pick their targets
// with it): an avatar whose juice stats' diet has a bit of the weed's special ability (any avatar for 1), free to
// interact, in none of the busy states 8, 14, 2, 98, 123 and 23, and in the garden (its pinata body's flag).
int32_t entityAvatarPinataBifPlantWeed_meCanTarget(int32_t specialAbility, avatar::avatarInst_s* candidate) {
  if (specialAbility != 1) {
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(candidate);
    const stats::statsCommon_s* stats = nullptr;
    if (juice != nullptr && juice->statsUnit.get() != nullptr) {
      stats = juice->statsUnit->common;
    }
    // Retail quirk: without juice stats the original reads the diet at guest address 2052; the accessor answers for
    // a null record.
    if ((stats::statsActorAnimalGetDiet(stats) & static_cast<uint32_t>(specialAbility)) == 0) {
      return 0;
    }
  }
  if (support::supportPinataMsg_Send_IsAvailableForInteraction(candidate) == 0) {
    return 0;
  }
  for (const uint32_t state : kBusyStates) {
    if (entityAvatarPinataBifPlantWeed_meGetActorByte(candidate, state) != 0) {
      return 0;
    }
  }
  const actor::actorInst_s* actor = avatar_support::AvatarPartOf<actor::actorInst_s>(candidate);
  const auto* body = reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(actor->body.get());
  // Retail quirk: without a body the original reads the flag at guest address 1139; natively such an avatar is no
  // target.
  if (body == nullptr) {
    return 0;
  }
  return body->flags[kBodyFlagInGarden] != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82312E78, entityAvatarPinataBifPlantWeed_meCanTarget);

// entityAvatarPinataBifPlantWeed_meEat(weed, stats, target) (name proposed: the venus flytrap's eat, here and from the
// net): the host tells the target it is eaten (message 527: the plant's position and the plant; a target of tag 387
// passes it on to the garden's Seedos controller); a sting effect from the stats' aid when there is one; the plant
// takes the sting anim and runs callout 10.
void entityAvatarPinataBifPlantWeed_meEat(avatar::avatarInst_s* weed, const StatsPlant* stats, avatar::avatarInst_s* target) {
  ml::mlVec pos;
  avatar::avatarPosGet(weed, &pos);
  if (!IsClient()) {
    EatenMsg msg{};
    obj::objMsgInit(&msg.head, kMsgEaten);
    msg.eater = weed;
    msg.pos = pos;
    SendMsg(target, &msg.head);
    if (target->_pinata.tag == kTagRelay) {
      scene::sceneControlObjInst_s* relay = garden::gardenMainGetSeedosController(app::appSceneGetGarden(target->scene));
      SendMsg(reinterpret_cast<obj::objInst_s*>(relay), &msg.head);
    }
  }
  uint8_t aid[avatar::kAidSize];
  std::memcpy(aid, stats->stingTexture, sizeof(aid));
  uint64_t sting = 0;
  std::memcpy(&sting, aid, sizeof(sting));
  if (sting != 0) {
    void* memory = Allocate(sizeof(fx::effectPinataSting));
    if (memory != nullptr) {
      fx::effectPinataSting__effectPinataSting(static_cast<fx::effectPinataSting*>(memory), weed->scene, weed, target, aid);
    }
  }
  // The anim names' entry at 0x82BD931C, the reaction anims' sting.
  BifPlantOf(weed)->animID = static_cast<int32_t>(kAnimSting);
  PlayAnim(weed, ReactAnimName(kAnimSting));
  avatar::avatarCalloutExec(&weed->_callout, kCalloutEat, nullptr, nullptr, weed, weed);
}
DETIP_NATIVE(sub_82312CE8, entityAvatarPinataBifPlantWeed_meEat);

// entityAvatarPinataBifPlantWeed_meChooseAttackDirection(weed): the weed's attack anim picked by where its target
// stands: each of its three directions (from one locator of its model to another) is compared with the direction to
// the target, and the first within pi / 3 of it wins; otherwise the first anim stays.
void entityAvatarPinataBifPlantWeed_meChooseAttackDirection(avatar::avatarInst_s* weed) {
  entityAvatarPinataBifPlantInst_s* plant = BifPlantOf(weed);
  model::modelInst_s* model = weed->_model.draw;
  // Retail quirk: the locator table is read through the model before the model is checked for null.
  const db::dbLocator_s* locators = db::dbModelGetLocators(gl::glModelGetDbModel(model));
  const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
  const ml::mlMtx44* basis = &weed->_mtx.basis;
  ml::mlVec directions[kAttackDirections];
  for (uint32_t i = 0; i < kAttackDirections; ++i) {
    ml::mlVec start;
    ml::mlVec end;
    db::dbLocatorGetPosition(FindLocator(locators, kAttackFromLocators[i]), basis, pose, &start);
    db::dbLocatorGetPosition(FindLocator(locators, kAttackAnims[i]), basis, pose, &end);
    directions[i] = DirectionBetween(start, end);
  }
  ml::mlVec weedPos;
  ml::mlVec targetPos;
  avatar::avatarPosGet(weed, &weedPos);
  avatar::avatarPosGet(plant->attackTarget, &targetPos);
  const ml::mlVec toTarget = DirectionBetween(weedPos, targetPos);
  plant->attackAnim = kAttackAnims[0];
  for (uint32_t i = 0; i < kAttackDirections; ++i) {
    const ml::mlVec& dir = directions[i];
    const float dot = Dot(dir, toTarget);
    const float angle = math::mlTrigACos(dot);
    // blt then ble: a NaN angle takes this direction.
    if (!(angle < kAttackAngleMin) && !(angle > kAttackAngleMax)) {
      plant->attackAnim = kAttackAnims[i];
      return;
    }
  }
}
DETIP_NATIVE(sub_82312F80, entityAvatarPinataBifPlantWeed_meChooseAttackDirection);

}  // namespace detip::native::entity
