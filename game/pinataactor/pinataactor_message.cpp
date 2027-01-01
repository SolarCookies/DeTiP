// pinataactor_message, native: the pinata actor's message handling (meHandleMessage and the static helpers for its
// long cases), and the lookup of the requirements its events need.
//
// The live message case (124) applies the messages of the actor's copy on the other box. The cases that read their own
// values unpack them from the message's bits through the live and net modules (pending); the others hand the message
// on to the module that owns it.

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_types.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_gates.h"
#include "game/entity/entity_mind_types.h"
#include "game/garden/garden_access.h"
#include "game/generator2/generator2.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_body.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg_types.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kRequirementSets = 26;
constexpr int32_t kRequirementEvent = 10;  // the requirement kind an event belongs to

// Messages the handler acts on (objMsg ids). Names from the juice's handler where the id is shared, from the beta for
// the low ids that still match it, else proposed from what the case does.
constexpr int32_t kMsgAnimationEvent = 11;      // actor::actorAnimEventMsg_s, the event's id
constexpr int32_t kMsgSceneInsert = 44;
constexpr int32_t kMsgGetBundleAidHash = 48;    // the aid of the actor's stats asset
constexpr int32_t kMsgHasGravity = 77;          // the answer of the move controller to message 485
constexpr int32_t kMsgPreConstruct = 87;        // actor::actorMsgConstructed_s
constexpr int32_t kMsgLive = 124;               // pinataactorMsgLive_s
constexpr int32_t kMsgAvatarRemoved = 160;      // the avatar
constexpr int32_t kMsgSceneReady = 163;
constexpr int32_t kMsgSceneRemove = 167;        // name proposed: the actor leaves the scene
constexpr int32_t kMsgLanded = 173;
constexpr int32_t kMsgMarkOther = 189;          // name proposed: an avatar whose juice gets property 0x100
constexpr int32_t kMsgSetOwner = 260;           // the owner
constexpr int32_t kMsgAbilityQuery = 292;       // the ability, the answer, answered
constexpr int32_t kMsgAbilityUse = 295;         // pinataactorMsgAbilityUse_s
constexpr int32_t kMsgPacked = 317;             // the avatar packed into a crate
constexpr int32_t kMsgPackedOther = 318;        // name proposed: an avatar whose strategy switches to 1228
constexpr int32_t kMsgGateMoved = 323;          // name proposed: pinataactorMsgGate_s
constexpr int32_t kMsgGateChanged = 324;        // name proposed: pinataactorMsgGate_s
constexpr int32_t kMsgKill = 455;               // name proposed: swallowed by an immortal actor
constexpr int32_t kMsgGetFightAbility = 475;    // pinataactorMsgFightAbility_s
constexpr int32_t kMsgSetResident = 476;        // resident
constexpr int32_t kMsgGetParamsCount = 497;     // name proposed: receives the stats' count byte
constexpr int32_t kMsgAccessoryAdd = 498;       // the tag, the colour, receives whether it was added
constexpr int32_t kMsgAccessoryRemove = 499;    // the tag, receives whether it was removed
constexpr int32_t kMsgAccessoryRemoveAll = 500;
constexpr int32_t kMsgAccessoryHas = 501;       // the tag, receives whether the actor wears it
constexpr int32_t kMsgTalkToPlayerStart = 522;  // words 2 to 6 the talk's arguments, word 7 receives 1
constexpr int32_t kMsgTalkToPlayerStop = 523;   // support::supportPinataMsgTalkToPlayerStop_s, taken receives 1
constexpr int32_t kMsgStrategy1141 = 530;       // name proposed: the actor's strategy switches to 1141
constexpr int32_t kMsgGetResidentPinata = 547;  // name proposed: pinataactorMsgResidentPinata_s
constexpr int32_t kMsgPlayerFocused = 563;      // support::supportPinataMsgPlayer_s, null when the player lets the actor go
constexpr int32_t kMsgGateTimeout = 595;        // name proposed: the gate

// The live messages (pinataactorMsgLive_s.liveId), by gameLiveMessageId.
constexpr uint32_t kLiveAccessoryNew = 115;
constexpr uint32_t kLiveAccessoryRemove = 116;
constexpr uint32_t kLiveAccessoryRemoveAll = 117;  // a bool: explode them instead
constexpr uint32_t kLiveDirectedTowards = 118;
constexpr uint32_t kLiveDirectedTowardsPos = 119;
constexpr uint32_t kLiveFeelingsClear = 120;
constexpr uint32_t kLiveFeelingAndTime = 121;
constexpr uint32_t kLiveResidency = 122;
constexpr uint32_t kLiveVariantColour = 123;
constexpr uint32_t kLiveBurning = 124;
constexpr uint32_t kLiveTinkerFx = 125;
constexpr uint32_t kLiveInteractionFirst = 126;    // 126 to 134: the interaction messages
constexpr uint32_t kLiveInteractionLast = 134;
constexpr uint32_t kLiveToHost = 135;              // the actor tells itself message 598
constexpr uint32_t kLiveHealth = 136;
constexpr uint32_t kLiveAvatarIdA = 138;           // a second game id, kept in the body
constexpr uint32_t kLiveAvatarIdB = 139;
constexpr uint32_t kLiveAvatarIdC = 140;
constexpr uint32_t kLiveAnimStand = 141;
constexpr uint32_t kLiveReadyToProduce = 143;
constexpr uint32_t kLiveEvolveStuff = 144;
constexpr uint32_t kLiveTrailFx = 145;
constexpr uint32_t kLiveSplash = 146;
constexpr uint32_t kLiveNetCorrect = 147;
constexpr uint32_t kLiveExplodeReform = 148;
constexpr uint32_t kLiveTrickWanted = 149;
constexpr uint32_t kLiveRequirementsEvent = 150;
constexpr uint32_t kLiveRequirementsReset = 151;
constexpr uint32_t kLiveLearnTrick = 153;          // a bool, then a session key
constexpr uint32_t kLiveLearningWindow = 154;
constexpr uint32_t kLiveToHostFlag = 155;          // the actor tells itself message 557 with the bool
constexpr uint32_t kLiveTwoFlags = 156;
constexpr uint32_t kLiveFrozen = 157;
constexpr uint32_t kLiveTargetTag = 158;           // a bool, then a tag
constexpr uint32_t kLiveGrowCallout = 159;         // no data: a callout by the actor's logical size
constexpr uint32_t kLiveImpactExplode = 178;
constexpr uint32_t kLiveIgnoredA = 186;            // answered without the actor handler
constexpr uint32_t kLiveIgnoredB = 187;
constexpr uint32_t kLiveHomeAnimalLeft = 195;
constexpr uint32_t kLiveHitPoints = 202;
constexpr uint32_t kLiveHarvest = 203;
constexpr uint32_t kLiveEat = 204;
constexpr uint32_t kLiveProjectile = 205;
constexpr uint32_t kLiveCratePacked = 215;
constexpr uint32_t kLiveCrateUnmarked = 217;
constexpr uint32_t kLiveHide = 227;
constexpr uint32_t kLiveJuiceExtraValues = 238;
constexpr uint32_t kLiveImpactSfx = 241;

