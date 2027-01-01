// entity_state_pinata_cocoon, native: the cocoon state, an anim to stand state in which the pinata grows a cocoon
// accessory, scaled along a spline, until it breaks out or is broken out, synced to the other boxes.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_support.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_cocoon.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/requirements/requirements_types.h"
#include "game/scene/scene_pinata_target_types.h"
#include "game/stats/stats.h"
#include "game/tags/tags.h"
#include "game/tags/tags_save.h"
#include "ml/ml_spline.h"

namespace detip::native::entity {

using namespace anim2stand;

namespace {

// The pinata body flag bytes (pinataactorBodyInst_s flags, from +0x410): in a cocoon, and to break it out.
constexpr uint32_t kFlagCocoon = 0x4D;       // +0x45D
constexpr uint32_t kFlagBreakCocoon = 0x4E;  // +0x45E

// A target group's disable bit while the pinata is in its cocoon (scenePinataTargetDisableMask_State).
constexpr uint8_t kTargetDisableState = 0x02;

// The cocoon accessory (its supportPinataTag_e), its class and the budget exceptions around adding it.
constexpr int32_t kTagCocoon = 1904;
constexpr int32_t kTagClassAccessory = 4;
constexpr int32_t kTagNull = 1;
constexpr int32_t kTagClassTrapAccessory = 46;

// avatarCalloutId_e.
constexpr int32_t kCalloutCocoon = 78;
constexpr int32_t kCalloutCocoonBuild = 79;
constexpr int32_t kCalloutCocoonExplode = 80;

// actionCommand_e: the commands the cocoon blocks, given back when it ends; the select command's state is the juice's
// ability word 6 (its +24).
constexpr uint32_t kCommandSelectByInner = 3;
constexpr uint32_t kCommandSelect = 6;
constexpr uint32_t kCommandSell = 9;
constexpr uint32_t kCommandCrateAdd = 122;
constexpr uint32_t kAbilitySelect = 6;

// The pest name and the timer constants.
constexpr float kNoInstant = -0.5f;                                     // an instant below this: the scale follows the timer
constexpr float kThird = std::bit_cast<float>(0x3EAAAAABu);             // 1 / 3 (0x821612D0)
constexpr float kTimeSpread = std::bit_cast<float>(0x3DCCCCD0u);        // 0.1, at 0x821616B8: times vary by up to a tenth
constexpr float kBreakShareSpread = std::bit_cast<float>(0x3E4CCCCEu);  // 0.2, at 0x82161D90
constexpr float kBreakShareLow = std::bit_cast<float>(0x3ECCCCCDu);     // 0.4, at 0x820C9F6C
constexpr float kGrowLead = 3.0f;                                       // 0x8212B3DC: seconds of the grow before the wait ends
constexpr float kScaleSeconds = 3.0f;                                   // 0x8212B3DC
constexpr float kFollowTimer = -1.0f;                                   // 0x820F5ABC: the scale follows the timer
constexpr const char* kNameCocoonGrowSpline = "cocoongrowspline";
constexpr uint32_t kSplineAidTextSize = 128;  // the aid string gameAssetRefGetAidString fills
constexpr uint32_t kExitTransitionDefault = 98;
constexpr uint32_t kExitTransitionKnockedOut = 5;
constexpr uint32_t kDeflectPriorityCocoon = 100;
constexpr uint32_t kAStarRepresentationCocoon = 2;

// The messages the state answers (objMsg_e) and the live message of its mode.
constexpr uint32_t kMsgLiveReceived = 124;
constexpr uint32_t kMsgSceneLoaded = 173;
constexpr uint32_t kMsgHasCocoon = 632;  // msg + 4: whether the cocoon accessory is on
constexpr uint16_t kLiveMsgMode = 137;
constexpr uint32_t kAlertPending = 0xEEEEEEEE;  // the alert handle until the scene is loaded
constexpr uint32_t kNoAlert = 0xFFFFFFFFu;
constexpr int32_t kTransitionQueryStand = 10;
constexpr uint32_t kTransitionStand = 125;

// The first cocoon alert: a game event (383, from table 36) unless the player has seen it (stat 9061).
constexpr uint32_t kStatSeenCocoonAlert = 9061;
constexpr uint32_t kEventCocoon = 383;
constexpr uint32_t kEventTable = 36;

// The answer of message 632.
struct MsgHasCocoon_s {
  obj::objMsg_s msg;
  uint32_t has;
};

// The cocoon state's table (0x83EE1310) and its ready byte (0x83EE13C0).
actor::ClassFuncTable<actor::actorStateFunc_s>& CocoonFuncs() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return table;
}

entityStatePinataCocoonInst_s* CocoonOf(obj::objInst_s* inst) {
  return reinterpret_cast<entityStatePinataCocoonInst_s*>(inst);
}

avatar::avatarInst_s* CocoonActor(entityStatePinataCocoonInst_s* state) {
  return StateActor(&state->anim2Stand.state);
}

// The stats data of the juice an avatar points at, read as the cocoon functions do (a juice and its stats unit
// tested).
const stats::statsCommon_s* CocoonStats(avatar::avatarInst_s* actor) {
  pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
  if (juice != nullptr && juice->statsUnit != nullptr) {
    return juice->statsUnit->common;
  }
  return nullptr;
}

// The select ability's state the spade action leaves (the juice's ability word 6).
uint32_t CoreStatValue(entityStatePinataCocoonInst_s* state) {
  return JuiceOf(CocoonActor(state))->abilities[kAbilitySelect];
}

// supportPinataTagIsPest, inlined: a tag of no class whose shortest name has "pest" in it.
bool TagIsPestInlined(int32_t tag) {
  if (support::supportPinataTagClassify(tag) != 0) {
    return false;
  }
  return tags::IsSour(tag);
}

// A timer counted down by the actor's step and held at 0 (avatarTimerCountDown, inlined): a timer whose bits are 0
// does not run.
void CountDown(float* timer, const avatar::avatarInst_s* actor) {
  if (std::bit_cast<uint32_t>(*timer) != 0) {
    const float left = *timer - actor->_timer.secs;
    *timer = std::max(left, 0.0f);
  }
}

// The disable bit of the body's target group (its handle's object) set or cleared.
void SetTargetDisabled(entityBodyPinataInst_s* body, bool disabled) {
  ds::dsHandleUnit_s* group = body->targetGroup;
  if (group == nullptr) {
    return;
  }
  auto* unit = static_cast<scene::scenePinataTargetGroupUnit_s*>(group->object.get());
  if (unit == nullptr) {
    return;
  }
  const uint8_t mask = unit->disableMask;
  unit->disableMask = static_cast<uint8_t>(disabled ? (mask | kTargetDisableState) : (mask & ~kTargetDisableState));
}

// The wildcard switch of a wildcard pinata (supportPinataAnimalIsWildcard and supportPinataAnimalGetWildcardSwitchId,
// inlined: an actor of tag class 0 whose animal body is a wildcard; the switch id's low byte, the float's bits read as
// a word).
void SetWildcardSwitch(avatar::avatarInst_s* actor, uint32_t switchState) {
  if (actor->_pinata.tagClass != 0) {
    return;
  }
  const entityBodyPinataAnimalInst_s* body = EntityAnimalBodyOf(actor::ActorOf(actor)->body.get());
  if (body->isWildcard != 0) {
    avatar::avatarModelSetSwitchState(actor, std::bit_cast<uint32_t>(body->wildcardSwitchId) & 0xFFu, switchState);
  }
}

// The SetMode prelude the original inlines wherever the mode changes: leaving the build mode releases its trail,
// leaving the grown mode on a client snaps the scale to its end.
void LeaveMode(entityStatePinataCocoonInst_s* state) {
  avatar::avatarInst_s* actor = CocoonActor(state);
  const int32_t old = state->mode;
  if (old == kCocoonModeBuild) {
    support::supportAvatarTrailRelease(actor, &state->trailBuild);
    return;
  }
  if (old == kCocoonModeGrown) {
    if (live::liveSessionInstIsClient(0) == 0) {
      return;
    }
    entityStatePinataCocoon_meScaleTick(state, actor, 1.0f);
  }
}

}  // namespace

