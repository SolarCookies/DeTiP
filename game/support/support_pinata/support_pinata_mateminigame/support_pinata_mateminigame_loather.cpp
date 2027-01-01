// support_pinata_mateminigame_loather, native: the Loathers of the mate mini game (the bombs of the romance maze): their
// units (a definition, an avatar and the circles they patrol), their states (patrolling, chasing the player, going home,
// laughing, flashing, exploding), their movement along straight and arc segments, their look and their animations.
//
// A Loather is a supportPinataMateMiniGameLoather_s of the maze's list; its definition is the layout object it was read
// from. The game block the functions take is the mate mini game's play block (entitySceneControlPinataMateMiniGamePlay_s),
// whose settings asset holds the Loathers' models, animations and timings (supportPinataMateMiniGameLoatherSettings_s).

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_body_types.h"
#include "game/actor/actor_types.h"
#include "game/anim/anim_types.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata/support_pinata_mateminigame/support_pinata_mateminigame_pending.h"
#include "game/support/support_pinata/support_pinata_mateminigame/support_pinata_mateminigame_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_quat_b2.h"
#include "ml/ml_vec_b3.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

namespace {

using LoatherSettings = supportPinataMateMiniGameLoatherSettings_s;

// The coin like kinds ((flags & 0xF8) & ~0x40), which spin and float at the settings' offset.
bool IsCoin(uint32_t flags) {
  return ((flags & 0xF8u) & ~kMateMiniGameUnitOptional) != 0;
}

// Constants.
constexpr float kFlashStep = std::bit_cast<float>(0x3E99999Au);               // 0x8210AA10: 0.3, taken off the flash timer every tick
constexpr float kPiSquared = std::bit_cast<float>(0x411DE9E7u);               // 0x821618D0
constexpr float kAnimFade = std::bit_cast<float>(0x3E4CCCCDu);                // 0x820C92DC: 0.2
constexpr float kBeamTime = 2.0f;                                             // 0x820E6F80: the zap beams' seconds
constexpr float kAvatarScale = 3.0f;                                          // 0x8212B3DC: the mini game's avatars' scale
constexpr double kNearlyZero = std::bit_cast<double>(0x3F747AE147AE147Bull);  // 0x821617E0: 0.005

// The influence every Loather animation plays with: the float global at 0x82BF7BFC, -10 (the blend mode's default).
constexpr float kAnimInfluence = -10.0f;

// The stream parameters' blend and terminate modes.
constexpr uint32_t kAnimBlendMode = 32;
constexpr uint32_t kAnimTerminateMode = 64;

// Callout ids.
constexpr int32_t kCalloutExplode = 39;
constexpr int32_t kCalloutPop = 21;
constexpr int32_t kCalloutZap = 24;
constexpr int32_t kCalloutHidden = 56;

// The beams' effect list and their locators on the Loather.
constexpr uint32_t kBeamList = 14;
constexpr uint32_t kBeamLocatorA = 19;
constexpr uint32_t kBeamLocatorB = 20;

// mlMtxRotationAxis's axes.
constexpr uint32_t kAxisX = 120;
constexpr uint32_t kAxisY = 121;

// The play block's help pips the Loathers set (its flags words; stage 1 names them by the kinds the maze has).
constexpr uint32_t kPipHasKindSmall = 6;
constexpr uint32_t kPipHasMovingLarge = 7;
constexpr uint32_t kPipHasMoving = 8;
constexpr uint32_t kPipHasColour = 9;
constexpr uint32_t kPipHasEmitter = 10;
constexpr uint32_t kPipHasEmitterLarge = 11;

// The player's pinata body flag that keeps the Loathers laughing (body +1138), and the actor body flag byte and bit
// that let them stop.
constexpr uint32_t kFlagHoldsLoathers = 98;
constexpr uint32_t kBodyFlagByteLetGo = 6;
constexpr uint8_t kBodyFlagBitLetGo = 0x4;

const LoatherSettings* SettingsOf(const MateMiniGamePlay* game) {
  return LoatherSettingsOf(game->settings.get());
}

// The flags word of the Loather's definition.
uint32_t DefFlags(const supportPinataMateMiniGameLoather_s* loather) {
  return loather->unit->flags;
}

// The circle blocks of a Loather.
supportPinataMateMiniGameCircleBlock_s* FirstCircle(const supportPinataMateMiniGameLoather_s* loather) {
  return reinterpret_cast<supportPinataMateMiniGameCircleBlock_s*>(loather->circles.base.get());
}

// The kind of the segment the Loather is on: that of its current circle, else of its first; 0 (straight) without
// circles.
int32_t SegmentKind(const supportPinataMateMiniGameLoather_s* loather) {
  const supportPinataMateMiniGameCircleBlock_s* current = loather->currentCircle;
  if (current != nullptr) {
    return current->circle->kind;
  }
  if (loather->circles.top == loather->circles.base) {
    return 0;
  }
  return FirstCircle(loather)->circle->kind;
}

// The centre of a circle block, or the Loather's home without one.
void CircleCentre(const supportPinataMateMiniGameLoather_s* loather, const supportPinataMateMiniGameCircleBlock_s* block, float& x, float& z) {
  if (block != nullptr) {
    const supportPinataMateMiniGameCircle_s* circle = block->circle;
    x = circle->centreX;
    z = circle->centreZ;
  } else {
    const supportPinataMateMiniGameUnit_s* def = loather->unit;
    x = def->homeX;
    z = def->homeZ;
  }
}

// The scale of the Loather's kind (flags & ~7): the blue Loather and the heart have their own.
float KindScale(const supportPinataMateMiniGameLoather_s* loather, const LoatherSettings* settings) {
  const uint32_t kind = DefFlags(loather) & ~7u;
  if (kind == kMateMiniGameUnitOptional) {
    return settings->scaleSmall;
  }
  if (kind == kMateMiniGameUnitHeart) {
    return settings->scaleLarge;
  }
  return settings->scale;
}

// supportPinataMateMiniGameLoatherSetVisible (inlined in retail): the avatar's hide count follows the shown flag. It goes
// up as a shown Loather hides and down (never below zero) as a hidden one shows.
void LoatherSetVisible(supportPinataMateMiniGameLoather_s* loather, uint32_t visible) {
  const uint32_t old = loather->visible;
  if (old == visible) {
    return;
  }
  int32_t& hide = loather->avatar->_draw.hide;
  const int32_t count = hide;
  if (old != 0) {
    hide = count + 1;
  } else if (count > 0) {
    hide = count - 1;
  }
  loather->visible = visible;
}

// The stream parameters every Loather animation plays with: no event table, a zero duration, the default influence,
// blend mode 32, a 0.2 s fade, a random start in the cycle, terminate mode 64 and a 0.5 s tween. The fields are filled,
// then the random number drawn, as the original does.
void LoatherStreamParams(anim::animMixerStreamParams_s* params) {
  std::memset(params->eventTableAid, 0, sizeof(params->eventTableAid));
  params->duration = 0.0f;
  params->influence = kAnimInfluence;
  params->blendMode = kAnimBlendMode;
  params->fadeTime = kAnimFade;
  params->playMode = 0;
  params->terminateMode = kAnimTerminateMode;
  params->tweenTime = 0.5f;
  params->anim = nullptr;
  params->events = nullptr;
  params->dataPtr = nullptr;
  params->startCycle = ml::RandomUnit();
}

// The random spin a coin starts with: [0, 2 pi).
float RandomSpin() {
  return ml::RandomUnit() * ml::kTwoPi;
}

// The share of the gap a chasing or homing Loather closes this tick: the settings' per frame share as is (the
// original), or with the frame rate fix that share per console frame over the tick's step.
float HomingShare(float share, float step) {
  return frame_rate::Enabled() ? frame_rate::ShareOver(share, step) : share;
}

// The player's actor body (the actor part's body, guest +0x970) as the pinata body it is.
pinataactor::pinataactorBodyInst_s* PlayerBody(avatar::avatarInst_s* player) {
  auto* part = reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(player) + entity::avatar_support::AvatarPartOffset<actor::actorInst_s>());
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(part->body.get());
}

}  // namespace

