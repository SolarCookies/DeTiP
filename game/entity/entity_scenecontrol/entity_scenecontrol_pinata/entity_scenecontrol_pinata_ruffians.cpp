// entity_scenecontrol_pinata_ruffians, native: the pinata ruffians scene controller. Ruffians visit the garden: random
// ones by the appear table's chances, a ruffian's first visit once its requirements are met, and ones that come to
// free a trapped helper. Each has a node in the controller's lists with its behaviour state, which the controller's
// tick and the ruffian's selector strategy (entitySceneControlPinataRuffiansDoSomething) move on. The garden keeps the
// controller and its saved runtime (entitySceneControlPinataRuffianLists_s).
//
// Where the original reads through a null pointer (a missing appear table entry, a missing node, an unknown kind or
// hit count), it reads guest address 0; natively those read as zero, and each place says so.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind_goal.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/astar/astar.h"
#include "game/cam/cam.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians/entity_scenecontrol_pinata_ruffians_appeartable.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_decl_eat.h"
#include "game/entity/entity_body_types.h"
#include "game/entity/entity_mind_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_fight2_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/garden/garden_entrypoint_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_target.h"
#include "game/serialise/serialise.h"
#include "game/tags/ruffian_tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity::scenecontrol {

namespace {

using Lists = entitySceneControlPinataRuffianLists_s;
using Node = entitySceneControlPinataRuffianNode_s;
using Inst = entitySceneControlPinataRuffiansInst_s;
using Params = entitySceneControlPinataRuffiansParams_s;
using Trample = entitySceneControlPinataRuffiansTrampleAvatar_s;
using AppearParams = entitySceneControlPinataRuffiansAppearParams_s;
using Strategy = entityStrategyPinataAnimalInst_s;
using ruffians::NextRandomSeed;
using ruffians::RandomPercent;
using ruffians::RandomRoll;
using ruffians::RandomUnit;

constexpr int32_t kTagProfessorPester = 403;
constexpr int32_t kTagRuffianFirst = 390;
constexpr int32_t kTagRuffianLast = 393;
constexpr int32_t kTagFistShakingRuffian = 393;  // Rufus

// The behaviour states (entitySceneControlPinataRuffians_meSetCurrentBehaviourState).
constexpr int32_t kBehaviourWaitOutside = 0;
constexpr int32_t kBehaviourWander = 1;
constexpr int32_t kBehaviourTryToEnter = 2;
constexpr int32_t kBehaviourEnter = 3;
constexpr int32_t kBehaviourInGarden = 4;
constexpr int32_t kBehaviourPerformActivity = 5;
constexpr int32_t kBehaviourFreeHelper = 6;
constexpr int32_t kBehaviourGoHome = 7;
constexpr int32_t kBehaviourScared = 8;
constexpr int32_t kBehaviourLeave = 9;
constexpr int32_t kBehaviourWhacked = 10;
constexpr int32_t kBehaviourParalysed = 11;
constexpr int32_t kBehaviourCaught = 12;
constexpr int32_t kBehaviourBlocked = 14;

// The strategies (actorStrategyId_e) the controller asks a ruffian's selector for.
constexpr int32_t kStrategyNone = 1000;
constexpr int32_t kStrategyWaitOutside = 1052;
constexpr int32_t kStrategyWanderAlt = 1058;
constexpr int32_t kStrategyDoActivity = 1066;
constexpr int32_t kStrategyEnterGarden = 1091;
constexpr int32_t kStrategyGoHome = 1096;
constexpr int32_t kStrategyWait = 1141;
constexpr int32_t kStrategyNapping = 1144;
constexpr int32_t kStrategyFreeHelper = 1193;
constexpr int32_t kStrategyCaught = 1194;
constexpr int32_t kStrategyFirstActivity = 1195;
constexpr int32_t kStrategyPester = 1197;
constexpr int32_t kStrategyFight = 1198;
constexpr int32_t kStrategyScaredAway = 1199;
constexpr int32_t kStrategyWhacked = 1215;
constexpr int32_t kStrategyParalysed = 1223;
constexpr int32_t kStrategyWander = 1235;
constexpr int32_t kStrategyBlocked = 1124;

// The pinata body's flag bytes the ruffians read and write (pinataactorBodyInst_s.flags, the guest's +1040 on).
constexpr uint32_t kFlagHasDestination = 6;   // +1046 set while entering
constexpr uint32_t kFlagWhacked = 12;         // +1052
constexpr uint32_t kFlagKeep = 23;            // +1063 held clear while the wander strategy is tried
constexpr uint32_t kFlagTrappedB = 50;        // +1090
constexpr uint32_t kFlagOnPath = 52;          // +1092
constexpr uint32_t kFlagHeld = 54;            // +1094 held (trapped or paralysed)
constexpr uint32_t kFlagScaredDone = 62;      // +1102
constexpr uint32_t kFlagWantResident = 80;    // +1120
constexpr uint32_t kFlagLeaving = 93;         // +1133
constexpr uint32_t kFlagTrappedC = 95;        // +1135
constexpr uint32_t kFlagInGarden = 99;        // +1139
constexpr uint32_t kFlagAtGate = 100;         // +1140 entering, at the garden's edge
constexpr uint32_t kFlagNoWanderTimeout = 115;  // +1155
constexpr uint32_t kFlagNapping = 131;        // +1171

// The bit of the actor body's flag bit array the shovel reaction waits on (flag 45, byte 5, 0x20).
constexpr uint32_t kBodyFlagReacting = 45;

// The goals the controller adds (actorMindGoalId_e).
constexpr uint32_t kGoalTransition = actor::actorMindGoalId_GoToStateUsingButtons;     // 38
constexpr uint32_t kGoalWaitForFlag = actor::actorMindGoalId_WaitForFlag;              // 86
constexpr uint32_t kGoalWaitForBodyFlag = actor::actorMindGoalId_WaitForPinataBodyFlag;  // 88
constexpr uint32_t kGoalTurnToFacePoint = actor::actorMindGoalId_TurnToFacePoint;      // 83
constexpr uint32_t kGoalAfterSmash = actor::actorMindGoalId_GetStandingQuick;          // 36

// g_actorBodyFlagIdNames + 200, the flag name the waits use.
constexpr char kFlagNameIsStanding[] = "actorBodyFlagId_IsStanding";

constexpr float kTrampleSeconds = 30.0f;     // 0x820E74F4
constexpr float kFiveSeconds = 5.0f;         // 0x820E6E90
constexpr float kTenSeconds = 10.0f;         // 0x8210A9F4
constexpr float kTwoSeconds = 2.0f;          // 0x820E6F80

// The messages the controller answers (objMsg_e) and the one it sends the ui.
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgControllerReset = 173;
constexpr uint32_t kMsgAvatarNew = 253;
constexpr uint32_t kMsgActionQuery = 296;
constexpr uint32_t kMsgYoink = 316;
constexpr uint32_t kMsgYoinkToo = 317;
constexpr uint32_t kMsgHelperFreed = 321;
constexpr uint32_t kMsgBribe = 556;
constexpr uint32_t kMsgScare = 558;
constexpr uint32_t kMsgCatch = 559;
constexpr uint32_t kMsgStandStill = 562;
constexpr uint32_t kMsgNap = 579;
constexpr uint32_t kMsgPesterGoal = 592;
constexpr uint32_t kMsgHelperTrapped = 616;
constexpr uint32_t kMsgShovelHit = 618;
constexpr uint32_t kMsgReleased = 661;

// The messages' payloads, as the senders lay them out.
struct RuffiansMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

struct RuffiansMsgBribe_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  int32_t amount;                    // +8 -1 for none
  uint32_t taken;                    // +12 set to whether the ruffian took it
};

struct RuffiansMsgScare_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  Ptr<const ml::mlVec> from;         // +8 where the scare came from
  uint32_t paralyse;                 // +12
};

struct RuffiansMsgResult_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t result;                   // +8
};

struct RuffiansMsgPesterGoal_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4 Professor Pester
  Ptr<avatar::avatarInst_s> goal;    // +8 the avatar whose position he goes to
};

struct RuffiansMsgShovelHit_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  int32_t hits;                      // +8
  uint8_t playerKey;                 // +12 the hitting player's box key
  uint8_t unknown_0D[3];
  Ptr<cursor::cursorInst_s> cursor;  // +16
};

// Message 296, an avatar's interface action asked for (the inlined supportPinataMsg_Send_ActionQuery): the group and
// slot, and the four words it fills.
struct RuffiansMsgActionQuery_s {
  obj::objMsg_s header;
  uint32_t group;           // +4
  uint32_t slot;            // +8
  Ptr<uint32_t> action;     // +12
  uint32_t unknown_10;      // +16
};

// The appear table entry read when the table has none for the player: the original reads the missing entry through
// guest address 0, natively a cleared one.
const AppearParams* AppearParamsOrNone(const AppearParams* params) {
  static const AppearParams kNone{};
  return params != nullptr ? params : &kNone;
}

// The fields and parts of a ruffian the controller reaches.
Inst* Controller(const Lists* lists) {
  return lists->ruffiansControllerInst;
}

// Whether scarer props are out: then only Professor Pester comes and the other ruffians leave. The cheat No Ruffians
// keeps them away as a scarer prop does, the count itself left as the game keeps it (native only, game/cheats).
bool ScarerPropsOut(const Inst* first) {
  return first->numSwordsInGarden != 0 || cheats::cheatsNoRuffians();
}

Node* NodeOf(ds::dsLinkedListNode_s* link) {
  return reinterpret_cast<Node*>(link);
}

Node* NextOf(const Node* node) {
  return NodeOf(node->listNode.nextPtr);
}

Node* FirstRuffian(const Lists* lists) {
  return NodeOf(Controller(lists)->listRuffians_sentinel.nextPtr);
}

Node* FirstWaiting(const Lists* lists) {
  return NodeOf(Controller(lists)->listRuffiansToBeCreated_sentinel.nextPtr);
}

Strategy* StrategyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<Strategy*>(actor::ActorOf(avatar)->strategy.get());
}

actor::actorMindInst_s* MindOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->mind;
}

entityMindPinataAnimalInst_s* AnimalMindOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entityMindPinataAnimalInst_s*>(MindOf(avatar));
}

actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return actor::ActorOf(avatar)->body;
}

// The actor's body as the entity pinata body it is.
entity::entityBodyPinataInst_s* PinataBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(BodyOf(avatar));
}

uint8_t& BodyFlag(avatar::avatarInst_s* avatar, uint32_t flag) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(BodyOf(avatar))->flags[flag];
}

int32_t TagOf(const avatar::avatarInst_s* avatar) {
  return avatar->_pinata.tag;
}

// A fight holds the animal: its strategy's controller (+1764).
bool IsFighting(avatar::avatarInst_s* avatar) {
  return StrategyOf(avatar)->_controller != nullptr;
}

int32_t SelectorTryToDo(Strategy* strategy, int32_t id) {
  return entityStrategyPinataSelectorTryToDo(strategy, id, &strategy->_selector);
}

// The garden's ruffians: of the game scene's garden, of a scene's garden and of a controller's garden.
Lists* GameRuffians() {
  return garden::gardenMainGetRuffians(garden::gardenMainGetGarden());
}

Lists* SceneRuffians(const app::appScene_s* scene) {
  return garden::gardenMainGetRuffians(SceneGarden(scene));
}

Lists* RuffianLists(const Inst* inst) {
  return garden::gardenMainGetRuffians(ControllerGarden(&inst->base));
}

// The ruffian tags in the order of the controller's per tag tables (391, 392, 390, 393 and 403): the slot of a tag,
// -1 for any other.
int32_t TagSlot(int32_t tag) {
  switch (tag) {
    case 391:
      return 0;
    case 392:
      return 1;
    case 390:
      return 2;
    case 393:
      return 3;
    case 403:
      return 4;
    default:
      return -1;
  }
}

// A tag's value in a per tag table, 0 for any other tag.
int32_t PerTag(const int32_t (&table)[kRuffianTagSlots], int32_t tag) {
  const int32_t slot = TagSlot(tag);
  return slot < 0 ? 0 : table[slot];
}

// The waits and transitions the controller puts at the head of a mind: wait until standing, then a state transition.
void AddWaitUntilStanding(actor::actorMindGoal_s* goal) {
  auto* const wait = reinterpret_cast<actor::actorMindGoal_WaitForFlag_s*>(goal);
  CopyName(wait->extra.flag, kFlagNameIsStanding);
  wait->extra.value = 1;
}

void SetTransition(actor::actorMindGoal_s* goal, const char* transition) {
  CopyName(reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(goal)->extra.transitionDb, transition);
}

// A node let go: its trampled list destructed, then the node freed.
void FreeRuffianNode(Node* node) {
  ds::dsList2Destruct(&node->trampleAvatarsList);
  gl::glMemFree(node);
}

// The nodes of a list released.
void ReleaseRuffianNodes(Node* head) {
  for (Node* node = head; node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    FreeRuffianNode(ruffian);
  }
}

// How many nodes of a kind a list holds.
int32_t CountOfKind(const Node* head, int32_t kind) {
  int32_t count = 0;
  for (const Node* node = head; node != nullptr; node = NextOf(node)) {
    if (node->type == kind) {
      ++count;
    }
  }
  return count;
}

// Whether a trapped helper is still trapped: not flagged free (juice property 4) and held by one of its flags.
bool HelperStillTrapped(avatar::avatarInst_s* helper) {
  if ((pinatajuice::JuiceOf(helper)->props & 4u) != 0) {
    return false;
  }
  return BodyFlag(helper, kFlagHeld) != 0 || BodyFlag(helper, kFlagTrappedB) != 0 || BodyFlag(helper, kFlagTrappedC) != 0;
}

// The first appear tag the entry allows, best first: 393, 390, 392, then 391.
int32_t FirstAppearTag(const AppearParams* params, int32_t none) {
  const int32_t* const flags = params->record.typeChances;
  if (flags[3] != 0) {
    return 393;
  }
  if (flags[2] != 0) {
    return 390;
  }
  if (flags[1] != 0) {
    return 392;
  }
  return flags[0] != 0 ? 391 : none;
}

// The ruffian lists' functions the controller calls by name, defined below.
void meDoSomethingAfterEntering(Lists* lists, Node* node);
Node* meCreateRuffianNode(Lists* lists, int32_t tag, int32_t kind);
void meRemoveFromTrappedHelperList(Lists* lists, avatar::avatarInst_s* helper);
int32_t meCanEnterGarden(Lists* lists, int32_t kind);
uint32_t meGetFreeingHelperJuiceProperties(const Node* node);
void meSetupBribeAbility(Node* node);
int32_t meShouldRuffianGetScared(Lists* lists, Node* node);
int32_t meGetActivityToPerform(Lists* lists, int32_t tag, int32_t kind);
void meUpdateTrampleAvatarsOnAvatarRemove(Lists* lists, avatar::avatarInst_s* avatar);
Node* meInitiateRuffianGetScaredOrParalysed(Lists* lists, avatar::avatarInst_s* avatar);
void meReleaseRuffians(Lists* lists);
void meReactToShovelHit(Lists* lists, Node* node, int32_t hits);
int32_t meShouldRuffianLeaveAfterShovelHit(Lists* lists, Node* node, int32_t hits);