// entityStatePinataCocoon_meGetSize(sizeInfo): the sizes of a cocoon state and of its parameters (360 and 336 bytes on
// the guest).
void entityStatePinataCocoon_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataCocoonInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataAnim2StandParams_s);
}
DETIP_NATIVE(sub_82417DA0, entityStatePinataCocoon_meGetSize);

// entityStatePinataCocoonClassFuncGet(): the cocoon state's function table, filled on the first call:
// actorStateClassFuncInit's (not the anim to stand state's), with its own slots. The original's first call returns what
// the base init leaves in r3 rather than the table; this returns the table every time.
obj::objFunc_s* entityStatePinataCocoonClassFuncGet() {
  actor::ClassFuncTable<actor::actorStateFunc_s>& table = CocoonFuncs();
  return actor::ClassFuncGet(table, [&table] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataCocoon_meGetSize;
    funcs->obj.constructor = entityStatePinataCocoon_meInstConstruct;
    funcs->obj.destructor = entityStatePinataCocoon_meInstDestruct;
    funcs->obj.message = entityStatePinataCocoon_meInstMessage;
    funcs->preAnim = entityStatePinataCocoon_meInstPreAnim;
  });
}
DETIP_NATIVE(sub_82417DB8, entityStatePinataCocoonClassFuncGet);

