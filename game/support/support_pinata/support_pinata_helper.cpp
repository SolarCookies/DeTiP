// support_pinata_helper, native: the garden helpers (the hired help and the village's characters): their working day,
// going home and arriving, the alerts they raise and being given money by the player. The money the player chose to
// give (g_supportPinataHelperGiveMoneyAmount, 0x82BA0BAC) and the word beside it the money dialog reads (0x83E9A1E8)
// are this file's (supportPinataHelperGiveMoneyAmount, supportPinataHelperGiveMoneyPending).

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_happymeter.h"
#include "game/entity/entity_mind/entity_mind_pinata/entity_mind_pinata_animal/entity_mind_pinata_animal_inst.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_seedos.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_stork.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::support {

using namespace world;

namespace fpu = ml::fpu;

namespace {

// The helper's body flags (pinataactorBodyInst_s.flags, by their offset from +1040).
constexpr uint32_t kBodyMayLeaveGarden = 80;          // +1120
constexpr uint32_t kBodyFlagsSaved[] = {17, 8, 23, 14};  // +1057, +1048, +1063, +1054
constexpr uint32_t kBodyFlag1063 = 23;
constexpr uint32_t kBodyGoingHome = 13;               // +1053
constexpr uint32_t kBodyAtHome = 11;                  // +1051
constexpr uint32_t kBodyLeftEarly = 117;              // +1157
constexpr uint32_t kBodyFired = 113;                  // +1153
constexpr uint32_t kBodyBeingPaid = 115;              // +1155
constexpr uint32_t kBodyUnavailable = 119;            // +1159
constexpr uint32_t kBodySentHome = 145;               // +1185
constexpr uint32_t kBodySentHomeAgain = 118;          // +1158
constexpr uint32_t kBodyNotWorking = 58;              // +1098

constexpr int32_t kStrategyGoHome = 1096;
constexpr uint32_t kStrategyDoctorAtHome = 1141;
constexpr int32_t kStrategyArriveGarden = 1217;

constexpr uint32_t kSurfaceTagGarden = 673;
constexpr float kSecondsToDays = std::bit_cast<float>(0x37422E45u);   // 0x82161198, 1 / 86400
constexpr float kQuartersScale = std::bit_cast<float>(0xC0800000u);   // 0x821611B8, -4
constexpr float kAlertInterval = std::bit_cast<float>(0x477D2000u);   // 0x82161C8C, 64800

constexpr int32_t kTagDastardos = 383;
constexpr uint32_t kHappyHomeEarly = 49;
constexpr int32_t kHappyHomeEarlyValue = 32000;

// The messages sent here: the helper left early (328), the helper was paid (619) and the A button set (296).
constexpr uint32_t kMsgHelperLeftEarly = 328;
constexpr uint32_t kMsgHelperPaid = 619;
constexpr uint32_t kMsgSetAButton = 296;
constexpr uint32_t kActionTalk = 19;

// The money dialog's character lines (a village shop's own, else the helper's), the gate alert's lines and the stats
// the payments count in.
constexpr uint32_t kLineGiveMoneyShop = 157;
constexpr uint32_t kLineGiveMoney = 76;
constexpr uint32_t kLineTrappedByGate = 190;
constexpr uint32_t kLineTrappedByGateDastardos = 191;
constexpr uint32_t kStatPaidShops = 9265;
constexpr uint32_t kStatPaidShopsOnce = 9264;
constexpr uint32_t kStatPaidHelpers = 9263;
constexpr uint32_t kStatPaidHelpersOnce = 9262;
constexpr uint32_t kStatDoctorHome = 4634;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The alert's live message, its channel, and the bits a game id takes at its start.
constexpr uint32_t kMsgAlert = 404;
constexpr uint32_t kPinataChannel = 6;
constexpr uint32_t kGameIdBits = 21;

// A message naming the helper (+4).
struct HelperMsg_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> helper;
};

// The A button message (296): the action group (+4), a cleared word, the action's data (+12) and a cleared word.
struct SetAButtonMsg_s {
  obj::objMsg_s header;
  uint32_t group;
  uint32_t unknown_08;
  Ptr<uint32_t> data;
  uint32_t unknown_10;
};

