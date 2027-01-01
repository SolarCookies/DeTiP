// entity_scenecontrol_pinata_dedos, native: the pinata Dedos scene controller. Dedos is spawned once his bundles are in,
// keeps to his home in the rain and walks the garden when it is dry, takes an interest in what the player's cursor
// targets and comments on the garden's space.

#include <cstdint>

#include "core/native.h"
#include "game/budget/budget.h"
#include "game/cursor/cursor_types.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/ds/ds_list2.h"
#include "game/scene/scene_region_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

constexpr int32_t kTagDedos = 383;  // Dedos: his tag, character and journal entry

// His lines of the character table.
constexpr uint32_t kLineNoSpace = 152;
constexpr uint32_t kLineRoomAgain = 163;
constexpr uint32_t kLineGardenFull = 164;

// The strategy and selector entries he is sent to.
constexpr uint32_t kStrategyGoHome = 1141;
constexpr int32_t kSelectorLeaveHome = 1120;
constexpr int32_t kSelectorGoHome = 1096;

constexpr InterruptMask kInterruptsOwn = {0x1FFFFFFFu, 0x2FFFFFFFu};  // 0x820E6D40: the interrupts he takes while he is the controller's
constexpr float kQuietSeconds = 30.0f;     // 0x820E74F4
constexpr float kInterestWeight = 16.0f;   // 0x8200843C
constexpr float kRoomAgain = 0.925f;       // 0x821617E8, the occupancy below which there is room again
constexpr float kDryEnoughToLeave = 0.05f;  // 0x820CC434
constexpr float kRainSendsHome = 0.1f;      // 0x8215C720

// The garden's Dedos controller.
entitySceneControlPinataDedosInst_s* GardenDedos(garden::gardenMain_s* garden) {
  return *garden::gardenMainGetDedosController(garden);
}

// meGetSize(sizeInfo): an instance is 1432 bytes on the guest, its parameters 976.
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataDedosInst_s, entitySceneControlPinataDedosParams_s>(sizeInfo);
}
DETIP_NATIVE(sub_823C4FF0, meGetSize);

// meInstConstruct(inst, params, isSerialising): the Dedos bundles start loading on the host. A new instance has no
// avatars, copies its six names from the params and starts waiting, as if his room line was said. Always 1.
int32_t meInstConstruct(entitySceneControlPinataDedosInst_s* inst, const entitySceneControlPinataDedosParams_s* params, int32_t isSerialising) {
  char name[kHelperNameBytes];
  uint8_t aid[obj::kAidSize];
  stats::statsCommonGetStatsAidFromTag(kTagDedos, name);
  asset::statsCommonGetStatsAidFromTag(name, aid);
  if (!IsClient()) {
    asset::assetDbPackageManagerInitLoadUnit(&inst->bundles.unit);
    asset::assetDbPackageManagerLoadBundlesX(aid, &inst->bundles.unit, 0, 0);
  }
  if (isSerialising != 0) {
    return 1;
  }
  inst->dedosActor = nullptr;
  inst->dedosHouse = nullptr;
  entitySceneControlPinataDedosSpeech_s& speech = inst->speech;
  const entitySceneControlPinataDedosSpeech_s& from = params->speech;
  CopyName(speech.speechAidConfiscateCan.text, from.speechAidConfiscateCan.text);
  CopyName(speech.speechAidConfiscateSpade.text, from.speechAidConfiscateSpade.text);
  CopyName(speech.speechAidDownGradeSpade.text, from.speechAidDownGradeSpade.text);
  CopyName(speech.speechAidWarnAboutConfiscateCan.text, from.speechAidWarnAboutConfiscateCan.text);
  CopyName(speech.speechAidWarnAboutConfiscateSpade.text, from.speechAidWarnAboutConfiscateSpade.text);
  CopyName(speech.speechAidWarnAboutDownGradeSpade.text, from.speechAidWarnAboutDownGradeSpade.text);
  inst->state = kDedosWaiting;
  inst->gardenIsSpaceFreedUp = 1;
  return 1;
}
DETIP_NATIVE(sub_823C51E0, meInstConstruct);