// meGetSize(sizeInfo): an instance and its parameters (848 and 840 bytes on the guest).
void meGetSize(obj::objSizeInfo_s* sizeInfo) {
  SetClassSizes<Inst, Params>(sizeInfo);
}
DETIP_NATIVE(sub_823F6EA8, meGetSize);

}  // namespace

// Defined below, outside the unnamed namespaces: the vision cards' ruffian switches call them too (ui_xui_pinata.cpp).
void meSendKindOneRuffiansAway(Lists* lists, uint32_t withPester);
void meAddRuffianToBeCreated(Lists* lists, int32_t tag, int32_t kind);

// The ruffians controller the game remembers (0x83DBDC30).
Ptr<entitySceneControlPinataRuffiansInst_s>& entitySceneControlPinataRuffiansController() {
  static Ptr<entitySceneControlPinataRuffiansInst_s> controller = nullptr;
  return controller;
}

// entitySceneControlPinataRuffiansGetPester(lists): Professor Pester's avatar (the first ruffian of tag 403 in the
// garden), when he is active; null for none.
avatar::avatarInst_s* entitySceneControlPinataRuffiansGetPester(entitySceneControlPinataRuffianLists_s* lists) {
  if (lists == nullptr || lists->runtime.professorIsActive == 0) {
    return nullptr;
  }
  if (Controller(lists) == nullptr) {
    return nullptr;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr; node = NextOf(node)) {
    if (TagOf(node->actor) == kTagProfessorPester) {
      return node->actor;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_823F6F48, entitySceneControlPinataRuffiansGetPester);

// entitySceneControlPinataRuffiansGetNumRuffiansInRegion(lists, kind, region): how many ruffians are in a region (0
// for any; compared with the nodes' kind) of a kind (0 for any; 3 for the ones in the garden or entering, behaviour
// 3; else 1 plus the flag of being at the gate).
int32_t entitySceneControlPinataRuffiansGetNumRuffiansInRegion(entitySceneControlPinataRuffianLists_s* lists, int32_t kind, int32_t region) {
  int32_t count = 0;
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    if (ruffian->type != region && region != 0) {
      continue;
    }
    int32_t ruffianKind;
    if (BodyFlag(ruffian->actor, kFlagInGarden) != 0) {
      ruffianKind = 3;
    } else {
      ruffianKind = (BodyFlag(ruffian->actor, kFlagAtGate) != 0 ? 1 : 0) + 1;
    }
    if (kind == ruffianKind || kind == 0 || (kind == 3 && ruffian->currentBehaviourState == kBehaviourEnter)) {
      ++count;
    }
  }
  return count;
}
DETIP_NATIVE(sub_823F6FA8, entitySceneControlPinataRuffiansGetNumRuffiansInRegion);

// entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar): the node of a ruffian avatar (tags 390 to 393 and
// 403) in the garden's list, or null.
entitySceneControlPinataRuffianNode_s* entitySceneControlPinataRuffiansGetRuffianNode(entitySceneControlPinataRuffianLists_s* lists, avatar::avatarInst_s* avatar) {
  const int32_t type = TagOf(avatar);
  if (!(type >= kTagRuffianFirst && type <= kTagRuffianLast) && type != kTagProfessorPester) {
    return nullptr;
  }
  if (Controller(lists) == nullptr) {
    return nullptr;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr; node = NextOf(node)) {
    if (node->actor.get() == avatar) {
      return node;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_823F7040, entitySceneControlPinataRuffiansGetRuffianNode);

// entitySceneControlPinataRuffiansGetRuffianType(avatar): the kind of a ruffian avatar of the garden scene's ruffians
// (the first app scene of id 1). The node must exist; with no garden scene the original reads the garden through
// address 0.
int32_t entitySceneControlPinataRuffiansGetRuffianType(avatar::avatarInst_s* avatar) {
  Lists* const lists = SceneRuffians(app::appSceneGetSceneById(1));
  return entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar)->type;
}
DETIP_NATIVE(sub_823F7098, entitySceneControlPinataRuffiansGetRuffianType);

namespace {

// meInstDestruct(inst): the appear table destructed and the ruffians controller forgotten.
void meInstDestruct(Inst* inst) {
  ds::dsList2Destruct(&inst->appearTable);
  entitySceneControlPinataRuffiansController() = nullptr;
}
DETIP_NATIVE(sub_823F78D8, meInstDestruct);

// meSendFreeingHelperRuffianToNextTrappedHelper(lists, node): the ruffian takes the first trapped helper as its
// target, goes to free it (behaviour 6), and the helper leaves the trapped list.
void meSendFreeingHelperRuffianToNextTrappedHelper(Lists* lists, Node* node) {
  auto* const first = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(Controller(lists)->listTrappedHelpers.base.get());
  node->targetHelper = *first;
  entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourFreeHelper);
  ds::dsList2RemoveBlock(&Controller(lists)->listTrappedHelpers, first);
}
DETIP_NATIVE(sub_823F9790, meSendFreeingHelperRuffianToNextTrappedHelper);

// meDoSomethingAfterEntering(lists, node): what a ruffian does once in the garden, by its kind: a random one goes to
// the garden behaviour (4), a first appear one performs its activity (5), and a freeing one frees the next trapped
// helper, or leaves (9) when none is trapped. (The original's tail calls leave the callee's r3 for DoSomething to
// pass on; natively nothing is returned.)
void meDoSomethingAfterEntering(Lists* lists, Node* node) {
  const int32_t type = node->type;
  if (type == kRuffianKindRandom) {
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourInGarden);
    return;
  }
  if (type == kRuffianKindFreeingHelper) {
    const Inst* const first = Controller(lists);
    if (first->listTrappedHelpers.top.get() != first->listTrappedHelpers.base.get()) {
      meSendFreeingHelperRuffianToNextTrappedHelper(lists, node);
      return;
    }
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
    return;
  }
  if (type == kRuffianKindFirstAppear) {
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourPerformActivity);
  }
}
DETIP_NATIVE(sub_823F9D58, meDoSomethingAfterEntering);

}  // namespace

// entitySceneControlPinataRuffiansIncrementScarerPropCount(): on the host, outside just for fun, one scarer prop more
// in the garden, and the random ruffians (not Professor Pester) leave.
void entitySceneControlPinataRuffiansIncrementScarerPropCount() {
  if (live::liveSessionInstIsClient(0) != 0 || player::playerInstGetJustForFunFlag() != 0) {
    return;
  }
  Lists* const lists = GameRuffians();
  Inst* const first = Controller(lists);
  ++first->numSwordsInGarden;
  meSendKindOneRuffiansAway(lists, 0);
}
DETIP_NATIVE(sub_823FB658, entitySceneControlPinataRuffiansIncrementScarerPropCount);

// entitySceneControlPinataRuffiansDecrementScarerPropCount(): on the host, outside just for fun, one scarer prop less
// (never below 0).
void entitySceneControlPinataRuffiansDecrementScarerPropCount() {
  if (live::liveSessionInstIsClient(0) != 0 || player::playerInstGetJustForFunFlag() != 0) {
    return;
  }
  Inst* const first = Controller(GameRuffians());
  if (first == nullptr) {
    return;
  }
  const int32_t count = first->numSwordsInGarden;
  if (count > 0) {
    first->numSwordsInGarden = count - 1;
  }
}
DETIP_NATIVE(sub_823FB6B8, entitySceneControlPinataRuffiansDecrementScarerPropCount);

// entitySceneControlPinataRuffiansWorkspace_Serialise(stream, workspace): the workspace (28 bytes on the guest):
// runtime, under the node type stage 1 passes (4294941786).
int32_t entitySceneControlPinataRuffiansWorkspace_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffianLists_s* workspace) {
  constexpr uint32_t kNodeRuntime = 4294941786u;
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataRuffianLists_s));
  serialise::RWStructure(stream, &workspace->runtime, "runtime", kNodeRuntime, 1, entitySceneControlPinataRuffiansInstRuntime_Serialise);
  return 1;
}
DETIP_NATIVE(sub_823FCE90, entitySceneControlPinataRuffiansWorkspace_Serialise);

// entitySceneControlPinataRuffiansGetCanRuffianBeBribed(avatar): a ruffian of the active scene's garden can be
// bribed while it is bribable and in the garden behaviour, and no fight holds it. An avatar that is no ruffian is
// asked for its bribe ability (21) for the host's player. No ruffians: 0.
int32_t entitySceneControlPinataRuffiansGetCanRuffianBeBribed(avatar::avatarInst_s* avatar) {
  constexpr uint32_t kAbilityBribe = 21;
  Lists* const lists = SceneRuffians(app::appSceneGetActiveScene());
  if (lists == nullptr) {
    return 0;
  }
  Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar);
  if (node == nullptr) {
    player::playerInst_s* const host = player::playerMainGetHost();
    return support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityBribe, 0, host);
  }
  if (node->canBeBribed == 0 || node->currentBehaviourState != kBehaviourInGarden) {
    return 0;
  }
  return !IsFighting(node->actor) ? 1 : 0;
}
DETIP_NATIVE(sub_823F7100, entitySceneControlPinataRuffiansGetCanRuffianBeBribed);

// entitySceneControlPinataRuffiansGetRuffiansInRange(lists, range, position, [unused], list): the avatars of the
// ruffians in the garden within range of the position (a NaN distance counts), put in a new list. 0 without
// ruffians, else 1.
int32_t entitySceneControlPinataRuffiansGetRuffiansInRange(entitySceneControlPinataRuffianLists_s* lists, float range, const ml::mlVec* position, [[maybe_unused]] uint32_t unused, ds::dsList2_s* list) {
  if (lists == nullptr || Controller(lists) == nullptr) {
    return 0;
  }
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 0, 0);
  list->allocSize = 8;
  const float rangeSqr = range * range;
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    avatar::avatarInst_s* const avatar = ruffian->actor;
    if (BodyFlag(avatar, kFlagInGarden) == 0) {
      continue;
    }
    const float distanceSqr = avatar::avatarPosGetDistanceToPointSqr(avatar, position);
    if (!(distanceSqr > rangeSqr)) {
      ds::dsList2InsertAndSetBlock(list, &ruffian->actor);
    }
  }
  return 1;
}
DETIP_NATIVE(sub_823F71D0, entitySceneControlPinataRuffiansGetRuffiansInRange);

// entitySceneControlPinataRuffiansGetTrampleAvatar(ruffian, avatar): the avatar goes in the ruffian's trampled list
// for 30 seconds unless it is in it already. (The original returns what it leaves in r3, which no caller reads.)
void entitySceneControlPinataRuffiansGetTrampleAvatar(avatar::avatarInst_s* ruffian, avatar::avatarInst_s* avatar) {
  Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(GameRuffians(), ruffian);
  ds::dsList2_s* const trampled = &node->trampleAvatarsList;
  auto* const end = reinterpret_cast<Trample*>(trampled->top.get());
  for (auto* block = reinterpret_cast<Trample*>(trampled->base.get()); block < end; ++block) {
    if (block->avatar.get() == avatar) {
      return;
    }
  }
  auto* const block = static_cast<Trample*>(ds::dsList2Insert(trampled));
  block->avatar = avatar;
  block->hasAttemptedSmash = 0;
  block->expireTimer = kTrampleSeconds;
}
DETIP_NATIVE(sub_823F7298, entitySceneControlPinataRuffiansGetTrampleAvatar);

