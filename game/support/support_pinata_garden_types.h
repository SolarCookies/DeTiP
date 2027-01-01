#pragma once

// support_pinata_garden, native: the structures of the garden group's support files (support_pinata_stage,
// support_pinata_fight, support_pinata_competition, support_pinata_marker, support_pinata_flighttarget,
// support_pinata_house, support_pinata_scene, support_pinata_script, support_pinata_hit,
// support_pinata_clusteredsurface, support_pinata_diggablesurface and support_pinata_entrance).
//
// Fields keep the guest's order; names come from the serialisers' strings where there are any and are proposed
// otherwise. In 32 bit pointer mode every structure has the guest's layout, checked at the end.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_pinata_competition_types.h"
#include "game/support/support_pinata_fight_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;  // a scene (sceneMainWorkspace_s)

}  // namespace detip::native::app

namespace detip::native::astar {

struct aStarInst_s;  // a path search (game/astar)

}  // namespace detip::native::astar

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl, glModelTexOverrideAlloc)

}  // namespace detip::native::gl

namespace detip::native::scene {

struct sceneAStarWorkspace_s;  // the scene's A* graph and node states (scene_astar_types.h)
struct sceneControlObjInst_s;  // a scene controller (scene_control_types.h)
struct scenePathObject_s;      // what an avatar occupies the A* graph with (scene_region_types.h)

}  // namespace detip::native::scene

namespace detip::native::ui {

struct uiCompetitionLobby_s;  // the competition lobby scene (stage 1 game/ui, XuiCompetitionLobby)

}  // namespace detip::native::ui

