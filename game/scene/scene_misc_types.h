#pragma once

// scene, native: the small workspaces of the scene (scene_action.cpp, scene_extent.cpp, scene_flags.cpp,
// scene_multiplayer.cpp, scene_visibility.cpp and the rest of that area), the scene's visibility tests and the scene
// transition the texture fade works on. Names follow the beta PDB.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::astar {

struct aStarSurfaceTable_s;  // what each surface costs a search (game/astar)

}  // namespace detip::native::astar

namespace detip::native::db {

struct dbTexture_s;  // an opened texture asset (stage 1 game/db)

}  // namespace detip::native::db

namespace detip::native::pad {

struct padInfo_s;  // a virtual pad (stage 1 game/pad)

}  // namespace detip::native::pad

namespace detip::native::prim {

struct PrimCylinder_s;  // a cylinder (game/prim)

}  // namespace detip::native::prim

namespace detip::native::scene {

// sceneActionWorkspace_s: per action, how many disables hold it (sceneMainWorkspace_s +0xCC, 8 bytes).
inline constexpr int kSceneActions = 2;
struct sceneActionWorkspace_s {
  int32_t actionDisabled[kSceneActions];
};

// The bounds of the scene's background (sceneExtentWorkspace_s.bgBound).
struct sceneExtentBounds_s {
  uint8_t isValid;
  uint8_t hitsValid;
  uint8_t unknown_02[2];
  ml::mlVec min;
  ml::mlVec max;
  ml::mlVec corner[8];
  ml::mlVec hitsMin;
  ml::mlVec hitsMax;
};

// sceneExtentWorkspace_s: the scene's extent (sceneMainWorkspace_s +0x114, 156 bytes).
struct sceneExtentWorkspace_s {
  Ptr<app::appScene_s> scene;
  sceneExtentBounds_s bgBound;
  uint8_t walls[4];
};

// sceneFlagsWorkspace_s: the scene's flags (sceneMainWorkspace_s +0x1B0).
struct sceneFlagsWorkspace_s {
  uint32_t flags;
};

// sceneMultiplayerWorkspace_s: the pads of a multiplayer scene (sceneMainWorkspace_s +0x590, 144 bytes in retail; the
// beta's held only a sentinel). Partial: the stage 1 fields by their offsets.
struct sceneMultiplayerWorkspace_s {
  int32_t unknown_00;         // 1 from sceneCreate; nothing native reads it
  Ptr<pad::padInfo_s> pads;  // the head of the scene's pad list and the pad manager's entry
  char name[0x80];           // "<name> (Multi)"
  int32_t numPads;
  uint32_t pushed;           // the pad manager entry is pushed
};

// The scene's visibility tests (sceneVisibilityStaticWorkspace_s, the table at 0x82C4FD68 that sceneMainPinataInit
// fills with the A* checks of scene_visibility_astar.cpp). The A* searches and the animals' minds ask through it.
using sceneVisibilityCheckFunc = int32_t (*)(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);
using sceneVisibilityCheckExFunc = int32_t (*)(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, ml::mlVec* lastClear, const astar::aStarSurfaceTable_s* surfaceTable);
using sceneVisibilityCheckWithExclusionsFunc = int32_t (*)(app::appScene_s* scene, const ml::mlVec* sourcePosition, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);
using sceneVisibilityCheckFromAvatarFunc = int32_t (*)(avatar::avatarInst_s* avatarFrom, const ml::mlVec* destinationPosition, uint32_t flags, const sceneRegion_s* ignoreRegion, const astar::aStarSurfaceTable_s* surfaceTable);
using sceneVisibilityCheckFromNodeFunc = int32_t (*)(app::appScene_s* scene, int32_t sourceNode, const ml::mlVec* destinationPosition, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);
using sceneVisibilityCheckCylinderFunc = int32_t (*)(app::appScene_s* scene, const prim::PrimCylinder_s* cyl, const ml::mlVec* currentPos, uint32_t flags, const astar::aStarSurfaceTable_s* surfaceTable);

// sceneVisibilityStaticWorkspace_s: the visibility tests (24 bytes), each null until the game installs one. The names
// are its serialiser's (checkCylinderVisibileFn is spelled so there).
struct sceneVisibilityStaticWorkspace_s {
  Fn<sceneVisibilityCheckFunc> checkFn;
  Fn<sceneVisibilityCheckExFunc> checkExFn;
  Fn<sceneVisibilityCheckWithExclusionsFunc> checkWithExclusionsFn;
  Fn<sceneVisibilityCheckFromAvatarFunc> checkFromAvatarFn;
  Fn<sceneVisibilityCheckFromNodeFunc> checkFromNodeFn;
  Fn<sceneVisibilityCheckCylinderFunc> checkCylinderVisibileFn;
};

// The debug override of every A* visibility check's flags: while overridden is set (the word at 0x83DBD380), the checks
// use flags (the word at 0x82C4EBAC) in place of their own. Both start cleared; the doctor's and Tinker's searches for a
// safe spot near their patient set them (solid nodes, no connection test) and clear the override after.
struct sceneVisibilityAStarDebug_s {
  uint32_t overridden;
  uint32_t flags;
};

// The check flags of the A* visibility checks (_sceneVisibilityAStarCommonTestNode and _sceneVisibilityAStarPPCheck).
inline constexpr uint32_t kVisibilityCheckSolid = 0x1;            // solid nodes block, unless their surface costs nothing
inline constexpr uint32_t kVisibilityCheckSkipConnection = 0x2;   // no test of each step's connection to the last
inline constexpr uint32_t kVisibilityCheckRegions = 0x4;          // regions that block visibility block
inline constexpr uint32_t kVisibilityCheckCamera = 0x8;           // camera solid nodes block
inline constexpr uint32_t kVisibilityCheckPlayerSeeThrough = 0x10;  // nodes the player cannot see through block

// sceneTransitionMode_e: a scene transition's state (sceneTransition_s.mode).
inline constexpr int32_t kSceneTransitionIdle = 0;
inline constexpr int32_t kSceneTransitionFadeOut = 1;
inline constexpr int32_t kSceneTransitionHold = 2;
inline constexpr int32_t kSceneTransitionFadeIn = 3;

// sceneTransition_s: a scene transition, as the texture fade (scene_visibility_astar_common.cpp, where the linker put
// it) and the fade functions of scene_timer.cpp use it. Partial: the fields by their stage 1 offsets, up to the texture
// fade's; the fade to black reaches past them (its +0x1138), so the full size is not known.
struct sceneTransition_s {
  int32_t mode;                   // +0x000 sceneTransitionMode_e
  float time;                     // +0x004 counted down by the frame's tick
  Ptr<const char> textureName;    // +0x008 the fade texture's aid string, opened by name (assetManOpen, 0x821D1C10)
  uint32_t unknown_00C;           // +0x00C
  uint8_t unknown_010[0x108];     // +0x010
  float duration;                 // +0x118 the time a fade takes
  uint8_t colour[4];              // +0x11C r, g, b, a
  uint32_t stretch;               // +0x120 a fade in counts its frames up and keeps the texture unflipped
  uint8_t unknown_124[0x1008];    // +0x124
  Ptr<db::dbTexture_s> texture;   // +0x112C the fade's texture, null when none is open
  uint8_t textureColour[4];       // +0x1130 r, g, b, a: the colour the texture is drawn in
  float textureTime;              // +0x1134
  uint32_t unknown_1138;          // +0x1138 cleared when the fade to black starts fading out (scene_timer.cpp)
};

// sceneTransitionType_s: the functions of a scene transition type (g_sceneTransitionTypes, 0x82C4EB48, a type each:
// none, one appMainInit leaves alone, the texture fade and the fade to black): its set up, tick, draw, kill and the starts of its fades.
using sceneTransitionFunc = void (*)(sceneTransition_s* transition);
using sceneTransitionTickFunc = int32_t (*)(sceneTransition_s* transition);

struct sceneTransitionType_s {
  Fn<sceneTransitionFunc> registerType;   // +0x00
  Fn<sceneTransitionTickFunc> tick;       // +0x04
  Fn<sceneTransitionFunc> draw;           // +0x08
  Fn<sceneTransitionFunc> kill;           // +0x0C
  Fn<sceneTransitionFunc> startFadeOut;   // +0x10
  Fn<sceneTransitionFunc> startFadeIn;    // +0x14
};

inline constexpr uint32_t kSceneTransitionTypeCount = 4;
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneTransitionType_s) == 0x18);
#endif

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneActionWorkspace_s) == 8 && sizeof(sceneExtentWorkspace_s) == 156 && sizeof(sceneFlagsWorkspace_s) == 4 && sizeof(sceneMultiplayerWorkspace_s) == 144);
static_assert(sizeof(sceneVisibilityStaticWorkspace_s) == 24 && sizeof(sceneVisibilityAStarDebug_s) == 8);
static_assert(offsetof(sceneTransition_s, duration) == 0x118 && offsetof(sceneTransition_s, texture) == 0x112C && offsetof(sceneTransition_s, textureTime) == 0x1134);
#endif

}  // namespace detip::native::scene