namespace {

// meUpdateTrampleAvatarsOnAvatarRemove(lists, avatar): an avatar leaving the scene is taken out of every ruffian's
// trampled list (the dsList2RemoveBlock the original inlines).
void meUpdateTrampleAvatarsOnAvatarRemove(Lists* lists, avatar::avatarInst_s* avatar) {
  if (Controller(lists) == nullptr) {
    return;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    ds::dsList2_s* const trampled = &ruffian->trampleAvatarsList;
    auto* const end = reinterpret_cast<Trample*>(trampled->top.get());
    auto* block = reinterpret_cast<Trample*>(trampled->base.get());
    while (block < end && block->avatar.get() != avatar) {
      ++block;
    }
    if (block >= end) {
      continue;
    }
    List2RemoveBlock(trampled, block);
  }
}
DETIP_NATIVE(sub_823F7320, meUpdateTrampleAvatarsOnAvatarRemove);

// meSendFirstAppearRuffianGameEvent(tag): Professor Pester's (403) line about the first ruffian of a tag to appear.
// Returns the line's game event.
uint32_t meSendFirstAppearRuffianGameEvent(int32_t tag) {
  constexpr uint32_t kNone = 0xFFFFFFFFu;
  uint32_t line = 153;
  switch (tag) {
    case 390:
      line = 155;
      break;
    case 391:
      line = 153;
      break;
    case 392:
      line = 154;
      break;
    case 393:
      line = 156;
      break;
    case 403:
      line = 148;
      break;
    default:
      break;
  }
  return game::gameEventSendCharacterFromTableEx(static_cast<uint32_t>(kTagProfessorPester), line, kNone, 0, 0, 0, 0, 0, nullptr, 0, 0, 0, 0, kNone, 0, kNone);
}
DETIP_NATIVE(sub_823F7638, meSendFirstAppearRuffianGameEvent);

void meTickRuffians(Lists* lists, garden::gardenMain_s* garden);
void meTickWaterOnPathCheck(Lists* lists, garden::gardenMain_s* garden);
void meTickRuffiansWaitingToBeCreated(Lists* lists, garden::gardenMain_s* garden);
void meTickRandomAppearRuffians(Lists* lists, garden::gardenMain_s* garden);
void meTickFreeHelperRuffians(Lists* lists, garden::gardenMain_s* garden);
void meTickFirstAppearRuffians(Lists* lists, garden::gardenMain_s* garden);

// meInstTick(inst): with a player to play for, the ruffians of the scene's garden tick: the ruffians, the water on
// their paths, the ones waiting to come, the random visits, the helper freers and the first visits. (The original
// ends without the scene controller's tick.)
void meInstTick(Inst* inst) {
  if (player::playerInstGetCurrentPlayer() == nullptr) {
    return;
  }
  garden::gardenMain_s* const garden = ControllerGarden(&inst->base);
  Lists* const lists = garden::gardenMainGetRuffians(garden);
  meTickRuffians(lists, garden);
  meTickWaterOnPathCheck(lists, garden);
  meTickRuffiansWaitingToBeCreated(lists, garden);
  meTickRandomAppearRuffians(lists, garden);
  meTickFreeHelperRuffians(lists, garden);
  meTickFirstAppearRuffians(lists, garden);
  cheats::cheatsRuffiansTicked(lists);  // native only: the cheat No Pesters (game/cheats)
}
DETIP_NATIVE(sub_823F85D0, meInstTick);

// meInitiateRuffianGetScaredOrParalysed(lists, avatar): the node of a ruffian avatar no fight holds; one held by the
// current fight (as either fighter or the one that left last) ends it (mode 19) first. Null for none.
Node* meInitiateRuffianGetScaredOrParalysed(Lists* lists, avatar::avatarInst_s* avatar) {
  constexpr uint32_t kFightEndMode = 19;
  for (Node* node = FirstRuffian(lists); node != nullptr; node = NextOf(node)) {
    if (node->actor.get() != avatar) {
      continue;
    }
    if (!IsFighting(avatar)) {
      return node;
    }
    scene::sceneControlObjInst_s* const fight = support::supportPinataSceneGetFightController();
    if (fight == nullptr) {
      continue;
    }
    const auto* const fight2 = reinterpret_cast<const entitySceneControlPinataFight2Inst_s*>(fight);
    if (avatar == fight2->fighter[0].actor || avatar == fight2->fighter[1].actor || avatar == fight2->loser) {
      entitySceneControlPinataFight2SetMode(reinterpret_cast<entitySceneControlPinataFight2Inst_s*>(support::supportPinataSceneGetFightController()), kFightEndMode);
      return node;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_823F8690, meInitiateRuffianGetScaredOrParalysed);

}  // namespace

// meAddRuffianToBeCreated(lists, tag, kind): a ruffian of a tag and kind queued at the end of the waiting list, unless
// scarer props are out (Professor Pester still comes) or more of the kind wait than it may have.
void meAddRuffianToBeCreated(Lists* lists, int32_t tag, int32_t kind) {
  Inst* const first = Controller(lists);
  if (first == nullptr) {
    return;
  }
  if (tag == kTagProfessorPester && cheats::cheatsNoPesters()) {  // native only: the cheat No Pesters (game/cheats)
    return;
  }
  if (ScarerPropsOut(first) && tag != kTagProfessorPester) {
    return;
  }
  int32_t most = 0;
  if (kind == kRuffianKindRandom) {
    most = first->maxNumRandomRuffians;
  } else if (kind == kRuffianKindFreeingHelper) {
    most = first->maxNumFreeingHelperRuffians;
  } else if (kind == kRuffianKindFirstAppear) {
    most = first->maxNumFirstAppearRuffians;
  }
  const int32_t waiting = CountOfKind(FirstWaiting(lists), kind);
  if (waiting > most) {
    return;
  }
  Node* const node = meCreateRuffianNode(lists, tag, kind);
  ds::dsLinkedListNode_s* last = &Controller(lists)->listRuffiansToBeCreated_sentinel;
  while (last->nextPtr != nullptr) {
    last = last->nextPtr;
  }
  last->nextPtr = &node->listNode;
  node->listNode.prevPtr = last;
  node->listNode.nextPtr = nullptr;
}
DETIP_NATIVE(sub_823F8748, meAddRuffianToBeCreated);

namespace {

// meCreateRandomRuffians(lists, [unused], params, withRuffians, created): by the entry's chances (rolls of 1 to 99),
// Professor Pester is queued when he is not active and none waits, and, when asked, the ruffians the entry gives
// (created set to 1).
void meCreateRandomRuffians(Lists* lists, [[maybe_unused]] garden::gardenMain_s* unused, const AppearParams* params, uint32_t withRuffians, uint32_t* created) {
  *created = 0;
  if (RandomRoll() <= params->record.pesterChance) {
    // Retail quirk: without lists the waiting list is read through address 0; natively nothing waits then.
    if (lists == nullptr || lists->runtime.professorIsActive == 0) {
      int32_t pesters = 0;
      const Node* waiting = lists != nullptr ? FirstWaiting(lists) : nullptr;
      for (const Node* node = waiting; node != nullptr; node = NextOf(node)) {
        if (node->tag == kTagProfessorPester) {
          ++pesters;
        }
      }
      if (pesters <= 0) {
        meAddRuffianToBeCreated(lists, kTagProfessorPester, kRuffianKindRandom);
      }
    }
  }
  if (withRuffians == 0) {
    return;
  }
  if (RandomRoll() > params->record.ruffianChance) {
    return;
  }
  int32_t count = static_cast<int32_t>(entitySceneControlPinataRuffiansAppearTableGetNumberOfRuffiansToAppear(params));
  *created = 1;
  while (count > 0) {
    const int32_t tag = entitySceneControlPinataRuffiansAppearTableGetTypeOfRuffiansToAppear(params);
    meAddRuffianToBeCreated(lists, tag, kRuffianKindRandom);
    --count;
  }
}
DETIP_NATIVE(sub_823F8838, meCreateRandomRuffians);

// meReleaseRuffians(lists): the nodes of the ruffians in the garden and of the ones waiting to come freed.
void meReleaseRuffians(Lists* lists) {
  ReleaseRuffianNodes(FirstRuffian(lists));
  ReleaseRuffianNodes(FirstWaiting(lists));
}
DETIP_NATIVE(sub_823F8C08, meReleaseRuffians);

// meCreateRuffianNode(lists, tag, kind): a new node (cleared) of a ruffian of a tag and kind, with the tag's activity
// count, the controller's two durations and an empty trampled list.
Node* meCreateRuffianNode(Lists* lists, int32_t tag, int32_t kind) {
  const int32_t activities = PerTag(Controller(lists)->tagSettings.numActivities, tag);
  auto* const node = static_cast<Node*>(gl::glMemAllocCleared(sizeof(Node)));
  node->tag = tag;
  node->type = kind;
  node->waitToEnterTime = Controller(lists)->durationOfWaitOutsideGarden;
  node->isEnteringGarden = 1;
  node->targetHelper = nullptr;
  node->numActivitiesToPerform = activities;
  node->wanderInGardenTime = Controller(lists)->durationOfPeacefulWandering;
  ds::dsList2ConstructX(&node->trampleAvatarsList, static_cast<int32_t>(sizeof(Trample)), 4, 0);
  return node;
}
DETIP_NATIVE(sub_823FABB8, meCreateRuffianNode);

// meRemoveFromTrappedHelperList(lists, helper): the helper is no longer trapped, and the ruffians sent to free it
// leave. Retail quirk: without lists the ruffians are read through address 0; natively there are none then.
void meRemoveFromTrappedHelperList(Lists* lists, avatar::avatarInst_s* helper) {
  if (lists == nullptr) {
    return;
  }
  Inst* const first = Controller(lists);
  ds::dsList2_s* const trapped = &first->listTrappedHelpers;
  auto* const end = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(trapped->top.get());
  for (auto* entry = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(trapped->base.get()); entry < end; ++entry) {
    if (entry->get() == helper) {
      ds::dsList2RemoveBlock(trapped, entry);
      break;
    }
  }
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    if (ruffian->type == kRuffianKindFreeingHelper && ruffian->targetHelper.get() == helper) {
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(ruffian, kBehaviourLeave);
      ruffian->targetHelper = nullptr;
    }
  }
}
DETIP_NATIVE(sub_823FACD0, meRemoveFromTrappedHelperList);

// meCanEnterGarden(lists, kind): whether one more ruffian of a kind may enter: fewer of the kind (any kind for 0) are
// in the garden or entering than the kind may have. 0 for other kinds.
int32_t meCanEnterGarden(Lists* lists, int32_t kind) {
  Inst* const first = Controller(lists);
  int32_t count = 0;
  for (Node* node = NodeOf(first->listRuffians_sentinel.nextPtr); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    if (ruffian->type != kind && kind != 0) {
      continue;
    }
    if (BodyFlag(ruffian->actor, kFlagInGarden) != 0 || ruffian->currentBehaviourState == kBehaviourEnter) {
      ++count;
    }
  }
  if (kind == kRuffianKindRandom) {
    return count < first->maxNumRandomRuffiansInGarden ? 1 : 0;
  }
  if (kind == kRuffianKindFreeingHelper) {
    return count < first->maxNumFreeingHelperRuffiansInGarden ? 1 : 0;
  }
  if (kind == kRuffianKindFirstAppear) {
    return count < first->maxNumFirstAppearRuffiansInGarden ? 1 : 0;
  }
  return 0;
}
DETIP_NATIVE(sub_823FAED0, meCanEnterGarden);

// meGetVerifiedNextRuffianTag(lists, tag, previous): the tag, unless its minion number is more than one above the
// previous best's (1 for none): then the tag after the current best: 1 to 391, 391 to 392, 392 to 390, 390 to 393,
// 393 stays, and 1 for any other.
int32_t meGetVerifiedNextRuffianTag(Lists* lists, int32_t tag, int32_t previous) {
  const int32_t number = support::supportPinataTagGetRuffianMinionTypeNumber(tag);
  const int32_t previousNumber = previous == 1 ? 0 : support::supportPinataTagGetRuffianMinionTypeNumber(previous);
  if (number <= previousNumber + 1) {
    return tag;
  }
  switch (lists->runtime.currentBestRuffian) {
    case 1:
      return 391;
    case 390:
      return 393;
    case 391:
      return 392;
    case 392:
      return 390;
    case 393:
      return 393;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_823FAF88, meGetVerifiedNextRuffianTag);

// meCheckProximityToOtherRuffians(lists, position): whether the position is clear of every ruffian by a random range
// between the controller's two. 1 when clear.
int32_t meCheckProximityToOtherRuffians(Lists* lists, const ml::mlVec* position) {
  const uint32_t seed = NextRandomSeed();
  const Inst* const first = Controller(lists);
  const float low = first->minProximityWhenCreating;
  const float span = first->maxProximityWhenCreating - low;
  const float range = low + span * RandomUnit(seed);
  const float rangeSqr = range * range;
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    ml::mlVec pos;
    avatar::avatarPosGet(ruffian->actor, &pos);
    const float distanceSqr = DistanceSq(*position, pos);
    if (distanceSqr < rangeSqr) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_823FB078, meCheckProximityToOtherRuffians);

// meGetFreeingHelperJuiceProperties(node): the juice property of the helper a ruffian frees, by the helper's tag; 0
// for none.
uint32_t meGetFreeingHelperJuiceProperties(const Node* node) {
  const avatar::avatarInst_s* const helper = node->targetHelper;
  if (helper == nullptr) {
    return 0;
  }
  switch (TagOf(helper)) {
    case 382:
      return 0x1000;
    case 386:
      return 0x2000;
    case 388:
      return 0x400;
    case 389:
      return 0x80000;
    case 394:
      return 0x800;
    case 397:
      return 0x4000;
    case 398:
      return 0x8000;
    case 399:
      return 0x10000;
    case 401:
      return 0x20000;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_823FB190, meGetFreeingHelperJuiceProperties);

}  // namespace

// sub_823FB720(lists, withPester) (name proposed: meSendKindOneRuffiansAway): the random ruffians in the garden
// (Professor Pester too when asked) not going home, scared or leaving already (behaviours 7 to 9) and not fighting
// leave.
void meSendKindOneRuffiansAway(Lists* lists, uint32_t withPester) {
  if (Controller(lists) == nullptr) {
    return;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    if (ruffian->type != kRuffianKindRandom) {
      continue;
    }
    if (withPester == 0 && ruffian->tag == kTagProfessorPester) {
      continue;
    }
    avatar::avatarInst_s* const avatar = ruffian->actor;
    // Retail quirk: a node not found reads its behaviour through address 0; natively 0 then.
    const Node* const found = entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar);
    const int32_t state = found != nullptr ? found->currentBehaviourState : 0;
    if (state >= kBehaviourGoHome && state <= kBehaviourLeave) {
      continue;
    }
    if (support::supportPinataMsg_Send_IsActorFighting(avatar) == 0) {
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(ruffian, kBehaviourLeave);
    }
  }
}
DETIP_NATIVE(sub_823FB720, meSendKindOneRuffiansAway);

// entitySceneControlPinataRuffiansInstRuntime_Serialise(stream, runtime): the runtime (24 bytes on the guest):
// daysTilNextPossibleRuffianMinionVisit, currentBestRuffian, hasJustLoaded, professorIsActive, waitingForCutscene. A
// read stream clears the cutscene's handle.
int32_t entitySceneControlPinataRuffiansInstRuntime_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffiansInstRuntime_s* runtime) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataRuffiansInstRuntime_s));
  RWFloat(stream, &runtime->daysTilNextPossibleRuffianMinionVisit, "daysTilNextPossibleRuffianMinionVisit");
  RWTagLeaveSuccess(stream, &runtime->currentBestRuffian, "currentBestRuffian");
  RWBool(stream, &runtime->hasJustLoaded, "hasJustLoaded");
  RWBool(stream, &runtime->professorIsActive, "professorIsActive");
  RWBool(stream, &runtime->waitingForCutscene, "waitingForCutscene");
  if (stream->streamType == kStreamRead) {
    runtime->cutsceneHandle = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_823FC510, entitySceneControlPinataRuffiansInstRuntime_Serialise);

// sub_823FC6F0(stream, block) (name proposed: entitySceneControlPinataRuffiansTrampleAvatar_Serialise): a trampled
// avatar's block (12 bytes on the guest): avatar, expireTimer, hasAttemptedSmash.
int32_t entitySceneControlPinataRuffiansTrampleAvatar_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffiansTrampleAvatar_s* block) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataRuffiansTrampleAvatar_s));
  RWPointer(stream, &block->avatar, "avatar");
  RWFloat(stream, &block->expireTimer, "expireTimer");
  RWBool(stream, &block->hasAttemptedSmash, "hasAttemptedSmash");
  return 1;
}
DETIP_NATIVE(sub_823FC6F0, entitySceneControlPinataRuffiansTrampleAvatar_Serialise);

