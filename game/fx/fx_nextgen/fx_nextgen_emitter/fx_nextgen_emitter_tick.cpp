// fx_nextgen_emitter_tick, native: an emitter's tick: its spawn centre following what it is attached to, its spawn rate
// and life, spawning particles (their start position, velocity and reset) into its free list, updating them, and
// freeing it when it is done; also its opcode stream search and the instant tick.

#include <algorithm>
#include <bit>

#include "game/cam/cam.h"
#include "game/fx/fx_nextgen/fx_nextgen_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd_clock.h"
#include "game/ml/ml_rnd/ml_rnd_volume.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_rotate.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::fx {

namespace {

constexpr float kInstantStep = std::bit_cast<float>(0x3C23D70Au);  // 0.01, 0x820E62A4
constexpr float kFull = 255.0f;                                     // 0x82161110: a colour channel at full
constexpr ml::mlVec kOrigin{0.0f, 0.0f, 0.0f};                      // mlVecConstOrigin, 0x820EB760

constexpr uint32_t kFirstSpriteRenderType = 4;  // render types below it are sprites, whose particles animate frames
constexpr int32_t kOffscreenTicks = 5;          // an off screen emitter runs every fifth call
constexpr uint32_t kHitSoundTicks = 5;          // a hit sound plays at most once in this many game ticks
constexpr int32_t kNoSlot = -1;
constexpr uint32_t kNoToken = 0xFFFFFFFFu;

// The game tick a particle's hit last played its sound (the guest's 0x83D28F14).
uint32_t& LastHitSoundTick() {
  static uint32_t tick = 0;
  return tick;
}

// The three random angles of a spray, each in its range.
void RandomSprayAngles(const fxNextGenEmitter_s* emitter, ml::mlRot_s* rot) {
  rot->p = ml::mlRndAngle(emitter->sprayStart.p, emitter->sprayEnd.p);
  rot->y = ml::mlRndAngle(emitter->sprayStart.y, emitter->sprayEnd.y);
  rot->r = ml::mlRndAngle(emitter->sprayStart.r, emitter->sprayEnd.r);
}

// A spray turned by random angles and put through the emitter's matrix.
void SprayThroughMatrix(const fxNextGenEmitter_s* emitter, ml::mlVec* out) {
  ml::mlRot_s rot;
  RandomSprayAngles(emitter, &rot);
  ml::mlVecRotateByRotMtx(out, &rot, out);
  TransformByEmitterMatrix(emitter, out);
}

// A speed along +z, random in the emitter's speed range, turned by the pitch and yaw in rot.
void SprayAlong(const fxNextGenEmitter_s* emitter, const ml::mlRot_s* rot, ml::mlVec* out) {
  const float low = emitter->speedMin;
  const float range = emitter->speedMax - low;
  out->x = 0.0f;
  out->y = 0.0f;
  out->z = low + range * RandomUnit();
  ml::mlVecRotateByRot(out, rot, out);
}

// The spawn centre moved by the emitter's offset.
void AddOffset(fxNextGenEmitter_s* emitter) {
  ml::mlVec& centre = emitter->centre;
  const ml::mlVec& offset = emitter->offset;
  centre += offset;
}

// The direction a velocity spray turns to: the pitch and yaw of the start position seen from `from`.
void SprayAwayFrom(const fxNextGenEmitter_s* emitter, const ml::mlVec* start, const ml::mlVec& from, ml::mlVec* out) {
  const ml::mlVec away = *start - from;
  ml::mlRot_s rot;
  ml::mlVecGetPitchYaw(&away, &rot.p, &rot.y);
  rot.r = 0.0f;
  SprayAlong(emitter, &rot, out);
}

}  // namespace

// fxNextGenEmitterFindOpcode(stream, opcode): the first record of the opcode in an opcode stream, or null when the
// stream ends first (name proposed). The original stepped by the opcode table's sizes, an unknown opcode by the word
// before the table (0, so it never moved on); natively every record is a known one and the next is the next record.
const fxNextGenOpCode_s* fxNextGenEmitterFindOpcode(const fxNextGenOpCode_s* stream, int32_t opcode) {
  int32_t current = stream->common.opCodeEnum;
  if (current == opcode) {
    return stream;
  }
  for (;;) {
    if (current == opCode_General_End) {
      return nullptr;
    }
    stream = fxNextGenOpCodeNext(stream);
    current = stream->common.opCodeEnum;
    if (current == opcode) {
      return stream;
    }
  }
}
DETIP_NATIVE(sub_8221BB48, fxNextGenEmitterFindOpcode);

