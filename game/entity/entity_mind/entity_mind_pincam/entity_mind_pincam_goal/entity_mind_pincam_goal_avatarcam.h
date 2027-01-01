#pragma once

// entity mind pincam goal avatarcam, native: the pincam mind's camera goals (stage 1
// game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.cpp): the focal
// actor, head, bounded, totem, fight, follow, static, sweep, couch and shot cameras, and the tending of the camera's
// values towards their wanted ones. Each function is marked with its guest symbol where it is defined.
//
// The goals' structures are the actor module's (game/actor/actor_mind_goal_types.h). Three of them keep the fields the
// cameras use as bytes the actor module has not named: the frame avatar (follow) and static position (fixed) goals'
// unsaved settings and part of the couch goal's extra. Their layouts are overlaid here, as the camera code reads them.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_mind_goal_types.h"
#include "game/entity/entity_pincam_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// The sample rings of the follow and fixed cameras.
inline constexpr uint32_t kPincamShortRing = 8;

// The static position goal's settings as the fixed camera reads them (its unsaved extra, 232 bytes from the goal's
// +20): a reset word, whether it is still blending in, the camera's place, pitch and yaw, and two 8 sample rings (look
// at points, then positions) with their next slots.
struct entityMindPincamFixedCam_s {
  uint32_t reset;                         // +20
  uint32_t blending;                      // +24
  ml::mlVec position;                     // +28
  float pitch;                            // +40
  float yaw;                              // +44
  uint8_t unknown_30[4];                  // +48
  ml::mlVec lookSamples[kPincamShortRing];  // +52
  int32_t lookNext;                       // +148
  ml::mlVec posSamples[kPincamShortRing];   // +152
  int32_t posNext;                        // +248
};

// The frame avatar goal's settings as the follow camera reads them (its unsaved extra, 224 bytes from the goal's +20):
// the reset and blending words, the avatar it follows, the heights of the look at and of the camera over the avatar,
// the camera's distance along the avatar's yaw, and two 8 sample rings with their next slots. In 64 bit pointer mode
// the avatar pointer makes it 8 bytes longer than the extra; it ends at the end of the goal structure.
struct entityMindPincamFollowCam_s {
  uint32_t reset;                         // +20
  uint32_t blending;                      // +24
  Ptr<avatar::avatarInst_s> avatar;       // +28
  float lookHeight;                       // +32
  float cameraHeight;                     // +36
  float distance;                         // +40
  ml::mlVec lookSamples[kPincamShortRing];  // +44
  int32_t lookNext;                       // +140
  ml::mlVec posSamples[kPincamShortRing];   // +144
  int32_t posNext;                        // +240
};

// The couch goal's bytes after its timer (its extra's unknown_10, 40 bytes from the goal's +36): the two focus
// positions, the focus radius and the camera's distance.
struct entityMindPincamCouchFocus_s {
  ml::mlVec focusA;        // +36
  ml::mlVec focusB;        // +48
  float radius;            // +60
  uint32_t held[2];        // +64 set while an avatar finder is open (the cursor's, then the remote one's)
  float distance;          // +72
};

static_assert(sizeof(entityMindPincamFixedCam_s) == 232 && sizeof(entityMindPincamCouchFocus_s) == 40);

inline entityMindPincamCouchFocus_s* CouchFocusOf(actor::actorMindGoal_AvatarCamCouchSocial_s* goal) {
  return reinterpret_cast<entityMindPincamCouchFocus_s*>(goal->extra.unknown_10);
}

float entityMindPincam_meCalculatePincamGoalValue(const entityBodyPincamInst_s* cam, float value, float wanted, float delta);
float entityMindPincam_meCalculatePincamGoalYaw(const entityBodyPincamInst_s* cam, float yaw, float delta);
void entityMindPincam_meAddSampleAndFilter(ml::mlVec* out, const ml::mlVec* sample, ml::mlVec* samples, uint32_t count, int32_t* next);
uint32_t entityMindPincamGoalCameraShot(entityMindPincamInst_s* mind, actor::actorMindGoal_CameraShot_s* goal);
void entityMindPincamGoalAvatarCamSetWantedYaw(avatar::avatarInst_s* actor, float yaw);
uint32_t entityMindPincam_meCheckCameraHits(entityMindPincamInst_s* mind, avatar::avatarInst_s* target);
float entityMindPincam_meBlendAngle(float current, float destination, float scaler);
void entityMindPincam_meGetOverShoulderPos(const avatar::avatarInst_s* avatar, const avatar::avatarInst_s* target, ml::mlVec* pos, ml::mlVec* lookAt);
float entityMindPincam_meGetPitchAboveGround(avatar::avatarInst_s* avatar, const ml::mlVec* camera, const ml::mlVec* from, float pitch);
uint32_t entityMindPincam_meGetHeadPositionAndDirection(ml::mlVec* pos, ml::mlVec* dir, avatar::avatarInst_s* avatar);
uint32_t entityMindPincamGoalAvatarHeadCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamAttachedToHead_s* goal);
void entityMindPincam_meGetSideOnPos(avatar::avatarInst_s* first, avatar::avatarInst_s* second, float pitch, ml::mlVec* pos, ml::mlVec* lookAt);
uint32_t entityMindPincamGoalFightCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamFight_s* goal);
uint32_t entityMindPincamGoalFixedCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamStaticPosition_s* goal);
uint32_t entityMindPincamGoalFollowCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamFrameAvatar_s* goal);
void entityMindPincam_meCalculateCameraPosition(uint32_t useLimits, float step, float scale, uint32_t keepPitch, avatar::avatarInst_s* actor, ml::mlVec* lookAt, ml::mlVec* pos, ml::mlVec* out, float* pitchStore);
uint32_t entityMindPincamGoalAvatarCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamAttachedToFocalActor_s* goal);
uint32_t entityMindPincamGoalTotemCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamTotemCam_s* goal);
uint32_t entityMindPincamGoalBoundedCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamBoundedCam_s* goal);
uint32_t entityMindPincamGoalSweepCam(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamBouncerBoardCam_s* goal);
float entityMindPincam_meGetCouchSocialScreenFit(cursor::cursorInst_s* camera, cursor::cursorInst_s* otherCamera, const ml::mlVec* first, const ml::mlVec* second, int32_t* offScreen, float scale);
uint32_t entityMindPincam_meGetCouchSocialFocusPositions(actor::actorMindGoal_AvatarCamCouchSocial_s* goal, cursor::cursorInst_s* first, cursor::cursorInst_s* second, ml::mlVec* focusA, ml::mlVec* focusB, float radius, uint32_t snap);
uint32_t entityMindPincamGoalCouchSocial(entityMindPincamInst_s* mind, actor::actorMindGoal_AvatarCamCouchSocial_s* goal);

}  // namespace detip::native::entity