// entityStatePinataCocoon_meInstDestruct(inst): a client explodes what is left of the cocoon at full scale; then the
// spline asset closed, the trail released, the cocoon flags cleared, the blocked commands given back, the deflect
// priority, path costs and feelings restored and the target enabled again.
void entityStatePinataCocoon_meInstDestruct(obj::objInst_s* inst) {
  entityStatePinataCocoonInst_s* state = CocoonOf(inst);
  entityBodyPinataInst_s* body = StateBody(&state->anim2Stand.state);
  avatar::avatarInst_s* actor = BodyActor(body);
  const stats::statsCommon_s* stats = CocoonStats(actor);
  if (live::liveSessionInstIsClient(0) != 0) {
    entityStatePinataCocoon_meScaleTick(state, actor, 1.0f);
    entityStatePinataCocoon_meExplodeCocoon(state, actor);
  }
  entityStatePinataCocoonScaleSpline_s* spline = state->scaleSpline;
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  if (spline != nullptr) {
    asset::assetManCloseData(spline);
    state->scaleSpline = nullptr;
  }
  support::supportAvatarTrailRelease(actor, &state->trailPerm);
  BodyFlag(body, kFlagCocoon) = 0;
  BodyFlag(body, kFlagBreakCocoon) = 0;
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandCrateAdd, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSell, 1);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSelectByInner, 1);
  avatar::avatarInst_s* owner = CocoonActor(state);
  state->lastSpadeActionValue = JuiceOf(owner)->abilities[kAbilitySelect];
  support::supportPinataMsg_Send_AbilityModify(owner, kCommandSelect, 1);
  entityBodyPinataDeflectSetPriorityFromLogicalSize(body);
  if (pathObject != nullptr) {
    scene::scenePathObjectSwitchAstarRepresentation(pathObject, stats::statsGetAStarRepresentation(stats));
  }
  entityBodyPinataAnimalFeelingsClearAll(reinterpret_cast<entityBodyPinataAnimalInst_s*>(body));
  SetTargetDisabled(body, false);
}
DETIP_NATIVE(sub_82418130, entityStatePinataCocoon_meInstDestruct);