// supportPinataMateMiniGameLoatherGetMoveCircle(loather): the circle block after the current one (the first without one),
// or null past the last. (The original traps on a list of zero sized blocks.)
supportPinataMateMiniGameCircleBlock_s* supportPinataMateMiniGameLoatherGetMoveCircle(supportPinataMateMiniGameLoather_s* loather) {
  supportPinataMateMiniGameCircleBlock_s* current = loather->currentCircle;
  if (current == nullptr) {
    return FirstCircle(loather);
  }
  const uint32_t last = static_cast<uint32_t>(loather->circles.listSize) - 1;
  uint8_t* const base = loather->circles.base;
  const int32_t blockSize = loather->circles.blockSize;
  const int32_t quotient = blockSize != 0 ? static_cast<int32_t>(reinterpret_cast<uint8_t*>(current) - base) / blockSize : 0;
  const uint32_t index = static_cast<uint32_t>(quotient) + 1;
  if (index > last) {
    return nullptr;
  }
  return reinterpret_cast<supportPinataMateMiniGameCircleBlock_s*>(base + static_cast<uint32_t>(blockSize) * index);
}
DETIP_NATIVE(sub_82583B10, supportPinataMateMiniGameLoatherGetMoveCircle);

// supportPinataMateMiniGameLoatherSetCoinRot(loather, upright): the avatar turned to the coin's spin about y; unless
// upright, laid down first (-pi/2 about x).
void supportPinataMateMiniGameLoatherSetCoinRot(supportPinataMateMiniGameLoather_s* loather, uint32_t upright) {
  ml::mlMtx44 rotation;
  if (upright == 0) {
    ml::mlMtx44 aboutX;
    ml::mlMtx44 aboutY;
    ml::mlMtxRotationAxis(&aboutX, kAxisX, -ml::kHalfPi);
    ml::mlMtxRotationAxis(&aboutY, kAxisY, loather->spin);
    d3dx::D3DXMatrixMultiply(&rotation, &aboutY, &aboutX);
  } else {
    ml::mlMtxRotationAxis(&rotation, kAxisY, loather->spin);
  }
  ml::mlQuat quat;
  ml::mlQuatFromMtx(&quat, &rotation);
  avatar::avatarInst_s* avatar = loather->avatar;
  const ml::mlRot_s oldRotation = avatar->rotation;
  avatar->orientation = quat;
  ml::mlQuatGetRotPYR(&quat, &avatar->rotation);
  avatar->_mtx.isValid = 0;
  avatar::meAvatarPosTestNewRotationForDirtyFlag(avatar, &oldRotation, &avatar->rotation);
}
DETIP_NATIVE(sub_82583B80, supportPinataMateMiniGameLoatherSetCoinRot);

// supportPinataMateMiniGameLoatherSetupAnim(loather, settings, altMode): the Loather's idle animation (of its colour,
// moving or default set, the alternate mode's when set) from a random point of its cycle, then its cycle time.
void supportPinataMateMiniGameLoatherSetupAnim(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, uint32_t altMode) {
  const LoatherSettings* set = LoatherSettingsOf(settings);
  anim::animMixerStreamParams_s params;
  LoatherStreamParams(&params);
  const uint32_t flags = DefFlags(loather);
  const uint8_t* aid;
  if ((flags & kMateMiniGameUnitColour) != 0) {
    aid = altMode != 0 ? set->animAltColour : set->animColour;
  } else if ((flags & kMateMiniGameUnitMoving) != 0) {
    aid = altMode != 0 ? set->animAltMoving : set->animMoving;
  } else {
    aid = altMode != 0 ? set->animAltDefault : set->animDefault;
  }
  avatar::avatarAnimSetAnim(loather->avatar, 0, &params, aid);
  anim::animMixer_s* mixer = loather->avatar->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  const uint32_t now = DefFlags(loather);
  if ((now & kMateMiniGameUnitMoving) != 0) {
    supportPinataMateMiniGameLoatherSetAnimSpeed(loather, settings);
    return;
  }
  avatar::animMixerSetStreamCycleTime(mixer, 0, (now & kMateMiniGameUnitColour) != 0 ? set->cycleColour : set->cycleDefault);
}
DETIP_NATIVE(sub_82583C70, supportPinataMateMiniGameLoatherSetupAnim);