// Messages the handler sends.
constexpr uint32_t kMsgGravityQuery = 485;    // actor::actorMsgAnswer_s
constexpr uint32_t kMsgChildNotice = 513;
constexpr uint32_t kMsgHostFlag = 557;        // actor::actorMsgAnswer_s with the flag
constexpr uint32_t kMsgHostNotice = 598;

// The juice owner states the handler tests (pinatajuiceInst_s.owner).
constexpr int32_t kJuiceOwnerHeld = 14;
constexpr int32_t kJuiceOwnerDeflect = 12;

constexpr uint16_t kAnimEventSwallowed = 41;  // the animation event the tutorial or a held juice holds back
constexpr int32_t kTagAlwaysAvailable = 402;  // supportPinataTag_e answered 1 for cursor ability 4 even when not wanting residency
constexpr int32_t kAbilityRemote = 18;        // a one shot ability: callout 128, position message, then switched off
constexpr int32_t kAbilityGiveCash = 21;
constexpr int32_t kCalloutRemote = 128;
constexpr uint32_t kPlayerStatRemote = 9350;  // the player stat the remote ability clears
constexpr uint32_t kPropertyMarked = 0x100;
constexpr uint32_t kGateNotInPathCost = 6;
constexpr int32_t kGateTimeoutState = 8;
constexpr uint32_t kSceneRemoveTransition = 98;
constexpr int32_t kTypePinata = 0;            // avatarInstGetType: 0 a pinata, 2 another animal kind
constexpr int32_t kTypeAnimal = 2;
constexpr int32_t kTypeGate = 13;

// The strategies the handler switches to.
constexpr uint32_t kStrategyNoCursor = 1131;    // turns down cursor abilities 3, 4, 6 and 17
constexpr uint32_t kStrategyHeld = 1141;        // name proposed
constexpr uint32_t kStrategyPacked = 1142;
constexpr uint32_t kStrategyOtherPacked = 1228;  // name proposed

// The grow callouts by the actor's logical size, and the run time the grow callout runs with.
constexpr int32_t kCalloutGrowSmall = 89;
constexpr int32_t kCalloutGrowMedium = 88;
constexpr int32_t kCalloutGrowLarge = 87;
constexpr uint32_t kRunTimeFlag = 64;

// The bytes of the stats name the bundle aid is built from.
constexpr uint32_t kStatsNameSize = 288;

constexpr float kCalloutTime = 0.333333f;  // 0x82161D24 (0x3EAAA64C)

// The message's word `index` (index 0 is the id), for the messages that carry plain numbers.
uint32_t& Arg(obj::objMsg_s* msg, uint32_t index) {
  return AsWords(msg)->arg[index - 1];
}

// The actor handler every case passes the message on to, its answer handed back.
uint32_t PassOn(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  return actor::_actorMessageHandler(actor, msg);
}

// The stats data of the actor's juice (through the avatar's juice pointer), null without a juice or unit.
const stats::statsCommon_s* JuiceStats(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice == nullptr) {
    return nullptr;
  }
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// Whether the actor wants to live in the garden: its body's flag for a pinata (type 0 or 2) with a body, else 1.
uint32_t ResidentWanted(avatar::avatarInst_s* actor) {
  const uint32_t type = avatar::avatarInstGetType(actor);
  if (type == kTypePinata || type == kTypeAnimal) {
    actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
    if (body != nullptr) {
      return PinataBodyOf(body)->flags[kBodyFlagWantResident];
    }
  }
  return 1;
}

// One of the actor's tick slots (a byte, 1 to 127) taken from a scene counter when it has none: the counter moves on,
// wrapping past 127 to 1.
void TakeTickSlot(uint8_t* slot, uint8_t* counter) {
  if (*slot != 0) {
    return;
  }
  *slot = *counter;
  const uint8_t next = static_cast<uint8_t>(*counter + 1);
  *counter = next;
  if (next > 127) {
    *counter = 1;
  }
}

void TakeTickSlots(avatar::avatarInst_s* actor) {
  pinataactorInst_s* self = PinataActorOf(actor);
  uint8_t* counters = scene::scenePinataGetTickCounters(app::appSceneGetPinata(avatar::avatarInstGetScene(actor)));
  TakeTickSlot(&self->mateTick, &counters[kSceneCounterMate]);
  TakeTickSlot(&self->tickSlot, &counters[kSceneCounterTick]);
}

// The animal mind a pinata actor's mind is.
entity::entityMindPinataAnimalInst_s* AnimalMindOf(actor::actorMindInst_s* mind) {
  return reinterpret_cast<entity::entityMindPinataAnimalInst_s*>(mind);
}

// The mind's entry for a gate, null when it has none.
entity::entityMindPinataAnimalGateInst_s* FindGate(actor::actorMindInst_s* mind, const avatar::avatarInst_s* gate) {
  ds::dsList2_s* gates = &AnimalMindOf(mind)->_gates.gateList;
  for (uint8_t* entry = gates->base; entry < gates->top.get(); entry += sizeof(entity::entityMindPinataAnimalGateInst_s)) {
    auto* found = reinterpret_cast<entity::entityMindPinataAnimalGateInst_s*>(entry);
    if (found->gate == gate) {
      return found;
    }
  }
  return nullptr;
}

// The strategy switched to `id`: at once when its actor is in a scene, else left pending as its initial strategy.
void SetStrategy(actor::actorStrategyInst_s* strategy, uint32_t id) {
  if (avatar::avatarInstGetScene(strategy->actor) != nullptr) {
    actor::actorStrategyInstSetStrategyId(strategy, id);
  } else {
    strategy->initialStrategyId = id;
  }
}

// The scene's local cursor, null without a scene.
cursor::cursorInst_s* LocalCursor(avatar::avatarInst_s* actor) {
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  if (scene == nullptr) {
    return nullptr;
  }
  return scene::scenePinataGetLocalCursor(app::appSceneGetPinata(scene));
}

// The avatar the display of a cursor shows, null when there is no cursor or display.
avatar::avatarInst_s* DisplayedAvatar(cursor::cursorInst_s* cursor) {
  if (cursor == nullptr) {
    return nullptr;
  }
  cursor::cursorDisplay_s* display = cursor::cursorInstGetDisplay(cursor);
  return display != nullptr ? cursor::cursorDisplayGetAvatar(display) : nullptr;
}

// The display of a cursor shown again for the actor, or closed.
void CallDisplay(bool show, cursor::cursorInst_s* cursor, avatar::avatarInst_s* actor) {
  if (show) {
    ui::uiGameAvatarShowDisplay(cursor, actor);
  } else {
    ui::uiGameAvatarCloseDisplay(cursor, actor, 0);
  }
}

