#pragma once

// entity scenecontrol pinata mate (from the IDB), native (stage 2): the mate controller's mini game result (retail
// 0x823EC280) and its mode change (retail 0x823EA6B8), never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate.cpp and converted straight
// from the IDB, and what the mode change calls that no header it can include declares.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"
#include "game/stats/stats_members_read.h"

namespace detip::native::actor {

struct actorMindInst_s;
struct actorMindGoal_s;

}  // namespace detip::native::actor

namespace detip::native::garden {

struct gardenMain_s;

// gardenRegionContainsPosition(regions, pos, region) (sub_8226A270), gardenRegionClipOffset(garden, kind, pos, inset)
// (sub_824E7DF8) and the garden's scene (+0), as game/garden/garden.h declares them (garden.h clashes with the mate's
// pending header).
int32_t gardenRegionContainsPosition(scene::sceneRegionWorkspace_s* regions, const ml::mlVec* pos, uint32_t region);
int32_t gardenRegionClipOffset(gardenMain_s* garden, uint32_t kind, ml::mlVec* pos, float inset);
app::appScene_s* gardenMainGetScene(const gardenMain_s* garden);

// gardenMainGetGarden() (sub_824E10D8), as garden.h declares it.
gardenMain_s* gardenMainGetGarden();

}  // namespace detip::native::garden

namespace detip::native::entity {

struct entityBodyPinataAnimalInst_s;


// meMoveToPosition(context, pos) (sub_824AD620), as game/entity/entity_strategy/entity_strategy_decl_move.h declares it.
int32_t meMoveToPosition(entityStrategyPinataAnimalMoveContext_s* context, const ml::mlVec* pos);

}  // namespace detip::native::entity

namespace detip::native::requirements {

// requirementsMemorySendEvent(obj, event) (sub_82536300): a memory event of the avatar sent to the other boxes.
void requirementsMemorySendEvent(avatar::avatarInst_s* obj, uint32_t event);

}  // namespace detip::native::requirements

namespace detip::native::scene {

// The pinata tag searches (sub_82546CE0 and sub_82546C50) and the exclude list filter (sub_825470D8), as
// game/scene/scene_pinata_foodsource.h declares them.
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTag(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, uint32_t unused2, float radius);
avatar::avatarInst_s* scenePinataSearchFindClosestPinataTagCustom(app::appScene_s* scene, avatar::avatarInst_s* avatar, const ml::mlVec* pos, int32_t tag, uint32_t unused, float* distance, const scenePinataSearchFlags_s* flags, scenePinataSearchExtraFunc extra, float radius, void* extraValue);
int32_t scenePinataSearchExcludeListCallback(void* context, avatar::avatarInst_s* candidateAvatar);

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataStage_s;

// supportPinataActorMindGoalAdd_TurnToFacePointX(mind, point, atHead) (sub_82550720), as
// entity_mind_pinata_basic_pending.h declares it.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFacePointX(actor::actorMindInst_s* mind, const ml::mlVec* point, uint32_t atHead);

// supportPinataActorMindGoalAdd_TurnToFaceAvatarX(mind, avatar, seconds) (sub_825507D8), as
// entity_scenecontrol_pinata_mateminigame_pending.h declares it.
actor::actorMindGoal_s* supportPinataActorMindGoalAdd_TurnToFaceAvatarX(actor::actorMindInst_s* mind, avatar::avatarInst_s* avatar, float seconds);

// supportPinataStageDoExclusionZone(stage, solid, on, data) (sub_8259EF88), supportPinataTagIsUsable(tag)
// (sub_825A2168) and supportPinataAnimalGetBaseTag(tag) (sub_8255A4E8), as support's headers declare them.
void supportPinataStageDoExclusionZone(supportPinataStage_s* stage, uint32_t solid, uint32_t on, uint32_t data);
int32_t supportPinataTagIsUsable(int32_t tag);
int32_t supportPinataAnimalGetBaseTag(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

void entitySceneControlPinataMateHandleMinigameResult(entitySceneControlPinataMateInst_s* inst, uint32_t success, uint32_t a, uint32_t b, uint32_t c);
void entitySceneControlPinataMate_meSetMode(entitySceneControlPinataMateInst_s* inst, uint32_t mode);

// meCleanUpFlirtCam(inst, clearFlirtCamStat, clearWalkCamStat) (sub_823EC718) and meStopMateTune(inst) (sub_823ECBF0):
// native in entity_scenecontrol_pinata_mate.cpp but inside its anonymous namespace; they link once that file exposes
// them.
void meCleanUpFlirtCam(entitySceneControlPinataMateInst_s* inst, uint32_t clearFlirtCamStat, uint32_t clearWalkCamStat);
void meStopMateTune(entitySceneControlPinataMateInst_s* inst);

// entitySceneControlPinataStorkRequestEggDelivery (sub_8240BBB8), as entity_scenecontrol_pinata_stork.h declares it.
int32_t entitySceneControlPinataStorkRequestEggDelivery(garden::gardenMain_s* garden, int32_t tag, avatar::avatarInst_s* parent, const obj::gameIdComplete_s* parentId, const obj::gameIdComplete_s* otherParentId, uint32_t variantFlag, int32_t variant, uint32_t flag, int32_t babyTag);

}  // namespace detip::native::entity::scenecontrol
