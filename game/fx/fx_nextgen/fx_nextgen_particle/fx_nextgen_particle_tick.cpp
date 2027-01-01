// fx_nextgen_particle_tick, native: a particle's tick (its life, frame animation, dynamics, fades, size, wibble and
// rock, then its program), its hit response (the OnHit records), setting its wibble and rock, finding its program's
// resume point, and where an effect sits on a hit.

#include <algorithm>
#include <bit>

#include "game/avatar/avatar_types.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/ml/ml_vec/ml_vec_wibble.h"
#include "ml/ml_constants.h"
#include "ml/ml_interp.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rot.h"
#include "ml/ml_vec_b3.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kLift = std::bit_cast<float>(0x3D4CCCCDu);              // 0.05, 0x820CC434: off the hit surface
constexpr float kWibbleTolerance = std::bit_cast<float>(0x3D4CCCCDu);   // 0.05, 0x820CC434
constexpr float kWibbleRateTolerance = 10.0f;                           // 0x8210A9F4
constexpr float kRockTolerance = std::bit_cast<float>(0x3DCCCCCDu);     // 0.1, 0x8215C720
constexpr float kRockRateTolerance = 5.0f;                              // 0x820E6E90
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};                          // mlVecConstOrigin, 0x820EB760
constexpr ml::mlRot_s kZeroRot{0.0f, 0.0f, 0.0f};                       // zeroRot, 0x8211A2EC

constexpr int32_t kWibbleModPiTicks = 10;
constexpr uint32_t kRockBackAndForth = 5;
constexpr int32_t kNoSlot = -1;
constexpr int32_t kAllJoints = -1;
constexpr uint32_t kRumbleLocal = 1;
constexpr uint32_t kCueBytes = 256;  // room for the footstep cue's name

// The footstep tag and suffix the OnHit footstep asks for.
constexpr char kDefaultTag[] = "default";  // 0x82115BCC
constexpr char kEmptySuffix[] = "";        // 0x820A0E08

// The rock's three axes.
ml::mlFloatPingPong_s* RockAxis(fxNextGenParticle_s* particle, uint32_t axis) {
  switch (axis) {
    case 0:
      return &particle->rock.x;
    case 1:
      return &particle->rock.y;
    default:
      return &particle->rock.z;
  }
}

// A rotation's angle about an axis (0 pitch, 1 yaw, 2 roll).
float RotAxis(const ml::mlRot_s* rot, uint32_t axis) {
  switch (axis) {
    case 0:
      return rot->p;
    case 1:
      return rot->y;
    default:
      return rot->r;
  }
}

// The yaw at yawOut replaced by the particle's velocity's; when the velocity has no yaw and `orRandom` asks, a random
// one instead.
void FaceVelocity(const fxNextGenParticle_s* particle, float* yawOut, bool orRandom) {
  const ml::mlVec copy = particle->dynamics.velocity;
  if (!ml::mlVecGetYaw(&copy, yawOut) && orRandom) {
    *yawOut = RandomUnit() * ml::kTwoPi;
  }
}

// The fx op code runtime set to a position and rotation (its flags read back and given both).
void SetExecParams(const ml::mlVec& pos, const ml::mlRot_s& pyr) {
  avatar::dbOpCodeRunTime_s* runTime = avatar::avatarGetFxRunTime();
  uint32_t* flags = &runTime->flags;
  *flags = *flags | avatar::kRunTimeHasWp | avatar::kRunTimeHasPYR;
  runTime->wp = pos;
  runTime->pyr = pyr;
}

// The fx op code runtime's flags cleared.
void ClearExecParams() {
  avatar::avatarGetFxRunTime()->flags = 0;
}

