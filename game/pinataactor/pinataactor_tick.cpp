// pinataactor_tick, native: the pinata actor's tick: the pause while a cutscene plays, the mate and feeling checks, the
// actor tick, the state transition goal, the water test, the fades the actor keeps between 0 and 1 (its colour blend
// timers, the light scalar and the angry amount), the accessories, the float icon of a remote pinata and the finished
// rename check.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/actor/actor_mind_goal.h"
#include "game/cheats/cheats_pinatas.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/pinataactor/pinataactor.h"
#include "game/pinataactor/pinataactor_pending.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/pinatajuice/pinatajuice.h"
#include "ml/ml_colour.h"

namespace detip::native::pinataactor {

namespace {

constexpr float kFadeRate = 0.15f;      // a second, 0x82161138 (0x3E19999A)
constexpr float kSlowFadeRate = 0.03f;  // 0x82161830 (0x3CF5C28F)
constexpr float kAttentionFall = 0.3f;  // 0x8210AA10 (0x3E99999A)
constexpr float kTintRate = 2.0f;       // 0x820E6F80
constexpr float kWaterSurfaceY = -2.95f;  // 0x821611F0 (0xC03CCCCD)

// The cutscene flag that keeps the avatars running through a cutscene.
constexpr uint32_t kCutsceneKeepRunning = 0x80;

// The state transition goal names (0x820D6048, 128 bytes each), by supportPinataActorStateTransition_e.
constexpr const char* kStateTransitionNames[] = {
    "supportPinataActorStateTransition_None",
    "supportPinataActorStateTransition_BagWalkEmpty",
    "supportPinataActorStateTransition_Beg",
    "supportPinataActorStateTransition_BendDown",
    "supportPinataActorStateTransition_Call",
    "supportPinataActorStateTransition_Cheer",
    "supportPinataActorStateTransition_Clap",
    "supportPinataActorStateTransition_ClawDoor",
    "supportPinataActorStateTransition_ClickFingers",
    "supportPinataActorStateTransition_CloseGate",
    "supportPinataActorStateTransition_Cocoon",
    "supportPinataActorStateTransition_CoinGrab",
    "supportPinataActorStateTransition_CollectSweets",
    "supportPinataActorStateTransition_Concentrate",
    "supportPinataActorStateTransition_Confused",
    "supportPinataActorStateTransition_CoughUp",
    "supportPinataActorStateTransition_CoughUpSoil",
    "supportPinataActorStateTransition_Cry",
    "supportPinataActorStateTransition_Dance",
    "supportPinataActorStateTransition_DestroyKick",
    "supportPinataActorStateTransition_DestroyPunch",
    "supportPinataActorStateTransition_Dig",
    "supportPinataActorStateTransition_Disappoint",
    "supportPinataActorStateTransition_Dizzied",
    "supportPinataActorStateTransition_Drink",
    "supportPinataActorStateTransition_DryUpTarget",
    "supportPinataActorStateTransition_EarAche",
    "supportPinataActorStateTransition_Eat",
    "supportPinataActorStateTransition_Explode",
    "supportPinataActorStateTransition_Fidget",
    "supportPinataActorStateTransition_Fight",
    "supportPinataActorStateTransition_Flirt",
    "supportPinataActorStateTransition_Fly",
    "supportPinataActorStateTransition_FlyQuick",
    "supportPinataActorStateTransition_GiveDrugs",
    "supportPinataActorStateTransition_GiveProp",
    "supportPinataActorStateTransition_Groom",
    "supportPinataActorStateTransition_Harvest",
    "supportPinataActorStateTransition_HarvestMiss",
    "supportPinataActorStateTransition_HeadButt",
    "supportPinataActorStateTransition_Hiding",
    "supportPinataActorStateTransition_HidingOutOf",
    "supportPinataActorStateTransition_Hit",
    "supportPinataActorStateTransition_Hidden",
    "supportPinataActorStateTransition_Howl",
    "supportPinataActorStateTransition_HumanRocket",
    "supportPinataActorStateTransition_Investigate",
    "supportPinataActorStateTransition_JumpInHat",
    "supportPinataActorStateTransition_Impact",
    "supportPinataActorStateTransition_KillAnimal",
    "supportPinataActorStateTransition_KnockAndHide",
    "supportPinataActorStateTransition_KnockBack",
    "supportPinataActorStateTransition_KnockOnDoor",
    "supportPinataActorStateTransition_Laugh",
    "supportPinataActorStateTransition_Listen",
    "supportPinataActorStateTransition_MakeCoins",
    "supportPinataActorStateTransition_Mow",
    "supportPinataActorStateTransition_MowInto",
    "supportPinataActorStateTransition_MowOut",
    "supportPinataActorStateTransition_MowStand",
    "supportPinataActorStateTransition_MowTurn",
    "supportPinataActorStateTransition_OpenGate",
    "supportPinataActorStateTransition_Paralysed",
    "supportPinataActorStateTransition_Path",
    "supportPinataActorStateTransition_PathQuick",
    "supportPinataActorStateTransition_Patrol",
    "supportPinataActorStateTransition_Perch",
    "supportPinataActorStateTransition_PerchQuick",
    "supportPinataActorStateTransition_PerformTrick",
    "supportPinataActorStateTransition_PickUp",
    "supportPinataActorStateTransition_PickUpNothing",
    "supportPinataActorStateTransition_PlantSeed",
    "supportPinataActorStateTransition_Point",
    "supportPinataActorStateTransition_PointAndLaugh",
    "supportPinataActorStateTransition_PointToAlert",
    "supportPinataActorStateTransition_PopState",
    "supportPinataActorStateTransition_PretendAttack",
    "supportPinataActorStateTransition_PretendDie",
    "supportPinataActorStateTransition_ProduceReady",
    "supportPinataActorStateTransition_Puzzled",
    "supportPinataActorStateTransition_RemoveSurface",
    "supportPinataActorStateTransition_Rest",
    "supportPinataActorStateTransition_RiseFromGround",
    "supportPinataActorStateTransition_Roar",
    "supportPinataActorStateTransition_RotTarget",
    "supportPinataActorStateTransition_Scare",
    "supportPinataActorStateTransition_Scared",
    "supportPinataActorStateTransition_ShakeFist",
    "supportPinataActorStateTransition_ShakeHead",
    "supportPinataActorStateTransition_Shrug",
    "supportPinataActorStateTransition_Sick",
    "supportPinataActorStateTransition_SideStepLeft",
    "supportPinataActorStateTransition_SideStepRight",
    "supportPinataActorStateTransition_Sleep",
    "supportPinataActorStateTransition_SneakToTarget",
    "supportPinataActorStateTransition_SpecialOnTarget",
    "supportPinataActorStateTransition_Squash",
    "supportPinataActorStateTransition_Stamp",
    "supportPinataActorStateTransition_Stand",
    "supportPinataActorStateTransition_StandQuick",
    "supportPinataActorStateTransition_Strafe",
    "supportPinataActorStateTransition_Study",
    "supportPinataActorStateTransition_Stunned",
    "supportPinataActorStateTransition_TakeProp",
    "supportPinataActorStateTransition_Talk",
    "supportPinataActorStateTransition_TalkToRuffians",
    "supportPinataActorStateTransition_Taunt",
    "supportPinataActorStateTransition_TestAnim",
    "supportPinataActorStateTransition_Throw",
    "supportPinataActorStateTransition_TimeBomb",
    "supportPinataActorStateTransition_Tinker",
    "supportPinataActorStateTransition_Tiptoe",
    "supportPinataActorStateTransition_TouchPlant",
    "supportPinataActorStateTransition_Turn",
    "supportPinataActorStateTransition_Vandalise",
    "supportPinataActorStateTransition_Victory",
    "supportPinataActorStateTransition_WagFinger",
    "supportPinataActorStateTransition_Walk",
    "supportPinataActorStateTransition_WalkBackwards",
    "supportPinataActorStateTransition_Water",
    "supportPinataActorStateTransition_Wave",
    "supportPinataActorStateTransition_WeedMistake",
    "supportPinataActorStateTransition_WeedOk",
    "supportPinataActorStateTransition_Whisper",
    "supportPinataActorStateTransition_Max",
    "supportPinataActorStateTransition_Achieved",
    "supportPinataActorStateTransition_Failed",
};
constexpr uint32_t kGoalNameSize = 64;  // the goal's transition name field, 63 characters and the terminator

// The goal a state transition is reached with.
constexpr uint32_t kGoalStateTransition = 38;  // actorMindGoalId_GoToStateUsingButtons

// The actor types (avatarInstGetType) the tick tells apart, and the object type the mate check skips (objInst_s.tag 2).
constexpr uint32_t kTypePinata = 0;
constexpr uint32_t kTypeAnimal = 2;
constexpr uint32_t kObjTagSkipsMate = 2;

constexpr int32_t kTagMateHistory = 135;  // checked every tick until the player's history has the event
constexpr uint32_t kMateTickMask = 0x3F;  // the mate check runs when the scene's tick matches the actor's in 6 bits
constexpr uint32_t kMsgAttention = 446;   // pinataactorMsgFloat_s: answers above 0 raise the angry amount
constexpr uint32_t kRelationType3 = 3;  // the juice relation whose absence sets the body flag byte 68
constexpr uint32_t kRemoteIcon = 16;
constexpr int32_t kRemoteIconPriority = 16;   // at least this with an icon
constexpr int32_t kRemoteNoIconPriority = 15;  // without one
constexpr int32_t kVerifyPending = 4304;
constexpr int32_t kVerifyNoResult = 997;
constexpr int32_t kPondKind = 23;             // the diggable surface kind of a pond
constexpr uint8_t kHitResultValid = 1;

// A fade toward 1 by step times rate, clamped to 1; whether it moved.
bool FadeUp(float* field, float step, float rate) {
  const float value = *field;
  if (!(value < 1.0f)) {
    return false;
  }
  const float next = value + step * rate;
  *field = std::min(1.0f, next);
  return true;
}

// A fade toward 0 by step times rate, clamped to 0; whether it moved.
bool FadeDown(float* field, float step, float rate) {
  const float value = *field;
  if (!(value > 0.0f)) {
    return false;
  }
  const float next = value - step * rate;
  *field = std::max(next, 0.0f);
  return true;
}

// The mate check, every 64th scene tick for this actor (or every tick for tag 135 until the player's history has its
// event): for a local actor in the garden with requirements, whether it could mate and the feeling that gives.
void TickMateCheck(avatar::avatarInst_s* actor, int32_t tag) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr || actor::AsObj(actor)->tag == kObjTagSkipsMate) {
    return;
  }
  pinataactorInst_s* self = PinataActorOf(actor);
  const uint32_t sceneTick = app::appSceneGetPinataSceneTick(avatar::avatarInstGetScene(actor));
  if (((sceneTick ^ self->mateTick) & kMateTickMask) != 0) {
    if (tag != kTagMateHistory || player::playerHistoryGetEventCount(player::playerInstGetHistory(player), 0, kTagMateHistory) != 0) {
      return;
    }
  }
  const requirements::requirementsManagerUnit_s* requirements = self->juice.requirementsUnit;
  if (requirements == nullptr || requirements->requirements[3] == nullptr || avatar::avatarInstGetIsMature(actor) == 0) {
    return;
  }
  uint32_t feeling = 0;
  const uint32_t randy = support::supportPinataAnimalMateIsPossible(actor, nullptr, &feeling);
  if (!IsLocal(actor)) {
    return;
  }
  self->canMate = randy;
  _pinataactorSetRandy(actor, randy);
  _pinataactorSetFeeling14(actor, feeling);
}