namespace detip::native::support {

// ---------------------------------------------------------------------------------------------------------------------
// The stage (support_pinata_stage.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataStageSide_s: one actor's side of a stage (36 bytes, supportPinataStageSide_Serialise): the actor, where
// it stands, the arc its audience may stand in and the distances of its audience and of its stand from the centre.
struct supportPinataStageSide_s {
  Ptr<avatar::avatarInst_s> actor;  // +0x00
  ml::mlVec standingWp;             // +0x04 where the actor stands
  float minAngle;                   // +0x10 the free arc for its audience, narrowed as spots are handed out
  float maxAngle;                   // +0x14
  float audienceDistance;           // +0x18
  float standDistance;              // +0x1C
  float size;                       // +0x20 the actor's scale times its z scale
};

// The sides of a stage.
inline constexpr uint32_t kStageSides = 2;

// supportPinataStage_s: the stage two actors perform on (136 bytes, supportPinataStage_Serialise).
struct supportPinataStage_s {
  supportPinataStageSide_s sides[kStageSides];   // +0x00
  ml::mlVec centre;                              // +0x48 "centreWp"
  uint32_t randomAngle;                          // +0x54 the standing waypoints face a random way rather than each other
  uint32_t exclusionOn;                          // +0x58 "excluded"
  uint32_t isSolid;                              // +0x5C
  float pathCycle;                               // +0x60 "cycle": where along the path the centre lies
  uint32_t generatedStandWps;                    // +0x64
  Ptr<app::appScene_s> scene;                    // +0x68
  Ptr<scene::sceneAStarWorkspace_s> sceneAStar;  // +0x6C the scene's graph
  Ptr<astar::aStarInst_s> aStar;                 // +0x70 the stage's own path search
  Ptr<ds::dsList_s> path;                        // +0x74 aStarPathUnit_s blocks, not saved
  uint32_t useActorScale;                        // +0x78 the stand distances scaled by each actor's size
  uint32_t useMultipleRegions;                   // +0x7C the region comes from each actor's body instead
  int32_t regionId;                              // +0x80 the A* region a standing waypoint must lie in
  uint32_t builtPath;                            // +0x84
};

// ---------------------------------------------------------------------------------------------------------------------
// The entrance (support_pinata_entrance.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataEntranceEntry_s (name proposed): a target of the entrance in use (8 bytes, the "inUse" list's block):
// the target's handle and the avatar using it ("inUseUser").
struct supportPinataEntranceEntry_s {
  Ptr<ds::dsHandleUnit_s> target;
  Ptr<avatar::avatarInst_s> user;
};

// supportPinataEntrance_s: a garden entrance (28 bytes, supportPinataEntrance_Serialise): its avatar, the targets in
// use and its path object in the scene's A* paths.
struct supportPinataEntrance_s {
  Ptr<avatar::avatarInst_s> avatar;              // +0x00
  ds::dsList2_s inUse;                           // +0x04 supportPinataEntranceEntry_s blocks
  Ptr<scene::scenePathObject_s> pathObject;      // +0x18
};

// ---------------------------------------------------------------------------------------------------------------------
// The clustered surface (support_pinata_clusteredsurface.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The clusters' points: ten clusters of ten points (row and column, both floats).
inline constexpr uint32_t kClusterPointsMax = 10;
inline constexpr uint32_t kClustersMax = 10;

// The growth state the stage keeps per cluster (8 bytes from +24): only the first word is read, nonzero once the
// cluster stops growing. Nine fit before +96; a tenth cluster's word would be the word at +96 (unknown_60).
inline constexpr uint32_t kClusterStates = 9;

struct supportPinataClusteredSurfaceCluster_s {
  int32_t done;
  uint32_t unknown_04;
};

struct supportPinataClusteredSurfacePoint_s {
  float row;
  float column;
};

// supportPinataClusteredSurface_s (name proposed): a surface split into clusters (the clustered effects of the race
// tracks): a grid of cells, each owned by a cluster, and random points per cluster the clusters grow from. Laid out
// as far as the support code reaches it (936 bytes).
struct supportPinataClusteredSurface_s {
  int32_t height;                                               // +0x00 the grid's rows
  int32_t width;                                                // +0x04 its columns
  uint32_t unknown_08;
  int32_t clusters;                                             // +0x0C
  uint32_t overflowCluster;                                     // +0x10 a cell's cluster when every cluster is full
  uint32_t unknown_14;
  supportPinataClusteredSurfaceCluster_s clusterState[kClusterStates];  // +0x18
  uint32_t unknown_60;                                          // +0x60
  int32_t pointsPerCluster;                                     // +0x64
  float step;                                                   // +0x68 how far a growth step walks
  uint32_t unknown_6C;
  Ptr<uint32_t> grid;                                           // +0x70 a word per cell, its cluster
  uint32_t seed;                                                // +0x74
  float cellsLeftOver;                                          // +0x78 counted down as overflow cells are handed out
  float cellsPerCluster;                                        // +0x7C
  float timer;                                                  // +0x80
  uint32_t timerCount;                                          // +0x84
  supportPinataClusteredSurfacePoint_s points[kClustersMax][kClusterPointsMax];  // +0x88
};

// ---------------------------------------------------------------------------------------------------------------------
// The competitions (support_pinata_competition.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The competition workspace (supportPinataCompetitionWorkspace_s) is in support_pinata_competition_types.h.

// The lobby's slots.
inline constexpr uint32_t kCompetitionLobbySlots = 4;

// ---------------------------------------------------------------------------------------------------------------------
// The house (support_pinata_house.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataHouseOverride_s (name proposed): a texture override a house's prop took (16 bytes, a node of the mating
// workspace's override list).
struct supportPinataHouseOverride_s {
  Ptr<supportPinataHouseOverride_s> prev;           // +0x00
  Ptr<supportPinataHouseOverride_s> next;           // +0x04 (briefly the texture while the override is made)
  Ptr<gl::glModelTexOverride_s> override;           // +0x08
  Ptr<avatar::avatarInst_s> avatar;                 // +0x0C the prop
};

// The callback the scene leaves to end a mating instead of popping the interior scene.
using supportPinataHouseMatingCallback = void (*)(void* arg);

// supportPinataHouseMating_s (name proposed): the house mating workspace (the guest's static block at 0x83D1B9A4): the
// two tags, whether a mating runs, the two pinatas and the house, the viewing flag, the scene's callback and its
// argument, and the list of texture overrides the houses' props took (a pseudo node whose next is the first).
struct supportPinataHouseMating_s {
  int32_t tagA;                                     // +0x00
  int32_t tagB;                                     // +0x04
  uint32_t active;                                  // +0x08
  Ptr<avatar::avatarInst_s> a;                      // +0x0C
  Ptr<avatar::avatarInst_s> b;                      // +0x10
  Ptr<avatar::avatarInst_s> house;                  // +0x14
  uint32_t viewing;                                 // +0x18 the interior is only viewed
  Fn<supportPinataHouseMatingCallback> callback;    // +0x1C
  Ptr<void> callbackArg;                            // +0x20
  supportPinataHouseOverride_s overrides;           // +0x24 its prev and next only
};

// ---------------------------------------------------------------------------------------------------------------------
// The scene (support_pinata_scene.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataSceneMusicBlock_s (name proposed): the block at g_musicPlayer (0x83D1DCA8): the main ambient tune's
// controller and the mini game's, and beside them the mate mini game's and the mate cut scene's uids.
struct supportPinataSceneMusicBlock_s {
  Ptr<scene::sceneControlObjInst_s> ambientMain;       // +0x00
  Ptr<scene::sceneControlObjInst_s> ambientMinigame;   // +0x04
  uint32_t unknown_08;                                 // +0x08
  obj::gameIdComplete_s minigameUid;                   // +0x0C
  obj::gameIdComplete_s cutsceneUid;                   // +0x12
};

// ---------------------------------------------------------------------------------------------------------------------
// The fights (support_pinata_fight.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The fight settings record (supportPinataFightGlobal_s) is in support_pinata_fight_types.h.

// The attacker powers the object strength table gives a row of hits for (1 to 16): the fight ability, capped.
inline constexpr uint32_t kFightBreakPowers = 16;

// supportPinataFightObjectStrengthLevel_s: a row of the object strength table, an object's break level: the hits an
// attacker of each power takes to break it (hits[power - 1]; 0 or less: it cannot).
struct supportPinataFightObjectStrengthLevel_s {
  int32_t hits[kFightBreakPowers];
};

// supportPinataFightObjectStrengthTable_s: the object strength table's asset ("obj_strength_table",
// aid_xlsdata_pinata_fight_objectstrength, installed as content/xlsdata/<name>.csv: a row per level from 0, the
// columns "power 1" to "power 16"), the data assetManOpen gives for it.
struct supportPinataFightObjectStrengthTable_s {
  std::vector<supportPinataFightObjectStrengthLevel_s> levels;
};

// ---------------------------------------------------------------------------------------------------------------------
// The markers (support_pinata_marker.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The pinata game's marker types the support code places (marker_Common_Structure_s.markerId) and their records, as
// far as the support code reads them. Raw asset records: the marker module's loader fills them from the installed
// level data in this layout.
inline constexpr uint16_t kMarkerTypeMoldObject = 25;
inline constexpr uint16_t kMarkerTypeCutsceneAnimal = 26;
inline constexpr uint16_t kMarkerTypeBackgroundProp = 28;
inline constexpr uint16_t kMarkerTypeStart = 31;

// The marker records the pinata markers code reads (game/marker/marker_types.h): a starting point, by its group.
using supportPinataMarkerStart_s = marker::marker_Live_StartingPos_Structure_s;

// An object marker: the radius the object lands within and the tag group it is picked from.
using supportPinataMarkerObject_s = marker::marker_PinataPlaceObj_Structure_s;

// A cutscene animal: the model and animation aids its avatar takes, and the instance made from it.
using supportPinataMarkerCutsceneAnimal_s = marker::marker_PinataCutsceneAnimal_Structure_s;

// A background prop: its chance in percent and the tags of its three variants.
using supportPinataMarkerBackgroundProp_s = marker::marker_PinataBackgroundProp_Structure_s;

// ---------------------------------------------------------------------------------------------------------------------
// The script (support_pinata_script.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// supportPinataScriptItem_s (name proposed): the item an event names, as far as the script's test reads it: its kind
// and its count.
struct supportPinataScriptItem_s {
  int32_t kind;          // +0x00
  uint32_t unknown_04;   // +0x04
  int32_t count;         // +0x08
};


#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataStageSide_s) == 36 && sizeof(supportPinataStage_s) == 136);
static_assert(offsetof(supportPinataStage_s, centre) == 72 && offsetof(supportPinataStage_s, scene) == 104 && offsetof(supportPinataStage_s, builtPath) == 132);
static_assert(sizeof(supportPinataEntranceEntry_s) == 8 && sizeof(supportPinataEntrance_s) == 28 && offsetof(supportPinataEntrance_s, pathObject) == 24);
static_assert(offsetof(supportPinataClusteredSurface_s, clusterState) == 24 && offsetof(supportPinataClusteredSurface_s, pointsPerCluster) == 100);
static_assert(offsetof(supportPinataClusteredSurface_s, grid) == 112 && offsetof(supportPinataClusteredSurface_s, timerCount) == 132 && offsetof(supportPinataClusteredSurface_s, points) == 136);
static_assert(sizeof(supportPinataClusteredSurface_s) == 936);
static_assert(sizeof(supportPinataHouseOverride_s) == 16 && offsetof(supportPinataHouseMating_s, overrides) == 36 && sizeof(supportPinataHouseMating_s) == 52);
static_assert(offsetof(supportPinataSceneMusicBlock_s, minigameUid) == 12 && offsetof(supportPinataSceneMusicBlock_s, cutsceneUid) == 18);
#endif


}  // namespace detip::native::support
