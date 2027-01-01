// pinataactor_body_inst, native: the pinata body's construction and destruction, its radius from the actor's hit
// volumes, its residency in the garden and its serialiser.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/db/db_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_eat.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

constexpr uint32_t kMsgBodyConstructed = 528;  // to the actor as its body is built
constexpr uint32_t kMsgResidency = 325;        // to the player: a pinata became a resident or left
constexpr uint32_t kMsgHappyMeterEvent = 517;  // to the actor: a happy meter event
constexpr uint32_t kHappyBecameResident = 48;
constexpr uint32_t kHappyValue = 32000;

// The strategy flags the first pinata body built has the selectors' flag test ignore (the words it sets from
// 0x83DBE880, by flag), in the original's order, and whether it did (the word at 0x83DBE2DC).
constexpr uint32_t kIgnoredStrategyFlags[] = {0, 33, 1, 32, 64, 65, 96, 97, 128, 129, 130};
uint32_t gIgnoredStrategyFlagsSet = 0;

// The volumes that give the body its radius: the hit volumes (type 4) of each switch the stats' mask names.
constexpr uint32_t kVolumeHit = 4;
constexpr uint32_t kVolumeSwitches = 40;

// Abilities a resident gains and a visitor has (supportPinataMsg_Send_AbilityModify).
constexpr uint32_t kAbilityWalk = 3;
constexpr uint32_t kAbilityRun = 4;
constexpr uint32_t kAbilityRomance = 17;

// The juice owners the residency switches between (pinatajuice_Owner_e: 0 the garden's own, 5 a visitor's, names
// proposed), and the class of a helper.
constexpr int32_t kOwnerGarden = 0;
constexpr int32_t kOwnerVisitor = 5;
constexpr uint32_t kTagClassHelper = 2;

// The history event a new resident adds.
constexpr uint32_t kHistoryBecameResident = 1;

// The flags a new resident clears and the one it sets, by their byte.
constexpr uint32_t kFlagBecameResident = 143;  // +1183
constexpr uint32_t kFlagResidentClearA = 6;    // +1046
constexpr uint32_t kFlagResidentClearB = 7;    // +1047

// The flags a new body (not one read from a stream) starts with set, by their byte.
constexpr uint32_t kNewBodyFlags[] = {32, 65, 96, 97, 130};  // +1072, +1105, +1136, +1137, +1170

// The node types of the body's members.
constexpr uint32_t kNodeBodyFlags = static_cast<uint32_t>(-31514);
constexpr uint32_t kNodeTimeCtrl = static_cast<uint32_t>(-19444);
constexpr uint32_t kNodeStateAnim = static_cast<uint32_t>(-24525);
constexpr uint32_t kNodeTrailFx = 9057;
constexpr uint32_t kNodeVec = 1014;
constexpr uint32_t kNodeRot = 1011;

// The messages the body sends: an object message with an actor and a flag, and one with an event and a value.
struct ResidencyMsg_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t isResident;
};

struct EventMsg_s {
  obj::objMsg_s msg;
  uint32_t event;
  uint32_t value;
};

// The hit resolver's state: the sphere it keeps (its radius, last centre and whether that is valid), then the step
// height, ignore mask and rotation flag, the floor triangle's sizes and angles and the floor rotation.
void SerialiseHit(serialise::serialiseStream_s* stream, pinataactorBodyHit_s* hit) {
  using namespace serialise;
  actor::SetSize<pinataactorBodyHit_s>(stream);
  pinataactorBodyHitSphere_s* sphere = &hit->sphere;
  actor::SerialiseSubStructure(stream, sphere, static_cast<uint32_t>(sizeof(*sphere)), "sphere", [&] {
    actor::SetSize<pinataactorBodyHitSphere_s>(stream);
    RWFloat(stream, &sphere->radius, "radius");
    actor::SerialiseMember(stream, &sphere->currentWp, "currentWp", kNodeVec, 1, ml::mlVec_Serialise);
    RWBool(stream, &sphere->validWp, "validWp");
  });
  RWFloat(stream, &hit->stepHeight, "stepHeight");
  RWIntLeaveSuccess(stream, &hit->ignoreMask, "ignoreMask");
  RWInt(stream, &hit->disableAdjustRotation, "disableAdjustRotation");
  pinataactorBodyHitTriangle_s* triangle = &hit->triangle;
  actor::SerialiseSubStructure(stream, triangle, static_cast<uint32_t>(sizeof(*triangle)), "triangle", [&] {
    actor::SetSize<pinataactorBodyHitTriangle_s>(stream);
    RWFloat(stream, &triangle->width, "width");
    RWFloat(stream, &triangle->length, "length");
    RWFloat(stream, &triangle->forwardsOffset, "forwardsOffset");
    RWFloat(stream, &triangle->frontSphereRadius, "frontSphereRadius");
    RWFloat(stream, &triangle->backSphereRadius, "backSphereRadius");
    RWFloat(stream, &triangle->pitchMaxRange, "pitchMaxRange");
    RWFloat(stream, &triangle->rollMaxRange, "rollMaxRange");
  });
  actor::SerialiseMember(stream, &hit->floorRot, "floorRot", kNodeRot, 1, ml::mlRot_Serialise);
}

}  // namespace