// entityStatePinataCocoon_meInstMessage(inst, msg): the cocoon's answer to whether it is on (only after it has grown),
// the mode a live message from the owning box sets (entityStatePinataCocoonNetSyncHandleMode, inlined), the state
// transition message (a query for the stand transition gets it, any other none: meProcessTransitionMsg, inlined), and
// the alert handle released once the scene is loaded. Returns the last call's answer; where the original leaves the
// actor in r3, 0.
uint32_t entityStatePinataCocoon_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  entityStatePinataCocoonInst_s* state = CocoonOf(inst);
  const uint32_t id = msg->id;
  avatar::avatarInst_s* actor = CocoonActor(state);
  if (static_cast<int32_t>(id) > static_cast<int32_t>(kMsgStateTransition)) {
    if (id == kMsgHasCocoon) {
      auto* answer = reinterpret_cast<MsgHasCocoon_s*>(msg);
      if (state->mode > kCocoonModeGrow) {
        const uint32_t has = static_cast<uint32_t>(pinataactor::pinataactorAccessoryHasAccessory(actor, kTagCocoon));
        answer->has = has;
        return has;
      }
      answer->has = 0;
    }
    return 0;
  }
  if (id == kMsgStateTransition) {
    auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
    if (static_cast<int32_t>(transition->transition) == kTransitionQueryStand) {
      transition->value = 0;
      transition->transition = kTransitionStand;
    } else {
      transition->value = 0;
    }
    return 0;
  }
  if (id == kMsgLiveReceived) {
    const auto* live = reinterpret_cast<const pinataactor::pinataactorMsgLive_s*>(msg);
    if (live->liveId != kLiveMsgMode) {
      return 0;
    }
    const uint32_t offset = live->offset;
    live::liveMsg_s* received = live->msg;
    uint8_t* buffer = GetDataBuffer(0);
    live::liveMsgsInstUnpackUsingStaticBufferForEx(received, nullptr, buffer, 0, offset);
    int32_t mode = 0;
    net::netPackInstCompressFrom(net::netPackGetEntityStateCocoonModePack(), buffer, &mode, 0, kGameIdBits);
    const uint32_t result = _entityStatePinataCocoonSetMode(state, mode);
    ReleaseDataBuffer(buffer);
    return result;
  }
  if (id == kMsgSceneLoaded && state->alertHandle == kAlertPending) {
    state->alertHandle = kNoAlert;
  }
  return 0;
}
DETIP_NATIVE(sub_824186F0, entityStatePinataCocoon_meInstMessage);

// entityStatePinataCocoon_meAddCocoon(state, actor): the cocoon accessory put on (outside the garden budget), with the
// trails of the cocoon being built and finished; a wildcard pinata's wildcard switch is turned off under it. Each trail
// goes to its callout as the other avatar, which the trail callback takes it as.
void entityStatePinataCocoon_meAddCocoon(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor) {
  garden::gardenBudgetSetException(kTagCocoon, kTagClassAccessory);
  if (pinataactor::pinataactorAccessoryAddEx(actor, kTagCocoon, 0.0f, 1.0f, 1, 0, 0) != 0) {
    avatar::avatarCallout_s* callout = &actor->_callout;
    // supportAvatarTrailInitialiseId, inlined.
    avatar::avatarCalloutExec(callout, kCalloutCocoonBuild, support::meCreateEmittersCalloutCallback, nullptr, actor, reinterpret_cast<avatar::avatarInst_s*>(&state->trailBuild));
    avatar::avatarCalloutExec(callout, kCalloutCocoon, support::meCreateEmittersCalloutCallback, nullptr, actor, reinterpret_cast<avatar::avatarInst_s*>(&state->trailPerm));
    SetWildcardSwitch(actor, 0);
  }
  garden::gardenBudgetSetException(kTagNull, kTagClassTrapAccessory);
}
DETIP_NATIVE(sub_82418BB0, entityStatePinataCocoon_meAddCocoon);

// entityStatePinataCocoon_meExplodeCocoon(state, actor): the cocoon accessory, when it is on, bursts with its callout;
// a wildcard pinata's wildcard switch comes back; then the state goes out with the cocoon's exit transition.
void entityStatePinataCocoon_meExplodeCocoon(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor) {
  if (pinataactor::pinataactorAccessoryHasAccessory(actor, kTagCocoon) != 0) {
    avatar::avatarCalloutExec(&actor->_callout, kCalloutCocoonExplode, nullptr, nullptr, actor, actor);
    pinataactor::pinataactorAccessoryExplode(actor, kTagCocoon);
  }
  SetWildcardSwitch(actor, 1);
  const uint32_t exit = state->exitTransition;
  state->anim2Stand.mustEndNow = 1;
  state->anim2Stand.exitStateTransition = exit;
  entityStatePinataAnim2Stand_meSetMode(&state->anim2Stand, kAnim2StandModeOutOf);
}
DETIP_NATIVE(sub_82418C88, entityStatePinataCocoon_meExplodeCocoon);

