#pragma once

// entity strategy, native: what the id07 part (the strategy id files nap to performtrick and the pest subfolder) calls
// that is not native yet (one part of the module's pending declarations, gathered into entity_strategy_pending.h when
// the module is done). Each is declared with its stage 1 symbol.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ruffians.h"
#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_fwd.h"
#include "core/native_ptr.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorBodyInst_s;
struct actorMindInst_s;

}  // namespace detip::native::actor

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::ds {

struct dsList2_s;

}  // namespace detip::native::ds

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;

}  // namespace detip::native::diggablesurface

namespace detip::native::stats {

struct statsCommon_s;
struct statsActorAnimal_s;

}  // namespace detip::native::stats

namespace detip::native::garden {

struct gardenMain_s;

// gardenMainGetScene(garden): the garden's scene (the garden's +0). (As in avatar_pending.h and bif_pending.h.)
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// The garden's half width (its +8, an integer; the original reads it inline).
int32_t gardenMainGetHalfWidth(const gardenMain_s* garden);

// The garden's entry points the original reads inline: their count (+196) and the marker of each (+200: 32 byte
// entries, whose first word points at a record with the marker's unique id at +44).
int32_t gardenMainGetEntryPointCount(const gardenMain_s* garden);
int32_t gardenMainGetEntryPointMarker(const gardenMain_s* garden, int32_t index);

// gardenEntryPointGetPeekWalkthroughMarkers(tag, peekMarker, walkthroughEntryMarker, walkthroughExitMarker)
// (sub_824DE3E8): the markers of the species' peek and walkthrough, each written when asked for (stage 1
// game/garden/garden_entrypoint.cpp). generator2_pending.h declares it as (tag, a, b, marker), which stage 1's
// definition does not bear out.
int32_t gardenEntryPointGetPeekWalkthroughMarkers(int32_t tag, int32_t* peekMarker, int32_t* walkthroughEntryMarker, int32_t* walkthroughExitMarker);

// gardenBudgetGetIsTagAvailable(tag, tagClass) (sub_824DC2B8): nonzero while the garden's budget has room for one
// more of the tag. (As in bif_pending.h.)
int32_t gardenBudgetGetIsTagAvailable(int32_t tag, int32_t tagClass);

}  // namespace detip::native::garden

namespace detip::native::avatar {

// avatarPosGetDistanceToPointSqr(inst, point) (sub_821EBD00), native in avatar_pos.cpp; avatar.h declares it, but it
// cannot be included beside actor_body_pending.h yet (their declarations of the anim table calls differ).
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const ml::mlVec* point);

// meRemoveIgnoreAvatar(inst, other) (sub_821E0A00), native in avatar_hit.cpp (avatar.h, for the same reason): other
// no longer ignored by inst's hits; nonzero when it was.
int32_t meRemoveIgnoreAvatar(avatarInst_s* inst, avatarInst_s* other);

// avatarPosGetDistanceToPoint(inst, point) (sub_821EBCA0), native in avatar_pos.cpp, for the same reason.
float avatarPosGetDistanceToPoint(avatarInst_s* inst, const ml::mlVec* point);

}  // namespace detip::native::avatar

namespace detip::native::astar {

struct aStarData_s;
struct aStarInst_s;
struct aStarNodeList_s;
struct aStarSurfaceTable_s;

}  // namespace detip::native::astar

namespace detip::native::scene {

struct sceneRegion_s;
struct scenePathObject_s;

// What the strategies read of the scene inline, from scene_types.h and scene_region_types.h, which cannot be included
// beside actor_support.h yet (actor_body_pending.h and actor_pending.h forward declare sceneAStar_s and
// scenePathObjectSystem_s as structs where the scene headers have aliases): the A* workspace (+212), the region list
// (+0xB0C, sceneRegion_s blocks), the garden of the pinata workspace (+0x4A00, its +2276), a region's id (+0) and a path
// object's A* search (+0x20).
const ds::dsList2_s* appSceneGetRegionList(app::appScene_s* scene);
garden::gardenMain_s* scenePinataGetGarden(app::appScene_s* scene);
uint32_t sceneRegionGetRegionId(const sceneRegion_s* region);
astar::aStarInst_s* scenePathObjectGetAStarInstance(scenePathObject_s* pathObject);

// The A* workspace's graph (sceneAStarWorkspace_s +0, read inline).
astar::aStarData_s* sceneAStarGetData(sceneAStar_s* aStarWorkspace);

// sceneAvatarRemoveInstX(avatar) (sub_8225D888), native in scene_avatar.cpp; scene_obj.h declares it too, but that
// header brings in scene_types.h. (As in entity_scenecontrol_pending.h.)
void sceneAvatarRemoveInstX(avatar::avatarInst_s* avatar);

}  // namespace detip::native::scene

namespace detip::native::entity {

struct entityMindPinataAnimalInst_s;

using garden::gardenBudgetGetIsTagAvailable;

// What the pests read of a bif plant inline (entityAvatarPinataBifPlantInst_s and its stats, in the entity avatar
// types, which bring in avatar.h and so cannot be included beside actor_body_pending.h yet): its maturity (+4248), its
// watermeter's level (+4000) and third level (+4032), and its stats' flags (+944 of the stats at +2468, 0 without).
int32_t entityAvatarPinataBifPlantGetMaturity(const avatar::avatarInst_s* plant);
float entityAvatarPinataBifPlantGetWaterLevel(const avatar::avatarInst_s* plant);
float entityAvatarPinataBifPlantGetDryLevel(const avatar::avatarInst_s* plant);
uint32_t entityAvatarPinataBifPlantGetStatsFlags(const avatar::avatarInst_s* plant);

// entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(mind, will) (sub_82396488): the surfaces the animal will
// cross. (As in entity_mind_pinata_animal_achievegoal_pending.h.)
void entityMindPinataAnimalInstSetWillCrossReluctantSurfaces(entityMindPinataAnimalInst_s* mind, uint32_t will);

}  // namespace detip::native::entity

namespace detip::native::live {

// liveSessionInstIsClient(session) (sub_821C21A8): nonzero when this box joined another's session. Native in game/live.
uint32_t liveSessionInstIsClient(uint32_t sessionKey);

}  // namespace detip::native::live

namespace detip::native::pinataactor {

// pinataactorNetSyncSendFlag154(actor, on) (sub_8250FC70): the trick learning window told to the other box. Native in
// pinataactor_netsync.cpp.
void pinataactorNetSyncSendFlag154(avatar::avatarInst_s* actor, uint32_t on);

}  // namespace detip::native::pinataactor
