#pragma once

// entity_scenecontrol_pinata_ambienttune, native: the pinata ambient tune scene controller's functions (each marked
// with its guest symbol where it is defined), and its music player.

#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;  // a serialise stream (game/serialise)

}  // namespace detip::native::serialise

namespace detip::native::entity::scenecontrol {

obj::objFunc_s* entitySceneControlPinataAmbientTuneClassFuncGet();
int32_t entitySceneControlPinataAmbientTune_meInstConstruct(entitySceneControlPinataAmbientTuneInst_s* inst, const entitySceneControlPinataAmbientTuneParams_s* params, int32_t quiet);
void entitySceneControlPinataAmbientTune_meInstDestruct(entitySceneControlPinataAmbientTuneInst_s* inst);
void entitySceneControlPinataAmbientTune_meInstTick(entitySceneControlPinataAmbientTuneInst_s* inst);
int32_t entitySceneControlPinataAmbientTuneInst_Serialise(serialise::serialiseStream_s* stream, entitySceneControlPinataAmbientTuneInst_s* inst);

// The music's events and the tune playing (the original returns what it left in r3; natively nothing).
void entitySceneControlPinataAmbientTuneSetEvent(uint32_t event);
uint32_t entitySceneControlPinataAmbientTuneStartRomanceDanceTune(const uint32_t* cue);
void entitySceneControlPinataAmbientTuneLeaveGarden();
void ambientTuneSetHeld(uint32_t held);
int32_t ambientTuneQueueLoop(const uint32_t* cue);
void meReturningToMainGarden(entitySceneControlPinataAmbientTuneInst_s* inst);

// The music player (g_musicPlayer, 0x83D1DCA8): the main garden's tune and a sub garden's pushed over it, made cleared
// on first use (native only, unmarked).
entitySceneControlPinataAmbientTuneMusicPlayer_s& entitySceneControlPinataAmbientTuneGetMusicPlayer();

// The class's getter and serialiser handed to the class table and the serialise tree (native only, unmarked).
void entitySceneControlPinataAmbientTuneInstall();

}  // namespace detip::native::entity::scenecontrol

namespace detip::native::support {

struct supportPinataSceneMusicBlock_s;  // the music player block as the support module names it (support_pinata_garden_types.h)

}  // namespace detip::native::support

namespace detip::native::audio {

// The music player block (g_musicPlayer, 0x83D1DCA8) as the support module reads and writes it inline: the same
// storage as entitySceneControlPinataAmbientTuneGetMusicPlayer, so the controller the tune's construct registers
// (supportPinataSceneSetAmbientTuneController) is the one every music player reader finds. Native only, unmarked.
support::supportPinataSceneMusicBlock_s* audioGetMusicBlock();

// The music player as the scene code reads it inline (mePauseSceneAudio, 0x82263630): the word at g_musicPlayer
// (0x83D1DCA8), the main garden's ambient tune controller, null before one is made, and the word after it, the tune a
// mini game pushed over it. audioMusicPlayer_s is only a name for that controller. Native only, unmarked (the original
// has no functions for them).
struct audioMusicPlayer_s;
audioMusicPlayer_s* audioGetMusicPlayer();
audioMusicPlayer_s* audioGetMusicPlayerPushed();

// A tune's fields: its scene (+108); the romance dance tune's playing cue (+452), the wait before it comes back (+456),
// its cue id (+460) and whether the scene pause paused it (+464); its flirt and ambient stream refs (+256, +244, -1
// for none) and whether the flirt tune outlives its scene (+312); and a stream's keep through scene change byte (+35 of
// the stream workspace's 36 byte streams). The mate mini game keeps the flirt and ambient streams playing into its own
// scene this way.
app::appScene_s* audioMusicPlayerGetScene(const audioMusicPlayer_s* player);
uint32_t audioMusicPlayerGetCue(const audioMusicPlayer_s* player);
void audioMusicPlayerSetCue(audioMusicPlayer_s* player, uint32_t cue);
float* audioMusicPlayerGetDanceTimer(audioMusicPlayer_s* player);
uint32_t* audioMusicPlayerGetDanceCue(audioMusicPlayer_s* player);
uint32_t* audioMusicPlayerGetPaused(audioMusicPlayer_s* player);
int32_t audioMusicPlayerGetFlirtStream(const audioMusicPlayer_s* player);
int32_t audioMusicPlayerGetAmbientStream(const audioMusicPlayer_s* player);
uint32_t* audioMusicPlayerGetFlirtIsSceneIndependent(audioMusicPlayer_s* player);
uint8_t* audioMusicPlayerGetStreamKeepThroughSceneChange(audioMusicPlayer_s* player, int32_t stream);

}  // namespace detip::native::audio
