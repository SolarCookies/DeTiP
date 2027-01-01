// cam_shake, native: camera shakes: swings that decay, or follow an envelope, added to the rotation of the cameras of
// their owner, weaker with the distance for a local shake.
//
// camShake_Serialise and camShakeWorkspace_Serialise are not native: serialisers walk a guest stream.

#include <algorithm>
#include <cmath>
#include <cstring>

#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/cam/cam_pending.h"
#include "game/ds/ds_serialise.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "ml/ml_interp.h"
#include "ml/ml_rotate.h"
#include "ml/ml_scalar.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::cam {

namespace {

constexpr float kMinPower = 0.001f;  // 0x8204A4A0: a decaying shake weaker than this ends

// The shake a list node is: the node is the shake's first field.
camShake_s* ShakeOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<camShake_s*>(node);
}

// The shake taken off the list (its next node as the caller read it) and freed.
void FreeShake(camShake_s* shake, ds::dsLinkedListNode_s* next) {
  ds::dsLinkedListNode_s* prev = shake->listNode.prevPtr;
  if (prev != nullptr) {
    prev->nextPtr = next;
  }
  ds::dsLinkedListNode_s* following = shake->listNode.nextPtr;
  if (following != nullptr) {
    following->prevPtr = shake->listNode.prevPtr;
  }
  shake->listNode.prevPtr = nullptr;
  shake->listNode.nextPtr = nullptr;
  gl::glMemFree(shake);
}

}  // namespace

// camShakeGetWorkspace(): the shakes, made cleared on first use.
camShakeWorkspace_s* camShakeGetWorkspace() {
  static camShakeWorkspace_s* const workspace = New<camShakeWorkspace_s>();
  return workspace;
}

// camShakeReset(): every shake freed.
void camShakeReset() {
  camShakeWorkspace_s* ws = camShakeGetWorkspace();
  for (ds::dsLinkedListNode_s* node = ws->sentinel.nextPtr; node != nullptr; node = ws->sentinel.nextPtr) {
    camShake_s* shake = ShakeOfNode(node);
    FreeShake(shake, shake->listNode.nextPtr);
  }
}
DETIP_NATIVE(sub_821F21E0, camShakeReset);

// camShakeTick(): every shake advanced by the scene's step (none while it is paused): a starting shake takes its sign
// from its power; a decaying one swings, decaying every other swing (by its decay squared, or back along its clock),
// and ends once weaker than 0.001; an enveloped one follows its envelope and ends at the end of its clock.
// Frame rate fix: the original swings, and decays, every frame, so above 30 fps a shake was faster and over sooner. A
// swing comes with a console frame here; the clocks run every frame as before.
void camShakeTick() {
  const app::appScene_s* scene = app::appSceneGetActiveScene();
  if (scene == nullptr) {
    return;
  }
  const float step = app::appSceneGetPauseSecs(scene) > 0.0f ? 0.0f : app::appSceneGetTickSecs(scene) * app::appGetTimeScale();
  const bool swings = frame_rate::ConsoleFrameDue();
  ds::dsLinkedListNode_s* node = camShakeGetWorkspace()->sentinel.nextPtr;
  while (node != nullptr) {
    camShake_s* shake = ShakeOfNode(node);
    ds::dsLinkedListNode_s* next = shake->listNode.nextPtr;
    switch (shake->mode) {
      case 1:
      case 2:
        shake->sign = shake->power < 0.0f ? -1.0f : 1.0f;
        shake->mode = shake->mode == 1 ? 3 : 4;
        shake->decayToggle = 0;
        break;
      case 3: {
        const float time = shake->time;
        const uint8_t toggle = shake->decayToggle;
        if (!(time == 0.0f)) {
          const float left = time - step;
          shake->time = std::max(left, 0.0f);
          if (swings && toggle != 0) {
            shake->power = ml::mlMap(shake->time, shake->clock, 0.0f, shake->min, shake->max);
          }
        } else if (swings && toggle != 0) {
          const float decay = shake->decay;
          shake->power *= decay * decay;
        }
        if (swings) {
          shake->sign = -shake->sign;
          shake->decayToggle = static_cast<uint8_t>(toggle ^ 1);
        }
        if (!(shake->decay == 1.0f) && std::fabs(shake->power) < kMinPower) {
          FreeShake(shake, next);
        }
        break;
      }
      case 4: {
        const float clock = shake->clock;
        const float time = shake->time;
        if (!(time < clock)) {
          FreeShake(shake, next);
          break;
        }
        const float advanced = time + step;
        shake->time = std::min(clock, advanced);
        // The envelope's keys are laid out as the interpolation table's (key, value).
        const float value = ml::mlInterpTable(shake->time / clock, reinterpret_cast<const ml::mlInterpKey_s*>(shake->env), static_cast<int32_t>(shake->noKeys), 1);
        shake->power = value * shake->max;
        if (swings) {
          shake->sign = -shake->sign;
        }
        break;
      }
      default:
        break;
    }
    node = next;
  }
}
DETIP_NATIVE(sub_821F2268, camShakeTick);