// supportPinataMateMiniGameLoatherLaugh(loather, aid, cycleTime): the animation aid from a random point of its cycle,
// with the cycle time given.
void supportPinataMateMiniGameLoatherLaugh(supportPinataMateMiniGameLoather_s* loather, const uint8_t* aid, float cycleTime) {
  anim::animMixerStreamParams_s params;
  LoatherStreamParams(&params);
  avatar::avatarAnimSetAnim(loather->avatar, 0, &params, aid);
  anim::animMixer_s* mixer = loather->avatar->_anim.mixer;
  if (mixer != nullptr) {
    avatar::animMixerSetStreamCycleTime(mixer, 0, cycleTime);
  }
}
DETIP_NATIVE(sub_82583E10, supportPinataMateMiniGameLoatherLaugh);

// supportPinataMateMiniGameLoatherSetupAppearance(loather, settings): the Loather at its home, a coin given a random
// spin, the avatar placed, and the path started over.
void supportPinataMateMiniGameLoatherSetupAppearance(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings) {
  const supportPinataMateMiniGameUnit_s* def = loather->unit;
  loather->position = {def->homeX, 0.0f, def->homeZ};
  if (IsCoin(def->flags)) {
    loather->spin = RandomSpin();
    supportPinataMateMiniGameLoatherSetCoinRot(loather, 0);
  }
  supportPinataMateMiniGameLoatherUpdateAvatarPosition(loather, settings);
  loather->travelled = 0.0f;
  loather->currentCircle = nullptr;
}
DETIP_NATIVE(sub_82583F30, supportPinataMateMiniGameLoatherSetupAppearance);

// supportPinataMateMiniGameLoatherInitUnit(loather, scene, game, strategyAid, circleGrowth): the Loather's avatar made
// (its model and scale by kind), the Loather set patrolling, its circle list made, and the game told which kinds the
// maze has.
void supportPinataMateMiniGameLoatherInitUnit(supportPinataMateMiniGameLoather_s* loather, app::appScene_s* scene, MateMiniGamePlay* game, const uint8_t* strategyAid, uint32_t circleGrowth) {
  const MateMiniGameSettings* settings = game->settings;
  const uint8_t* model = nullptr;
  float scale = 0.0f;
  supportPinataMateMiniGameLoatherGetModel(loather, settings, &model, &scale);
  supportPinataMateMiniGameLoatherCreateUnitAvatar(loather, settings, &model, &scale, strategyAid, scene, game->mirrored);
  supportPinataMateMiniGameLoatherSetState(loather, kMateMiniGameLoatherStatePatrol, game);
  ds::dsList2_s* circles = &loather->circles;
  gl::glMemClear1(circles, 0, sizeof(ds::dsList2_s));
  ds::dsList2ConstructX(circles, static_cast<int32_t>(sizeof(supportPinataMateMiniGameCircleBlock_s)), static_cast<int32_t>(circleGrowth), 0);
  if ((DefFlags(loather) & kMateMiniGameUnitColour) != 0) {
    game->flags[kPipHasColour] = 1;
  }
  if ((DefFlags(loather) & kMateMiniGameUnitOptional) != 0) {
    game->flags[kPipHasKindSmall] = 1;
  }
  uint32_t flags = DefFlags(loather);
  if ((flags & kMateMiniGameUnitEmitter) != 0) {
    game->flags[(flags & kMateMiniGameUnitHeart) != 0 ? kPipHasEmitterLarge : kPipHasEmitter] = 1;
    game->canEnd = 1;
  }
  flags = DefFlags(loather);
  if ((flags & kMateMiniGameUnitMoving) != 0) {
    game->flags[(flags & kMateMiniGameUnitHeart) != 0 ? kPipHasMovingLarge : kPipHasMoving] = 1;
  }
}
DETIP_NATIVE(sub_82584040, supportPinataMateMiniGameLoatherInitUnit);

// supportPinataMateMiniGameLoatherDelete(loather): the Loather's definition and circles freed when it owns them, its
// avatar taken out of the scene unless already on its way out, and the circle list freed and cleared.
void supportPinataMateMiniGameLoatherDelete(supportPinataMateMiniGameLoather_s* loather) {
  if (loather->unitOwned != 0) {
    gl::glMemFree(loather->unit.get());
  }
  avatar::avatarInst_s* avatar = loather->avatar;
  if (avatar != nullptr && avatar->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
    scene::meRemoveInst(avatar);
  }
  ds::dsList2_s* circles = &loather->circles;
  uint8_t* const top = circles->top;
  for (uint8_t* at = circles->base; at < top; at += sizeof(supportPinataMateMiniGameCircleBlock_s)) {
    auto* block = reinterpret_cast<supportPinataMateMiniGameCircleBlock_s*>(at);
    if (block->owned != 0) {
      gl::glMemFree(block->circle.get());
      block->circle = nullptr;
    }
  }
  if (circles->base != nullptr && !ds::IsUnownedBase(circles->base) && ds::meKeepSpareList(circles) == 0) {
    gl::glMemFree(circles->base.get());
  }
  circles->base = nullptr;
  circles->top = nullptr;
  circles->max = nullptr;
  circles->listSize = 0;
  circles->blockSize = 0;
  circles->allocSize = 0;
}
DETIP_NATIVE(sub_82584160, supportPinataMateMiniGameLoatherDelete);