// meInstDestruct(inst): the bundles freed.
void meInstDestruct(entitySceneControlPinataDedosInst_s* inst) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
}
DETIP_NATIVE(sub_823C52E8, meInstDestruct);

// meInstMessage(inst, msg): 163 makes this the garden's Dedos controller and starts loading him, 167 forgets it, 182
// keeps him quiet for 30 seconds, 253 hands him his avatar (abilities set, journal entry unlocked, A to talk) and puts
// him in the garden, and 160 forgets a removed avatar. Then the scene controller's handling.
void meInstMessage(entitySceneControlPinataDedosInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgSceneBegin:
      *garden::gardenMainGetDedosController(ControllerGarden(&inst->base)) = inst;
      inst->state = kDedosLoading;
      break;
    case kHelperMsgStackPromotion:
      inst->gardenFullTimer = kQuietSeconds;
      break;
    case kHelperMsgSceneEnd:
      *garden::gardenMainGetDedosController(ControllerGarden(&inst->base)) = nullptr;
      break;
    case kHelperMsgArrived: {
      avatar::avatarInst_s* const avatar = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      inst->dedosActor = avatar;
      entitySceneControlPinataDedosSetAbilities(avatar);
      support::supportPinataMsg_Send_JournalEntryUnlock(kTagDedos);
      support::supportPinataHelperSetAButtonToTalk(inst->dedosActor);
      inst->state = kDedosInGarden;
      break;
    }
    case kHelperMsgAvatarRemoved: {
      const avatar::avatarInst_s* const removed = AsMsg<entityScenePinataHelperMsgAvatar_s>(msg)->avatar;
      if (inst->dedosActor.get() == removed) {
        inst->dedosActor = nullptr;
      } else if (inst->dedosHouse.get() == removed) {
        inst->dedosHouse = nullptr;
      }
      break;
    }
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823C52F0, meInstMessage);

// The loading mode, on the host: once the bundles are in, Dedos is spawned at the origin (when he has no avatar yet),
// made a resident and the controller's own, and kept from the random gossip outside the tutorial; then the bundles
// are let go and the controller is in its spawned mode.
void TickLoading(entitySceneControlPinataDedosInst_s* inst) {
  if (IsClient()) {
    return;
  }
  if (asset::assetDbPackageManagerIsUnitLoaded(&inst->bundles.unit) == 0) {
    return;
  }
  if (inst->dedosActor.get() == nullptr) {
    const ml::mlVec pos{0.0f, 0.0f, 0.0f};
    if (!IsClient()) {
      avatar::avatarInst_s* const avatar = spawn::spawn_supportPinataCreateGeneralEx(inst->base.scene, &pos, &kZeroRot, kTagDedos, 0u, 0, 1.0f, 1.0f);
      inst->dedosActor = avatar;
      SetJuiceController(avatar, &inst->base);
      support::supportPinataMsg_Send_SetResident(inst->dedosActor, 1, 1);
      if (player::playerInstGetTutorialFlag() == 0) {
        SpeechbankOf(inst->dedosActor)->randomGossipEnabled = 1;
      }
    }
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&inst->bundles.unit);
  inst->state = kDedosSpawned;
}