// camShakeUpdateCam(pos, rot): the shakes of the viewed scene added to a camera's rotation (or height), each by its
// power, signed while it swings, and weaker with the distance for a local shake. Nothing while shakes are suppressed.
void camShakeUpdateCam(ml::mlVec* pos, ml::mlRot_s* rot) {
  camShakeWorkspace_s* ws = camShakeGetWorkspace();
  if (ws->supressCamShake != 0) {
    return;
  }
  const ml::mlVec place = *pos;
  const void* owner = app::appSceneGetViewedScene();
  for (ds::dsLinkedListNode_s* node = ws->sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    const camShake_s* shake = ShakeOfNode(node);
    if (owner != shake->owner.get()) {
      continue;
    }
    float strength;
    if (shake->local != 0) {
      const float outer = shake->radius[1];
      const float inner = shake->radius[0];
      if (outer == inner) {
        strength = 0.0f;
      } else {
        const float distance = Distance(place, shake->source);
        strength = 1.0f - (distance - inner) / (outer - inner);
        if (strength < 0.0f) {
          strength = 0.0f;
        } else if (strength > 1.0f) {
          strength = 1.0f;
        }
      }
      strength = std::max(shake->minDelta, strength);
      if (strength == 0.0f) {
        continue;
      }
    } else {
      strength = 1.0f;
    }
    float amount;
    switch (shake->mode) {
      case 1:
      case 2:
        amount = shake->power * strength;
        break;
      case 3:
      case 4:
        amount = (shake->sign * shake->power) * strength;
        break;
      default:
        continue;
    }
    meRotAdd(shake->dir, pos, rot, amount);
  }
}
DETIP_NATIVE(sub_821F24D8, camShakeUpdateCam);

// camShakeExecAsset(owner, aid, pos): a shake started from a shake asset (its camShakeDb_s: direction, power, decay,
// and the radii of a local one, local only with a position and an outer radius). Returns the shake, or null without
// the asset.
camShake_s* camShakeExecAsset(void* owner, const uint8_t* aid, const ml::mlVec* pos) {
  if (aid == nullptr) {
    return nullptr;
  }
  uint64_t id;
  std::memcpy(&id, aid, sizeof(id));
  if (id == 0) {
    return nullptr;
  }
  const camShakeDb_s* asset = static_cast<const camShakeDb_s*>(asset::assetManOpen_821D1CD0(aid));
  if (asset == nullptr) {
    return nullptr;
  }
  camShake_s* shake;
  if (pos != nullptr && asset->radiusOuter > 0.0f) {
    const float decay = asset->decay;
    const float power = asset->power;
    shake = camShakeAlloc(owner, static_cast<uint32_t>(asset->direction));
    shake->power = power;
    shake->decay = decay;
    shake->source = *pos;
    shake->local = 1;
    shake->radius[0] = asset->radiusInner;
    shake->radius[1] = asset->radiusOuter;
  } else {
    const float decay = asset->decay;
    const float power = asset->power;
    shake = camShakeAlloc(owner, static_cast<uint32_t>(asset->direction));
    shake->power = power;
    shake->decay = decay;
  }
  asset::assetManCloseData(asset);
  return shake;
}
DETIP_NATIVE(sub_821F2668, camShakeExecAsset);

