// actor_body_postanim, native: a body's work after the animation: the move controller's step, the anim's delta
// rotation, the look at offsets, the animated cylinder, the water state, the timers and the state's step.

#include <algorithm>
#include <bit>

#include "game/actor/actor_body/actor_body_support.h"
#include "game/anim/anim.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::actor {

// _actorBodyPostAnimUpdate(body): the move controller's step after the anim, and the avatar's expressions'.
void _actorBodyPostAnimUpdate(actorBodyInst_s* body) {
  actorMoveInst_s* move = body->_move.controller;
  avatar::avatarInst_s* avatar = body->actor;
  if (move != nullptr) {
    FuncsOf<actorMoveFunc_s>(AsObj(move))->postAnim(move);
  }
  if (avatar::avatarInstGetExpressionCount(avatar) > 0) {
    avatar::avatarExpressionPostAnimUpdate(avatar);
  }
}
DETIP_NATIVE(sub_821A4220, _actorBodyPostAnimUpdate);

// _actorBodyPostAnimBuild(body): the anim's delta rotation added to the actor's (the wanted rotation cleared to it),
// the expressions built, the look ats moved (unless the joints are left alone), the animated cylinder updated, the
// surface override counted down, the water state ticked, the floor position kept when asked, the input disable timer
// and the four timers run down to 0, and the state's step after the anim.
void _actorBodyPostAnimBuild(actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  ml::mlRot_s pyr;
  avatar::avatarRotGetPYR(avatar, &pyr);
  anim::animMixer_s* mixer = avatar::avatarInstGetAnimMixer(avatar);
  if (mixer != nullptr && anim::animMixerIsStreamRotDataPresent(mixer, 0) != 0) {
    ml::mlRot_s delta;
    anim::animMixerGetDeltaRot(mixer, &delta);
    const ml::mlRot_s rotated{delta.p + pyr.p, delta.y + pyr.y, delta.r + pyr.r};
    avatar::avatarRotSetPYR(avatar, &rotated);
    actorBodyInst_s* actorBody = BodyOf(avatar);
    if (actorBody != nullptr) {
      actorBodyRotationClearWantedRotation(actorBody);
    }
  }
  if (avatar::avatarInstGetExpressionCount(avatar) > 0) {
    avatar::avatarExpressionPostAnimBuild(avatar);
  }
  if (body->_lookAt.disableJointManipulation == 0) {
    for (ds::dsLinkedListNode_s* node = avatar::avatarInstGetLookAtList(body->actor)->nextPtr; node != nullptr; node = node->nextPtr) {
      scene::sceneLookAtChangeOffset(scene::sceneLookAtFromAvatarLink(node), -1, nullptr);
    }
  }
  body->_lookAt.isValid = 0;
  meUpdateAnimatedCylinder(body);
  actorBodySurface_s* surface = &body->_surface;
  const uint16_t overrideTime = surface->override.counter;
  if (overrideTime != 0) {
    const uint16_t left = static_cast<uint16_t>(overrideTime + 0xFFFF);
    surface->override.counter = left;
    if (left == 0) {
      surface->override.type = 0;
    }
  }
  actorBodyHitWaterTick(body);
  if ((BodyFlags(body)[5] & 2) != 0) {
    avatar::avatarPosGet(body->actor, &body->_floor.lastFloorPosition);
  }
  // The original tests the timer's word, so any set bit (a negative zero too) runs it down.
  if (std::bit_cast<uint32_t>(body->_input.disableTimer) != 0) {
    const float left = body->_input.disableTimer - avatar::avatarInstGetTimerSecs(body->actor);
    body->_input.disableTimer = std::max(left, 0.0f);
  }
  const float step = avatar::avatarInstGetTimerSecs(body->actor);
  for (uint32_t i = 0; i < kBodyTimers; ++i) {
    float value = body->_timer.timers[i];
    if (value > 0.0f) {
      value -= step;
      body->_timer.timers[i] = value;
      if (value < 0.0f) {
        body->_timer.timers[i] = 0.0f;
      }
    }
  }
  actorStateInst_s* state = body->_state.controller;
  if (state != nullptr) {
    FuncsOf<actorStateFunc_s>(AsObj(state))->postAnim(state);
  }
}
DETIP_NATIVE(sub_821A4280, _actorBodyPostAnimBuild);

// meUpdateAnimatedCylinder(body): for an actor that occupies space (has a model) and has no cached cylinder, its
// animated cylinder from its bounding volume (top and bottom relative to its position and its scale's y, radius
// relative to its scale's z), and the cylinder's base through the actor's inverse matrix into the cached base, marked
// set.
void meUpdateAnimatedCylinder(actorBodyInst_s* body) {
  avatar::avatarInst_s* avatar = body->actor;
  if (avatar::avatarInstGetDbModel(avatar) == nullptr) {
    return;
  }
  if (avatar::avatarExtentTryToUpdateAnimatedCylinderFromCachedObjectSpaceData(avatar) != 0) {
    return;
  }
  ml::mlVec position;
  avatar::avatarPosGet(avatar, &position);
  prim::PrimCylinder_s cylinder;
  avatar::avatarVolumeCalculateBoundingCylinderX(avatar, &cylinder, body->boundingVolumeMask, 1, 0);
  const float bottom = cylinder.base.y;
  const float top = cylinder.axis.y + bottom;
  const ml::mlVec* scale = avatar::avatarInstGetScale(avatar);
  const float fromBottom = bottom - position.y;
  const float size = scale->z;
  const float inverseScale = 1.0f / scale->y;
  const float radius = cylinder.radius / size;
  const float fromTop = top - position.y;
  const float relativeBottom = fromBottom * inverseScale;
  const float relativeTop = fromTop * inverseScale;
  avatar::avatarExtentUpdateAnimatedCylinder(avatar, &cylinder.base, relativeTop, relativeBottom, radius);
  const ml::mlVec* local = avatar::avatarInstGetExtentCylinderBase(avatar);
  *avatar::avatarInstGetExtentCachedBase(avatar) = TransformPoint(*local, *avatar::avatarInstGetInvMtx(avatar));
  *avatar::avatarInstGetExtentCachedIsValid(avatar) = 1;
}
DETIP_NATIVE(sub_821A4458, meUpdateAnimatedCylinder);

}  // namespace detip::native::actor