// An effect played with the op code runtime on the emitter's workspace; the emitter it made deletes itself when done.
void PlayEffect(fxNextGenEmitter_s* emitter, const uint8_t* aid) {
  const int32_t slot = fxNextGenSceneExecAsset(emitter->workspace, aid, avatar::avatarGetFxRunTime());
  if (slot != kNoSlot) {
    fxNextGenEmitter_s* made = EmitterInSlot(emitter->workspace, slot);
    made->flags |= kEmitterDeleteWhenDone;
  }
}

// A 7036 InsertEmitter record at a hit. Without a preloaded child the record's effect is played instead. The child is
// made once from the preloaded stream (retail quirk: given the first preloaded texture for both textures), forced
// through an instant tick and held; later hits move it there and tick it instantly again. When it cannot be made the
// emitter stops trying.
void InsertEmitter(app::appScene_s* scene, fxNextGenParticle_s* particle, fxNextGenEmitter_s* emitter, const opCode_Particle_OnHit_InsertEmitter_Structure_s& record) {
  ml::mlVec pos;
  ml::mlRot_s pyr;
  meGetHitSurfaceWpPyr(&particle->dynamics.pos, &pos, &pyr);
  if (emitter->childEmitter == nullptr) {
    ClearExecParams();
    if (record.passOnVelocityYaw != 0) {
      FaceVelocity(particle, &pyr.y, false);
    }
    SetExecParams(pos, pyr);
    PlayEffect(emitter, record.asset);
    return;
  }
  const int32_t held = emitter->childSlot;
  if (held != kNoSlot) {
    fxNextGenEmitter_s* child = EmitterInSlot(emitter->workspace, held);
    child->basePos = pos;
    child->rot = pyr;
    fxNextGenEmitterForceTickInstant(scene, child);
    return;
  }
  if (emitter->childFailed != 0) {
    return;
  }
  ClearExecParams();
  if (record.passOnVelocityYaw != 0) {
    FaceVelocity(particle, &pyr.y, false);
  }
  SetExecParams(pos, pyr);
  const fxNextGenOpCode_s* stream = emitter->childEmitter;
  db::dbTexture_s* texture = emitter->childTexture;
  fxNextGenEmitterOpcodeReExecEmitter(emitter->workspace, nullptr, &stream, emitter->childProgram, texture, texture, avatar::avatarGetFxRunTime());
  fxNextGenSceneWorkspace_s* workspace = emitter->workspace;
  const int32_t made = workspace->lastHandle;
  workspace->lastHandle = kNoSlot;
  emitter->childSlot = made;
  if (made == kNoSlot) {
    emitter->childFailed = 1;
    return;
  }
  fxNextGenEmitter_s* child = EmitterInSlot(emitter->workspace, made);
  fxNextGenEmitterForceTickInstant(scene, child);
  const int32_t slot = emitter->childSlot;
  ++emitter->held;
  EmitterInSlot(emitter->workspace, slot)->parent = emitter;
}

}  // namespace

// meProcessHit(scene, particle, result): the particle's hit counted, and what meOnHit makes of the hit into result.
void meProcessHit(app::appScene_s* scene, fxNextGenParticle_s* particle, uint32_t* result) {
  ++particle->hits;
  *result = meOnHit(scene, particle);
}
DETIP_NATIVE(sub_82220720, meProcessHit);

// fxNextGenParticle_meFindScriptPause(particle): the emitter's cached resume point in its particle program, found once
// by walking the particle's program from its cursor to its end past every 7006 ScriptPause record. Retail quirk: each
// ScriptPause stores the point found before it (null at the first) and then takes the record after itself, so the
// cache ends up holding the point after the next to last ScriptPause.
const fxNextGenOpCode_s* fxNextGenParticle_meFindScriptPause(fxNextGenParticle_s* particle) {
  fxNextGenEmitter_s* emitter = particle->emitter;
  if (emitter->scriptPause != nullptr) {
    return emitter->scriptPause;
  }
  const fxNextGenOpCode_s* record = particle->program;
  const fxNextGenOpCode_s* found = nullptr;
  while (record->common.opCodeEnum != opCode_General_End) {
    if (record->common.opCodeEnum == opCode_Particle_ScriptPause) {
      emitter->scriptPause = found;
      found = fxNextGenOpCodeNext(record);
    }
    record = fxNextGenOpCodeNext(record);
  }
  return emitter->scriptPause;
}
DETIP_NATIVE(sub_8221FC08, fxNextGenParticle_meFindScriptPause);