// entitySceneControlPinataRuffiansNode_Serialise(stream, node): the node (116 bytes on the guest): listNode, actor,
// uniqueId, type, tag, targetHelper, trampleAvatarsList, wanderInGardenTime, waitToEnterTime, tryToEnterTime,
// numActivitiesToPerform, isEnteringGarden, canBeBribed, hasBeenBribedEnoughToLeave, currentBehaviourState,
// previousBehaviourState, scareWp, hasBeenIntoScared, isGoingToCauseMischief, floatIconProperties, hasBeenWhacked,
// controllerIsNull.
int32_t entitySceneControlPinataRuffiansNode_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataRuffianNode_s* node) {
  using namespace serialise;
  constexpr uint32_t kNodeLinkedListNode = 1003;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(entitySceneControlPinataRuffianNode_s));
  RWStructure(stream, &node->listNode, "listNode", kNodeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  RWPointer(stream, &node->actor, "actor");
  RWShort(stream, &node->uniqueId, "uniqueId");
  RWIntLeaveSuccess(stream, &node->type, "type");
  RWTagLeaveSuccess(stream, &node->tag, "tag");
  RWPointer(stream, &node->targetHelper, "targetHelper");
  ds::dsList2_s* const trampled = &node->trampleAvatarsList;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, trampled, static_cast<int32_t>(sizeof(Trample)), "trampleAvatarsList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, trampled, block)) {
    entitySceneControlPinataRuffiansTrampleAvatar_Serialise(stream, reinterpret_cast<Trample*>(block));
  }
  RWFloat(stream, &node->wanderInGardenTime, "wanderInGardenTime");
  RWFloat(stream, &node->waitToEnterTime, "waitToEnterTime");
  RWFloat(stream, &node->tryToEnterTime, "tryToEnterTime");
  RWInt(stream, &node->numActivitiesToPerform, "numActivitiesToPerform");
  RWBool(stream, &node->isEnteringGarden, "isEnteringGarden");
  RWBool(stream, &node->canBeBribed, "canBeBribed");
  RWBool(stream, &node->hasBeenBribedEnoughToLeave, "hasBeenBribedEnoughToLeave");
  RWIntLeaveSuccess(stream, &node->currentBehaviourState, "currentBehaviourState");
  RWIntLeaveSuccess(stream, &node->previousBehaviourState, "previousBehaviourState");
  RWStructure(stream, &node->scareWp, "scareWp", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  RWBool(stream, &node->hasBeenIntoScared, "hasBeenIntoScared");
  RWBool(stream, &node->isGoingToCauseMischief, "isGoingToCauseMischief");
  RWInt(stream, &node->floatIconProperties, "floatIconProperties");
  RWBool(stream, &node->hasBeenWhacked, "hasBeenWhacked");
  RWBool(stream, &node->controllerIsNull, "controllerIsNull");
  return 1;
}
DETIP_NATIVE(sub_823FC800, entitySceneControlPinataRuffiansNode_Serialise);

namespace {

// meTickRandomAppearRuffians(lists, garden): once a first ruffian has visited, on each day the garden's clock passes
// the controller's hour, random ruffians may come by the current entry: none while the visit countdown runs or
// scarer props are out. When some came the countdown starts at the entry's days; while it runs it counts a day down
// whenever no random ruffian is in the garden.
void meTickRandomAppearRuffians(Lists* lists, garden::gardenMain_s* garden) {
  if (lists->runtime.currentBestRuffian == 1) {
    return;
  }
  Inst* const first = Controller(lists);
  if (support::supportPinataTimeGetJustPassedTime(garden::gardenMainGetClockState(garden), first->appearTime) == 0) {
    return;
  }
  uint32_t created = 0;
  const AppearParams* const params = AppearParamsOrNone(entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(&first->appearTable));
  const bool countdownDone = lists->runtime.daysTilNextPossibleRuffianMinionVisit == 0.0f;
  const uint32_t withRuffians = countdownDone && !ScarerPropsOut(first) ? 1u : 0u;
  meCreateRandomRuffians(lists, garden, params, withRuffians, &created);
  const float countdown = lists->runtime.daysTilNextPossibleRuffianMinionVisit;
  if (countdown == 0.0f) {
    if (created != 0) {
      lists->runtime.daysTilNextPossibleRuffianMinionVisit = static_cast<float>(params->record.countdownDays);
    }
    return;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr; node = NextOf(node)) {
    if (node->type == kRuffianKindRandom) {
      return;
    }
  }
  lists->runtime.daysTilNextPossibleRuffianMinionVisit = countdown - 1.0f;
}
DETIP_NATIVE(sub_823F8D18, meTickRandomAppearRuffians);

// meTickWaterOnPathCheck(lists, [unused]): a ruffian in the garden standing on a surface it prefers whose water state
// (the body's surface, or the surface overriding it) differs from the one its mind last saw stops: it keeps its
// position, waits until it stands and coughs up soil (two goals at the head of its mind).
void meTickWaterOnPathCheck(Lists* lists, [[maybe_unused]] garden::gardenMain_s* garden) {
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    avatar::avatarInst_s* const avatar = ruffian->actor;
    app::appScene_s* const scene = avatar->scene;
    if (BodyFlag(avatar, kFlagInGarden) == 0) {
      continue;
    }
    ml::mlVec pos;
    int32_t closest = 0;
    avatar::avatarPosGet(avatar, &pos);
    astar::aStarDataPPGetClosestNodeToPosition(app::appSceneGetAStarData(scene), &pos, &closest);
    actor::actorMindInst_s* const mind = MindOf(ruffian->actor);
    avatar::avatarInst_s* const owner = mind->actor;
    if (support::supportPinataActorIsOnSurfaceWithPreference(owner, 1) == 0) {
      continue;
    }
    const actor::actorBodySurface_s& surface = BodyOf(owner)->_surface;
    const uint32_t wanted = reinterpret_cast<const entity::entityMindPinataAnimalInst_s*>(mind)->previousSurface;
    const uint32_t water = surface.override.counter != 0 ? surface.override.type : surface.type;
    if (wanted == water) {
      continue;
    }
    avatar::avatarInst_s* const stopped = ruffian->actor;
    auto* const stoppedBody = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(BodyOf(stopped));
    actor::actorMindInst_s* const stoppedMind = MindOf(stopped);
    stoppedBody->targetPosition = pos;
    AddWaitUntilStanding(actor::actorMindGoalAddToHead(stoppedMind, kGoalWaitForFlag));
    SetTransition(actor::actorMindGoalAddToHead(stoppedMind, kGoalTransition), "supportPinataActorStateTransition_CoughUpSoil");
  }
}
DETIP_NATIVE(sub_823F97F0, meTickWaterOnPathCheck);

// meShouldRuffianLeaveWithoutPerformingActivities(lists, node): a roll of 0 to 99 below the controller's chance for
// the ruffian's tag.
int32_t meShouldRuffianLeaveWithoutPerformingActivities(Lists* lists, Node* node) {
  const int32_t roll = RandomPercent();
  return roll < PerTag(Controller(lists)->tagSettings.leaveWithoutActivitiesChance, TagOf(node->actor)) ? 1 : 0;
}
DETIP_NATIVE(sub_823F9FE8, meShouldRuffianLeaveWithoutPerformingActivities);

// meShouldRuffianGetScared(lists, node): a roll of 0 to 99 below the controller's chance for the ruffian's tag.
int32_t meShouldRuffianGetScared(Lists* lists, Node* node) {
  const int32_t roll = RandomPercent();
  return roll < PerTag(Controller(lists)->tagSettings.scareChance, TagOf(node->actor)) ? 1 : 0;
}
DETIP_NATIVE(sub_823FA3B0, meShouldRuffianGetScared);

// meGetActivityToPerform(lists, tag, kind): the strategy a ruffian performs next: Professor Pester always 1197;
// others roll 1 to 99 against the controller's chances for the kind and minion number (1195 up to the second, 1066
// up to the first more, 1198 up to the third more, else 1066). Retail quirk: another kind reads its chances through
// address 0; natively they read as 0.
int32_t meGetActivityToPerform(Lists* lists, int32_t tag, int32_t kind) {
  if (tag == kTagProfessorPester) {
    return kStrategyPester;
  }
  const int32_t roll = RandomRoll();
  const uint32_t index = static_cast<uint32_t>(support::supportPinataTagGetRuffianMinionTypeNumber(tag) - 1);
  const entitySceneControlPinataRuffiansActivityChances_s& entry = Controller(lists)->activityChances[index];
  static constexpr int32_t kNoChances[3] = {};
  const int32_t* chances = kNoChances;
  if (kind == kRuffianKindRandom) {
    chances = entry.random;
  } else if (kind == kRuffianKindFreeingHelper) {
    chances = entry.freeingHelper;
  } else if (kind == kRuffianKindFirstAppear) {
    chances = entry.firstAppear;
  }
  int32_t limit = chances[1];
  if (roll <= limit) {
    return kStrategyFirstActivity;
  }
  limit += chances[0];
  if (roll <= limit) {
    return kStrategyDoActivity;
  }
  limit += chances[2];
  return roll <= limit ? kStrategyFight : kStrategyDoActivity;
}
DETIP_NATIVE(sub_823FAD78, meGetActivityToPerform);

// meTickFreeHelperRuffians(lists, [unused]): the helpers no longer trapped leave the trapped list (the
// dsList2RemoveBlock the original inlines, its end kept in a register). Then each freeing ruffian of the garden in a
// scene: one freeing a helper no longer trapped leaves (9); one going home (7) takes the first trapped helper and
// goes to free it (6).
void meTickFreeHelperRuffians(Lists* lists, [[maybe_unused]] garden::gardenMain_s* garden) {
  using Entry = Ptr<avatar::avatarInst_s>;
  auto* entry = reinterpret_cast<Entry*>(Controller(lists)->listTrappedHelpers.base.get());
  auto* end = reinterpret_cast<Entry*>(Controller(lists)->listTrappedHelpers.top.get());
  while (entry < end) {
    if (!HelperStillTrapped(*entry)) {
      List2RemoveBlock(&Controller(lists)->listTrappedHelpers, entry);
      --entry;
      --end;
    }
    ++entry;
  }
  for (Node* node = FirstRuffian(lists); node != nullptr;) {
    Node* const ruffian = node;
    node = NextOf(node);
    if (ruffian->actor->scene == nullptr || ruffian->type != kRuffianKindFreeingHelper) {
      continue;
    }
    const int32_t state = ruffian->currentBehaviourState;
    if (state == kBehaviourFreeHelper) {
      if (!HelperStillTrapped(ruffian->targetHelper)) {
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(ruffian, kBehaviourLeave);
        ruffian->targetHelper = nullptr;
      }
    } else if (state == kBehaviourGoHome) {
      ds::dsList2_s* const trapped = &Controller(lists)->listTrappedHelpers;
      if (trapped->top.get() == trapped->base.get()) {
        continue;
      }
      auto* const first = reinterpret_cast<Entry*>(trapped->base.get());
      ruffian->targetHelper = *first;
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(ruffian, kBehaviourFreeHelper);
      ds::dsList2RemoveBlock(&Controller(lists)->listTrappedHelpers, first);
    }
  }
}
DETIP_NATIVE(sub_823F8E48, meTickFreeHelperRuffians);

// meTickFirstAppearRuffians(lists, garden): the best ruffian the current entry allows (393, 390, 392 then 391) visits
// for the first time once its minion number is above the best one's so far and its requirements are met. The random
// ruffians in the garden (not Professor Pester) leave first; it comes as a first appear one only when scarer props
// are not out (Professor Pester comes anyway), no random or first appear ruffian is in the garden and no first
// appear one waits.
void meTickFirstAppearRuffians(Lists* lists, garden::gardenMain_s* garden) {
  const AppearParams* const params = AppearParamsOrNone(entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(&Controller(lists)->appearTable));
  const int32_t tag = FirstAppearTag(params, 1);
  int32_t number = 0;
  if (tag != 1) {
    number = support::supportPinataTagGetRuffianMinionTypeNumber(tag);
  }
  const int32_t best = lists->runtime.currentBestRuffian;
  const int32_t bestNumber = best >= kTagRuffianFirst && best <= kTagRuffianLast ? support::supportPinataTagGetRuffianMinionTypeNumber(best) : 0;
  if (number <= bestNumber) {
    return;
  }
  if (!(tag >= kTagRuffianFirst && tag <= kTagRuffianLast) && tag != kTagProfessorPester) {
    return;
  }
  if (requirements::requirementsMetFromTag(garden, tag, 0, nullptr, nullptr) == 0) {
    return;
  }
  bool comes = true;
  meSendKindOneRuffiansAway(lists, 0);
  Inst* const first = Controller(lists);
  if (ScarerPropsOut(first) && tag != kTagProfessorPester) {
    comes = false;
  }
  if (CountOfKind(FirstRuffian(lists), kRuffianKindRandom) != 0) {
    comes = false;
  }
  if (CountOfKind(FirstRuffian(lists), kRuffianKindFirstAppear) != 0) {
    comes = false;
  }
  if (CountOfKind(FirstWaiting(lists), kRuffianKindFirstAppear) != 0 || !comes) {
    return;
  }
  const int32_t next = meGetVerifiedNextRuffianTag(lists, tag, lists->runtime.currentBestRuffian);
  meAddRuffianToBeCreated(lists, next, kRuffianKindFirstAppear);
}
DETIP_NATIVE(sub_823F9000, meTickFirstAppearRuffians);

// meReactToShovelHit(lists, node, hits): a ruffian hit by the shovel (unless its body's reacting flag is up) waits
// until it stands, then shakes its fist, or laughs when a roll of 0 to 99 below the controller's chance for the hit
// count says so or it is going home (behaviour 7); Rufus (393) always shakes his fist. It turns to face the camera,
// its reacting flag held meanwhile. One in the garden behaviour wanders 5 seconds more. Retail quirk: another hit
// count reads its chance through address 0; natively 0.
void meReactToShovelHit(Lists* lists, Node* node, int32_t hits) {
  const int32_t roll = RandomPercent();
  avatar::avatarInst_s* const avatar = node->actor;
  actor::actorBodyInst_s* const body = BodyOf(avatar);
  actor::actorMindInst_s* const mind = MindOf(avatar);
  if ((body->_flag.bitArray.base[kBodyFlagReacting / 8] & (1u << (kBodyFlagReacting % 8))) != 0) {
    return;
  }
  ml::mlVec camera;
  cam::camMainGetPos(&camera);
  const uint32_t index = static_cast<uint32_t>(hits - 1);
  const int32_t chance = index <= 5 ? Controller(lists)->laughAfterShovelHitChance[index] : 0;
  support::supportActorMindGoalAdd_WaitForFlagX(mind, kBodyFlagReacting, 0);  // r6 (1) is left over
  AddWaitUntilStanding(actor::actorMindGoalAddToHead(MindOf(node->actor), kGoalWaitForFlag));
  actor::actorMindGoal_s* transition = nullptr;
  const char* name = "supportPinataActorStateTransition_ShakeFist";
  if (!(roll < chance) && node->currentBehaviourState != kBehaviourGoHome) {
    transition = actor::actorMindGoalAddToHead(mind, kGoalTransition);
  } else {
    avatar::avatarInst_s* const hit = node->actor;
    const bool rufus = TagOf(hit) == kTagFistShakingRuffian;
    transition = actor::actorMindGoalAddToHead(MindOf(hit), kGoalTransition);
    if (!rufus) {
      name = "supportPinataActorStateTransition_Laugh";
    }
  }
  SetTransition(transition, name);
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 1);
  support::supportActorMindGoalAdd_WaitForFlagX(MindOf(node->actor), kBodyFlagReacting, 1);  // r6 (1) is left over
  if (node->currentBehaviourState == kBehaviourInGarden) {
    node->wanderInGardenTime = kFiveSeconds;
  }
}
DETIP_NATIVE(sub_823F9DB8, meReactToShovelHit);