// meEmitterCanBeFreed(emitter): nonzero when the emitter is done: not held, and either every particle it had room for
// was killed, or it is stopped and every live one was killed.
uint32_t meEmitterCanBeFreed(const fxNextGenEmitter_s* emitter) {
  if (emitter->held != 0) {
    return 0;
  }
  const int32_t killed = emitter->killed;
  const int32_t room = emitter->maxParticles;
  if (killed == room) {
    return 1;
  }
  if (!(emitter->spawnPeriod == kPeriodStopped)) {
    return 0;
  }
  const int32_t live = static_cast<int16_t>(emitter->liveCount);
  return live - killed == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_8221CCD0, meEmitterCanBeFreed);

// fxNextGenEmitterSpawnParticle(scene, emitter, dt): a particle taken from the free list, reset and set up for the
// emitter, then moved on by dt; one that dies in that first step goes straight back to the free list.
void fxNextGenEmitterSpawnParticle(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt) {
  const int32_t slot = static_cast<int16_t>(emitter->freeList);
  const fxNextGenOpCode_s* program = emitter->program;
  if (slot == -1) {
    return;
  }
  fxNextGenParticle_s* particle = EmitterParticle(emitter, slot);
  emitter->freeList = particle->state;
  particle->emitter = emitter;
  particle->program = program;
  particle->state = kParticleAlive;
  emitter->liveCount = static_cast<uint16_t>(emitter->liveCount + 1);
  fxNextGenParticleReset(particle);
  if (emitter->renderType < kFirstSpriteRenderType) {
    fxNextGenParticleInitFrameAnim(emitter, particle);
  }
  meInitParticle(emitter, particle);
  if (dt > 0.0f) {
    uint32_t hit;
    int32_t firstHit;
    if (fxNextGenParticleUpdate(scene, particle, &hit, &firstHit, dt) == 0) {
      FreeParticle(emitter, particle);
    }
  }
}
DETIP_NATIVE(sub_8221CBE0, fxNextGenEmitterSpawnParticle);

// fxNextGenEmitterForceTickInstant(scene, emitter): the emitter run to its end at once: a burst, its centre updated,
// its start position kept, then ticked by 0.01 seconds.
void fxNextGenEmitterForceTickInstant(app::appScene_s* scene, fxNextGenEmitter_s* emitter) {
  emitter->spawnPeriod = kPeriodBurst;
  meUpdatePrimitiveCentre(emitter, kInstantStep);
  emitter->burstPending = 1;
  emitter->ticks = 1;
  emitter->offscreen = 0;
  emitter->prevCentre = emitter->centre;
  fxNextGenEmitterTickSecs(scene, emitter, kInstantStep);
}
DETIP_NATIVE(sub_8221D2F0, fxNextGenEmitterForceTickInstant);

// fxNextGenEmitterFreeAllParticles(emitter): every live particle put back on the free list (name proposed).
void fxNextGenEmitterFreeAllParticles(fxNextGenEmitter_s* emitter) {
  for (int32_t i = 0; i < emitter->maxParticles; ++i) {
    fxNextGenParticle_s* particle = EmitterParticle(emitter, i);
    if (particle->state != kParticleAlive) {
      continue;
    }
    FreeParticle(emitter, particle);
  }
}
DETIP_NATIVE(sub_8221D390, fxNextGenEmitterFreeAllParticles);

