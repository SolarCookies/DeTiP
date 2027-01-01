// entity_strategy_pinata_animal_id_doctorcallout, native: the DoctorCallout strategy: the doctor (tag 394) comes out to
// heal sick animals (stage 1 game/entity/entity_strategy/.../entity_strategy_pinata_animal_id_doctorcallout.cpp).

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/cam/cam.h"
#include "game/db/db_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_doctor.h"
#include "game/entity/entity_strategy/entity_strategy_pending_id02.h"
#include "game/entity/entity_strategy/entity_strategy_support.h"
#include "game/entity/entity_strategy/entity_strategy_support_id02.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/scene/scene_misc.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

using namespace strategy;
using namespace strategy::id02;

namespace {

constexpr int32_t kTagDoctor = 394;
constexpr uint32_t kServiceDoctor = 2;
constexpr uint32_t kServiceItemCallout = 16;
constexpr uint32_t kDoctorGoHome = 5;      // the doctor scene control's sub state that sends her home
constexpr int32_t kAppSceneStateRunning = 1;
constexpr uint32_t kVisibilityFlags = scene::kVisibilityCheckSolid | scene::kVisibilityCheckSkipConnection;  // the safe spot search's A* checks

// The sub states.
constexpr int32_t kSubStateWalk = 3;
constexpr int32_t kSubStateAtPatient = 4;
constexpr int32_t kSubStateQuote = 5;
constexpr int32_t kSubStateHeal = 18;
constexpr int32_t kSubStateCheer = 24;
constexpr int32_t kSubStateDisappointed = 40;
constexpr int32_t kSubStateGiveUp = 63;
constexpr int32_t kSubStateTreat = 169;

constexpr int32_t kQuoteTooExpensive = 53;
constexpr int32_t kQuoteAffordable = 58;
constexpr uint32_t kStatDoctorFree = 9052;  // the player's free doctor visits
constexpr uint32_t kAlertHealing = 54;
constexpr uint32_t kAlertGaveUp = 59;
constexpr uint32_t kQuoteRetryTicks = 5;
constexpr uint32_t kTextBufferSize = 2048;
constexpr int8_t kGiftKeyNone = -2;
constexpr int8_t kGiftKeyFour = 4;

constexpr uint32_t kMsgHealed = 128;            // +4 the box key, +5 nonzero when refused
constexpr uint32_t kMsgQuoteDeclined = 173;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgAvatarSmashed = 316;
constexpr uint32_t kMsgAvatarRemoved = 317;
constexpr uint32_t kMsgIsDoctorBusy = 560;      // +4 and +8 set while she has a patient
constexpr uint32_t kMsgQuoteAnswer = 584;       // +4 nonzero when accepted
constexpr uint32_t kMsgCheered = 598;
constexpr uint32_t kMsgMarkForCallout = 602;    // +4 the avatar
constexpr uint32_t kMsgIsPatientFree = 603;     // +4 the avatar, +8 the answer
constexpr uint32_t kMsgAvatarGoneToo = 604;
constexpr uint32_t kNoAlertYet = 0xEEEEEEEEu;   // the quote's alert before it was raised
constexpr uint32_t kNone = 0xFFFFFFFFu;

constexpr float kWalkUrgency = 1.5f;          // 0x820F5AA8
constexpr float kNearFactor = 1.25f;          // 0x821616CC
constexpr float kWaitSeconds = 5.0f;          // 0x820E6E90
constexpr float kFaceSeconds = 10.0f;         // 0x8210A9F4

// objMsg_e 128: a quote answered or a heal done on another box.
struct entityMsgDoctorHealed_s {
  obj::objMsg_s header;
  uint8_t key;      // +0x04 the box's session key
  uint8_t refused;  // +0x05 nonzero when refused
};

// The messages about an avatar (+4) with an answer or two (+4 and +8, or +8).
struct entityMsgDoctorAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +0x04
  uint32_t answer;                   // +0x08
};

struct entityMsgDoctorBusy_s {
  obj::objMsg_s header;
  uint32_t busy;      // +0x04
  uint32_t busyToo;   // +0x08
};

struct entityMsgDoctorQuoteAnswer_s {
  obj::objMsg_s header;
  int32_t accepted;   // +0x04
};