// meGetHitSurfaceWpPyr(pos, outPos, outPyr): where an effect sits on the last hit: the hit position lifted 0.05 off the
// surface along its normal, facing out of it (the normal's pitch, its yaw turned by pi, no roll).
void meGetHitSurfaceWpPyr(const ml::mlVec* pos, ml::mlVec* outPos, ml::mlRot_s* outPyr) {
  const fxNextGenLastHit_s* last = fxNextGenGetLastHit();
  const float y = pos->y;
  const float z = pos->z;
  outPos->x = pos->x;
  const ml::mlVec normal = last->normal;
  outPos->y = y;
  outPos->z = z;
  ml::mlVecGetPitchYaw(&normal, &outPyr->p, &outPyr->y);
  const float yaw = outPyr->y;
  const ml::mlVec point = *outPos;
  outPyr->r = 0.0f;
  outPyr->y = yaw + ml::kPi;
  *outPos = point + normal * kLift;
}
DETIP_NATIVE(sub_8221FCD8, meGetHitSurfaceWpPyr);

// fxNextGenParticleUpdate(scene, particle, outHit, outFirstHit, dt): one tick of a particle. Its life runs out (it
// dies), its frame animation steps, its dynamics move it. On a hit outHit is set and the particle lives unless the hit
// response killed it. Otherwise outFirstHit takes its hit count, its fades, size, wibble and rock step, it ages, and
// beyond the emitter's range it jumps to the program's resume point; then its program runs, whose result is returned
// (0 to die). The original's r5 is not read.
uint32_t fxNextGenParticleUpdate(app::appScene_s* scene, fxNextGenParticle_s* particle, uint32_t* outHit, int32_t* outFirstHit, float dt) {
  uint32_t hitResult = 0;
  const uint16_t flags = particle->flags;
  fxNextGenEmitter_s* emitter = particle->emitter;
  if ((flags & kParticleFinite) != 0) {
    const float life = particle->life;
    if (!(life > dt)) {
      return 0;
    }
    particle->life = life - dt;
  }
  if ((flags & kParticleAnimates) != 0) {
    ml::mlFrameAnimUpdate(&particle->frameAnim, dt);
  }
  if (fxNextGenDynamicsTick(scene, &particle->dynamics, &hitResult, particle, dt) != 0) {
    *outHit = 1;
    return hitResult == 0 ? 1u : 0u;
  }
  const int32_t hits = particle->hits;
  *outHit = 0;
  *outFirstHit = hits;
  fxNextGenParticle_meTickFadeTargets(&particle->fade, dt);
  ApproachTarget(&particle->dynamics.size, &particle->sizeTarget, &particle->sizeRate, dt);
  if ((particle->flags & kParticleWibbles) != 0) {
    ml::mlVecWibbleUpdate(&particle->wibble, dt);
  }
  if ((particle->flags & kParticleRocks) != 0) {
    for (uint32_t axis = 0; axis < 3; ++axis) {
      ml::mlFrameAnimUpdate(RockAxis(particle, axis), dt);
    }
  }
  const uint32_t emitterFlags = emitter->flags;
  particle->age -= dt;
  if ((emitterFlags & kEmitterRange) != 0) {
    const ml::mlVec& pos = particle->dynamics.pos;
    const float distanceSquared = DistanceSq(pos, emitter->basePos);
    if (distanceSquared > emitter->rangeSquared) {
      const fxNextGenOpCode_s* resume = fxNextGenParticle_meFindScriptPause(particle);
      if (resume != nullptr) {
        particle->program = resume;
      }
    }
  }
  return fxNextGenParticleOpcodeExec(particle, &particle->program);
}
DETIP_NATIVE(sub_82220760, fxNextGenParticleUpdate);