// fxNextGenEmitterGetInitialParticleVelocity(emitter, start, out): a new particle's velocity by the emitter's velocity
// mode: none, away from the attach point or from the spawn centre, or a spray (a random speed turned by random angles
// and the emitter's matrix). The velocity offset is added and the sum scaled by the emitter's size. A speed is drawn
// first whatever the mode, so every particle steps the random seed.
void fxNextGenEmitterGetInitialParticleVelocity(fxNextGenEmitter_s* emitter, const ml::mlVec* start, ml::mlVec* out) {
  const float low = emitter->speedMin;
  const float range = emitter->speedMax - low;
  const float unit = RandomUnit();
  const uint32_t mode = emitter->velocityMode;
  const float speed = low + range * unit;
  switch (mode) {
    case kVelocityNone:
      out->x = 0.0f;
      out->y = 0.0f;
      out->z = 0.0f;
      break;
    case kVelocitySpray:
    case kVelocitySprayTurned:
      out->z = speed;
      out->x = 0.0f;
      out->y = 0.0f;
      SprayThroughMatrix(emitter, out);
      if (mode == kVelocitySprayTurned) {
        ml::mlVecRotateByRotMtx(out, &emitter->rot, out);
      }
      break;
    case kVelocitySprayFresh: {
      // Retail quirk: a second speed is drawn and the first one goes unused.
      const float freshLow = emitter->speedMin;
      const float freshRange = emitter->speedMax - freshLow;
      out->x = 0.0f;
      out->y = 0.0f;
      out->z = freshLow + freshRange * RandomUnit();
      SprayThroughMatrix(emitter, out);
      break;
    }
    case kVelocityFromCentre:
      SprayAwayFrom(emitter, start, emitter->centre, out);
      break;
    case kVelocityFromBase:
      SprayAwayFrom(emitter, start, emitter->basePos, out);
      break;
    default:
      break;
  }
  *out = (emitter->velocityOffset + *out) * emitter->sizeScale;
}
DETIP_NATIVE(sub_8221BBD0, fxNextGenEmitterGetInitialParticleVelocity);

// fxNextGenEmitter_meAddRandomBoxOffset(emitter, pos): pos moved by a random offset in the emitter's box, each axis in
// [-half, half]. The y axis adds its terms in another order than x and z, as the original does.
void fxNextGenEmitter_meAddRandomBoxOffset(const fxNextGenEmitter_s* emitter, ml::mlVec* pos) {
  const float halves[3] = {emitter->boxHalf.x, emitter->boxHalf.y, emitter->boxHalf.z};
  float* values[3] = {&pos->x, &pos->y, &pos->z};
  for (uint32_t axis = 0; axis < 3; ++axis) {
    const float half = halves[axis];
    const float low = -half;
    const float value = *values[axis];
    const float range = half - low;
    const float random = RandomUnit();
    if (axis == 1) {
      *values[axis] = low + range * random + value;
    } else {
      *values[axis] = value + range * random + low;
    }
  }
}
DETIP_NATIVE(sub_8221C0C0, fxNextGenEmitter_meAddRandomBoxOffset);

// meUpdatePrimitiveCentre(emitter, dt): the spawn centre for this tick. Attached to an avatar (whose word at +240 is
// 0) it follows the avatar's volume, a locator or a bone (the attach point and rotation taken from the avatar too)
// and adds the offset; otherwise it is the attach point plus the offset turned by the emission rotation. Then the
// centre's velocity (times the inherit share) is set from its move, or zeroed on the first ticks or a zero step.
void meUpdatePrimitiveCentre(fxNextGenEmitter_s* emitter, float dt) {
  ml::mlVec& centre = emitter->centre;
  const ml::mlVec old = centre;
  avatar::avatarInst_s* avatar = emitter->avatar;
  if (avatar != nullptr && avatar::avatarInstGetUnknownF0(avatar) == 0) {
    const uint32_t mode = emitter->attachMode;
    if (mode == kAttachVolume) {
      avatar::avatarPosGet(avatar, &emitter->basePos);
      avatar::avatarRotGetPYR(emitter->avatar, &emitter->rot);
      const int32_t shape = static_cast<int32_t>(emitter->shape);
      const uint32_t mask = emitter->attachVolumeMask;
      fxNextGenAvatarGetVolume(emitter->avatar, &emitter->shapeSize.x, &centre, mask, &emitter->attachVolumeCursor);
      if (shape == static_cast<int32_t>(kShapeXZEllipse) || shape == static_cast<int32_t>(kShapeEllipsoid)) {
        // A round shape: the volume's radius taken for all three sizes.
        const float size = emitter->shapeSize.x;
        emitter->shapeSize.y = size;
        emitter->shapeSize.z = size;
      }
      AddOffset(emitter);
    } else if (mode == kAttachLocator) {
      avatar::avatarPosGet(avatar, &emitter->basePos);
      avatar::avatarRotGetPYR(emitter->avatar, &emitter->rot);
      const uint32_t id = emitter->attachLocatorId;
      if (fxNextGenAvatarGetLocator(emitter->avatar, &centre, &emitter->rot, id, &emitter->attachLocatorCursor) == 0) {
        centre = emitter->basePos;
      }
      AddOffset(emitter);
    } else if (mode == kAttachBone) {
      avatar::avatarPosGet(avatar, &emitter->basePos);
      avatar::avatarRotGetPYR(emitter->avatar, &emitter->rot);
      const int32_t bone = emitter->attachBone;
      avatar::avatarInst_s* owner = emitter->avatar;
      if (owner != nullptr && bone != -1) {
        const uint32_t joint = static_cast<uint32_t>(bone) & 0xFFFF;
        avatar::avatarAnimJointGetPositionOffset(owner, joint, &kOrigin, &centre, 0);
        avatar::avatarAnimJointGetRotation(owner, joint, &emitter->rot, 0);
      } else {
        avatar::avatarPosGet(owner, &centre);
      }
      AddOffset(emitter);
    }
  } else {
    ml::mlVec turned;
    ml::mlVecRotateByRot(&turned, &emitter->emitRot, &emitter->offset);
    centre = emitter->basePos + turned;
  }
  ml::mlVec& velocity = emitter->velocity;
  if (dt == 0.0f || emitter->ticks < 2) {
    velocity = {};
  } else {
    const ml::mlVec delta = centre - old;
    velocity = delta;
    const float share = emitter->inherit / dt;
    velocity = delta * share;
  }
}
DETIP_NATIVE(sub_8221C1F0, meUpdatePrimitiveCentre);

