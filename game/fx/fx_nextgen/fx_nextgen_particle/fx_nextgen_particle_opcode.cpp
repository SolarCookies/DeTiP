// fx_nextgen_particle_opcode, native: the particle program's interpreter (fxNextGenParticleOpcodeExec), the opcodes'
// helpers (the colour fade set up and its step, the waits) and the scene's emitter tick.
//
// A particle program is a block of fxNextGenOpCode_s records (fx_opcode_types.h): an opcode (7001 to 7037) and its
// structure's members. The interpreter runs a particle's program from its cursor until an opcode stops it: a wait that
// still holds (7006), a stop (7007, 7021 mode 1), the end (2) or an opcode it does not know.

#include <bit>
#include <cmath>

#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "core/native.h"
#include "core/profile.h"
#include "ml/ml_constants.h"

namespace detip::native::fx {

namespace {

constexpr float kMinFadeTime = std::bit_cast<float>(0x3456BF95u);  // 2e-7, 0x82161288
constexpr float kFallSpeed = -20.0f;                               // 0x82161780
constexpr float kNoRange = -1.0f;                                  // 0x820F5ABC

constexpr uint32_t kFadeActive = 0x1;
constexpr uint32_t kAlphaChannel = 3;
constexpr uint32_t kFifthChannel = 4;

// The wait modes of a 7006 record: until it falls, until it falls fast, while a fade runs, until its third hit, until
// its first hit, while its age is above 0.
enum WaitMode : uint32_t { kWaitFalling, kWaitFallingFast, kWaitFading, kWaitThirdHit, kWaitFirstHit, kWaitAge };

// A byte as a float, as the original converts it.
float ByteToFloat(uint32_t value) {
  return IntToFloat(static_cast<int64_t>(value & 0xFF));
}

// A random value between lo and hi: lo + (hi - lo) u.
float RandomBetween(float lo, float hi, float u) {
  return lo + (hi - lo) * u;
}

// The time range (low, high) picked from at random, unless the particle's last pick was for the same range: then the
// last pick stands.
void PickInRange(fxNextGenParticle_s* particle, float low, float high) {
  if (particle->rangeLow == low && particle->rangeHigh == high) {
    return;
  }
  const float u = RandomUnit();
  particle->rangePick = RandomBetween(low, high, u);
  particle->rangeLow = low;
  particle->rangeHigh = high;
}

// A colour channel picked at random between two bytes, as the byte the original makes of it.
float RandomByte(uint32_t lo, uint32_t hi, float u) {
  const float span = IntToFloat(static_cast<int32_t>(hi - lo));
  const float pick = span * u + ByteToFloat(lo);
  return ByteToFloat(static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(pick)));
}

// One axis of a random spin from the operand pair (a, b): a + (b - a) u when a is not above b, else b + (a - b) u with a
// random sign (negated when the first draw is at most a half).
float RandomSpinAxis(float a, float b) {
  if (!(a > b)) {
    const float u = RandomUnit();
    return RandomBetween(a, b, u);
  }
  const float coin = RandomUnit();
  const float u = RandomUnit();
  const float span = a - b;
  return coin > 0.5f ? b + span * u : -(b + span * u);
}

// The z spin set, and the spinning flag kept to whether it is not 0.
void SetSpinZ(fxNextGenParticle_s* particle, float spin) {
  fxNextGenDynamics_s& dynamics = particle->dynamics;
  dynamics.spin = {0.0f, 0.0f, spin};
  dynamics.flags = spin == 0.0f ? dynamics.flags & ~kDynamicsSpinning : dynamics.flags | kDynamicsSpinning;
}

// One channel moved to its target over a time: the rate that gets there, or there at once (rate 0) for next to no
// time.
void FadeChannel(float* current, float target, float* rate, float time) {
  if (time > kMinFadeTime) {
    *rate = std::fabs(target - *current) / time;
  } else {
    *current = target;
    *rate = 0.0f;
  }
}

// The particle killed: its state, and its emitter's kill count raised.
void KillParticle(fxNextGenParticle_s* particle) {
  particle->state = kParticleKilled;
  fxNextGenEmitter_s* emitter = particle->emitter;
  emitter->killed = static_cast<int16_t>(emitter->killed + 1);
}

// The dynamics flags of an OnHit record the interpreter steps over: `bits` set, and the ground flag too when its
// useAStarHits is set (the first member of every OnHit structure).
void SetHitFlags(fxNextGenParticle_s* particle, int32_t useAStarHits, uint32_t bits) {
  const uint32_t flags = particle->dynamics.flags | bits;
  particle->dynamics.flags = flags;
  if (useAStarHits != 0) {
    particle->dynamics.flags = flags | kDynamicsGroundFlag;
  }
}

}  // namespace

