#pragma once

// scene, native: the functions of the scene module's sound area that have native versions, by the source file they
// mirror: the scene's placed sounds and one shots, its streams, its sky dome, and the level script's actor, avatar,
// miscellaneous, music and setup opcodes. Each is marked with its guest symbol where it is defined.
//
// A placed sound is a unit its owner keeps (sceneSfxUnit_s). Asking it to play queues it on one of the workspace's two
// lists; each tick the scene sorts the requests by their distance to the listener and starts as many as the list has
// room for, nearest first, and tells the unit's avatar as its sound starts, plays, moves and finishes. The streams
// are sixteen long sounds on two stacks, the ambience and the tunes, a new one muting those under it.
//
// The script2 functions each run the script's current opcode when it is one of theirs: 2 when they ran it, 3 when it
// is not theirs (sceneScript2SetupExecute gives 0 for 0xAE).

#include <cstdint>

#include "game/scene/scene_fwd.h"
#include "game/scene/scene_sfx_types.h"
#include "game/scene/scene_sfx_unit_types.h"
#include "ml/ml_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::script {

struct scriptListEntry_s;

}  // namespace detip::native::script

namespace detip::native::thread {

struct threadSpinLockNested_s;

}  // namespace detip::native::thread

namespace detip::native::scene {

// scene_sfx.cpp
void sceneSfxRelease(sceneSfxWorkspace_s* sfx);  // every unit reset, the requests dropped, the sound sources stopped and forgotten
void sceneSfxInitDefaults(sceneSfxWorkspace_s* sfx);  // 256 units at most on the first list, 6 on the second
void sceneSfxInsertHashSource(sceneSfxWorkspace_s* sfx, const audio::audioCueHash_s* cue, const ml::mlVec* position);  // a new sound source of the cue at position
void sceneSfxPause(sceneSfxWorkspace_s* sfx, int32_t pause);  // the sound sources and the playing units paused or resumed
void sceneSfxUnitInit(sceneSfxUnit_s* unit);  // a cleared unit with nothing to play
void sceneSfxUnitRequestPlay(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, uint32_t listId, avatar::avatarInst_s* avatar, const char* cueId, uint32_t channel, const ml::mlVec* pos, float volume);  // the cue of a name asked for on the unit
void sceneSfxUnitRequestHash(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit, uint32_t listId, avatar::avatarInst_s* avatar, const uint32_t* token, uint32_t channel, const ml::mlVec* pos, uint32_t unused, float volume);  // the cue of a token asked for
void sceneSfxUnitRelease(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);  // a unit in a list reset
void sceneSfxAvatarRemoved(avatar::avatarInst_s* avatar);  // every playing unit of the avatar reset
int32_t sceneSfxUnitIsActive(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);  // the unit is active and its cue plays
bool sceneSfxUnitIsOnActiveList(sceneSfxWorkspace_s* sfx, const sceneSfxUnit_s* unit);  // native only: the test the original inlines (the caller holds the lock)
int32_t sceneSfxUnitIsActiveOrPending(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);  // the unit is in a list
int32_t sceneSfxUnitIsPendingOrJustStarted(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);  // a request, or active and not yet played a tick
void meUnitReset(sceneSfxWorkspace_s* sfx, sceneSfxUnit_s* unit);  // the unit's cue stopped, the unit unlinked and idle
void meUpdateActiveSounds(sceneSfxWorkspace_s* sfx, sceneSfxListUnit_s* list);  // the list's finished units dropped, the playing ones kept up
void meSortRequestList(sceneSfxListUnit_s* list);  // the list's requests sorted nearest the listener first
void meStartNewSounds(sceneSfxWorkspace_s* sfx, sceneSfxListUnit_s* list);  // the requests the list has room for started, the rest dropped

// The workspace's fields other areas read inline (native only, unmarked): its lock, its lists and its sound sources.
thread::threadSpinLockNested_s* sceneSfxGetLock(sceneSfxWorkspace_s* sfx);
sceneSfxListUnit_s* sceneSfxGetList(sceneSfxWorkspace_s* sfx, uint32_t index);
int32_t sceneSfxGetNumSoundSources(const sceneSfxWorkspace_s* sfx);
sceneSfxSoundSource_s* sceneSfxGetSoundSource(sceneSfxWorkspace_s* sfx, int32_t index);
uint32_t sceneSfxSoundSourceGetCue(const sceneSfxSoundSource_s* source);
const ml::mlVec* sceneSfxSoundSourceGetPosition(const sceneSfxSoundSource_s* source);
void sceneSfxSoundSourceSetSfxRef(sceneSfxSoundSource_s* source, uint32_t cue);

// DeTiP's own (native only, unmarked): the avatar's sounds heard flat, as the frontend's are, while it is shown away
// from the world (the model viewer's stand in).
void sceneSfxSetAvatarSoundsFlat(const avatar::avatarInst_s* avatar, bool flat);

// scene_sfx/scene_sfx_oneshot.cpp
void sceneSfxOneShotPause(sceneSfxOneShotWorkspace_s* oneShot, int32_t pause);  // every playing one shot paused or resumed
void sceneSfxOneShotPlay(app::appScene_s* scene, const char* cueId, const ml::mlVec* pos, const ml::mlVec* dir, float volume);  // the cue of a name played once
void sceneSfxOneShotHash(app::appScene_s* scene, const uint32_t* token, const ml::mlVec* pos, const ml::mlVec* dir, float volume);  // the cue of a token played once, kept while it plays
uint32_t sceneSfxOneShotGetCue(const sceneSfxOneShot_s* oneShot);  // native only: the cue it plays

// scene_stream.cpp
void sceneStreamReset(sceneStreamWorkspace_s* streams);  // every stream stopped and reset, both stacks emptied
void sceneStreamStackPauseStream(sceneStreamWorkspace_s* streams, int32_t streamRef, int32_t pause);
void sceneStreamStackPauseTune(sceneStreamWorkspace_s* streams, int32_t pause);  // the top tune paused or resumed
void sceneStreamStackPauseStreamsForSceneChange(sceneStreamWorkspace_s* streams, int32_t pause);  // the top tune and ambient stream
bool meTickStreamRef(sceneStreamWorkspace_s* streams, int32_t streamRef);  // a playing stream's fade stepped and its volume set
void sceneStreamTick(sceneStreamWorkspace_s* streams);  // the ambient streams, then the tunes, ticked
int32_t sceneStream_meStartStream(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume);  // a free stream started; its ref or -1
int32_t sceneStreamStackPushAmbient(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteOthers);
int32_t sceneStreamStackPushTune(sceneStreamWorkspace_s* streams, uint32_t* cueId, float volume, int32_t muteAmbient);
int32_t mePopRefAtHeadOfStack(sceneStreamWorkspace_s* streams, sceneStreamStack_s* stack);  // the top stream stopped and popped; -1, or 0 for none
void meRemoveRef(sceneStreamWorkspace_s* streams, int32_t unmuteAmbient, int32_t unmuteTunes);  // what a popped stream muted unmuted
void sceneStreamStackFadeToVolume(sceneStreamWorkspace_s* streams, int32_t streamRef, float volume, float time);
sceneTimer_s* sceneTimerCreate(sceneTargetWorkspace_s* targets, avatar::avatarInst_s* avatar, uint32_t unused1, uint32_t unused2, uint32_t unused3, const void* data);  // a timer for the avatar (the linker placed it here)

// The stacks other areas read inline (native only, unmarked).
sceneStreamStack_s* sceneStreamGetAmbientStack(sceneStreamWorkspace_s* streams);
uint32_t sceneStreamGetAmbientCount(const sceneStreamWorkspace_s* streams);
sceneStreamStack_s* sceneStreamGetTuneStack(sceneStreamWorkspace_s* streams);
uint32_t sceneStreamGetTuneCount(const sceneStreamWorkspace_s* streams);
int32_t sceneStreamGetTopTuneRef(const sceneStreamWorkspace_s* streams);

// scene_skydome.cpp
int32_t sceneSkyDomeWorkspace_Serialise(serialise::serialiseStream_s* stream, sceneSkyDomeWorkspace_s* toBeSerialised);  // the four layers
void sceneSkyDomeReset(sceneSkyDomeWorkspace_s* skyDome);  // every layer's overrides and model let go
void sceneSkyDomeTick(sceneSkyDomeWorkspace_s* skyDome);  // the overrides stepped and the rotating layers turned
int32_t sceneSkyDomeLayer_Serialise(serialise::serialiseStream_s* stream, sceneSkyDomeLayer_s* layer);
void sceneSkyDomeDraw(sceneSkyDomeWorkspace_s* skyDome);  // the layers drawn with the camera's far plane pushed out

// scene_script2/scene_script2_actors.cpp
uint32_t sceneScript2ActorsExecute(script::scriptListEntry_s* script, app::appScene_s* scene);  // actions enabled, avatars of a tag removed or switched

// scene_script2/scene_script2_avatar.cpp
uint32_t sceneScript2AvatarExecute(script::scriptListEntry_s* script, app::appScene_s* scene);  // messages to a marker's avatar or a tag's objects
uint32_t sceneScript2BackgroundExecute(script::scriptListEntry_s* script, app::appScene_s* scene, int32_t live);  // a model switch on the backgrounds

// scene_script2/scene_script2_misc.cpp
uint32_t sceneScript2MiscExecute(script::scriptListEntry_s* script, app::appScene_s* scene);
uint32_t sceneScript2MiscGetOpcodeResult(script::scriptListEntry_s* script);  // 2 for opcodes 73 and 74, else 3

// scene_script2/scene_script2_music.cpp
uint32_t sceneScript2MusicExecute(script::scriptListEntry_s* script, app::appScene_s* scene);
uint32_t sceneScript2SetupExecute(script::scriptListEntry_s* script, app::appScene_s* scene, int32_t live);

// The script's state (native only, unmarked): whether the walk about tunes were started (the guest's 0x82C4EA40, which
// sceneMainKillExitScene clears), the background switches kept while the scene is set up and the recorded flags.
int32_t* sceneScript2GetMusicPlaying();
sceneScript2PendingSwitches_s* sceneScript2GetPendingSwitches();
sceneScript2RecordedFlags_s* sceneScript2GetRecordedFlags();

}  // namespace detip::native::scene