// _pinataactorBodyInstConstruct(body, params, fromStream): the hit resolver's sphere and step from the params, the
// distances cleared, the actor told (528), the hit resolver set up, the strategy flags the selectors ignore set the
// first time, and (unless loading) the starting flags and the time line; then the sphere's offset, the scene id and the floor probes
// cleared. Returns 1.
int32_t _pinataactorBodyInstConstruct(pinataactorBodyInst_s* body, const pinataactorBodyParams_s* params, int32_t fromStream) {
  body->hit.sphere.radius = params->sphereRadius;
  avatar::avatarInst_s* actor = ActorOfBody(body);
  body->hit.stepHeight = params->stepHeight;
  body->distanceTravelled = 0.0f;
  body->distanceTravelledSinceLastRomance = 0.0f;
  body->distanceTravelledSinceLastFight = 0.0f;
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgBodyConstructed);
  actor::SendMsg(actor, &msg);
  pinataactorBodyResolveHitsConstruct(body, params);
  if (gIgnoredStrategyFlagsSet == 0) {
    for (const uint32_t flag : kIgnoredStrategyFlags) {
      entity::entityStrategyPinataAnimalIgnoreFlag(flag);
    }
    gIgnoredStrategyFlagsSet = 1;
  }
  if (fromStream == 0) {
    for (const uint32_t flag : kNewBodyFlags) {
      body->flags[flag] = 1;
    }
    pinataactorBodyTimeLineConstruct(body, params->actorBody.params.scene);
  }
  body->hit.sphere.offset = {};
  body->sceneId = 0;
  body->lastGoodHitResolverHeight[0] = 0.0f;
  body->lastGoodHitResolverHeightIsValid[0] = 0;
  body->lastGoodHitResolverHeight[1] = 0.0f;
  body->lastGoodHitResolverHeightIsValid[1] = 0;
  body->lastGoodHitResolverHeight[2] = 0.0f;
  body->lastGoodHitResolverHeightIsValid[2] = 0;
  return 1;
}
DETIP_NATIVE(sub_82501138, _pinataactorBodyInstConstruct);

// _pinataactorBodyInstDestruct(body): the push out cylinders, the time line asset (left in place), the state anim's
// buffer and the link let go, and the trail released.
void _pinataactorBodyInstDestruct(pinataactorBodyInst_s* body) {
  pinataactorBody_meDestroyCylinders(body);
  const void* asset = body->timeCtrl.events.get();
  if (asset != nullptr) {
    asset::assetManCloseData(asset);
  }
  if (body->stateAnim.buffer != nullptr) {
    gl::glMemFree(body->stateAnim.buffer);
    body->stateAnim.buffer = nullptr;
  }
  // The link is the evolve glow (fx::effectPinataEvolve) the evolve strategy or its net sync made: it lets go of the
  // actor before the body goes.
  pinataactorBodyLink_s* link = body->link;
  if (link != nullptr) {
    reinterpret_cast<fx::effectPinataEvolve*>(link)->avatar = nullptr;
    body->link = nullptr;
  }
  support::supportAvatarTrailRelease(ActorOfBody(body), &body->trailFx);
}
DETIP_NATIVE(sub_82501260, _pinataactorBodyInstDestruct);

