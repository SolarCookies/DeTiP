// entity_scenecontrol_pinata_meet, native: the pinata meet scene controller, two animals meeting: the first one's meet
// is picked by its aggression, the other answers it, and each plays its action until the meeting is over.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/asset/asset_misc_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_meet.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/game/game.h"
#include "game/serialise/serialise.h"

namespace detip::native::pinataactor {

// pinataactorStatsGetAggressionLevel(actor) (sub_825114C8), native in pinataactor.h (repeated here: that header
// brings in declarations that clash with actor_pending.h).
int32_t pinataactorStatsGetAggressionLevel(avatar::avatarInst_s* actor);

}  // namespace detip::native::pinataactor

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataMeetInst_s;
using Params = entitySceneControlPinataMeetParams_s;

// The interrupt masks a meeting takes (guest constant data): the ones handled first (0x820E71D0) and the ones that end
// the meeting (0x820E71C8).
constexpr uint32_t kInterruptsHandled[2] = {0x1BE7FCA0u, 0x200000C0u};
constexpr uint32_t kInterruptsEnding[2] = {0x1418035Fu, 0x2000073Fu};

const entity::interruptMask_s* Mask(const uint32_t (&words)[2]) {
  return reinterpret_cast<const entity::interruptMask_s*>(words);
}

// The meet actions an animal can take (the beta's order: run away, play, greet, threaten, attack; 1 and 6 end the
// meeting quietly).
constexpr uint32_t kActionRunAway = 0;
constexpr uint32_t kActionIgnore = 1;
constexpr uint32_t kActionPlay = 2;
constexpr uint32_t kActionGreet = 3;     // played as a cheer
constexpr uint32_t kActionThreaten = 4;  // played as a taunt
constexpr uint32_t kActionAttack = 5;
constexpr uint32_t kActionLeave = 6;

constexpr const char* kTransitionCheer = "supportPinataActorStateTransition_Cheer";  // 0x820D62C8
constexpr const char* kTransitionTaunt = "supportPinataActorStateTransition_Taunt";  // 0x820D9548
constexpr float kScaredSeconds = 6.0f;  // 0x821319B0
constexpr float kWaitShorter = 0.2f;    // 0x820C92DC
constexpr float kWaitLonger = 0.4f;     // 0x820C9F6C
constexpr uint32_t kStrategyFight = 1141;

// The class's getSize: meGetSize of the pest start fights controller (0x823F5630) on the guest, whose sizes (200 and
// 216 bytes) are the meeting's too. Natively the meeting reports its own structs' sizes, so this stands for no function.
void MeetGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}

// meInstMessage(inst, msg): an avatar leaving (messages 160, 316 and 317) is taken out of the meeting; then the scene
// controller's handling.
void meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == 160 || id == 316 || id == 317) {
    meEntitySceneControlPinataMeetYoinkAvatar(inst, AsMsg<entitySceneControlPinataMeetMsgAvatar_s>(msg)->avatar);
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823F3F98, meInstMessage);

// meInstConstruct(inst, params, isSerialising): a new meeting keeps its two animals and, when the second one is
// available to meet (else 0), picks the first one's meet by its aggression (from the meet investigate asset's masks)
// and the second one's response to it. 1.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  if (isSerialising != 0) {
    return 1;
  }
  inst->actor[0] = params->actors[0];
  inst->actor[1] = params->actors[1];
  const int32_t available = support::supportPinataMsg_Send_IsAvailableToMeet(params->actors[1]);
  if (available == 0) {
    return available;
  }
  uint8_t aid[obj::kAidSize];
  inst->doneActions[0] = 0;
  inst->doneActions[1] = 0;
  avatar::avatarInst_s* const first = inst->actor[0];
  game::gameAssetRefGetAid("meetinvestigate", aid);
  const auto* const masks = static_cast<const asset::assetMiscWords_s*>(asset::assetManOpen_821D1CD0(aid));
  const int32_t aggression = pinataactor::pinataactorStatsGetAggressionLevel(first);
  const uint32_t meetId = support::supportPinataMeet_meExtractRandomIdFromMask(masks->values[static_cast<size_t>(aggression - 1)]);
  asset::assetManCloseData(masks);
  inst->actionId[0] = meetId;
  inst->actionId[1] = support::supportPinataMeetGetResponse(inst->actor[1], meetId, inst->actor[0]);
  inst->meetingOver = 0;
  inst->fightStarted = 0;
  inst->playStarted = 0;
  return 1;
}
DETIP_NATIVE(sub_823F3ED0, meInstConstruct);

