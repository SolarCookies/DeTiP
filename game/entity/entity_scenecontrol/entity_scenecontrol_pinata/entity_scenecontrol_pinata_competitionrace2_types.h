#pragma once

// entity_scenecontrol_pinata_competitionrace2, native: the pinata race scene controller's structures: its instance
// (6984 bytes on the guest) and parameters (1480), the racers, the tuning block and the anim overrides it copies from its
// parameters and assets, the competitors a racer's avatar carries, the track items and the race's messages. Names
// are the stage 1 ones where it has them and proposed from the offsets it reads otherwise.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cam/cam_types.h"
#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competition_sounds.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_competitionrace2_anim_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "render/render_types.h"

namespace detip::native::asset {

struct assetDbPackageManagerLoadUnit_s;  // a load unit of the package manager (game/asset)

}  // namespace detip::native::asset

namespace detip::native::cutscene {

struct cutsceneStackNode_s;  // a playing cutscene (stage 1 game/cutscene)

}  // namespace detip::native::cutscene

namespace detip::native::db {

struct dbTexture_s;  // a texture asset (game/db)

}  // namespace detip::native::db

namespace detip::native::fx {

struct effectScreenBlur;  // the screen blur effect (stage 1 game/fx, effectScreenBlur)

}  // namespace detip::native::fx