// kMsgAvatarRemoved, before the juice's handler: a removed avatar taken out of the actor's ignore list, the rampage
// hits cleared when it was there (or when it is the actor).
void ForgetAvatar(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  pinataactorInst_s* self = PinataActorOf(actor);
  const pinataactorMsgAvatar_s* removed = actor::AsMsg<pinataactorMsgAvatar_s>(msg);
  if (removed->avatar == actor) {
    self->rampageHits = 0;
    return;
  }
  ds::dsList2_s& list = self->ignoreList;
  uint8_t* entry = list.base;
  if (!(entry < list.top.get())) {
    return;
  }
  bool found = false;
  do {
    if (*reinterpret_cast<Ptr<avatar::avatarInst_s>*>(entry) == removed->avatar.get()) {
      ds::dsList2RemoveBlock(&list, entry);
      found = true;
    } else {
      entry += sizeof(Ptr<avatar::avatarInst_s>);
    }
  } while (entry < list.top.get());
  if (found) {
    self->rampageHits = 0;
  }
}

// kMsgAnimationEvent: event 41 is held back (the actor handler never sees it) while the juice is held or the tutorial
// holds the game; the answer is a void call's leftover then.
uint32_t HandleAnimationEvent(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  if (actor::AsMsg<actor::actorAnimEventMsg_s>(msg)->event->eventId != kAnimEventSwallowed) {
    return PassOn(actor, msg);
  }
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice != nullptr && juice->owner == kJuiceOwnerHeld) {
    return 0;
  }
  if (ui::uiTutorialGetFrozen() == 0) {
    return PassOn(actor, msg);
  }
  if (ui::uiTutorialGetReleased() == 0) {
    return 0;
  }
  return PassOn(actor, msg);
}

// kMsgSceneInsert: the actor handler first, then the juice's insert, the requirements table and the tick slots; a
// pinata of another box tells its residency (and fades by it). A local one answers the ownership test's result; a
// remote one 0 (the original leaves the residency send's r3).
uint32_t HandleSceneInsert(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  PassOn(actor, msg);
  pinatajuice::pinatajuiceInstOnSceneInsert(avatar::avatarInstGetJuice(actor));
  meBuildRequirementsLookupTable(actor);
  TakeTickSlots(actor);
  const uint32_t local = IdIsLocal(actor);
  if (static_cast<int8_t>(local) == -1) {
    return local;
  }
  const uint32_t resident = ResidentWanted(actor);
  support::supportPinataMsg_Send_SetResident(actor, resident, 0);
  PinataActorOf(actor)->resColBlendTimer = resident != 0 ? 0.0f : 1.0f;
  return 0;
}

// kMsgHasGravity: the body's move controller asked message 485 (answer 0 without one), its answer passed back.
uint32_t HandleHasGravity(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  actor::actorMsgAnswer_s query;
  obj::objMsgInit(&query.msg, kMsgGravityQuery);
  query.answer = 0;
  actor::actorMoveInst_s* controller = body->_move.controller;
  if (controller != nullptr) {
    actor::SendMsg(actor::AsObj(controller), &query.msg);
  }
  actor::AsMsg<actor::actorMsgAnswer_s>(msg)->answer = query.answer;
  return PassOn(actor, msg);
}

// kMsgSceneRemove: the talk stopped and the body set to transition 98; a garden pinata (type 0, no decoy) that
// remembers has the garden's generator store its juice's memories, and the garden told of the juice when the body
// asks for it.
uint32_t HandleSceneRemove(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  support::supportPinataMsg_Send_TalkToPlayerStop(actor, nullptr);
  pinataactorBodyNetSyncSetWantedStateTransition(PinataBodyOf(body), kSceneRemoveTransition);
  if (avatar::avatarInstGetType(actor) != kTypePinata || support::supportPinataObjIsDecoy(actor) != 0) {
    return PassOn(actor, msg);
  }
  if (PinataActorOf(actor)->shouldGeneratorSaveDetails == 0) {
    return PassOn(actor, msg);
  }
  generator2::generator2Generator_s* generator = scene::scenePinataGetGenerator2(app::appSceneGetPinata(avatar::avatarInstGetScene(actor)));
  if (generator == nullptr) {
    return PassOn(actor, msg);
  }
  generator2::generator2ActiveListStoreMemories(generator->activeList, avatar::avatarInstGetJuice(actor));
  if (PinataBodyOf(body)->flags[kBodyFlagNotifyGarden] != 0) {
    meNotifyGardenOfJuice(actor);
  }
  return PassOn(actor, msg);
}

// kMsgLanded: the requirements table and tick slots, each accessory's membranes built again with its model and scale,
// and the value change told.
uint32_t HandleLanded(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  meBuildRequirementsLookupTable(actor);
  TakeTickSlots(actor);
  ds::dsList_s* list = PinataActorOf(actor)->accessoryWorkspace.list;
  if (list != nullptr) {
    const uint32_t count = list->listSize;
    for (uint32_t i = 0; i < count; ++i) {
      auto* accessory = reinterpret_cast<pinataactorAccessory_s*>(list->base.get() + list->blockSize * i);
      avatar::avatarModelMembraneConstruct(gl::glModelGetDbModel(accessory->drawModel), reinterpret_cast<avatar::avatarModelMembrane_s*>(&accessory->membranes), &accessory->scaleOverride);
    }
  }
  support::supportPinataMsg_Send_ValueChanged(actor);
  return PassOn(actor, msg);
}

// kMsgMarkOther: property 0x100 added to the other avatar's juice (pinatajuiceSetProperties, inlined), the change sent
// by a host for an avatar in a scene.
uint32_t HandleMarkOther(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor::AsMsg<pinataactorMsgAvatar_s>(msg)->avatar);
  const uint32_t properties = juice->props;
  const uint32_t marked = properties | kPropertyMarked;
  if (marked == properties) {
    return PassOn(actor, msg);
  }
  juice->props = marked;
  if (live::liveSessionInstIsHosting(0) == 0) {
    return PassOn(actor, msg);
  }
  avatar::avatarInst_s* entity = juice->avatar;
  if (avatar::avatarInstGetScene(entity) == nullptr) {
    return PassOn(actor, msg);
  }
  pinatajuice::pinatajuiceNetSyncSendProperty(entity, marked);
  return PassOn(actor, msg);
}

