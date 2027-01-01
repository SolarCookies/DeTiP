#pragma once

// entity_scenecontrol_pinata_competitionshow, native: the competition show scene controller's functions and the two race
// helpers the original keeps in the show's file (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionshow_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::live {

struct liveSessionUser_s;     // a message's sender (game/live)
struct liveNetworkAddress_s;  // the sender's address (game/live)

}  // namespace detip::native::live

namespace detip::native::marker {

struct markerList_s;

}  // namespace detip::native::marker

namespace detip::native::ui {

struct uiJudgeSelection_s;  // the judge selection scene (ui scene 101)

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataCompetitionRace2Inst_s;  // the race (entity_scenecontrol_pinata_competitionrace2)

// The race's helpers.
void competitionRace2Finish(entitySceneControlPinataCompetitionRace2Inst_s* race);
void competitionRace2ButtonPromptCallback(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t prompt, uint32_t player);

// The show.
void entitySceneControlPinataCompetitionShow_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entitySceneControlPinataCompetitionShowClassFuncGet();
int32_t entitySceneControlPinataCompetitionShow_meInstConstruct(entitySceneControlPinataCompetitionShowInst_s* inst, const entitySceneControlPinataCompetitionShowParams_s* params, int32_t isSerialising);
void entitySceneControlPinataCompetitionShow_meInstDestruct(entitySceneControlPinataCompetitionShowInst_s* inst);
void entitySceneControlPinataCompetitionShow_meInstMessage(entitySceneControlPinataCompetitionShowInst_s* inst, obj::objMsg_s* msg);
void entitySceneControlPinataCompetitionShow_meInstTick(entitySceneControlPinataCompetitionShowInst_s* inst);
void competitionShowSoundPlay(entitySceneControlPinataCompetitionShowInst_s* show, uint32_t index);
void competitionShowSoundsTick(entitySceneControlPinataCompetitionShowInst_s* show);
void competitionShowSendResult(entitySceneControlPinataCompetitionShowInst_s* show);
uint32_t competitionShowLiveMessageHandler(live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* address, void* context);
void competitionShowPickFromList(const char* list, char* out);
void competitionShowTickCutscene(entitySceneControlPinataCompetitionShowInst_s* show);
int32_t entitySceneControlPinataCompetitionShow_meSortContenderList_GreatestComparisonValue(const void* a, const void* b);
int32_t entitySceneControlPinataCompetitionShow_meSortContenderList_LeastComparisonValue(const void* a, const void* b);
void meAddContender(entitySceneControlPinataCompetitionShowInst_s* show, marker::markerList_s* markers);
void meSetShowMode(entitySceneControlPinataCompetitionShowInst_s* show, uint32_t mode);
void competitionShowJudgeStateCallback(void* context, uint32_t judge, uint32_t state);
void competitionShowJudgeEventCallback(void* context, uint32_t value, uint32_t event);
void competitionShowButtonPromptCallback(void* context, uint32_t prompt, uint32_t player);
void entitySceneControlPinataCompetitionShow_meSortContenderList(entitySceneControlPinataCompetitionShowInst_s* show);
void entitySceneControlPinataCompetitionShow_meDisplayResults(entitySceneControlPinataCompetitionShowInst_s* show, uint32_t round, uint32_t character);
void competitionShowSetStage(entitySceneControlPinataCompetitionShowInst_s* show, uint32_t stage);
void competitionShowJudgeSelectionClosedCallback(void* context, ui::uiJudgeSelection_s* selection);
void competitionShowOpenJudgeSelection(entitySceneControlPinataCompetitionShowInst_s* show);
void competitionShowContendersReactToResults(entitySceneControlPinataCompetitionShowInst_s* show);
void competitionShowCreateCompetitors(entitySceneControlPinataCompetitionShowInst_s* show, marker::markerList_s* markers);
void competitionShowCreateCrowd(entitySceneControlPinataCompetitionShowInst_s* show, marker::markerList_s* markers);
void competitionShowAwardResults(entitySceneControlPinataCompetitionShowInst_s* show);
void competitionShowShowResults(entitySceneControlPinataCompetitionShowInst_s* show);

// The show's getter handed to the class table (native only, unmarked).
void entitySceneControlPinataCompetitionShowInstall();

}  // namespace detip::native::entity::scenecontrol
