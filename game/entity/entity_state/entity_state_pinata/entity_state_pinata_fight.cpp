// entity_state_pinata_fight, native: the fight state: two pinatas facing off, attacking, dodging and blocking until one
// wins (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.cpp). The update net sync is in
// entity_state_pinata_fight/entity_state_pinata_fight_netsync.cpp.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body.h"
#include "game/anim/anim.h"
#include "game/asset/asset.h"
#include "game/db/db_types.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_pending.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_fly_support.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_serialise.h"
#include "game/obj/obj.h"
#include "game/serialise/serialise.h"
#include "game/stats/stats.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rnd.h"

namespace detip::native::entity {

using namespace statepinata;
namespace fpu = ml::fpu;

namespace {

using FightInst = entityStatePinataFightInst_s;

// supportPinataActorStateTransition_e values the fight leaves by (retail numbers).
constexpr uint32_t kTransitionStand = 98;
constexpr uint32_t kTransitionNoOpponent = 99;
constexpr uint32_t kTransitionButtonA = 48;
constexpr uint32_t kTransitionButtonB = 100;
constexpr uint32_t kTransitionTurn = 113;

// The workspace button ids that end a fight (supportPinataActorStateGetWorkspace).
constexpr uint32_t kButtonA = 8198;
constexpr uint32_t kButtonB = 20488;
constexpr uint32_t kButtonTurn = 16384;

// The juice's runtime flags the fight reads (pinatajuiceInst_s +0x21C).
constexpr uint32_t kJuiceCanFly = 0x400;
constexpr uint32_t kJuiceFloats = 0x2;

// The anim events the fight answers.
constexpr uint16_t kAnimEventScare = 19;
constexpr uint16_t kAnimEventProjectile = 61;

// The messages the handler answers.
constexpr uint32_t kMsgAnimEvent = 11;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgAvatarGone = 316;
constexpr uint32_t kMsgAvatarGoneToo = 317;
constexpr uint32_t kMsgIncomingAttack = 466;
constexpr uint32_t kMsgProjectileHit = 467;
constexpr uint32_t kMsgSetFightState = 469;
constexpr uint32_t kMsgGetFightState = 470;
constexpr uint32_t kMsgSetAttackProb = 471;
constexpr uint32_t kMsgAdjustAttackProb = 472;
constexpr uint32_t kMsgGetAttackProb = 473;
constexpr uint32_t kMsgGetTargetPosition = 480;
constexpr uint32_t kMsgSetFightOutcome = 583;

// Callouts by the fighter's logical size.
constexpr int32_t kCalloutSmall = 89;
constexpr int32_t kCalloutMedium = 88;
constexpr int32_t kCalloutLarge = 87;

// The objInst_s dirty flag the fight state sets on itself for its next update.
constexpr uint32_t kDirtyFightState = 1;

// The size of a projectile's hit effect asset id.
constexpr uint32_t kAidBytes = 8;

constexpr char kAnimFightHover[] = "fighthover";
constexpr char kAnimHover[] = "hover";
constexpr char kAnimHover1[] = "hover1";

constexpr float kHoverAbove = 5.0f;
constexpr float kRiseSpeed = 15.0f;
constexpr float kBlockedCalloutScale = std::bit_cast<float>(0x3EAAA64Cu);  // 0x82161D24: 0.3333
constexpr float kMediumCalloutScale = std::bit_cast<float>(0x3F2AA64Cu);   // 0.6666
constexpr float kSmallCalloutScale = std::bit_cast<float>(0x3EAAA64Cu);    // 0.3333
constexpr float kOpponentBolder = std::bit_cast<float>(0xBDCCCCCDu);       // 0x821614C8: -0.1, to the opponent
constexpr float kHitBolder = std::bit_cast<float>(0x3DCCCCCDu);            // 0x8215C720: 0.1, to the pinata hit
constexpr float kOpponentAttackProb = std::bit_cast<float>(0x3E4CCCCDu);   // 0x820C92DC: 0.2
constexpr float kOwnAttackProb = std::bit_cast<float>(0x3F4CCCCDu);        // 0x8204CCD0: 0.8

FightInst* AsFight(obj::objInst_s* inst) {
  return reinterpret_cast<FightInst*>(inst);
}

// The callout of an actor's size class (up to 3 small, up to 7 medium, else large).
int32_t SizeCallout(int32_t size) {
  return size <= 3 ? kCalloutSmall : (size <= 7 ? kCalloutMedium : kCalloutLarge);
}

// The charge effect killed, if there is one.
void KillChargeEffect(FightInst* state) {
  fx::effectElectricity* effect = state->chargeEffect;
  state->wasCharging = 0;
  if (effect != nullptr) {
    fx::effectMainKillEffect(&effect->base);
    state->chargeEffect = nullptr;
  }
}

// A new electricity effect on an avatar with the fight's texture (operator new, then its constructor), or null when
// the allocation fails.
fx::effectElectricity* NewElectricity(FightInst* state, app::appScene_s* scene, avatar::avatarInst_s* avatar) {
  void* memory = Allocate(sizeof(fx::effectElectricity));
  if (memory == nullptr) {
    return nullptr;
  }
  return fx::effectElectricity__effectElectricity(static_cast<fx::effectElectricity*>(memory), scene, avatar, state->electricTexture, nullptr);
}

// The scene emitter of a handle fxNextGenSceneExecAsset returned: the list in its high byte, the slot in its low one.
fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const uint32_t bits = static_cast<uint32_t>(handle);
  return workspace->lists[(bits >> 8) & 0xFF]->slots[bits & 0xFF];
}

// Leaving: the exit transition asked for, OutOf, and Done unless a flyer starts its fight hover.
void LeaveFight(FightInst* state, actor::actorBodyInst_s* actorBody, uint32_t transition) {
  state->exitStateTransition = transition;
  state->mode = kFightModeOutOf;
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&EntityPinataBodyOf(actorBody)->pinataBody, transition);
  if (state->flyingFighter != 0 && actor::actorBodyAnimSetAnimSafe(actorBody, kAnimFightHover) != 0) {
    return;
  }
  entityStatePinataFightSetMode(state, EntityPinataBodyOf(actorBody), kFightModeDone);
}