// What the money dialog's callback is handed: the helper and the cursor of the dialog (8 bytes on the guest).
struct GiveMoneyContext_s {
  Ptr<avatar::avatarInst_s> helper;
  Ptr<cursor::cursorInst_s> cursor;
};

// meAdjustSurfaceCosts(mind, willCrossReluctant, 1, !mayLeave): the garden boundary costs set for whether the actor
// may leave the garden now (pinatas of class 0 or 2 with a body ask the body).
void AdjustBoundaryCosts(actor::actorMindInst_s* mind) {
  avatar::avatarInst_s* const actor = mind->actor;
  const uint32_t state = actor->_pinata.tagClass;
  uint32_t mayLeave = 1;
  if (state == 0 || state == 2) {
    actor::actorBodyInst_s* const body = BodyOf(actor);
    if (body != nullptr) {
      mayLeave = BodyFlag(body, kBodyMayLeaveGarden);
    }
  }
  entity::entityMindPinataAnimalInst_s* const animal = AnimalMindOf(mind);
  entity::entityMindPinataAnimal_meAdjustSurfaceCosts(animal, animal->willCrossReluctantSurfaces, 1, mayLeave == 0 ? 1u : 0u);
}

// The tags (390 to 393, and 403) the money dialog treats as village shops.
bool IsVillageShopTag(int32_t tag) {
  return (tag >= 390 && tag <= 393) || tag == 403;
}

// The cursor of a helper's scene a dialog is shown on: the second one for the second controller.
cursor::cursorInst_s* DialogCursor(avatar::avatarInst_s* helper, uint32_t second) {
  const app::appScene_s* const scene = helper->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  const scene::scenePinataCursorTargets_s& cursors = PinataOf(scene)->cursorTargets;
  return second != 0 ? cursors.cursorOther.get() : cursors.cursorShown.get();
}

// The animal strategy of an actor.
entity::entityStrategyPinataAnimalInst_s* AnimalStrategyOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(StrategyOf(actor));
}

// The garden a pinata actor's juice belongs to (guest +2728).
garden::gardenMain_s* JuiceGarden(const avatar::avatarInst_s* actor) {
  return JuiceOf(actor)->garden;
}

// An asset id as the doubleword the original loads it as (its 8 bytes big endian).
uint64_t AidWord(const uint8_t* aid) {
  uint64_t value = 0;
  for (uint32_t i = 0; i < avatar::kAidSize; ++i) {
    value = (value << 8) | aid[i];
  }
  return value;
}

}  // namespace

// supportPinataHelperGiveMoneyAmount() and supportPinataHelperGiveMoneyPending() (native only): the amount the player
// chose to give (0x82BA0BAC) and the word the money dialog reads beside it (0x83E9A1E8).
int32_t& supportPinataHelperGiveMoneyAmount() {
  static int32_t amount = 0;
  return amount;
}

uint32_t& supportPinataHelperGiveMoneyPending() {
  static uint32_t pending = 0;
  return pending;
}

// supportPinataHelperRestrictMovementToGarden(actor): the helper's paths kept inside the garden: its boundary costs
// set unless it will cross the boundary, and the garden surface's costs set when that surface costs nothing to walk.
void supportPinataHelperRestrictMovementToGarden(avatar::avatarInst_s* actor) {
  actor::actorMindInst_s* const mind = MindOf(actor);
  if (entity::entityMindPinataAnimalInstGetWillCrossBoundarySurface(AnimalMindOf(mind)) == 0) {
    AdjustBoundaryCosts(mind);
  }
  const scene::scenePathObject_s* const paths = mind->actor->_pathObject.pathObject;
  bool free = true;
  if (paths != nullptr) {
    const astar::aStarInst_s* const search = paths->aStarInstance;
    if (search != nullptr) {
      const uint32_t surface = supportPinataSurfaceGetTypeFromTag(kSurfaceTagGarden) & 0xFFu;
      free = search->surfaces.costs[surface] == 0.0f;
    }
  }
  if (free) {
    entity::entityMindPinataAnimalInst_s* const animal = AnimalMindOf(mind);
    const uint32_t willCross = entity::entityMindPinataAnimalInstGetWillCrossBoundarySurface(animal);
    entity::entityMindPinataAnimal_meAdjustSurfaceCosts(animal, animal->willCrossReluctantSurfaces, willCross, 1);
  }
}
DETIP_NATIVE(sub_8257BED8, supportPinataHelperRestrictMovementToGarden);

