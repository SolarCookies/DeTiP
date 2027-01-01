// avatar_deflect_test, native: whether an avatar pushes another off: its volume list (poles and boxes) tested against
// the other's pole and its prims, and the summed push sent to the avatar as message 19.

#include <bit>
#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/avatar/avatar_support.h"
#include "game/cheats/cheats_movement.h"
#include "game/db/db.h"
#include "game/obj/obj.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

constexpr float kEpsilon = std::bit_cast<float>(0x3727C5ACu);    // 0x821613DC, 1e-5: a pole this close to the unit's axis is pushed out sideways
constexpr float kNudge = std::bit_cast<float>(0x3C23D70Au);      // 0x820E62A4, 0.01

constexpr uint32_t kMsgDeflected = 19;
constexpr int32_t kTagPlayerToy = 403;
constexpr int32_t kTagDeflectingA = 41;
constexpr int32_t kTagDeflectingB = 101;
constexpr int32_t kStrategyPassesToys = 1222;
constexpr int32_t kJuiceSleeping = 6;
constexpr int32_t kClassPinata = 37;

// The body bytes the test reads of the other avatar: set while it sleeps on a sleeping pinata's terms, and while it
// holds a pinata.
constexpr uint32_t kBodyIgnoresSleeper = 1092;
constexpr uint32_t kBodyHolding = 1096;

// The cull cylinder: kind 4 (a cylinder), its size 32 and valid.
constexpr uint8_t kPrimCylinderSize = 32;

// The kinds a client still tests against its own players (16 to 42, by the original's jump table).
bool ClientTestsKind(uint32_t kind) {
  switch (kind) {
    case 16:
    case 17:
    case 21:
    case 25:
    case 28:
    case 35:
    case 36:
    case 42:
      return true;
    default:
      return false;
  }
}

// Whether the other avatar may be pushed by this one at all: its model has volumes, a client leaves most of its players
// alone, the avatar has a surface mask and does not ignore the other, a sleeping pinata and a pinata held by the other
// are left alone, and the avatar's priority is not below the other's. On a tie the original lets the avatar at the
// higher guest address push; natively the one made later does (avatarInstCreationOrder), as host addresses differ from
// run to run and a replay would push the other way.
bool MayDeflect(const avatarInst_s* avatar, const avatarInst_s* other) {
  const db::dbModel_s* model = avatar->_model.model;
  if (model == nullptr || db::dbModelGetVolumeList(model) == nullptr) {
    return false;
  }
  if (live::liveSessionInstIsClient(0) != 0) {
    const int32_t kind = static_cast<int32_t>(other->_pinata.tagClass);
    if ((kind == 0 || kind == 2) && !ClientTestsKind(avatar->_pinata.tagClass)) {
      return false;
    }
  }
  if (avatar->_deflect.surfaceMask == 0) {
    return false;
  }
  const ds::dsList_s* ignore = avatar->_deflect.ignoreList;
  if (ignore != nullptr) {
    for (const uint8_t* entry = ignore->base; entry < ignore->top.get(); entry += sizeof(Ptr<avatarInst_s>)) {
      if (reinterpret_cast<const Ptr<avatarInst_s>*>(entry)->get() == other) {
        return false;
      }
    }
  }
  const void* juice = avatar->_teamData;
  if (juice != nullptr && avatarTeamDataGetState(juice) == kJuiceSleeping && avatarInstGetBodyByte(other, kBodyIgnoresSleeper) != 0) {
    return false;
  }
  if (avatarInstGetBodyByte(other, kBodyHolding) != 0 && obj::objInstIsDerivedFrom(&avatar->objectInstance, kClassPinata) != 0) {
    return false;
  }
  const int32_t priority = static_cast<int32_t>(avatar->_deflect.priority);
  const int32_t otherPriority = static_cast<int32_t>(other->_deflect.priority);
  if (other->_pinata.tag == kTagPlayerToy) {
    const int32_t tag = avatar->_pinata.tag;
    if ((tag == kTagDeflectingA || tag == kTagDeflectingB) && avatarInstGetStrategyId(avatar) == kStrategyPassesToys) {
      return true;
    }
  }
  if (priority < otherPriority) {
    return false;
  }
  return priority != otherPriority || avatarInstCreationOrder(avatar) >= avatarInstCreationOrder(other);
}

}  // namespace

