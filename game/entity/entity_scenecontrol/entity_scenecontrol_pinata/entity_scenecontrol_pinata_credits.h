#pragma once

// entity_scenecontrol_pinata_credits, native: the credits scene controller's functions and the competition show's
// helpers the original keeps in the credits' file (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

struct uiXuiObject_s;

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// The show's helpers.
int32_t creditsCompareWords(const void* a, const void* b);
void creditsBorderSetSubState6();
ui::uiXuiObject_s* CreditsBorder__MeEnsureCreditsBorder(uint32_t handle);
void creditsSetPlayerPrompt(entitySceneControlPinataCompetitionShowInst_s* show, uint32_t unused, uint64_t xuid);
void creditsRestoreTextures(entitySceneControlPinataCompetitionShowInst_s* show);
int32_t creditsIdInSet(uint32_t id);
uint32_t creditsLobbyPlayerValue(entitySceneControlPinataCompetitionShowInst_s* unused, uint32_t stat, uint32_t slot);

// The credits.
obj::objFunc_s* entitySceneControlPinataCreditsClassFuncGet();
int32_t entitySceneControlPinataCredits_meInstConstruct(entitySceneControlPinataCreditsInst_s* inst, const entitySceneControlPinataCreditsParams_s* params, int32_t isSerialising);
void entitySceneControlPinataCredits_meInstDestruct(entitySceneControlPinataCreditsInst_s* inst);
void entitySceneControlPinataCredits_meInstMessage(entitySceneControlPinataCreditsInst_s* inst, obj::objMsg_s* msg);
void entitySceneControlPinataCredits_meInstTick(entitySceneControlPinataCreditsInst_s* inst);
void entitySceneControlPinataCredits_meSetupCursor(entitySceneControlPinataCreditsInst_s* inst);
void meCreditsFinishedCallback(entitySceneControlPinataCreditsInst_s* inst);
void meCreditsAnimalStopAndIdle(avatar::avatarInst_s* avatar);
void meSetCreditsModeEnd(entitySceneControlPinataCreditsInst_s* inst);
void meSetCreditsMode(entitySceneControlPinataCreditsInst_s* inst, uint32_t mode);
void meOpenButtonMenu(entitySceneControlPinataCreditsInst_s* inst);
void meTickMusic(entitySceneControlPinataCreditsInst_s* inst);
void meCreditGetCameraPoint(entitySceneControlPinataCreditsInst_s* inst, ml::mlVec* pos, ml::mlVec* target);
void meEntitySceneControlPinataCreditsFinished(entitySceneControlPinataCreditsInst_s* inst, uint32_t how, uint32_t autosave);
void meOpenCreditsBubble(entitySceneControlPinataCreditsInst_s* inst, const char* text);
int32_t creditsAddAnimal(entitySceneControlPinataCreditsInst_s* inst, const ml::mlVec* pos);
int32_t creditsCameraInGarden(entitySceneControlPinataCreditsInst_s* inst, ml::mlVec* out);
int32_t creditsFindAnimalSpot(avatar::avatarInst_s* avatar, ml::mlVec* out);
void creditsAnimalStartCredits(entitySceneControlPinataCreditsInst_s* inst, avatar::avatarInst_s* avatar);
void creditsAnimalRemoved(entitySceneControlPinataCreditsInst_s* inst, avatar::avatarInst_s* avatar);
void creditsAnimalChosen(entitySceneControlPinataCreditsInst_s* inst, avatar::avatarInst_s* avatar);
void creditsGatherAnimals(entitySceneControlPinataCreditsInst_s* inst);
int32_t creditsPickNextAnimal(entitySceneControlPinataCreditsInst_s* inst);
void creditsTickAnimals(entitySceneControlPinataCreditsInst_s* inst);
void creditsCardClosed(entitySceneControlPinataCreditsInst_s* inst);
void creditsAnimalReturn(entitySceneControlPinataCreditsInst_s* inst, avatar::avatarInst_s* avatar, uint32_t anywhere, uint32_t warp);
void creditsAnimalFlee(entitySceneControlPinataCreditsInst_s* inst, avatar::avatarInst_s* avatar);
void creditsAnimalMoveTo(entitySceneControlPinataCreditsInst_s* unused, avatar::avatarInst_s* avatar, const ml::mlVec* pos, uint32_t wander);
void creditsAnimalReact(entitySceneControlPinataCreditsInst_s* unused, avatar::avatarInst_s* avatar);
void creditsAnimalSetWay(entitySceneControlPinataCreditsInst_s* inst, entitySceneControlPinataCreditsAnimal_s* animal, int32_t way);
uint32_t creditsOpenAnimalCard(entitySceneControlPinataCreditsInst_s* inst, entitySceneControlPinataCreditsAnimalRecord_s* record, avatar::avatarInst_s* avatar);

// The credits' getter handed to the class table (native only, unmarked).
void entitySceneControlPinataCreditsInstall();

}  // namespace detip::native::entity::scenecontrol