// supportPinataMateMiniGameLoatherTickMovement(loather, settings, step, altMode): the Loather moves on along its path by
// its speed times the step, a coin spinning by the settings' rate times the step. Past the end of its segment (a half
// circle is pi times its chord long, squared here as pi^2 chord^2) it goes on to the next circle (back to the first after
// a half circle), carrying the distance left over, and takes that circle's speed. Then its position is worked out on the
// segment and, for a moving kind, given to its avatar.
void supportPinataMateMiniGameLoatherTickMovement(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, float step, uint32_t altMode) {
  const float speed = loather->speedOverridden != 0 ? loather->speedOverride : loather->unit->speed;
  loather->travelled += speed * step;
  if (IsCoin(DefFlags(loather))) {
    loather->spin += LoatherSettingsOf(settings)->spinRate * step;
    supportPinataMateMiniGameLoatherSetCoinRot(loather, altMode);
  }
  supportPinataMateMiniGameCircleBlock_s* next = supportPinataMateMiniGameLoatherGetMoveCircle(loather);
  float fromX;
  float fromZ;
  float toX;
  float toZ;
  CircleCentre(loather, loather->currentCircle, fromX, fromZ);
  CircleCentre(loather, next, toX, toZ);
  const float dx = fromX - toX;
  const float dz = fromZ - toZ;
  float lengthSq = dx * dx + dz * dz;
  if (SegmentKind(loather) != 0) {
    lengthSq *= kPiSquared;
  }
  const float travelled = loather->travelled;
  if (travelled * travelled > lengthSq) {
    loather->currentCircle = SegmentKind(loather) != 0 ? nullptr : next;
    loather->travelled = travelled - std::sqrt(lengthSq);
    bool newSpeed = true;
    if (next != nullptr) {
      const supportPinataMateMiniGameCircle_s* circle = next->circle;
      if (circle->setsSpeed == 0) {
        newSpeed = false;
      } else {
        loather->speedOverride = circle->speed;
        loather->speedOverridden = 1;
      }
    } else {
      const uint32_t overridden = loather->speedOverridden;
      loather->speedOverride = 0.0f;
      if (overridden == 0) {
        newSpeed = false;
      } else {
        loather->speedOverridden = 0;
      }
    }
    if (newSpeed) {
      supportPinataMateMiniGameLoatherResetAnimSpeed(loather, settings);
    }
  }
  supportPinataMateMiniGameLoatherSetCorrectPosition(loather);
  if ((DefFlags(loather) & kMateMiniGameUnitMoving) != 0) {
    supportPinataMateMiniGameLoatherUpdateAvatarPosition(loather, settings);
  }
}
DETIP_NATIVE(sub_82584248, supportPinataMateMiniGameLoatherTickMovement);