// meAtHomeTick(inst): Dedos leaves home for the garden once it is dry enough (rain at most 0.05): his strategy's
// approach garden mode is set to 3, he is made a resident where he may be, his strategy loses its controller, and
// when he takes the leave home selector the controller is in its garden mode. Not while his body keeps him in.
void meAtHomeTick(entitySceneControlPinataDedosInst_s* inst) {
  app::appScene_s* const scene = inst->base.scene;
  avatar::avatarInst_s* const avatar = inst->dedosActor;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  if (TestEnterExitScene() && avatar == nullptr) {
    return;
  }
  // Retail quirk: outside the test scene the avatar is read without a null test.
  if (BodyFlag(BodyOf(avatar), kBodyKeepIn) != 0) {
    return;
  }
  const weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  if (weather == nullptr) {
    return;
  }
  if (WeatherRain(weather) > kDryEnoughToLeave) {
    return;
  }
  entitySceneControlPinataDedosInst_s* const dedos = GardenDedos(garden);
  if (dedos == nullptr) {
    return;
  }
  avatar::avatarInst_s* const dedosAvatar = dedos->dedosActor;
  entity::entityStrategyPinataAnimalSetApproachGardenMode(AnimalStrategy(dedosAvatar), 3);
  MakeResident(dedosAvatar);
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(dedosAvatar), nullptr);
  if (SelectorTryToDo(AnimalStrategy(dedosAvatar), kSelectorLeaveHome) != 0) {
    GardenDedos(garden)->state = kDedosInGarden;
  }
}
DETIP_NATIVE(sub_823C5898, meAtHomeTick);

// meInGardenTick(inst): on the box that owns the controller Dedos stays in the garden and, unless his body is busy,
// keeps his path object 16 away from the path object of what the player's marker carries while a tool is out (an avoid
// unit of his path object, the list at +124). When it rains (above 0.1) and he is neither
// talking to the player nor already going home or leaving it, he is made a resident where he may be and takes the go
// home selector.
void meInGardenTick(entitySceneControlPinataDedosInst_s* inst) {
  app::appScene_s* const scene = inst->base.scene;
  avatar::avatarInst_s* const avatar = inst->dedosActor;
  scene::sceneMainPinataWorkspace_s* const pinata = app::appSceneGetPinata(scene);
  garden::gardenMain_s* const garden = scene::scenePinataGetGardenMain(pinata);
  if (avatar == nullptr) {
    return;
  }
  const obj::gameIdComplete_s& id = inst->base.objInstance._id.complete;
  if (static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) != -1) {
    return;
  }
  // The original also tests the cursor block's address (the pinata workspace +2280) against 0, which it never is.
  cursor::cursorInst_s* const cursor = scene::scenePinataGetUiGameCursor(pinata, 0);
  if (cursor == nullptr) {
    return;
  }
  scene::scenePathObject_s* target = nullptr;
  const void* const tool = cursor::cursorInstGetTool(cursor);
  if (tool != nullptr) {
    const int32_t toolType = cursor::cursorToolGetType(tool);
    if (toolType != 0 && toolType != 7) {
      target = cursor->marker->pathObject;
    }
  }
  scene::scenePathObject_s* const interests = avatar->_pathObject.pathObject;
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  support::supportPinataHelperRestrictMovementToGarden(avatar);
  if (interests != nullptr && target != nullptr && BodyFlag(body, kBodyBusyA) == 0 && BodyFlag(body, kBodyBusyB) == 0) {
    auto* const entry = static_cast<scene::scenePathObjectAvoidUnit_s*>(ds::dsList2Insert(scene::scenePathObjectGetInterests(interests)));
    entry->pathObject = target;
    entry->hotSpotNodeList = nullptr;
    entry->distance = kInterestWeight;
  }
  const weather::weatherObject_s* const weather = app::appSceneGetWeather(scene);
  if (weather == nullptr) {
    return;
  }
  if (!(WeatherRain(weather) > kRainSendsHome)) {
    return;
  }
  entitySceneControlPinataDedosInst_s* const dedos = GardenDedos(garden);
  if (dedos == nullptr) {
    return;
  }
  avatar::avatarInst_s* const dedosAvatar = dedos->dedosActor;
  if (support::supportPinataActorTalkToPlayerIsTalking(dedosAvatar) != 0 || support::supportPinataActorTalkToPlayerIsWaitingToTalk(dedosAvatar) != 0) {
    return;
  }
  const int32_t state = StrategyId(AnimalStrategy(dedosAvatar));
  if (state == kSelectorGoHome || state == kSelectorLeaveHome) {
    return;
  }
  MakeResident(dedosAvatar);
  SelectorTryToDo(AnimalStrategy(dedosAvatar), kSelectorGoHome);
}
DETIP_NATIVE(sub_823C59D8, meInGardenTick);