// kMsgAbilityQuery: the cursor abilities 2 to 6 and 9 answered by the actor's wish to live in the garden and whether it
// is free for the cursor; a strategy that keeps the cursor off and a fight turn some of them down.
uint32_t HandleAbilityQuery(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  bool askAvailable = false;
  bool answered = false;
  switch (static_cast<int32_t>(Arg(msg, 1))) {
    case 2:
    case 6:
      askAvailable = true;
      break;
    case 3:
    case 5:
      if (Arg(msg, 2) != 0) {
        Arg(msg, 2) = ResidentWanted(actor);
      }
      askAvailable = true;
      break;
    case 4:
      if (LocalCursor(actor) == nullptr) {
        Arg(msg, 2) = 0;
      }
      if (Arg(msg, 2) != 0 && LocalCursor(actor)->marker->mode != kMarkerReady) {
        Arg(msg, 2) = 0;
      }
      if (Arg(msg, 2) != 0) {
        const uint32_t wanted = ResidentWanted(actor);
        Arg(msg, 2) = wanted;
        if (wanted == 0 && avatar::avatarInstGetTag(actor) == kTagAlwaysAvailable) {
          Arg(msg, 2) = 1;
        }
      }
      askAvailable = true;
      break;
    case 9:
      if (Arg(msg, 2) != 0) {
        Arg(msg, 2) = ResidentWanted(actor);
      }
      answered = true;
      break;
    default:
      break;
  }
  if (askAvailable) {
    if (Arg(msg, 2) != 0) {
      Arg(msg, 2) = support::supportPinataMsg_Send_IsAvailableForCursorInteraction(actor);
    }
    answered = true;
  }
  if (answered) {
    Arg(msg, 3) = 1;
  }
  actor::actorStrategyInst_s* strategy = actor::ActorOf(actor)->strategy;
  if (strategy == nullptr) {
    return PassOn(actor, msg);
  }
  const int32_t ability = static_cast<int32_t>(Arg(msg, 1));
  if (ability == 3 || ability == 4 || ability == 6 || ability == 17) {
    if (strategy->strategyId == kStrategyNoCursor) {
      Arg(msg, 2) = 0;
    }
    Arg(msg, 3) = 1;
  }
  if ((ability == 6 || ability == 23) && PinataBodyOf(actor::ActorOf(actor)->body)->flags[kBodyFlagInFight] != 0) {
    Arg(msg, 2) = 0;
    Arg(msg, 3) = 1;
  }
  return PassOn(actor, msg);
}

// kMsgAbilityUse: the remote ability runs its callout, tells the actor its position, switches itself off and clears
// the player's stat; giving cash starts when the actor can be given it.
uint32_t HandleAbilityUse(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  pinataactorMsgAbilityUse_s* use = actor::AsMsg<pinataactorMsgAbilityUse_s>(msg);
  const int32_t* ability = use->ability;
  if (ability == nullptr) {
    return PassOn(actor, msg);
  }
  const int32_t id = *ability;
  if (id == kAbilityRemote) {
    avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(actor), kCalloutRemote, nullptr, nullptr, actor, actor);
    support::supportPinataMsg_Send_SetScared(actor, nullptr, nullptr, 1, 3.0f);
    support::supportPinataMsg_Send_AbilityModify(actor, static_cast<uint32_t>(kAbilityRemote), 0);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kPlayerStatRemote);
    use->answered = 1;
    return PassOn(actor, msg);
  }
  if (id != kAbilityGiveCash) {
    return PassOn(actor, msg);
  }
  // The original also reads the juice's interaction session key (+744) here into a register nothing uses.
  if (support::supportPinataActorInteractionCanBeGivenCash(actor) == 0) {
    return PassOn(actor, msg);
  }
  support::supportPinataHelperGiveMoneyStart(actor, use->amount);
  use->answered = 1;
  return PassOn(actor, msg);
}

// kMsgGateMoved: for a pinata of this box, a gate it paths through is opened for it (its route passes the gate's nodes)
// or marked as not in its path.
uint32_t HandleGateMoved(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  if (!IsLocal(actor)) {
    return PassOn(actor, msg);
  }
  pinataactorMsgGate_s* moved = actor::AsMsg<pinataactorMsgGate_s>(msg);
  avatar::avatarInst_s* gate = moved->gate;
  if (static_cast<int32_t>(avatar::avatarInstGetType(gate)) != kTypeGate) {
    return PassOn(actor, msg);
  }
  scene::scenePathObject_s* pathing = *avatar::avatarInstGetPathObject(actor);
  actor::actorMindInst_s* mind = actor::ActorOf(actor)->mind;
  if (pathing != nullptr) {
    const int32_t state = entity::entityAvatarPinataFenceGetState(gate);
    const uint32_t moving = (state == 1 || state == 7 || state == 4) ? 0u : 1u;
    int32_t nodes[kGatePathNodes] = {};
    int32_t node = 0;
    const scene::scenePinataFencePanels_s* panels = garden::gardenMainGetFencePanels(entity::entityAvatarPinataFenceGetGarden(gate));
    scene::scenePinataFencePanelsGetNodesForPathingThroughGate(panels, nodes, &node, entity::entityAvatarPinataFenceGetPos(gate), entity::entityAvatarPinataFenceGetDir(gate), entity::entityAvatarPinataFenceGetIsDouble(gate) != 0 ? 1u : 0u, moving);
    const int32_t passes = scene::scenePathPassesThrough(pathing, nodes, node, kGateNotInPathCost);
    gate = moved->gate;
    if (passes != 0) {
      entity::entityMindPinataAnimal_meSetGateToOpenOrClose(AnimalMindOf(mind), gate, 0);
      return PassOn(actor, msg);
    }
  }
  entity::entityMindPinataAnimalGatesAddGateAsNotInPath(AnimalMindOf(mind), gate);
  return PassOn(actor, msg);
}

// kMsgGateChanged: for a pinata of this box with the gate in its mind (and not in state 7 or 8), the gate is opened
// for an animal kind whose stats open gates, else forgotten (always in state 9).
uint32_t HandleGateChanged(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  if (!IsLocal(actor)) {
    return PassOn(actor, msg);
  }
  avatar::avatarInst_s* gate = actor::AsMsg<pinataactorMsgGate_s>(msg)->gate;
  if (static_cast<int32_t>(avatar::avatarInstGetType(gate)) != kTypeGate) {
    return PassOn(actor, msg);
  }
  actor::actorMindInst_s* mind = actor::ActorOf(actor)->mind;
  const bool opens = avatar::avatarInstGetType(actor) == kTypeAnimal && stats::statsCommonGetOpensGates(JuiceStats(actor)) != 0;
  entity::entityMindPinataAnimalGateInst_s* entry = FindGate(mind, gate);
  if (entry == nullptr) {
    return PassOn(actor, msg);
  }
  const int32_t state = entry->state;
  if (state == 7 || state == 8) {
    return PassOn(actor, msg);
  }
  if (state == 9 || !opens) {
    ds::dsList2RemoveBlockQuick(&AnimalMindOf(mind)->_gates.gateList, entry);
  } else {
    entity::entityMindPinataAnimal_meSetGateToOpenOrClose(AnimalMindOf(mind), gate, 1);
  }
  return PassOn(actor, msg);
}

