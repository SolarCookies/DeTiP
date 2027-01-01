// entity_body_pincam_resolvehits, native: the pincam body's hit resolution: the camera moved from where it is to where
// it wants to be, slid along what it hits.

#include "game/entity/entity_body/entity_body_pincam/entity_body_pincam_resolvehits.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include "core/native.h"
#include "game/actor/actor.h"
#include "game/actor/actor_body.h"
#include "game/entity/entity_body/entity_body_pincam_support.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list.h"
#include "game/entity/entity_body/entity_body_pincam_pending.h"
#include "game/entity/entity_pincam_types.h"
#include "game/hit/hit_types.h"
#include "game/ml/ml_vec/ml_vec_angle.h"
#include "game/prim/prim.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

namespace {

using ml::mlVec;

// The body flag bytes the resolution marks (bit 5): byte 1 that two hits met at a corner, byte 2 that the camera
// rests against something.
constexpr uint32_t kFlagByteCorner = 1;
constexpr uint32_t kFlagByteResting = 2;
constexpr uint8_t kFlagHit = 0x20;

// The hit result the body keeps (the second of its actor body's).
constexpr uint32_t kKeptHitResult = 1;

constexpr uint32_t kHitFlags = 6;
constexpr uint32_t kPasses = 3;
constexpr uint32_t kCornerPasses = 5;
constexpr uint32_t kCornerPass = 2;
constexpr float kLeastPush = std::bit_cast<float>(0x3D4CCCCDu);  // 0.05 (820CC434)

// What the camera looks at: its cursor's target's avatar when it has a cursor camera, else its line of sight target.
avatar::avatarInst_s* LookedAt(const entityBodyPincamInst_s* pincam) {
  cursor::cursorCamera_s* parent = pincam->parent;
  if (parent == nullptr) {
    return pincam->lineOfSight.target;
  }
  return cursor::cursorTargetInfoGetAvatar(cursor::cursorInstGetTargetInfo(cursor::cursorCameraGetCursor(parent)));
}

}  // namespace

// _entityBodyPincamResolveHits(body): the camera moves from where it is towards its wanted position. A snap request
// puts it there at once. Otherwise up to three passes (five once two hits meet at a corner) test a sphere of its
// radius along the way: hitting what it looks at (or nothing) ends the move there; any other hit pushes the wanted
// position out along the hit's normal (by at least 0.05; the first hit's normal kept level unless it faces up or
// down). The camera then stands at the result, and remembers whether it rests against something. Returns whether it
// moved.
uint32_t _entityBodyPincamResolveHits(actor::actorBodyInst_s* body) {
  entityBodyPincamInst_s* pincam = EntityPincamBodyOf(body);
  avatar::avatarInst_s* actor = body->actor;
  if (pincam->snapToWanted != 0) {
    const mlVec snapTo = body->position.wanted;
    actor::actorPosSet(actor, &snapTo);
    pincam->hitSomething = 0;
    pincam->snapToWanted = 0;
    return 1;
  }
  uint8_t* flags = pincam::BodyFlags(body);
  const float radius = pincam->pinataBody.hit.sphere.radius;
  const uint8_t resting = flags[kFlagByteResting];
  flags[kFlagByteCorner] = static_cast<uint8_t>(flags[kFlagByteCorner] & ~kFlagHit);
  mlVec from;
  avatar::avatarPosGet(actor, &from);
  bool hitAny = false;
  uint32_t moved = 0;
  uint32_t passes = kPasses;
  mlVec place = body->position.wanted;
  mlVec wanted = place;
  hit::HitResult_s results[kCornerPasses];
  scene::sceneObjHitWorkspace_s* hit = scene::sceneObjHitLock(&actor->scene->objhit);
  *static_cast<Ptr<avatar::avatarInst_s>*>(ds::dsListInsert(&hit->ignoreList)) = actor;
  for (uint32_t pass = 0;;) {
    wanted = place;
    hit::HitResult_s* result = &results[pass];
    bool stop = false;
    if (scene::sceneObjHitTestMovingSphereVol(hit, &from, &wanted, radius, kHitFlags) != 0) {
      if (hit->contacts[0].avatar.get() != LookedAt(pincam)) {
        wanted = place;
        stop = true;
      }
    } else {
      const uint32_t ignore = actor::actorBodyHitGetIgnoreSurfaceMask(body);
      stop = scene::sceneObjHitTestMovingSphere(hit, &from, &wanted, radius, kHitFlags, ignore) == 0;
    }
    if (stop) {
      result->isValid = 0;
      moved = 1;
      break;
    }
    const hit::HitResult_s* source = reinterpret_cast<const hit::HitResult_s*>(hit->contacts[0].hitResultList->base.get());
    if (result != source) {
      *result = *source;
    }
    hitAny = true;
    if (pass == kCornerPass && prim::primUnionIsEquiv(&results[0].primitive, &results[kCornerPass].primitive)) {
      // A corner: the normals of the two hits added, and two more passes allowed.
      mlVec& normal = result->normal;
      const mlVec& previous = results[1].normal;
      normal += previous;
      ml::mlVecMeNormalize(&normal);
      passes = kCornerPasses;
      flags[kFlagByteCorner] = static_cast<uint8_t>(flags[kFlagByteCorner] | kFlagHit);
    }
    hit::HitResult_s* kept = &body->_hit.hitResults[kKeptHitResult].result;
    if (kept != result) {
      *kept = *result;
    }
    if (pass == 0 && std::fabs(result->normal.y) < 1.0f) {
      result->normal.y = 0.0f;
      ml::mlVecMeNormalize(&result->normal);
    }
    // How far the wanted position is behind the hit's plane, at least 0.05.
    float push = -Dot(result->normal, place - from - (wanted - from));
    push = std::max(push, kLeastPush);
    if (!(push < 0.0f)) {
      place += result->normal * push;
    }
    ++pass;
    if (!(static_cast<int32_t>(pass) < static_cast<int32_t>(passes))) {
      break;
    }
  }
  scene::sceneObjHitUnlock(hit);
  if (hitAny && moved != 0) {
    // Whether the move kept on towards the wanted position, and the push since the last.
    const mlVec& target = body->position.wanted;
    const float along = Dot(wanted - from, target - from);
    if (along < 0.0f || pincam->wobble.lastDot < 0.0f) {
      moved = 0;
    }
    pincam->wobble.lastDot = along;
    pincam->hitSomething = 1;
  }
  if (moved == 0) {
    const bool wasResting = (resting & kFlagHit) != 0;
    if (wasResting) {
      flags[kFlagByteResting] = static_cast<uint8_t>(flags[kFlagByteResting] | kFlagHit);
    } else {
      flags[kFlagByteResting] = static_cast<uint8_t>(flags[kFlagByteResting] & ~kFlagHit);
    }
    return moved;
  }
  if (hitAny) {
    flags[kFlagByteResting] = static_cast<uint8_t>(flags[kFlagByteResting] | kFlagHit);
  } else {
    flags[kFlagByteResting] = static_cast<uint8_t>(flags[kFlagByteResting] & ~kFlagHit);
  }
  actor::actorPosSet(actor, &wanted);
  return moved;
}
DETIP_NATIVE(sub_8238D878, _entityBodyPincamResolveHits);

}  // namespace detip::native::entity