// fxNextGenParticleSetWibble(particle, phase, randomPhase, rate, min, max): the particle's wibble set (7020 SetWibble):
// off when min and max are nearly equal, or without a random phase when the rate is nearly zero; else the rates
// (degrees to radians), the phases (random, or from phase in degrees), and the centre and half range of [min, max],
// then one wibble step of 0 seconds.
void fxNextGenParticleSetWibble(fxNextGenParticle_s* particle, const ml::mlVec* phase, uint32_t randomPhase, const ml::mlVec* rate, const ml::mlVec* min, const ml::mlVec* max) {
  if (ml::mlVecIsNearlyEqual(min, max, kWibbleTolerance) || (randomPhase == 0 && ml::mlVecIsNearlyEqual(rate, &kOrigin, kWibbleRateTolerance))) {
    particle->flags = static_cast<uint16_t>(particle->flags & ~kParticleWibbles);
    return;
  }
  ml::mlVecWibble_s& wibble = particle->wibble;
  const ml::mlVec scaledRate = *rate * ml::kDegreesToRadians;
  if (randomPhase != 0) {
    const float phaseX = ml::mlRndAngle(0.0f, ml::kTwoPi);
    const float phaseY = ml::mlRndAngle(0.0f, ml::kTwoPi);
    const float phaseZ = ml::mlRndAngle(0.0f, ml::kTwoPi);
    wibble.phase = {phaseX, phaseY, phaseZ};
  } else {
    wibble.phase = *phase * ml::kDegreesToRadians;
  }
  wibble.modPiTicks = kWibbleModPiTicks;
  wibble.rate = scaledRate;
  const ml::mlVec half = (*max - *min) * 0.5f;
  wibble.range = half;
  wibble.base = half + *min;
  ml::mlVecWibbleUpdate(&wibble, 0.0f);
  particle->flags = static_cast<uint16_t>(particle->flags | kParticleWibbles);
}
DETIP_NATIVE(sub_82220960, fxNextGenParticleSetWibble);

// fxNextGenParticleSetRock(particle, value, random, rate, min, max): the particle's rock set (7027 SetRock): off when
// min and max are nearly the same rotation, or without a random start when the rate is nearly none; else each axis a
// frame animation over [min, max] at its rate (clamped), starting at a random angle or at value (clamped to the range),
// running back and forth (mode 5) unless its range is empty.
void fxNextGenParticleSetRock(fxNextGenParticle_s* particle, const ml::mlRot_s* value, uint32_t random, const ml::mlRot_s* rate, const ml::mlRot_s* min, const ml::mlRot_s* max) {
  if (ml::mlRotIsNear(min, max, kRockTolerance) || (random == 0 && ml::mlRotIsNear(rate, &kZeroRot, kRockRateTolerance))) {
    particle->flags = static_cast<uint16_t>(particle->flags & ~kParticleRocks);
    return;
  }
  for (uint32_t axis = 0; axis < 3; ++axis) {
    ml::mlFloatPingPong_s* anim = RockAxis(particle, axis);
    anim->flags = 0;
    anim->min = 0.0f;
    anim->max = 0.0f;
    anim->rate = 0.0f;
    anim->value = 0.0f;
  }
  ml::mlRangeVecSet(&particle->rock, min, max);
  for (uint32_t axis = 0; axis < 3; ++axis) {
    RockAxis(particle, axis)->rate = RotAxis(rate, axis);
    ml::mlFrameAnimClampRate(RockAxis(particle, axis));
  }
  // A start angle clamped to the axis's range (fsel each way, as the original selects).
  const auto clampToRange = [&](uint32_t axis, float angle) {
    ml::mlFloatPingPong_s* anim = RockAxis(particle, axis);
    const float raised = std::max(anim->min, angle);
    anim->value = angle >= anim->max ? anim->max : raised;
  };
  if (random != 0) {
    const float x = ml::mlRndAngle(min->p, max->p);
    const float y = ml::mlRndAngle(min->y, max->y);
    const float z = ml::mlRndAngle(min->r, max->r);
    clampToRange(0, x);
    clampToRange(1, y);
    clampToRange(2, z);
  } else {
    clampToRange(0, value->p);
    clampToRange(1, value->y);
    clampToRange(2, value->r);
  }
  for (uint32_t axis = 0; axis < 3; ++axis) {
    ml::mlFloatPingPong_s* anim = RockAxis(particle, axis);
    if (!(anim->min == anim->max)) {
      anim->flags = kRockBackAndForth;
    }
  }
  particle->flags = static_cast<uint16_t>(particle->flags | kParticleRocks);
}
DETIP_NATIVE(sub_82220B30, fxNextGenParticleSetRock);

