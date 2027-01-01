// entity_scenecontrol_test_pinata_actorpadcontrol, native: the test pad control scene controller: an animal given the
// pad control mind and steered with the garden cursor's stick, its camera locked on flyers, its paths and targets
// picked for it.

#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_misc_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_test/entity_scenecontrol_test_pinata/entity_scenecontrol_test_pinata_actorpadcontrol.h"
#include "game/ds/ds_list2.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kStateNotPinata = 46;   // a body state of an animal that turned into a non pinata
constexpr int32_t kDefIdActor = 5;
constexpr uint32_t kStateBird = 107;
constexpr uint32_t kStateBat = 120;
constexpr uint32_t kStrategyPadControl = 1141;
constexpr uint32_t kAnyClass = 46;
constexpr float kReach = 20.0f;                                    // 0x8215C718
constexpr float kSideReach = -20.0f;                               // 0x82161780
constexpr float kDeadZone = std::bit_cast<float>(0x38D1B717u);     // 0x82161404, 0.0001
constexpr float kDegrees = std::bit_cast<float>(0x42652EE1u);      // 0x8216170C, 57.2958
constexpr float kNoRange = -1.0f;                                  // 0x820F5ABC

// The interrupts an animal under pad control handles (0x820E6D40, two words).
constexpr uint32_t kInterruptMask[2] = {0x1FFFFFFFu, 0x2FFFFFFFu};

// The search flags of the target searches (0x820DA08C and 0x820DA098).
constexpr scene::scenePinataSearchFlags_s kMaskFirst = {0, 0, 0};
constexpr scene::scenePinataSearchFlags_s kMaskSecond = {0x800, scene::kSearchLocationGarden, 0};

// The word the flight target search is given in r7 (0x820F5AA4, a zero word).

// The pad control's debug settings (the guest's block at 0x83A58F24).
entitySceneControlTestPinataActorPadControlSettings_s gSettings{};

// The animal's body as the entity pinata body it is.
entity::entityBodyPinataInst_s* PinataBody(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

// entityBodyPinataPathMovementClear(body, 1, 1, 1, 1, 1), inlined: no next, previous or avoided nodes, no avoided avatar
// and none in front.
void ClearPathMovement(entity::entityBodyPinataPathMovement_s& movement) {
  movement.nextNodeIdx = -1;
  movement.prevNodeIdx[0] = -1;
  movement.prevNodeIdx[1] = -1;
  for (int32_t& node : movement.avoidNodeIdx) {
    node = -1;
  }
  movement.avoidAvatar = nullptr;
  movement.avatarInFront = nullptr;
}

// The animal's strategy as the entity strategy it is.
entity::entityStrategyPinataAnimalInst_s* AnimalStrategy(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(avatar)->strategy.get());
}

// The shown cursor of the garden an avatar's scene belongs to, or null.
cursor::cursorInst_s* GardenCursor(const avatar::avatarInst_s* avatar) {
  app::appScene_s* const scene = avatar->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetUiGameCursor(app::appSceneGetPinata(scene), 0);
}

// meGetSize(sizeInfo): an instance and its parameters (184 and 216 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlTestPinataActorPadControlInst_s, entitySceneControlTestPinataActorPadControlParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_82415828, meGetSize);

// meInstConstruct(inst, params): the test pad control's settings reset and its animal taken from the params when they
// name one. Always 1.
int32_t meInstConstruct(entitySceneControlTestPinataActorPadControlInst_s* inst, const entitySceneControlTestPinataActorPadControlParams_s* params, [[maybe_unused]] int32_t isSerialising) {
  gSettings.speed = 2.0f;  // 0x820E6F80
  gSettings.unknown_00 = 119;
  gSettings.unknown_14 = 1;
  avatar::avatarInst_s* const animal = params->animal;
  if (animal != nullptr) {
    inst->wanted = animal;
  }
  gSettings.speed = 2.0f;
  gSettings.unknown_1C = 0;
  gSettings.unknown_00 = 90;
  gSettings.unknown_20 = 0.0f;
  return 1;
}
DETIP_NATIVE(sub_824158C8, meInstConstruct);