// A pending state transition goal: the mind's goals cleared and the transition's goal added, named after it, unless
// the body is already in that state.
void TickGoal(avatar::avatarInst_s* actor) {
  pinataactorInst_s* self = PinataActorOf(actor);
  if (self->stateTransitionGoalPending == 0) {
    return;
  }
  const int32_t state = self->stateTransitionGoal;
  actor::actorMindInst_s* mind = actor::ActorOf(actor)->mind;
  if (state != 0 && static_cast<int32_t>(PinataBodyOf(actor::ActorOf(actor)->body)->_netsync.wantedStateTransition) != state) {
    actor::actorMindGoalListClear(mind);
    const int32_t named = self->stateTransitionGoal;
    auto* goal = reinterpret_cast<actor::actorMindGoal_GoToStateUsingButtons_s*>(actor::actorMindGoalAdd(mind, kGoalStateTransition));
    libcmt::strncpy_s(goal->extra.transitionDb, kGoalNameSize, kStateTransitionNames[named], kGoalNameSize - 1);
  }
  self->stateTransitionGoalPending = 0;
}

// The fades: the resident colour while the pinata is not held (0.15 a second), the sick colour by the juice's health,
// the variant colour for a variant, the angry amount while message 446 answers above 0, and the light scalar toward
// its target at 2 a second, packed into the model's tint colour.
void TickFades(avatar::avatarInst_s* actor, actor::actorBodyInst_s* body, float step) {
  pinataactorInst_s* self = PinataActorOf(actor);
  pinataactorBodyInst_s* pinataBody = PinataBodyOf(body);
  const uint32_t type = avatar::avatarInstGetType(actor);
  actor::actorBodyInst_s* bodyNow = actor::ActorOf(actor)->body;
  const bool riseA = (type == kTypePinata || type == kTypeAnimal) && bodyNow != nullptr && PinataBodyOf(bodyNow)->flags[kBodyFlagWantResident] == 0;
  const bool movedA = riseA ? FadeUp(&self->resColBlendTimer, step, kFadeRate) : FadeDown(&self->resColBlendTimer, step, kFadeRate);
  pinataBody->flags[kBodyFlagFading] = movedA ? 1 : 0;

  if (avatar::avatarInstGetJuice(actor)->health < 0.5f) {
    FadeUp(&self->sickColBlendTimer, step, kFadeRate);
  } else {
    FadeDown(&self->sickColBlendTimer, step, kSlowFadeRate);
  }

  const int32_t variant = support::supportPinataAnimalIsVariant(actor);
  bool movedC = variant != 0 ? FadeUp(&self->variantColBlendTimer, step, kFadeRate) : FadeDown(&self->variantColBlendTimer, step, kSlowFadeRate);
  if (variant != 0 && cheats::cheatsVariantFadesBack(actor, step)) {  // native only: the cheat Undoable Variants (game/cheats)
    movedC = true;
  }
  pinataBody->flags[kBodyFlagFading] = movedC ? 1 : 0;

  pinataactorMsgFloat_s message;
  obj::objMsgInit(&message.head, kMsgAttention);
  actor::SendMsg(actor, &message.head);
  if (message.value > 0.0f && avatar::avatarInstGetType(actor) == kTypePinata) {
    // Always stored, clamped to 1 (a value already above 1 comes back as 1).
    const float next = step * 0.5f + self->angryAmount;
    self->angryAmount = std::min(1.0f, next);
  } else {
    // Always stored, clamped to 0.
    const float next = self->angryAmount - step * kAttentionFall;
    self->angryAmount = std::max(next, 0.0f);
  }

  if (self->usingLightScalar == 0) {
    return;
  }
  const float level = self->lightScalar;
  const float gap = self->desiredLightScalar - level;
  const float most = step * kTintRate;
  const float least = -most;
  const float clamped = std::min(std::max(least, gap), most);
  const float tint = clamped + level;
  self->lightScalar = tint;
  model::modelInst_s* model = avatar::avatarInstGetModel(actor);
  if (tint == 1.0f) {
    *gl::glModelGetTintOn(model) = 0;
    self->usingLightScalar = 0;
    return;
  }
  const ml::mlVec4& ambient = light::lightMainGetWorkspace()->ambientCol;
  float colour[4];
  colour[0] = tint * ambient.x;
  const float green = tint * ambient.y;
  const float blue = tint * ambient.z;
  colour[1] = green;
  colour[2] = blue;
  const float alpha = tint * ambient.w;
  colour[3] = alpha;
  // The packed colour's bytes as the guest's word holds them (red first, in the high byte).
  uint8_t bytes[4];
  ml::mlColourPackFromV4(bytes, colour);
  const uint32_t packed = (static_cast<uint32_t>(bytes[0]) << 24) | (static_cast<uint32_t>(bytes[1]) << 16) | (static_cast<uint32_t>(bytes[2]) << 8) | bytes[3];
  *gl::glModelGetTintOn(avatar::avatarInstGetModel(actor)) = 1;
  *gl::glModelGetTintColour(avatar::avatarInstGetModel(actor)) = packed;
}

