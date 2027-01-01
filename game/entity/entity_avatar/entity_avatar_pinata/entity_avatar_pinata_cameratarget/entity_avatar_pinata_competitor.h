#pragma once

// entity_avatar_pinata_competitor, native: the competitor's functions with native versions (stage 1 keeps them in
// entity_avatar_pinata_cameratarget.cpp and entity_avatar_pinata_contract_netsync.cpp). Each is marked with its guest
// symbol where it is defined. A competitor is an avatar::avatarInst_s; its own part is CompetitorOf(avatar). The
// scene controls' pending headers declare the ones they call with these signatures.

#include <cstdint>

#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cameratarget/entity_avatar_pinata_cameratarget_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"

namespace detip::native::live {
struct liveSessionUser_s;
struct liveNetworkAddress_s;
}  // namespace detip::native::live

namespace detip::native::entity {

// entity_avatar_pinata_competitor_class.cpp
void entityAvatarPinataCompetitor_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataCompetitorClassFuncGet();
int32_t entityAvatarPinataCompetitorDraw(avatar::avatarInst_s* inst, const scene::sceneObjDrawParams_s* drawParams);
void entityAvatarPinataCompetitor_meCalloutOnPad(avatar::avatarInst_s* inst, int32_t id, avatar::dbOpCodeRunTime_s* runTime);
void entityAvatarPinataCompetitor_meReleasePad(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCompetitor_meInstConstruct(avatar::avatarInst_s* inst, const obj::objParams_s* params, int32_t fromStream);
void entityAvatarPinataCompetitor_meInstDestruct(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCompetitor_meInstMessage(avatar::avatarInst_s* inst, obj::objMsg_s* msg);
void entityAvatarPinataCompetitor_meInstTick(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitorInstall();  // native only: the getter put on the native object factory

// entity_avatar_pinata_competitor_anim.cpp
void entityAvatarPinataCompetitorCreateTables(avatar::avatarInst_s* competitor);
uint32_t entityAvatarPinataCompetitorSetAnimState(avatar::avatarInst_s* competitor, int32_t state, int32_t wait);
uint32_t entityAvatarPinataCompetitorPlayAnim(avatar::avatarInst_s* avatar, const char* name, const char* blend);
void entityAvatarPinataCompetitor_meGetAnimAids(avatar::avatarInst_s* inst, const char* name, char* animAid, char* eventsAid);
void entityAvatarPinataCompetitor_meChooseRival(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meInitMoveAnims(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickTrackAnimState(avatar::avatarInst_s* inst, float speed);
void entityAvatarPinataCompetitor_meTickMoveAnim(avatar::avatarInst_s* inst, float unused, float speed);

// entity_avatar_pinata_competitor_ai.cpp
void entityAvatarPinataCompetitor_meAddToRankSlots(avatar::avatarInst_s* inst, uint32_t lane, uint32_t first, uint32_t start, float amount);
void entityAvatarPinataCompetitor_meScoreLaneItemsAndRivals(avatar::avatarInst_s* inst, uint32_t lane, uint32_t cell);
float* entityAvatarPinataCompetitor_meGetAiSkillParams(avatar::avatarInst_s* inst, float* laneDistance, float* slotWeight, float* drift, float* rank, float* behind, float* clear, float* ahead, float* hazard);
void entityAvatarPinataCompetitor_meScoreLaneHazards(avatar::avatarInst_s* inst, float amount);
void entityAvatarPinataCompetitor_meScoreLanes(avatar::avatarInst_s* inst, uint32_t lane, uint32_t cell, uint32_t next);
int32_t entityAvatarPinataCompetitor_meChooseAiLane(avatar::avatarInst_s* inst);

// entity_avatar_pinata_competitor_netsync.cpp
uint32_t entityAvatarPinataCompetitorNetSyncMessageHandler(live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t offset, const live::liveNetworkAddress_s* address, void* context);

// entity_avatar_pinata_contract/entity_avatar_pinata_contract_netsync.cpp (the competitor's functions there)
void entityAvatarPinataCompetitor_meKillEffect(avatar::avatarInst_s* inst, uint32_t slot);
void entityAvatarPinataCompetitor_meCheer(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meDisappoint(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meResetReactions(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_mePlayRandomCheer(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_mePlayRandomDisappointment(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meSetRank(avatar::avatarInst_s* inst, uint32_t rank);
void entityAvatarPinataCompetitor_meTickCheerAtTarget(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meSetMode(avatar::avatarInst_s* inst, uint32_t mode);
float entityAvatarPinataCompetitor_meGetSpeed(avatar::avatarInst_s* inst, uint32_t leftover);
uint32_t entityAvatarPinataCompetitor_meGetNeighbour(avatar::avatarInst_s* inst, Ptr<avatar::avatarInst_s>* neighbour, uint32_t* behind);
void entityAvatarPinataCompetitor_meSetDriveMode(avatar::avatarInst_s* inst, uint32_t mode, uint32_t force);
void entityAvatarPinataCompetitor_meGetLocalPos(avatar::avatarInst_s* inst, ml::mlVec* pos, uint32_t noOffset);
void entityAvatarPinataCompetitor_meTakePlace(avatar::avatarInst_s* inst, uint32_t effect, uint32_t how);
void entityAvatarPinataCompetitor_meTickPadThrottle(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickShoveButtons(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickDriveMode(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickDrive(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meSetSlipState(avatar::avatarInst_s* inst, uint32_t state, uint32_t force);
void entityAvatarPinataCompetitor_meKnock(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickDrafting(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickRacerAhead(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickSlip(avatar::avatarInst_s* inst);
uint32_t entityAvatarPinataCompetitor_meSetLaneState(avatar::avatarInst_s* inst, uint32_t state, uint32_t keep, uint32_t force, uint32_t quiet);
void entityAvatarPinataCompetitor_meTickAi(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickLane(avatar::avatarInst_s* inst);
void entityAvatarPinataCompetitor_meTickRace(avatar::avatarInst_s* inst, ml::mlVec* pos);
void entityAvatarPinataCompetitor_meSetState(avatar::avatarInst_s* inst, uint32_t state);

}  // namespace detip::native::entity
