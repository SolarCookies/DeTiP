// entity_scenecontrol_pinata_hunter, native: the pinata hunter scene controller. Sent by a player from the shop, the
// hunter is away for a drawn time fetching an animal, then calls out until it is collected.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter.h"
#include "game/tags/tags_save.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::scenecontrol {

using namespace helperchars;

namespace {

constexpr uint32_t kServiceHunter = 7;       // his service in the shop
constexpr uint8_t kNoPlayer = 0xFE;
constexpr float kShortestHunt = 2000.0f;     // 0x82161C98, the fewest seconds a hunt takes
constexpr uint32_t kMsgHunt = 620;
constexpr uint32_t kMsgHunterReturned = 352;
constexpr uint32_t kCharacterHunter = 1838;
constexpr uint32_t kLineAnimalWaiting = 82;

// The class's getSize: sub_823F5630 on the guest, the pest start fights' getter, whose sizes (200 and 216 bytes) are
// the hunter's too. Natively the hunter reports its own structs' sizes, so this stands for no function.
void HunterGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<entitySceneControlPinataHunterInst_s, entitySceneControlPinataHunterParams_s>(sizeInfo);
}

// meInstConstruct(inst, params, isSerialising): a new hunter takes his alert repeats from the params and starts idle
// with no animal fetched and no player. Always 1.
int32_t meInstConstruct(entitySceneControlPinataHunterInst_s* inst, const entitySceneControlPinataHunterParams_s* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  inst->repeatAlertNumberOfTimes = params->repeatAlertNumberOfTimes;
  inst->repeatAlertInterval = params->repeatAlertInterval;
  inst->fetchedAnimal = 0;
  inst->subState = kHunterIdle;
  inst->sentByPlayer = kNoPlayer;
  return 1;
}
DETIP_NATIVE(sub_823E34C8, meInstConstruct);

// The hunter's service freed: no player sent him, his shop service no longer in use and the controller idle.
void FreeHunter(entitySceneControlPinataHunterInst_s* inst) {
  inst->sentByPlayer = kNoPlayer;
  support::supportPinataServiceSetServiceInUse(0, kServiceHunter, 0xFFFFFFFEu);
  inst->subState = kHunterIdle;
}

// A hunt ordered: how long it takes is drawn between the service table's shortest and longest wait for the animal's
// level (its stats' +668, at most 10), in whole seconds and never under 2000.
void StartHunt(entitySceneControlPinataHunterInst_s* inst, const entitySceneControlPinataHunterMsgHunt_s* msg) {
  constexpr int32_t kMaxLevel = 10;
  inst->service = msg->service;
  inst->animal = msg->animal;
  const uint32_t service = msg->service;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(msg->animal);
  const stats::statsCommon_s* const data = unit != nullptr ? unit->common.get() : nullptr;
  int32_t level = static_cast<int32_t>(stats::statsActorAnimalGetLevelWord(data) & 0xFFFFu);
  // The original drops the unit's use count without a null test (statsManagerClose inlined).
  if (unit != nullptr) {
    --unit->refCount;
  }
  level = std::min(kMaxLevel, level);
  // The service's row of the hunter's table (the game global 0x83D1E0A0, ui_game_shop_types.h): the original reads the
  // wait from 4 bytes into it.
  const ui::uiGameShopHunterLevel_s* const wait = &ui::uiGameShopHunterGetParams()->services[service].levels[level];
  const uint32_t longest = (static_cast<uint32_t>(wait->longestDays) * 24 + static_cast<uint32_t>(wait->longestHours)) * 3600;
  const uint32_t shortest = (static_cast<uint32_t>(wait->shortestDays) * 24 + static_cast<uint32_t>(wait->shortestHours)) * 3600;
  const float random = actor::RandomUnit();
  const float span = static_cast<float>(static_cast<int32_t>(longest - shortest));
  const float low = static_cast<float>(static_cast<int32_t>(shortest));
  const float drawn = low + span * random;
  float seconds = static_cast<float>(ml::fpu::ConvertToInt32TowardZero(drawn));
  inst->secondsUntilAnimalIsFetched = seconds;
  seconds = std::max(seconds, kShortestHunt);
  inst->secondsUntilAnimalIsFetched = seconds;
  inst->subState = kHunterHunting;
}