// A projectile hit while dodging: the blocked callout of the pinata's size (a third of the scale) and the block sent.
void BlockProjectile(avatar::avatarInst_s* actor) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor));
  runTime->flags |= avatar::kRunTimeHasScale;
  runTime->scale = kBlockedCalloutScale;
  if (size > 0) {
    avatar::avatarCalloutExec(&actor->_callout, SizeCallout(size), nullptr, runTime, actor, actor);
  }
  entityStatePinataFightNetSyncSendCallout(actor);
}

// A projectile hit otherwise: the projectile's hit effect played at the hit, aimed along its normal. The original reads
// the projectile's stats from guest address 0 on when it has none.
void PlayHitFx(const entityMsgFightProjectileHit_s* hit) {
  avatar::avatarInst_s* projectile = hit->projectile;
  const stats::statsManagerUnit_s* unit = avatar::avatarInstGetObjectStatsUnit(projectile);
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  fx::fxNextGenSceneWorkspace_s* fxScene = app::appSceneGetFxNextGen(projectile->scene);
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  runTime->scale = stats::statsCommonGetProjectileHitFxScale(stats);
  runTime->flags = avatar::kRunTimeHasScale;
  uint8_t aid[kAidBytes];
  std::memcpy(aid, stats::statsCommonGetProjectileHitFxAid(stats), kAidBytes);
  const int32_t handle = fx::fxNextGenSceneExecAsset(fxScene, aid, runTime);
  if (handle == -1) {
    return;
  }
  fx::fxNextGenEmitter_s* emitter = FxEmitter(fxScene, handle);
  emitter->flags |= fx::kEmitterDeleteWhenDone;
  entityStatePinataFight_meSetEmitterParams(emitter, hit->position, hit->normal);
}

// A projectile hit the pinata could have blocked: a forced loss (now, or after one large hit), or else, for a hit that
// counts, both grow bolder (the opponent less, the pinata hit more) and the pinata may lose by its fight ability's
// chance. It is hit small, or medium two or more abilities below its opponent; a loss is one size larger. Nothing is
// taken up over the state it is in, or over a loss or dizziness required or running.
void TakeBlockableHit(FightInst* state, avatar::avatarInst_s* actor, const entityMsgFightProjectileHit_s* hit) {
  bool lost = false;
  avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
  const uint32_t ability = static_cast<uint32_t>(support::supportPinataFightGetFightAbility(actor->scene, actor)) & 0xFFu;
  const uint32_t opponentAbility = static_cast<uint32_t>(support::supportPinataFightGetFightAbility(opponent->scene, opponent)) & 0xFFu;
  if (state->mustTakeHit != 0) {
    if (state->mustLoseNow != 0) {
      support::supportPinataMsg_Send_SetFightState(actor, kFightLost);
      support::supportPinataMsg_Send_SetFightState(opponent, kFightWon);
      lost = true;
    }
    if (state->mustLoseAfterOneHitLarge != 0) {
      entityStatePinataFightSetFightState(state, kFightHitLarge, 0);
      support::supportPinataMsg_Send_SetFightState(opponent, kFightWon);
      return;
    }
  } else if (hit->counts != 0) {
    support::supportPinataMsg_Send_AdjustAttackProb(opponent, kOpponentBolder);
    support::supportPinataMsg_Send_AdjustAttackProb(actor, kHitBolder);
    const float chance = support::supportPinataFightAbilityPercentage(actor, opponent);
    if (ml::mlRndInstFloat(ml::mlRndGetGlobalPtr(), chance)) {
      support::supportPinataMsg_Send_SetFightState(actor, kFightLost);
      support::supportPinataMsg_Send_SetFightState(opponent, kFightWon);
      lost = true;
    }
  }
  const bool outclassed = static_cast<int32_t>(opponentAbility - ability) >= 3;
  int32_t taken = outclassed ? kFightHitMedium : kFightHitSmall;
  if (lost) {
    taken = outclassed ? kFightHitLarge : kFightHitMedium;
  }
  const int32_t current = state->fightState;
  if (taken == current) {
    return;
  }
  const int32_t required = state->requiredState;
  if (required == kFightLost || current == kFightLost || required == kFightDizzy || current == kFightDizzy) {
    return;
  }
  entityStatePinataFightSetFightState(state, taken, 0);
}