namespace detip::native::ui {

struct uiCompetitionHud_s;  // the race's hud scene object (CompetitionHud)
struct uiXuiScene_s;        // an XUI scene object (XuiClass_Scene)

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataCompetitionRace2Inst_s;

// The race's counts.
inline constexpr uint32_t kRaceRacerCount = 4;
inline constexpr uint32_t kRaceSoundCount = 3;
inline constexpr uint32_t kRaceTextureCount = 15;   // the asset slots +0x154 to +0x18C (two never opened)
inline constexpr uint32_t kRaceAssetCount = 13;     // the parameters' asset ids opened into them
inline constexpr uint32_t kRaceItemRowCount = 4;

// A placement row of the track items (12 bytes): the fraction of a lap it sits at, 0 or less for none.
struct competitionRace2ItemRow_s {
  float lapFraction;
  uint8_t unknown_04[8];
};

// The race's curves are ten keys of a Catmull-Rom spline (mlSplineCatmullRom), the racers' move curves with their scale
// and time.
inline constexpr uint32_t kRaceCurvePoints = 10;
struct competitionRace2MoveTuning_s {
  float keys[kRaceCurvePoints];
  float scale;
  float time;
};

// An AI skill set (meGetAiSkillParams; easy at +0x3C4, hard 32 bytes on): three counts and five scores.
struct competitionRace2SkillTuning_s {
  int32_t rankSlots;
  int32_t slotWeight;
  int32_t laneDistance;
  float drift;
  float behind;
  float clear;
  float ahead;
  float hazard;
};

// A lane tuning set (meScoreLaneItemsAndRivals; easy at +0x40C, hard 32 bytes on).
struct competitionRace2LaneTuning_s {
  float slipstream;      // +0x00 scored behind a racer one lane over
  float slipstreamKeep;  // +0x04
  int32_t rivalReach;    // +0x08 lanes a rival may be away
  float overtake;        // +0x0C scored for a lane with a slower racer close ahead
  int32_t itemReach;     // +0x10 lanes an item may be away
  float item;            // +0x14 scored per track item ahead in reach
  float shoveAvoid;      // +0x18 added to every row when no shove was tried
  float shove;           // +0x1C the chance of a shove
};

// competitionRace2Tuning_s (name proposed): the race's tuning block (1104 bytes), copied from its parameters (+0x138)
// into the instance (+0x2A0). A raw record of the parameters asset: the native loader fills it from the installed json.
// The race reads the camera, items, ground and cluster parts; each racer reads the rest as its course (CourseOf).
struct competitionRace2Tuning_s {
  float cameraAcrossMin;                // +0x000 the camera's sideways reach (from min to max by the racers' spread)
  float cameraAcrossMax;                // +0x004
  ml::mlVec cameraPos;                  // +0x008 the camera's position, y and z added to
  ml::mlRot_s cameraRot;                // +0x014
  competitionRace2ItemRow_s itemRows[kRaceItemRowCount];  // +0x020
  float itemScale;                      // +0x050 the scale track items are made with
  uint8_t unknown_054[4];
  uint32_t cellsPerLap;                 // +0x058 the cells of one lap
  uint32_t rows;                        // +0x05C the rows of the surface grid, the racers' lanes
  uint32_t leadWindow;                  // +0x060 the cells the camera keeps between the first and the last racer
  int32_t wraps;                        // +0x064 the cells wrap at the lap's end
  float lightInterval;                  // +0x068 the wait between two start lights
  uint8_t unknown_06C[4];
  uint8_t racerModelAid[obj::kAidSize]; // +0x070 the racers' model
  float groundUv[2];                    // +0x078 the ground's VS c4.zw
  float groundColour[4];                // +0x080 the ground's PS c253
  float groundCell;                     // +0x090 the ground's PS c252.x (its inverse and half too)
  float groundParam;                    // +0x094 the ground's PS c252.y
  float groundScale[3];                 // +0x098 the ground's PS c251.xyz, each over groundCell
  float baseSpeed;                      // +0x0A4 a racer's speed before its boosts (the hud's speedometers)
  float stepScale;                      // +0x0A8 the step callout's scale
  int32_t cellsAhead;                   // +0x0AC how far ahead the surface under a racer is read
  float driveCurve[kRaceCurvePoints];   // +0x0B0 the start's run up
  float runUp;                          // +0x0D8 the run up's length; the race also leaves this many cells out on each
                                        // side of the cluster surface
  float speedCurve[kRaceCurvePoints];   // +0x0DC the speed over the race's progress
  float topSpeed;                       // +0x104 the finish timer's length
  float coastCurve[kRaceCurvePoints];   // +0x108
  float coastScale;                     // +0x130
  float boost;                          // +0x134 the boost a racer takes leaving drive mode 2
  float coastRise;                      // +0x138
  float coastFall;                      // +0x13C
  competitionRace2MoveTuning_s fly;     // +0x140
  competitionRace2MoveTuning_s swim;    // +0x170
  competitionRace2MoveTuning_s walk;    // +0x1A0 (its scale is also the ground's VS c6.x)
  float knockSpeedCurve[kRaceCurvePoints];  // +0x1D0
  float knockTime;                      // +0x1F8
  float knockBounceStart;               // +0x1FC
  float knockBounceEnd;                 // +0x200
  float knockBounceHeight;              // +0x204
  float laneSlowCurve[kRaceCurvePoints];  // +0x208
  float laneSlowScale;                  // +0x230
  float laneCurve[kRaceCurvePoints];    // +0x234
  float laneTime;                       // +0x25C
  float hopLaneCurve[kRaceCurvePoints];  // +0x260
  float hopCurve[kRaceCurvePoints];     // +0x288
  float hopScale;                       // +0x2B0
  float hopRise;                        // +0x2B4
  float hopFall;                        // +0x2B8
  float slipCurve[kRaceCurvePoints];    // +0x2BC
  float slipScale;                      // +0x2E4
  float slipChargeRise;                 // +0x2E8
  float slipChargeFall;                 // +0x2EC
  float slipRange;                      // +0x2F0 also how far behind a rival still counts, in cells
  float closeRange;                     // +0x2F4
  float slipDelay;                      // +0x2F8
  float slipCooldown;                   // +0x2FC
  uint32_t coastAlways;                 // +0x300
  float windUpCurve[kRaceCurvePoints];  // +0x304
  float windUpTime;                     // +0x32C
  float shoveCurve[kRaceCurvePoints];   // +0x330
  float shoveTime;                      // +0x358
  float recoverCurve[kRaceCurvePoints]; // +0x35C
  float recoverTime;                    // +0x384
  float missCurve[kRaceCurvePoints];    // +0x388
  float missTime;                       // +0x3B0
  float shoveSlowScale;                 // +0x3B4
  uint32_t pointsPerCluster;            // +0x3B8 the cluster surface's points a cluster (its +0x64)
  uint32_t clusterPasses;               // +0x3BC the cluster algorithm's passes
  float clusterBias;                    // +0x3C0
  competitionRace2SkillTuning_s skillEasy;  // +0x3C4
  competitionRace2SkillTuning_s skillHard;  // +0x3E4
  float keepChoiceTime;                 // +0x404
  float keepChoiceScore;                // +0x408
  competitionRace2LaneTuning_s laneEasy;  // +0x40C
  competitionRace2LaneTuning_s laneHard;  // +0x42C
  uint8_t unknown_44C[4];
};

// A racer of the race (56 bytes from +0x1C0): its avatar, its lane's look, the place it finished, its name, xuid and
// user.
struct competitionRace2Racer_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00
  float scale;                       // +0x04 half the track's scale
  ml::mlColour_s colour;             // +0x08
  uint32_t laneParamA;               // +0x0C 4, handed to the avatar's parameters
  uint32_t laneParamB;               // +0x10 1, likewise
  uint32_t place;                    // +0x14 the place it finished, 3 until then
  uint32_t rank;                     // +0x18 its rank on the podium
  uint32_t reverse;                  // +0x1C 4 less its place
  Ptr<char16_t> name;                // +0x20 a wide copy, freed with the race
  uint8_t unknown_24[4];
  uint64_t xuid;                     // +0x28 0 for one not in the session
  uint8_t user;                      // +0x30 its user, 0xFF for none
  uint8_t unknown_31[7];
};