// pinataactorBodyUpdateActorBodyRadius(body): the actor body's radius as half the span the actor's hit volumes cover
// (each sphere's centre z less and plus its radius), scaled; unchanged when the actor has no stats or no volume. The
// span grows with fsel, so a NaN bound is replaced as the original's is.
void pinataactorBodyUpdateActorBodyRadius(pinataactorBodyInst_s* body) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  float low = 0.0f;
  float high = low;
  const stats::statsCommon_s* stats = ActorStats(actor);
  if (stats == nullptr) {
    return;
  }
  bool found = false;
  const uint32_t mask = stats::statsCommonGetBodyRadiusSwitchMask(stats);
  for (uint32_t i = 0; i < kVolumeSwitches; ++i) {
    const uint32_t bit = (i & 0x20) != 0 ? 0u : (1u << i);
    if ((bit & mask) == 0) {
      continue;
    }
    const uint32_t switchId = i & 0xFFFF;
    const avatar::avatarVolumeUnit_s* volume = avatar::avatarVolumeGetFirstVolumeUnitMatching(actor, kVolumeHit, 0, switchId, 1);
    while (volume != nullptr) {
      // The record as the sphere volume it is: its radius (+16) and centre (+20).
      const db::dbVolumeSphere_s* sphere = reinterpret_cast<const db::dbVolumeSphere_s*>(volume);
      const float centre = sphere->centre.z;
      const float radius = sphere->unit.radius;
      const float top = radius + centre;
      const float bottom = centre - radius;
      if (found) {
        const float belowLow = bottom - low;
        const float aboveHigh = top - high;
        low = belowLow >= 0.0f ? low : bottom;
        high = aboveHigh >= 0.0f ? top : high;
      } else {
        found = true;
        low = bottom;
        high = top;
      }
      volume = avatar::avatarVolumeFindNextUnit(actor, volume, kVolumeHit, switchId);
    }
  }
  const float scale = stats::statsCommonGetBodyRadiusScale(stats);
  if (!found) {
    return;
  }
  const float scaledLow = scale * low;
  body->actorBody.radius = (scale * high - scaledLow) * 0.5f;
}
DETIP_NATIVE(sub_825012D0, pinataactorBodyUpdateActorBodyRadius);

// pinataactorBody_meSendResidencyMessage(actor, isResident): the current player told the pinata became a resident or
// stopped being one.
void pinataactorBody_meSendResidencyMessage(avatar::avatarInst_s* actor, uint32_t isResident) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  ResidencyMsg_s msg;
  obj::objMsgInit(&msg.msg, kMsgResidency);
  msg.actor = actor;
  msg.isResident = isResident;
  player::playerInstSendMessage(player, &msg);
}
DETIP_NATIVE(sub_825013E8, pinataactorBody_meSendResidencyMessage);

// pinataactorBodyUpdateResidency(body): a pinata that should be resident and is not becomes one (a history event, its
// owner set, the player told, the walk, run and romance abilities of a resident unless it is a helper or a client's
// pinata at rest, and a happy meter boost when its garden gives one); one that is resident and should not leaves (the
// visitor's abilities).
void pinataactorBodyUpdateResidency(pinataactorBodyInst_s* body) {
  avatar::avatarInst_s* actor = ActorOfBody(body);
  const stats::statsCommon_s* stats = ActorStats(actor);
  const uint8_t wantResident = body->flags[kFlagWantResident];
  const uint8_t resident = body->flags[kFlagResident];
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  pinatajuice::pinatajuiceInst_s* ownJuice = &PinataActorOf(actor)->juice;
  if (wantResident == 0) {
    if (resident == 0) {
      return;
    }
    body->flags[kFlagResident] = 0;
    pinataactorBody_meSendResidencyMessage(actor, 0);
    if (ownJuice->owner == kOwnerGarden) {
      support::supportPinataMsg_Send_SetOwner(actor, kOwnerVisitor);
    }
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityWalk, stats::statsCommonGetVisitorWalkAbility(stats));
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRun, stats::statsCommonGetVisitorWalkAbility(stats));
    support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRomance, stats::statsCommonGetVisitorRomanceAbility(stats));
    return;
  }
  if (resident != 0) {
    return;
  }
  player::playerHistory_s* history = player != nullptr ? player::playerInstGetHistory(player) : nullptr;
  const pinatajuice::pinatajuiceInst_s* juice = avatar::avatarInstGetJuice(actor);
  const garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  if (history != nullptr && ui::uiTutorialGetFrozen() == 0) {
    const int32_t tag = support::supportPinataAnimalGetBaseTag(avatar::avatarInstGetTag(actor));
    player::playerHistoryAddEventEx(history, kHistoryBecameResident, tag, 1);
  }
  body->flags[kFlagResident] = 1;
  body->flags[kFlagBecameResident] = 1;
  if (ownJuice->owner == kOwnerVisitor) {
    support::supportPinataMsg_Send_SetOwner(actor, kOwnerGarden);
  }
  pinataactorBody_meSendResidencyMessage(actor, 1);
  body->flags[kFlagResidentClearA] = 0;
  body->flags[kFlagResidentClearB] = 0;
  if (avatar::avatarInstGetType(actor) != kTagClassHelper) {
    bool restingClient = false;
    if (live::liveSessionInstIsClient(0) != 0) {
      restingClient = avatar::avatarInstGetTimerSecs(actor) == 0.0f;
    }
    if (!restingClient) {
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityWalk, stats::statsCommonGetResidentWalkAbility(stats));
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRun, stats::statsCommonGetResidentWalkAbility(stats));
      support::supportPinataMsg_Send_AbilityModify(actor, kAbilityRomance, stats::statsCommonGetResidentRomanceAbility(stats));
    }
  }
  if (garden == nullptr || garden::gardenMainGetResidentHappyBoost(garden) <= 0) {
    return;
  }
  EventMsg_s msg;
  obj::objMsgInit(&msg.msg, kMsgHappyMeterEvent);
  msg.event = kHappyBecameResident;
  msg.value = kHappyValue;
  actor::SendMsg(actor, &msg.msg);
}
DETIP_NATIVE(sub_82501460, pinataactorBodyUpdateResidency);