// kMsgKill: an immortal actor swallows it (the bonus comes back); otherwise each child instance is told message 513
// (an empty slot is only taken out when the list's base is null, as the original tests).
uint32_t HandleKill(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  const int32_t immortal = pinataactorAccessoryGetBonus(actor, kBonusImmortality);
  if (immortal != 0) {
    return static_cast<uint32_t>(immortal);
  }
  ds::dsList_s* list = avatar::avatarInstGetChildren(actor);
  if (list == nullptr) {
    return PassOn(actor, msg);
  }
  uint8_t* const base = list->base;
  uint8_t* const top = list->top;
  obj::objMsg_s notice;
  obj::objMsgInit(&notice, kMsgChildNotice);
  for (uint8_t* entry = base; entry < top; entry += sizeof(Ptr<obj::objInst_s>)) {
    obj::objInst_s* child = *reinterpret_cast<Ptr<obj::objInst_s>*>(entry);
    if (child != nullptr) {
      actor::SendMsg(child, &notice);
    } else if (base == nullptr) {
      ds::dsListRemoveBlockQuick(list, entry);  // Retail quirk: the base, not the entry, is tested
      entry -= sizeof(Ptr<obj::objInst_s>);
    }
  }
  return PassOn(actor, msg);
}

// kMsgSetResident: unless the stats forbid it, the juice's display marked open (or closed) and the cursor display
// showing the actor told: the scene's local cursor, or the current scene's second cursor when the second one shows it.
uint32_t HandleSetResident(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  const stats::statsCommon_s* stats = JuiceStats(actor);
  if (avatar::avatarInstGetType(actor) != kTypePinata) {
    return PassOn(actor, msg);
  }
  const bool show = Arg(msg, 1) != 0 && stats::statsCommonGetNoResidency(stats) == 0;
  juice->display.showMeter = show ? 1u : 0u;  // Retail quirk: written through a null juice too
  avatar::avatarInstGetJuice(actor)->display.shown = juice->display.showMeter;
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  if (scene == nullptr) {
    return PassOn(actor, msg);
  }
  scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
  if (DisplayedAvatar(scene::scenePinataGetLocalCursor(pinata)) == actor) {
    CallDisplay(show, scene::scenePinataGetLocalCursor(pinata), actor);
    return PassOn(actor, msg);
  }
  if (DisplayedAvatar(scene::scenePinataGetSecondCursor(pinata)) != actor) {
    return PassOn(actor, msg);
  }
  cursor::cursorInst_s* cursor = nullptr;
  const app::appScene_s* current = app::appSceneWorkspaceGetCurrentScene();
  if (current != nullptr) {
    cursor = scene::scenePinataGetSecondCursor(app::appSceneGetPinata(current));
  }
  CallDisplay(show, cursor, actor);
  return PassOn(actor, msg);
}

// kMsgGateTimeout: an animal kind whose stats time gates out puts a gate of its mind in state 5 or 6 into state 8 for
// 20 seconds.
uint32_t HandleGateTimeout(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  if (avatar::avatarInstGetType(actor) != kTypeAnimal || stats::statsCommonGetGateTimeout(JuiceStats(actor)) == 0) {
    return PassOn(actor, msg);
  }
  actor::actorMindInst_s* mind = actor::ActorOf(actor)->mind;
  avatar::avatarInst_s* gate = actor::AsMsg<pinataactorMsgAvatar_s>(msg)->avatar;
  const entity::entityMindPinataAnimalGateInst_s* entry = FindGate(mind, gate);
  if (entry == nullptr) {
    return PassOn(actor, msg);
  }
  const int32_t state = entry->state;
  if (state < 5 || state > 6) {
    return PassOn(actor, msg);
  }
  entity::entityMindPinataAnimalGateInst_s* found = FindGate(mind, gate);
  found->blockKnown = 0;
  found->state = kGateTimeoutState;
  found->blockTimer = 20.0f;
  return PassOn(actor, msg);
}

// The live message as the home's and the crate's modules name it (platform::online's record of the same bytes).
platform::online::liveMsg_s* OnlineMsg(const pinataactorMsgLive_s* live) {
  return reinterpret_cast<platform::online::liveMsg_s*>(live->msg.get());
}

// The live message's data unpacked into the static receive buffer, which is returned.
uint8_t* UnpackLiveMsg(const pinataactorMsgLive_s* live) {
  auto* buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(0));
  live::liveMsgsInstUnpackUsingStaticBufferForEx(live->msg, nullptr, buffer, 0, live->offset);
  return buffer;
}

// A live message's bool (after the 21 bit game id) unpacked into `value`; the bits it took come back.
uint32_t UnpackBool(const uint8_t* buffer, uint32_t* value) {
  return net::netPackPinataCompressBoolFrom(buffer, value, kGameIdBits);
}

// A second game id after the actor's own, unpacked into the body.
uint32_t UnpackAvatarId(const pinataactorMsgLive_s* live, obj::gameIdComplete_s* target) {
  uint8_t* buffer = UnpackLiveMsg(live);
  obj::gameIdComplete_s own{};
  net::netPackCommonAvatarFrom(buffer, &own, 0, 1);
  const uint32_t result = net::netPackCommonAvatarFrom(buffer, target, kGameIdBits, 1);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
  return result;
}

// The grow callout: run time flags reset and set to 64 with a scale of a third, then callout 89, 88 or 87 by the
// actor's logical size (up to 3, up to 7, more); nothing for a size of 0 or less.
uint32_t RunGrowCallout(avatar::avatarInst_s* actor) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor));
  runTime->flags |= kRunTimeFlag;
  runTime->scale = kCalloutTime;
  if (size <= 0) {
    return static_cast<uint32_t>(size);
  }
  const int32_t callout = size <= 3 ? kCalloutGrowSmall : size <= 7 ? kCalloutGrowMedium : kCalloutGrowLarge;
  return static_cast<uint32_t>(avatar::avatarCalloutExec(avatar::avatarInstGetCallouts(actor), callout, nullptr, runTime, actor, actor));
}