// competitionRace2Competitor_s (name proposed): the race's part of a racer's avatar (entityAvatarPinataCompetitor
// +0x14BC, 72 bytes): the avatars it carries and drops, its laps and spin, and its lap marker.
struct competitionRace2Competitor_s {
  ds::dsList2_s carried;             // +0x00 of avatars (one Ptr a block) it carries
  ds::dsList2_s dropped;             // +0x14 of avatars it dropped, moving on by their velocity
  int32_t laps;                      // +0x28 the drops it has left
  float spin;                        // +0x2C
  float spinRate;                    // +0x30 8 pi
  float radius;                      // +0x34 its avatar's bounding cylinder's radius (stage 1 calls it its height)
  int32_t tag;                       // +0x38 the tag of what it drops
  Ptr<avatar::avatarInst_s> avatar;  // +0x3C
  Ptr<entitySceneControlPinataCompetitionRace2Inst_s> race;  // +0x40
  Ptr<avatar::avatarInst_s> lapMarker;  // +0x44 a prop of tag 904 at its feet; hidden (its draw's hide one up) once done
};

// competitionRace2TrackItem_s (name proposed): a track item (28 bytes, a block of the race's item list).
struct competitionRace2TrackItem_s {
  Ptr<avatar::avatarInst_s> avatar;  // +0x00
  int32_t kind;                      // +0x04 870, 900 or another
  uint32_t lane;                     // +0x08
  uint32_t distance;                 // +0x0C its whole distance along the track, in cells
  Ptr<entitySceneControlPinataCompetitionRace2Inst_s> race;  // +0x10 the race it belongs to
  Ptr<asset::assetDbPackageManagerLoadUnit_s> unitA;  // +0x14 the stats bundles of tag 904
  Ptr<asset::assetDbPackageManagerLoadUnit_s> unitB;  // +0x18 the stats bundles of tag 901
};