// entityStatePinataCocoon_meScaleTick(state, actor, instant): the scale timer counted down (avatarTimerCountDown,
// inlined); a pinata that is not a pest takes the spline's scale at the instant (or, for an instant below -0.5, at the
// timer's share of 3 seconds) as its game scale (pinatajuiceSetGameScaleVec, inlined). Returns whether the timer has
// run out.
uint32_t entityStatePinataCocoon_meScaleTick(entityStatePinataCocoonInst_s* state, avatar::avatarInst_s* actor, float instant) {
  ml::mlVec scale;
  CountDown(&state->scaleTimer, actor);
  if (!TagIsPestInlined(actor->_pinata.tag)) {
    if (instant < kNoInstant) {
      instant = 1.0f - state->scaleTimer * kThird;
    }
    const entityStatePinataCocoonScaleSpline_s* spline = state->scaleSpline;
    const float p = ml::mlSplineCatmullRom(kCocoonSplineKeys, instant, spline->x, 0);
    scale.x = p;
    const float y = ml::mlSplineCatmullRom(kCocoonSplineKeys, instant, spline->y, 0);
    scale.y = y;
    const float r = ml::mlSplineCatmullRom(kCocoonSplineKeys, instant, spline->z, 0);
    pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
    scale.z = r;
    const stats::statsCommon_s* stats = UnitStats(juice->statsUnit);
    juice->gameScale = p;
    if (stats != nullptr) {
      if (stats::statsGetUseGameScale(stats) != 0) {
        scale = {p, y, r};
      } else {
        const float factor = stats::statsGetGameScale(stats);
        scale = {factor * p, factor * y, factor * r};
      }
    }
    avatar::avatarScaleSetVec(juice->avatar, &scale);
    avatar::avatarMtxBuild(actor);
  }
  return state->scaleTimer <= 0.0f ? 1u : 0u;
}
DETIP_NATIVE(sub_82418D48, entityStatePinataCocoon_meScaleTick);

// entityStatePinataCocoonInst_Serialise(stream, state): a cocoon state instance (360 bytes on the guest) past its anim
// to stand state: mode, growTime, breakTime, untilGrowTimer, scaleTimer, useBreakTimeOnly, replacementTag,
// lastSpadeActionValue, scaleSpline (an asset pointer), exitTransition, alertHandle (a xui handle), untilCanBreakTimer,
// untilBreakTimer, hasSentFirstCocoonAlert.
int32_t entityStatePinataCocoonInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataCocoonInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataCocoonInst_s>(stream);
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->growTime, "growTime");
  RWFloat(stream, &state->breakTime, "breakTime");
  RWFloat(stream, &state->untilGrowTimer, "untilGrowTimer");
  RWFloat(stream, &state->scaleTimer, "scaleTimer");
  RWBool(stream, &state->useBreakTimeOnly, "useBreakTimeOnly");
  RWTagLeaveSuccess(stream, &state->replacementTag, "replacementTag");
  RWBool(stream, &state->lastSpadeActionValue, "lastSpadeActionValue");
  RWAssetPointer(stream, &state->scaleSpline, "scaleSpline");
  RWIntLeaveSuccess(stream, &state->exitTransition, "exitTransition");
  serialiseStreamRW_XuiHandleX(stream, &state->alertHandle, "alertHandle");
  RWFloat(stream, &state->untilCanBreakTimer, "untilCanBreakTimer");
  RWFloat(stream, &state->untilBreakTimer, "untilBreakTimer");
  RWBool(stream, &state->hasSentFirstCocoonAlert, "hasSentFirstCocoonAlert");
  return 1;
}
DETIP_NATIVE(sub_82418ED8, entityStatePinataCocoonInst_Serialise);