// supportPinataHelperTryToGoHome(strategy): a garden family helper tries its go home strategy with its working flags
// cleared and its movement kept in the garden; the flags are put back after.
void supportPinataHelperTryToGoHome(entity::entityStrategyPinataAnimalInst_s* strategy) {
  avatar::avatarInst_s* const actor = strategy->_strategy.actor;
  actor::actorBodyInst_s* const body = BodyOf(actor);
  if (supportPinataTagIsGardenFamilyHelper(actor->_pinata.tag) == 0) {
    return;
  }
  const uint8_t goingHome = BodyFlag(body, kBodyGoingHome);
  if (goingHome == 0) {
    BodyFlag(body, kBodyGoingHome) = 1;
  }
  uint8_t saved[4];
  for (uint32_t i = 0; i < 4; ++i) {
    saved[i] = BodyFlag(body, kBodyFlagsSaved[i]);
  }
  for (uint32_t i = 0; i < 4; ++i) {
    if (saved[i] != 0) {
      BodyFlag(body, kBodyFlagsSaved[i]) = 0;
    }
  }
  BodyFlag(body, kBodyFlag1063) = 0;
  supportPinataHelperRestrictMovementToGarden(actor);
  AdjustBoundaryCosts(MindOf(actor));
  entity::entityStrategyPinataAnimalIgnoreBlockTimeNextTryToDo() = 1;
  entity::entityStrategyPinataSelectorTryToDo(strategy, kStrategyGoHome, &strategy->_selector);
  if (goingHome == 0) {
    BodyFlag(body, kBodyGoingHome) = 0;
  }
  for (uint32_t i = 0; i < 4; ++i) {
    if (saved[i] != 0) {
      BodyFlag(body, kBodyFlagsSaved[i]) = 1;
    }
  }
}
DETIP_NATIVE(sub_8257BFD0, supportPinataHelperTryToGoHome);

// supportPinataHelperSetWorkplaceAbilities(helper, value): the abilities a helper's workplace gives it switched on or
// off, the juice told (and the other boxes too, unless the box's own session is running and not ending).
void supportPinataHelperSetWorkplaceAbilities(avatar::avatarInst_s* helper, uint32_t value) {
  pinatajuice::pinatajuiceInst_s* const juice = JuiceOf(helper);
  if (juice != nullptr) {
    juice->interactionPossible = value;
    live::liveSessionInst_s* const session = live::liveSessionsGetByKey(0);
    if (session == nullptr || live::liveSessionInstGetState(session) == 0 || *live::liveSessionInstGetEnding(session) != 0) {
      pinatajuice::pinatajuiceNetSyncSendInteractionPossible(juice->avatar, value, juice->floaticons.pulseActive);
    }
  }
  supportPinataMsg_Send_AbilityModify(helper, 3, value);
  supportPinataMsg_Send_AbilityModify(helper, 4, value);
  supportPinataMsg_Send_AbilityModify(helper, 17, value);
  supportPinataMsg_Send_AbilityModify(helper, 2, value);
  supportPinataMsg_Send_AbilityModify(helper, 1, value);
  supportPinataMsg_Send_AbilityModify(helper, 115, value);
}
DETIP_NATIVE(sub_8257C110, supportPinataHelperSetWorkplaceAbilities);

// supportPinataHelperGetQuartersOfWorkDayRemaining(helper): from the time of day and the helper's work day start and
// end (an end before the start runs past midnight), 1 less the quarters of the day left (truncated, the quarters
// negative); 0 outside it.
int32_t supportPinataHelperGetQuartersOfWorkDayRemaining(avatar::avatarInst_s* helper) {
  const pinata::pinataClockState_s* const clock = garden::gardenMainGetClockState(garden::gardenMainGetGarden());
  supportPinataTimeCtrl_s* const schedule = &PinataBodyOf(BodyOf(helper))->timeCtrl;
  float now = clock->time * kSecondsToDays;
  float start = 0.0f;
  float end = 0.0f;
  supportPinataTimeCtrl_meGetEventTime(schedule, 0, 0, &start);
  supportPinataTimeCtrl_meGetEventTime(schedule, 0, 1, &end);
  // The branches test as the original does: a NaN takes the wrap round and is not outside the day.
  if (!(start <= end)) {
    if (!(now >= end)) {
      now += 1.0f;
    }
    end += 1.0f;
  }
  if (now <= start || now > end) {
    return 0;
  }
  const float quarters = (end - now) / (end - start) * kQuartersScale;
  return 1 - fpu::ConvertToInt32TowardZero(static_cast<double>(quarters));
}
DETIP_NATIVE(sub_8257C1F0, supportPinataHelperGetQuartersOfWorkDayRemaining);