// meInstDestruct(inst): the controlled animal stops; one not being removed already is removed with its children. A
// remaining animal would be kept as released (it never is: the first step forgets it).
void meInstDestruct(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  avatar::avatarInst_s* const animal = inst->avatar;
  if (animal != nullptr) {
    actor::actorMindGoalListClear(actor::ActorOf(animal)->mind);
    RemoveAvatar(inst->avatar);
    inst->avatar = nullptr;
  }
  avatar::avatarInst_s* const remaining = inst->avatar;
  if (remaining != nullptr) {
    inst->released = remaining;
    inst->avatar = nullptr;
  }
}
DETIP_NATIVE(sub_82415928, meInstDestruct);

// meInstMessage(inst, msg): the controlled animal is forgotten when it leaves (message 160); then the scene
// controller's handling.
void meInstMessage(entitySceneControlTestPinataActorPadControlInst_s* inst, obj::objMsg_s* msg) {
  if (msg->id == kMsgAvatarRemoved && inst->avatar.get() == AsMsg<entitySceneControlMsgAvatar_s>(msg)->avatar.get()) {
    inst->avatar = nullptr;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_82415998, meInstMessage);

// meFreeAnimal(avatar): the animal gets the plain animal mind back, loses its controller and picks something to do.
void meFreeAnimal(avatar::avatarInst_s* avatar) {
  constexpr char kNameAnimalMind[] = "aid_objparams_pinata_actormind_animal";  // 0x82133024, 38 bytes with its end
  char name[128];
  std::memcpy(name, kNameAnimalMind, sizeof(kNameAnimalMind));
  std::memset(name + sizeof(kNameAnimalMind), 0, 90);
  actor::actorInstSetMindName(avatar, name, 0);
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(avatar), nullptr);
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(avatar);
  entity::entityStrategyPinataSelectorDoSomething(strategy, entity::entityStrategyPinataAnimalGetSelector(strategy));
}
DETIP_NATIVE(sub_82415B10, meFreeAnimal);

// meTakeControl(inst, avatar): control moves to another animal: the one held is released on the next tick, the new
// one gets the pad control strategy (1141) with this controller and the pad control mind.
void meTakeControl(entitySceneControlTestPinataActorPadControlInst_s* inst, avatar::avatarInst_s* avatar) {
  constexpr char kMindAid[] = "aid_objparams_pinata_actormind_padcontrol";  // 0x821330D0, 42 bytes with its end
  avatar::avatarInst_s* const held = inst->avatar;
  if (avatar == held) {
    return;
  }
  if (held != nullptr) {
    inst->released = held;
  }
  if (avatar != nullptr) {
    char aid[128];
    std::memcpy(aid, kMindAid, sizeof(kMindAid));
    std::memset(aid + sizeof(kMindAid), 0, 86);
    actor::actorStrategyInst_s* const strategy = actor::ActorOf(avatar)->strategy;
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyPadControl);
    entity::entityStrategyPinataAnimalControllerSet(reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(strategy), reinterpret_cast<avatar::avatarInst_s*>(inst));
    actor::actorInstSetMindName(avatar, aid, 0);
  }
  inst->avatar = avatar;
}
DETIP_NATIVE(sub_82415C88, meTakeControl);