// meCalculateParticleStartPos(emitter, out): a new particle's start position: a random point of the spawn shape
// (scaled by the emitter's size), moved by a random box offset when asked, put through the emitter's matrix, turned by
// its rotation when asked, and placed at the attach point.
void meCalculateParticleStartPos(fxNextGenEmitter_s* emitter, ml::mlVec* out) {
  const uint32_t shape = emitter->shape;
  const float scale = emitter->sizeScale;
  // The shape's size scaled by the emitter's (x and z for the flat shapes), and the shell flag.
  const auto flatSize = [&]() { return ml::mlV2_s{emitter->shapeSize.x * scale, emitter->shapeSize.z * scale}; };
  const auto solidSize = [&]() { return emitter->shapeSize * scale; };
  const auto shell = [&]() { return static_cast<int32_t>(emitter->flags & kEmitterShell); };
  const float* angles = emitter->shapeAngles;
  switch (shape) {
    case kShapeLine: {
      const float length = emitter->shapeSize.x * emitter->sizeScale;
      const float low = length * -0.5f;
      const float range = length * 0.5f - low;
      out->x = low + range * RandomUnit();
      out->z = 0.0f;
      out->y = 0.0f;
      break;
    }
    case kShapeXZEllipse: {
      const ml::mlV2_s size = flatSize();
      ml::mlRndVolumeXZEllipse(out, shell(), &size);
      break;
    }
    case kShapeXZFrame: {
      const ml::mlV2_s size = flatSize();
      ml::mlRndVolumeXZFrame(out, shell(), &size);
      break;
    }
    case kShapeCuboid: {
      const ml::mlVec size = solidSize();
      ml::mlRndVolumeCuboid(out, shell(), &size);
      break;
    }
    case kShapeEllipsoid: {
      const ml::mlVec size = solidSize();
      ml::mlRndVolumeEllipsoidPitchYawRange(out, shell(), &size, angles[0], angles[3], angles[1], angles[4]);
      break;
    }
    case kShapeXTube: {
      const ml::mlVec size = solidSize();
      ml::mlRndVolumeXTubePitchRange(out, shell(), &size, angles[0], angles[3]);
      break;
    }
    default:
      out->x = 0.0f;
      out->z = 0.0f;
      out->y = 0.0f;
      break;
  }
  if ((emitter->flags & kEmitterBoxOffset) != 0) {
    fxNextGenEmitter_meAddRandomBoxOffset(emitter, out);
  }
  const uint32_t flags = emitter->flags;
  TransformByEmitterMatrix(emitter, out);
  if ((flags & kEmitterRotateStart) != 0) {
    ml::mlVecRotateByRot(out, &emitter->rot, out);
  }
  *out += emitter->basePos;
}
DETIP_NATIVE(sub_8221C4E0, meCalculateParticleStartPos);

