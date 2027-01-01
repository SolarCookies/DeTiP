#pragma once

// scene, native: the sound area's structures (scene_sfx.cpp, scene_sfx/, scene_stream.cpp, scene_skydome.cpp and
// scene_script2/): the scene's placed sounds and one shots, its streams, its sky dome, and the records of the level
// script's opcodes the script2 functions run. Names follow the beta PDB; the ones it does not have are proposed.

#include <cstddef>
#include <cstdint>

#include "game/ds/ds_types.h"
#include "game/marker/marker_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_fwd.h"
#include "game/thread/thread_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::scene {

// ---------------------------------------------------------------------------------------------------------------------
// Placed sounds
// ---------------------------------------------------------------------------------------------------------------------

// The units themselves (sceneSfxUnit_s) are in scene_sfx_unit_types.h: their owners hold them, the workspace only
// links them.

// sceneSfxListUnit_s: one of the workspace's two lists of units: how many may play at once, the active units and the
// request units.
struct sceneSfxListUnit_s {
  uint32_t sfxLimit;
  ds::dsLinkedListNode_s activeListSentinel;
  ds::dsLinkedListNode_s requestListSentinel;
};

// sceneSfxSoundSource_s: a sound playing for the whole scene at a place (a sound source marker's).
struct sceneSfxSoundSource_s {
  audio::audioCueHash_s cue;
  ml::mlVec position;
  uint32_t sfxRef;  // the sound handle playing it (audiosystemwrapper.h), 0 for none
};

// The workspace's threadSpinLockNested_s (stage 1 game/thread, no native layout yet): the thread holding it and how
// many more times that thread took it. Taken through sceneSfxGetLock.
struct sceneSfxLock_s {
  int32_t lockedThread;
  int32_t lockCount;
};

// sceneSfxWorkspace_s: the scene's placed sounds (sceneMainWorkspace_s +0xDB0, 264 bytes; where the beta had a
// workspaceId, retail keeps the scene's 8 byte aid). The sound sources are not bounded.
inline constexpr int kSceneSfxLists = 2;
inline constexpr int kSceneSfxSoundSources = 10;
inline constexpr int kSceneSfxAidSize = 8;
struct sceneSfxWorkspace_s {
  uint8_t sceneAid[kSceneSfxAidSize];  // the aid of the scene's "aid_..." label (sceneCreate), zero for any other label
  sceneSfxListUnit_s lists[kSceneSfxLists];
  int32_t numSoundSources;
  sceneSfxSoundSource_s soundSourceList[kSceneSfxSoundSources];
  sceneSfxLock_s lock;
  int32_t isPaused;  // nothing is asked for while set; units started meanwhile start paused
};

// The name other native modules gave the placed sounds (avatar_pending.h, fx_pending.h, marker_pending.h and
// weather_pending.h).
using sceneSfx_s = sceneSfxWorkspace_s;

// The messages a unit's avatar gets (objMsgId_Scene_Sfx_Started, _Finished, _UpdatePos and _UpdateDir): the unit.
struct sceneSfxMsg_s {
  obj::objMsg_s header;
  Ptr<sceneSfxUnit_s> unit;
};

// ---------------------------------------------------------------------------------------------------------------------
// One shots
// ---------------------------------------------------------------------------------------------------------------------

// sceneSfxOneShot_s (name proposed): a one shot sound kept in the scene's list while it plays (16 bytes).
struct sceneSfxOneShot_s {
  ds::dsLinkedListNode_s listNode;
  audio::audioCueHash_s cue;
  uint32_t sfxRef;  // the sound handle playing it, 0 for none
};

// sceneSfxOneShotWorkspace_s: the scene's one shot sounds (sceneMainWorkspace_s +0xEB8, 16 bytes).
struct sceneSfxOneShotWorkspace_s {
  ds::dsLinkedListNode_s sceneSfxOneShotListSentinel;
  thread::threadSpinLock_s lock;  // the thread holding it, -1 when free
  int32_t isPaused;
};

// ---------------------------------------------------------------------------------------------------------------------
// Streams
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kSceneStreams = 16;
inline constexpr int kSceneStreamStackSize = 8;
inline constexpr int32_t kSceneStreamNoRef = -1;

// sceneStream_s (name proposed): one of the scene's streamed sounds (36 bytes): its cue, its volume and the fade it
// follows.
struct sceneStream_s {
  uint32_t cueId;                  // the token it plays
  uint32_t cue;                    // the engine sound handle playing it, 0 for none
  float volume;
  float fadeFrom;
  float fadeTo;
  float fadeTime;
  float fadeLength;
  uint8_t inUse;
  uint8_t playing;
  uint8_t mutedAmbient;            // it muted the ambient streams under it
  uint8_t mutedTunes;              // it muted the tunes under it
  int8_t muteCount;                // how many streams above it mute it
  uint8_t unknown_21;
  uint8_t paused;
  uint8_t keepThroughSceneChange;  // a scene change leaves it playing
};

// sceneStreamStack_s (name proposed): a stack of stream refs, -1 where empty, and how many are on it (36 bytes).
// Pushes are not bounded.
struct sceneStreamStack_s {
  int32_t refs[kSceneStreamStackSize];
  int32_t count;
};