// meInstTick(inst): while Dedos is the controller's, on the host his strategy takes the controller's interrupts; the
// mode ticks (loading, at home, in the garden). Unless he is kept quiet he says once that the garden is full and once
// that it has room again (below 0.925 occupancy), and once that a kind has no space. Then the clock steps on and the
// net sync ticks.
void meInstTick(entitySceneControlPinataDedosInst_s* inst) {
  entitySceneControlPinataDedosInst_s* const dedos = GardenDedos(ControllerGarden(&inst->base));
  if (dedos->dedosActor.get() != nullptr && !IsClient()) {
    entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategy(dedos->dedosActor);
    if (IsController(strategy, &dedos->base)) {
      HandleInterrupts(strategy, kInterruptsOwn);
    }
  }
  switch (inst->state) {
    case kDedosLoading:
      TickLoading(inst);
      break;
    case kDedosAtHome:
      meAtHomeTick(inst);
      break;
    case kDedosInGarden:
      meInGardenTick(inst);
      break;
    default:
      break;
  }
  if (inst->gardenFullTimer > 0.0f) {
    CountDown(&inst->base, &inst->gardenFullTimer);
  } else {
    const int32_t full = garden::CheckSpace();
    const bool hasRoom = budget::Fullness() < kRoomAgain;
    if (inst->gardenIsNearingFull == 0 && full != 0) {
      inst->gardenIsNearingFull = 1;
      inst->gardenIsSpaceFreedUp = 0;
      SayCharacterLine(kTagDedos, kLineGardenFull);
    }
    if (inst->gardenIsSpaceFreedUp == 0 && hasRoom) {
      inst->gardenIsSpaceFreedUp = 1;
      inst->gardenIsNearingFull = 0;
      SayCharacterLine(kTagDedos, kLineRoomAgain);
    }
  }
  if (inst->noRomancingDueToSpace == 0 && (garden::SpaceCheck2(0) != 0 || garden::SpaceCheck2(12) != 0)) {
    SayCharacterLine(kTagDedos, kLineNoSpace);
    inst->noRomancingDueToSpace = 1;
  }
  SceneControlTick(&inst->base, SceneStep(inst->base.scene));
}
DETIP_NATIVE(sub_823C5578, meInstTick);

}  // namespace

// entitySceneControlPinataDedosClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataDedosClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823C5008, entitySceneControlPinataDedosClassFuncGet);

// entitySceneControlPinataDedosArrivedHome(avatar): Dedos is home: his body flags him so, the garden's Dedos
// controller becomes his strategy's controller, he goes to the go home strategy (set as the initial one when his actor
// has no scene yet) and the controller is in its at home mode. The beta's test scene probe stays, unused.
void entitySceneControlPinataDedosArrivedHome(avatar::avatarInst_s* avatar) {
  entitySceneControlPinataDedosInst_s* const dedos = GardenDedos(AvatarGarden(avatar));
  TestEnterExitScene();
  BodyFlag(BodyOf(avatar), kBodyAtHome) = 1;
  entity::entityStrategyPinataAnimalControllerSet(AnimalStrategy(avatar), ControllerObject(&dedos->base));
  actor::actorStrategyInst_s* const strategy = AsActorStrategy(AnimalStrategy(avatar));
  if (strategy->actor->scene.get() != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, kStrategyGoHome);
  } else {
    strategy->initialStrategyId = kStrategyGoHome;
  }
  dedos->state = kDedosAtHome;
}
DETIP_NATIVE(sub_823C5090, entitySceneControlPinataDedosArrivedHome);