// meShouldRuffianLeaveAfterShovelHit(lists, node, hits): a roll of 0 to 99 up to the controller's chance for the hit
// count and the ruffian's tag. Retail quirk: another hit count reads its chance through address 0; natively 0.
int32_t meShouldRuffianLeaveAfterShovelHit(Lists* lists, Node* node, int32_t hits) {
  const int32_t roll = RandomPercent();
  const uint32_t index = static_cast<uint32_t>(hits - 1);
  const int32_t slot = TagSlot(TagOf(node->actor));
  int32_t chance = 0;
  if (slot >= 0 && index <= 5) {
    chance = Controller(lists)->leaveAfterShovelHitChance[index][slot];
  }
  return roll <= chance ? 1 : 0;
}
DETIP_NATIVE(sub_823FA138, meShouldRuffianLeaveAfterShovelHit);

// rex_ai_meSetupBribeAbility(node): whether the ruffian can be bribed now (bribable, in the garden behaviour, no
// fight holding it) set up on its avatar: the action query message (296) for interface action 3, then the action
// (the bribe ability 21, or none), the bribe ability itself and the interface override sent to the other boxes.
void meSetupBribeAbility(Node* node) {
  constexpr uint32_t kInterfaceAction = 3;
  constexpr uint32_t kAbilityBribe = 21;
  avatar::avatarInst_s* const avatar = node->actor;
  uint32_t canBribe = 0;
  if (node->canBeBribed != 0 && node->currentBehaviourState == kBehaviourInGarden) {
    canBribe = !IsFighting(avatar) ? 1u : 0u;
  }
  uint32_t action[4] = {};
  RuffiansMsgActionQuery_s msg{};
  obj::objMsgInit(&msg.header, kMsgActionQuery);
  msg.slot = 1;
  msg.group = kInterfaceAction;
  msg.action = action;
  msg.unknown_10 = 0;
  actor::SendMsg(avatar, &msg.header);
  action[3] = 1;
  action[0] = canBribe != 0 ? kAbilityBribe : 0u;
  support::supportPinataMsg_Send_ActionModify(avatar, kInterfaceAction, 1, action);
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBribe, canBribe);
  action::actionNetSyncSendOverrideInterfaceAction(avatar, kInterfaceAction, kAbilityBribe, canBribe);
}
DETIP_NATIVE(sub_823FA2D0, meSetupBribeAbility);

// meInstConstruct(inst, params, isSerialising): no ruffians when their tag (14) is not usable or in just for fun mode
// (0). Else the appear table from the params, the controller's settings (the visit hour turned from hours to a share
// of the day), an empty trapped helper list (unless serialising), the chance tables, the visit countdown cleared, and
// the controller remembered. 1 on success.
int32_t meInstConstruct(Inst* inst, const Params* params, int32_t isSerialising) {
  constexpr int32_t kTagRuffians = 14;
  constexpr float kHoursToDay = std::bit_cast<float>(0x3D2AAAABu);  // 0x821612BC: 1/24
  if (support::supportPinataTagIsUsable(kTagRuffians) == 0) {
    return 0;
  }
  if (player::playerInstGetJustForFunFlag() != 0) {
    return 0;
  }
  Lists* const lists = GameRuffians();
  entitySceneControlPinataRuffiansAppearTableInit(params->appearTableAid, &inst->appearTable);
  inst->appearTime = params->appearTime * kHoursToDay;
  inst->minProximityWhenCreating = params->minProximityWhenCreating;
  inst->maxProximityWhenCreating = params->maxProximityWhenCreating;
  inst->durationOfPeacefulWandering = params->durationOfPeacefulWandering;
  inst->maxNumFirstAppearRuffians = params->maxNumFirstAppearRuffians;
  inst->maxNumRandomRuffians = params->maxNumRandomRuffians;
  inst->maxNumFreeingHelperRuffians = params->maxNumFreeingHelperRuffians;
  inst->maxNumFirstAppearRuffiansInGarden = params->maxNumFirstAppearRuffiansInGarden;
  inst->maxNumRandomRuffiansInGarden = params->maxNumRandomRuffiansInGarden;
  inst->maxNumFreeingHelperRuffiansInGarden = params->maxNumFreeingHelperRuffiansInGarden;
  inst->vandaliseTargetRange = params->vandaliseTargetRange;
  inst->numSwordsInGarden = 0;
  inst->coughUpDirtRadius = params->coughUpDirtRadius;
  if (isSerialising == 0) {
    ds::dsList2ConstructX(&inst->listTrappedHelpers, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), 5, 0);
  }
  std::memcpy(&inst->tagSettings, &params->tagSettings, sizeof(inst->tagSettings));
  std::memcpy(inst->leaveAfterShovelHitChance, params->leaveAfterShovelHitChance, sizeof(inst->leaveAfterShovelHitChance));
  std::memcpy(inst->laughAfterShovelHitChance, params->laughAfterShovelHitChance, sizeof(inst->laughAfterShovelHitChance));
  std::memcpy(inst->activityChances, params->activityChances, sizeof(inst->activityChances));
  lists->runtime.daysTilNextPossibleRuffianMinionVisit = 0.0f;
  entitySceneControlPinataRuffiansController() = inst;
  return 1;
}
DETIP_NATIVE(sub_823F7720, meInstConstruct);

// sub_823FB7C0(node) (name proposed: meTickTrampleAvatars): the trampled avatars' timers (those not at 0) count down by
// the ruffian's step and the ones run out leave the list (the dsList2RemoveBlock the original inlines, its end kept in
// a register). When the first one left has not been smashed yet, the ruffian walks up to it: it waits to stand, kicks
// (or punches, by the sign of a random seed), waits to stand again, pops its state and turns to the avatar's position
// within 5 seconds, behind a stand quickly goal linked in after its current one. The avatar counts as smashed and its
// timer is held to 10 seconds at most.
void meTickTrampleAvatars(Node* node) {
  ds::dsList2_s* const trampled = &node->trampleAvatarsList;
  auto* end = reinterpret_cast<Trample*>(trampled->top.get());
  for (auto* block = reinterpret_cast<Trample*>(trampled->base.get()); block < end; ++block) {
    if (std::bit_cast<uint32_t>(block->expireTimer) == 0) {
      continue;
    }
    const avatar::avatarInst_s* const avatar = node->actor;
    const float left = block->expireTimer - avatar->_timer.secs;
    block->expireTimer = std::max(left, 0.0f);
    if (block->expireTimer != 0.0f) {
      continue;
    }
    List2RemoveBlock(trampled, block);
    --end;
    --block;
  }
  if (trampled->top.get() == trampled->base.get()) {
    return;
  }
  auto* const target = reinterpret_cast<Trample*>(trampled->base.get());
  if (target->hasAttemptedSmash != 0) {
    return;
  }
  const bool kick = static_cast<int32_t>(NextRandomSeed()) > 0;
  actor::actorMindInst_s* const mind = MindOf(node->actor);
  ml::mlVec pos;
  avatar::avatarPosGet(target->avatar, &pos);
  AddWaitUntilStanding(actor::actorMindGoalAddToHead(mind, kGoalWaitForFlag));
  SetTransition(actor::actorMindGoalAddToHead(mind, kGoalTransition), kick ? "supportPinataActorStateTransition_DestroyKick" : "supportPinataActorStateTransition_DestroyPunch");
  AddWaitUntilStanding(actor::actorMindGoalAddToHead(mind, kGoalWaitForFlag));
  SetTransition(actor::actorMindGoalAddToHead(mind, kGoalTransition), "supportPinataActorStateTransition_PopState");
  auto* const turn = reinterpret_cast<actor::actorMindGoal_TurnToFacePoint_s*>(actor::actorMindGoalAddToHead(mind, kGoalTurnToFacePoint));
  turn->extra.tolerance = kFiveSeconds;
  turn->extra.targetPosition = pos;
  actor::actorMindGoal_s* const after = actor::meAllocateAndInitialiseGoal(kGoalAfterSmash);
  ds::dsLinkedListNode_s* const current = mind->_goal.current;
  ds::dsLinkedListNode_s* const next = current->nextPtr;
  current->nextPtr = &after->link;
  after->link.prevPtr = current;
  after->link.nextPtr = next;
  if (next != nullptr) {
    next->prevPtr = &after->link;
  }
  mind->_goal.current = &after->link;
  const float timer = target->expireTimer;
  target->hasAttemptedSmash = 1;
  target->expireTimer = std::min(timer, kTenSeconds);
}
DETIP_NATIVE(sub_823FB7C0, meTickTrampleAvatars);

}  // namespace

// entitySceneControlPinataRuffiansDoSomething(strategy): what a ruffian's selector strategy does next, by its node's
// behaviour; an animal of a garden without ruffians does what any pinata does. A ruffian performing its activity (5)
// has one activity fewer to perform and its whacked mark cleared first. Waiting outside (0) waits on (strategy 1052,
// its urgency 2) until it is in the garden or at the gate; wandering (1) enters when it may (3, else 1 again);
// entering (3) does what it came for once in the garden (else tries again, 2); in the garden (4) it does its activity
// (1235), held when that fails while it is held (11); performing, held and 13 wander again with activities left (4),
// else leave (9); freeing (6) frees its helper (1193) or leaves once the helper is free; scared (8) goes home (7).
// Strategy 1141 waits afterwards. (The original returns what it leaves in r3; natively nothing.) A node not found is
// read through address 0 by the original; natively only the wait afterwards is done then.
void entitySceneControlPinataRuffiansDoSomething(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const avatar = strategy->_strategy.actor;
  Lists* const lists = SceneRuffians(avatar->scene);
  if (lists == nullptr || Controller(lists) == nullptr) {
    entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
    return;
  }
  Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar);
  if (node != nullptr) {
    if (node->currentBehaviourState == kBehaviourPerformActivity) {
      Lists* const gardenLists = GameRuffians();
      if (gardenLists != nullptr) {
        Node* const own = entitySceneControlPinataRuffiansGetRuffianNode(gardenLists, node->actor);
        const int32_t activities = own->numActivitiesToPerform;
        if (activities > 0) {
          own->numActivitiesToPerform = activities - 1;
        }
        own->hasBeenWhacked = 0;
      }
    }
    switch (node->currentBehaviourState) {
      case kBehaviourWaitOutside:
        if (BodyFlag(node->actor, kFlagInGarden) == 0 && BodyFlag(node->actor, kFlagAtGate) == 0) {
          PinataBodyOf(node->actor)->urgency = kTwoSeconds;
          SelectorTryToDo(strategy, kStrategyWaitOutside);
          break;
        }
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, meCanEnterGarden(lists, node->type) != 0 ? kBehaviourEnter : kBehaviourWander);
        break;
      case kBehaviourWander:
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, meCanEnterGarden(lists, node->type) != 0 ? kBehaviourEnter : kBehaviourWander);
        break;
      case kBehaviourEnter:
        if (BodyFlag(avatar, kFlagInGarden) != 0) {
          meDoSomethingAfterEntering(lists, node);
        } else {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourTryToEnter);
        }
        break;
      case kBehaviourInGarden:
        if (SelectorTryToDo(strategy, kStrategyWander) == 0 && BodyFlag(node->actor, kFlagHeld) != 0) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourParalysed);
        }
        break;
      case kBehaviourPerformActivity:
      case kBehaviourParalysed:
      case 13:
        if (node->numActivitiesToPerform != 0) {
          node->wanderInGardenTime = Controller(lists)->durationOfPeacefulWandering;
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourInGarden);
        } else {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        }
        break;
      case kBehaviourFreeHelper: {
        avatar::avatarInst_s* const helper = node->targetHelper;
        if (helper == nullptr) {
          break;
        }
        if (BodyFlag(helper, kFlagHeld) != 0) {
          SelectorTryToDo(strategy, kStrategyFreeHelper);
        } else {
          node->targetHelper = nullptr;
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        }
        break;
      }
      case kBehaviourScared:
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourGoHome);
        break;
      default:
        break;
    }
  }
  if (static_cast<int32_t>(strategy->_strategy.strategyId) == kStrategyWait) {
    entityStrategyPinataSelectorGotoWait(strategy, &strategy->_selector);
  }
}
DETIP_NATIVE(sub_823F73D8, entitySceneControlPinataRuffiansDoSomething);

// entitySceneControlPinataRuffiansGetActiveKinds(ruffians) (native only, read inline by the fight's meRuffianAfterFight):
// the five words of the tag settings at +0x194 (tagSettings.unknown_8C, one per ruffian kind: 391, 392, 390, 393 and
// 403), nonzero for a kind that follows up a fight it won. Only tested against zero, so the order of their bytes (the
// loader copies them as they are in the asset) does not matter.
const uint32_t* entitySceneControlPinataRuffiansGetActiveKinds(const scene::sceneControlObjInst_s* ruffians) {
  return reinterpret_cast<const uint32_t*>(reinterpret_cast<const Inst*>(ruffians)->tagSettings.unknown_8C);
}

namespace {

// rex_meCreateRuffianActor(lists, node): the ruffian of a node made in the active scene's garden: the spawn hubs of
// its tag's entry point asset (each one unlocked by its auto player stat 29, or always for kind 1 and in just for fun
// mode) are marked usable, an unused spawn point among them taken, and when no ruffian is too close there the avatar
// is made there under a budget exception, its journal entry unlocked, its bribe ability set up and the spawn point's
// target handle copied to its strategy. Professor Pester makes him active. 1 when the node has its avatar.
int32_t meCreateRuffianActor(Lists* lists, Node* node) {
  constexpr uint32_t kStatEntryPointUnlocked = 29;
  constexpr uint32_t kMaskSize = 256;
  Ptr<ds::dsHandleUnit_s> handle = nullptr;
  uint8_t aid[obj::kAidSize] = {};
  ml::mlVec pos{};
  int32_t spawnPoint = 0;
  uint8_t usable[kMaskSize];
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  const int32_t tag = node->tag;
  garden::gardenMain_s* const garden = SceneGarden(scene);
  garden::meFindEntryPointAsset(aid, tag);
  const auto* const data = static_cast<const garden::gardenEntryPointAsset_s*>(asset::assetManOpen_821D1CD0(aid));
  if (data != nullptr) {
    gl::glMemClear1(usable, 0, kMaskSize);
    for (const garden::gardenEntryPointEntry_s& entry : data->entries) {
      bool unlocked = entry.stat == garden::kEntryPointOpen || player::playerInstGetJustForFunFlag() != 0;
      if (!unlocked) {
        player::playerInst_s* player = player::playerInstGetLocalPlayer();
        if (player::playerInstGetTutorialFlag() != 0 && player::playerInstGetTutorialPlayer() != nullptr) {
          player = player::playerInstGetTutorialPlayer();
        }
        unlocked = support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatEntryPointUnlocked, entry.stat, player) != 0;
      }
      if (unlocked && entry.markerId < kMaskSize) {
        usable[entry.markerId] = 1;
      }
    }
    asset::assetManCloseData(data);
    if (garden::gardenWayPointsGetUnusedSpawnPoint(garden, usable, &pos, &spawnPoint, 1, tag, &handle) != 0 && meCheckProximityToOtherRuffians(lists, &pos) != 0) {
      const ml::mlRot_s rotationNone{};  // 0x8211A2EC
      garden::gardenBudgetSetException(node->tag, 2);
      node->actor = spawn::spawn_supportPinataCreateGeneralEx(scene, &pos, &rotationNone, node->tag, 0u, 0, 1.0f, 1.0f);
      garden::gardenBudgetSetException(1, 46);
      support::supportPinataMsg_Send_JournalEntryUnlock(node->tag);
      Strategy* const strategy = StrategyOf(node->actor);
      node->canBeBribed = 1;
      meSetupBribeAbility(node);
      node->hasBeenBribedEnoughToLeave = 0;
      scene::scenePinataTargetGroupHandleCopy(scene::scenePinataGetTargetGroups(app::appSceneGetPinata(scene)), &handle, &strategy->_approachGarden.handle);
      if (node->tag == kTagProfessorPester) {
        lists->runtime.professorIsActive = 1;
      }
    }
  }
  return node->actor != nullptr ? 1 : 0;
}
DETIP_NATIVE(rex_meCreateRuffianActor_823F89E0, meCreateRuffianActor);