// A pinata of another box: the float icon of its body's tag (priority at least 16 with an icon, 15 without) and the A*
// surface it stands on.
void TickRemote(avatar::avatarInst_s* actor) {
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  entity::entityBodyPinataInst_s* entityBody = EntityBodyOf(body);
  if (*entity::entityBodyGetHasIcon(entityBody) != 0) {
    uint8_t aid[obj::kAidSize] = {};
    support::supportPinataTagGetIconAid(static_cast<int32_t>(*entity::entityBodyGetIconTag(entityBody)), aid);
    pinatajuice::pinatajuiceFloatIconsSetIcon(&avatar::avatarInstGetJuice(actor)->floaticons, kRemoteIcon, aid);
    bool hasIcon = false;
    for (const uint8_t byte : aid) {
      hasIcon = hasIcon || byte != 0;
    }
    pinatajuice::pinatajuiceFloatIcons_s& icons = avatar::avatarInstGetJuice(actor)->floaticons;
    const int32_t least = hasIcon ? kRemoteIconPriority : kRemoteNoIconPriority;
    icons.highestPriority = std::max(icons.highestPriority, least);
  }
  app::appScene_s* scene = avatar::avatarInstGetScene(actor);
  ml::mlVec pos;
  avatar::avatarPosGet(actor, &pos);
  if (scene != nullptr) {
    body->_surface.type = static_cast<uint8_t>(scene::sceneAStarGetSurfaceTypeAtPosition(app::appSceneGetAStar(scene), &pos));
  }
}