// supportPinataMateMiniGameLoatherTick(loather, visible, player, game, step): a tick of the Loather's state.
//   Patrol: moves on its path; a lit heart starts flashing.
//   Flash: moves on, its colour pulsing with a timer that loses 0.3 a tick and restarts at 2.
//   Chase: closes the settings' share of the gap to the player every tick; past the leash it goes home.
//   Return: closes the same share of the gap to its home every tick; there (within 2) it laughs.
//   Zap, Laugh: wait out their timer (seconds, by the avatar's step), then go home or patrol; Laugh waits until the
//   player's body lets it go.
//   LaughWait: patrols once the game's spin is done.
//   Explode, Pop: nothing at all; the Loather was hidden as it went and stays hidden.
// Then a hidden object kind runs callout 56 when hidden and releases its emitter when shown, and the shown flag is set.
void supportPinataMateMiniGameLoatherTick(supportPinataMateMiniGameLoather_s* loather, uint32_t visible, avatar::avatarInst_s* player, MateMiniGamePlay* game, float step) {
  const MateMiniGameSettings* settings = game->settings;
  if (loather->avatar != nullptr) {
    avatar::avatarExtentUpdateAnimatedCylinderFromVolumeMask(loather->avatar, 0xFFFFFFFFu);
  }
  ml::mlVec target;
  switch (loather->state) {
    case kMateMiniGameLoatherStateExplode:
    case kMateMiniGameLoatherStatePop:
      // Gone: the Loather stays hidden, so the shown flag below must not bring its avatar back.
      return;
    case kMateMiniGameLoatherStateFlash: {
      supportPinataMateMiniGameLoatherTickMovement(loather, settings, step, game->followCamera);
      const float timer = loather->timer;
      // Frame rate fix: the original takes 0.3 off each frame, which pulses faster above 30 fps.
      const float flashStep = frame_rate::Enabled() ? kFlashStep * frame_rate::ConsoleFrames(step) : kFlashStep;
      loather->timer = timer > 0.0f ? timer - flashStep : 2.0f;
      model::modelInst_s* model = loather->avatar->_model.draw;
      if (model != nullptr) {
        gl::glModelSetColourDisplacementInBaseTargetFormat(model, 0, 1, std::fabs(1.0f - loather->timer));
      }
      break;
    }
    case kMateMiniGameLoatherStateLaugh: {
      pinataactor::pinataactorBodyInst_s* body = PlayerBody(player);
      if (body->flags[kFlagHoldsLoathers] != 0 || (body->actorBody._flag.bitArray.base[kBodyFlagByteLetGo] & kBodyFlagBitLetGo) == 0) {
        break;
      }
      [[fallthrough]];
    }
    case kMateMiniGameLoatherStateZap: {
      // Retail quirk: the timer is tested as a word, so only +0.0 counts as run out here.
      if (std::bit_cast<uint32_t>(loather->timer) == 0) {
        break;
      }
      const float left = loather->timer - loather->avatar->_timer.secs;
      const float timer = std::max(left, 0.0f);
      loather->timer = timer;
      if (timer == 0.0f) {
        const int32_t state = loather->state == kMateMiniGameLoatherStateLaugh ? kMateMiniGameLoatherStatePatrol : kMateMiniGameLoatherStateReturn;
        supportPinataMateMiniGameLoatherSetState(loather, state, game);
      }
      break;
    }
    case kMateMiniGameLoatherStateLaughWait:
      if (game->spinDone != 0) {
        supportPinataMateMiniGameLoatherSetState(loather, kMateMiniGameLoatherStatePatrol, game);
      }
      break;
    case kMateMiniGameLoatherStateChase: {
      const float rate = SettingsOf(game)->homingRate;
      avatar::avatarPosGet(game->player, &target);
      const float distanceSq = DistanceSqXZ(target, loather->position);
      const float leash = game->maze->level->chaseReach;
      if (distanceSq > leash * leash) {
        supportPinataMateMiniGameLoatherSetState(loather, kMateMiniGameLoatherStateReturn, game);
        break;
      }
      // Frame rate fix: the original closes the settings' share of the gap each frame, so above 30 fps a Loather keeps
      // up with the player and stays inside its leash far longer.
      ml::mlVecMeApproach(&loather->position, &target, HomingShare(rate, step), 0.0f);
      if (game->followCamera == 0) {
        avatar::avatarPosSet(loather->avatar, &loather->position);
        avatar::avatarMtxBuild(loather->avatar);
      }
      break;
    }
    case kMateMiniGameLoatherStateReturn: {
      const supportPinataMateMiniGameUnit_s* def = loather->unit;
      target = {def->homeX, 0.0f, def->homeZ};
      // Frame rate fix: the same per frame share as the chase.
      ml::mlVecMeApproach(&loather->position, &target, HomingShare(SettingsOf(game)->homingRate, step), 0.0f);
      if (ml::mlVecIsNearlyEqual(&loather->position, &target, 2.0f)) {
        supportPinataMateMiniGameLoatherSetState(loather, kMateMiniGameLoatherStateLaugh, game);
        loather->position = target;
      }
      if (game->followCamera == 0) {
        avatar::avatarPosSet(loather->avatar, &loather->position);
        avatar::avatarMtxBuild(loather->avatar);
      }
      break;
    }
    case kMateMiniGameLoatherStatePatrol:
      supportPinataMateMiniGameLoatherTickMovement(loather, settings, step, game->followCamera);
      if ((DefFlags(loather) & kMateMiniGameUnitHeart) != 0 && game->topLevel != 0) {
        supportPinataMateMiniGameLoatherSetState(loather, kMateMiniGameLoatherStateFlash, game);
      }
      break;
    default:
      break;
  }

  if ((DefFlags(loather) & kMateMiniGameUnitEmitter) == 0) {
    LoatherSetVisible(loather, 1);
    return;
  }
  if (visible == 0) {
    if (loather->emitting == 0) {
      avatar::avatarInst_s* avatar = loather->avatar;
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutHidden, &supportPinataMateMiniGameCreateObject, nullptr, avatar, reinterpret_cast<avatar::avatarInst_s*>(loather));
      loather->emitting = 1;
    }
  } else {
    const uint32_t ref = loather->emitterRef;
    avatar::avatarInst_s* avatar = loather->avatar;
    loather->emitting = 0;
    avatar::avatarEmitterReleaseFromRef(avatar, ref);
  }
  LoatherSetVisible(loather, visible);
}
DETIP_NATIVE(sub_82584480, supportPinataMateMiniGameLoatherTick);

// supportPinataMateMiniGameLoatherFindNearest(loathers, position, distanceSq, mask, anyKind): the active Loather of the
// list nearest to position in x and z whose flags share a bit with mask (or, with anyKind, have no flags at all), its
// squared distance in *distanceSq; null for none.
supportPinataMateMiniGameLoather_s* supportPinataMateMiniGameLoatherFindNearest(ds::dsList2_s* loathers, const ml::mlVec* position, float* distanceSq, uint32_t mask, uint32_t anyKind) {
  uint8_t* const top = loathers->top;
  const float x = position->x;
  const float z = position->z;
  supportPinataMateMiniGameLoather_s* nearest = nullptr;
  *distanceSq = 0.0f;
  for (uint8_t* at = loathers->base; at < top; at += sizeof(supportPinataMateMiniGameLoather_s)) {
    auto* loather = reinterpret_cast<supportPinataMateMiniGameLoather_s*>(at);
    const uint32_t flags = DefFlags(loather);
    const bool kindMatches = (anyKind != 0 && flags == 0) || (flags & mask) != 0;
    if (!kindMatches || (flags & kMateMiniGameUnitInactive) != 0) {
      continue;
    }
    const float dx = x - loather->position.x;
    const float dz = z - loather->position.z;
    const float d = dx * dx + dz * dz;
    if (nearest == nullptr || d < *distanceSq) {
      *distanceSq = d;
      nearest = loather;
    }
  }
  return nearest;
}
DETIP_NATIVE(sub_825848C0, supportPinataMateMiniGameLoatherFindNearest);