// fxNextGenParticle_meCalculateFade(fade, r, g, b, time): a fade to the byte colour (r, g, b) over time seconds; it is
// active while any channel still moves.
void fxNextGenParticle_meCalculateFade(fxNextGenFade_s* fade, uint32_t r, uint32_t g, uint32_t b, float time) {
  const float targetB = ByteToFloat(b);
  const float targetR = ByteToFloat(r);
  const float targetG = ByteToFloat(g);
  fade->target[2] = targetB;
  fade->target[0] = targetR;
  fade->target[1] = targetG;
  FadeChannel(&fade->current[0], targetR, &fade->rate[0], time);
  FadeChannel(&fade->current[1], fade->target[1], &fade->rate[1], time);
  FadeChannel(&fade->current[2], fade->target[2], &fade->rate[2], time);
  if (fade->rate[0] == 0.0f && fade->rate[1] == 0.0f && fade->rate[2] == 0.0f) {
    fade->flags &= ~kFadeActive;
  } else {
    fade->flags |= kFadeActive;
  }
}
DETIP_NATIVE(sub_82220FE0, fxNextGenParticle_meCalculateFade);

// meWait(particle, record): whether a ScriptPause record (its condition) still holds the particle: 0 until it falls, 1
// until it falls faster than 20, 2 while any fade runs, 3 until its third hit, 4 until its first hit, 5 while its age
// is above 0; any other condition holds it no longer. Returns 1 to keep waiting.
uint32_t meWait(const fxNextGenParticle_s* particle, const opCode_Particle_ScriptPause_Structure_s* record) {
  switch (static_cast<uint32_t>(record->condition)) {
    case kWaitFalling:
      return particle->dynamics.velocity.y < 0.0f ? 0u : 1u;
    case kWaitFallingFast:
      return particle->dynamics.velocity.y < kFallSpeed ? 0u : 1u;
    case kWaitFading:
      for (const float rate : particle->fade.rate) {
        if (!(rate == 0.0f)) {
          return 1;
        }
      }
      return 0;
    case kWaitThirdHit:
      return particle->hits < 3 ? 1u : 0u;
    case kWaitFirstHit:
      return particle->hits == 0 ? 1u : 0u;
    case kWaitAge:
      return particle->age > 0.0f ? 1u : 0u;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8221EB10, meWait);

// fxNextGenParticle_meTickFadeTargets(fade, dt): a particle's fades stepped towards their targets: the colour (flag 1),
// the alpha (flag 2) and the fifth channel (flag 4). Every sixth call a fade whose channels all reached their targets is
// switched off.
void fxNextGenParticle_meTickFadeTargets(fxNextGenFade_s* fade, float dt) {
  const uint32_t flags = fade->flags;
  const bool colour = (flags & kFadeColour) != 0;
  const bool alpha = (flags & kFadeAlpha) != 0;
  const auto channel = [&](uint32_t index) { ApproachTarget(&fade->current[index], &fade->target[index], &fade->rate[index], dt); };
  if (colour) {
    channel(0);
    channel(1);
    channel(2);
  }
  if (alpha) {
    channel(kAlphaChannel);
  }
  const bool fifth = (flags & kFadeFifth) != 0;
  if (fifth) {
    channel(kFifthChannel);
  }
  const int32_t countdown = fade->countdown;
  fade->countdown = countdown - 1;
  if (countdown > 0) {
    return;
  }
  const auto reached = [&](uint32_t index) { return fade->current[index] == fade->target[index]; };
  if (colour && reached(0) && reached(1) && reached(2)) {
    fade->flags &= ~kFadeColour;
  }
  if (alpha && reached(kAlphaChannel)) {
    fade->flags &= ~kFadeAlpha;
  }
  if (fifth && reached(kFifthChannel)) {
    fade->flags &= ~kFadeFifth;
  }
  fade->countdown = 5;
}
DETIP_NATIVE(sub_82220D98, fxNextGenParticle_meTickFadeTargets);

// fxNextGenSceneTick(workspace): every emitter of the six lists ticked by the frame's time scaled by the scene's (none
// while the scene is paused); an emitter whose tick returns 0 is freed and its slot emptied.
void fxNextGenSceneTick(fxNextGenSceneWorkspace_s* workspace) {
  DETIP_ZONE("fxNextGenSceneTick");
  for (uint32_t list = 0; list < kEmitterLists; ++list) {
    fxNextGenEmitterGroup_s* group = workspace->lists[list];
    app::appScene_s* scene = workspace->scene;
    for (int32_t index = 0; index < group->count; ++index) {
      Ptr<fxNextGenEmitter_s>& slot = group->slots[index];
      if (slot == nullptr) {
        continue;
      }
      const scene::sceneTime_s* clock = app::appSceneGetTime(scene);
      const float dt = scene::sceneTimeGetPause(clock) > 0.0f ? 0.0f : scene::sceneTimeGetScale(clock) * app::appGetDeltaTick();
      if (fxNextGenEmitterTickSecs(scene, slot, dt) == 0) {
        fxNextGenEmitterFree(slot);
        slot = nullptr;
      }
    }
  }
}
DETIP_NATIVE(sub_82221100, fxNextGenSceneTick);

// fxNextGenParticleOpcodeExec(particle, cursor): the particle's program run from *cursor, each record setting the
// particle up (colour, gravity, size, life, spin, fades, wibble and rock, dynamics flags, often a random pick in a
// range) and moving the cursor to the next record. A program that starts with a ScriptPause on the age (condition 5) is
// not entered while the particle's age is above 0. Returns 1 while the particle waits (the cursor left on its pause) or
// its program ended (General_End, or an opcode below 7000 or above 8028), 0 when it stopped (Particle_Die,
// Particle_End mode 1, or an unknown opcode from 7000 to 8028). The OnHit records (7028 to 7037) only set dynamics
// flags here; meOnHit runs them.
uint32_t fxNextGenParticleOpcodeExec(fxNextGenParticle_s* particle, Ptr<const fxNextGenOpCode_s>* cursor) {
  const fxNextGenOpCode_s* first = *cursor;
  if (first->common.opCodeEnum == opCode_Particle_ScriptPause && first->particleScriptPause.condition == static_cast<int32_t>(kWaitAge)) {
    if (particle->age > 0.0f) {
      return 1;
    }
    *cursor = fxNextGenOpCodeNext(first);
  }
  fxNextGenEmitter_s* emitter = particle->emitter;
  fxNextGenDynamics_s& dynamics = particle->dynamics;
  fxNextGenFade_s& fade = particle->fade;
  for (;;) {
    const fxNextGenOpCode_s* at = *cursor;
    const auto advance = [&]() { *cursor = fxNextGenOpCodeNext(at); };
    const auto byte = [](uint8_t value) { return static_cast<uint32_t>(value); };
    switch (at->common.opCodeEnum) {
      case opCode_General_End:
        return 1;
      case opCode_Particle_SetRGBA: {
        const opCode_Particle_SetRGBA_Structure_s& set = at->particleSetRGBA;
        advance();
        const uint32_t r = byte(set.rgba.r);
        const uint32_t g = byte(set.rgba.g);
        const uint32_t b = byte(set.rgba.b);
        const uint32_t a = byte(set.rgba.a);
        const uint32_t fifth = byte(set.blend);
        fade.flags = 0;
        fade.current[3] = ByteToFloat(a);
        fade.current[2] = ByteToFloat(b);
        fade.current[1] = ByteToFloat(g);
        fade.current[0] = ByteToFloat(r);
        fade.current[4] = ByteToFloat(fifth);
        break;
      }
      case opCode_Particle_SetRGBARange: {
        const opCode_Particle_SetRGBARange_Structure_s& range = at->particleSetRGBARange;
        const float u = RandomUnit();
        advance();
        const auto pick = [&](uint8_t lo, uint8_t hi) { return RandomByte(byte(lo), byte(hi), u); };
        const float fifth = pick(range.minBlend, range.maxBlend);
        const float r = pick(range.min.r, range.max.r);
        const float g = pick(range.min.g, range.max.g);
        const float b = pick(range.min.b, range.max.b);
        const float a = pick(range.min.a, range.max.a);
        fade.flags = 0;
        fade.current[4] = fifth;
        fade.current[2] = b;
        fade.current[3] = a;
        fade.current[1] = g;
        fade.current[0] = r;
        break;
      }
      case opCode_Particle_SetGravity:
        advance();
        dynamics.gravity = emitter->sizeScale * at->particleSetGravity.gravity;
        break;
      case opCode_Particle_SetGravityRange: {
        advance();
        const float u = RandomUnit();
        dynamics.gravity = RandomBetween(at->particleSetGravityRange.min, at->particleSetGravityRange.max, u) * emitter->sizeScale;
        break;
      }
      case opCode_Particle_ScriptPause:
        advance();
        if (meWait(particle, &at->particleScriptPause) != 0) {
          *cursor = at;
          return 1;
        }
        break;
      case opCode_Particle_Die:
        advance();
        return 0;
      case opCode_Particle_Disable:
        advance();
        KillParticle(particle);
        break;
      case opCode_Particle_SetFadeAlpha: {
        const opCode_Particle_SetFadeAlpha_Structure_s& alpha = at->particleSetFadeAlpha;
        advance();
        PickInRange(particle, alpha.timeMin, alpha.timeMax);
        const float target = ByteToFloat(byte(alpha.target));
        fade.target[kAlphaChannel] = target;
        FadeChannel(&fade.current[kAlphaChannel], target, &fade.rate[kAlphaChannel], particle->rangePick);
        const uint32_t flags = fade.flags;
        fade.flags = fade.rate[kAlphaChannel] == 0.0f ? flags & ~kFadeAlpha : flags | kFadeAlpha;
        break;
      }
      case opCode_Particle_SetFadeRGB: {
        const opCode_Particle_SetFadeRGB_Structure_s& rgb = at->particleSetFadeRGB;
        advance();
        PickInRange(particle, rgb.timeMin, rgb.timeMax);
        fxNextGenParticle_meCalculateFade(&fade, byte(rgb.target.r), byte(rgb.target.g), byte(rgb.target.b), particle->rangePick);
        break;
      }
      case opCode_Particle_SetMaxLifeTime:
        advance();
        particle->life = at->particleSetMaxLifeTime.time;
        particle->flags = static_cast<uint16_t>(particle->flags | kParticleFinite);
        break;
      case opCode_Particle_SetMaxLifeTimeRange: {
        advance();
        const float u = RandomUnit();
        particle->flags = static_cast<uint16_t>(particle->flags | kParticleFinite);
        particle->life = RandomBetween(at->particleSetMaxLifeTimeRange.minTime, at->particleSetMaxLifeTimeRange.maxTime, u);
        break;
      }
      case opCode_Particle_Set2DSpin:
        advance();
        SetSpinZ(particle, at->particleSet2DSpin.spin * ml::kDegreesToRadians);
        break;
      case opCode_Particle_Set2DSpinRange: {
        advance();
        const float u = RandomUnit();
        SetSpinZ(particle, RandomBetween(at->particleSet2DSpinRange.minSpin * ml::kDegreesToRadians, at->particleSet2DSpinRange.maxSpin * ml::kDegreesToRadians, u));
        break;
      }
      case opCode_Particle_SetScale:
        advance();
        dynamics.size = at->particleSetScale.scale * particle->scale;
        break;
      case opCode_Particle_SetScaleRange: {
        advance();
        const float u = RandomUnit();
        dynamics.size = RandomBetween(at->particleSetScaleRange.minScale, at->particleSetScaleRange.maxScale, u) * particle->scale;
        break;
      }
      case opCode_Particle_SetFadeScale: {
        const opCode_Particle_SetFadeScale_Structure_s& grow = at->particleSetFadeScale;
        advance();
        particle->sizeTarget = grow.scale * particle->scale;
        PickInRange(particle, grow.timeMin, grow.timeMax);
        FadeChannel(&dynamics.size, particle->sizeTarget, &particle->sizeRate, particle->rangePick);
        break;
      }
      case opCode_Particle_SetPYRWithVelocity:
        advance();
        if (at->particleSetPYRWithVelocity.pitch != 0) {
          dynamics.flags |= kDynamicsFacePitch;
          emitter->flags |= kEmitterParticlesSpin;
        }
        if (at->particleSetPYRWithVelocity.yaw != 0) {
          dynamics.flags |= kDynamicsFaceYaw;
        }
        break;
      case opCode_Particle_SetHitParameters:
        advance();
        dynamics.flags |= kDynamicsTestGround;
        dynamics.radius = at->particleSetHitParameters.hitRadius;
        break;
      case opCode_Particle_SetWibble: {
        const opCode_Particle_SetWibble_Structure_s& wibble = at->particleSetWibble;
        advance();
        fxNextGenParticleSetWibble(particle, &wibble.phase, static_cast<uint32_t>(wibble.randomPhase), &wibble.rate, &wibble.scale.min, &wibble.scale.max);
        break;
      }
      case opCode_Particle_End: {
        advance();
        const uint32_t mode = at->particleEnd.mode;
        if (mode == 0) {
          KillParticle(particle);
        } else if (mode == 1) {
          return 0;
        }
        break;
      }
      case opCode_Particle_SetDelay: {
        const opCode_Particle_SetDelay_Structure_s& delay = at->particleSetDelay;
        advance();
        if (particle->rangeLow == delay.minSeconds && particle->rangeHigh == delay.maxSeconds) {
          particle->age = particle->rangePick;
          particle->rangeLow = kNoRange;
          particle->rangeHigh = kNoRange;
          particle->rangePick = kNoRange;
        } else {
          const float u = RandomUnit();
          particle->rangeLow = kNoRange;
          particle->rangeHigh = kNoRange;
          particle->rangePick = kNoRange;
          particle->age = RandomBetween(delay.minSeconds, delay.maxSeconds, u);
        }
        break;
      }
      case opCode_Particle_SetSpinRange: {
        const opCode_Particle_SetSpinRange_Structure_s& range = at->particleSetSpinRange;
        advance();
        const float x = RandomSpinAxis(range.minSpin.x, range.maxSpin.x);
        const float y = RandomSpinAxis(range.minSpin.y, range.maxSpin.y);
        const float z = RandomSpinAxis(range.minSpin.z, range.maxSpin.z);
        ml::mlRot_s spin{x * ml::kDegreesToRadians, y * ml::kDegreesToRadians, z * ml::kDegreesToRadians};
        fxNextGenDynamicsSetSpin(&dynamics, &spin);
        break;
      }
      case opCode_Particle_SetHitVelocityScale:
        advance();
        dynamics.restitution = at->particleSetHitVelocityScale.velScaleDamping;
        dynamics.size = at->particleSetHitVelocityScale.spinScaleDamping;
        break;
      case opCode_Particle_SetRandomHitSpin:
        advance();
        dynamics.flags |= kDynamicsRandomSpin;
        break;
      case opCode_Particle_SetDrag: {
        advance();
        const float drag = at->particleSetDrag.drag;
        const uint32_t flags = dynamics.flags;
        dynamics.drag = drag;
        dynamics.flags = drag == 0.0f ? flags & ~kDynamicsDrag : flags | kDynamicsDrag;
        break;
      }
      case opCode_Particle_SetRock: {
        const opCode_Particle_SetRock_Structure_s& rock = at->particleSetRock;
        advance();
        fxNextGenParticleSetRock(particle, &rock.phase, static_cast<uint32_t>(rock.randomPhase), &rock.rate, &rock.rock.min, &rock.rock.max);
        break;
      }
      case opCode_Particle_OnHit_DebugPrint:
        advance();
        SetHitFlags(particle, at->particleOnHitDebugPrint.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_ExecAsset:
        advance();
        SetHitFlags(particle, at->particleOnHitExecAsset.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_Bounce:
        advance();
        SetHitFlags(particle, at->particleOnHitBounce.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_InsertEmitter:
        advance();
        SetHitFlags(particle, at->particleOnHitInsertEmitter.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_InsertRumble:
        advance();
        SetHitFlags(particle, at->particleOnHitInsertRumble.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_InsertCheapSplat:
        advance();
        SetHitFlags(particle, at->particleOnHitInsertCheapSplat.useAStarHits, kDynamicsTestGround | kDynamicsTestCamera);
        break;
      case opCode_Particle_OnHit_InsertWarp:
        advance();
        SetHitFlags(particle, at->particleOnHitInsertWarp.useAStarHits, kDynamicsTestGround | kDynamicsTestCamera);
        break;
      case opCode_Particle_OnHit_PlayCue:
        advance();
        if (at->particleOnHitPlayCue.useAStarHits != 0) {
          dynamics.flags |= kDynamicsGroundFlag;
        }
        break;
      case opCode_Particle_OnHit_Die:
        advance();
        SetHitFlags(particle, at->particleOnHitDie.useAStarHits, kDynamicsTestGround);
        break;
      case opCode_Particle_OnHit_PlayFootStep:
        advance();
        SetHitFlags(particle, at->particleOnHitPlayFootStep.useAStarHits, kDynamicsTestGround);
        break;
      default: {
        const int32_t op = at->common.opCodeEnum;
        return op < opCode_Particle_MIN || op > opCode_Emitter_MAX ? 1u : 0u;
      }
    }
  }
}
DETIP_NATIVE(sub_8221EC20, fxNextGenParticleOpcodeExec);

}  // namespace detip::native::fx
