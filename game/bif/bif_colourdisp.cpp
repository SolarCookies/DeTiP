// bif_colourdisp, native: a part's colour displacement: its model blended from one displacement target to another, for
// a reason (the stage of the plant) or by its watermeter's level.
//
// The spec (bifColourDispSpec_s) is an
// asset record: a flower head's stats hold one at +840.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"
#include "game/bif/bif_serialise.h"
#include "game/serialise/serialise.h"

namespace detip::native::bif {

namespace {

// The reasons colour displacement starts between when it is set up in place.
constexpr uint32_t kInitOrigin = 4;
constexpr uint32_t kInitTarget = 3;

// The owner's model shown at blend between the origin's and the target's displacement, when it has a model.
void SetModelDisplacement(const bifColourDisp_s* disp, float blend) {
  model::modelInst_s* model = avatar::avatarInstGetModel(disp->owner);
  if (model == nullptr) {
    return;
  }
  const uint32_t origin = disp->spec.reasons[disp->originReason].displacement & 0xFFu;
  const uint32_t target = disp->spec.reasons[disp->targetReason].displacement & 0xFFu;
  gl::glModelSetColourDisplacementInBaseTargetFormat(model, origin, target, blend);
}

// The blend timer counted down, and the blend it leaves towards the target (1 when the blend is over or takes no time).
float TickBlend(bifColourDisp_s* disp) {
  if (WordIsSet(disp->blendTimer)) {
    disp->blendTimer = CountDown(disp->blendTimer, TickTime(disp->owner));
  }
  disp->blendTimer = std::max(0.0f, disp->blendTimer);
  if (disp->blendTimer == 0.0f) {
    return 1.0f;
  }
  const float blendTime = disp->spec.reasons[disp->targetReason].blendTime;
  if (blendTime == 0.0f) {
    return 1.0f;
  }
  const float blend = (disp->blendTimer - blendTime) / -blendTime;
  if (blend > 1.0f) {
    return 1.0f;
  }
  return std::max(0.0f, blend);
}

// A change of target to reason, from the current target, unless it is the target already. The blend is full.
void SetTarget(bifColourDisp_s* disp, uint32_t reason, float* blend) {
  *blend = 1.0f;
  const uint32_t target = disp->targetReason;
  if (target == reason) {
    return;
  }
  disp->originReason = target;
  disp->targetReason = reason;
  disp->blendTimer = 0.0f;
}

// Between two levels: a blend that runs between reasons a and b (sub_822B2148, the original's shared tail): a blend
// that is over starts again from whichever of the two is the target, one still running is counted down. The blend is
// how far the timer is through the watermeter blend time.
void BlendBetween(bifColourDisp_s* disp, uint32_t a, uint32_t b, float* blend) {
  if (!(disp->blendTimer > 0.0f)) {
    const uint32_t target = disp->targetReason;
    disp->blendTimer = disp->spec.watermeterBlendTime;
    if (target == b) {
      disp->originReason = b;
      disp->targetReason = a;
    } else if (target == a) {
      disp->originReason = a;
      disp->targetReason = b;
    }
  } else if (WordIsSet(disp->blendTimer)) {
    disp->blendTimer = CountDown(disp->blendTimer, TickTime(disp->owner));
  }
  const float blendTime = disp->spec.watermeterBlendTime;
  if (blendTime == 0.0f) {
    *blend = 1.0f;
    return;
  }
  const float fraction = disp->blendTimer / blendTime;
  if (fraction > 1.0f) {
    *blend = 1.0f;
    return;
  }
  *blend = std::max(0.0f, fraction);
}

// A colour displacement in place: its owner and spec, from origin to target, the blend over and shown.
void Setup(bifColourDisp_s* disp, avatar::avatarInst_s* owner, const bifColourDispSpec_s* spec, uint32_t origin, uint32_t target) {
  disp->owner = owner;
  disp->spec = *spec;
  disp->originReason = origin;
  disp->targetReason = target;
  disp->blendTimer = 0.0f;
  SetModelDisplacement(disp, 1.0f);
}

}  // namespace

// bifColourDispCreate(owner, spec, origin, target): a new colour displacement of owner's model, from origin's target to
// target's, the blend over.
bifColourDisp_s* bifColourDispCreate(avatar::avatarInst_s* owner, const bifColourDispSpec_s* spec, uint32_t origin, uint32_t target) {
  bifColourDisp_s* disp = static_cast<bifColourDisp_s*>(gl::glMemAlloc(sizeof(bifColourDisp_s)));
  Setup(disp, owner, spec, origin, target);
  return disp;
}
DETIP_NATIVE(sub_822B1C88, bifColourDispCreate);

// bifColourDispInit(disp, owner, spec) (name proposed): a colour displacement in place, from reason 4 to reason 3, the
// blend over.
void bifColourDispInit(bifColourDisp_s* disp, avatar::avatarInst_s* owner, const bifColourDispSpec_s* spec) {
  Setup(disp, owner, spec, kInitOrigin, kInitTarget);
}
DETIP_NATIVE(sub_822B1D48, bifColourDispInit);

// bifColourDispSpecOf(stats): a stats record's colour displacement as the spec a part keeps: each reason's
// displacement and blend time, and the blend time of a change the watermeter makes.
bifColourDispSpec_s bifColourDispSpecOf(const stats::bifColourDispStats_s& stats) {
  bifColourDispSpec_s spec{};
  for (size_t i = 0; i < std::size(spec.reasons); ++i) {
    spec.reasons[i].displacement = static_cast<uint32_t>(stats.reasonArray[i].displacementId);
    spec.reasons[i].blendTime = stats.reasonArray[i].blendDuration;
  }
  spec.watermeterBlendTime = stats.warningTimer;
  return spec;
}

// bifColourDispCreate(owner, stats, origin, target), bifColourDispInit(disp, owner, stats): the same, from a stats
// record's colour displacement (the part copies the spec, so the one made here lives only for the call).
bifColourDisp_s* bifColourDispCreate(avatar::avatarInst_s* owner, const stats::bifColourDispStats_s& stats, uint32_t origin, uint32_t target) {
  const bifColourDispSpec_s spec = bifColourDispSpecOf(stats);
  return bifColourDispCreate(owner, &spec, origin, target);
}

void bifColourDispInit(bifColourDisp_s* disp, avatar::avatarInst_s* owner, const stats::bifColourDispStats_s& stats) {
  const bifColourDispSpec_s spec = bifColourDispSpecOf(stats);
  bifColourDispInit(disp, owner, &spec);
}

// bifColourDispTick(disp): the blend moved on by the owner's tick and shown.
void bifColourDispTick(bifColourDisp_s* disp) {
  SetModelDisplacement(disp, TickBlend(disp));
}
DETIP_NATIVE(sub_822B1DF0, bifColourDispTick);

// bifColourDispTickBasedOnWatermeter(disp, watermeter, mode): in modes 4 and 5 the blend moves on as bifColourDispTick;
// otherwise the watermeter's level picks the target. Either way the blend is shown.
void bifColourDispTickBasedOnWatermeter(bifColourDisp_s* disp, const bifWatermeter_s* watermeter, int32_t mode) {
  float blend = 0.0f;
  float shown;
  if (mode < kLifespanDieing || mode > kLifespanExcludedSurface) {
    meTickBasedOnWatermeter(disp, watermeter, &blend);
    shown = blend;
  } else {
    shown = TickBlend(disp);
  }
  SetModelDisplacement(disp, shown);
}
DETIP_NATIVE(sub_822B1EC0, bifColourDispTickBasedOnWatermeter);

// meTickBasedOnWatermeter(disp, watermeter, blend): the target for the watermeter's level. Its minimum and seven levels
// make bands: inside a band the target is fixed (2, 0, 3, 1 or 2 from the bottom up), and between two bands the
// displacement blends between their reasons.
void meTickBasedOnWatermeter(bifColourDisp_s* disp, const bifWatermeter_s* watermeter, float* blend) {
  const bifWatermeterSpec_s& spec = watermeter->spec;
  const float level = watermeter->level;
  const float l0 = spec.minLevel;
  const float l1 = spec.levels[0];
  const float l2 = spec.levels[1];
  const float l3 = spec.levels[2];
  const float l4 = spec.levels[3];
  const float l5 = spec.levels[4];
  const float l6 = spec.levels[5];
  const float l7 = spec.levels[6];
  if (!(level > l0)) {
    SetTarget(disp, 2, blend);
    return;
  }
  if (level > l0 && !(level > l1)) {
    BlendBetween(disp, 2, 0, blend);
    return;
  }
  if (level > l1 && !(level > l2)) {
    SetTarget(disp, 0, blend);
    return;
  }
  if (level > l2 && !(level > l3)) {
    BlendBetween(disp, 0, 3, blend);
    return;
  }
  if (!(level < l3) && level < l4) {
    SetTarget(disp, 3, blend);
    return;
  }
  if (!(level < l4) && level < l5) {
    BlendBetween(disp, 3, 1, blend);
    return;
  }
  if (!(level < l5) && level < l6) {
    SetTarget(disp, 1, blend);
    return;
  }
  if (!(level < l6) && level < l7) {
    BlendBetween(disp, 1, 2, blend);
    return;
  }
  if (level < l7) {
    return;
  }
  SetTarget(disp, 2, blend);
}
DETIP_NATIVE(sub_822B1FD0, meTickBasedOnWatermeter);

// bifColourDisp_Serialise(stream, disp): a colour displacement (68 bytes): blendTimer, and originReason and
// targetReason (their results not kept). Always 1.
int32_t bifColourDisp_Serialise(serialise::serialiseStream_s* stream, bifColourDisp_s* disp) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(bifColourDisp_s)));
  RWFloat(stream, &disp->blendTimer, "blendTimer");
  RWIntLeaveSuccess(stream, &disp->originReason, "originReason");
  RWIntLeaveSuccess(stream, &disp->targetReason, "targetReason");
  return 1;
}
DETIP_NATIVE(sub_822B2200, bifColourDisp_Serialise);

}  // namespace detip::native::bif