// A rename the live string check has finished: applied (and sent on for a local actor) when it passed, and the
// check's data let go. What the original leaves in r3: the check's result, or the release's (0 natively).
uint32_t TickRename(avatar::avatarInst_s* actor) {
  live::liveSupportStringVerify_s* verify = &PinataActorOf(actor)->stringVerify;
  uint32_t done = 0;
  const int32_t result = live::liveSupportStringVerifyHasFinishedProcessing(verify, &done);
  if ((result != 0 && result != kVerifyPending) || done == 0) {
    return static_cast<uint32_t>(result);
  }
  int32_t status = result;
  if (result == 0) {
    status = verify->reply != nullptr ? live::liveSupportStringVerifyReplyGetResult(verify->reply) : kVerifyNoResult;
  }
  if (status == 0 || status == kVerifyPending) {
    pinatajuice::pinatajuiceRenameAvatar(actor, live::liveSupportStringVerifyGetString(verify));
    if (IsLocal(actor)) {
      pinatajuice::pinatajuiceNetSyncSendRenamed(actor, avatar::avatarInstGetJuice(actor)->userDefinedName);
    }
  }
  live::liveSupportStringVerifyReleaseData(verify);
  return 0;
}

}  // namespace

// pinaataactorTickWater(actor) (the original's spelling): the body's water hit set from the pond the actor stands in
// (a diggable surface of kind 23 that holds its position): the surface under the actor at -2.95, a flat normal, its
// fields cleared and the hit made valid; then the in water test. Returns the test's answer.
uint32_t pinaataactorTickWater(avatar::avatarInst_s* actor) {
  ml::mlVec pos;
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  avatar::avatarPosGet(actor, &pos);
  avatar::avatarInst_s* pond = app::appSceneGetFirstBackground(garden::gardenMainGetScene(PinataActorOf(actor)->juice.garden));
  if (pond != nullptr) {
    diggablesurface::diggablesurfaceInst_s* surface = avatar::avatarInstGetDiggableSurface(pond);
    if (actor::AsObj(pond)->defId == static_cast<uint32_t>(kPondKind) && surface != nullptr && diggablesurface::diggablesurfaceInstGetPositionIsWithin(surface, &pos) != 0) {
      hit::HitResult_s& water = body->_hit.hitResults[2].result;
      water.point = {pos.x, kWaterSurfaceY, pos.z};
      water.normal = {0.0f, 1.0f, 0.0f};
      water.surfaceFlags = 0;
      water.surfaceType = 0;
      water.triggerId = 0;
      water.surfaceMask = 0;
      water.label = 0;
      water.ref = nullptr;
      water.primitive.head.valid = 0;
      water.isValid = kHitResultValid;
    }
  }
  support::supportPinataActorBodyTestForInWater(actor, body);
  return 0;
}
DETIP_NATIVE(sub_82511CC0, pinaataactorTickWater);