// meTickRuffiansWaitingToBeCreated(lists, [unused]): while a first appear line plays nothing comes until it has been
// viewed. Each waiting ruffian: one while scarer props are out (all but Professor Pester), a freeing one while one is
// in the garden and a first appear one while one is there are dropped. The others come when fewer of their kind are
// in the garden than may wait, they are unlocked (auto player stat 21; Professor Pester only when no line plays) and
// their avatar could be made: they move to the garden's list, start waiting outside (strategy 1052, body state 59,
// urgency 2), a random one decides whether it leaves without its activities, a freeing one takes its helper's juice
// property and a first appear one becomes the best ruffian so far. One still locked, or Professor Pester while
// blocked, plays its first appear line instead.
void meTickRuffiansWaitingToBeCreated(Lists* lists, [[maybe_unused]] garden::gardenMain_s* garden) {
  constexpr uint32_t kStatUnlocked = 21;
  constexpr uint32_t kWaitOutsideState = 59;
  if (lists->runtime.waitingForCutscene != 0) {
    const uint32_t line = lists->runtime.cutsceneHandle;
    if (line != 0 && line != 0xFFFFFFFFu && ui::uiGameAlertCheckViewed(line) == 0) {
      return;
    }
  }
  Node* node = FirstWaiting(lists);
  if (node == nullptr) {
    return;
  }
  while (node != nullptr) {
    Node* const ruffian = node;
    node = NextOf(node);
    const int32_t kind = ruffian->type;
    const bool pester = ruffian->tag == kTagProfessorPester;
    const bool banned = ScarerPropsOut(Controller(lists)) && !pester;
    bool drop = false;
    bool blocked = false;
    if (kind == kRuffianKindRandom) {
      drop = banned;
    } else if (kind == kRuffianKindFreeingHelper) {
      // Counted as GetNumRuffiansInRegion(lists, 0, kind) does: by the nodes' kind.
      drop = entitySceneControlPinataRuffiansGetNumRuffiansInRegion(lists, 0, kRuffianKindFreeingHelper) != 0;
    } else if (kind == kRuffianKindFirstAppear) {
      blocked = entitySceneControlPinataRuffiansGetNumRuffiansInRegion(lists, 0, kRuffianKindFirstAppear) != 0;
      drop = banned || blocked;
    }
    if (drop) {
      if (ruffian->tag == kTagProfessorPester) {
        lists->runtime.professorIsActive = 0;
      }
      UnlinkNode(&ruffian->listNode);
      FreeRuffianNode(ruffian);
      continue;
    }
    if (lists->runtime.waitingForCutscene != 0 && kind != kRuffianKindFirstAppear && ruffian->tag != kTagProfessorPester) {
      continue;
    }
    const int32_t count = entitySceneControlPinataRuffiansGetNumRuffiansInRegion(lists, 0, kind);
    int32_t most = 0;
    if (kind == kRuffianKindRandom) {
      most = Controller(lists)->maxNumRandomRuffians;
    } else if (kind == kRuffianKindFreeingHelper) {
      most = Controller(lists)->maxNumFreeingHelperRuffians;
    } else if (kind == kRuffianKindFirstAppear) {
      most = Controller(lists)->maxNumFirstAppearRuffians;
    } else {
      continue;
    }
    if (count >= most) {
      continue;
    }
    blocked = false;
    if (ruffian->tag == kTagProfessorPester) {
      if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocked, kTagProfessorPester, player::playerInstGetCurrentPlayer()) == 0) {
        blocked = lists->runtime.waitingForCutscene == 0;
      }
    }
    bool playLine = blocked;
    if (ruffian->type == kRuffianKindFirstAppear) {
      const int32_t tag = ruffian->tag;
      if (support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocked, tag, player::playerInstGetCurrentPlayer()) == 0 && lists->runtime.waitingForCutscene == 0) {
        playLine = true;
      }
    }
    if (playLine) {
      lists->runtime.cutsceneHandle = meSendFirstAppearRuffianGameEvent(ruffian->tag);
      lists->runtime.waitingForCutscene = 1;
      continue;
    }
    if (meCreateRuffianActor(lists, ruffian) == 0) {
      continue;
    }
    UnlinkNode(&ruffian->listNode);
    ds::dsLinkedListNode_s* last = &Controller(lists)->listRuffians_sentinel;
    while (last->nextPtr != nullptr) {
      last = last->nextPtr;
    }
    last->nextPtr = &ruffian->listNode;
    ruffian->listNode.nextPtr = nullptr;
    ruffian->listNode.prevPtr = last;
    StrategyOf(ruffian->actor)->_strategy.initialStrategyId = kStrategyWaitOutside;
    BodyOf(ruffian->actor)->_state.initialStateId = kWaitOutsideState;
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(ruffian, kBehaviourWaitOutside);
    PinataBodyOf(ruffian->actor)->urgency = kTwoSeconds;
    const int32_t placedKind = ruffian->type;
    if (placedKind == kRuffianKindRandom) {
      if (ruffian->tag == kTagProfessorPester && lists->runtime.waitingForCutscene != 0) {
        lists->runtime.waitingForCutscene = 0;
      }
      ruffian->isGoingToCauseMischief = meShouldRuffianLeaveWithoutPerformingActivities(lists, ruffian) == 0 ? 1u : 0u;
    } else if (placedKind == kRuffianKindFreeingHelper) {
      const uint32_t properties = meGetFreeingHelperJuiceProperties(ruffian);
      ruffian->floatIconProperties = properties;
      pinatajuice::pinatajuiceSetProperties(pinatajuice::JuiceOf(ruffian->actor), properties);
    } else if (placedKind == kRuffianKindFirstAppear) {
      lists->runtime.waitingForCutscene = 0;
      lists->runtime.cutsceneHandle = 0;
      lists->runtime.currentBestRuffian = ruffian->tag;
    }
  }
}
DETIP_NATIVE(sub_823F9928, meTickRuffiansWaitingToBeCreated);

// meIsValidWanderingStrategy(avatar): whether the avatar's strategy is one a wandering ruffian may be in: 1000, 1058,
// 1141 or 1235.
int32_t meIsValidWanderingStrategy(avatar::avatarInst_s* avatar) {
  switch (static_cast<int32_t>(StrategyOf(avatar)->_strategy.strategyId)) {
    case kStrategyNone:
    case kStrategyWanderAlt:
    case kStrategyWait:
    case kStrategyWander:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_823FB268, meIsValidWanderingStrategy);

// meTickRuffians(lists, [unused]): each ruffian in the garden list: its trampled avatars tick, then its behaviour:
// wandering (1) enters once it may (3), leaving when its wait runs out; trying to enter (2) counts its wait down by
// the scene's step (under its try time it enters, at 0 it leaves); entering (3) once in the garden is a resident and
// does what it came for (a freeing one at the gate does it at once); in the garden (4) its bribe ability follows
// whether a fight holds it; outside the garden it goes back to 3, in an invalid strategy to 4 again, else when its
// wander time runs out it performs an activity (5) or leaves; performing (5) does something in strategy 1235; freeing
// (6) leaves once its helper is free; going home (7) runs (1223, then 1096 with its leaving flag set; a fight sends it
// to 11); scared (8) waits for strategy 1199 once (then leaves); leaving (9) goes home again (7) unless still on its
// way out; whacked (10) returns to its previous behaviour once its mind is idle; held (11) does something when free,
// leaves in 1096, else 1223; caught (12) is scared once 1096 or 1194 is done, and 1144 goes back to 4 or 9. Behaviours
// 1 to 4 leave first while scarer props are out (all but freeing ruffians and Professor Pester).
void meTickRuffians(Lists* lists, [[maybe_unused]] garden::gardenMain_s* garden) {
  for (Node* next = FirstRuffian(lists); next != nullptr;) {
    Node* const node = next;
    next = NextOf(next);
    avatar::avatarInst_s* const avatar = node->actor;
    Strategy* const strategy = StrategyOf(avatar);
    app::appScene_s* const scene = avatar->scene;
    scene::sceneTime_s* const timer = app::appSceneGetTime(scene);
    const int32_t strategyId = static_cast<int32_t>(strategy->_strategy.strategyId);
    int32_t where = 3;
    if (BodyFlag(avatar, kFlagInGarden) == 0) {
      where = (BodyFlag(avatar, kFlagAtGate) != 0 ? 1 : 0) + 1;
    }
    meTickTrampleAvatars(node);
    const auto mustLeave = [&] {
      return node->type != kRuffianKindFreeingHelper && ScarerPropsOut(Controller(lists)) && node->tag != kTagProfessorPester;
    };
    switch (node->currentBehaviourState) {
      case kBehaviourWander:
        if (mustLeave()) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        } else if (meCanEnterGarden(lists, node->type) != 0) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourEnter);
        } else if (scene::sceneTimerCountDown(timer, &node->waitToEnterTime) != 0) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        }
        break;
      case kBehaviourTryToEnter: {
        if (mustLeave()) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
          break;
        }
        const float step = SceneStepWhileRunning(scene);
        const float left = node->waitToEnterTime - step;
        node->waitToEnterTime = left;
        if (left <= 0.0f) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        } else if (!(left >= node->tryToEnterTime)) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourEnter);
        }
        break;
      }
      case kBehaviourEnter: {
        const int32_t kind = node->type;
        if (mustLeave()) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
          break;
        }
        avatar::avatarInst_s* const entering = node->actor;
        if (BodyFlag(entering, kFlagInGarden) != 0) {
          support::supportPinataMsg_Send_SetResident(entering, 1, 1);
          meDoSomethingAfterEntering(lists, node);
        } else if (BodyFlag(entering, kFlagAtGate) != 0 && kind == kRuffianKindFreeingHelper) {
          meDoSomethingAfterEntering(lists, node);
        }
        break;
      }
      case kBehaviourInGarden: {
        if (mustLeave()) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
          break;
        }
        avatar::avatarInst_s* wanderer = node->actor;
        const uint32_t noFight = !IsFighting(wanderer) ? 1u : 0u;
        if (node->controllerIsNull != noFight) {
          meSetupBribeAbility(node);
          wanderer = node->actor;
          node->controllerIsNull = !IsFighting(wanderer) ? 1u : 0u;
        }
        if (where != 3) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourEnter);
        } else if (meIsValidWanderingStrategy(wanderer) == 0) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourInGarden);
        } else if (BodyFlag(wanderer, kFlagNoWanderTimeout) == 0 && scene::sceneTimerCountDown(timer, &node->wanderInGardenTime) != 0) {
          node->wanderInGardenTime = Controller(lists)->durationOfPeacefulWandering;
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, node->isGoingToCauseMischief != 0 ? kBehaviourPerformActivity : kBehaviourLeave);
        }
        break;
      }
      case kBehaviourPerformActivity:
        if (strategyId == kStrategyWander) {
          entitySceneControlPinataRuffiansDoSomething(strategy);
        }
        break;
      case kBehaviourFreeHelper:
        if (!HelperStillTrapped(node->targetHelper)) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        }
        break;
      case kBehaviourGoHome: {
        avatar::avatarInst_s* const runner = node->actor;
        Strategy* const runnerStrategy = StrategyOf(runner);
        const int32_t id = static_cast<int32_t>(runnerStrategy->_strategy.strategyId);
        if (id == kStrategyGoHome || id == kStrategyParalysed) {
          break;
        }
        if (runnerStrategy->_controller != nullptr) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourParalysed);
          break;
        }
        if (BodyFlag(runner, kFlagHeld) != 0 && SelectorTryToDo(runnerStrategy, kStrategyParalysed) != 0) {
          break;
        }
        BodyFlag(node->actor, kFlagLeaving) = 1;
        Strategy* const fleeing = StrategyOf(node->actor);
        if (SelectorTryToDo(fleeing, kStrategyGoHome) != 0 && where != 3) {
          support::supportPinataMsg_Send_SetResident(node->actor, 0, 1);
        }
        break;
      }
      case kBehaviourScared:
        if (node->hasBeenIntoScared != 0) {
          if (strategyId != kStrategyScaredAway) {
            entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
          }
        } else if (strategyId == kStrategyScaredAway) {
          node->hasBeenIntoScared = 1;
        }
        break;
      case kBehaviourLeave: {
        entity::entityBodyPinataInst_s* const leaverBody = PinataBodyOf(node->actor);
        const ds::dsList2_s* const paths = &leaverBody->pathList;
        // Retail quirk: an empty path list reads its last step through address 0; natively that step reads as 0.
        const entityBodyPinataPath_s* const last = paths->top.get() != paths->base.get() ? reinterpret_cast<const entityBodyPinataPath_s*>(paths->top.get() - paths->blockSize) : nullptr;
        if (BodyFlag(node->actor, kFlagOnPath) != 0 && last != nullptr && last->isOccupied != 0 && last->currentNodeIdx != -1 && leaverBody->_pathMovement.nextNodeIdx == -1) {
          break;
        }
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourGoHome);
        break;
      }
      case kBehaviourWhacked: {
        avatar::avatarInst_s* const returning = node->actor;
        if (MindOf(returning)->_goal.sentinel.nextPtr == nullptr) {
          BodyFlag(returning, kFlagWhacked) = 0;
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, node->previousBehaviourState);
        }
        break;
      }
      case kBehaviourParalysed: {
        avatar::avatarInst_s* const held = node->actor;
        Strategy* const heldStrategy = StrategyOf(held);
        if (BodyFlag(held, kFlagHeld) == 0) {
          entitySceneControlPinataRuffiansDoSomething(heldStrategy);
          break;
        }
        const int32_t id = static_cast<int32_t>(heldStrategy->_strategy.strategyId);
        if (id == kStrategyGoHome) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
        } else if (id != kStrategyParalysed) {
          SelectorTryToDo(heldStrategy, kStrategyParalysed);
        }
        break;
      }
      case kBehaviourCaught:
        if (strategyId == kStrategyGoHome || strategyId == kStrategyCaught) {
          if (BodyFlag(node->actor, kFlagScaredDone) != 0) {
            entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourScared);
          }
        } else if (strategyId == kStrategyNapping) {
          avatar::avatarInst_s* const napper = node->actor;
          if (BodyFlag(napper, kFlagNapping) == 0) {
            entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, BodyFlag(napper, kFlagLeaving) != 0 ? kBehaviourLeave : kBehaviourInGarden);
          }
        } else {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourInGarden);
        }
        break;
      default:
        break;
    }
  }
}
DETIP_NATIVE(sub_823F9218, meTickRuffians);