// meCheckForPathing(inst): while the animal is on a path with a path step, the path node a step ahead in the stick's
// direction (20 forward and -20 to the side per full deflection) becomes its target node; with the stick at rest none
// (-1).
void meCheckForPathing(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  avatar::avatarInst_s* const avatar = inst->avatar;
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  ds::dsList2_s* const steps = &PinataBody(body)->pathList;
  uint8_t* const top = steps->top;
  auto* const step = top != steps->base.get() ? reinterpret_cast<entity::entityBodyPinataPath_s*>(top - steps->blockSize) : nullptr;
  if (reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(body)->flags[pinataactor::kFlagUseOldFloor] == 0 || step == nullptr) {
    return;
  }
  ml::mlVec direction;
  ml::mlRot_s rot;
  ml::mlVec pos;
  ml::mlMtx44 matrix;
  avatar::avatarRotGetDirectionVector(avatar, &direction);
  avatar::avatarRotGetPYR(avatar, &rot);
  ml::mlMtxRotationPYR(&matrix, &rot);
  avatar::avatarPosGet(avatar, &pos);
  cursor::cursorInst_s* const cursor = GardenCursor(avatar);
  // Retail quirk: with no cursor the original reads guest address 212 for the pad; natively there is no pathing then.
  if (cursor == nullptr) {
    return;
  }
  const float* const sticks = pad::padInfoGetCurrentFrameSticks(cursor::cursorInstGetPad(cursor));
  const float stickX = sticks[0];
  const float stickY = sticks[1];
  const float forward = stickY * kReach;
  const float side = stickX * kSideReach;
  const float deflection = stickX * stickX + stickY * stickY;
  const ml::mlVec target = pos + direction * forward + Row(matrix, 0) * side;
  int32_t* const targetNode = &PinataBody(body)->_pathMovement.nextNodeIdx;
  if (deflection <= kDeadZone) {
    *targetNode = -1;
    return;
  }
  const int32_t node = step->currentNodeIdx;
  *targetNode = support::supportPinataActorPathFindNodeFromPos(step->pathAvatar, node, node, &target, 1, 1);
}
DETIP_NATIVE(sub_82415D18, meCheckForPathing);

// meCheckForCameraLock(inst): the garden cursor's camera locks onto the animal while it is a bird or bat (body states
// 107 and 120: the lock on, the lock count up) and unlocks otherwise; a bird turns the camera to face along it.
void meCheckForCameraLock(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  avatar::avatarInst_s* const avatar = inst->avatar;
  const uint32_t state = actor::ActorOf(avatar)->body->_state.id;
  cursor::cursorInst_s* const cursor = GardenCursor(avatar);
  if (cursor == nullptr) {
    return;
  }
  const bool flies = state == kStateBird || state == kStateBat;
  int32_t* const locked = cursor::cursorInstGetCameraLocked(cursor);
  int32_t* const locks = cursor::cursorInstGetCameraLockCount(cursor);
  if (flies && *locked == 0) {
    ++*locks;
    *locked = 1;
  } else if (!flies && *locked != 0) {
    --*locks;
    *locked = 0;
  }
  if (state != kStateBird) {
    return;
  }
  ml::mlRot_s rot;
  avatar::avatarRotGetPYR(avatar, &rot);
  cursor::cursorInst_s* const owner = cursor::cursorInstHasPartner(cursor) != 0 ? cursor::cursorInstGetPartnerCursor(cursor) : cursor;
  const float yaw = (rot.y + ml::kPi) * kDegrees;
  entity::entityMindPincamGoalAvatarCamSetWantedYaw(cursor::cursorInstGetCameraAvatar(owner), yaw);
}
DETIP_NATIVE(sub_82415E98, meCheckForCameraLock);