// A projectile hit the pinata could not block: a dizzy pinata takes a large hit; otherwise a hit that counts makes the
// opponent timid (its attack probability set to 0.2) and the pinata bold (0.8).
void TakeUnblockableHit(FightInst* state, avatar::avatarInst_s* actor, const entityMsgFightProjectileHit_s* hit) {
  if (state->fightState == kFightDizzy) {
    entityStatePinataFightSetFightState(state, kFightHitLarge, 0);
    return;
  }
  if (hit->counts == 0) {
    return;
  }
  avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
  entityMsgFightAttackProb_s setProb;
  obj::objMsgInit(&setProb.msg, kMsgSetAttackProb);
  setProb.probability = kOpponentAttackProb;
  actor::SendMsg(opponent, &setProb.msg);
  state->toAttackProb = kOwnAttackProb;
}

// An attack coming in, when the pinata can block and is not set against it: a must block dodges, a must take hit does
// not block; otherwise it dodges with its stats' block chance.
void AnswerIncomingAttack(FightInst* state, avatar::avatarInst_s* actor) {
  if (entityStatePinataFight_meIsAvailableToBlock(state) == 0 || state->notBlocking != 0) {
    return;
  }
  bool dodge = state->mustBlock != 0;
  if (!dodge && state->mustTakeHit == 0) {
    const float chance = stats::statsActorGetBlockChance(ActorStats(actor));
    const uint32_t seed = ml::NextRandomSeed();
    dodge = ml::RandomUnit(seed) <= chance;
  }
  if (dodge) {
    entityStatePinataFightSetFightState(state, kFightDodgeInto, 0);
  } else {
    state->notBlocking = 1;
  }
}

}  // namespace

// entityStatePinataFight_meGetSize(sizeInfo): the sizes of a pinata fight state and of its parameters (816 and 336
// bytes on the guest).
void entityStatePinataFight_meGetSize(obj::objSizeInfo_s* sizeInfo) {
  sizeInfo->instance = sizeof(entityStatePinataFightInst_s);
  sizeInfo->parameters = sizeof(entityStatePinataFightParams_s);
}
DETIP_NATIVE(sub_8241B7B0, entityStatePinataFight_meGetSize);

// entityStatePinataFightClassFuncGet(): the pinata fight state's function table, filled on the first call:
// actorStateClassFuncInit's, with its own slots and its update net sync (set 1: pack, unpack, size, the parameters'
// size and the execute).
obj::objFunc_s* entityStatePinataFightClassFuncGet() {
  static actor::ClassFuncTable<actor::actorStateFunc_s> table{New<actor::actorStateFunc_s>(), false};
  return actor::ClassFuncGet(table, [] {
    actor::actorStateFunc_s* funcs = table.funcs;
    actor::actorStateClassFuncInit(funcs);
    funcs->obj.getSize = entityStatePinataFight_meGetSize;
    funcs->obj.constructor = entityStatePinataFight_meInstConstruct;
    funcs->obj.destructor = entityStatePinataFight_meInstDestruct;
    funcs->preAnim = entityStatePinataFight_meInstPreAnim;
    funcs->obj.message = entityStatePinataFight_meInstMessage;
    actor::SetNetSync(funcs->obj.netsync[obj::kSetUpdate], entityStatePinataFightNetSyncPackUpdate, entityStatePinataFightNetSyncUnpackUpdate, entityStatePinataFightNetSyncGetUpdateSize, entityStatePinataFightNetSyncGetUpdateParamsSize, entityStatePinataFightNetSyncExecuteUpdate);
  });
}
DETIP_NATIVE(sub_8241B7C8, entityStatePinataFightClassFuncGet);

// entityStatePinataFight_meInstConstruct(state, params, fromStream): a new fight starts standing (dizzy when the body
// asked for it), with no forced outcomes. Without an opponent it leaves at once; with one it faces it, flies when the
// pinata can, marks the body fighting and disables its target group. In every case but leaving, the fight's effect
// bundles are loaded by the actor's stats' bundle tag. Always succeeds. (Without stats the original reads the tag at
// guest address 0x548.)
int32_t entityStatePinataFight_meInstConstruct(obj::objInst_s* inst, const obj::objParams_s* objParams, int32_t fromStream) {
  FightInst* state = AsFight(inst);
  actor::actorBodyInst_s* actorBody = ActorBody(&state->state);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  avatar::avatarInst_s* actor = actorBody->actor;
  if (fromStream == 0) {
    if (BodyFlag(body, kFlagDizzy) != 0) {
      state->requiredState = kFightDizzy;
      BodyFlag(body, kFlagDizzy) = 0;
    } else {
      state->requiredState = kFightStand;
    }
    state->mustBlock = 0;
    state->mustTakeHit = 0;
    state->mustLoseNow = 0;
    state->mustLoseAfterOneHitLarge = 0;
    const auto* params = reinterpret_cast<const entityStatePinataFightParams_s*>(objParams);
    state->standTransition = params->standTransition;
    body->pinataBody._netsync.isStateTransitionSet = 0;
    avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
    if (opponent == nullptr) {
      state->exitStateTransition = kTransitionNoOpponent;
      state->mode = kFightModeOutOf;
      pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, kTransitionNoOpponent);
      if (state->flyingFighter != 0 && actor::actorBodyAnimSetAnimSafe(actorBody, kAnimFightHover) != 0) {
        return 1;
      }
      entityStatePinataFightSetMode(state, body, kFightModeDone);
      return 1;
    }
    avatar::avatarPosGet(opponent, &state->targetPosition);
    state->toAttackProb = 0.5f;
    state->flyingFighter = (JuiceOf(actor)->runtime.hasFlagsTo & kJuiceCanFly) != 0 ? 1u : 0u;
    BodyFlag(body, kFlagFighting) = 1;
    BodyFlag(body, kFlagFightLock) = 1;
    entityStatePinataFightSetMode(state, body, kFightModeInto);
    state->nextState = kFightStand;
    state->prevState = 0;
    state->isCaught = 0;
    libcmt::strncpy_s(state->electricTexture, kFightTextureAidSize, params->electricTexture, kFightTextureAidSize - 1);
    SetTargetGroupDisabled(body, true);
  }
  char statsAid[stats::kAidTextSize];
  uint8_t bundleAid[kAidBytes];
  stats::statsCommonGetStatsAidFromTag(stats::statsActorGetFightBundleTag(ActorStats(actor)), statsAid);
  asset::statsCommonGetStatsAidFromTag(statsAid, bundleAid);
  asset::assetDbPackageManagerLoadBundlesX(bundleAid, &state->bundles.unit, 0, 0);
  return 1;
}
DETIP_NATIVE(sub_8241B890, entityStatePinataFight_meInstConstruct);