// supportPinataHelperSendHomeEarly(helper, reason): the helper stops working: unavailable, its workplace abilities off;
// for reason 0 its happy meter takes the early home event of the quarters left, 1 marks it sent home, 2 tells the
// scene.
void supportPinataHelperSendHomeEarly(avatar::avatarInst_s* helper, uint32_t reason) {
  actor::actorBodyInst_s* const body = BodyOf(helper);
  BodyFlag(body, kBodyUnavailable) = 1;
  supportPinataMsg_Send_SetIsUnavailableForInteractionExtra(helper, 1);
  supportPinataHelperSetWorkplaceAbilities(helper, 0);
  if (reason < 1) {
    const int32_t quarters = supportPinataHelperGetQuartersOfWorkDayRemaining(helper);
    if (quarters == 0) {
      return;
    }
    const uint32_t index = static_cast<uint32_t>(quarters - 1);
    const uint32_t event = index <= 3 ? kHappyHomeEarly + index : kHappyHomeEarly;
    entity::entityBodyPinataInst_s* const pinataBody = EntityBodyOf(body);
    entity::entityBodyPinataAddHappyMeterEvent(pinataBody, &pinataBody->_happyMeter, event, kHappyHomeEarlyValue);
  } else if (reason == 1) {
    BodyFlag(body, kBodySentHome) = 1;
    BodyFlag(body, kBodySentHomeAgain) = 1;
  } else if (reason < 3) {
    BodyFlag(body, kBodyLeftEarly) = 1;
    HelperMsg_s msg;
    MsgInit(msg, kMsgHelperLeftEarly);
    msg.helper = helper;
    scene::sceneObjMsgSendToAllInScene(helper->scene, &msg.header);
  }
}
DETIP_NATIVE(sub_8257C2D8, supportPinataHelperSendHomeEarly);