// camShakeAlloc(owner, dir): a new cleared shake, linked after the node the sentinel's prevPtr walk ends on, starting
// (mode 1) about the axis dir.
camShake_s* camShakeAlloc(void* owner, uint32_t dir) {
  camShake_s* shake = static_cast<camShake_s*>(gl::glMemAlloc(sizeof(camShake_s)));
  gl::glMemClear1(shake, 0, sizeof(camShake_s));
  ds::dsLinkedListNode_s* last = &camShakeGetWorkspace()->sentinel;
  while (last->prevPtr != nullptr) {
    last = last->prevPtr;
  }
  ds::dsLinkedListNode_s* after = last->nextPtr;
  last->nextPtr = &shake->listNode;
  shake->listNode.prevPtr = last;
  shake->listNode.nextPtr = after;
  if (after != nullptr) {
    after->prevPtr = &shake->listNode;
  }
  shake->owner = owner;
  shake->dir = static_cast<uint8_t>(dir);
  shake->mode = 1;
  shake->decayToggle = 0;
  return shake;
}
DETIP_NATIVE(sub_821F2770, camShakeAlloc);

// meRotAdd(dir, pos, rot, amount): amount added along an axis turned by the rotation rot (dir 0 y, 1 x, 2 z), or to
// the height for dir 3.
void meRotAdd(uint32_t dir, ml::mlVec* pos, const ml::mlRot_s* rot, float amount) {
  if (dir > 3) {
    return;
  }
  if (dir == 3) {
    pos->y += amount;
    return;
  }
  ml::mlVec offset = {0.0f, 0.0f, 0.0f};
  if (dir == 0) {
    offset.y = amount;
  } else if (dir == 1) {
    offset.x = amount;
  } else {
    offset.z = amount;
  }
  ml::mlVecRotateByRot(&offset, rot, &offset);
  *pos += offset;
}
DETIP_NATIVE(sub_821F2808, meRotAdd);

// camShake_Serialise(stream, shake): the list node, the source, the shape of the shake, its envelope and its state.
// The original writes the last five fields with serialiseStreamWriteIntX and serialiseStreamWriteByteX inlined, which
// make the same nodes. Returns 1.
int32_t camShake_Serialise(serialise::serialiseStream_s* stream, camShake_s* shake) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camShake_s));
  RWStructure(stream, &shake->listNode, "listNode", kListNodeNodeType, 1, ds::dsLinkedListNode_Serialise);
  RWStructure(stream, &shake->source, "source", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (float& radius : shake->radius) {
    RWFloat(stream, &radius, "radius");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWFloat(stream, &shake->minDelta, "minDelta");
  RWFloat(stream, &shake->clock, "clock");
  RWFloat(stream, &shake->decay, "decay");
  RWFloat(stream, &shake->max, "max");
  RWFloat(stream, &shake->min, "min");
  RWFloat(stream, &shake->power, "power");
  RWFloat(stream, &shake->sign, "sign");
  RWFloat(stream, &shake->time, "time");
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (ml::mlEnvelope_s& env : shake->env) {
    RWStructure(stream, &env, "env", kEnvelopeNodeType, 1, ml::mlEnvelope_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWInt(stream, &shake->noKeys, "noKeys");
  RWByte(stream, &shake->mode, "mode");
  RWByte(stream, &shake->dir, "dir");
  RWByte(stream, &shake->local, "local");
  RWByte(stream, &shake->decayToggle, "decayToggle");
  return 1;
}
DETIP_NATIVE(sub_821F29A0, camShake_Serialise);

// camShakeWorkspace_Serialise(stream, ws): the shake list's sentinel and the suppression flag. Returns 1.
int32_t camShakeWorkspace_Serialise(serialise::serialiseStream_s* stream, camShakeWorkspace_s* ws) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(camShakeWorkspace_s));
  RWStructure(stream, &ws->sentinel, "sentinel", kListNodeNodeType, 1, ds::dsLinkedListNode_Serialise);
  RWInt(stream, &ws->supressCamShake, "supressCamShake");
  return 1;
}
DETIP_NATIVE(sub_821F3228, camShakeWorkspace_Serialise);

}  // namespace detip::native::cam