// entityStatePinataFight_meInstDestruct(state): the body no longer fighting, the charge effect killed, the target group
// enabled again and the effect bundles freed.
void entityStatePinataFight_meInstDestruct(obj::objInst_s* inst) {
  FightInst* state = AsFight(inst);
  entityBodyPinataInst_s* body = PinataBody(&state->state);
  BodyFlag(body, kFlagFighting) = 0;
  BodyFlag(body, kFlagFightLock) = 0;
  KillChargeEffect(state);
  SetTargetGroupDisabled(body, false);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&state->bundles.unit);
}
DETIP_NATIVE(sub_8241BA30, entityStatePinataFight_meInstDestruct);

// entityStatePinataFightSetMode(state, body, mode): the fight's mode, and what entering it does: Init goes straight
// into Into; Into lets a floating pinata drop its gravity and, for a flyer able to hover, rises to hover 5 above its
// position plus its model's scaled height (Run otherwise); OutOf asks for the exit transition and, unless a flyer
// starts its fight hover, goes on to Done; Done asks for the exit transition again and picks the next state from it.
void entityStatePinataFightSetMode(entityStatePinataFightInst_s* state, entityBodyPinataInst_s* body, uint32_t mode) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(body);
  for (;;) {
    avatar::avatarInst_s* actor = BodyActor(body);
    const stats::statsActorCommon_s* stats = ActorStats(actor);
    state->mode = mode;
    switch (mode) {
      case kFightModeInit:
        mode = kFightModeInto;
        continue;
      case kFightModeInto: {
        if ((JuiceOf(actor)->runtime.hasFlagsTo & kJuiceFloats) != 0 && BodyFlag(body, kFlagGrounded) == 0) {
          support::supportPinataActorMoveSetOptionalGravity(actorBody, 0);
          support::supportPinataActorMoveSetAddVelocityToPosition(actorBody, 0, 1, 0);
        }
        if (state->flyingFighter == 0 || state->fightState == kFightDizzy || BodyFlag(body, kFlagGrounded) != 0) {
          entityStatePinataFightSetMode(state, body, kFightModeRun);
          BodyFlag(body, kFlagHovering) = 0;
          return;
        }
        ml::mlVec position;
        avatar::avatarPosGet(actor, &position);
        float height = 0.0f;
        if (const db::dbModel_s* model = actor->_model.model; model != nullptr) {
          if (const db::dbExtent_s* extent = model->runtime->unit5; extent != nullptr) {
            const float scaled = actor->_model.scale.z * actor->scale.z;
            height = std::fabs(scaled * extent->boundingSphereRadius);
          }
        }
        const float above = height + position.y;
        state->hoverHeight = above + kHoverAbove;
        if (actor::actorBodyAnimSetAnimSafe(actorBody, kAnimHover) == 0 && actor::actorBodyAnimSetAnimSafe(actorBody, kAnimHover1) == 0) {
          actor::actorBodyAnimSetAnimSafe(actorBody, kAnimFightHover);
        }
        BodyFlag(body, kFlagHovering) = 1;
        return;
      }
      case kFightModeOutOf:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
        if (state->flyingFighter != 0 && actor::actorBodyAnimSetAnimSafe(actorBody, kAnimFightHover) != 0) {
          return;
        }
        mode = kFightModeDone;
        continue;
      case kFightModeDone:
        pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&body->pinataBody, state->exitStateTransition);
        state->state.wantedStateId = entityStatePinataFight_meGetStateFromTransition(state, stats, state->exitStateTransition);
        return;
      default:
        return;
    }
  }
}
DETIP_NATIVE(sub_8241BAA0, entityStatePinataFightSetMode);

// entityStatePinataFight_meInstPreAnim(state, pad): the animation, the fight state and the state's transitions updated.
void entityStatePinataFight_meInstPreAnim(actor::actorStateInst_s* base, pad::padInfo_s* pad) {
  auto* state = reinterpret_cast<FightInst*>(base);
  entityStatePinataFight_meUpdateAnimState(state, pad);
  entityStatePinataFightUpdateState(state);
  entityStatePinataFight_meUpdateState(state, pad);
}
DETIP_NATIVE(sub_8241BCA8, entityStatePinataFight_meInstPreAnim);

