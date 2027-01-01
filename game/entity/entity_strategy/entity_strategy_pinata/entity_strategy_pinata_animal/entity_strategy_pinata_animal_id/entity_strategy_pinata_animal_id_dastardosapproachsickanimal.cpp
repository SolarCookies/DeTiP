// entity_strategy_pinata_animal_id_dastardosapproachsickanimal, native: the DastardosApproachSickAnimal strategy:
// Dastardos walks up to a sick animal (stage 1
// game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_dastardosapproachsickanimal.cpp).
//
// The file also holds two helpers of the retail only CrapSelf strategy that the source map places here (its
// meSetSubState calls them): the dropping made and launched, and the spot an animal goes to for it.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/astar/astar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id01.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id01.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_body_space.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_sweet.h"

namespace detip::native::entity {

using namespace strategy;

namespace {

constexpr int32_t kSubStateApproach = 3;
constexpr uint32_t kInterruptHitBySpade = 0x10000008;
constexpr uint32_t kInterruptHitBySpadeToo = 0x10100000;  // handled too, its answer dropped
constexpr int32_t kPathModeApproach = 1;
constexpr float kNoLookAt = -999.0f;  // 0x82161450

// CrapSelf.
constexpr uint32_t kLocatorBottom = 17;
constexpr uint32_t kLocatorHead = 5;
constexpr int32_t kTagDropping = 1355;
constexpr uint32_t kRegionAvoided = 3;
constexpr uint32_t kGrabCheapOnly = 0x01;  // kSceneAStarGrabCheapOnly
constexpr float kDroppingScale = 1.0f;     // 0x8215C734
constexpr ml::mlRot_s kZeroRot = {0.0f, 0.0f, 0.0f};  // zeroRot, 0x8211A2EC

// The garden's Dastardos workspace, and its controller.
scenecontrol::entitySceneControlPinataDastardosWorkspace_s* Workspace(avatar::avatarInst_s* actor) {
  return garden::gardenMainGetDastardosWorkspace(scene::scenePinataGetGarden(actor->scene));
}

// The first sick animal waiting to be collected (the list's first node), null when there is none. Retail quirk: without
// a controller the original reads guest address 424; here there is none.
avatar::avatarInst_s* FirstSickAnimal(const scenecontrol::entitySceneControlPinataDastardosInst_s* controller) {
  if (controller == nullptr) {
    return nullptr;
  }
  const ds::dsLinkedListNode_s* node = controller->listSickAnimalsWaitingForCollection.nextPtr;
  return node != nullptr ? static_cast<avatar::avatarInst_s*>(reinterpret_cast<const scenecontrol::entitySceneControlPinataDastardosSickAnimal_s*>(node)->actor) : nullptr;
}

// The pose of an actor's drawn model, null without one.
const anim::animPose_s* ModelPose(avatar::avatarInst_s* actor) {
  model::modelInst_s* model = actor->_model.draw;
  return model != nullptr ? gl::glModelGetPose(model) : nullptr;
}

}  // namespace

// entityStrategyPinataAnimalIdDastardosApproachSickAnimalCanDo(strategy): 1 for Dastardos while there are sick animals
// and he has one to approach (the runtime's current sick animal), else 0.
float entityStrategyPinataAnimalIdDastardosApproachSickAnimalCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  if (actor->_pinata.tag == kTagDastardos) {
    scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
    if (FirstSickAnimal(workspace->dastardosControllerInst) != nullptr && workspace->runtime.currentSickAnimal != nullptr) {
      return 1.0f;
    }
  }
  return 0.0f;
}
DETIP_NATIVE(sub_82446AA8, entityStrategyPinataAnimalIdDastardosApproachSickAnimalCanDo);

// entityStrategyPinataAnimalIdDastardosApproachSickAnimalInit(strategy): Dastardos loses ability 3 and gains 4 and 17;
// the runtime notes the approach (path mode 1, the old one kept).
void entityStrategyPinataAnimalIdDastardosApproachSickAnimalInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
  strategy->subState = kSubStateApproach;
  strategy->_dastardosApproachSickAnimal.isWhacked = 0;
  support::supportPinataMsg_Send_AbilityModify(actor, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, 4, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, 17, 1);
  const int32_t old = workspace->runtime.pathMode;
  workspace->runtime.pathMode = kPathModeApproach;
  workspace->runtime.pathModePrev = old;
}
DETIP_NATIVE(sub_82446B08, entityStrategyPinataAnimalIdDastardosApproachSickAnimalInit);

