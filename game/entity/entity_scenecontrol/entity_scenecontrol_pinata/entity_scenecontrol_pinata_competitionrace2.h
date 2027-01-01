#pragma once

// entity_scenecontrol_pinata_competitionrace2, native: the pinata race scene controller's functions other files call
// (each marked with its guest symbol where it is defined). The class's own steps are file local.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_types.h"
#include "game/obj/obj_types.h"
#include "ml/ml_types.h"

namespace detip::native::live {
struct liveSessionUser_s;
struct liveNetworkAddress_s;
}  // namespace detip::native::live

namespace detip::native::ui {
struct uiXuiObject_s;  // an XUI scene object (game/ui/ui_xui)
}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

ui::uiCompetitionHud_s* CompetitionHud__MeEnsureCompetitionHud(uint32_t handle);
void competitionRace2CompetitorFinishLap(competitionRace2Competitor_s* competitor);
void competitionRace2CompetitorGetGroundPos(const competitionRace2Competitor_s* competitor, uint32_t unused, ml::mlVec* out, const ml::mlVec* pos);
avatar::avatarInst_s* competitionRace2FindCompetitorAt(const competitionRace2Competitor_s* competitor, avatar::avatarInst_s* other);
obj::objFunc_s* entitySceneControlPinataCompetitionRace2ClassFuncGet();
void competitionRace2GetStartPos(ml::mlVec* out, const entitySceneControlPinataCompetitionRace2Inst_s* race);
void competitionRace2TrackItemFree(competitionRace2TrackItem_s* item);
int32_t competitionRace2TrackItemDestroy(competitionRace2TrackItem_s* item);
int32_t competitionRace2CompetitorCollectAt(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* avatar, uint32_t index);
void competitionRace2CompetitorCollect(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* pickup, uint32_t remove);
void competitionRace2CompetitorShowLaps(const competitionRace2Competitor_s* competitor);
int32_t competitionRace2GetHudWindow(const entitySceneControlPinataCompetitionRace2Inst_s* race, float* out);
// Native: the race's garden setup meshes in the renderer's buffers let go (the race's draw makes them, ..._draw.cpp).
void competitionRace2ReleaseSetupMeshes(const entitySceneControlPinataCompetitionRace2Inst_s* race);
avatar::avatarInst_s* competitionRace2FindNearestRival(const entitySceneControlPinataCompetitionRace2Inst_s* race, avatar::avatarInst_s* avatar, uint32_t lane, float* gap);
int32_t competitionRace2CompareRacers(const void* a, const void* b);
void competitionRace2RacerHitTrackItems(entitySceneControlPinataCompetitionRace2Inst_s* race, competitionRace2Racer_s* racer);
void competitionRace2SoundPlay(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t index);
void competitionRace2SoundsTick(entitySceneControlPinataCompetitionRace2Inst_s* race);
uint32_t competitionRace2SetPlayerPrompt(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t unused, uint64_t xuid);
uint32_t entitySceneControlPinataCompetitionRace2_meCompetitionMessageHandler(live::liveSessionUser_s* sender, const uint8_t* msg, uint32_t size, const live::liveNetworkAddress_s* address, void* user);
avatar::avatarInst_s* competitionRace2CreateRacer(entitySceneControlPinataCompetitionRace2Inst_s* race, int32_t tag);
void competitionRace2CompetitorFree(competitionRace2Competitor_s* competitor);
int32_t competitionRace2CompetitorInit(competitionRace2Competitor_s* competitor, avatar::avatarInst_s* avatar, entitySceneControlPinataCompetitionRace2Inst_s* race);
void competitionRace2CompetitorTick(competitionRace2Competitor_s* competitor, const ml::mlVec* pos);
int32_t competitionRace2CompetitorDrop(competitionRace2Competitor_s* competitor, uint32_t thrown, uint32_t send);
avatar::avatarInst_s* competitionRace2FindRacerAhead(const entitySceneControlPinataCompetitionRace2Inst_s* race, avatar::avatarInst_s* avatar, float* gap);
void competitionRace2CreateTrackSpectators(entitySceneControlPinataCompetitionRace2Inst_s* race);
void competitionRace2CreateTrackItems(entitySceneControlPinataCompetitionRace2Inst_s* race);

// A static of the guest's, exported for the show's competitionRace2Finish (stage 1 competitionshow.cpp).
void meSetRaceMode(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t mode);

// The race's fields the race code among the show's functions reads inline (competitionRace2Finish and the button prompt
// callback, stage 1 competitionshow.cpp): its scene, its three looping sounds (+0x19E8, records the show keeps the same
// 100 bytes of as competitionShowSound_s), its hud (+0x192C) and its results scene (+0x1928, which the prompts' choices
// are sent to).
struct competitionShowSound_s;
app::appScene_s* entitySceneControlPinataCompetitionRace2GetScene(entitySceneControlPinataCompetitionRace2Inst_s* race);
competitionShowSound_s* entitySceneControlPinataCompetitionRace2GetSounds(entitySceneControlPinataCompetitionRace2Inst_s* race);
ui::uiCompetitionHud_s* entitySceneControlPinataCompetitionRace2GetHud(entitySceneControlPinataCompetitionRace2Inst_s* race);
ui::uiXuiObject_s* entitySceneControlPinataCompetitionRace2GetResults(entitySceneControlPinataCompetitionRace2Inst_s* race);

// The race's draw (scene pass 0xB0), entity_scenecontrol_pinata_competitionrace2_draw.cpp: no stage 1 version, it was
// raw guest D3D.
void entitySceneControlPinataCompetitionRace2_meInstDraw(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t passMask);

// The race's getter handed to the class table (native only, unmarked). The race has no serialiser of its own.
void entitySceneControlPinataCompetitionRace2Install();

}  // namespace detip::native::entity::scenecontrol