entityStrategyPinataAnimalDoctorCallout_s* Doctor(entityStrategyPinataAnimalInst_s* strategy) {
  return &strategy->_doctorCallout;
}

// The animal being healed.
avatar::avatarInst_s* Patient(const entityStrategyPinataAnimalInst_s* strategy) {
  return strategy->_now.target;
}

// The doctor's scene control (the garden's doctor workspace's controller).
scenecontrol::entitySceneControlPinataDoctorInst_s* DoctorControl(avatar::avatarInst_s* actor) {
  return reinterpret_cast<scenecontrol::entitySceneControlPinataDoctorInst_s*>(garden::gardenMainGetDoctorController(Garden(actor)));
}

// The doctor's juice can be interacted with again, told to the other boxes unless the running session has no host yet.
void InteractionPossibleAgain(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice == nullptr) {
    return;
  }
  juice->interactionPossible = 1;
  if (live::liveSessionsCurrentWaitsForHost() != 0) {
    return;
  }
  pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, 1, juice->floaticons.pulseActive);
}

// The player of the garden being played (the guest's while a guest's garden is), as the original inlines it.
player::playerInst_s* GardenPlayer() {
  if (player::playerMainGetGuestGardenPlayed(0) != 0 || player::playerMainGetGuestGardenPlayed(1) != 0) {
    player::playerInst_s* guest = player::playerMainGetGuest();
    if (guest != nullptr) {
      return guest;
    }
  }
  return player::playerMainGetPlayer();
}

// The box key of the signed in user's session, -1 without an entry.
uint32_t SignedInSessionKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return kNone;
  }
  return live::liveUserGroupGetSessionKey(user, 0);
}

void SetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, int32_t subState) {
  entityStrategyPinataAnimalIdDoctorCallout_meSetSubState(strategy, actor, body, static_cast<uint32_t>(subState));
}

// The size of an avatar's shape (its model's scale by its scale, z each, by its extent's bounding cylinder radius, made positive), 0
// without one.
float ShapeRadius(avatar::avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr) {
    return 0.0f;
  }
  const db::dbExtent_s* shape = static_cast<db::dbModelRuntime_s*>(model->runtime)->unit5;
  if (shape == nullptr) {
    return 0.0f;
  }
  return std::fabs(avatar->_model.scale.z * avatar->scale.z * shape->boundingCylinderRadius);
}

// meHealNextIllMarkedPinata(strategy): the doctor heads for the next ill animal (the one marked for her first): sub
// state 3, the heal time of her scene control and 5 seconds set; 1 then. Without one her scene control sends her home
// (5); 0.
int32_t meHealNextIllMarkedPinata(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  avatar::avatarInst_s* next = scenecontrol::entitySceneControlPinataDoctorGetNextAnimalToHeal(Garden(actor), &doctor->doctorWasDirectedtoPatient);
  strategy->_now.target = next;
  if (next == nullptr) {
    scenecontrol::entitySceneControlPinataDoctor_meSetSubState(DoctorControl(actor), kDoctorGoHome);
    return 0;
  }
  SetSubState(strategy, actor, ActorBody(actor), kSubStateWalk);
  doctor->complainingAboutPatientAccess = 0;
  doctor->giveUpOnPatientTimer = DoctorControl(actor)->giveUpOnPatientTime;
  doctor->cantReachPatientRetryTimer = kWaitSeconds;
  return 1;
}
DETIP_NATIVE(sub_824500C0, meHealNextIllMarkedPinata);