// The animal reacts with a transition: it turns to face the other, plays the transition, then a fresh stand goal goes
// in after the current one, followed by a short wait (0.2 to 0.4 seconds).
void PlayReaction(avatar::avatarInst_s* animal, avatar::avatarInst_s* other, actor::actorMindInst_s* mind, const char* transition) {
  entitySceneControlPinataMeet_meTurnToFaceActor(animal, other);
  AddTransition(mind, transition);
  InsertGoalAfterCurrent(mind, actor::meAllocateAndInitialiseGoal(actor::actorMindGoalId_GetStanding));
  auto* const wait = reinterpret_cast<actor::actorMindGoal_Wait_s*>(actor::actorMindGoalAdd(mind, actor::actorMindGoalId_Wait));
  wait->extra.timeMin = kWaitShorter;
  wait->extra.timeMax = kWaitLonger;
}

// meInstTick(inst): the meeting goes on while both animals are there and neither is a decoy or interrupted: each
// animal not done ticks until one says the meeting is over. Once over, or once both are done with no goals left, each
// animal leaves the meeting and the controller removes itself.
void meInstTick(Inst* inst) {
  uint32_t finished = 0;
  uint32_t over = (inst->actor[0].get() == nullptr || inst->actor[1].get() == nullptr) ? 1 : 0;
  uint32_t interrupted = 0;
  for (uint32_t i = 0; i < 2; ++i) {
    avatar::avatarInst_s* const avatar = inst->actor[i];
    if (avatar == nullptr) {
      continue;
    }
    AnimalStrategy* const strategy = AnimalStrategyOf(avatar);
    if (support::supportPinataObjIsDecoy(avatar) != 0) {
      interrupted = 1;
      break;
    }
    entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, Mask(kInterruptsHandled));
    if (entity::entityStrategyPinataAnimalInterruptHandleMask(strategy, Mask(kInterruptsEnding)) != 0) {
      interrupted = 1;
      break;
    }
  }
  over |= interrupted;
  finished = over;
  if (over == 0) {
    uint32_t done = 0;
    for (uint32_t i = 0; i < 2; ++i) {
      if (over == 0 && inst->doneActions[i] == 0) {
        entitySceneControlPinataMeet_meTickAnimal(inst, i, &finished);
        over = finished;
      }
      if (inst->doneActions[i] != 0 && !MindHasGoals(MindOf(inst->actor[i]))) {
        ++done;
      }
    }
    if (done != 2 && over == 0) {
      return;
    }
  }
  for (uint32_t i = 0; i < 2; ++i) {
    if (inst->actor[i].get() != nullptr) {
      entitySceneControlPinataMeet_meEndMeeting(inst, i);
    }
  }
  scene::sceneControlRemoveInst(&inst->base);
}
DETIP_NATIVE(sub_823F4000, meInstTick);

}  // namespace

// meClearMeetPending(data): the word at +0x220 of the object it is handed cleared. The guest folds it into one
// function used as the MateMiniGame scene's close callback, where the object is the mate mini game controller and the
// word its ui scene.
void meClearMeetPending(void* data) {
  entitySceneControlPinataMateMiniGameClearUiScene(data);
}
DETIP_NATIVE(sub_823F3E38, meClearMeetPending);

// entitySceneControlPinataMeetClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataMeetClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = MeetGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = NullDestruct;
    funcs.__objFunc.message = MessageSlot<meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823F3E48, entitySceneControlPinataMeetClassFuncGet);

// entitySceneControlPinataMeet_meEndMeeting(inst, index): the animal leaves the meeting: when the meeting controls it
// its strategy loses the controller and, unless it is a decoy, goes back to its own business; it is forgotten and the
// meeting has ended.
void entitySceneControlPinataMeet_meEndMeeting(Inst* inst, uint32_t index) {
  Ptr<avatar::avatarInst_s>* const slot = &inst->actor[index];
  avatar::avatarInst_s* const animal = *slot;
  if (animal == nullptr) {
    inst->meetingOver = 1;
    return;
  }
  AnimalStrategy* const strategy = AnimalStrategyOf(animal);
  if (entity::entityStrategyPinataAnimalGetController(strategy) == inst) {
    entity::entityStrategyPinataAnimalControllerSet(strategy, nullptr);
    avatar::avatarInst_s* const current = *slot;
    if (support::supportPinataObjIsDecoy(current) == 0) {
      AnimalStrategy* const own = AnimalStrategyOf(current);
      entity::entityStrategyPinataSelectorDoSomething(own, entity::entityStrategyPinataAnimalGetSelector(own));
    }
  }
  *slot = nullptr;
  inst->meetingOver = 1;
}
DETIP_NATIVE(sub_823F4418, entitySceneControlPinataMeet_meEndMeeting);

// entitySceneControlPinataMeet_meTurnToFaceActor(avatar, target): the animal turns to face the target (a fresh stand
// quick goal of type 36 first).
void entitySceneControlPinataMeet_meTurnToFaceActor(avatar::avatarInst_s* avatar, avatar::avatarInst_s* target) {
  TurnToFaceGoals(avatar, target, actor::actorMindGoalId_GetStandingQuick);
}
DETIP_NATIVE(sub_823F44B0, entitySceneControlPinataMeet_meTurnToFaceActor);

// meEntitySceneControlPinataMeetYoinkAvatar(inst, avatar): when the avatar taken away is in the meeting it is
// released (when the meeting controls it) and forgotten, and the other animal ends its part.
void meEntitySceneControlPinataMeetYoinkAvatar(Inst* inst, avatar::avatarInst_s* avatar) {
  const bool inMeeting = avatar == inst->actor[0].get() || avatar == inst->actor[1].get();
  if (!inMeeting) {
    return;
  }
  for (uint32_t i = 0; i < 2; ++i) {
    if (inst->actor[i].get() != avatar) {
      entitySceneControlPinataMeet_meEndMeeting(inst, i);
      continue;
    }
    actor::actorStrategyInst_s* const strategy = StrategyOf(avatar);
    if (entity::entityStrategyPinataAnimalGetController(AnimalStrategyOf(strategy)) == inst) {
      ReleaseControlledStrategy(strategy);
    }
    inst->actor[i] = nullptr;
  }
}
DETIP_NATIVE(sub_823F4578, meEntitySceneControlPinataMeetYoinkAvatar);