// meInitParticle(emitter, particle): a new particle placed (its previous position the same), given its velocity plus
// the centre's, and the emitter's rotation.
void meInitParticle(fxNextGenEmitter_s* emitter, fxNextGenParticle_s* particle) {
  fxNextGenDynamics_s& dynamics = particle->dynamics;
  ml::mlVec start;
  meCalculateParticleStartPos(emitter, &start);
  dynamics.pos = start;
  dynamics.prevPos = start;
  ml::mlVec velocity;
  fxNextGenEmitterGetInitialParticleVelocity(emitter, &start, &velocity);
  dynamics.velocity = velocity;
  const ml::mlVec centre = emitter->velocity;
  dynamics.velocity = centre + velocity;
  dynamics.rot = emitter->rot;
}
DETIP_NATIVE(sub_8221C828, meInitParticle);

// fxNextGenEmitterUpdateParticles(scene, emitter, dt): every live particle updated; one that dies goes back on the free
// list, the others grow the emitter's box (rebuilt from the attach point). On a particle's first hit one of the two
// hit sounds plays (an even chance, at most once in five ticks of the game; retail quirk: played without a place, the
// particle passed as its direction) and the hit effect is played there.
void fxNextGenEmitterUpdateParticles(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt) {
  uint32_t hit = 0;
  int32_t firstHit = 0;
  emitter->boxMin = emitter->basePos;
  emitter->boxMax = emitter->basePos;
  if (emitter->maxParticles <= 0) {
    return;
  }
  uint32_t index = 0;
  do {
    fxNextGenParticle_s* particle = EmitterParticle(emitter, static_cast<int32_t>(index));
    if (particle->state == kParticleAlive) {
      if (fxNextGenParticleUpdate(scene, particle, &hit, &firstHit, dt) == 0) {
        FreeParticle(emitter, particle);
      } else {
        const ml::mlVec& pos = particle->dynamics.pos;
        const float size = particle->dynamics.size;
        const ml::mlVec edge{size, size, size};
        emitter->boxMin = Min(emitter->boxMin, pos - edge);
        emitter->boxMax = Max(emitter->boxMax, pos + edge);
        if (hit != 0 && firstHit == 1) {
          const bool second = RandomUnit() < 0.5f;
          const char* cue = second ? emitter->hitCueB : emitter->hitCueA;
          if (cue[0] != 0 && app::appGetTickCount() - LastHitSoundTick() > kHitSoundTicks) {
            const uint32_t token = audio::audioCueIdGetToken(cue);
            scene::sceneSfxOneShotHash(scene, &token, nullptr, &particle->dynamics.pos, 1.0f);
            LastHitSoundTick() = app::appGetTickCount();
          }
          if (AidIsSet(emitter->hitFx)) {
            support::supportFxNextGenQuickPos(EmitterScene(emitter), emitter->hitFx, &particle->dynamics.pos);
          }
        }
      }
    }
    index = (index + 1) & 0xFFFF;
  } while (static_cast<int32_t>(index) < emitter->maxParticles);
}
DETIP_NATIVE(sub_8221C900, fxNextGenEmitterUpdateParticles);