// _pinataactorTickInst(actor): the actor's tick.
void _pinataactorTickInst(avatar::avatarInst_s* actor) {
  const int32_t tag = avatar::avatarInstGetTag(actor);
  // Retail quirk: the step is read before a cutscene pauses the actor, so the paused frame still moves the fades.
  const float step = avatar::avatarInstGetTimerSecs(actor);
  actor::actorBodyInst_s* body = actor::ActorOf(actor)->body;
  if (app::appGetAllocatedCutscenes() != 0 && (app::appGetCutsceneFlags() & kCutsceneKeepRunning) == 0) {
    *avatar::avatarInstGetTimerSecsSlot(actor) = 0.0f;
    *avatar::avatarInstGetTimerScalar(actor) = 0.0f;
  } else if (*avatar::avatarInstGetTimerScalar(actor) == 0.0f) {
    *avatar::avatarInstGetTimerScalar(actor) = 1.0f;
  }
  TickMateCheck(actor, tag);
  support::supportPinataActorTalkToPlayerTick(actor);
  actor::_actorTickInst(actor);
  TickGoal(actor);
  pinaataactorTickWater(actor);
  pinataactorBodyInst_s* pinataBody = PinataBodyOf(body);
  if (pinataBody->flags[kBodyFlagNoFeeling3] == 0 && avatar::avatarInstGetIsMature(actor) == 0) {
    // meCountById's query: the relation type, and the count it finds.
    pinatajuice::pinatajuiceRelationQuery_s query{kRelationType3, 0, nullptr};
    ds::dsListIterateAll(avatar::avatarInstGetJuice(actor)->juiceRelations.units, pinatajuice::meCountById, &query);
    if (query.result == 0) {
      pinataBody->flags[kBodyFlagNoFeeling3] = 1;
    }
  }
  if ((body->_flag.bitArray.base[1] & 0x40) != 0) {
    *avatar::avatarInstGetDeflectMask(actor) = 0;
  }
  TickFades(actor, body, step);
  pinataactorAccessoryTick(&PinataActorOf(actor)->accessoryWorkspace);
  if (!IsLocal(actor)) {
    TickRemote(actor);
  }
  TickRename(actor);
}
DETIP_NATIVE(sub_82511698, _pinataactorTickInst);

}  // namespace detip::native::pinataactor