// kMsgLive: the live messages of the actor's copy on the other box, each unpacked and applied. Every answer comes
// back as the original leaves it (0 where it is a void call's leftover).
uint32_t HandleLiveMessage(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  const pinataactorMsgLive_s* live = actor::AsMsg<pinataactorMsgLive_s>(msg);
  const uint32_t id = live->liveId;
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  entity::entityBodyPinataInst_s* entityBody = EntityBodyOf(body);
  uint32_t value = 0;
  switch (id) {
    case kLiveAccessoryNew:
      return pinataactorAccessoryHandleLiveMsgNew(actor, live->msg, live->offset);
    case kLiveAccessoryRemove:
      return pinataactorAccessoryHandleLiveMsgRemove(actor, live->msg, live->offset);
    case kLiveAccessoryRemoveAll: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      if (value != 0) {
        pinataactorAccessoryExplodeAll(actor);
      } else {
        pinataactorAccessoryRemoveAll(actor, 1, 0);
      }
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveDirectedTowards:
      return pinataactorNetSyncHandleDirectedTowards(actor, live->msg, live->offset, 0u);
    case kLiveDirectedTowardsPos:
      return pinataactorNetSyncHandleDirectedTowardsPos(actor, live->msg, live->offset);
    case kLiveFeelingsClear: {
      uint8_t* buffer = UnpackLiveMsg(live);
      net::netPackInstCompressFrom(net::netPackGetPinataFeelingsPack(), buffer, &value, 0, kGameIdBits);
      if (avatar::avatarInstGetScene(actor) != nullptr) {
        entity::entityBodyPinataAnimalInst_s* animal = entity::EntityAnimalBodyOf(body);
        entity::entityBodyPinataAnimalFeelingsClear(animal, entity::entityBodyGetFeelings(animal), value, 1);
      }
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveFeelingAndTime:
      entity::entityBodyPinataFeelingsNetSyncHandleFeelingAndTime(actor, live->msg, live->offset);
      return 0;
    case kLiveResidency: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      support::supportPinataMsg_Send_SetResident(actor, value, 1);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveVariantColour: {
      uint8_t* buffer = UnpackLiveMsg(live);
      net::netPackInstCompressFrom(net::netPackGetPinataColourPack(), buffer, &value, 0, kGameIdBits);
      entity::entityBodyPinataAnimalSetVariantColour(reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(EntityBodyOf(actor::ActorOf(actor)->body)), static_cast<int32_t>(value));
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveBurning: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      meSetStuffForBurningOnOff(actor, value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveTinkerFx:
      return pinataactorNetSyncHandleTinkerFX(actor, live->msg, live->offset);
    case kLiveToHost: {
      uint8_t* buffer = UnpackLiveMsg(live);
      obj::objMsg_s notice;
      obj::objMsgInit(&notice, kMsgHostNotice);
      const uint32_t result = actor::SendMsg(actor, &notice);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return result;
    }
    case kLiveHealth:
      return pinataactorNetSyncHandleHealth(actor, live->msg, live->offset);
    case kLiveAvatarIdA:
      return UnpackAvatarId(live, entity::entityBodyGetLiveAvatarIdA(entityBody));
    case kLiveAvatarIdB:
      return UnpackAvatarId(live, entity::entityBodyGetLiveAvatarIdB(entityBody));
    case kLiveAvatarIdC:
      return UnpackAvatarId(live, entity::entityBodyGetLiveAvatarIdC(entityBody));
    case kLiveAnimStand:
      entity::entityStatePinataAnim2StandNetSyncHandleAnim(entityBody, live->msg, live->offset);
      return 0;
    case kLiveReadyToProduce: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      support::supportPinataAnimalSetReadyToProduce(actor, value);
      return 0;
    }
    case kLiveEvolveStuff:
      return pinataactorNetSyncHandleEvolveStuff(actor, live->msg, live->offset);
    case kLiveTrailFx:
      return pinataactorNetSyncHandleTrailFx(actor, live->msg, live->offset);
    case kLiveSplash: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return entity::meCreateSplash(actor, value);
    }
    case kLiveNetCorrect:
      entity::scenecontrol::entitySceneControlPinataNetCorrectHandleActorMsg(actor, live->msg, live->offset);
      return 0;
    case kLiveExplodeReform: {
      uint8_t* buffer = UnpackLiveMsg(live);
      obj::gameIdComplete_s own{};
      net::netPackCommonAvatarFrom(buffer, &own, 0, 1);
      support::supportPinataActorExplodeReformWaitForEnd(actor);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveTrickWanted: {
      uint8_t* buffer = UnpackLiveMsg(live);
      const uint32_t result = UnpackBool(buffer, &value);
      *entity::entityBodyGetTrickWanted(entityBody) = value + 1;
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return result;
    }
    case kLiveRequirementsEvent:
      return requirements::requirementsMemoryHandleEventMsg(actor, live->msg, live->offset);
    case kLiveRequirementsReset: {
      uint8_t* buffer = UnpackLiveMsg(live);
      net::netPackInstCompressFrom(net::netPackGetPinataRequirementsPack(), buffer, &value, 0, kGameIdBits);
      requirements::requirementsMetResetMemory(actor, value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      return 0;
    }
    case kLiveLearnTrick: {
      uint8_t* buffer = UnpackLiveMsg(live);
      uint8_t key = 0;
      const uint32_t bits = UnpackBool(buffer, &value);
      net::netPackCommonCompressSessionKeyFrom(buffer, &key, bits + kGameIdBits);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      const uint32_t how = value == 0 ? 2u : 1u;
      entity::entityBodyPinataAnimalTricksLearnTrick(entity::EntityAnimalBodyOf(actor::ActorOf(actor)->body), key, static_cast<int32_t>(how));
      return 0;
    }
    case kLiveLearningWindow: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      entity::entityBodyPinataAnimalTricksSetLearningWindow(entity::EntityAnimalBodyOf(actor::ActorOf(actor)->body), value);
      return 0;
    }
    case kLiveToHostFlag: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      actor::actorMsgAnswer_s notice;
      obj::objMsgInit(&notice.msg, kMsgHostFlag);
      notice.answer = value;
      return actor::SendMsg(actor, &notice.msg);
    }
    case kLiveTwoFlags:
      return pinataactorNetSyncHandleTwoFlags(actor, live->msg, live->offset);
    case kLiveFrozen: {
      uint8_t* buffer = UnpackLiveMsg(live);
      UnpackBool(buffer, &value);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      meSetStuffForFrozenOnOff(actor, value);
      return 0;
    }
    case kLiveTargetTag: {
      uint8_t* buffer = UnpackLiveMsg(live);
      uint32_t tag = 0;
      const uint32_t bits = UnpackBool(buffer, &value);
      net::netPackInstCompressFrom(net::netPackGetPinataTagPack(), buffer, &tag, 0, bits + kGameIdBits);
      live::meLiveMsgsInstReleaseDataBuffer(buffer);
      entity::entityBodyPinataInst_s* target = EntityBodyOf(actor::ActorOf(actor)->body);
      *entity::entityBodyGetHasIcon(target) = value;
      *entity::entityBodyGetIconTag(target) = tag;
      return 0;
    }
    case kLiveGrowCallout:
      return RunGrowCallout(actor);
    case kLiveImpactExplode:
      support::supportPinataImpactNetSyncHandleExplode(actor, live->msg, live->offset);
      return 0;
    case kLiveIgnoredA:
    case kLiveIgnoredB:
      return 0;
    case kLiveHomeAnimalLeft:
      entity::entityAvatarPinataHomeNetSyncHandleAnimalLeft(actor, OnlineMsg(live), live->offset);
      return 0;
    case kLiveHitPoints: {
      const int32_t hitPoints = support::supportPinataImpactNetSyncHandleHitPoints(actor, live->msg, live->offset);
      avatar::avatarInst_s* owner = body->actor;
      *entity::entityBodyGetHitPoints(entityBody) = hitPoints;
      *entity::entityBodyGetHitPointsTimer(entityBody) = 10.0f;
      if (hitPoints > 0) {
        return 0;
      }
      support::supportPinataActorExplodeAndReconstruct(owner);
      return 0;
    }
    case kLiveHarvest:
      support::supportPinataAvatarHarvestNetSyncHandleHarvest(actor, live->msg, live->offset);
      return 0;
    case kLiveEat:
      support::supportPinataAvatarEatNetSyncHandleEat(actor, live->msg, live->offset);
      return 0;
    case kLiveProjectile:
      return support::supportPinataFightCreateProjectileRemote(actor, live->msg, live->offset) != nullptr ? 1 : 0;
    case kLiveCratePacked:
      return entity::entityAvatarPinataCrateNetSyncHandleAvatarPacked(actor, OnlineMsg(live), live->offset);
    case kLiveCrateUnmarked:
      return entity::entityAvatarPinataCrateNetSyncHandleUnmarked(actor, OnlineMsg(live), live->offset);
    case kLiveHide:
      support::supportPinataAvatarHideHandleMessage(actor, live->msg, live->offset);
      return 0;
    case kLiveJuiceExtraValues:
      return pinatajuice::pinatajuiceNetSyncHandleExtraValues(avatar::avatarInstGetJuice(actor), live->msg, live->offset);
    case kLiveImpactSfx:
      support::supportPinataImpactNetSyncHandleImpactSfx(actor, live->msg, live->offset);
      return 0;
    default:
      if (id >= kLiveInteractionFirst && id <= kLiveInteractionLast) {
        return support::supportPinataActorInteractionNetSyncHandleRecvMsg(actor, id, live->msg, live->offset);
      }
      // Retail quirk: any other live message goes to the actor handler twice.
      PassOn(actor, msg);
      return PassOn(actor, msg);
  }
}

}  // namespace