// sceneStreamWorkspace_s: the scene's streams (sceneMainWorkspace_s +0xEF8, 664 bytes): sixteen streams, the stacks of
// ambient streams and of tunes, the volume scale of each and whether the streams were paused while the guide was up.
struct sceneStreamWorkspace_s {
  sceneStream_s streams[kSceneStreams];
  sceneStreamStack_s ambientStack;
  sceneStreamStack_s tuneStack;
  float tuneScale;
  float ambientScale;
  uint8_t unknown_290[4];
  int32_t pausedForGuide;
};

// ---------------------------------------------------------------------------------------------------------------------
// Sky dome
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr int kSceneSkyDomeLayers = 4;
inline constexpr int kSceneSkyDomeOverrides = 2;

// sceneSkyDomeLayer_s: a layer of the sky: its model, drawn at the camera (or the origin) turned by pyr, which turns
// at pyrRate while it rotates, and up to two textures of the model replaced.
struct sceneSkyDomeLayer_s {
  Ptr<model::modelInst_s> draw;
  float drawScale;
  ml::mlRot_s pyr;
  ml::mlRot_s pyrRate;
  int32_t rotating;
  int32_t clampToOrigin;
  int32_t noAmbientLighting;
  Ptr<gl::glModelTexOverride_s> overrides[kSceneSkyDomeOverrides];
};

// sceneSkyDomeWorkspace_s: the scene's sky dome (sceneMainWorkspace_s +0xB24, 212 bytes). The sky runs while the first
// layer has a model.
struct sceneSkyDomeWorkspace_s {
  Ptr<app::appScene_s> scene;
  sceneSkyDomeLayer_s layers[kSceneSkyDomeLayers];
};

// ---------------------------------------------------------------------------------------------------------------------
// Level script opcodes (scene_script2/)
// ---------------------------------------------------------------------------------------------------------------------

// The level script's ops are the script module's records (game/script/script_types.h, script::scriptOp_s), which the
// script loader fills from the installed script json; the handlers here read their named operands.

// The bytes of an asset id as the handlers copy one.
inline constexpr uint32_t kSceneScript2AidSize = 8;

// A background switch set before the scene had its backgrounds.
struct sceneScript2BackgroundSwitch_s {
  uint32_t index;
  uint32_t state;
};

// The background switches kept while the scene is set up (the guest's 0x82C4EAE4, the count at 0x82C4EB04). Nothing
// reads them in retail; the opcode does not bound them.
inline constexpr int kSceneScript2PendingSwitches = 4;
struct sceneScript2PendingSwitches_s {
  sceneScript2BackgroundSwitch_s switches[kSceneScript2PendingSwitches];
  uint32_t count;
};

// The script flags recorded with their previous state (the guest's 0x82C4EB08). Nothing reads them in retail; the
// opcode does not bound them.
inline constexpr int kSceneScript2RecordedFlags = 5;
struct sceneScript2RecordedFlags_s {
  uint32_t count;
  uint32_t flags[kSceneScript2RecordedFlags];
  uint32_t states[kSceneScript2RecordedFlags];
};

static_assert(offsetof(sceneScript2PendingSwitches_s, count) == 0x20 && offsetof(sceneScript2RecordedFlags_s, states) == 0x18);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(sceneSfxListUnit_s) == 20 && sizeof(sceneSfxSoundSource_s) == 20 && sizeof(sceneSfxMsg_s) == 8 && sizeof(sceneSfxOneShot_s) == 16);
static_assert(offsetof(sceneSfxWorkspace_s, lists) == 0x08 && offsetof(sceneSfxWorkspace_s, numSoundSources) == 0x30 && offsetof(sceneSfxWorkspace_s, soundSourceList) == 0x34);
static_assert(offsetof(sceneSfxWorkspace_s, lock) == 0xFC && offsetof(sceneSfxWorkspace_s, isPaused) == 0x104 && sizeof(sceneSfxWorkspace_s) == 0x108);
static_assert(sizeof(sceneSfxOneShotWorkspace_s) == 16);
static_assert(sizeof(sceneStream_s) == 36 && offsetof(sceneStream_s, inUse) == 0x1C && offsetof(sceneStream_s, muteCount) == 0x20 && offsetof(sceneStream_s, keepThroughSceneChange) == 0x23);
static_assert(sizeof(sceneStreamStack_s) == 36 && offsetof(sceneStreamWorkspace_s, ambientStack) == 0x240 && offsetof(sceneStreamWorkspace_s, tuneStack) == 0x264);
static_assert(offsetof(sceneStreamWorkspace_s, tuneScale) == 0x288 && offsetof(sceneStreamWorkspace_s, pausedForGuide) == 0x294 && sizeof(sceneStreamWorkspace_s) == 0x298);
static_assert(sizeof(sceneSkyDomeLayer_s) == 52 && offsetof(sceneSkyDomeLayer_s, rotating) == 0x20 && offsetof(sceneSkyDomeLayer_s, overrides) == 0x2C);
static_assert(sizeof(sceneSkyDomeWorkspace_s) == 212);
#endif

}  // namespace detip::native::scene
