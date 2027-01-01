// support_pinata_avatar_front, native: the point in front of an avatar an actor walks to, and how far from it the actor
// stands.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_avatar_pending.h"
#include "game/support/support_pinata_avatar_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_yaw.h"

namespace detip::native::support {

using namespace pinata_avatar;

namespace {

constexpr float kRaisedFrontHeight = 19.0f;                // 0x82161400

constexpr int32_t kTagRaisedFront = 517;    // the tag whose front point sits 19 units higher
constexpr int32_t kTagNoScaledFront = 1099;  // the tag whose distance always comes from its bounding sphere
constexpr int32_t kClassHouse = 9;
constexpr int32_t kClassHome = 18;

// The actor's own radius: its body's radius times the scale of the body's actor, 0 without an actor.
float ActorRadius(avatar::avatarInst_s* actor) {
  if (actor == nullptr) {
    return 0.0f;
  }
  const actor::actorBodyInst_s* body = BodyOf(actor);
  return body->actor->scale.z * body->radius;
}

// The radius of an avatar's transformed bounding sphere.
float BoundingRadius(avatar::avatarInst_s* avatar) {
  ml::mlVec centre;
  float radius = 0.0f;
  avatar::avatarExtentGetBoundingSphereTransformed(avatar, &centre, &radius);
  return radius;
}

// The front point of tag 517 is raised.
void RaiseFront(const avatar::avatarInst_s* avatar, ml::mlVec* pos) {
  if (avatar->_pinata.tag == kTagRaisedFront) {
    pos->y += kRaisedFrontHeight;
  }
}

}  // namespace

// supportPinataAvatarFrontGetDistanceForActor(actor, avatar, useFrontDistance): how far from the avatar's position the
// actor stands: the actor's radius plus the avatar's scaled extent radius (absolute) when asked for and the avatar is
// not tag 1099, else plus the radius of its bounding sphere. Only the actor's radius without an avatar.
float supportPinataAvatarFrontGetDistanceForActor(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, uint32_t useFrontDistance) {
  const float radius = ActorRadius(actor);
  if (avatar == nullptr) {
    return radius;
  }
  if (avatar->_pinata.tag != kTagNoScaledFront && useFrontDistance != 0) {
    const float front = avatar->_model.scale.z * avatar->_extent.animatedCylinder.radius * avatar->scale.z;
    return std::fabs(front) + radius;
  }
  return BoundingRadius(avatar) + radius;
}
DETIP_NATIVE(sub_82563460, supportPinataAvatarFrontGetDistanceForActor);

// supportPinataAvatarFrontGetPosition(actor, avatar, pos, unused, useAvatarYaw): the point the actor stands at before
// the avatar, written to pos: the avatar's position moved by the actor's radius plus the avatar's bounding radius, along
// the avatar's own yaw (houses, homes, or when asked), else along the yaw from the actor to the avatar turned round.
// Retail quirk: a null avatar is still passed to avatarPosGet and its class read.
void supportPinataAvatarFrontGetPosition(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, ml::mlVec* pos, [[maybe_unused]] uint32_t unused, uint32_t useAvatarYaw) {
  float dist = ActorRadius(actor);
  if (avatar != nullptr) {
    dist += BoundingRadius(avatar);
  }
  avatar::avatarPosGet(avatar, pos);
  const int32_t tagClass = static_cast<int32_t>(avatar->_pinata.tagClass);
  float yaw;
  if (tagClass != kClassHouse && tagClass != kClassHome && useAvatarYaw == 0) {
    ml::mlVec from;
    float yawTo = 0.0f;
    avatar::avatarPosGet(actor, &from);
    ml::mlVecGetYawTo(&from, pos, &yawTo);
    yaw = yawTo + ml::kPi;
  } else {
    ml::mlRot_s rot;
    avatar::avatarRotGetPYR(avatar, &rot);
    yaw = rot.y;
  }
  ml::mlVecMeAddYawDist(pos, yaw, dist);
  RaiseFront(avatar, pos);
}
DETIP_NATIVE(sub_82563528, supportPinataAvatarFrontGetPosition);

// supportPinataAvatarFrontGetApproachPositionUsingYaw(actor, avatar, yaw, pos, outDist): the point twice the stand
// distance from the avatar along yaw, written to pos, and that distance to outDist when given. Retail quirk: a null
// avatar is still passed to avatarPosGet and its tag read.
void supportPinataAvatarFrontGetApproachPositionUsingYaw(avatar::avatarInst_s* actor, avatar::avatarInst_s* avatar, float yaw, ml::mlVec* pos, float* outDist) {
  float dist = ActorRadius(actor);
  if (avatar != nullptr) {
    dist += BoundingRadius(avatar);
  }
  dist *= 2.0f;
  avatar::avatarPosGet(avatar, pos);
  ml::mlVecMeAddYawDist(pos, yaw, dist);
  RaiseFront(avatar, pos);
  if (outDist != nullptr) {
    *outDist = dist;
  }
}
DETIP_NATIVE(sub_82563640, supportPinataAvatarFrontGetApproachPositionUsingYaw);

}  // namespace detip::native::support
