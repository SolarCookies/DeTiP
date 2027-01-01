#pragma once

// entity_scenecontrol_pinata_mate_netsync, native: the mate scene controller's net sync functions (each marked with its
// guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataMateInst_s;

void entitySceneControlPinataMateNetSyncTick();
uint32_t entitySceneControlPinataMateNetSyncGetActorIdsToMate(const obj::gameIdComplete_s* uid, obj::gameIdComplete_s* first, obj::gameIdComplete_s* second, uint8_t* script);
entitySceneControlPinataMating_s* meGetMatingByUid(const obj::gameIdComplete_s* uid, int32_t* index);
void entitySceneControlPinataMateNetSyncSendStartMinigame(uint32_t key, entitySceneControlPinataMateInst_s* inst, avatar::avatarInst_s* first, avatar::avatarInst_s* second, uint64_t script);
void entitySceneControlPinataMate_meHandleStartMinigame(live::liveMsg_s* msg, uint32_t offset);
void entitySceneControlPinataMateNetSyncSendCompletedMinigame(const obj::gameIdComplete_s* uid, uint32_t success, uint32_t a, uint32_t b, uint32_t c);
void entitySceneControlPinataMate_meHandleMinigameCompleted(live::liveMsg_s* msg, uint32_t offset);
void entitySceneControlPinataMate_meHandleLaunchCutSceneAlert(live::liveMsg_s* msg, uint32_t offset);
void entitySceneControlPinataMate_meHandleCutSceneFinished(live::liveMsg_s* msg, uint32_t offset);
void entityAvatarSceneControlPinataMateNetSyncSendInterruptCutScene(uint32_t key, entitySceneControlPinataMateInst_s* inst, uint32_t interrupt);
void entityAvatarSceneControlPinataMateNetSyncSendLaunchTroubleAlert(uint32_t key, avatar::avatarInst_s* avatar);
uint32_t entitySceneControlPinataMate_meMateNetSyncMsgHandler(const void* inst, live::liveMsg_s* msg, uint32_t offset);

}  // namespace detip::native::entity::scenecontrol