// entityStatePinataCocoon_meInstConstruct(inst, params, fromStream): a new cocoon: grow and break times from the stats
// (each up to a tenth longer at random), the wait before it grows (a random share of the grow time less 3 seconds,
// none without a grow time), the times until it can break and breaks (0.4 to 0.6 of the break time). The pinata loses
// the crate, sell and select commands, gets the cocoon's deflect priority and path costs, its target is disabled, and
// the grow spline opened. Always 1.
int32_t entityStatePinataCocoon_meInstConstruct(obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, int32_t fromStream) {
  if (fromStream != 0) {
    return 1;
  }
  entityStatePinataCocoonInst_s* state = CocoonOf(inst);
  avatar::avatarInst_s* actor = CocoonActor(state);
  const stats::statsCommon_s* stats = CocoonStats(actor);
  entityBodyPinataInst_s* body = EntityPinataBodyOf(actor::ActorOf(actor)->body.get());
  const float growRandom = actor::RandomUnit();
  state->growTime = (growRandom * kTimeSpread + 1.0f) * stats::statsGetCocoonGrowTime(stats);
  const float breakRandom = actor::RandomUnit();
  const float breakTime = stats::statsGetCocoonBreakTime(stats);
  const float growTime = state->growTime;
  state->scaleSpline = nullptr;
  state->exitTransition = kExitTransitionDefault;
  state->breakTime = (breakRandom * kTimeSpread + 1.0f) * breakTime;
  const uint32_t breakOnly = growTime == 0.0f ? 1u : 0u;
  state->useBreakTimeOnly = breakOnly;
  if (breakOnly != 0) {
    state->untilGrowTimer = 0.0f;
  } else {
    const float waitRandom = actor::RandomUnit();
    state->untilGrowTimer = waitRandom * (state->growTime - kGrowLead);
  }
  const float canBreakRandom = actor::RandomUnit();
  state->untilCanBreakTimer = (canBreakRandom * kBreakShareSpread + kBreakShareLow) * state->breakTime;
  const float breaksRandom = actor::RandomUnit();
  state->untilBreakTimer = (breaksRandom * kBreakShareSpread + kBreakShareLow) * state->breakTime;
  state->replacementTag = stats::statsGetCocoonReplacement(stats);
  support::supportPinataTagIsPest(actor->_pinata.tag);  // its answer unused, as in the original
  state->alertHandle = kNoAlert;
  BodyFlag(body, kFlagCocoon) = 1;
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandCrateAdd, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSell, 0);
  support::supportPinataMsg_Send_AbilityModify(actor, kCommandSelectByInner, 0);
  _entityStatePinataCocoonSetMode(state, kCocoonModeStart);
  BodyActor(body)->_deflect.priority = kDeflectPriorityCocoon;
  scene::scenePathObject_s* pathObject = actor->_pathObject.pathObject;
  if (pathObject != nullptr) {
    scene::scenePathObjectSwitchAstarRepresentation(pathObject, kAStarRepresentationCocoon);
  }
  SetTargetDisabled(body, true);
  char aid[kSplineAidTextSize];
  game::gameAssetRefGetAidString(kNameCocoonGrowSpline, aid);
  state->scaleSpline = static_cast<entityStatePinataCocoonScaleSpline_s*>(asset::assetManOpen(aid));
  return 1;
}
DETIP_NATIVE(sub_82417E40, entityStatePinataCocoon_meInstConstruct);