// supportPinataMateMiniGameLoatherSetState(loather, state, game): the Loather enters a state.
//   Explode: a star flare at it, callout 39, hidden, inactive, its emitter released.
//   Pop: callout 21, hidden, inactive, its emitter released.
//   Zap: two beams from the player's joint to it, callout 24 on both, a 1 s timer, inactive.
//   Laugh: the settings' laugh time, the laugh animation, inactive.
//   LaughWait: the waiting laugh animation.
//   Chase: the moving animation's speed. Return: its animation speed reset.
//   Patrol: an animated kind's idle animation, a coin a new random spin.
//   Flash: a 2 s timer and the flash animation.
// Leaving Laugh makes the Loather active again.
void supportPinataMateMiniGameLoatherSetState(supportPinataMateMiniGameLoather_s* loather, int32_t state, MateMiniGamePlay* game) {
  supportPinataMateMiniGameUnit_s* def = loather->unit;
  const uint32_t kind = def->flags & ~7u;
  const MateMiniGameSettings* settings = game->settings;
  const LoatherSettings* set = LoatherSettingsOf(settings);
  if (loather->state == kMateMiniGameLoatherStateLaugh) {
    def->flags &= ~kMateMiniGameUnitInactive;
  }
  loather->state = state;
  const bool animated = (kind & kMateMiniGameUnitOptional) != 0 || kind == 0;
  switch (state) {
    case kMateMiniGameLoatherStateExplode:
    case kMateMiniGameLoatherStatePop: {
      if (state == kMateMiniGameLoatherStateExplode) {
        auto* flare = static_cast<fx::effectStarFlare*>(Allocate(sizeof(fx::effectStarFlare)));
        if (flare != nullptr) {
          const LoatherSettings* flareSettings = SettingsOf(game);
          fx::effectStarFlare__effectStarFlare(flare, loather->avatar->scene, loather->position, flareSettings->flareAid, flareSettings->flareSize, flareSettings->flareTime);
        }
      }
      avatar::avatarInst_s* avatar = loather->avatar;
      avatar::avatarCalloutExec(&avatar->_callout, state == kMateMiniGameLoatherStateExplode ? kCalloutExplode : kCalloutPop, nullptr, nullptr, avatar, avatar);
      if (loather->visible != 0) {
        LoatherSetVisible(loather, 0);
      }
      loather->unit->flags = DefFlags(loather) | kMateMiniGameUnitInactive;
      loather->emitting = 0;
      avatar::avatarEmitterReleaseFromRef(loather->avatar, loather->emitterRef);
      break;
    }
    case kMateMiniGameLoatherStateZap: {
      ml::mlVec joint;
      avatar::avatarAnimJointGetPositionFromRef(game->player, 0, &joint, 0);
      beamEffectCreate(game, loather, &joint, kBeamLocatorA);
      beamEffectCreate(game, loather, &joint, kBeamLocatorB);
      avatar::avatarInst_s* avatar = loather->avatar;
      avatar::avatarCalloutExec(&avatar->_callout, kCalloutZap, nullptr, nullptr, avatar, avatar);
      avatar::avatarInst_s* player = game->player;
      avatar::avatarCalloutExec(&player->_callout, kCalloutZap, nullptr, nullptr, player, player);
      loather->timer = 1.0f;
      loather->unit->flags = DefFlags(loather) | kMateMiniGameUnitInactive;
      break;
    }
    case kMateMiniGameLoatherStateLaugh: {
      loather->timer = SettingsOf(game)->laughTime;
      const uint8_t* aid = game->followCamera != 0 ? set->animAltColour : set->animColour;
      supportPinataMateMiniGameLoatherLaugh(loather, aid, set->cycleColour);
      loather->unit->flags = DefFlags(loather) | kMateMiniGameUnitInactive;
      break;
    }
    case kMateMiniGameLoatherStateLaughWait: {
      const uint8_t* aid = game->followCamera != 0 ? set->animAltLaugh : set->animLaugh;
      supportPinataMateMiniGameLoatherLaugh(loather, aid, set->cycleLaughWait);
      break;
    }
    case kMateMiniGameLoatherStateChase:
      supportPinataMateMiniGameLoatherSetAnimSpeed(loather, game->settings);
      break;
    case kMateMiniGameLoatherStateReturn:
      supportPinataMateMiniGameLoatherResetAnimSpeed(loather, game->settings);
      break;
    case kMateMiniGameLoatherStatePatrol:
      if (animated) {
        supportPinataMateMiniGameLoatherSetupAnim(loather, settings, game->followCamera);
      } else {
        loather->spin = RandomSpin();
        supportPinataMateMiniGameLoatherSetCoinRot(loather, 0);
      }
      break;
    case kMateMiniGameLoatherStateFlash:
      loather->timer = 2.0f;
      supportPinataMateMiniGameLoatherLaugh(loather, set->animFlash, 0.0f);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_82584978, supportPinataMateMiniGameLoatherSetState);

namespace {

// The Loather's avatar matrix: matrix (its rotation rows) scaled by its kind's scale, at its position (row 3), copied to
// the avatar's basis and the avatar's matrices built.
void LoatherSetMatrix(supportPinataMateMiniGameLoather_s* loather, const LoatherSettings* settings, ml::mlMtx44* matrix) {
  ml::mlMtx44 scaling;
  d3dx::D3DXMatrixScaling(&scaling, KindScale(loather, settings), KindScale(loather, settings), KindScale(loather, settings));
  d3dx::D3DXMatrixMultiply(matrix, &scaling, matrix);
  ml::mlMtx44* basis = &loather->avatar->_mtx.basis;
  *basis = *matrix;
  avatar::avatarMtxBuild(loather->avatar);
}

}  // namespace

// supportPinataMateMiniGameLoatherFaceTarget(loather, game, target, facing): unless the Loather already faces target
// along facing (a positive dot product), it is turned toward the player: its avatar matrix built from the direction to
// the player (z), the horizontal right angle to it (x) and their cross product (y), scaled by its kind, at its position,
// which the avatar's position takes too.
void supportPinataMateMiniGameLoatherFaceTarget(supportPinataMateMiniGameLoather_s* loather, MateMiniGamePlay* game, const ml::mlVec* target, const ml::mlVec* facing) {
  ml::mlVec player;
  avatar::avatarPosGet(game->player, &player);
  ml::mlVec toPlayer = player - loather->position;
  ml::mlVecMeNormalize(&toPlayer);
  ml::mlVec toTarget = *target - loather->position;
  ml::mlVecMeNormalize(&toTarget);
  if (Dot(*facing, toTarget) > 0.0f) {
    return;
  }
  ml::mlVec right{toPlayer.z, 0.0f, -toPlayer.x};
  ml::mlVecMeNormalize(&right);
  ml::mlVec up = Cross(toPlayer, right);
  ml::mlVecMeNormalize(&up);
  const ml::mlVec& pos = loather->position;
  ml::mlMtx44 matrix = {{
      {right.x, right.y, right.z, 0.0f},
      {up.x, up.y, up.z, 0.0f},
      {toPlayer.x, toPlayer.y, toPlayer.z, 0.0f},
      {pos.x, pos.y, pos.z, 1.0f},
  }};
  LoatherSetMatrix(loather, SettingsOf(game), &matrix);
  avatar::avatarInst_s* avatar = loather->avatar;
  avatar->position = Row(matrix, 3);
}
DETIP_NATIVE(sub_82584D20, supportPinataMateMiniGameLoatherFaceTarget);

// supportPinataMateMiniGameLoatherResetMatrix(loather, settings): the Loather's avatar matrix unrotated, scaled by its
// kind, at its position.
void supportPinataMateMiniGameLoatherResetMatrix(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings) {
  ml::mlMtx44 matrix;
  ml::mlMtxIdentity(&matrix);
  matrix.m[3][0] = loather->position.x;
  matrix.m[3][1] = loather->position.y;
  matrix.m[3][2] = loather->position.z;
  LoatherSetMatrix(loather, LoatherSettingsOf(settings), &matrix);
}
DETIP_NATIVE(sub_82584F78, supportPinataMateMiniGameLoatherResetMatrix);

// supportPinataMateMiniGameLoatherGetModel (IDA: supportPinataMateMiniGameLoatherGetMoveTarget, a guessed name)
// (loather, settings, aidOut, scaleOut): the model and scale of the Loather's kind, and its colour target (1 for the
// blue Loather, 2 for the colour flag, else none).
void supportPinataMateMiniGameLoatherGetModel(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, const uint8_t** aidOut, float* scaleOut) {
  const LoatherSettings* set = LoatherSettingsOf(settings);
  const uint32_t flags = DefFlags(loather);
  const uint32_t kind = flags & ~7u;
  if (kind == kMateMiniGameUnitOptional) {
    *scaleOut = set->scaleSmall;
    *aidOut = set->model;
    loather->colourTarget = 1;
  } else if (kind == kMateMiniGameUnitHeart) {
    *scaleOut = set->scaleLarge;
    *aidOut = set->modelLarge;
    loather->colourTarget = -1;
  } else {
    *scaleOut = set->scale;
    *aidOut = set->model;
    loather->colourTarget = (flags & kMateMiniGameUnitColour) != 0 ? 2 : -1;
  }
}
DETIP_NATIVE(sub_82585048, supportPinataMateMiniGameLoatherGetModel);

// supportPinataMateMiniGameLoatherCreateUnitAvatar(loather, settings, aid, scale, strategyAid, scene, mirror): the
// Loather's avatar made at its home (a coin kind at the settings' offset from it, x mirrored in a mirrored maze), scaled,
// given the Loather's colour target, and its deflect mask cleared.
void supportPinataMateMiniGameLoatherCreateUnitAvatar(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings, const uint8_t* const* aid, const float* scale, const uint8_t* strategyAid, app::appScene_s* scene, uint32_t mirror) {
  const LoatherSettings* set = LoatherSettingsOf(settings);
  const supportPinataMateMiniGameUnit_s* def = loather->unit;
  const uint32_t kind = def->flags & ~7u;
  ml::mlVec position;
  float x;
  if ((kind & kMateMiniGameUnitOptional) != 0 || kind == 0) {
    x = def->homeX;
    position.y = 0.0f;
    position.z = def->homeZ;
  } else {
    x = def->homeX + set->offset.x;
    position.y = set->offset.y;
    position.z = def->homeZ + set->offset.z;
  }
  position.x = x;
  if (mirror != 0 && (x > 0.0f || x < 0.0f)) {
    position.x = -x;
  }
  avatar::avatarInst_s* avatar = supportPinataMateMiniGameCreateAvatar(scene, *aid, strategyAid, &position);
  const float size = *scale;
  loather->avatar = avatar;
  if (!(avatar->scale.x == size && avatar->scale.y == size && avatar->scale.z == size)) {
    const uint32_t dirty = avatar->objectInstance._netsync.actualDirtyFlags;
    avatar->scale.x = size;
    avatar->scale.y = size;
    avatar->_mtx.isValid = 0;
    avatar->scale.z = size;
    avatar->objectInstance._netsync.actualDirtyFlags = dirty | avatar::kDirtyScale;
  }
  const int32_t colour = loather->colourTarget;
  if (colour != -1) {
    model::modelInst_s* model = loather->avatar->_model.draw;
    if (model != nullptr) {
      gl::glModelSetColourDisplacementInBaseTargetFormat(model, 0, static_cast<uint32_t>(colour) & 0xFFu, 1.0f);
    }
  }
  loather->avatar->_deflect.surfaceMask = 0;
}
DETIP_NATIVE(sub_825850D0, supportPinataMateMiniGameLoatherCreateUnitAvatar);

// supportPinataMateMiniGameCreateAvatar(scene, aid, strategyAid, position): an avatar of the model aid made in the scene
// at position, at a scale of 3, with the callout asset strategyAid when one is given (stage 1 calls it the strategy;
// it lands in the parameters' callout aid).
avatar::avatarInst_s* supportPinataMateMiniGameCreateAvatar(app::appScene_s* scene, const uint8_t* aid, const uint8_t* strategyAid, const ml::mlVec* position) {
  avatar::avatarParams_s params;
  avatar::avatarParamsInit(&params);
  params.objParams.scene = scene;
  params.position = *position;
  if (params.modelAid != aid) {
    std::memcpy(params.modelAid, aid, sizeof(params.modelAid));
  }
  if (strategyAid != nullptr && params.calloutAid != strategyAid) {
    std::memcpy(params.calloutAid, strategyAid, sizeof(params.calloutAid));
  }
  params.scale = kAvatarScale;
  return reinterpret_cast<avatar::avatarInst_s*>(obj::objFactoryNewInstX(&params.objParams));
}
DETIP_NATIVE(sub_82585220, supportPinataMateMiniGameCreateAvatar);

// supportPinataMateMiniGameLoatherResetAnimSpeed(loather, settings): a moving kind's animation speed set from its speed;
// another kind's cycle time set back to its colour's or the default.
void supportPinataMateMiniGameLoatherResetAnimSpeed(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings) {
  anim::animMixer_s* mixer = loather->avatar->_anim.mixer;
  if (mixer == nullptr) {
    return;
  }
  const uint32_t flags = DefFlags(loather);
  if ((flags & kMateMiniGameUnitMoving) != 0) {
    supportPinataMateMiniGameLoatherSetAnimSpeed(loather, settings);
    return;
  }
  const LoatherSettings* set = LoatherSettingsOf(settings);
  avatar::animMixerSetStreamCycleTime(mixer, 0, (flags & kMateMiniGameUnitColour) != 0 ? set->cycleColour : set->cycleDefault);
}
DETIP_NATIVE(sub_82585330, supportPinataMateMiniGameLoatherResetAnimSpeed);

// supportPinataMateMiniGameLoatherSetAnimSpeed(loather, settings): the moving animation's cycle time, the settings'
// distance over the Loather's speed, clamped; nothing while the speed is not positive. The mixer is not tested.
void supportPinataMateMiniGameLoatherSetAnimSpeed(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings) {
  anim::animMixer_s* mixer = loather->avatar->_anim.mixer;
  const LoatherSettings* set = LoatherSettingsOf(settings);
  const float speed = loather->speedOverridden != 0 ? loather->speedOverride : loather->unit->speed;
  if (!(speed > 0.0f)) {
    return;
  }
  float cycle = set->cycleDistance / speed;
  const float shortest = set->cycleShortest;
  if (cycle < shortest) {
    cycle = shortest;
  } else {
    const float longest = set->cycleLongest;
    cycle = std::min(cycle, longest);
  }
  avatar::animMixerSetStreamCycleTime(mixer, 0, cycle);
}
DETIP_NATIVE(sub_82585388, supportPinataMateMiniGameLoatherSetAnimSpeed);

// supportPinataMateMiniGameLoatherSetCorrectPosition(loather): the Loather's position on its segment from the distance
// travelled: on a half circle the chord's midpoint plus half the chord at the chord's yaw turned by twice the distance
// over the chord (forward for kind 2, back otherwise); on a straight line that share of the way to the next circle; at
// the segment's start when it is shorter than 0.005.
void supportPinataMateMiniGameLoatherSetCorrectPosition(supportPinataMateMiniGameLoather_s* loather) {
  const supportPinataMateMiniGameCircleBlock_s* next = supportPinataMateMiniGameLoatherGetMoveCircle(loather);
  ml::mlVec from{};
  ml::mlVec to{};
  CircleCentre(loather, loather->currentCircle, from.x, from.z);
  CircleCentre(loather, next, to.x, to.z);
  const ml::mlVec back = from - to;
  const float length = Length(back);
  if (SegmentKind(loather) != 0) {
    const float turn = (loather->travelled / length) * 2.0f;
    float yaw = 0.0f;
    const bool found = ml::mlVecGetYaw(&back, &yaw);
    const float start = found ? yaw : 0.0f;
    const float angle = SegmentKind(loather) == kMateMiniGameCircleArcForward ? start + turn : start - turn;
    loather->position = (from + to) * 0.5f;
    ml::mlVecMeAddYawDist(&loather->position, angle, length * 0.5f);
    return;
  }
  loather->position = static_cast<double>(length) > kNearlyZero ? Lerp(from, to, loather->travelled / length) : from;
}
DETIP_NATIVE(sub_825853F0, supportPinataMateMiniGameLoatherSetCorrectPosition);

// supportPinataMateMiniGameLoatherUpdateAvatarPosition(loather, settings): the avatar at the Loather's position (a coin
// kind at the settings' offset from it).
void supportPinataMateMiniGameLoatherUpdateAvatarPosition(supportPinataMateMiniGameLoather_s* loather, const MateMiniGameSettings* settings) {
  avatar::avatarInst_s* avatar = loather->avatar;
  const ml::mlVec* position = &loather->position;
  ml::mlVec offsetPosition;
  if (IsCoin(DefFlags(loather))) {
    const LoatherSettings* set = LoatherSettingsOf(settings);
    offsetPosition = loather->position + set->offset;
    position = &offsetPosition;
  }
  avatar::avatarPosSet(avatar, position);
  avatar::avatarMtxBuild(loather->avatar);
}
DETIP_NATIVE(sub_82585630, supportPinataMateMiniGameLoatherUpdateAvatarPosition);

// beamEffectCreate(game, loather, position, locator): a beam from the Loather's locator to position, whose y becomes the
// locator's. Nothing when the Loather's avatar has no such locator.
void beamEffectCreate(MateMiniGamePlay* game, supportPinataMateMiniGameLoather_s* loather, ml::mlVec* position, uint32_t locator) {
  Ptr<const db::dbLocatorUnit_s> iterator = nullptr;
  ml::mlVec locatorPosition;
  ml::mlRot_s locatorRotation;
  if (fx::fxNextGenAvatarGetLocator(loather->avatar, &locatorPosition, &locatorRotation, locator, &iterator) == 0) {
    return;
  }
  position->y = locatorPosition.y;
  auto* beam = static_cast<fx::effectPinataSting*>(Allocate(sizeof(fx::effectPinataSting)));
  if (beam == nullptr) {
    return;
  }
  avatar::avatarInst_s* player = game->player;
  const LoatherSettings* set = SettingsOf(game);
  fx::effectBase__effectBase(&beam->base, player->scene, kBeamList);
  beam->base.vtable = fx::effectPinataStingGetFuncs();
  fx::effectPinataSting__initBolt(beam, &locatorPosition, position, set->beamAid, 0, kBeamTime);
}
DETIP_NATIVE(sub_825856B8, beamEffectCreate);

}  // namespace detip::native::support