// The surface costs of a wandering or entering ruffian: the boundary crossed or not, the garden's exterior crossed
// unless it may become a resident (an animal of tag class 0 or 2 with a body whose resident flag is clear).
void AdjustSurfaceCosts(avatar::avatarInst_s* avatar, uint32_t crossBoundary) {
  actor::actorMindInst_s* const mind = MindOf(avatar);
  avatar::avatarInst_s* const owner = mind->actor;
  const int32_t mode = static_cast<int32_t>(owner->_pinata.tagClass);
  uint32_t resident = 1;
  if (mode == 0 || mode == 2) {
    if (BodyOf(owner) != nullptr) {
      resident = BodyFlag(owner, kFlagWantResident);
    }
  }
  auto* const animalMind = reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind);
  entity::entityMindPinataAnimal_meAdjustSurfaceCosts(animalMind, animalMind->willCrossReluctantSurfaces, crossBoundary, resident == 0 ? 1u : 0u);
}

// The state taken back: the previous one is current again.
void RevertState(Node* node) {
  node->currentBehaviourState = node->previousBehaviourState;
}

// In the garden: it crosses reluctant surfaces and notes whether a fight holds it, and takes the wander strategy (a
// resident with its abilities set; its wander time from the controller the first time); failing that a held ruffian
// is paralysed, else the state reverts. Its keep flag is cleared meanwhile and put back as whether it was set.
void EnterInGarden(Node* node, avatar::avatarInst_s* avatar, Strategy* strategy, Lists* lists) {
  uint8_t& keep = BodyFlag(avatar, kFlagKeep);
  const uint8_t kept = keep;
  keep = 0;
  entity::entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMindOf(node->actor), 1);
  node->controllerIsNull = !IsFighting(node->actor) ? 1u : 0u;
  if (SelectorTryToDo(strategy, kStrategyWander) != 0) {
    support::supportPinataMsg_Send_SetResident(avatar, 1, 1);
    support::supportPinataMsg_Send_AbilityModify(avatar, 17, 1);
    support::supportPinataMsg_Send_AbilityModify(avatar, 3, 0);
    support::supportPinataMsg_Send_AbilityModify(avatar, 4, 1);
    support::supportPinataMsg_Send_AbilityModify(avatar, 19, 0);
    support::supportPinataMsg_Send_AbilityModify(avatar, 2, 1);
    if (node->wanderInGardenTime == 0.0f) {
      node->wanderInGardenTime = Controller(lists)->durationOfPeacefulWandering;
    }
  } else if (BodyFlag(node->actor, kFlagHeld) != 0) {
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourParalysed);
  } else {
    RevertState(node);
  }
  keep = kept != 0 ? 1 : 0;
}

// Performing an activity: Professor Pester with no dragon a hunter could fetch near the garden's centre stays in the
// garden. Otherwise the activity for its tag and kind is tried; a ruffian of tags 390 to 393 that cannot do it fights
// when the activity was its mischief and it is free to fight, or tries the mischief, else does something; any other
// leaves.
void PerformActivity(Node* node, Strategy* strategy, Lists* lists) {
  constexpr int32_t kTagDragon = 32;
  if (node->tag == kTagProfessorPester) {
    garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
    const ml::mlVec searchPos{};                  // 0x820EB760
    const scene::scenePinataSearchFlags_s filter{};  // 0x820DA08C
    avatar::avatarInst_s* const found = scene::scenePinataSearchFindClosestPinataTag(garden::gardenMainGetScene(garden), nullptr, &searchPos, kTagDragon, 0, nullptr, &filter, 0, 0.0f);
    if (found != nullptr && support::supportPinataMsg_Send_CanHunterFetchDragon(found) == 0) {
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourInGarden);
      return;
    }
  }
  const int32_t activity = meGetActivityToPerform(lists, TagOf(node->actor), node->type);
  if (SelectorTryToDo(strategy, activity) != 0) {
    return;
  }
  const int32_t tag = node->tag;
  if (tag < kTagRuffianFirst || tag > kTagRuffianLast) {
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
    return;
  }
  if (activity == kStrategyDoActivity) {
    if (support::supportPinataActorIsAvailableToFight(node->actor) != 0 && SelectorTryToDo(strategy, kStrategyFight) != 0) {
      return;
    }
  } else if (SelectorTryToDo(strategy, kStrategyDoActivity) != 0) {
    return;
  }
  entitySceneControlPinataRuffiansDoSomething(strategy);
}

// Going home: its icon's juice properties cleared; unless it is going home already or paralysed its goals are
// cleared, its leaving flag set and the go home strategy taken (one outside the garden stops being a resident), else
// the whacked strategy.
void GoHome(Node* node, avatar::avatarInst_s* avatar) {
  pinatajuice::pinatajuiceClearProperties(pinatajuice::JuiceOf(avatar), node->floatIconProperties);
  const int32_t running = static_cast<int32_t>(StrategyOf(node->actor)->_strategy.strategyId);
  if (running == kStrategyGoHome || running == kStrategyParalysed) {
    return;
  }
  actor::actorMindGoalListClear(MindOf(node->actor));
  BodyFlag(node->actor, kFlagLeaving) = 1;
  if (SelectorTryToDo(StrategyOf(node->actor), kStrategyGoHome) != 0) {
    avatar::avatarInst_s* const ruffian = node->actor;
    if (BodyFlag(ruffian, kFlagInGarden) == 0) {
      support::supportPinataMsg_Send_SetResident(ruffian, 0, 1);
    }
    return;
  }
  SelectorTryToDo(StrategyOf(node->actor), kStrategyWhacked);
}

// Whacked: its goals cleared, its whacked flag set and the whacked strategy taken when it can be; then, its goals
// cleared again, it turns to face where it was scared from and laughs (Rufus shakes his fist), standing.
void Whacked(Node* node, avatar::avatarInst_s* avatar) {
  actor::actorMindInst_s* const mind = MindOf(avatar);
  actor::actorMindGoalListClear(mind);
  BodyFlag(node->actor, kFlagWhacked) = 1;
  Strategy* const strategy = StrategyOf(node->actor);
  entityStrategyPinataSelectorEntry_s* entry = nullptr;
  if (meCanDo(strategy, kStrategyWhacked, &strategy->_selector, &entry) != 0) {
    SelectorTryToDo(StrategyOf(node->actor), kStrategyWhacked);
  }
  actor::actorMindGoalListClear(mind);
  const char* const transition = TagOf(node->actor) == kTagFistShakingRuffian ? "supportPinataActorStateTransition_ShakeFist" : "supportPinataActorStateTransition_Laugh";
  support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &node->scareWp, 0);
  SetTransition(actor::actorMindGoalAdd(mind, kGoalTransition), transition);
  AddWaitUntilStanding(actor::actorMindGoalAdd(mind, kGoalWaitForFlag));
}

}  // namespace

// entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, state): the ruffian's behaviour state set (the
// old one kept as the previous) and acted on: wandering, trying to enter and entering pick their surface costs and
// strategies, the garden makes it a resident, an activity, freeing a helper, going home, being scared, whacked,
// paralysed or blocked each take their strategy. A state whose strategy cannot start reverts. When the state changed
// its bribe ability is set up again. Always 1.
uint32_t entitySceneControlPinataRuffians_meSetCurrentBehaviourState(entitySceneControlPinataRuffianNode_s* node, int32_t state) {
  Lists* const lists = GameRuffians();
  avatar::avatarInst_s* const avatar = node->actor;
  Strategy* const strategy = StrategyOf(avatar);
  node->previousBehaviourState = node->currentBehaviourState;
  node->currentBehaviourState = state;
  switch (state) {
    case kBehaviourWander:
      AdjustSurfaceCosts(avatar, 0);
      BodyFlag(node->actor, kFlagHasDestination) = 0;
      if (SelectorTryToDo(strategy, kStrategyWander) == 0) {
        RevertState(node);
      }
      break;
    case kBehaviourTryToEnter:
      AdjustSurfaceCosts(avatar, 0);
      node->tryToEnterTime = node->waitToEnterTime - kFiveSeconds;
      if (SelectorTryToDo(strategy, kStrategyWander) == 0) {
        RevertState(node);
      } else {
        strategy->_selector.priorityNextStrategy = kStrategyEnterGarden;
      }
      break;
    case kBehaviourEnter:
      AdjustSurfaceCosts(avatar, 1);
      BodyFlag(node->actor, kFlagHasDestination) = 1;
      if (SelectorTryToDo(strategy, kStrategyEnterGarden) == 0) {
        RevertState(node);
      }
      break;
    case kBehaviourInGarden:
      EnterInGarden(node, avatar, strategy, lists);
      break;
    case kBehaviourPerformActivity:
      PerformActivity(node, strategy, lists);
      break;
    case kBehaviourFreeHelper: {
      pinatajuice::pinatajuiceClearProperties(pinatajuice::JuiceOf(avatar), node->floatIconProperties);
      const uint32_t properties = meGetFreeingHelperJuiceProperties(node);
      node->floatIconProperties = properties;
      pinatajuice::pinatajuiceSetProperties(pinatajuice::JuiceOf(node->actor), properties);
      SelectorTryToDo(strategy, kStrategyFreeHelper);
      break;
    }
    case kBehaviourGoHome:
      GoHome(node, avatar);
      break;
    case kBehaviourScared:
      node->hasBeenIntoScared = 0;
      actor::actorMindGoalListClear(MindOf(avatar));
      support::supportPinataMsg_Send_SetScared(node->actor, &node->scareWp, nullptr, 1, kTenSeconds);
      break;
    case kBehaviourWhacked:
      Whacked(node, avatar);
      break;
    case kBehaviourParalysed:
      SelectorTryToDo(StrategyOf(avatar), kStrategyParalysed);
      break;
    case kBehaviourBlocked:
      SelectorTryToDo(StrategyOf(avatar), kStrategyBlocked);
      break;
    default:
      break;
  }
  if (node->currentBehaviourState != node->previousBehaviourState) {
    meSetupBribeAbility(node);
  }
  return 1;
}
DETIP_NATIVE(sub_823FA500, entitySceneControlPinataRuffians_meSetCurrentBehaviourState);

namespace {

constexpr int32_t kTagClassHelper = 2;

// Message 160, an avatar removed: a ruffian's node leaves its list and is freed (Professor Pester's going also clears
// the professor's flag, after the beta's test scene probe); a trapped helper leaves the helpers' list; either way its
// trampled entries go.
void RemoveAvatarMsg(Inst* inst, RuffiansMsgAvatar_s* msg) {
  Lists* const lists = RuffianLists(inst);
  avatar::avatarInst_s* const avatar = msg->avatar;
  const int32_t tag = TagOf(avatar);
  if (support::supportPinataObjIsDecoy(avatar) != 0) {
    return;
  }
  if (tags::IsRuffianTag(tag)) {
    Node* const node = lists != nullptr ? entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar) : nullptr;
    if (node != nullptr) {
      UnlinkNode(&node->listNode);
      ds::dsList2Destruct(&node->trampleAvatarsList);
      gl::glMemFree(node);
      if (tag == kTagProfessorPester) {
        TestEnterExitScene();
        lists->runtime.professorIsActive = 0;
      }
    }
  } else if (support::supportPinataTagClassify(tag) == kTagClassHelper) {
    meRemoveFromTrappedHelperList(lists, avatar);
  }
  meUpdateTrampleAvatarsOnAvatarRemove(lists, avatar);
}

// Message 556, a bribe offered. A ruffian that cannot be given cash takes nothing and the message goes no further.
// Otherwise a bribe (an amount of 0 or more) of at least its tag's price makes it leave (bribed enough, 9); a smaller
// one makes it laugh at the camera, standing; either way the ui is told (message 661).
bool OfferBribe(Inst* inst, RuffiansMsgBribe_s* msg) {
  Lists* const lists = RuffianLists(inst);
  Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(lists, msg->avatar);
  if (support::supportPinataActorInteractionCanBeGivenCash(node->actor) == 0) {
    msg->taken = 0;
    return false;
  }
  if (msg->amount >= 0) {
    node->canBeBribed = 0;
    meSetupBribeAbility(node);
    const int32_t price = PerTag(Controller(lists)->tagSettings.bribePrice, TagOf(msg->avatar));
    if (!(msg->amount < price)) {
      node->hasBeenBribedEnoughToLeave = 1;
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourLeave);
    } else {
      ml::mlVec camera;
      cam::camMainGetPos(&camera);
      AddWaitUntilStanding(actor::actorMindGoalAddToHead(MindOf(node->actor), kGoalWaitForFlag));
      SetTransition(actor::actorMindGoalAddToHead(MindOf(node->actor), kGoalTransition), "supportPinataActorStateTransition_Laugh");
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(MindOf(node->actor), &camera, 1);
    }
    obj::objMsg_s released;
    obj::objMsgInit(&released, kMsgReleased);
    ui::uiSystemMessageHandler(&released);
  }
  msg->taken = 1;
  return true;
}

// Message 616, a helper trapped: unless it is a garden family helper or already trapped it joins the trapped helpers,
// and a freeing ruffian is queued, by the current entry: tag 393, 390, 392 or 391. Without lists the original reads
// the trapped list through address 0; natively nothing happens then.
void TrapHelper(Inst* inst, RuffiansMsgAvatar_s* msg) {
  avatar::avatarInst_s* const helper = msg->avatar;
  if (support::supportPinataTagIsGardenFamilyHelper(TagOf(helper)) != 0) {
    return;
  }
  Lists* const lists = RuffianLists(inst);
  if (lists == nullptr) {
    return;
  }
  Inst* const controller = Controller(lists);
  auto* const end = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(controller->listTrappedHelpers.top.get());
  for (auto* entry = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(controller->listTrappedHelpers.base.get()); entry < end; ++entry) {
    if (entry->get() == helper) {
      return;
    }
  }
  ds::dsList2InsertAndSetBlock(&Controller(lists)->listTrappedHelpers, &msg->avatar);
  const AppearParams* const params = AppearParamsOrNone(entitySceneControlPinataRuffiansAppearTableGetCurrentAppearParams(&Controller(lists)->appearTable));
  const int32_t tag = FirstAppearTag(params, 391);
  meAddRuffianToBeCreated(lists, tag, kRuffianKindFreeingHelper);
}