// The walk of sub state 3: the doctor heads for a safe spot near the patient (from 1.25 times its shape's size to that
// size plus twice her own, then twice as far), with the A* visibility flags overridden for the search; at the spot she
// stands. Without a spot or a walk she is trapped (18) unless the doctor control handles it.
void StartWalk(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, actor::actorMindInst_s* mind) {
  entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(AnimalMind(Actor(strategy)), 1);
  avatar::avatarInst_s* patient = Patient(strategy);
  scene::sceneVisibilityAStarDebug_s* visibility = scene::sceneVisibilityAStarGetDebug();
  visibility->overridden = 1;
  visibility->flags = kVisibilityFlags;
  const float nearest = ShapeRadius(patient) * kNearFactor;
  const float radius = ShapeRadius(patient);
  actor::actorBodyInst_s* ownBody = ActorBody(actor);
  const float size = BodySize(ownBody);
  const float farthest = size * 2.0f + radius;
  ml::mlVec patientPos;
  ml::mlVec spot;
  avatar::avatarPosGet(patient, &patientPos);
  // The original's r6 and r7 hold leftovers the callee does not read.
  uint32_t found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &patientPos, 0, 0, 1, 1, nearest, farthest);
  if (found == 0) {
    found = support::supportPinataActorStrategyDestinationSelectNearPoint(strategy, &spot, &patientPos, 0, 0, 1, 1, nearest, farthest * 2.0f);
  }
  visibility->overridden = 0;
  if (found != 0) {
    entityStrategyPinataAnimalMoveContext_s context;
    DefaultMoveContext(&context, strategy);
    context.moveMask = 3;
    context.urgency = kWalkUrgency;
    context.isWillingToCrossBoundaries = 1;
    context.moveCloseWhenFail = 1;
    context.ignoreCloseEnoughCheck = 1;
    if (meMoveToPosition(&context, &spot) != 0) {
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    }
  }
  if (scenecontrol::entitySceneControlDoctorTrappedHandler(Garden(actor)) != 0) {
    return;
  }
  SetSubState(strategy, actor, body, kSubStateHeal);
}

// The quote (5): the patient's service item comes off the shop lists and its cost is kept; the doctor can no longer be
// interacted with. A local player gets her line with the cost (58 when affordable, 53 not; the alert kept); a remote
// one's box is sent the quote.
void StartQuote(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor) {
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  support::supportPinataShopUnmarkAvatarForCallout(Patient(strategy), kServiceItemCallout);
  entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(Patient(strategy));
  doctor->healCost = static_cast<int32_t>(ui::uiGameShopCalloutGetCost(Patient(strategy)));
  pinataobj::pinataobjSetInteractionPossible(actor, 0);
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (pinatajuice::pinatajuiceGetLastDirectedByIsLocal(juice) == 0) {
    const uint8_t key = juice->lastDirectedBy;
    doctor->waitingForPlayer = key;
    support::supportPinataShopNetSyncHelpersSendQuote(key, kServiceDoctor, static_cast<uint32_t>(doctor->healCost), Patient(strategy));
    return;
  }
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  char16_t* text = ui::uiGetTextBuffer();
  gl::glStringUnicodePrintf(text, kTextBufferSize, u"%u", static_cast<uint32_t>(doctor->healCost));  // the format at 0x82134290
  const int32_t length = xapi::lstrlenW(text);
  ui::uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(length + 1));
  const int32_t line = player::playerCreditsGetCanAfford(GardenPlayer(), static_cast<uint32_t>(doctor->healCost)) != 0 ? kQuoteAffordable : kQuoteTooExpensive;
  doctor->alertId = line;
  doctor->alertHandle = game::gameEventSendCharacterFromTableArgList(kTagDoctor, static_cast<uint32_t>(line), Patient(strategy), nullptr, nullptr, args, 0);
  ui::uiLocTextArgListRelease(args);
}

// The quote answered or the doctor healed (128) for the box of the message: the quote's box is cleared, the doctor can
// be interacted with again, her juice's box key set to the signed in user's and she moves on. A healed message for the
// box her juice is with sets that key again.
void HandleHealed(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, const entityMsgDoctorHealed_s* msg) {
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  if (msg->key == doctor->waitingForPlayer && msg->refused == 0) {
    doctor->waitingForPlayer = 0;
    pinataobj::pinataobjSetInteractionPossible(actor, 1);
    JuiceOf(actor)->lastDirectedBy = static_cast<uint8_t>(SignedInSessionKey());
    meHealNextIllMarkedPinata(strategy);
  }
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (msg->key != juice->lastDirectedBy) {
    return;
  }
  juice->lastDirectedBy = static_cast<uint8_t>(SignedInSessionKey());
}

}  // namespace