// entityStatePinataCocoon_meInstPreAnim(state, pad): the owning box steps the cocoon: broken out (body flag) it breaks
// at once; it builds until the cocoon accessory is on, waits (for the first alert to be seen) until it grows, grows
// along the spline, then counts down until it can break and until it breaks. A client only follows the scale. Then
// the anim to stand state runs (its clock, the wanted rotation, its anim and state).
void entityStatePinataCocoon_meInstPreAnim(actor::actorStateInst_s* base, pad::padInfo_s* pad) {
  auto* state = reinterpret_cast<entityStatePinataCocoonInst_s*>(base);
  avatar::avatarInst_s* actor = CocoonActor(state);
  if (live::liveSessionInstIsClient(0) == 0) {
    if (EntityPinataBodyOf(actor::ActorOf(actor)->body.get())->pinataBody.flags[kFlagBreakCocoon] != 0) {
      state->exitTransition = kExitTransitionKnockedOut;
      entityStatePinataCocoonNetSyncSendMode(state, kCocoonModeBreak);
      _entityStatePinataCocoonSetMode(state, kCocoonModeBreak);
      return;
    }
    switch (state->mode) {
      case kCocoonModeBuild: {
        // Built once the cocoon accessory (tag 1904) is on and has its model.
        pinataactor::pinataactorAccessories_s* accessories = &pinataactor::PinataActorOf(actor)->accessoryWorkspace;
        ds::dsList_s* blocks = accessories->list;
        bool built = true;
        if (blocks != nullptr) {
          uint8_t aid[stats::kAidSize];
          stats::statsManagerUnit_s* unit = stats::meLoadStats(kTagCocoon);
          pinataactor::meGetModelAid(accessories, UnitStats(unit), aid);
          --unit->refCount;  // statsManagerClose, inlined
          uint8_t* end = blocks->top;
          for (uint8_t* block = blocks->base; block < end; block += blocks->blockSize) {
            const auto* accessory = reinterpret_cast<const pinataactor::pinataactorAccessory_s*>(block);
            if (accessory->tag == kTagCocoon) {
              built = accessory->useAnimatedSections == 0;
              break;
            }
          }
        }
        if (!built) {
          break;
        }
        LeaveMode(state);
        const uint32_t breakOnly = state->useBreakTimeOnly;
        state->mode = kCocoonModeWait;
        if (breakOnly != 0) {
          _entityStatePinataCocoonSetMode(state, kCocoonModeGrown);
        }
        entityStatePinataCocoonNetSyncSendMode(state, state->mode);
        break;
      }
      case kCocoonModeWait: {
        if (state->hasSentFirstCocoonAlert != 0) {
          const uint32_t alert = state->alertHandle;
          if (alert != kNoAlert && ui::uiGameAlertCheckViewed(alert) == 0) {
            break;
          }
        }
        CountDown(&state->untilGrowTimer, actor);
        if (state->untilGrowTimer > 0.0f) {
          break;
        }
        LeaveMode(state);
        state->mode = kCocoonModeGrow;
        state->scaleTimer = kScaleSeconds;
        entityStatePinataCocoonNetSyncSendMode(state, kCocoonModeGrow);
        break;
      }
      case kCocoonModeGrow:
        if (entityStatePinataCocoon_meScaleTick(state, actor, kFollowTimer) != 0) {
          LeaveMode(state);
          state->mode = kCocoonModeGrown;
          entityStatePinataCocoonNetSyncSendMode(state, kCocoonModeGrown);
        }
        break;
      case kCocoonModeGrown: {
        CountDown(&state->untilCanBreakTimer, actor);
        if (state->untilCanBreakTimer > 0.0f) {
          break;
        }
        LeaveMode(state);
        const uint32_t previous = state->lastSpadeActionValue;
        state->mode = kCocoonModeBreakable;
        avatar::avatarInst_s* owner = CocoonActor(state);
        state->lastSpadeActionValue = CoreStatValue(state);
        support::supportPinataMsg_Send_AbilityModify(owner, kCommandSelect, previous);
        entityStatePinataCocoonNetSyncSendMode(state, state->mode);
        break;
      }
      default:
        break;
    }
  } else {
    const int32_t mode = state->mode;
    if (mode >= kCocoonModeGrow && mode <= kCocoonModeGrown) {
      entityStatePinataCocoon_meScaleTick(state, actor, kFollowTimer);
    }
  }
  // _entityStatePinataAnim2StandPreAnim, inlined: the state's clock, the wanted rotation, the anim and the state.
  PreAnimStep(&state->anim2Stand, pad);
  if (live::liveSessionInstIsClient(0) != 0 || state->mode != kCocoonModeBreakable) {
    return;
  }
  CountDown(&state->untilBreakTimer, actor);
  if (state->untilBreakTimer > 0.0f) {
    return;
  }
  entityStatePinataCocoonNetSyncSendMode(state, kCocoonModeBreak);
  _entityStatePinataCocoonSetMode(state, kCocoonModeBreak);
}
DETIP_NATIVE(sub_82418278, entityStatePinataCocoon_meInstPreAnim);