// meCheckForPaths(inst): an animal not on a path that is this box's finds the nearest flight target ahead of it and
// starts the path there: the path list's last step (or a new one) set to the target's node and graph, the path state
// reset unless it already led there.
void meCheckForPaths(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  avatar::avatarInst_s* const avatar = inst->avatar;
  actor::actorBodyInst_s* const body = actor::ActorOf(avatar)->body;
  if (reinterpret_cast<const pinataactor::pinataactorBodyInst_s*>(body)->flags[pinataactor::kFlagUseOldFloor] != 0) {
    return;
  }
  uint32_t found = 0;
  scene::scenePinataTargetHandle_s result = nullptr;
  // IDA (0x82415FD4): filter 2 (r5), region 0 (r8), found (r9), minDot -1 and maxHeight 0 (f1, f2); r7 is left over.
  ds::dsHandleUnit_s* const nearest = *support::supportPinataFlightTargetFindNearestForward(&result, avatar, 2, kNoRange, 0.0f, 0, &found);
  if (nearest == nullptr) {
    return;
  }
  const auto* const target = static_cast<const scene::scenePinataTargetUnion_s*>(nearest->object.get());
  avatar::avatarInst_s* const path = target->target.owner;
  const int32_t node = target->nodeIndex;
  avatar::avatarInst_s* const owner = body->actor;
  const obj::gameIdComplete_s& id = owner->objectInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
    return;
  }
  entity::entityBodyPinataInst_s* const pinataBody = PinataBody(body);
  pinataBody->_pathMovement.pathScale = 1.0f;
  ds::dsList2_s* const list = &pinataBody->pathList;
  uint8_t* const top = list->top;
  entity::entityBodyPinataPath_s* last = nullptr;
  entity::entityBodyPinataPath_s* step;
  if (top != list->base.get()) {
    last = reinterpret_cast<entity::entityBodyPinataPath_s*>(top - list->blockSize);
    if (last != nullptr && last->isOccupied == 0) {
      step = last;
    } else {
      step = static_cast<entity::entityBodyPinataPath_s*>(ds::dsList2Insert(list));
    }
  } else {
    step = static_cast<entity::entityBodyPinataPath_s*>(ds::dsList2Insert(list));
  }
  step->pathAvatar = path;
  step->currentNodeIdx = node;
  step->isOccupied = 0;
  step->perchIdx = -1;
  if (last != nullptr && last->pathAvatar.get() == path) {
    pinataBody->_pathMovement.nextNodeIdx = -1;
    return;
  }
  ClearPathMovement(pinataBody->_pathMovement);
}
DETIP_NATIVE(sub_82415F90, meCheckForPaths);

// One meFindClose search of meCheckForAvatarTargets: the avatar nearest the animal (no radius) whose pinata class
// meMatchPinataClass accepts (`pinataClass`, 46 any), with the class mask `mask`.
avatar::avatarInst_s* FindTarget(app::appScene_s* scene, avatar::avatarInst_s* avatar, uint32_t pinataClass, uint32_t flag, const scene::scenePinataSearchFlags_s* mask) {
  const uint32_t match = pinataClass;
  return scene::meFindClose(scene, avatar, nullptr, flag, scene::meMatchPinataClass, &match, mask, 0, 0.0f, nullptr, 1, nullptr, nullptr, nullptr);
}

// meCheckForAvatarTargets(inst): an animal that is not busy (body flags 56, 52 and 5) looks for a target: the nearest
// avatar of the first class mask (searched twice, as retail does), then the nearest of any class (46) with the second
// mask. The one found becomes the body's target.
void meCheckForAvatarTargets(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  constexpr uint32_t kFlagBusy = 56;
  constexpr uint32_t kFlagFive = 5;
  avatar::avatarInst_s* const avatar = inst->avatar;
  auto* const body = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
  if (body->flags[kFlagBusy] != 0 || body->flags[pinataactor::kFlagUseOldFloor] != 0 || body->flags[kFlagFive] != 0) {
    return;
  }
  app::appScene_s* const scene = avatar->scene;
  avatar::avatarInst_s* target = FindTarget(scene, avatar, 0, 1, &kMaskFirst);
  if (target == nullptr) {
    target = FindTarget(scene, avatar, 0, 1, &kMaskFirst);
  }
  if (target == nullptr) {
    target = FindTarget(scene, avatar, kAnyClass, 0, &kMaskSecond);
  }
  if (target != nullptr) {
    body->targetAvatar = target;
  }
}
DETIP_NATIVE(sub_824160C8, meCheckForAvatarTargets);