// fxNextGenEmitterTickSecs(scene, emitter, dt): one tick of an emitter. Off screen it runs only every fifth call, by
// the calls' summed time. Its life runs down (then it stops and its looping sound is released), it faces the camera's
// direction or rebuilds its matrix when asked, works out how many particles are due (a burst, or by its period and
// timer) and spawns them spread along the centre's path since the last tick, turning its emission rotation and
// orientation as it goes, then updates its particles. A finished emitter stops its child and, when it deletes itself,
// returns 0 once it can be freed; otherwise 1.
uint32_t fxNextGenEmitterTickSecs(app::appScene_s* scene, fxNextGenEmitter_s* emitter, float dt) {
  if (emitter->offscreen != 0) {
    ++emitter->skipped;
    if (emitter->skipped < kOffscreenTicks) {
      return 1;
    }
  }
  const int32_t skipped = emitter->skipped;
  if (skipped > 1) {
    dt *= IntToFloat(skipped);
  }
  const float period = emitter->spawnPeriod;
  emitter->skipped = 0;
  if (!(period == kPeriodBurst)) {
    const float life = emitter->life;
    if (!(life == kPeriodStopped)) {
      if (life > 0.0f) {
        emitter->life = life - dt;
      } else {
        emitter->spawnPeriod = kPeriodStopped;
      }
    }
    if (emitter->spawnPeriod == kPeriodStopped) {
      scene::sceneSfx_s* units = app::appSceneGetSfx(scene);
      fxNextGenSfxUnit_s* unit = &emitter->sfxUnit;
      if (scene::sceneSfxUnitIsActiveOrPending(units, unit) != 0) {
        const uint32_t cue = emitter->sfxUnit.sfxRef;
        if (cue != 0) {
          const uint32_t token = audio::audioCueGetToken(cue);
          if (token != kNoToken && (audio::audioCueInfoFlag(token) & 0xFF) != 0) {
            scene::sceneSfxUnitRelease(units, unit);
          }
        }
      }
    }
  }
  if ((emitter->flags & kEmitterFaceCamera) != 0) {
    ml::mlVecGetPitchYaw(&cam::camMainGetWorkspace()->dirVec, &emitter->rot.p, &emitter->rot.y);
    const float pitch = emitter->rot.p;
    const float yaw = emitter->rot.y;
    emitter->matrixDirty = 1;
    emitter->rot.r = 0.0f;
    emitter->orient = {pitch, yaw, 0.0f};
  }
  if (emitter->matrixDirty != 0) {
    ml::mlMtxRotationPYR(&emitter->matrix, &emitter->orient);
    emitter->matrixDirty = 0;
  }
  ml::mlVec& base = emitter->basePos;
  emitter->sfxUnit.position = base;

  // The emission rotation turned, and the orientation when the emitter spins, by `step` seconds.
  const auto turn = [&](float step) {
    const uint32_t flags = emitter->flags;
    const float rx = emitter->emitRot.p;
    const float ry = emitter->emitRot.y;
    const float rz = emitter->emitRot.r;
    emitter->emitRot.p = rx + emitter->emitRotRate.p * step;
    emitter->emitRot.y = ry + emitter->emitRotRate.y * step;
    emitter->emitRot.r = rz + emitter->emitRotRate.r * step;
    if ((flags & kEmitterSpins) != 0) {
      const float ox = emitter->orient.p;
      emitter->matrixDirty = 1;
      const float oy = emitter->orient.y;
      const float oz = emitter->orient.r;
      emitter->orient.p = ox + emitter->orientRate.p * step;
      emitter->orient.y = oy + emitter->orientRate.y * step;
      emitter->orient.r = oz + emitter->orientRate.r * step;
    }
  };

  const uint32_t ticks = emitter->ticks;
  if (ticks == 0) {
    emitter->ticks = ticks + 1;
    meUpdatePrimitiveCentre(emitter, dt);
  } else {
    const float rate = emitter->spawnPeriod;
    uint64_t due = 0;
    if (!(rate == kPeriodStopped) && !(rate == kPeriodSpecial)) {
      if (rate == kPeriodBurst) {
        if (emitter->burstPending != 0) {
          due = 1;
          emitter->burstPending = 0;
        } else {
          const int64_t room = emitter->maxParticles;
          const int64_t live = static_cast<int16_t>(emitter->liveCount);
          due = static_cast<uint64_t>(room - live);
        }
      } else {
        if (!(emitter->timer > 0.0f)) {
          float timer;
          do {
            ++due;
            timer = rate + emitter->timer;
            emitter->timer = timer;
          } while (!(timer > 0.0f));
        }
        emitter->timer -= dt;
      }
    }
    // Retail quirk: the count converts as an unsigned word, so a burst with more live particles than room is huge.
    const float count = IntToFloat(static_cast<int64_t>(due & 0xFFFFFFFFu));
    if (rate == kPeriodBurst && !(emitter->life == kPeriodStopped)) {
      emitter->spawnPeriod = kPeriodStopped;
    }
    bool centreEachSpawn = false;
    if (emitter->avatar != nullptr && static_cast<int32_t>(emitter->attachMode) == static_cast<int32_t>(kAttachVolume)) {
      centreEachSpawn = true;
    } else {
      meUpdatePrimitiveCentre(emitter, dt);
    }
    if (count == 0.0f) {
      turn(dt);
    } else {
      const ml::mlVec saved = base;
      const float step = dt / count;
      if (count > 0.0f) {
        const float share = 1.0f / count;
        float spawned = 0.0f;
        int32_t index = 0;
        while (spawned < count) {
          const float along = share * spawned;
          const float t = along > 1.0f ? 1.0f : std::max(0.0f, along);
          if (centreEachSpawn) {
            meUpdatePrimitiveCentre(emitter, dt);
          }
          // The attach point moved along the centre's path from last tick's.
          const float rest = 1.0f - t;
          base.x = emitter->prevCentre.x * rest + emitter->centre.x * t;
          base.y = rest * emitter->prevCentre.y + t * emitter->centre.y;
          const float prevZ = emitter->prevCentre.z;
          base.z = prevZ * rest + emitter->centre.z * t;
          turn(step);
          bool spawn = true;
          if (emitter->offscreen != 0) {
            // Off screen only about half the particles are spawned.
            spawn = !(RandomUnit() > 0.5f);
          }
          if (spawn) {
            fxNextGenEmitterSpawnParticle(scene, emitter, spawned * step);
          }
          ++index;
          spawned = IntToFloat(index);
        }
      }
      base = saved;
    }
  }
  fxNextGenEmitterUpdateParticles(scene, emitter, dt);
  const int32_t killed = emitter->killed;
  const int32_t room = emitter->maxParticles;
  bool finished = killed == room;
  if (!finished) {
    finished = emitter->spawnPeriod == kPeriodStopped && static_cast<int16_t>(emitter->liveCount) - killed == 0;
  }
  if (finished) {
    const int32_t child = emitter->childSlot;
    if (child != kNoSlot) {
      fxNextGenEmitter_s* other = EmitterInSlot(emitter->workspace, child);
      const uint32_t flags = other->flags;
      other->spawnPeriod = kPeriodStopped;
      other->flags = flags | kEmitterDeleteWhenDone;
      emitter->childSlot = kNoSlot;
    }
    if ((emitter->flags & kEmitterDeleteWhenDone) != 0 && meEmitterCanBeFreed(emitter) != 0) {
      return 0;
    }
  }
  emitter->offscreen = 1;
  emitter->prevCentre = emitter->centre;
  return 1;
}
DETIP_NATIVE(sub_8221CD30, fxNextGenEmitterTickSecs);