// The part of a racer's avatar parameters after its avatarParams_s (entityAvatarPinataCompetitor's, +0x1C8), as the
// race fills it.
struct competitionRace2RacerParams_s {
  int32_t tag;                                 // +0x1C8
  uint32_t mode;                               // +0x1CC the competitor's mode (meSetMode); 4 for a track spectator
  uint32_t padIndex;                           // +0x1D0 its pad, 255 for none
  Ptr<const competitionRace2Tuning_s> tuning;  // +0x1D4 the race's tuning block
  Ptr<entitySceneControlPinataCompetitionRace2Inst_s> race;  // +0x1D8 its owner
  uint32_t laneParamA;                         // +0x1DC
  uint32_t laneParamB;                         // +0x1E0
  uint8_t user;                                // +0x1E4 its lobby user, 0xFF for none
  uint8_t unknown_1E5[3];
  uint32_t slot;                               // +0x1E8 its lobby slot, -1 for none
  uint32_t role;                               // +0x1EC the competitor's role: 0 a racer, 1 watching its rival, 2 cheering
  Ptr<const competitionRace2AnimSpeeds_s> animSpeeds;  // +0x1F0 its tag's row of the race's anim speed table
};

// entitySceneControlPinataCompetitionRace2Params_s: the race's parameters (1480 bytes on the guest).
struct entitySceneControlPinataCompetitionRace2Params_s {
  scene::sceneControlObjParams_s base;
  uint8_t assetAids[kRaceAssetCount][obj::kAidSize];  // +0xD0 the track's textures
  competitionRace2Tuning_s tuning;                   // +0x138
  uint8_t racerParamsAid[obj::kAidSize];             // +0x588 the racers' avatar parameters
  uint8_t trackAid[obj::kAidSize];                   // +0x590 the anim overrides (a misc asset, competitionRace2AnimOverrides_s)
  uint8_t cutsceneAid[obj::kAidSize];                // +0x598 the podium cutscene
  uint32_t tunes[6];                                 // +0x5A0 the tunes' and one shots' hashes
  uint32_t lapSoundToken;                            // +0x5B8
  uint32_t startSoundToken;                          // +0x5BC also the finish's
  float audioDistanceScale;                          // +0x5C0
  uint8_t unknown_5C4[4];
};