// entitySceneControlPinataHunter_meInstMessage(inst, msg): 128 a user's call cancelled (on the host, for the player
// who sent him) frees him; 163 the scene begins (he is the garden's hunter); 173 his service toggles: with no sender
// (-1 or 0) it is taken for this box's user, else freed; 620 a hunt ordered. Then the scene controller's own handler.
void entitySceneControlPinataHunter_meInstMessage(entitySceneControlPinataHunterInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kHelperMsgSceneBegin:
      *garden::gardenMainGetHunterController(ControllerGarden(&inst->base)) = inst;
      break;
    case kHelperMsgCallCancelled: {
      const auto* cancelled = AsMsg<entityScenePinataHelperMsgCallCancelled_s>(msg);
      if (cancelled->key == inst->sentByPlayer && live::liveSessionInstIsHosting(0) != 0 && cancelled->stays == 0) {
        support::supportPinataServiceSetServiceInUse(0, kServiceHunter, 0xFFFFFFFEu);
        inst->sentByPlayer = kNoPlayer;
        inst->subState = kHunterIdle;
      }
      break;
    }
    case kHelperMsgServiceToggle: {
      const int8_t sender = static_cast<int8_t>(inst->sentByPlayer);
      if (sender == -1 || sender == 0) {
        inst->sentByPlayer = static_cast<uint8_t>(LocalSessionKey());
        support::supportPinataServiceSetServiceInUse(1, kServiceHunter, 4);
      } else {
        FreeHunter(inst);
      }
      break;
    }
    case kMsgHunt:
      StartHunt(inst, AsMsg<entitySceneControlPinataHunterMsgHunt_s>(msg));
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823E3500, entitySceneControlPinataHunter_meInstMessage);

// The hunting sub state: the hunt counts down by the garden's rate times the scene's step. When it runs out he is back
// with the animal and starts alerting (once at once, then repeatAlertNumberOfTimes); on a client the host is told
// (message 352 to the running session's host), on the host his service is freed.
void TickHunting(entitySceneControlPinataHunterInst_s* inst, app::appScene_s* scene, garden::gardenMain_s* garden) {
  const float step = SceneStep(scene);
  const float remaining = inst->secondsUntilAnimalIsFetched - garden::gardenMainGetHuntRate(garden) * step;
  inst->secondsUntilAnimalIsFetched = remaining;
  if (remaining > 0.0f) {
    return;
  }
  inst->subState = kHunterAlerting;
  inst->fetchedAnimal = 1;
  inst->remainingAlertRepeats = static_cast<uint32_t>(inst->repeatAlertNumberOfTimes);
  inst->timeUntilRepeatAlert = 1.0f;
  inst->sentByPlayer = kNoPlayer;
  if (live::liveSessionInstIsClient(0) == 0) {
    support::supportPinataServiceSetServiceInUse(0, kServiceHunter, 0xFFFFFFFEu);
    return;
  }
  live::liveSessionInst_s* const session = live::liveSessionsGetRunning();
  if (session == nullptr) {
    return;
  }
  const int32_t state = live::liveSessionInstGetState(session);
  if (state == 2 || state == 4 || state == 3) {
    live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, kMsgHunterReturned, 6, nullptr, 0, 0, 0);
  }
}