// fxNextGenParticleReset(particle): a particle's state cleared for reuse: white and opaque, size 1, no fades, no
// frame animation, its dynamics zeroed with restitution, spin keep and size 1 and a hit test on its first tick, and
// its scale drawn from the emitter's scale and variance. The fade's flags and countdown are kept.
void fxNextGenParticleReset(fxNextGenParticle_s* particle) {
  fxNextGenFade_s& fade = particle->fade;
  for (uint32_t channel = 0; channel < 4; ++channel) {
    fade.current[channel] = kFull;
  }
  fade.current[4] = 0.0f;
  for (uint32_t channel = 0; channel < 4; ++channel) {
    fade.target[channel] = kFull;
  }
  fade.target[4] = 0.0f;
  for (float& rate : fade.rate) {
    rate = 0.0f;
  }
  particle->hits = 0;
  particle->flags = 0;
  particle->sizeRate = 0.0f;
  particle->rangeLow = kPeriodStopped;
  particle->rangeHigh = kPeriodStopped;
  particle->rangePick = kPeriodStopped;
  particle->age = 0.0f;
  particle->sizeTarget = 1.0f;
  particle->frameAnim.flags = 0;
  particle->frameAnim.min = 0.0f;
  particle->frameAnim.max = 0.0f;
  particle->frameAnim.rate = 0.0f;
  particle->frameAnim.value = 0.0f;
  particle->wibble.rate = kOrigin;
  particle->wibble.phase = kOrigin;
  particle->wibble.base = kOrigin;
  particle->wibble.range = kOrigin;
  particle->wibble.value = kOrigin;
  particle->wibble.modPiTicks = 0;
  for (ml::mlFloatPingPong_s* axis : {&particle->rock.x, &particle->rock.y, &particle->rock.z}) {
    axis->min = 0.0f;
    axis->flags = 0;
    axis->max = 0.0f;
    axis->rate = 0.0f;
    axis->value = 0.0f;
  }
  gl::glMemClear1(&particle->dynamics, 0, sizeof(fxNextGenDynamics_s));
  particle->dynamics.restitution = 1.0f;
  particle->dynamics.spinKeep = 1.0f;
  particle->dynamics.misses = 1;
  particle->dynamics.size = 1.0f;
  particle->dynamics.hitCountdown = 1;
  const fxNextGenEmitter_s* emitter = particle->emitter;
  const float variance = emitter->scaleVariance;
  const float low = 1.0f - variance;
  const float high = variance + 1.0f;
  const float range = high - low;
  const float scale = low + range * RandomUnit();
  particle->scale = scale * particle->emitter->scaleBase;
}
DETIP_NATIVE(sub_8221D3F8, fxNextGenParticleReset);

}  // namespace detip::native::fx