// entitySceneControlPinataMeet_meTickAnimal(inst, index, finished): while the meeting has not ended and the animal
// has no goals left (the second one also waits for the first to be done), its action plays out: running away scares
// it from the other (6 seconds) and ends the meeting, actions 1 and 6 end it, play turns both to action 1 unless play
// has begun, a greeting (a cheer) and a threat (a taunt) are reactions after which the animal is done, and an attack
// ends the meeting when one is the other's child, else tries one fight (ending the meeting) or turns into a threat
// answered by a run away. Unless the meeting is over, the animal's next action is the response to the other's.
void entitySceneControlPinataMeet_meTickAnimal(Inst* inst, uint32_t index, uint32_t* finished) {
  const uint32_t other = index != 1 ? 1 : 0;
  avatar::avatarInst_s* const animal = inst->actor[index];
  avatar::avatarInst_s* const otherAnimal = inst->actor[other];
  if (inst->meetingOver != 0) {
    return;
  }
  actor::actorMindInst_s* const mind = MindOf(animal);
  if (MindHasGoals(mind)) {
    return;
  }
  if (index == 1 && (inst->doneActions[other] == 0 || MindHasGoals(MindOf(otherAnimal)))) {
    return;
  }
  uint32_t* const action = &inst->actionId[index];
  uint32_t* const otherAction = &inst->actionId[other];
  switch (*action) {
    case kActionRunAway: {
      // avatarPosGet leaves r5 alone, so SetScared gets the other animal there as the original's leftover.
      ml::mlVec pos;
      avatar::avatarPosGet(otherAnimal, &pos);
      support::supportPinataMsg_Send_SetScared(animal, &pos, otherAnimal, 1, kScaredSeconds);
      *finished = 1;
      return;
    }
    case kActionIgnore:
    case kActionLeave:
      *finished = 1;
      return;
    case kActionPlay:
      if (inst->playStarted == 0) {
        *action = kActionIgnore;
        *otherAction = kActionIgnore;
      }
      break;
    case kActionGreet:
      PlayReaction(animal, otherAnimal, mind, kTransitionCheer);
      inst->doneActions[index] = 1;
      break;
    case kActionThreaten:
      PlayReaction(animal, otherAnimal, mind, kTransitionTaunt);
      inst->doneActions[index] = 1;
      break;
    case kActionAttack:
      if (support::supportPinataMsg_Send_IsActorMyChild(inst->actor[0], inst->actor[1]) != 0 || support::supportPinataMsg_Send_IsActorMyChild(inst->actor[1], inst->actor[0]) != 0) {
        *finished = 1;
        return;
      }
      if (inst->fightStarted != 0) {
        break;
      }
      if (support::supportPinataAnimalTryToFight(inst->actor[0], inst->actor[1], kStrategyFight) != 0) {
        *finished = 1;
        inst->fightStarted = 1;
        return;
      }
      *action = kActionThreaten;
      *otherAction = kActionRunAway;
      break;
    default:
      break;
  }
  if (*finished != 0) {
    return;
  }
  *action = support::supportPinataMeetGetResponse(inst->actor[index], *otherAction, inst->actor[other]);
}
DETIP_NATIVE(sub_823F4170, entitySceneControlPinataMeet_meTickAnimal);

// entitySceneControlPinataMeetInst_Serialise(stream, inst): the inst (200 bytes on the guest): the two actors, their
// actionIds and doneActions (each pair as a loop), then meetingOver, fightStarted and playStarted. The original inlines
// the bools' writes.
int32_t entitySceneControlPinataMeetInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  stream->isSerialisingLoop = 1;
  for (Ptr<avatar::avatarInst_s>& actor : inst->actor) {
    RWPointer(stream, &actor, "actor");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t& action : inst->actionId) {
    RWIntLeaveSuccess(stream, &action, "actionId");
  }
  stream->isSerialisingLoop = 1;
  for (uint32_t& done : inst->doneActions) {
    RWBool(stream, &done, "doneActions");
  }
  stream->isSerialisingLoop = 0;
  RWBool(stream, &inst->meetingOver, "meetingOver");
  RWBool(stream, &inst->fightStarted, "fightStarted");
  RWBool(stream, &inst->playStarted, "playStarted");
  return 1;
}
DETIP_NATIVE(sub_823F4650, entitySceneControlPinataMeetInst_Serialise);

// The meeting's getter handed to the class table and its serialiser to the serialise tree's node types (native only).
void entitySceneControlPinataMeetInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataMeet, entitySceneControlPinataMeetClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataMeet), serialise::SerialiseFuncOf<Inst, entitySceneControlPinataMeetInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