// _pinataactorMessageHandler(actor, msg): the pinata actor's messages, all handled by meHandleMessage. The original
// tail calls it, so its answer goes back to whoever sent the message.
uint32_t _pinataactorMessageHandler(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  return meHandleMessage(actor, msg);
}
DETIP_NATIVE(sub_82509088, _pinataactorMessageHandler);

// meBuildRequirementsLookupTable(actor): for each event from 664 to 677, how many of the 26 requirement sets
// (pinataactorGetRequirements, inlined) need it.
void meBuildRequirementsLookupTable(avatar::avatarInst_s* actor) {
  pinataactorInst_s* self = PinataActorOf(actor);
  for (uint32_t index = 0; index < kRequirementEventCount; ++index) {
    const int32_t event = static_cast<int32_t>(kRequirementEventFirst + index);
    uint8_t& count = self->requirementEventCounts[index];
    count = 0;
    for (uint32_t set = 0; set < kRequirementSets; ++set) {
      const requirements::reqAnimal_Structure_s* found = pinataactorGetRequirements(actor, set);
      if (requirements::requirementsGetIsEventRequirement(found, kRequirementEvent, event) != 0) {
        count = static_cast<uint8_t>(count + 1);
      }
    }
  }
}
DETIP_NATIVE(sub_8250BB28, meBuildRequirementsLookupTable);

// meNotifyGardenOfJuice(actor) (name proposed): when the actor's juice has a name its user gave it, the garden's
// generator told (its history's peek) of the actor's tag, the name, its creation time, the body's variant colours (for
// a pinata of type 0) and variant, with the scene of the unit in the generator's scene.
void meNotifyGardenOfJuice(avatar::avatarInst_s* actor) {
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  const char16_t* name = juice->userDefinedName;
  if (name == nullptr || juice->renamedByUser == 0) {
    return;
  }
  const app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  const float creationPlayedTime = juice->creationPlayedTime;
  generator2::generator2Generator_s* generator = scene::scenePinataGetGenerator2(app::appSceneGetPinata(scene));
  entity::entityBodyPinataInst_s* body = EntityBodyOf(actor::ActorOf(actor)->body);
  const uint32_t colourA = avatar::avatarInstGetType(actor) == kTypePinata ? entity::entityBodyGetVariantColourA(body) : 0u;
  const int32_t tag = avatar::avatarInstGetTag(actor);
  const uint32_t variant = static_cast<uint32_t>(entity::entityBodyGetVariant(body));
  const uint32_t colourB = colourA != 0 ? entity::entityBodyGetVariantColourB(body) : 0u;
  generator2::generator2History_s* history = generator->historyMan;
  if (history == nullptr) {
    return;
  }
  // The original passes its scene workspace pointer where the peek takes an unused word.
  generator2::generator2PeekAddAnimal(history, appSceneGetSceneInState(generator->sceneId), tag, name, 0, colourA, colourB, variant, creationPlayedTime);
}
DETIP_NATIVE(sub_8250BBE8, meNotifyGardenOfJuice);