// Message 618, a shovel hit: a ruffian no fight holds and free to interact reacts to it; a first hit that makes it
// leave scares it (8) and rewards the player (action 8 for Professor Pester, else 10). Each hit marks it whacked.
void ShovelHit(Inst* inst, RuffiansMsgShovelHit_s* msg) {
  Lists* const lists = RuffianLists(inst);
  Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(lists, msg->avatar);
  avatar::avatarInst_s* const avatar = node->actor;
  if (IsFighting(avatar) || support::supportPinataMsg_Send_IsAvailableForInteraction(avatar) == 0) {
    return;
  }
  if (node->hasBeenWhacked != 0) {
    meReactToShovelHit(lists, node, msg->hits);
    return;
  }
  if (meShouldRuffianLeaveAfterShovelHit(lists, node, msg->hits) != 0) {
    entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourScared);
    const uint32_t action = node->tag == kTagProfessorPester ? 8u : 10u;
    support::supportPinataRewardPlayerForAction(action, msg->playerKey, msg->cursor, node->actor, 0);
  } else {
    meReactToShovelHit(lists, node, msg->hits);
  }
  node->hasBeenWhacked = 1;
}

// Message 558, a scare or a paralysing hit: unless the ruffian is going home, scared or leaving (7 to 9) or fighting,
// it runs from the position (8) when paralysed or when it should be scared, else it is whacked (10).
void Scare(Inst* inst, RuffiansMsgScare_s* msg) {
  Lists* const lists = RuffianLists(inst);
  Node* const node = meInitiateRuffianGetScaredOrParalysed(lists, msg->avatar);
  if (node == nullptr) {
    return;
  }
  avatar::avatarInst_s* const avatar = node->actor;
  const int32_t state = entitySceneControlPinataRuffiansGetRuffianNode(lists, avatar)->currentBehaviourState;
  if (state >= kBehaviourGoHome && state <= kBehaviourLeave) {
    return;
  }
  if (support::supportPinataMsg_Send_IsActorFighting(avatar) != 0) {
    return;
  }
  const bool scared = msg->paralyse != 0 || meShouldRuffianGetScared(lists, node) != 0;
  const ml::mlVec* const from = msg->from;
  node->scareWp = *from;
  entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, scared ? kBehaviourScared : kBehaviourWhacked);
}

// entitySceneControlPinataRuffians_meInstMessage(inst, msg): 160 an avatar removed, 163 the scene begins (the garden's
// ruffians reset to this controller), 167 the scene ends (the ruffians released, the trapped helpers forgotten), 173
// the controller made the garden's again, 253 a new avatar, 316 and 317 an avatar gone (its trampled entries), 321 a
// helper freed, 556 a bribe, 558 a scare, 559 a catch (strategy 1194, its result answered), 562 a ruffian stands
// still, 579 a nap (strategy 1144), 592 Professor Pester's goal position, 616 a helper trapped, 618 a shovel hit.
// Then the scene controller's own handler, except for a bribe a ruffian cannot take.
void entitySceneControlPinataRuffians_meInstMessage(Inst* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgAvatarRemoved:
      RemoveAvatarMsg(inst, AsMsg<RuffiansMsgAvatar_s>(msg));
      break;
    case kMsgSceneBegin: {
      Lists* const lists = RuffianLists(inst);
      lists->runtime.daysTilNextPossibleRuffianMinionVisit = 0.0f;
      lists->ruffiansControllerInst = inst;
      lists->runtime.currentBestRuffian = 1;
      lists->runtime.professorIsActive = 0;
      lists->runtime.waitingForCutscene = 0;
      break;
    }
    case kMsgSceneEnd: {
      Lists* const lists = RuffianLists(inst);
      meReleaseRuffians(lists);
      ds::dsList2Destruct(&Controller(lists)->listTrappedHelpers);
      lists->ruffiansControllerInst = nullptr;
      break;
    }
    case kMsgControllerReset: {
      Lists* const lists = RuffianLists(inst);
      if (lists->ruffiansControllerInst.get() != inst) {
        lists->ruffiansControllerInst = inst;
      }
      break;
    }
    case kMsgAvatarNew:
      support::supportPinataObjIsDecoy(AsMsg<RuffiansMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgYoink:
    case kMsgYoinkToo:
      meUpdateTrampleAvatarsOnAvatarRemove(RuffianLists(inst), AsMsg<RuffiansMsgAvatar_s>(msg)->avatar);
      break;
    case kMsgHelperFreed: {
      Lists* const lists = RuffianLists(inst);
      avatar::avatarInst_s* const helper = AsMsg<RuffiansMsgAvatar_s>(msg)->avatar;
      meUpdateTrampleAvatarsOnAvatarRemove(lists, helper);
      if (support::supportPinataTagClassify(TagOf(helper)) == kTagClassHelper) {
        meRemoveFromTrappedHelperList(lists, helper);
      }
      break;
    }
    case kMsgBribe:  // money given: a bribe for a ruffian only, a hired helper is paid by its own strategy
      if (tags::IsRuffianTag(TagOf(AsMsg<RuffiansMsgBribe_s>(msg)->avatar)) && !OfferBribe(inst, AsMsg<RuffiansMsgBribe_s>(msg))) {
        return;
      }
      break;
    case kMsgScare:
      Scare(inst, AsMsg<RuffiansMsgScare_s>(msg));
      break;
    case kMsgCatch: {
      auto* const catchMsg = AsMsg<RuffiansMsgResult_s>(msg);
      Node* const node = meInitiateRuffianGetScaredOrParalysed(RuffianLists(inst), catchMsg->avatar);
      if (node != nullptr) {
        const int32_t caught = SelectorTryToDo(StrategyOf(node->actor), kStrategyCaught);
        catchMsg->result = static_cast<uint32_t>(caught);
        if (caught != 0) {
          entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourCaught);
        }
      }
      break;
    }
    case kMsgStandStill: {
      avatar::avatarInst_s* const avatar = AsMsg<RuffiansMsgAvatar_s>(msg)->avatar;
      if (!tags::IsRuffianTag(TagOf(avatar))) {
        break;
      }
      Node* const node = entitySceneControlPinataRuffiansGetRuffianNode(RuffianLists(inst), avatar);
      auto* const stance = reinterpret_cast<actor::actorMindGoal_WaitForPinataBodyFlag_s*>(actor::actorMindGoalAddToHead(MindOf(node->actor), kGoalWaitForBodyFlag));
      stance->extra.flag = 115;
      stance->extra.value = 0;
      SetTransition(actor::actorMindGoalAddToHead(MindOf(node->actor), kGoalTransition), "supportPinataActorStateTransition_Stand");
      break;
    }
    case kMsgNap: {
      Node* const node = meInitiateRuffianGetScaredOrParalysed(RuffianLists(inst), AsMsg<RuffiansMsgAvatar_s>(msg)->avatar);
      if (node != nullptr && SelectorTryToDo(StrategyOf(node->actor), kStrategyNapping) != 0) {
        entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourCaught);
      }
      break;
    }
    case kMsgPesterGoal: {
      auto* const goalMsg = AsMsg<RuffiansMsgPesterGoal_s>(msg);
      Node* const node = meInitiateRuffianGetScaredOrParalysed(RuffianLists(inst), goalMsg->avatar);
      if (node == nullptr) {
        break;
      }
      auto* const body = reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(BodyOf(goalMsg->avatar));
      ml::mlVec pos;
      avatar::avatarPosGet(goalMsg->goal, &pos);
      body->targetPosition = pos;
      entitySceneControlPinataRuffians_meSetCurrentBehaviourState(node, kBehaviourBlocked);
      break;
    }
    case kMsgHelperTrapped:
      TrapHelper(inst, AsMsg<RuffiansMsgAvatar_s>(msg));
      break;
    case kMsgShovelHit:
      ShovelHit(inst, AsMsg<RuffiansMsgShovelHit_s>(msg));
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_823F7908, entitySceneControlPinataRuffians_meInstMessage);

constexpr uint32_t kNodeRuffian = 40027;
constexpr uint32_t kNodeLinkedListNode = 1003;

// One ruffian node read: found, a cleared node allocated, begun and serialised, then ended. The node, or null when the
// stream has none (no allocation then).
Node* ReadRuffianNode(serialise::serialiseStream_s* stream, const char* name) {
  serialise::serialiseTreeNode_s* const found = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeRuffian, name, 1);
  if (found == nullptr) {
    return nullptr;
  }
  auto* const node = static_cast<Node*>(gl::glMemAllocCleared(sizeof(Node)));
  serialise::serialiseStreamReadBeginStructureX2(stream, found, node, name, kNodeRuffian);
  entitySceneControlPinataRuffiansNode_Serialise(stream, node);
  serialise::serialiseStreamRW_EndStructureX2(stream);
  return node;
}

// One ruffian node written as a structure of its list.
void WriteRuffianNode(serialise::serialiseStream_s* stream, Node* node, const char* name) {
  serialise::serialiseStreamWriteBeginStructureX(stream, node, name, kNodeRuffian, 1);
  entitySceneControlPinataRuffiansNode_Serialise(stream, node);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

// A list of ruffian nodes behind its sentinel (the dsLinkedList serialise macro): the sentinel as a member, then the
// nodes as a loop of structures. A write stream walks the list from the sentinel; a read stream takes nodes while the
// stream's next node is one. Retail quirk: the nodes read are not linked in here (the registered node pointers
// restore the links), and a stream that is not a read one writes the last node read again.
void SerialiseRuffianList(serialise::serialiseStream_s* stream, ds::dsLinkedListNode_s* sentinel, const char* sentinelName, const char* name) {
  using namespace serialise;
  RWStructure(stream, sentinel, sentinelName, kNodeLinkedListNode, 1, ds::dsLinkedListNode_Serialise);
  const uint32_t type = stream->streamType;
  if (type == kStreamWrite || type == kStreamWriteStub) {
    Node* node = NodeOf(sentinel->nextPtr);
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    for (; node != nullptr; node = NextOf(node)) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        ReadRuffianNode(stream, name);
      } else {
        WriteRuffianNode(stream, node, name);
      }
    }
  } else {
    Node* node = nullptr;
    if (serialiseStreamRW_Push(stream) == 0) {
      return;
    }
    stream->isSerialisingLoop = 1;
    while ((serialiseStreamReadGetNodeType(stream) & 0xFFFFu) == kNodeRuffian) {
      if (serialiseStreamRW_IsReadStream(stream) != 0) {
        Node* const read = ReadRuffianNode(stream, name);
        if (read != nullptr) {
          node = read;
        }
      } else if (node != nullptr) {
        WriteRuffianNode(stream, node, name);
      }
    }
  }
  stream->isSerialisingLoop = 0;
  serialiseStreamRW_EndStructureX2(stream);
}

// entitySceneControlPinataRuffiansInst_Serialise(stream, inst): the instance (848 bytes on the guest): the trapped
// helpers, the ruffians in the garden and those waiting to come (each a list behind its sentinel), then appearTime,
// the proximity range, the wandering and waiting durations, vandaliseTargetRange, the most ruffians of each kind
// waiting and in the garden, coughUpDirtRadius and numSwordsInGarden.
int32_t entitySceneControlPinataRuffiansInst_Serialise(serialise::serialiseStream_s* stream, Inst* inst) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(Inst));
  ds::dsList2_s* const trapped = &inst->listTrappedHelpers;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, trapped, static_cast<int32_t>(sizeof(Ptr<avatar::avatarInst_s>)), "listTrappedHelpers"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, trapped, block)) {
    RWPointer(stream, reinterpret_cast<Ptr<avatar::avatarInst_s>*>(block), "trappedHelper");
  }
  SerialiseRuffianList(stream, &inst->listRuffians_sentinel, "listRuffians_sentinel", "listRuffians");
  SerialiseRuffianList(stream, &inst->listRuffiansToBeCreated_sentinel, "listRuffiansToBeCreated_sentinel", "listRuffiansToBeCreated");
  RWFloat(stream, &inst->appearTime, "appearTime");
  RWFloat(stream, &inst->minProximityWhenCreating, "minProximityWhenCreating");
  RWFloat(stream, &inst->maxProximityWhenCreating, "maxProximityWhenCreating");
  RWFloat(stream, &inst->durationOfPeacefulWandering, "durationOfPeacefulWandering");
  RWFloat(stream, &inst->durationOfWaitOutsideGarden, "durationOfWaitOutsideGarden");
  RWFloat(stream, &inst->vandaliseTargetRange, "vandaliseTargetRange");
  RWInt(stream, &inst->maxNumFirstAppearRuffians, "maxNumFirstAppearRuffians");
  RWInt(stream, &inst->maxNumRandomRuffians, "maxNumRandomRuffians");
  RWInt(stream, &inst->maxNumFreeingHelperRuffians, "maxNumFreeingHelperRuffians");
  RWInt(stream, &inst->maxNumFirstAppearRuffiansInGarden, "maxNumFirstAppearRuffiansInGarden");
  RWInt(stream, &inst->maxNumRandomRuffiansInGarden, "maxNumRandomRuffiansInGarden");
  RWInt(stream, &inst->maxNumFreeingHelperRuffiansInGarden, "maxNumFreeingHelperRuffiansInGarden");
  RWFloat(stream, &inst->coughUpDirtRadius, "coughUpDirtRadius");
  RWInt(stream, &inst->numSwordsInGarden, "numSwordsInGarden");
  return 1;
}
DETIP_NATIVE(sub_823FBA40, entitySceneControlPinataRuffiansInst_Serialise);

}  // namespace

// entitySceneControlPinataRuffiansClassFuncGet(): the class table, filled on the first call: the scene controller's
// functions, then the class's own.
obj::objFunc_s* entitySceneControlPinataRuffiansClassFuncGet() {
  static SceneControlClassTable table = MakeClassTable();
  return SceneControlClassFuncGet(table, [](scene::sceneControlObjFunc_s& funcs) {
    funcs.__objFunc.getSize = meGetSize;
    funcs.__objFunc.constructor = ConstructSlot<meInstConstruct>;
    funcs.__objFunc.destructor = DestructSlot<meInstDestruct>;
    funcs.__objFunc.message = MessageSlot<entitySceneControlPinataRuffians_meInstMessage>;
    funcs.tick = TickSlot<meInstTick>;
  });
}
DETIP_NATIVE(sub_823F6EC0, entitySceneControlPinataRuffiansClassFuncGet);

// The ruffians' getter handed to the class table and their serialiser to the serialise tree's node types (native
// only).
void entitySceneControlPinataRuffiansInstall() {
  obj::objDefSetClassFuncGet(kDefIdPinataRuffians, entitySceneControlPinataRuffiansClassFuncGet);
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(ClassNodeType(kDefIdPinataRuffians), serialise::SerialiseFuncOf<entitySceneControlPinataRuffiansInst_s, entitySceneControlPinataRuffiansInst_Serialise>);
}

}  // namespace detip::native::entity::scenecontrol