// entitySceneControlPinataCompetitionRace2Inst_s: the race (6984 bytes on the guest).
struct entitySceneControlPinataCompetitionRace2Inst_s {
  scene::sceneControlObjInst_s base;
  ml::mlMtx44 lastShadowUv;                         // +0x0A0 the shadow's UV transform of the frame before
  ml::mlMtx44 lastShadowViewProj;                   // +0x0E0 the shadow's view projection of the frame before
  uint32_t lastShadowValid;                         // +0x120
  uint32_t startTune;                               // +0x124 pushed by the start lights
  uint32_t raceTune;                                // +0x128 pushed when the racers go
  uint32_t podiumTune;                              // +0x12C pushed at the podium
  uint32_t finishOneShot;                           // +0x130 the first finisher's one shot
  uint32_t lightOneShot;                            // +0x134 each start light's one shot
  uint32_t unknown_138;                             // +0x138 the sixth hash of the parameters
  uint8_t unknown_13C[8];
  render::BufferId groundVertices;                  // +0x144 the ground grid meSetupDirectXStuff makes
  render::BufferId groundIndices;                   // +0x148
  render::TextureId layoutTexture;                  // +0x14C the surface layout
  render::TextureId bankTexture;                    // +0x150 read by the vertex shaders
  Ptr<db::dbTexture_s> textures[kRaceTextureCount];  // +0x154 the track's textures
  Ptr<Ptr<uint32_t>> surfaceGrid;                   // +0x190 rows of cellsPerLap words
  uint32_t surfaceSeed;                             // +0x194 the cluster surface's cells' seed (the competition's +28)
  uint32_t pointSeed;                               // +0x198 the cluster surface's points' seed (the competition's +24)
  float scale;                                      // +0x19C the track's scale
  float mapScale;                                   // +0x1A0 the hud map's scale
  float floatMax;                                   // +0x1A4 FLT_MAX
  float floatMin;                                   // +0x1A8 FLT_MIN
  int32_t windowFront;                              // +0x1AC the cells the track keeps, in front
  int32_t windowBack;                               // +0x1B0 and behind
  int32_t wrapCell;                                 // +0x1B4 where pieces of kind 23 wrap next (171 at first)
  int32_t trackPiecesPlaced;                        // +0x1B8
  uint8_t unknown_1BC[4];
  competitionRace2Racer_s racers[kRaceRacerCount];  // +0x1C0
  competitionRace2Tuning_s tuning;                  // +0x2A0
  competitionRace2AnimOverrides_s animOverrides;    // +0x6F0 the anim overrides, right after the tuning (RaceAnimSpeeds)
  uint8_t unknown_1918[4];
  int32_t mode;                                     // +0x191C meSetRaceMode's
  float startTimer;                                 // +0x1920
  uint32_t messageHandler;                          // +0x1924 the live inbox's handle
  Ptr<ui::uiXuiScene_s> results;                       // +0x1928 the results scene's object
  Ptr<ui::uiCompetitionHud_s> hud;                  // +0x192C
  float lightTimer;                                 // +0x1930
  uint8_t unknown_1934[4];
  uint8_t racerParamsAid[obj::kAidSize];            // +0x1938
  int32_t laps;                                     // +0x1940
  uint32_t nextPlace;                               // +0x1944
  uint32_t finished;                                // +0x1948
  int32_t startsIdle;                               // +0x194C
  ds::dsList2_s items;                              // +0x1950 of competitionRace2TrackItem_s
  int32_t leadLap;                                  // +0x1964
  uint32_t unknown_1968;                            // +0x1968 cleared at construction
  cam::camVirt_s camera;                            // +0x196C its +0x70 and +0x74 the focus callback and its data
  int32_t tuneRef;                                  // +0x19E4 the pushed tune on the stream stack, -1 for none
  competitionLoopingSound_s sounds[kRaceSoundCount];  // +0x19E8 the start, the lap and the finish
  ml::mlVec startPos;                               // +0x1B14 the camera's focus
  uint8_t cutsceneAid[obj::kAidSize];               // +0x1B20
  Ptr<cutscene::cutsceneStackNode_s> cutscene;           // +0x1B28 the podium cutscene
  uint8_t unknown_1B2C[4];
  ds::dsList2_s texOverrides;                       // +0x1B30 of Ptr<gl::glModelTexOverride_s>
  Ptr<fx::effectScreenBlur> blur;                 // +0x1B44 the results' screen blur
};

// A helper marker along the track (type 45, a marker record): an avatar marker with the tag of the helper it stands for.
using competitionRace2HelperMarker_s = marker::marker_RaceHelper_Structure_s;

// The block the race's hud scene is made with (its CreateScene init's data): its +4 1 and the hud's button prompt
// callback (competitionRace2ButtonPromptCallback, stage 1 competitionshow.cpp).
using competitionRace2PromptFunc = void (*)(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t prompt, uint32_t player);
struct competitionRace2HudInit_s {
  uint8_t unknown_00[4];
  uint32_t unknown_04;
  Fn<competitionRace2PromptFunc> callback;
};

// A row of the results screen (24 bytes): the place (one up), the racer's name and xuid.
struct competitionResultsRow_s {
  uint32_t place;
  Ptr<const char16_t> name;
  uint64_t xuid;
  uint8_t unknown_10[8];
};

// The block the results scene is made with (its CreateScene init's data): the player prompt and border callbacks, the
// race, and the rows.
using competitionResultsPromptFunc = uint32_t (*)(entitySceneControlPinataCompetitionRace2Inst_s* race, uint32_t unused, uint64_t xuid);
using competitionResultsBorderFunc = void (*)();
struct competitionResultsInit_s {
  Fn<competitionResultsPromptFunc> prompt;
  Fn<competitionResultsBorderFunc> border;
  Ptr<entitySceneControlPinataCompetitionRace2Inst_s> race;
  uint32_t unknown_0C;
  Ptr<ds::dsList2_s> rows;
};

