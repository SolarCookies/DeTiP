#pragma once

// entity_scenecontrol_pinata_competitionshow, native: the competition show scene controller's instance (2264 bytes on
// the guest) and parameters (960 bytes), laid out from the offsets stage 1 reads (meInstConstruct and the functions
// after it). Names are proposed where the beta gives none.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::cutscene {

struct cutsceneStackNode_s;  // a playing cutscene (stage 1 game/cutscene)

}  // namespace detip::native::cutscene

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::ui {

struct uiXuiObject_s;      // an XUI scene object of the ui system (the show's scenes, the hud)
struct uiCompetitionHud_s;  // the competition hud (CompetitionHud, ui scene 106)
struct uiShowJudgeQueue_s;  // the judge queue (ShowJudgeQueue, ui scene 99)
struct uiShowJudge_s;       // the judge panel (ShowJudge, ui scene 100)
struct uiJudgeTalk_s;       // the scores' judge talk (JudgeTalk, ui scene 102)
struct uiXuiInstance_s;     // an instance a ui scene handle gives (XuiSystem_c::GetInstance)

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

// A looping sound of the competition controllers (100 bytes): its cue's token, its sfx unit (the playing cue is the
// unit's sfxRef, the volume the fade gives its runTimeVolumeScale), the fade's length, the fade left and the sound's
// volume. The race keeps the same records (stage 1 entity_scenecontrol_pinata_competition_sounds.h).
struct competitionShowSound_s {
  uint32_t token;               // +0x00 audioCueHash
  scene::sceneSfxUnit_s unit;   // +0x04
  float fadeLength;             // +0x58
  float fadeLeft;               // +0x5C
  float volume;                 // +0x60
};

// The show's looping sounds.
inline constexpr uint32_t kShowSoundCount = 8;

// A competitor of the show (32 bytes): the value its rank is sorted by (its lobby value for the round, then its
// total), this round's points, its rank (1 the best), its total, its avatar, the judges' seed it shares, whether its tag
// is in the round's tag group and its scores slider.
struct competitionShowEntry_s {
  uint32_t value;            // +0x00
  uint32_t points;           // +0x04
  uint32_t rank;             // +0x08
  uint32_t total;            // +0x0C
  Ptr<avatar::avatarInst_s> avatar;  // +0x10 an entityAvatarPinataCompetitor
  Ptr<uint32_t> judgeSeed;   // +0x14 the show's judgeSeed
  uint32_t tagMatch;         // +0x18
  uint32_t slider;           // +0x1C the competitor's index, its slider of the hud
};

// A contender spot of the show (156 bytes): a marker of type 39's position, direction and name, and the rank whose
// effect plays over it.
struct competitionShowContender_s {
  ml::mlVec pos;      // +0x00
  ml::mlVec dir;      // +0x0C
  char name[128];     // +0x18
  int32_t rank;       // +0x98 the marker's +56
};

// A result the host sent (8 bytes): its round and mode.
struct competitionShowResult_s {
  int32_t round;
  int32_t mode;
};

// A result spot of a rank: a position and a rotation.
struct competitionShowSpot_s {
  ml::mlVec pos;
  ml::mlRot_s rot;
};

// The cutscene lists and formats of the params (128 characters each): the opening's list, the second and first
// between ones, the winner's format (judge number, "big") and the finale's format ("big").
inline constexpr uint32_t kShowCutsceneNameSize = 128;
struct competitionShowCutscenes_s {
  char opening[kShowCutsceneNameSize];   // +0x000 stage 1
  char stage3[kShowCutsceneNameSize];    // +0x080
  char stage2[kShowCutsceneNameSize];    // +0x100
  char winner[kShowCutsceneNameSize];    // +0x180 stage 4
  char finale[kShowCutsceneNameSize];    // +0x200 stage 5
};

// The markers the show reads, records of the scene's marker list (game/marker/marker_types.h, filled by the marker loader
// from the installed json): a contender spot (type 39) with its effect's name and rank, and a crowd member (type 46), an avatar marker
// with the competitor whose icon its placard shows. A competitor (type 21) is a plain marker whose uniqueId is its kind.
using competitionShowContenderMarker_s = marker::marker_ShowContender_Structure_s;

using competitionShowCrowdMarker_s = marker::marker_ShowCrowd_Structure_s;

// entitySceneControlPinataCompetitionShowParams_s: what a show is made from (960 bytes on the guest).
struct entitySceneControlPinataCompetitionShowParams_s {
  scene::sceneControlObjParams_s base;
  uint8_t unknown_D0[8];                // +0x0D0
  int32_t singlePlayer;                 // +0x0D8 1 for a single player show
  uint8_t unknown_DC[4];                // +0x0DC
  uint8_t competitorParamsAid[8];       // +0x0E0
  float modeTimes[5];                   // +0x0E8 modes 3, 4, 5, 7 and 6
  float unknown_FC;                     // +0x0FC
  competitionShowCutscenes_s cutscenes; // +0x100
  uint32_t showTune;                    // +0x380
  uint32_t finaleTune;                  // +0x384
  uint32_t soundTokens[9];              // +0x388 the looping sounds' tokens (+0x398 unused)
  uint32_t buzzToken;                   // +0x3AC
  uint32_t stingToken;                  // +0x3B0
  uint32_t commentToken;                // +0x3B4
  float audioDistanceScale;             // +0x3B8
  uint8_t unknown_3BC[4];               // +0x3BC
};

// entitySceneControlPinataCompetitionShowInst_s: the competition show (2264 bytes on the guest).
struct entitySceneControlPinataCompetitionShowInst_s {
  scene::sceneControlObjInst_s base;
  competitionShowEntry_s entries[4];               // +0x0A0
  Ptr<void> statsIcons[4];                         // +0x120 each competitor's icon asset data, opened on first use
  int32_t roundCharacters[5];                      // +0x130 the judge selection's choices, -1 for none
  uint32_t resolvedCharacters[5];                  // +0x144 each round's character from 382 on
  uint32_t characterIndices[5];                    // +0x158 the same less 382
  uint32_t showTune;                               // +0x16C
  uint32_t finaleTune;                             // +0x170
  uint32_t buzzToken;                              // +0x174
  uint32_t stingToken;                             // +0x178
  uint32_t commentToken;                           // +0x17C
  int32_t tuneRef;                                 // +0x180 the tune pushed on the scene's streams, -1 for none
  competitionShowSound_s sounds[kShowSoundCount];  // +0x184
  uint32_t mode;                                   // +0x4A4
  Ptr<ui::uiXuiObject_s> hudScene;                 // +0x4A8 the results scene object
  Ptr<ui::uiCompetitionHud_s> hud;                 // +0x4AC
  Ptr<ui::uiXuiInstance_s> lists;                  // +0x4B0 the judge selection's scroll lists
  Ptr<ui::uiJudgeTalk_s> scores;                   // +0x4B4
  Ptr<ui::uiShowJudgeQueue_s> judgeQueue;          // +0x4B8
  Ptr<ui::uiShowJudge_s> judgePanel;               // +0x4BC
  uint8_t unknown_4C0[4];                          // +0x4C0
  uint32_t liveHandler;                            // +0x4C4
  uint32_t singlePlayer;                           // +0x4C8
  cam::camVirt_s camera;                           // +0x4CC "scenecontroller"
  uint8_t unknown_544[28];                         // +0x544
  uint8_t competitorParamsAid[8];                  // +0x560
  uint32_t choices;                                // +0x568 the rounds the judge selection chose
  uint32_t judgingOn;                              // +0x56C
  float modeTimes[5];                              // +0x570
  float timer;                                     // +0x584 the mode's time, counted down by the scene's clock
  uint32_t round;                                  // +0x588 the judging round, 0 to 5
  uint32_t winner;                                 // +0x58C the judge whose pick wins
  uint32_t rank;                                   // +0x590
  ds::dsList2_s contenders;                        // +0x594 of competitionShowContender_s
  uint32_t judgeSeed;                              // +0x5A8
  float unknown_5AC;                               // +0x5AC
  Ptr<cutscene::cutsceneStackNode_s> cutscene;          // +0x5B0
  uint32_t stage;                                  // +0x5B4
  uint32_t nextStage;                              // +0x5B8
  competitionShowCutscenes_s cutscenes;            // +0x5BC
  competitionShowSpot_s resultSpots[4];            // +0x83C
  ds::dsList2_s results;                           // +0x89C of competitionShowResult_s
  ds::dsList2_s textures;                          // +0x8B0 of Ptr<glModelTexOverride_s>, the crowd's placards
  ds::dsList2_s lobbyTextures;                     // +0x8C4 of Ptr<glModelTexOverride_s>, the finale's signs
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(competitionShowSound_s) == 100 && sizeof(competitionShowEntry_s) == 32 && sizeof(competitionShowContender_s) == 156);
static_assert(sizeof(entitySceneControlPinataCompetitionShowParams_s) == 960 && offsetof(entitySceneControlPinataCompetitionShowParams_s, cutscenes) == 256 && offsetof(entitySceneControlPinataCompetitionShowParams_s, audioDistanceScale) == 952);
static_assert(sizeof(entitySceneControlPinataCompetitionShowInst_s) == 2264 && offsetof(entitySceneControlPinataCompetitionShowInst_s, sounds) == 388 && offsetof(entitySceneControlPinataCompetitionShowInst_s, mode) == 1188);
static_assert(offsetof(entitySceneControlPinataCompetitionShowInst_s, camera) == 1228 && offsetof(entitySceneControlPinataCompetitionShowInst_s, timer) == 1412 && offsetof(entitySceneControlPinataCompetitionShowInst_s, contenders) == 1428);
static_assert(offsetof(entitySceneControlPinataCompetitionShowInst_s, cutscene) == 1456 && offsetof(entitySceneControlPinataCompetitionShowInst_s, cutscenes) == 1468 && offsetof(entitySceneControlPinataCompetitionShowInst_s, resultSpots) == 2108);
static_assert(offsetof(entitySceneControlPinataCompetitionShowInst_s, results) == 2204 && offsetof(entitySceneControlPinataCompetitionShowInst_s, lobbyTextures) == 2244);
#endif

}  // namespace detip::native::entity::scenecontrol