// meHandleMessage(actor, msg) (the retail label meHandleMessage_0): the pinata actor's messages. A removed avatar is
// forgotten and an owner reset repairs a deflecting juice's mask first; the juice's handler then sees every message,
// and the actor's own cases follow, most of them ending in the actor handler (_actorMessageHandler), whose answer
// comes back.
uint32_t meHandleMessage(avatar::avatarInst_s* actor, obj::objMsg_s* msg) {
  const int32_t first = static_cast<int32_t>(msg->id);
  if (first == kMsgAvatarRemoved) {
    ForgetAvatar(actor, msg);
  } else if (first == kMsgSetOwner && Arg(msg, 1) == 0 && avatar::avatarInstGetJuice(actor)->owner == kJuiceOwnerDeflect) {
    support::supportPinataAvatarDeflectRepairDeflectionMaskUsingSolidVols(actor);
  }
  pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  if (juice != nullptr) {
    pinatajuice::pinatajuiceInstMessageHandler(juice, msg);
  }
  switch (static_cast<int32_t>(msg->id)) {
    case kMsgAnimationEvent:
      return HandleAnimationEvent(actor, msg);
    case kMsgSceneInsert:
      return HandleSceneInsert(actor, msg);
    case kMsgGetBundleAidHash: {
      char statsName[kStatsNameSize];
      stats::statsCommonGetStatsAidFromTag(avatar::avatarInstGetTag(actor), statsName);
      asset::statsCommonGetStatsAidFromTag(statsName, actor::AsMsg<pinataactorMsgBundleAidHash_s>(msg)->aid);
      return PassOn(actor, msg);
    }
    case kMsgHasGravity:
      return HandleHasGravity(actor, msg);
    case kMsgPreConstruct: {
      const actor::actorMsgConstructed_s* constructed = actor::AsMsg<actor::actorMsgConstructed_s>(msg);
      const obj::objParams_s* params = constructed->params;
      pinatajuice::pinatajuiceInst_s* own = &PinataActorOf(actor)->juice;
      avatar::avatarInstSetJuice(actor, own);
      pinatajuice::pinatajuiceInstConstruct(own, params->scene, &PinataActorParamsOf(params)->juice, actor, static_cast<uint32_t>(constructed->fromStream));
      return PassOn(actor, msg);
    }
    case kMsgLive:
      return HandleLiveMessage(actor, msg);
    case kMsgSceneReady:
      pinataactorNetSyncNotifyInserted(actor);
      support::supportPinataMsg_Send_ValueChanged(actor);
      return PassOn(actor, msg);
    case kMsgSceneRemove:
      return HandleSceneRemove(actor, msg);
    case kMsgLanded:
      return HandleLanded(actor, msg);
    case kMsgMarkOther:
      return HandleMarkOther(actor, msg);
    case kMsgAbilityQuery:
      return HandleAbilityQuery(actor, msg);
    case kMsgAbilityUse:
      return HandleAbilityUse(actor, msg);
    case kMsgPacked: {
      avatar::avatarInst_s* packed = actor::AsMsg<pinataactorMsgAvatar_s>(msg)->avatar;
      if (packed != actor || !IsLocal(actor)) {
        return PassOn(actor, msg);
      }
      SetStrategy(actor::ActorOf(packed)->strategy, kStrategyPacked);
      return PassOn(actor, msg);
    }
    case kMsgPackedOther:
      if (!IsLocal(actor)) {
        return PassOn(actor, msg);
      }
      SetStrategy(actor::ActorOf(actor::AsMsg<pinataactorMsgAvatar_s>(msg)->avatar)->strategy, kStrategyOtherPacked);
      return PassOn(actor, msg);
    case kMsgGateMoved:
      return HandleGateMoved(actor, msg);
    case kMsgGateChanged:
      return HandleGateChanged(actor, msg);
    case kMsgKill:
      return HandleKill(actor, msg);
    case kMsgGetFightAbility:
      pinataactorStatsGetFightAbility(actor, &actor::AsMsg<pinataactorMsgFightAbility_s>(msg)->fightAbility);
      return PassOn(actor, msg);
    case kMsgSetResident:
      return HandleSetResident(actor, msg);
    case kMsgGetParamsCount: {
      const int32_t count = stats::statsCommonGetParamsCount(OwnJuiceStats(actor));
      Arg(msg, 1) = static_cast<uint32_t>(count);
      if (count > 1 && avatar::avatarInstGetIsMature(actor) == 0) {
        Arg(msg, 1) = static_cast<uint32_t>(count / 2);
      }
      return PassOn(actor, msg);
    }
    case kMsgAccessoryAdd:
      Arg(msg, 3) = pinataactorAccessoryAddEx(actor, static_cast<int32_t>(Arg(msg, 1)), 0.0f, 1.0f, 0, 0, static_cast<int32_t>(Arg(msg, 2)));
      support::supportPinataMsg_Send_ValueChanged(actor);
      support::supportPinataMsg_Send_JournalEntryUnlock(static_cast<int32_t>(Arg(msg, 1)));
      return PassOn(actor, msg);
    case kMsgAccessoryRemove:
      Arg(msg, 2) = pinataactorAccessoryRemove(actor, static_cast<int32_t>(Arg(msg, 1)));
      support::supportPinataMsg_Send_ValueChanged(actor);
      return PassOn(actor, msg);
    case kMsgAccessoryRemoveAll:
      pinataactorAccessoryRemoveAll(actor, 1, 0);
      support::supportPinataMsg_Send_ValueChanged(actor);
      return PassOn(actor, msg);
    case kMsgAccessoryHas:
      Arg(msg, 2) = static_cast<uint32_t>(pinataactorAccessoryHasAccessory(actor, static_cast<int32_t>(Arg(msg, 1))));
      return PassOn(actor, msg);
    case kMsgTalkToPlayerStart: {
      if (support::supportPinataActorTalkToPlayerIsWaitingToTalk(actor) != 0 || support::supportPinataActorTalkToPlayerIsTalking(actor) != 0) {
        return PassOn(actor, msg);
      }
      // The two words stage 1 passes after the stand state are registers the function never reads.
      support::supportPinataMsgTalkToPlayerStart_s* talk = reinterpret_cast<support::supportPinataMsgTalkToPlayerStart_s*>(msg);
      support::supportPinataActorTalkToPlayerStart(actor, talk->speech, talk->wanted, static_cast<int32_t>(talk->a), static_cast<int32_t>(talk->b), reinterpret_cast<const uint8_t*>(talk->marker.get()));
      talk->talking = 1;
      return PassOn(actor, msg);
    }
    case kMsgTalkToPlayerStop:
      if (support::supportPinataActorTalkToPlayerIsTalking(actor) == 0 && support::supportPinataActorTalkToPlayerIsWaitingToTalk(actor) == 0) {
        return PassOn(actor, msg);
      }
      if (PinataActorOf(actor)->talkToPlayerData.state != 0 || PinataBodyOf(actor::ActorOf(actor)->body)->flags[kBodyFlagTalkPending] == 0) {
        support::supportPinataActorTalkToPlayerStop(actor);
      }
      reinterpret_cast<support::supportPinataMsgTalkToPlayerStop_s*>(msg)->taken = 1;
      return PassOn(actor, msg);
    case kMsgStrategy1141:
      SetStrategy(actor::ActorOf(actor)->strategy, kStrategyHeld);
      return PassOn(actor, msg);
    case kMsgGetResidentPinata: {
      if (avatar::avatarInstGetType(actor) != kTypePinata) {
        return PassOn(actor, msg);
      }
      actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
      if (body != nullptr && PinataBodyOf(body)->flags[kBodyFlagWantResident] == 0) {
        return PassOn(actor, msg);
      }
      pinataactorMsgResidentPinata_s* resident = actor::AsMsg<pinataactorMsgResidentPinata_s>(msg);
      resident->actor = actor;
      resident->found = 1;
      return PassOn(actor, msg);
    }
    case kMsgPlayerFocused: {
      const bool focused = reinterpret_cast<support::supportPinataMsgPlayer_s*>(msg)->player != nullptr;
      PinataBodyOf(actor::ActorOf(actor)->body)->flags[kBodyFlag1155] = focused ? 1 : 0;
      return PassOn(actor, msg);
    }
    case kMsgGateTimeout:
      return HandleGateTimeout(actor, msg);
    default:
      return PassOn(actor, msg);
  }
}
DETIP_NATIVE(sub_82509090, meHandleMessage);

}  // namespace detip::native::pinataactor