// entitySceneControlPinataDedosSetAbilities(avatar): Dedos cannot be picked up (ability 3) but may do the rest of his
// abilities (4, 17, 19, 2 and 1).
void entitySceneControlPinataDedosSetAbilities(avatar::avatarInst_s* avatar) {
  support::supportPinataMsg_Send_AbilityModify(avatar, 3, 0);
  support::supportPinataMsg_Send_AbilityModify(avatar, 4, 1);
  support::supportPinataMsg_Send_AbilityModify(avatar, 17, 1);
  support::supportPinataMsg_Send_AbilityModify(avatar, 19, 1);
  support::supportPinataMsg_Send_AbilityModify(avatar, 2, 1);
  support::supportPinataMsg_Send_AbilityModify(avatar, 1, 1);
}
DETIP_NATIVE(sub_823C5158, entitySceneControlPinataDedosSetAbilities);

// entitySceneControlPinataDedosInstRuntime_Serialise(stream, runtime): the runtime (4 bytes on the guest): isActive.
int32_t entitySceneControlPinataDedosInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosInstRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDedosInstRuntime_s));
  RWBool(stream, &runtime->isActive, "isActive");
  return 1;
}
DETIP_NATIVE(sub_823C5B80, entitySceneControlPinataDedosInstRuntime_Serialise);

// entitySceneControlPinataDedosInst_Serialise(stream, inst): the instance (1432 bytes on the guest): the Dedos actor
// and house, the six speech asset ids of his warnings and confiscations, the state (its result dropped), the three
// garden space flags and the garden full timer. A read stream leaves a state of 1 as it is (the original stores it
// again). 1.
int32_t entitySceneControlPinataDedosInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDedosInst_s));
  RWPointer(stream, &inst->dedosActor, "dedosActor");
  RWPointer(stream, &inst->dedosHouse, "dedosHouse");
  entitySceneControlPinataDedosSpeech_s& speech = inst->speech;
  SerialiseAidText(stream, &speech.speechAidWarnAboutConfiscateSpade, "speechAidWarnAboutConfiscateSpade");
  SerialiseAidText(stream, &speech.speechAidConfiscateSpade, "speechAidConfiscateSpade");
  SerialiseAidText(stream, &speech.speechAidWarnAboutDownGradeSpade, "speechAidWarnAboutDownGradeSpade");
  SerialiseAidText(stream, &speech.speechAidDownGradeSpade, "speechAidDownGradeSpade");
  SerialiseAidText(stream, &speech.speechAidWarnAboutConfiscateCan, "speechAidWarnAboutConfiscateCan");
  SerialiseAidText(stream, &speech.speechAidConfiscateCan, "speechAidConfiscateCan");
  RWIntLeaveSuccess(stream, &inst->state, "state");
  RWBool(stream, &inst->gardenIsNearingFull, "gardenIsNearingFull");
  RWBool(stream, &inst->gardenIsSpaceFreedUp, "gardenIsSpaceFreedUp");
  RWBool(stream, &inst->noRomancingDueToSpace, "noRomancingDueToSpace");
  RWFloat(stream, &inst->gardenFullTimer, "gardenFullTimer");
  if (stream->streamType == kStreamRead && inst->state == kDedosLoading) {
    inst->state = kDedosLoading;
  }
  return 1;
}
DETIP_NATIVE(sub_823C5C18, entitySceneControlPinataDedosInst_Serialise);

// entitySceneControlPinataDedosWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// dedosControllerInst.
int32_t entitySceneControlPinataDedosWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataDedosWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataDedosWorkspace_s));
  RWPointer(stream, &workspace->dedosControllerInst, "dedosControllerInst");
  return 1;
}
DETIP_NATIVE(sub_823C60C8, entitySceneControlPinataDedosWorkspace_Serialise);

// Dedos's getter handed to the class table and his serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataDedosInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataDedos, entitySceneControlPinataDedosClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataDedos), serialise::SerialiseFuncOf<entitySceneControlPinataDedosInst_s, entitySceneControlPinataDedosInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