// entityStrategyPinataAnimalIdDastardosApproachSickAnimalTick(strategy): a spade hit is handled once. In 3 he follows
// his path to the sick animal while it is still the first one; when it changed he is disappointed, his mind drops its
// destinations, the controller its path destination, and the controller picks what he does next (as it does when
// there is no target).
void entityStrategyPinataAnimalIdDastardosApproachSickAnimalTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindInst_s* mind = ActorMind(actor);
  scenecontrol::entitySceneControlPinataDastardosWorkspace_s* workspace = Workspace(actor);
  const int32_t hit = entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptHitBySpade);
  entityStrategyPinataAnimalInterruptHandleSingle(strategy, kInterruptHitBySpadeToo);
  if (hit != 0) {
    if (strategy->_dastardosApproachSickAnimal.isWhacked == 0) {
      strategy->_dastardosApproachSickAnimal.isWhacked = 1;
      scenecontrol::entitySceneControlPinataDastardosHitBySpade(&strategy->_strategy);
    }
  } else {
    strategy->_dastardosApproachSickAnimal.isWhacked = 0;
  }
  if (strategy->subState != kSubStateApproach) {
    return;
  }
  avatar::avatarInst_s* target = workspace->runtime.currentSickAnimal;
  if (target != nullptr) {
    scenecontrol::entitySceneControlPinataDastardosInst_s* controller = workspace->dastardosControllerInst;
    if (target == FirstSickAnimal(controller)) {
      support::supportPinataHelperDastardosPathTick(workspace, strategy);
      return;
    }
    AddTransitionThenStand(mind, kTransitionDisappoint);
    // Retail quirk: without a controller the original writes through guest addresses 160 and 240; here nothing is.
    if (controller != nullptr) {
      avatar::avatarInst_s* dastardos = controller->dastardosActor;
      ActorMind(dastardos)->destinationPositionIndex = 0;
      controller->pathDestination = ml::mlVec{kNoLookAt, kNoLookAt, kNoLookAt};
    }
    workspace->runtime.currentSickAnimal = nullptr;
  }
  scenecontrol::entitySceneControlPinataDastardosDoSomething(workspace);
}
DETIP_NATIVE(sub_82446BA0, entityStrategyPinataAnimalIdDastardosApproachSickAnimalTick);

// meCreateDropping(actor) (CrapSelf, name proposed): a dropping (tag 1355) made at the actor's bottom locator (its
// position without one) and launched from there toward its head locator.
void meCreateDropping(avatar::avatarInst_s* actor) {
  const db::dbLocatorUnit_s* bottom = avatar::avatarModelLocatorGetFirst(actor, kLocatorBottom);
  const db::dbLocatorUnit_s* head = avatar::avatarModelLocatorGetFirst(actor, kLocatorHead);
  ml::mlVec bottomPos;
  if (bottom == nullptr) {
    avatar::avatarPosGet(actor, &bottomPos);
  } else {
    db::dbLocatorGetPosition(bottom, &actor->_mtx.basis, ModelPose(actor), &bottomPos);
  }
  avatar::avatarInst_s* dropping = spawn::spawn_supportPinataCreateGeneral(actor->scene, &bottomPos, &kZeroRot, kDroppingScale, kTagDropping, kDroppingScale, 0u);
  // Retail quirk: the head locator is used without a test for null, and the dropping launched without one either; here
  // a missing head aims at the origin and a missing dropping is not launched.
  ml::mlVec headPos{};
  if (head != nullptr) {
    db::dbLocatorGetPosition(head, &actor->_mtx.basis, ModelPose(actor), &headPos);
  }
  if (dropping != nullptr) {
    // The original loads 3.0 into f1 here; the callee loads its own and reads neither f1 nor r5.
    support::supportPinataAvatarSweetSetThrownAt(dropping, entityAvatarPinataSweetGetSweetData(dropping), 0, &headPos, &bottomPos);
  }
}
DETIP_NATIVE(sub_82446788, meCreateDropping);

// meFindCrapSpot(actor, out, radiusMin, radiusMax) (CrapSelf, name proposed): the node closest to the actor between the
// radii whose free space holds the body's front, outside the garden's region of type 3, in out. 1 when there was one,
// else 0. The original inlines sceneAStarListGrabUnoccupiedNodes (the cheap nodes only, its path object's surfaces).
int32_t meFindCrapSpot(avatar::avatarInst_s* actor, ml::mlVec* out, float radiusMin, float radiusMax) {
  app::appScene_s* scene = actor->scene;
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  actor::actorBodyInst_s* body = ActorBody(actor);
  const float freeSpace = pinataactor::StandSpace(body);
  // The region avoided: the first of type 3 among the regions of the garden's scene.
  app::appScene_s* gardenScene = garden::gardenMainGetScene(JuiceOf(actor)->garden);
  const scene::sceneRegion_s* avoided = scene::sceneRegionWorkspaceFindFirstOfKind(scene::appSceneGetRegionWorkspace(gardenScene), kRegionAvoided);
  astar::aStarInst_s* aStar = scene::scenePathObjectGetAStarInstance(actor->_pathObject.pathObject);
  Ptr<astar::aStarNodeList_s> list = nullptr;
  astar::aStarNodeList_s* nodes = scene::sceneAStarListGrabUnoccupiedNodes(app::appSceneGetAStarWorkspace(scene), &list, &pos, &pos, radiusMin, radiusMax, avoided, nullptr, kGrabCheapOnly, 0, freeSpace, &aStar->surfaces);
  if (nodes == nullptr || nodes->nodeList.listSize == 0) {
    return 0;
  }
  const astar::aStarData_s* nodeData = aStar->data;
  astar::aStarNodeList_s* sorted = nullptr;
  support::supportAStarNodeListAllocSortedRelativeToDistanceFromPoint(&sorted, nodes, &pos, 0.0f);
  const uint32_t index = static_cast<uint32_t>(*reinterpret_cast<const uint16_t*>(static_cast<uint8_t*>(sorted->nodeList.base))) >> 1;
  const auto* node = reinterpret_cast<const ml::mlVec*>(static_cast<uint8_t*>(nodeData->nodes) + static_cast<int32_t>(index) * static_cast<int32_t>(nodeData->nodeStride));
  *out = *node;
  ds::dsList2Destruct(&nodes->nodeList);
  gl::glMemFree(nodes);
  ds::dsList2Destruct(&sorted->nodeList);
  gl::glMemFree(sorted);
  return 1;
}
DETIP_NATIVE(sub_82446890, meFindCrapSpot);

}  // namespace detip::native::entity