// The alerting sub state: while no player holds the hunter's service slot (254) and the controller's scene is the
// drawn one, each time the repeat timer runs out and the shop says the animal is still waiting he calls out (line 82
// of character 1838) until his repeats run out; then he goes idle.
void TickAlerting(entitySceneControlPinataHunterInst_s* inst) {
  if (garden::gardenMainGetPlayerKeys()[kServiceHunter] != 254) {
    return;
  }
  if (app::appSceneGetReallyActiveScene() != inst->base.scene.get()) {
    return;
  }
  if (CountDown(&inst->base, &inst->timeUntilRepeatAlert) == 0) {
    return;
  }
  if (ui::uiGameShopHunterHasFetchedAnimal() != 0) {
    game::gameEventSendCharacterFromTable(kCharacterHunter, kLineAnimalWaiting, nullptr, nullptr, nullptr, 1);
    const uint32_t remaining = inst->remainingAlertRepeats - 1;
    inst->remainingAlertRepeats = remaining;
    if (remaining != 0) {
      inst->timeUntilRepeatAlert = inst->repeatAlertInterval;
      return;
    }
  }
  inst->subState = kHunterIdle;
}

// entitySceneControlPinataHunter_meInstTick(inst): the clock and the net sync first, then the sub state: the hunt
// counts down, or the alert repeats.
void entitySceneControlPinataHunter_meInstTick(entitySceneControlPinataHunterInst_s* inst) {
  app::appScene_s* const scene = inst->base.scene;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  SceneControlTick(&inst->base, SceneStep(scene));
  if (inst->subState == kHunterHunting) {
    TickHunting(inst, scene, garden);
  } else if (inst->subState == kHunterAlerting) {
    TickAlerting(inst);
  }
}
DETIP_NATIVE(sub_823E3800, entitySceneControlPinataHunter_meInstTick);

}  // namespace

// entitySceneControlPinataHunterClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataHunterClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = HunterGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataHunter_meInstMessage>;
    funcs.tick = TickSlot<entitySceneControlPinataHunter_meInstTick>;
  });
}
DETIP_NATIVE(sub_823E3440, entitySceneControlPinataHunterClassFuncGet);

// entitySceneControlPinataHunterInst_Serialise(stream, inst): the inst (200 bytes on the guest):
// repeatAlertNumberOfTimes, repeatAlertInterval, subState, secondsUntilAnimalIsFetched, animal, fetchedAnimal,
// service, timeUntilRepeatAlert, remainingAlertRepeats, sentByPlayer.
int32_t entitySceneControlPinataHunterInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHunterInst_s* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHunterInst_s));
  RWInt(stream, &inst->repeatAlertNumberOfTimes, "repeatAlertNumberOfTimes");
  RWFloat(stream, &inst->repeatAlertInterval, "repeatAlertInterval");
  RWIntLeaveSuccess(stream, &inst->subState, "subState");
  RWFloat(stream, &inst->secondsUntilAnimalIsFetched, "secondsUntilAnimalIsFetched");
  RWTagLeaveSuccess(stream, &inst->animal, "animal");
  RWBool(stream, &inst->fetchedAnimal, "fetchedAnimal");
  RWIntLeaveSuccess(stream, &inst->service, "service");
  RWFloat(stream, &inst->timeUntilRepeatAlert, "timeUntilRepeatAlert");
  RWInt(stream, &inst->remainingAlertRepeats, "remainingAlertRepeats");
  RWByte(stream, &inst->sentByPlayer, "sentByPlayer");
  return 1;
}
DETIP_NATIVE(sub_823E3A30, entitySceneControlPinataHunterInst_Serialise);

// entitySceneControlPinataHunterWorkspace_Serialise(stream, workspace): the workspace (4 bytes on the guest):
// hunterControllerInst.
int32_t entitySceneControlPinataHunterWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataHunterWorkspace_s* workspace) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataHunterWorkspace_s));
  RWPointer(stream, &workspace->hunterControllerInst, "hunterControllerInst");
  return 1;
}
DETIP_NATIVE(sub_823E3D60, entitySceneControlPinataHunterWorkspace_Serialise);

// The hunter's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataHunterInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataHunter, entitySceneControlPinataHunterClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataHunter), serialise::SerialiseFuncOf<entitySceneControlPinataHunterInst_s, entitySceneControlPinataHunterInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