// meInstTick(inst): the pad control's tick: control of a wanted animal taken; the animal's interrupts handled, an
// animal that turned into a non pinata (body state 46, targeting an actor) let go; the camera lock, the pathing, the
// paths and the targets of the stick checked; the animal's speed from the debug settings and its deflection (the debug
// switch turns it off). A released animal is freed and a spawned avatar removed.
void meInstTick(entitySceneControlTestPinataActorPadControlInst_s* inst) {
  avatar::avatarInst_s* const wanted = inst->wanted;
  if (wanted != nullptr && wanted->scene != nullptr) {
    meTakeControl(inst, wanted);
    inst->wanted = nullptr;
  }
  if (inst->avatar != nullptr) {
    entity::entityStrategyPinataAnimalInterruptHandleMask(AnimalStrategy(inst->avatar), reinterpret_cast<const entity::interruptMask_s*>(kInterruptMask));
    avatar::avatarInst_s* const avatar = inst->avatar;
    auto* const body = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(actor::ActorOf(avatar)->body.get());
    if (body->actorBody._state.id == kStateNotPinata && obj::objInstIsDerivedFrom(reinterpret_cast<const obj::objInst_s*>(body->targetAvatar.get()), kDefIdActor) != 0) {
      if (avatar != nullptr) {
        inst->released = avatar;
        inst->avatar = nullptr;
      }
      inst->released = nullptr;
      meFreeAnimal(avatar);
    }
    meCheckForCameraLock(inst);
    meCheckForPathing(inst);
  }
  if (inst->avatar != nullptr) {
    actor::actorBodyInst_s* const body = actor::ActorOf(inst->avatar)->body;
    meCheckForPaths(inst);
    meCheckForAvatarTargets(inst);
    PinataBody(body)->urgency = gSettings.speed;
    if (gSettings.noDeflection != 0) {
      actor::actorBodyHitSetDeflectMode(body, 0);
    } else {
      actor::actorBodyHitSetDeflectMode(body, 1);
      entity::entityBodyPinataDeflectSetPriorityFromLogicalSize(reinterpret_cast<entity::entityBodyPinataInst_s*>(body));
    }
  }
  avatar::avatarInst_s* const released = inst->released;
  if (released != nullptr) {
    meFreeAnimal(released);
    inst->released = nullptr;
  }
  avatar::avatarInst_s* const spawned = inst->spawned;
  if (spawned != nullptr) {
    RemoveAvatar(spawned);
    inst->spawned = nullptr;
  }
}
DETIP_NATIVE(sub_824159C0, meInstTick);

}  // namespace

// meGetController(): the pad control controller of the current scene (class 183), inserted from its asset when there
// is none (as loaded from the serialise manager's stage 2 on).
scene::sceneControlObjInst_s* entitySceneControlTestPinataActorPadControl_meGetController() {
  scene::sceneControl_s* const found = scene::sceneControlFindControllerFromObjDefId(app::appSceneGetControllers(app::appSceneWorkspaceGetCurrentScene()), kDefIdTestPinataActorPadControl);
  if (found != nullptr) {
    return found;
  }
  uint8_t aid[obj::kAidSize];
  asset::statsCommonGetStatsAidFromTag("aid_objparams_pinata_scenecontrol_test_actorpadcontrol", aid);
  const int32_t net = serialise::serialiseManagerGetStage() >= 2 ? 1 : 0;
  scene::sceneControlObjInst_s* const controller = scene::sceneControlInsertController(aid, app::appSceneWorkspaceGetCurrentScene(), nullptr, net);
  app::appScene_s* const scene = app::appSceneWorkspaceGetCurrentScene();
  scene::sceneControlInsertControllers(app::appSceneGetControllers(app::appSceneWorkspaceGetCurrentScene()), scene);
  return controller;
}
DETIP_NATIVE(sub_82415B88, entitySceneControlTestPinataActorPadControl_meGetController);

// entitySceneControlTestPinataActorPadControlClassFuncGet(): the class table, filled on the first call: the scene
// controller's functions, then the class's own.
obj::objFunc_s* entitySceneControlTestPinataActorPadControlClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_82415840, entitySceneControlTestPinataActorPadControlClassFuncGet);

entitySceneControlTestPinataActorPadControlSettings_s* entitySceneControlTestPinataActorPadControlGetSettings() {
  return &gSettings;
}

void entitySceneControlTestPinataActorPadControlInstall() {
  obj::objDefSetClassFuncGet(kDefIdTestPinataActorPadControl, entitySceneControlTestPinataActorPadControlClassFuncGet);
}

}  // namespace detip::native::entity::scenecontrol