// The race's live messages: the results (message 438, three words a racer) and a drop (message 446).
struct competitionRace2ResultsMsg_s {
  uint32_t place[kRaceRacerCount];
  uint32_t rank[kRaceRacerCount];
  uint32_t reverse[kRaceRacerCount];
};

struct competitionRace2DropMsg_s {
  uint32_t hudSlot;
  ml::mlVec pos;
  ml::mlVec velocity;
  uint32_t thrown;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(competitionRace2Tuning_s) == 1104 && offsetof(competitionRace2Tuning_s, cellsPerLap) == 0x58 && offsetof(competitionRace2Tuning_s, baseSpeed) == 0xA4);
static_assert(offsetof(competitionRace2Tuning_s, runUp) == 0xD8 && offsetof(competitionRace2Tuning_s, coastScale) == 0x130 && offsetof(competitionRace2Tuning_s, walk) == 0x1A0);
static_assert(offsetof(competitionRace2Tuning_s, hopScale) == 0x2B0 && offsetof(competitionRace2Tuning_s, pointsPerCluster) == 0x3B8 && offsetof(competitionRace2Tuning_s, coastCurve) == 0x108 && offsetof(competitionRace2Tuning_s, shoveSlowScale) == 0x3B4 && offsetof(competitionRace2Tuning_s, skillHard) == 0x3E4 && offsetof(competitionRace2Tuning_s, keepChoiceTime) == 0x404 && offsetof(competitionRace2Tuning_s, laneEasy) == 0x40C);
static_assert(sizeof(competitionRace2Racer_s) == 56 && offsetof(competitionRace2Racer_s, name) == 32 && offsetof(competitionRace2Racer_s, xuid) == 40 && offsetof(competitionRace2Racer_s, user) == 48);
static_assert(sizeof(competitionRace2Competitor_s) == 72 && offsetof(competitionRace2Competitor_s, laps) == 40 && offsetof(competitionRace2Competitor_s, lapMarker) == 68);
static_assert(sizeof(competitionRace2HudInit_s) == 12 && sizeof(competitionResultsRow_s) == 24 && sizeof(competitionResultsInit_s) == 20);
static_assert(sizeof(competitionRace2TrackItem_s) == 28 && sizeof(competitionRace2RacerParams_s) == 44);
static_assert(sizeof(entitySceneControlPinataCompetitionRace2Params_s) == 1480 && offsetof(entitySceneControlPinataCompetitionRace2Params_s, tuning) == 312);
static_assert(offsetof(entitySceneControlPinataCompetitionRace2Params_s, racerParamsAid) == 1416 && offsetof(entitySceneControlPinataCompetitionRace2Params_s, audioDistanceScale) == 1472);
static_assert(sizeof(entitySceneControlPinataCompetitionRace2Inst_s) == 6984 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, textures) == 340 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, surfaceGrid) == 400);
static_assert(sizeof(competitionRace2AnimOverrides_s) == 4648 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, animOverrides) == offsetof(entitySceneControlPinataCompetitionRace2Inst_s, tuning) + sizeof(competitionRace2Tuning_s));
static_assert(offsetof(entitySceneControlPinataCompetitionRace2Inst_s, racers) == 448 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, tuning) == 672 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, animOverrides) == 1776);
static_assert(offsetof(entitySceneControlPinataCompetitionRace2Inst_s, mode) == 6428 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, hud) == 6444 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, items) == 6480);
static_assert(offsetof(entitySceneControlPinataCompetitionRace2Inst_s, camera) == 6508 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, sounds) == 6632 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, startPos) == 6932);
static_assert(offsetof(entitySceneControlPinataCompetitionRace2Inst_s, cutscene) == 6952 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, texOverrides) == 6960 && offsetof(entitySceneControlPinataCompetitionRace2Inst_s, blur) == 6980);
#endif

}  // namespace detip::native::entity::scenecontrol