// pinataactorBodyInst_Serialise(stream, body): the pinata body's saved state: its flags, target, hit resolver, time
// control, net sync state transition, distances travelled, state anim, turning, the hit resolver's last good heights,
// its trail (its effect cleared on a read, as is the link) and the two live interaction flags. The original returns
// whatever its last call left; its caller, the serialise table, does not read it. Returns 1.
int32_t pinataactorBodyInst_Serialise(serialise::serialiseStream_s* stream, pinataactorBodyInst_s* body) {
  using namespace serialise;
  actor::SetSize<pinataactorBodyInst_s>(stream);
  actor::SerialiseMember(stream, &body->flags, "_flag", kNodeBodyFlags, 1, [&] { pinataactorBodyFlag_Serialise(stream, body->flags); });
  RWPointer(stream, &body->targetAvatar, "targetAvatar");
  actor::SerialiseMember(stream, &body->targetPosition, "targetPosition", kNodeVec, 1, ml::mlVec_Serialise);
  actor::SerialiseSubStructure(stream, &body->hit, static_cast<uint32_t>(sizeof(body->hit)), "hit", [&] { SerialiseHit(stream, &body->hit); });
  actor::SerialiseMember(stream, &body->timeCtrl, "timeCtrl", kNodeTimeCtrl, 1, support::supportPinataTimeCtrl_Serialise);
  pinataactorBodyNetSync_s* netsync = &body->_netsync;
  actor::SerialiseSubStructure(stream, netsync, static_cast<uint32_t>(sizeof(*netsync)), "_netsync", [&] {
    actor::SetSize<pinataactorBodyNetSync_s>(stream);
    RWBool(stream, &netsync->isStateTransitionSet, "isStateTransitionSet");
    RWIntLeaveSuccess(stream, &netsync->wantedStateTransition, "wantedStateTransition");
    RWInt(stream, &netsync->wantedStateTransitionNum, "wantedStateTransitionNum");
  });
  RWFloat(stream, &body->distanceTravelled, "distanceTravelled");
  RWFloat(stream, &body->distanceTravelledSinceLastRomance, "distanceTravelledSinceLastRomance");
  RWFloat(stream, &body->distanceTravelledSinceLastFight, "distanceTravelledSinceLastFight");
  actor::SerialiseMember(stream, &body->stateAnim, "stateAnim", kNodeStateAnim, 1, support::supportPinataActorStateAnim_Serialise);
  RWInt(stream, &body->turnCounter, "turnCounter");
  RWFloat(stream, &body->turnYawAccumulator, "turnYawAccumulator");
  RWFloat(stream, &body->turnResetTimer, "turnResetTimer");
  RWFloat(stream, &body->lastGoodHitResolverHeight[0], "lastGoodHitResolverHeightBack");
  RWFloat(stream, &body->lastGoodHitResolverHeight[1], "lastGoodHitResolverHeightFrontLeft");
  RWFloat(stream, &body->lastGoodHitResolverHeight[2], "lastGoodHitResolverHeightFrontRight");
  support::supportAvatarTrail_s* trail = &body->trailFx;
  actor::SerialiseMember(stream, trail, "trailFx", kNodeTrailFx, 1, [&] {
    actor::SetSize<support::supportAvatarTrail_s>(stream);
    if (stream->streamType == kStreamRead) {
      trail->effect = nullptr;
    }
  });
  if (stream->streamType == kStreamRead) {
    body->link = nullptr;
  }
  RWBool(stream, &body->availableForInteractionUseOnlyForLive, "availableForInteractionUseOnlyForLive");
  RWBool(stream, &body->availableForCursorInteractionUseOnlyForLive, "availableForCursorInteractionUseOnlyForLive");
  return 1;
}
DETIP_NATIVE(sub_82501690, pinataactorBodyInst_Serialise);

}  // namespace detip::native::pinataactor
