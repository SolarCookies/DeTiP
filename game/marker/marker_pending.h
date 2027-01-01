#pragma once

// marker, native: what the native marker code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native.
//
// A few are not guest functions but fields the original reads or writes inline in structures that have no native
// layout yet (the scene, avatars, the serialise manager, the player workspace). They are declared as accessors, with
// the guest address or offset the original uses. The parameter structures the markers fill (avatarParams_s and
// entitySceneControlFxParams_s) are laid out here as far as the markers fill them, until the avatar and entity modules
// are native; both start with the obj module's objParams_s.

#include <cstdint>

#include "game/anim/anim_pending.h"    // asset::assetManOpen_821D1CD0, asset::assetManCloseData
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/scene/scene_region.h"
#include "game/stats/stats_pending.h"  // support::supportPinataTagClassify, asset::assetDbExists, asset::statsCommonGetStatsAidFromTag, libcmt::sprintf_s, player::playerInstGetJustForFunFlag
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::app {

struct appScene_s;  // a scene of the scene stack (sceneMainWorkspace_s, stage 1 game/app)

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (stage 1 game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::scene {

struct sceneMarkerWorkspace_s;  // the scene's marker set, its marker list first
struct sceneTargetWorkspace_s;  // the scene's targets, its timer list among them (+0xBF8 of the scene)
struct sceneTimer_s;            // a scene timer

// The scene's regions (sceneRegion_s, meMakeRegion, sceneRegionInsertRegionBox; the marker's camera mode, distance,
// pivot and alert are a region's extra data) are native in game/scene/scene_region.h.

// sceneMarkerGetClosestOfType(markers, pos, type) (sub_82263AA0): the uniqueId of the marker of the type closest to
// pos (its low 16 bits), 0 for none.
uint32_t sceneMarkerGetClosestOfType(sceneMarkerWorkspace_s* markers, const ml::mlVec* pos, uint32_t type);

// The marker set's marker list (+0). Read inline.
marker::markerList_s* sceneMarkerWorkspaceGetList(const sceneMarkerWorkspace_s* markers);

// sceneSfxInsertHashSource(sfx, cue, position) (sub_8226CD20): a new source of the cue at position.
void sceneSfxInsertHashSource(sceneSfx_s* sfx, const audio::audioCueHash_s* cue, const ml::mlVec* position);

// sceneTimerCreate(targets, avatar, unused, unused, unused, data) (sub_8226ECF0): a scene timer for the avatar in the
// target workspace's timer list, the 32 bytes of data copied into it. (As game/scene has it.)
sceneTimer_s* sceneTimerCreate(sceneTargetWorkspace_s* targets, avatar::avatarInst_s* avatar, uint32_t unused1, uint32_t unused2, uint32_t unused3, const void* data);

}  // namespace detip::native::scene

namespace detip::native::app {

// The scene's marker set (+1416) and regions (+2824). Read inline.
scene::sceneMarkerWorkspace_s* appSceneGetMarkers(appScene_s* scene);
scene::sceneRegions_s* appSceneGetRegions(appScene_s* scene);

// The scene's sound units at +3504. Read inline.
scene::sceneSfx_s* appSceneGetSfx(appScene_s* scene);

// The scene's background avatar: its scene node is the scene's +0x66C (the avatar's +0x960, the original subtracting
// 2400), null when that is. Read inline.
avatar::avatarInst_s* appSceneGetBackgroundAvatar(appScene_s* scene);

}  // namespace detip::native::app

namespace detip::native::entity {

// entitySceneControlFxParams_s: the parameters of the class markerObjExecute makes (objDefId_entitySceneControlFx,
// class 17), as far as the marker fills them.
struct entitySceneControlFxParams_s {
  obj::objParams_s objParams;
  uint32_t unknown_B8;
  uint32_t unknown_BC[3];
  uint8_t unknown_C8[8];
  ml::mlVec position;
  ml::mlRot_s rotation;
  float scale;
  float unknown_EC;
  uint32_t unknown_F0;
  uint8_t unknown_F4[4];
  uint8_t aid[marker::kAidSize];
  uint8_t secondAid[marker::kAidSize];
  float unknown_108[3];
  float unknown_114[4];
  float unknown_124[3];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlFxParams_s) == 0x130);
#endif

}  // namespace detip::native::entity

namespace detip::native::avatar {

// The room the avatar marker gives avatarParamsInit in its frame, which holds all of avatarParams_s.
inline constexpr uint32_t kAvatarParamsRoom = 512;

// avatarParamsInit(params) (sub_821EB3A0): avatar parameters started.
void avatarParamsInit(avatarParams_s* params);

// avatarParamsSetModelAid(params, aid) (sub_821EB668): the avatar's model.
void avatarParamsSetModelAid(avatarParams_s* params, const uint8_t* aid);

// The avatar's _draw.flags (+0x1B4), where markers set kDrawFlagAlwaysVisible. Written inline.
uint32_t* avatarInstGetDrawFlags(avatarInst_s* avatar);

// The avatar's _anim.dontAnimateWhenCulled (+0x150), notAddedToTickTree (+0xE8, set for a background prop) and the
// word at +0x958 set when a marker made it. Written inline.
int32_t* avatarInstGetDontAnimateWhenCulled(avatarInst_s* avatar);
int32_t* avatarInstGetNotAddedToTickTree(avatarInst_s* avatar);
int32_t* avatarInstGetCreatedFromMarker(avatarInst_s* avatar);

}  // namespace detip::native::avatar

namespace detip::native::asset {

// assetIdGetNameCopy(name, aid) (sub_82241B20): the name of the asset aid names copied to name (128 bytes).
int32_t assetIdGetNameCopy(char* name, const uint8_t* aid);

}  // namespace detip::native::asset

namespace detip::native::support {

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game.
int32_t supportPinataTagIsUsable(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::garden {

// gardenBudgetSetException(tag, tagClass) (sub_824DC068): the garden budget lifted for the tag's class while it is
// placed; (1, 46) clears the exception.
void gardenBudgetSetException(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::spawn {

// spawn_supportPinataCreateGeneral(scene, pos, rot, scale, tag, scale2, flags)
// (rex_spawn_supportPinataCreateGeneral_82575AB8): a new object of the tag, or null.
avatar::avatarInst_s* spawn_supportPinataCreateGeneral(app::appScene_s* scene, const ml::mlVec* pos, const ml::mlRot_s* rot, float scale, int32_t tag, float scale2, uint32_t flags);

}  // namespace detip::native::spawn

namespace detip::native::serialise {

// The serialise manager's stage (0x82C54BF8 + 12): 2 and on while a save is loaded. Read inline.
int32_t serialiseManagerGetStage();

}  // namespace detip::native::serialise

namespace detip::native::player {

// playerInstWorkspace_s.tutorialFlag (the guest word at 0x83DBED4C + 0x30): nonzero in the tutorial garden.
int32_t playerInstGetTutorialFlag();

}  // namespace detip::native::player

namespace detip::native::gl {

// glStringCompare(a, b) (sub_822276D0): 0 when the strings match.
int32_t glStringCompare(const char* a, const char* b);

}  // namespace detip::native::gl