// entityStrategyPinataAnimalIdDoctorCalloutCanDo(strategy): 1 for the doctor, else 0.
float entityStrategyPinataAnimalIdDoctorCalloutCanDo(entityStrategyPinataAnimalInst_s* strategy) {
  return Tag(Actor(strategy)) == kTagDoctor ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8244E990, entityStrategyPinataAnimalIdDoctorCalloutCanDo);

// entityStrategyPinataAnimalIdDoctorCalloutIntendToDo(strategy): 1 when there is an animal to heal (kept as the next
// target, whether it was marked for her kept too), else 0.
float entityStrategyPinataAnimalIdDoctorCalloutIntendToDo(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* patient = scenecontrol::entitySceneControlPinataDoctorGetNextAnimalToHeal(Garden(Actor(strategy)), &Doctor(strategy)->doctorWasDirectedtoPatient);
  strategy->_next.target = patient;
  return patient != nullptr ? 1.0f : 0.0f;
}
DETIP_NATIVE(sub_8244E9B8, entityStrategyPinataAnimalIdDoctorCalloutIntendToDo);

// entityStrategyPinataAnimalIdDoctorCalloutRelease(strategy): the sub state cleared; the doctor can be interacted with.
void entityStrategyPinataAnimalIdDoctorCalloutRelease(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  strategy->subState = 0;
  InteractionPossibleAgain(actor);
}
DETIP_NATIVE(sub_8244EB20, entityStrategyPinataAnimalIdDoctorCalloutRelease);

// entityStrategyPinataAnimalIdDoctorCallout_meHandleAvatarRemovalOrSmashing(strategy): the patient gone, the doctor's
// goals are cleared and she can be interacted with.
void entityStrategyPinataAnimalIdDoctorCallout_meHandleAvatarRemovalOrSmashing(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorMindGoalListClear(ActorMind(actor));
  strategy->_now.target = nullptr;
  InteractionPossibleAgain(actor);
}
DETIP_NATIVE(sub_82450168, entityStrategyPinataAnimalIdDoctorCallout_meHandleAvatarRemovalOrSmashing);

// entityStrategyPinataAnimalIdDoctorCalloutInit(strategy): the patient offered (cleared) becomes the target; the call
// out starts with no alert (-1), a 5 second wait and her scene control's heal time, the doctor can be interacted with,
// and she heads out (sub state 3) with her bookkeeping cleared.
void entityStrategyPinataAnimalIdDoctorCalloutInit(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  avatar::avatarInst_s* offered = strategy->_selectorTryToDoTargets.avatar;
  actor::actorBodyInst_s* body = ActorBody(actor);
  strategy->_selectorTryToDoTargets.avatar = nullptr;
  if (offered != nullptr) {
    strategy->_now.target = offered;
  }
  doctor->alertHandle = kNone;
  doctor->cantReachPatientRetryTimer = kWaitSeconds;
  doctor->giveUpOnPatientTimer = DoctorControl(actor)->giveUpOnPatientTime;
  doctor->complainingAboutPatientAccess = 0;
  doctor->waitingForPlayer = 0;
  InteractionPossibleAgain(actor);
  SetSubState(strategy, actor, body, kSubStateWalk);
  doctor->lastPosition = ml::mlVec{0.0f, 0.0f, 0.0f};
  doctor->notMovedTrackerDisabled = 0;
  doctor->notMovedDisplayingWarning = 0;
  doctor->doctorWasDirectedtoPatient = 0;
  strategy->quoteRetryTicks = 0;
}
DETIP_NATIVE(sub_8244EA28, entityStrategyPinataAnimalIdDoctorCalloutInit);

// entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(avatar): the doctor's service item for avatar is taken
// off the shop list of the doctor service's player (its gift slot key): a local player's cursor marker is told, a
// remote one's box sent the removal. Nothing for the keys -2 and 4.
void entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(avatar::avatarInst_s* avatar) {
  const int8_t slot = support::supportPinataServiceGetSlotKeys()[support::kServiceDoctor];
  const uint32_t key = static_cast<uint8_t>(slot);
  if (slot == kGiftKeyNone || slot == kGiftKeyFour) {
    return;
  }
  if (live::liveSessionInstIsUserLocal(0, key) == 0) {
    support::supportPinataShopNetSync_meSendRemoveCalloutItem(key, avatar);
    return;
  }
  // The cursors of the first scene running (the scene slots' state 1), null without one.
  app::appScene_s* scene = app::appSceneGetSceneInState(kAppSceneStateRunning);
  cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(scene);
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(key));
  if (cursor == nullptr) {
    return;
  }
  int32_t index = 0;
  if (support::supportPinataShopDeleteItemFromList(avatar, &index, kServiceDoctor) != 0) {
    cursor::cursorMarkerShopHandleItemOnListBeingRemoved(cursor::cursorInstGetMarker(cursor), index, avatar, kServiceDoctor);
  }
}
DETIP_NATIVE(sub_82450200, entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem);