// entityStatePinataFight_meInstMessage(state, msg): the fight's messages: its opponent gone (the opponent cleared),
// anim events, an incoming attack (block or not), a projectile hit (blocked while dodging, else the hit effect, and the
// hit taken), the required fight state set, the fight state asked (19 unless running), the attack probability set,
// adjusted and asked, the target position asked, the state transition message and the forced outcomes set. (The
// original returns nothing in particular; natively 0.)
uint32_t entityStatePinataFight_meInstMessage(obj::objInst_s* inst, obj::objMsg_s* msg) {
  FightInst* state = AsFight(inst);
  avatar::avatarInst_s* actor = StateActor(&state->state);
  switch (msg->id) {
    case kMsgAvatarRemoved:
    case kMsgAvatarGone:
    case kMsgAvatarGoneToo:
      if (support::supportPinataMsg_Send_GetOpponent(actor) == reinterpret_cast<entityMsgFightAvatarGone_s*>(msg)->avatar.get()) {
        support::supportPinataMsg_Send_SetOpponent(actor, nullptr);
      }
      return 0;
    case kMsgAnimEvent:
      entityStatePinataFight_meHandleAnimEvent(state, msg);
      return 0;
    case kMsgIncomingAttack:
      AnswerIncomingAttack(state, actor);
      return 0;
    case kMsgProjectileHit: {
      const auto* hit = reinterpret_cast<const entityMsgFightProjectileHit_s*>(msg);
      if (hit->target.get() != actor) {
        return 0;
      }
      const int32_t fightState = state->fightState;
      if (fightState >= kFightDodge && fightState <= kFightDodgeOutOf) {
        BlockProjectile(actor);
      } else {
        PlayHitFx(hit);
      }
      if (entityStatePinataFight_meIsAvailableToBlock(state) != 0) {
        TakeBlockableHit(state, actor, hit);
      } else {
        TakeUnblockableHit(state, actor, hit);
      }
      return 0;
    }
    case kMsgSetFightState:
      state->requiredState = reinterpret_cast<entityMsgFightState_s*>(msg)->fightState;
      return 0;
    case kMsgGetFightState:
      reinterpret_cast<entityMsgFightState_s*>(msg)->fightState = state->mode == kFightModeRun ? state->fightState : kFightNotRunning;
      return 0;
    case kMsgSetAttackProb:
      state->toAttackProb = reinterpret_cast<entityMsgFightAttackProb_s*>(msg)->probability;
      return 0;
    case kMsgAdjustAttackProb:
      state->toAttackProb += reinterpret_cast<entityMsgFightAttackProb_s*>(msg)->probability;
      return 0;
    case kMsgGetAttackProb:
      reinterpret_cast<entityMsgFightAttackProb_s*>(msg)->probability = state->toAttackProb;
      return 0;
    case kMsgGetTargetPosition:
      reinterpret_cast<entityMsgFightTargetPosition_s*>(msg)->position = state->targetPosition;
      return 0;
    case kMsgStateTransition:
      entityStatePinataFight_meProcessTransitionMsg(&state->state, msg);
      return 0;
    case kMsgSetFightOutcome: {
      const auto* outcome = reinterpret_cast<const entityMsgFightOutcome_s*>(msg);
      state->mustBlock = outcome->mustBlock;
      state->mustLoseNow = outcome->mustLoseNow;
      state->mustTakeHit = outcome->mustTakeHit;
      state->mustLoseAfterOneHitLarge = outcome->mustLoseAfterOneHitLarge;
      return 0;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8241BCF8, entityStatePinataFight_meInstMessage);

// entityStatePinataFightTryToScare(state, event): against an opponent, the pinata grows bolder (its attack probability
// up 0.1, the opponent's down 0.1) and, with the chance of its fight ability's percentage, wins outright with the
// opponent scared.
void entityStatePinataFightTryToScare(entityStatePinataFightInst_s* state, [[maybe_unused]] const anim::animEvent_Common_Structure_s* event) {
  avatar::avatarInst_s* actor = StateActor(&state->state);
  avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
  if (opponent == nullptr) {
    return;
  }
  support::supportPinataMsg_Send_AdjustAttackProb(opponent, kOpponentBolder);
  support::supportPinataMsg_Send_AdjustAttackProb(actor, kHitBolder);
  const float chance = support::supportPinataFightAbilityPercentage(actor, opponent);
  const uint32_t seed = ml::NextRandomSeed();
  const float roll = ml::RandomUnit(seed);
  if (roll > chance) {
    return;
  }
  support::supportPinataMsg_Send_SetFightState(actor, kFightWon);
  support::supportPinataMsg_Send_SetFightState(opponent, kFightScared);
}
DETIP_NATIVE(sub_8241C518, entityStatePinataFightTryToScare);

// entityStatePinataFight_meProcessTransitionMsg(state, msg): the transition a state transition message asks for,
// answered with the button that leads to it: the stand button for stand and its kin (retail transitions 5, 86, 98, 99,
// 106), the two other ending buttons for 48 and 90 and for 100, 16384 for a turn (113); transition 30 becomes 125 with
// no button; any other becomes 127 with the stand button.
void entityStatePinataFight_meProcessTransitionMsg(actor::actorStateInst_s* base, obj::objMsg_s* msg) {
  const auto* state = reinterpret_cast<const FightInst*>(base);
  auto* transition = reinterpret_cast<entityMsgStateTransition_s*>(msg);
  switch (transition->transition) {
    case 5:
    case 86:
    case 98:
    case 99:
    case 106:
      transition->value = static_cast<int32_t>(state->standTransition.buttonState);
      break;
    case 48:
    case 90:
      transition->value = static_cast<int32_t>(kButtonA);
      break;
    case 100:
      transition->value = static_cast<int32_t>(kButtonB);
      break;
    case 113:
      transition->value = static_cast<int32_t>(kButtonTurn);
      break;
    case 30:
      transition->transition = 125;
      transition->value = 0;
      break;
    default: {
      const uint32_t button = state->standTransition.buttonState;
      transition->transition = 127;
      transition->value = static_cast<int32_t>(button);
      break;
    }
  }
}
DETIP_NATIVE(sub_8241C608, entityStatePinataFight_meProcessTransitionMsg);

// entityStatePinataFight_meGetStateFromTransition(state, stats, transition): the body state a transition out of the
// fight leads to (retail ids): 50 for 32 and 33, 64 for 48, 104 for 96, for 98 a flyer's 50 or else 106, 106 for 99,
// 107 for 100, 120 for 113; any other leads nowhere (0) for a local pinata and to 106 for a remote one.
uint32_t entityStatePinataFight_meGetStateFromTransition(entityStatePinataFightInst_s* state, [[maybe_unused]] const stats::statsActorCommon_s* stats, uint32_t transition) {
  switch (transition) {
    case 32:
    case 33:
      return 50;
    case 48:
      return 64;
    case 96:
      return 104;
    case 98:
      return state->flyingFighter != 0 ? 50u : 106u;
    case 99:
      return 106;
    case 100:
      return 107;
    case 113:
      return 120;
    default:
      return IsLocal(StateActor(&state->state)) ? 0u : 106u;
  }
}
DETIP_NATIVE(sub_8241C840, entityStatePinataFight_meGetStateFromTransition);

// entityStatePinataFight_meUpdateAnimState(state, pad): while flying Into, the body rises at 15 a second until it
// reaches its hover height, then the fight runs; OutOf goes on to Done, asking for the exit transition and picking the
// next state from it.
void entityStatePinataFight_meUpdateAnimState(entityStatePinataFightInst_s* state, [[maybe_unused]] pad::padInfo_s* pad) {
  const uint32_t mode = state->mode;
  avatar::avatarInst_s* actor = StateActor(&state->state);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
  if (mode == kFightModeInto) {
    ml::mlVec position;
    avatar::avatarPosGet(actor, &position);
    if (position.y >= state->hoverHeight) {
      state->mode = kFightModeRun;
      return;
    }
    ml::mlVec velocity{actorBody->_move.wantedVelocity.x, kRiseSpeed, actorBody->_move.wantedVelocity.z};
    actor::actorBodyMoveSetWantedVelocity(actorBody, &velocity);
    return;
  }
  if (mode != kFightModeOutOf) {
    return;
  }
  const stats::statsActorCommon_s* stats = ActorStats(actorBody->actor);
  state->mode = kFightModeDone;
  pinataactor::pinataactorBodyNetSyncSetWantedStateTransition(&EntityPinataBodyOf(actorBody)->pinataBody, state->exitStateTransition);
  state->state.wantedStateId = entityStatePinataFight_meGetStateFromTransition(state, stats, state->exitStateTransition);
}
DETIP_NATIVE(sub_8241CA98, entityStatePinataFight_meUpdateAnimState);

// entityStatePinataFightUpdateState(state): a fight that is over leaves for stand; otherwise the required fight state
// is taken up, or, once its anim stream ends and the attack delay runs out, the next one. A dodger whose opponent is
// gone or in fight state 8 comes out of its dodge.
void entityStatePinataFightUpdateState(entityStatePinataFightInst_s* state) {
  const int32_t fightState = state->fightState;
  avatar::avatarInst_s* actor = StateActor(&state->state);
  actor::actorBodyInst_s* actorBody = ActorBodyOf(actor);
  if (fightState == kFightOver) {
    LeaveFight(state, actorBody, kTransitionStand);
    return;
  }
  const int32_t required = state->requiredState;
  if (required != fightState) {
    entityStatePinataFightSetFightState(state, required, 0);
  } else if (avatar::avatarAnimGetStreamPlayMode(actor) != 0 && avatar::avatarAnimIsStreamAtEnd(actor, 0) != 0) {
    const int32_t next = state->nextState;
    // The original tests the delay's bits, so a negative zero still counts down.
    if (std::bit_cast<uint32_t>(state->attackDelay) != 0) {
      const float left = state->attackDelay - actor->_timer.secs;
      state->attackDelay = std::max(left, 0.0f);
    }
    if (state->attackDelay == 0.0f) {
      entityStatePinataFightSetFightState(state, next, 1);
    }
  }
  if (state->fightState != kFightDodge) {
    return;
  }
  avatar::avatarInst_s* opponent = support::supportPinataMsg_Send_GetOpponent(actor);
  if (opponent == nullptr || support::supportPinataMsg_Send_GetFightState(opponent) == kFightRetail8) {
    entityStatePinataFightSetFightState(state, kFightDodgeOutOf, 0);
  }
}
DETIP_NATIVE(sub_8241CB80, entityStatePinataFightUpdateState);

// entityStatePinataFightSetFightState(state, fightState, force): the fight state taken up, its anim set, and taken
// again with the next state for as long as the anim cannot be set. Each time: the state is marked for net sync unless
// a session client is running it (forced, or a new state), a hit or the fight's end runs its size callout, a client
// stops at a state it is in already, the next state is chosen (stand, or by what the fight was doing), the attack
// delay cleared, and the state's own entry done: an attack's delay of half a second, the dodges' follow ups, a hit
// large one's loss, the charge's effect killed in state 8, an electric charge's effect made, a hunter's catch.
void entityStatePinataFightSetFightState(entityStatePinataFightInst_s* state, int32_t fightState, uint32_t force) {
  for (;;) {
    entityBodyPinataInst_s* body = PinataBody(&state->state);
    avatar::avatarInst_s* actor = BodyActor(body);
    const live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
    if (session == nullptr || live::liveSessionInstGetState(session) == 0 || live::liveSessionInstGetIsHost(session) != 0) {
      if (force != 0 || state->prevState != fightState) {
        uint32_t& dirty = state->state.__objectInstance._netsync.actualDirtyFlags;
        dirty |= kDirtyFightState;
      }
    }
    if ((fightState >= kFightHitLarge && fightState <= kFightHitSmall) || fightState == kFightLost) {
      entityStatePinataFight_meFightStateCallout(actor, fightState);
    }
    if (live::liveSessionInstIsClient(0) != 0 && state->prevState == fightState) {
      return;
    }
    const int32_t following = state->nextState;
    state->prevState = fightState;
    if (following != kFightDizzy && following != kFightReceivedKOBlow) {
      state->nextState = kFightStand;
    }
    const int32_t current = state->fightState;
    if (current == kFightChargeUp) {
      state->nextState = kFightWon;
    } else if (current == kFightDizzy) {
      state->nextState = fightState == kFightHitLarge ? kFightLost : kFightDizzy;
    }
    state->attackDelay = 0.0f;
    state->fightState = fightState;
    state->requiredState = fightState;
    switch (fightState) {
      case kFightAttack:
        state->attackDelay = 0.5f;
        break;
      case kFightDodge:
        state->nextState = kFightDodgeOutOf;
        break;
      case kFightDodgeInto:
        state->nextState = kFightDodge;
        break;
      case kFightHitLarge:
        if (state->mustLoseNow != 0) {
          state->nextState = kFightLost;
        }
        break;
      case kFightRetail8:
        if (state->wasCharging != 0) {
          KillChargeEffect(state);
        }
        state->notBlocking = 0;
        break;
      case kFightStand:
        state->nextState = kFightRetail8;
        break;
      case kFightChargeUp: {
        avatar::avatarGetFxRunTime()->flags = 0;
        avatar::avatarInst_s* owner = StateActor(&state->state);
        state->chargeEffect = NewElectricity(state, owner->scene, owner);
        state->wasCharging = 1;
        break;
      }
      case kFightDizzy:
        entityStatePinataFightSetMode(state, body, kFightModeInto);
        break;
      case kFightHuntedCaught:
        state->isCaught = 1;
        break;
      default:
        break;
    }
    if (support::supportPinataFightSetAnim(actor, state->fightState) != 0) {
      return;
    }
    fightState = state->nextState;
    force = 0;
  }
}
DETIP_NATIVE(sub_8241CCC8, entityStatePinataFightSetFightState);

// entityStatePinataFight_meFightStateCallout(actor, fightState): a medium or small hit sets the callout's scale (two
// thirds, one third); an actor with a logical size runs the callout of its size class (up to 3 small, up to 7 medium,
// else large).
void entityStatePinataFight_meFightStateCallout(avatar::avatarInst_s* actor, int32_t fightState) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  runTime->flags = 0;
  const int32_t size = static_cast<int32_t>(support::supportPinataMsg_Send_GetLogicalSize(actor));
  if (fightState == kFightHitMedium || fightState == kFightHitSmall) {
    const uint32_t flags = runTime->flags;
    runTime->scale = fightState == kFightHitMedium ? kMediumCalloutScale : kSmallCalloutScale;
    runTime->flags = flags | avatar::kRunTimeHasScale;
  }
  if (size <= 0) {
    return;
  }
  avatar::avatarCalloutExec(&actor->_callout, SizeCallout(size), nullptr, runTime, actor, actor);
}
DETIP_NATIVE(sub_8241CF60, entityStatePinataFight_meFightStateCallout);

// entityStatePinataFight_meUpdateState(state, pad): the fight left for stand on the stand button, by the two other
// ending buttons, or for a turn when the stick asks for one: the exit transition set, OutOf, and Done unless a flyer
// starts its fight hover.
void entityStatePinataFight_meUpdateState(entityStatePinataFightInst_s* state, pad::padInfo_s* pad) {
  actor::actorBodyInst_s* actorBody = ActorBodyOf(StateActor(&state->state));
  supportPinataActorStateWorkspace_s workspace;
  support::supportPinataActorStateGetWorkspace(actorBody, pad, &workspace);
  const uint32_t button = workspace.buttons;
  uint32_t transition;
  if (button == state->standTransition.buttonState) {
    transition = kTransitionStand;
  } else if (button == kButtonA) {
    transition = kTransitionButtonA;
  } else if (button == kButtonB) {
    transition = kTransitionButtonB;
  } else if (support::supportPinataActorStateCheckForTurn(&state->state, &workspace) != 0) {
    transition = kTransitionTurn;
  } else {
    return;
  }
  LeaveFight(state, actorBody, transition);
}
DETIP_NATIVE(sub_8241D008, entityStatePinataFight_meUpdateState);

// entityStatePinataFight_meIsAvailableToBlock(state): whether the fighter can block now: not while dodging, standing,
// dizzy or caught by a hunter, and not once it is caught.
uint32_t entityStatePinataFight_meIsAvailableToBlock(const entityStatePinataFightInst_s* state) {
  uint32_t available = 1;
  switch (state->fightState) {
    case kFightDodge:
    case kFightDodgeInto:
    case kFightDodgeOutOf:
    case kFightStand:
    case kFightDizzy:
    case kFightHuntedCaught:
      available = 0;
      break;
    default:
      break;
  }
  if (state->isCaught != 0) {
    return 0;
  }
  return available;
}
DETIP_NATIVE(sub_8241D0F8, entityStatePinataFight_meIsAvailableToBlock);

// entityStatePinataFight_meHandleAnimEvent(state, msg): the fight's anim events: a scare event lets a local pinata try
// to scare its opponent; a projectile event fires one (marked as the anim's last) and, while charging, gives it an
// electricity effect, the projectile knowing whether it got one.
void entityStatePinataFight_meHandleAnimEvent(entityStatePinataFightInst_s* state, obj::objMsg_s* msg) {
  const anim::animEvent_Common_Structure_s* event = reinterpret_cast<actor::actorAnimEventMsg_s*>(msg)->event;
  avatar::avatarInst_s* actor = StateActor(&state->state);
  const uint16_t type = event->eventId;
  if (type == kAnimEventScare) {
    if (IsLocal(actor)) {
      entityStatePinataFightTryToScare(state, event);
    }
    return;
  }
  if (type != kAnimEventProjectile) {
    return;
  }
  const anim::animEvent_Common_Structure_s* events = actor->_anim.mixer->streamUnits[0].events;
  const uint32_t last = anim::animEventIsLastEventTypeOfAnim(events, event);
  avatar::avatarInst_s* projectile = support::supportPinataFightCreateProjectile(actor, last, nullptr);
  if (state->wasCharging == 0 || projectile == nullptr) {
    return;
  }
  const fx::effectElectricity* effect = NewElectricity(state, actor->scene, projectile);
  *entityAvatarPinataProjectileGetHasEffect(projectile) = effect != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_8241D178, entityStatePinataFight_meHandleAnimEvent);

// entityStatePinataFightInst_Serialise(stream, state): a pinata fight state instance (816 bytes on the guest):
// fightState, requiredState, nextState, prevState, standTransition, exitStateTransition, mode, toAttackProb,
// flyingFighter, hoverHeight, targetPosition, electricTexture, chargeEffect, isCaught, notBlocking, attackDelay,
// mustBlock, mustTakeHit, mustLoseNow, mustLoseAfterOneHitLarge, wasCharging.
int32_t entityStatePinataFightInst_Serialise(serialise::serialiseStream_s* stream, entityStatePinataFightInst_s* state) {
  using namespace serialise;
  actor::SetSize<entityStatePinataFightInst_s>(stream);
  RWInt(stream, &state->fightState, "fightState");
  RWInt(stream, &state->requiredState, "requiredState");
  RWInt(stream, &state->nextState, "nextState");
  RWInt(stream, &state->prevState, "prevState");
  actor::SerialiseMember(stream, &state->standTransition, "standTransition", kNodeButtonTransition, 1, support::supportPinataActorStateButtonTransition_Serialise);
  RWIntLeaveSuccess(stream, &state->exitStateTransition, "exitStateTransition");
  RWIntLeaveSuccess(stream, &state->mode, "mode");
  RWFloat(stream, &state->toAttackProb, "toAttackProb");
  RWBool(stream, &state->flyingFighter, "flyingFighter");
  RWFloat(stream, &state->hoverHeight, "hoverHeight");
  actor::SerialiseMember(stream, &state->targetPosition, "targetPosition", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  actor::SerialiseMember(stream, &state->electricTexture, "electricTexture", kNodeAssetIdText, 1, [&] { audio::assetIdText_Serialise(stream, state->electricTexture); });
  RWPointer(stream, &state->chargeEffect, "chargeEffect");
  RWBool(stream, &state->isCaught, "isCaught");
  RWBool(stream, &state->notBlocking, "notBlocking");
  RWFloat(stream, &state->attackDelay, "attackDelay");
  RWBool(stream, &state->mustBlock, "mustBlock");
  RWBool(stream, &state->mustTakeHit, "mustTakeHit");
  RWBool(stream, &state->mustLoseNow, "mustLoseNow");
  RWBool(stream, &state->mustLoseAfterOneHitLarge, "mustLoseAfterOneHitLarge");
  RWBool(stream, &state->wasCharging, "wasCharging");
  return 1;
}
DETIP_NATIVE(sub_8241D358, entityStatePinataFightInst_Serialise);

// The fight state's instance serialiser handed to the serialise module by its class node type (10000 and the class
// id). Native only, unmarked: the guest's table of them is constant data. Runs once before a native load.
void entityStatePinataFightSerialiseInstall() {
  constexpr uint32_t kClassNodeTypeBase = 10000;
  serialise::serialiseTreeNodeTypeSetSerialiseFunction(static_cast<uint16_t>(kClassNodeTypeBase + kDefIdEntityStatePinataFight), serialise::SerialiseFuncOf<entityStatePinataFightInst_s, entityStatePinataFightInst_Serialise>);
}

}  // namespace detip::native::entity