// supportPinataHelperArriveAtHome(helper): a helper got home: the village helpers report to the village (or leave,
// when they left early or were fired), the doctor, tinker, builder, Seedos, Dastardos, the stork and Dedos run their
// own arrival, and the rest leave the scene.
void supportPinataHelperArriveAtHome(avatar::avatarInst_s* helper) {
  actor::actorBodyInst_s* const body = BodyOf(helper);
  BodyFlag(body, kBodyNotWorking) = 0;
  const int32_t tag = helper->_pinata.tag;
  switch (static_cast<uint32_t>(tag) - 382u) {
    case 0:
    case 4:
    case 7:
    case 15:
    case 16:
    case 17: {
      auto* const control = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataHelpersInst_s*>(garden::gardenMainGetHelpersController(JuiceGarden(helper)));
      entity::scenecontrol::entitySceneControlPinataHelpersHelperTypeList_s* const lists = control->helperTypeList;
      const int32_t index = entity::scenecontrol::meGetIndexFromHelperTag(lists, tag);
      if (index >= 0) {
        BodyFlag(body, kBodyAtHome) = 1;
        if (BodyFlag(body, kBodyLeftEarly) != 0 || BodyFlag(body, kBodyFired) != 0) {
          scene::sceneAvatarRemoveInstX(helper);
        } else {
          entity::scenecontrol::entitySceneControlPinataHelperArrivedAtVillage(control, &control->helperTypeList->type.get()[index], helper);
        }
      }
      entity::scenecontrol::meCheckTotals(control->helperTypeList);
      return;
    }
    case 12: {
      auto* const doctor = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataDoctorInst_s*>(garden::gardenMainGetDoctorController(PinataOf(helper->scene)->garden));
      actor::actorStrategyInstSetStrategyId(StrategyOf(helper), kStrategyDoctorAtHome);
      if (doctor == nullptr || entity::scenecontrol::entitySceneControlPinataDoctorGetActor(doctor) != helper) {
        return;
      }
      if (supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDoctorHome, player::playerInstGetCurrentPlayer()) == 0) {
        supportPinataMsg_Send_SetClearPlayerStat(kStatDoctorHome, 1);
      }
      entity::scenecontrol::entitySceneControlPinataDoctor_meSetSubState(doctor, 2);
      return;
    }
    case 19:
      entity::scenecontrol::entitySceneControlPinataBuilderArrivedAtGreasySpoon(helper);
      return;
    case 6: {
      auto* const tinker = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataTinkerInst_s*>(garden::gardenMainGetTinkerController(PinataOf(helper->scene)->garden));
      if (tinker != nullptr && entity::scenecontrol::entitySceneControlPinataTinkerGetActor(tinker) == helper) {
        entity::scenecontrol::entitySceneControlPinataTinker_meSetSubState(tinker, 7);
      }
      return;
    }
    case 5:
      entity::scenecontrol::entitySceneControlPinataSeedosHasGotHome(helper);
      return;
    case 20:
      entity::scenecontrol::entitySceneControlPinataDastardosAtHomeInit(StrategyOf(helper));
      return;
    case 3:
      entity::scenecontrol::entitySceneControlPinataStorkAtHomeInit(helper);
      return;
    case 1:
      entity::scenecontrol::entitySceneControlPinataDedosArrivedHome(helper);
      return;
    default:
      if (helper->deleteListNode.prevPtr == nullptr) {
        scene::meRecursiveRemove(helper->tickTreeNode.childPtr, helper);
        scene::meRemoveInst(helper);
      }
      return;
  }
}
DETIP_NATIVE(sub_8257C3D8, supportPinataHelperArriveAtHome);

// supportPinataHelperArriveAtGarden(helper): a helper got to the garden and starts on its work: its own strategy for
// some, the doctor's and Dastardos's scene controls for theirs, and whatever it can do for the rest.
void supportPinataHelperArriveAtGarden(avatar::avatarInst_s* helper) {
  const int32_t tag = helper->_pinata.tag;
  switch (static_cast<uint32_t>(tag) - 385u) {
    case 0: {
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(helper);
      entity::entityStrategyPinataSelectorTryToDo(strategy, kStrategyArriveGarden, &strategy->_selector);
      return;
    }
    case 2: {
      const uint32_t id = entity::scenecontrol::entitySceneControlPinataSeedosGetInsideGardenStrategy(JuiceGarden(helper));
      entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(helper);
      entity::entityStrategyPinataSelectorTryToDo(strategy, static_cast<int32_t>(id), &strategy->_selector);
      return;
    }
    case 9: {
      auto* const doctor = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataDoctorInst_s*>(garden::gardenMainGetDoctorController(JuiceGarden(helper)));
      entity::scenecontrol::entitySceneControlPinataDoctor_meSetSubState(doctor, 4);
      return;
    }
    case 17: {
      entity::scenecontrol::entitySceneControlPinataDastardosWorkspace_s* const control = garden::gardenMainGetDastardosWorkspace(PinataOf(helper->scene)->garden);
      const entity::scenecontrol::entitySceneControlPinataDastardosInst_s* const dastardos = control->dastardosControllerInst;
      const avatar::avatarInst_s* const owner = dastardos != nullptr ? dastardos->dastardosActor.get() : nullptr;
      if (owner == helper) {
        entity::scenecontrol::entitySceneControlPinataDastardosDoSomething(control);
        return;
      }
      break;
    }
    default:
      break;
  }
  entity::entityStrategyPinataAnimalInst_s* const strategy = AnimalStrategyOf(helper);
  entity::entityStrategyPinataSelectorDoSomething(strategy, &strategy->_selector);
}
DETIP_NATIVE(sub_8257C630, supportPinataHelperArriveAtGarden);