// _avatarDeflectTest(avatar, other, hit, unused, vecs, pole, prims, count, push, boxHit): the other avatar (as its pole
// and its count prims, each with a vector) tested against each of the avatar's volumes in its surface mask, after a
// cull test of the two cylinders. A box sums the push of every prim it hits (and sets *boxHit), a pole the first prim it
// hits once the poles overlap. When any volume pushed, *push gets the sum and the avatar is told with message 19 (the
// other, the push, the hit's normal and the last volume's switch id); 1 unless a handler answered it.
int32_t _avatarDeflectTest(avatarInst_s* avatar, avatarInst_s* other, scene::sceneObjDeflectWorkspace_s* hit, uint32_t unused, const mlVec* vecs, const prim::PrimCylinder_s* pole, const prim::PrimCylinder_s* prims, int32_t count, mlVec* push, uint32_t* boxHit) {
  *boxHit = 0;
  if (cheats::cheatsFenceLetsThrough(avatar)) {  // native only: the cheat Walk Through Walls (game/cheats)
    return 0;
  }
  if (!MayDeflect(avatar, other)) {
    return 0;
  }
  mlVec boxOut;
  mlVec poleOut;
  mlVec sum{};

  // The avatar's cylinder for the cull test: its base, and its height and radius scaled.
  const avatarExtentCylinder_s& cylinder = avatar->_extent.animatedCylinder;
  prim::PrimCylinder_s cull;
  cull.head.type = prim::kPrimTypeCylinder;
  cull.head.size = kPrimCylinderSize;
  cull.head.valid = 1;
  cull.base = cylinder.base;
  cull.radius = std::fabs(cylinder.radius * avatar->scale.z);
  cull.axis.x = 0.0f;
  cull.axis.y = std::fabs((cylinder.above - cylinder.below) * avatar->scale.y);
  cull.axis.z = 0.0f;
  if (scene::sceneObjDeflectCylindersApart(&cull, pole) != 0) {
    return 0;
  }
  const avatarVolumeListUnit_s* unit = reinterpret_cast<const avatarVolumeListUnit_s*>(avatar->_volume.volumeList.base.get());
  const avatarVolumeListUnit_s* end = reinterpret_cast<const avatarVolumeListUnit_s*>(avatar->_volume.volumeList.top.get());
  if (unit >= end) {
    return 0;
  }
  const prim::PrimCylinder_s* primsEnd = prims + count;
  bool pushed = false;
  uint16_t lastId = 0;
  const uint32_t mask = avatar->_deflect.surfaceMask;
  for (; unit < end; ++unit) {
    const model::modelInst_s* model = avatar->_model.draw;
    const uint32_t unitMask = model != nullptr ? gl::glModelGetSwitchSurfaces(model, unit->switchId) : 0xFFFFFFFFu;
    if ((unit->surfaceMask & unitMask & mask) == 0) {
      continue;
    }
    if (unit->type == kVolumeListBox) {
      const avatarVolumeBox_s* box = static_cast<const avatarVolumeBox_s*>(unit->data.get());
      bool any = false;
      const mlVec* vec = vecs;
      for (const prim::PrimCylinder_s* prim = prims; prim < primsEnd; ++prim, ++vec) {
        if (scene::sceneObjDeflectPoleBoxTest(hit, box, prim, vec, &sum, &boxOut) != 0) {
          any = true;
          sum += boxOut;
        }
      }
      if (!any) {
        continue;
      }
      *boxHit = 1;
    } else if (unit->type == kVolumeListPole) {
      // The poles must overlap in height, then within the two radii in the plane (less a nudge when the centres all but
      // coincide), before the prims are tested.
      const avatarVolumePole_s* unitPole = static_cast<const avatarVolumePole_s*>(unit->data.get());
      const float y = pole->base.y + sum.y;
      const float half = unitPole->radius;
      if (y > unitPole->centre.y + half) {
        continue;
      }
      if (pole->axis.y + y < unitPole->centre.y - half) {
        continue;
      }
      const float reach = pole->radius + half;
      float distance = DistanceXZ(pole->base + sum, unitPole->centre);
      if (!(distance >= kEpsilon)) {
        distance = reach - kNudge;
      }
      if (!(distance < reach)) {
        continue;
      }
      bool any = false;
      for (const prim::PrimCylinder_s* prim = prims; prim < primsEnd; ++prim) {
        if (scene::sceneObjDeflectPoleCullTest(hit, unitPole, prim, &sum, &poleOut) != 0) {
          any = true;
          break;
        }
      }
      if (!any) {
        continue;
      }
      sum += poleOut;
    } else {
      continue;
    }
    lastId = static_cast<uint16_t>(unit->switchId);
    pushed = true;
  }
  if (!pushed) {
    return 0;
  }
  *push = sum;
  avatarMsgDeflected_s msg{};
  obj::objMsgInit(&msg.msg, kMsgDeflected);
  const mlVec* normal = scene::sceneObjDeflectWorkspaceGetNormal(hit);
  msg.other = other;
  msg.push = *push;
  msg.id = lastId;
  msg.answer = 0;
  msg.normal = *normal;
  avatar->objectInstance.func->message(&avatar->objectInstance, &msg.msg);
  return msg.answer == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_821E0318, _avatarDeflectTest);

}  // namespace detip::native::avatar