// _entityStatePinataCocoonSetMode(state, mode): leaves the old mode (the build trail released, a client's grown scale
// snapped) and enters the new one: the start sends the first cocoon alert unless the player has seen it and moves on
// to the build, the build puts the cocoon on and blocks selecting, the wait goes straight to grown for a cocoon that
// only breaks, the grow starts its 3 second scale, breakable gives selecting back, and the break explodes the cocoon
// and turns the pinata into its replacement (a pest's goes on the totem pole as a new resident). Returns what the
// original leaves in r3 where it is a number (whether this box hosts or is a client, whether the replacement's tag is
// usable), else 0.
uint32_t _entityStatePinataCocoonSetMode(entityStatePinataCocoonInst_s* state, int32_t mode) {
  for (;;) {
    LeaveMode(state);
    state->mode = mode;
    if (mode == kCocoonModeWait && state->useBreakTimeOnly != 0) {
      mode = kCocoonModeGrown;
      continue;
    }
    break;
  }
  avatar::avatarInst_s* actor = CocoonActor(state);
  switch (mode) {
    case kCocoonModeStart: {
      state->alertHandle = kNoAlert;
      if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
        state->hasSentFirstCocoonAlert = 0;
      } else {
        const uint32_t seen = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatSeenCocoonAlert, player::playerInstGetCurrentPlayer());
        state->hasSentFirstCocoonAlert = seen == 0 ? 1u : 0u;
        state->alertHandle = game::gameEventSendCharacterFromTable(kEventCocoon, kEventTable, actor, nullptr, nullptr, 1);
      }
      _entityStatePinataCocoonSetMode(state, kCocoonModeBuild);
      const uint32_t hosting = live::liveSessionInstIsHosting(0);
      if (hosting == 0) {
        return hosting;
      }
      entityStatePinataCocoonNetSyncSendMode(state, state->mode);
      return 0;
    }
    case kCocoonModeBuild: {
      entityStatePinataCocoon_meAddCocoon(state, actor);
      avatar::avatarInst_s* owner = CocoonActor(state);
      state->lastSpadeActionValue = CoreStatValue(state);
      support::supportPinataMsg_Send_AbilityModify(owner, kCommandSelect, 0);
      return 0;
    }
    case kCocoonModeGrow:
      state->scaleTimer = kScaleSeconds;
      return 0;
    case kCocoonModeBreakable: {
      const uint32_t previous = state->lastSpadeActionValue;
      avatar::avatarInst_s* owner = CocoonActor(state);
      state->lastSpadeActionValue = CoreStatValue(state);
      support::supportPinataMsg_Send_AbilityModify(owner, kCommandSelect, previous);
      return 0;
    }
    case kCocoonModeBreak: {
      const uint32_t client = live::liveSessionInstIsClient(0);
      if (client != 0) {
        return client;
      }
      entityStatePinataCocoon_meExplodeCocoon(state, actor);
      const uint32_t usable = static_cast<uint32_t>(support::supportPinataTagIsUsable(state->replacementTag));
      if (usable == 0) {
        return usable;
      }
      ml::mlVec position;
      ml::mlRot_s rotation;
      avatar::avatarPosGet(actor, &position);
      avatar::avatarRotGetPYR(actor, &rotation);
      const bool pest = support::supportPinataTagIsPest(actor->_pinata.tag) != 0;
      const float scale = pest ? 1.0f : JuiceOf(actor)->gameScale;
      avatar::avatarInst_s* created = spawn::spawn_supportPinataCreateGeneral(actor->scene, &position, &rotation, scale, state->replacementTag, 1.0f, actor);
      support::supportPinataMsg_Send_CreatedByTransmute(created, actor->_pinata.tag);
      if (support::supportPinataTagIsPest(actor->_pinata.tag) != 0) {
        const stats::statsCommon_s* stats = UnitStats(pinataactor::PinataActorOf(actor)->juice.statsUnit);
        const int32_t head = stats::statsGetTotemHead(stats);
        pinatajuice::pinatajuiceInst_s* juice = JuiceOf(actor);
        garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
        garden::gardenTotemPoleTryAddHead(garden, head, 0, 1, 1);
        ui::uiGameAvatarNewResident(created, 3);
        pinatajuice::pinatajuiceInst_s* createdJuice = JuiceOf(created);
        if (createdJuice->userDefinedName == nullptr) {
          const char16_t* name = ui::uiGameAvatarGetDefaultNameForAvatar(created, 0);
          pinatajuice::pinatajuiceSetUserDefinedName(createdJuice, name);
        }
        // The pinata's memory requirements list emptied (its listSize cleared, its top back at its base).
        ds::dsList_s* alerts = JuiceOf(actor)->memoryRequirements->memory;
        uint8_t* base = alerts->base;
        alerts->listSize = 0;
        alerts->top = base;
      }
      pinataactor::PinataActorOf(actor)->shouldGeneratorSaveDetails = 0;
      scene::sceneAvatarRemoveInstX(actor);
      return 0;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82418868, _entityStatePinataCocoonSetMode);

}  // namespace detip::native::entity