// supportPinataHelperGiveMoneyStart(helper, second): the player starts giving the helper money: the money dialog of the
// helper's cursor opens (the credits shown) and Dastardos's character table talks, ending in
// supportPinataHelperGiveMoneyEnd. Returns the talk's game event (the star menu keeps it as the dialog's event).
// Retail quirk: without a cursor the dialog flags are read and written at guest address 3760; natively a missing
// cursor stops the program.
uint32_t supportPinataHelperGiveMoneyStart(avatar::avatarInst_s* helper, uint32_t second) {
  actor::actorBodyInst_s* const body = BodyOf(helper);
  const int32_t tag = helper->_pinata.tag;
  supportPinataHelperGiveMoneyAmount() = 0;
  BodyFlag(body, kBodyBeingPaid) = 1;
  supportPinataHelperGiveMoneyPending() = 0;
  if (IsLocal(helper)) {
    supportPinataMsg_Send_HelperBeingGivenMoney(helper);
  }
  const uint32_t event = IsVillageShopTag(tag) ? kLineGiveMoneyShop : kLineGiveMoney;
  cursor::cursorInst_s* const cursor = DialogCursor(helper, second);
  if (*cursor::cursorInstGetInDialog(cursor) == 0) {
    *cursor::cursorInstGetInDialog(cursor) = 1;
    *cursor::cursorInstGetCameraLockCount(cursor) = *cursor::cursorInstGetCameraLockCount(cursor) + 1;
  }
  ui::uiGameShowCredits(second);
  if (second != 0) {
    ui::uiGameAddSubjectLineWarning();
  }
  auto* const context = static_cast<GiveMoneyContext_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(GiveMoneyContext_s))));
  context->helper = helper;
  context->cursor = cursor;
  const uint32_t user = pad::padInfoGetUser(cursor::cursorInstGetPad(cursor));
  return game::gameEventSendCharacterFromTableEx(static_cast<uint32_t>(kTagDastardos), event, kNone, 0, helper, 0, supportPinataHelperGiveMoneyEnd, context, nullptr, 0, 0, 0, 1, kNone, 0, user);
}
DETIP_NATIVE(sub_8257C798, supportPinataHelperGiveMoneyStart);

// supportPinataHelperGiveMoneyEnd(context, result): the money dialog closed: a chosen amount is paid (debited from the
// player and counted in the stats here, requested from the host on a client), the helper is released and told, and
// the dialog's cursor flags and the credits close.
void supportPinataHelperGiveMoneyEnd(void* context, uint32_t result) {
  auto* const money = static_cast<GiveMoneyContext_s*>(context);
  avatar::avatarInst_s* const helper = money->helper;
  cursor::cursorInst_s* const cursor = money->cursor;
  const int32_t amount = supportPinataHelperGiveMoneyAmount();
  actor::actorBodyInst_s* const body = BodyOf(helper);
  const int32_t tag = helper->_pinata.tag;
  if (result != 0 && static_cast<int32_t>(result) != 2 && amount > 0) {
    if (IsLocal(helper)) {
      if (supportPinataMsg_Send_GiveMoney(helper, static_cast<uint32_t>(amount)) != 0) {
        if (player::playerInstGetCurrentPlayer() != nullptr) {
          player::playerCreditsDebit(player::playerInstGetCurrentPlayer(), static_cast<uint32_t>(amount));
        }
      }
      if (IsVillageShopTag(tag)) {
        supportPinataMsg_IncPlayerStat(kStatPaidShops, static_cast<uint32_t>(amount));
        supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPaidShopsOnce);
      } else {
        supportPinataMsg_IncPlayerStat(kStatPaidHelpers, static_cast<uint32_t>(amount));
        supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPaidHelpersOnce);
      }
    } else {
      supportPinataActorInteractionNetSyncSendGiveCashRequest(helper, static_cast<uint32_t>(amount));
    }
  }
  BodyFlag(body, kBodyBeingPaid) = 0;
  supportPinataActorInteractionNetSyncSendReleaseControl(helper, 0);
  HelperMsg_s msg;
  MsgInit(msg, kMsgHelperPaid);
  msg.helper = helper;
  SendMsg(helper, msg);
  if (*cursor::cursorInstGetInDialog(cursor) != 0) {
    *cursor::cursorInstGetInDialog(cursor) = 0;
    *cursor::cursorInstGetCameraLockCount(cursor) = *cursor::cursorInstGetCameraLockCount(cursor) - 1;
  }
  ui::uiGameCloseCredits();
  gl::glMemFree(context);
}
DETIP_NATIVE(sub_8257C920, supportPinataHelperGiveMoneyEnd);