// meOnHit(scene, particle): a particle's hit handled by the OnHit records that open its program (7028 to 7037, up to
// the first other record or the 7030 InsertCheapSplat, which has no handler). Each record but the debug print acts only
// within its hit count window ([minHit, maxHit) of the particle's hits, when minHit is set) and with its randomChance:
// play an effect or a child emitter at the hit (facing the particle's velocity when passOnVelocityYaw asks), bounce,
// play a cue or a footstep sound, rumble, or let the particle die. Returns the flags the records add (particleEnd), 1
// when the particle dies.
uint32_t meOnHit(app::appScene_s* scene, fxNextGenParticle_s* particle) {
  fxNextGenEmitter_s* emitter = particle->emitter;
  const fxNextGenOpCode_s* next = emitter->program;
  uint32_t result = 0;

  // Whether the particle's hit count lies in the record's window [minHit, maxHit) (always, without a minHit).
  const auto inWindow = [&](uint32_t minHit, uint32_t maxHit) {
    if (minHit == 0) {
      return true;
    }
    const int32_t hits = particle->hits;
    return hits >= static_cast<int32_t>(minHit) && hits < static_cast<int32_t>(maxHit);
  };
  // A random draw against a record's chance.
  const auto chance = [&](float randomChance) { return RandomUnit() < randomChance; };

  for (;;) {
    const fxNextGenOpCode_s* record = next;
    next = fxNextGenOpCodeNext(record);
    switch (record->common.opCodeEnum) {
      case opCode_Particle_OnHit_DebugPrint:
        continue;
      case opCode_Particle_OnHit_ExecAsset: {  // an effect at the hit
        const opCode_Particle_OnHit_ExecAsset_Structure_s& exec = record->particleOnHitExecAsset;
        if (!inWindow(exec.minHit, exec.maxHit)) {
          continue;
        }
        if (chance(exec.randomChance)) {
          ml::mlVec pos;
          ml::mlRot_s pyr;
          ClearExecParams();
          meGetHitSurfaceWpPyr(&particle->dynamics.pos, &pos, &pyr);
          if (exec.passOnVelocityYaw != 0) {
            FaceVelocity(particle, &pyr.y, true);
          }
          SetExecParams(pos, pyr);
          PlayEffect(emitter, exec.asset);
        }
        result |= static_cast<uint32_t>(exec.particleEnd);
        continue;
      }
      case opCode_Particle_OnHit_InsertWarp: {  // flags while the particle hit the camera plane
        const opCode_Particle_OnHit_InsertWarp_Structure_s& warp = record->particleOnHitInsertWarp;
        if (chance(warp.randomChance) && fxNextGenGetLastHit()->kind == kHitCamera && inWindow(warp.minHit, warp.maxHit)) {
          result |= static_cast<uint32_t>(warp.particleEnd);
        }
        continue;
      }
      case opCode_Particle_OnHit_Bounce: {
        const opCode_Particle_OnHit_Bounce_Structure_s& bounce = record->particleOnHitBounce;
        if (!inWindow(bounce.minHit, bounce.maxHit) || !chance(bounce.randomChance)) {
          continue;
        }
        fxNextGenDynamics_s& dynamics = particle->dynamics;
        if (bounce.randomHitSpin != 0) {
          dynamics.flags |= kDynamicsRandomSpin;
        }
        dynamics.restitution = bounce.velocityScale;
        dynamics.spinKeep = bounce.spinScale;
        fxNextGenDynamicsBounce(&dynamics);
        // The rock's range and position on each axis scaled.
        const float scale = bounce.rockerScale;
        for (uint32_t axis = 0; axis < 3; ++axis) {
          ml::mlFloatPingPong_s* rock = RockAxis(particle, axis);
          const float last = rock->max;
          const float current = rock->value;
          rock->min *= scale;
          rock->max = scale * last;
          rock->value = scale * current;
        }
        continue;
      }
      case opCode_Particle_OnHit_PlayCue: {
        const opCode_Particle_OnHit_PlayCue_Structure_s& play = record->particleOnHitPlayCue;
        if (!inWindow(play.minHit, play.maxHit) || !chance(play.randomChance)) {
          continue;
        }
        const uint32_t token = audio::audioCueIdGetToken(play.cue);
        scene::sceneSfxOneShotHash(scene, &token, &particle->dynamics.pos, nullptr, 1.0f);
        continue;
      }
      case opCode_Particle_OnHit_Die: {  // from the hit'th hit on, with its chance
        const opCode_Particle_OnHit_Die_Structure_s& die = record->particleOnHitDie;
        const uint32_t low = die.hit;
        if (low != 0 && particle->hits < static_cast<int32_t>(low)) {
          continue;
        }
        if (die.randomChance < 1.0f && !chance(die.randomChance)) {
          continue;
        }
        result = 1;
        continue;
      }
      case opCode_Particle_OnHit_PlayFootStep: {  // the footstep sound of the surface hit
        const opCode_Particle_OnHit_PlayFootStep_Structure_s& step = record->particleOnHitPlayFootStep;
        if (!inWindow(step.minHit, step.maxHit) || !chance(step.randomChance)) {
          continue;
        }
        char cue[kCueBytes];
        support::supportFootStepGetBestMatch(cue, kDefaultTag, kEmptySuffix, fxNextGenGetLastHit()->surface);
        if (cue[0] == 0) {
          continue;
        }
        const uint32_t token = audio::audioCueIdGetToken(cue);
        scene::sceneSfxOneShotHash(scene, &token, &particle->dynamics.pos, nullptr, 1.0f);
        continue;
      }
      case opCode_Particle_OnHit_InsertEmitter: {  // the preloaded child emitter made once, then moved to each hit
        const opCode_Particle_OnHit_InsertEmitter_Structure_s& insert = record->particleOnHitInsertEmitter;
        if (!inWindow(insert.minHit, insert.maxHit)) {
          continue;
        }
        if (chance(insert.randomChance)) {
          InsertEmitter(scene, particle, emitter, insert);
        }
        result |= static_cast<uint32_t>(insert.particleEnd);
        continue;
      }
      case opCode_Particle_OnHit_InsertRumble: {
        const opCode_Particle_OnHit_InsertRumble_Structure_s& rumble = record->particleOnHitInsertRumble;
        if (!inWindow(rumble.minHit, rumble.maxHit)) {
          continue;
        }
        if (chance(rumble.randomChance)) {
          pad::padHardwareRumbleExecAsset(rumble.rumbleAid, &kOrigin, 1.0f, kAllJoints, kRumbleLocal, scene);
        }
        result |= static_cast<uint32_t>(rumble.particleEnd);
        continue;
      }
      default:  // 7030 InsertCheapSplat, or the end of the OnHit records
        break;
    }
    break;
  }
  return result;
}
DETIP_NATIVE(sub_8221FDB8, meOnHit);

}  // namespace detip::native::fx