// entityStrategyPinataAnimalIdDoctorCalloutTick(strategy): a declined quote retries after 5 ticks (5); without a patient
// the next one is taken. The walk (3) to the patient arrives at it (4, or the quote 5 when it was marked and she is in
// the played garden), or the doctor is trapped (18); at the patient she treats it (169); the quote (5) waits for its
// alert to be viewed, then a free visit or a debit treats the patient, else she moves on; the heal (18) counts down to
// the give up (63) and waits to walk again (3); the treatment (169) cheers (24) an animal still there; the cheer and
// disappointment (24, 40) move on to the next patient once the mind is done.
void entityStrategyPinataAnimalIdDoctorCalloutTick(entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  const uint32_t ticks = strategy->quoteRetryTicks;
  if (ticks != 0) {
    strategy->quoteRetryTicks = ticks - 1;
    if (ticks - 1 == 0) {
      SetSubState(strategy, actor, ActorBody(actor), kSubStateQuote);
    }
    return;
  }
  if (Patient(strategy) == nullptr && meHealNextIllMarkedPinata(strategy) == 0) {
    return;
  }
  switch (strategy->subState) {
    case kSubStateWalk: {
      uint32_t arrived = 0;
      if (entityStrategyPinataAnimalMoveTickX(strategy, &arrived) == 0) {
        return;
      }
      if (arrived == 0) {
        if (scenecontrol::entitySceneControlDoctorTrappedHandler(Garden(actor)) == 0) {
          SetSubState(strategy, actor, body, kSubStateHeal);
        }
        return;
      }
      doctor->complainingAboutPatientAccess = 0;
      if (Patient(strategy) == nullptr) {
        SetSubState(strategy, actor, body, kSubStateDisappointed);
        return;
      }
      if (doctor->doctorWasDirectedtoPatient == 0) {
        SetSubState(strategy, actor, body, kSubStateAtPatient);
        return;
      }
      if (app::appSceneWorkspaceGetGardenScene() != actor->scene) {
        return;
      }
      SetSubState(strategy, actor, body, kSubStateQuote);
      doctor->doctorWasDirectedtoPatient = 0;
      return;
    }
    case kSubStateAtPatient:
      SetSubState(strategy, actor, body, Patient(strategy) != nullptr ? kSubStateTreat : kSubStateDisappointed);
      return;
    case kSubStateQuote: {
      if (static_cast<int8_t>(doctor->waitingForPlayer) > 0) {
        return;
      }
      const uint32_t alert = doctor->alertHandle;
      if (alert == kNone || ui::uiGameAlertCheckViewed(alert) == 0) {
        return;
      }
      if (doctor->alertId != kQuoteTooExpensive && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctorFree, GardenPlayer()) != 0) {
        player::playerCreditsDebit(GardenPlayer(), static_cast<uint32_t>(doctor->healCost));
        SetSubState(strategy, actor, body, kSubStateTreat);
      } else {
        meHealNextIllMarkedPinata(strategy);
      }
      doctor->alertHandle = kNone;
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      return;
    }
    case kSubStateHeal: {
      const float step = Patient(strategy)->_timer.secs;
      if (TimerRunning(doctor->giveUpOnPatientTimer) && CountDown(doctor->giveUpOnPatientTimer, step)) {
        SetSubState(strategy, actor, body, kSubStateGiveUp);
        return;
      }
      if (!TimerRunning(doctor->cantReachPatientRetryTimer) || !CountDown(doctor->cantReachPatientRetryTimer, Patient(strategy)->_timer.secs)) {
        return;
      }
      doctor->cantReachPatientRetryTimer = kWaitSeconds;
      SetSubState(strategy, actor, body, kSubStateWalk);
      return;
    }
    case kSubStateTreat: {
      if (!GoalListEmpty(ActorMind(actor))) {
        return;
      }
      avatar::avatarInst_s* patient = Patient(strategy);
      if (patient == nullptr || support::supportPinataMsg_Send_IsAvailableForInteraction(patient) == 0) {
        SetSubState(strategy, actor, body, kSubStateDisappointed);
        return;
      }
      SetSubState(strategy, actor, body, kSubStateCheer);
      return;
    }
    case kSubStateCheer:
    case kSubStateDisappointed:
      if (GoalListEmpty(ActorMind(actor))) {
        meHealNextIllMarkedPinata(strategy);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244EB80, entityStrategyPinataAnimalIdDoctorCalloutTick);

// entityStrategyPinataAnimalIdDoctorCalloutMessage(strategy, msg): the patient going away (160, 316, 317, 604) is
// handled; the busy question (560) is answered; a healed message (128) and a declined quote (173) free the doctor, a
// quote answer (584) treats the patient or moves on; a patient marked for the call out (602) replaces a marked one and,
// on the walk, is put at the head of the heal list; the free question (603) answers whether the doctor is not on her
// way to the avatar.
void entityStrategyPinataAnimalIdDoctorCalloutMessage(entityStrategyPinataAnimalInst_s* strategy, obj::objMsg_s* msg) {
  avatar::avatarInst_s* actor = Actor(strategy);
  actor::actorBodyInst_s* body = ActorBody(actor);
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  auto* about = reinterpret_cast<entityMsgDoctorAvatar_s*>(msg);
  switch (msg->id) {
    case kMsgAvatarGone:
    case kMsgAvatarSmashed:
    case kMsgAvatarRemoved:
    case kMsgAvatarGoneToo:
      if (static_cast<avatar::avatarInst_s*>(about->avatar) == Patient(strategy)) {
        entityStrategyPinataAnimalIdDoctorCallout_meHandleAvatarRemovalOrSmashing(strategy);
      }
      return;
    case kMsgHealed:
      HandleHealed(strategy, actor, reinterpret_cast<const entityMsgDoctorHealed_s*>(msg));
      return;
    case kMsgQuoteDeclined:
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      if (doctor->alertHandle == kNoAlertYet || static_cast<int8_t>(doctor->waitingForPlayer) > 0) {
        strategy->quoteRetryTicks = kQuoteRetryTicks;
      }
      doctor->waitingForPlayer = 0;
      return;
    case kMsgIsDoctorBusy: {
      auto* busy = reinterpret_cast<entityMsgDoctorBusy_s*>(msg);
      if (Patient(strategy) != nullptr) {
        busy->busy = 1;
        busy->busyToo = 1;
      } else {
        busy->busy = 0;
      }
      return;
    }
    case kMsgIsPatientFree:
      about->answer = (Patient(strategy) == static_cast<avatar::avatarInst_s*>(about->avatar) && strategy->subState != kSubStateWalk) ? 0u : 1u;
      return;
    case kMsgMarkForCallout:
      support::supportPinataShopMarkAvatarForCallout(about->avatar, kServiceItemCallout);
      if (doctor->doctorWasDirectedtoPatient != 0) {
        support::supportPinataShopUnmarkAvatarForCallout(Patient(strategy), kServiceItemCallout);
        entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(Patient(strategy));
      }
      if (strategy->subState != kSubStateWalk) {
        return;
      }
      actor::actorMindGoalListClear(ActorMind(Actor(strategy)));
      if (doctor->doctorWasDirectedtoPatient == 0) {
        scenecontrol::entitySceneControlDoctorAddToHeadOfHealList(Patient(strategy), 0);
        doctor->doctorWasDirectedtoPatient = 1;
      }
      meHealNextIllMarkedPinata(strategy);
      return;
    case kMsgQuoteAnswer:
      if (reinterpret_cast<const entityMsgDoctorQuoteAnswer_s*>(msg)->accepted != 0) {
        SetSubState(strategy, actor, body, kSubStateTreat);
      } else {
        meHealNextIllMarkedPinata(strategy);
      }
      doctor->waitingForPlayer = 0;
      pinataobj::pinataobjSetInteractionPossible(actor, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244F1D8, entityStrategyPinataAnimalIdDoctorCalloutMessage);

// entityStrategyPinataAnimalIdDoctorCallout_meSetSubState(strategy, actor, body, subState): the walk (3); at the patient
// (4) its service item comes off the shop lists and her scene control forgets it drove to a first patient; the quote
// (5); the heal (18) raises its alert once and waits 5 seconds; the cheer (24) faces the camera and tells the patient
// (598); the disappointment (40); the give up (63) raises its alert, takes every marked patient off the lists and has
// her scene control send her home (5); the treatment (169) faces the patient for 10 seconds and gives it the medicine.
void entityStrategyPinataAnimalIdDoctorCallout_meSetSubState(entityStrategyPinataAnimalInst_s* strategy, avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, uint32_t subState) {
  actor::actorMindInst_s* mind = ActorMind(actor);
  entityStrategyPinataAnimalDoctorCallout_s* doctor = Doctor(strategy);
  strategy->subState = static_cast<int32_t>(subState);
  switch (static_cast<int32_t>(subState)) {
    case kSubStateWalk:
      StartWalk(strategy, actor, body, mind);
      return;
    case kSubStateAtPatient:
      support::supportPinataShopUnmarkAvatarForCallout(Patient(strategy), kServiceItemCallout);
      entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(Patient(strategy));
      DoctorControl(actor)->doctorDrivingToFirstPatient = 0;
      return;
    case kSubStateQuote:
      StartQuote(strategy, actor);
      return;
    case kSubStateHeal:
      if (doctor->complainingAboutPatientAccess == 0) {
        support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kAlertHealing, static_cast<uint32_t>(kTagDoctor), Patient(strategy));
        doctor->complainingAboutPatientAccess = 1;
      }
      doctor->cantReachPatientRetryTimer = kWaitSeconds;
      return;
    case kSubStateCheer: {
      ml::mlVec camera;
      cam::camMainGetPos(&camera);
      avatar::avatarInst_s* patient = Patient(strategy);
      obj::objMsg_s msg;
      obj::objMsgInit(&msg, kMsgCheered);
      actor::SendMsg(patient, &msg);
      support::supportPinataActorMindGoalAdd_TurnToFacePointX(mind, &camera, 0);
      AddTransitionGoal(mind, kTransitionCheer);
      return;
    }
    case kSubStateDisappointed:
      AddTransitionGoal(mind, kTransitionDisappoint);
      return;
    case kSubStateGiveUp: {
      support::supportPinataShopUnmarkAvatarForCallout(Patient(strategy), kServiceItemCallout);
      entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(Patient(strategy));
      support::supportPinataAlertCreateAlertWithAvatarNameAsArg(kAlertGaveUp, static_cast<uint32_t>(kTagDoctor), Patient(strategy));
      garden::gardenMain_s* garden = Garden(Actor(strategy));
      // Retail quirk: each marked patient is unmarked, but the service item taken off the lists is the current
      // patient's every time.
      for (avatar::avatarInst_s* next = scenecontrol::entitySceneControlPinataDoctorGetNextAnimalToHeal(garden, &doctor->doctorWasDirectedtoPatient); next != nullptr; next = scenecontrol::entitySceneControlPinataDoctorGetNextAnimalToHeal(garden, &doctor->doctorWasDirectedtoPatient)) {
        support::supportPinataShopUnmarkAvatarForCallout(next, kServiceItemCallout);
        entityStrategyPinataAnimalIdDoctorCallout_meRemoveServiceItem(Patient(strategy));
      }
      scenecontrol::entitySceneControlPinataDoctor_meSetSubState(DoctorControl(actor), kDoctorGoHome);
      return;
    }
    case kSubStateTreat:
      support::supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, Patient(strategy), kFaceSeconds);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      AddTransitionGoal(mind, kTransitionGiveDrugs);
      AddWaitForBodyFlag(mind, kBodyFlagIsStanding, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8244F7F8, entityStrategyPinataAnimalIdDoctorCallout_meSetSubState);

}  // namespace detip::native::entity