// supportPinataHelperSendOutOfWorkAlert(helper, strategy): the out of work alert raised for the helper, at most once
// every 64800 seconds of the player's time (the last one kept in the strategy's _helperAlert, +0x18CC).
void supportPinataHelperSendOutOfWorkAlert(avatar::avatarInst_s* helper, entity::entityStrategyPinataAnimalInst_s* strategy) {
  player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const float last = strategy->_helperAlert.lastOutOfWorkAlert;
  const float now = player::playerInstGetDemoValue(player);
  if (!(last == 0.0f)) {
    if (now - last < kAlertInterval) {
      return;
    }
  }
  meSendAlert(helper, stats::statsActorMovementGetAnimAid1);
  strategy->_helperAlert.lastOutOfWorkAlert = now;
}
DETIP_NATIVE(sub_8257CAB8, supportPinataHelperSendOutOfWorkAlert);

// supportPinataHelperSendIsTrappedByGateAlert(helper): the helper's character says it is trapped by a gate (Dastardos
// has his own line).
void supportPinataHelperSendIsTrappedByGateAlert(avatar::avatarInst_s* helper) {
  const int32_t tag = helper->_pinata.tag;
  const uint32_t line = tag == kTagDastardos ? kLineTrappedByGateDastardos : kLineTrappedByGate;
  game::gameEventSendCharacterFromTableEx(static_cast<uint32_t>(tag), line, kNone, helper, 0, 0, 0, 0, nullptr, 0, 0, 0, 1, kNone, 0, kNone);
}
DETIP_NATIVE(sub_8257CB80, supportPinataHelperSendIsTrappedByGateAlert);

// supportPinataHelperSetAButtonToTalk(inst): the instance told its A button action is talk (message 296), then the
// talk action modified.
void supportPinataHelperSetAButtonToTalk(avatar::avatarInst_s* inst) {
  uint32_t data[4] = {};
  SetAButtonMsg_s msg;
  MsgInit(msg, kMsgSetAButton);
  msg.unknown_08 = 0;
  msg.group = 3;
  msg.data = data;
  msg.unknown_10 = 0;
  SendMsg(inst, msg);
  data[0] = kActionTalk;
  supportPinataMsg_Send_ActionModify(inst, 3, 0, data);
}
DETIP_NATIVE(sub_8257CBF8, supportPinataHelperSetAButtonToTalk);

// meSendAlert(helper, check): an alert of the helper's stats: when check(stats, aid) finds one, a box that is no client
// plays the character's alert and sends it to the session (the helper's game id and the aid). Retail quirk: the stats
// unit is closed without a null check.
void meSendAlert(avatar::avatarInst_s* helper, supportPinataHelperAlertCheckFunc check) {
  uint8_t aid[avatar::kAidSize];
  const int32_t tag = helper->_pinata.tag;
  stats::statsManagerUnit_s* const unit = stats::meLoadStats(tag);
  if (check(UnitStats(unit), aid) != 0 && live::liveSessionInstIsClient(0) == 0) {
    game::gameEventSendCharacter(static_cast<uint32_t>(tag), aid, helper, nullptr, 0, 0, 0, -1, 0, -1, 0);
    auto* const buffer = static_cast<uint8_t*>(live::meLiveMsgsInstGetDataBuffer(1));
    net::netPackCommonAvatarTo(buffer, &AsObj(helper)->_id.complete, 0, 1);
    const uint32_t bits = net::netPackPinataCompressXUIDTo(buffer, AidWord(aid), kGameIdBits);
    live::liveSessionGroupSendMessage(live::liveSessionsGetByKey(0), 2, kNone, 1, kMsgAlert, kPinataChannel, nullptr, buffer, bits + kGameIdBits, 0);
    live::meLiveMsgsInstReleaseDataBuffer(buffer);
  }
  StatsClose(unit);
}
DETIP_NATIVE(sub_8257CC80, meSendAlert);

}  // namespace detip::native::support
