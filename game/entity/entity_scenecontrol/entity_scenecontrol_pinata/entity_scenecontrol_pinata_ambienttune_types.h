#pragma once

// entity_scenecontrol_pinata_ambienttune, native: the pinata ambient tune scene controller's structures: its instance
// (496 bytes on the guest, as its getSize and serialiser give it), its parameters (2384 bytes), the events of its time
// line, the flirt and fight parameters, the mating audio, the jukebox and its loop queue, and the music player that
// knows the tune playing. Field names are the serialiser's where it saves them.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/db/db_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::entity::scenecontrol {

// The bytes of an asset id string in the parameters.
inline constexpr uint32_t kAmbientTuneAidSize = 128;

// The tune's states (currentEvent), as meSetEvent sets them: 0 off, 1 the main tune, 2 a fight, 3 a flirt, 4 and 5
// the ambience switched on and off, 6 a cutscene.
inline constexpr int32_t kAmbientTuneStateOff = 0;
inline constexpr int32_t kAmbientTuneStateMain = 1;
inline constexpr int32_t kAmbientTuneStateFight = 2;
inline constexpr int32_t kAmbientTuneStateFlirt = 3;
inline constexpr int32_t kAmbientTuneStateAmbientOn = 4;
inline constexpr int32_t kAmbientTuneStateAmbientOff = 5;
inline constexpr int32_t kAmbientTuneStateCutscene = 6;
inline constexpr int32_t kAmbientTuneStateResume = 7;

// The tune's modes: the type of its app scene (1 the main garden, 33 and 34 the sub gardens).
inline constexpr int32_t kAmbientTuneModeMainGarden = 1;
inline constexpr int32_t kAmbientTuneModeSubGardenA = 33;
inline constexpr int32_t kAmbientTuneModeSubGardenB = 34;

// The kinds of the time line's events: a fade out, a fade in, a pause (or resume), a pop of the tune, a push of a
// tune, a pop of the ambience, a push of the ambience.
inline constexpr uint32_t kAmbientTuneEventFadeOut = 0;
inline constexpr uint32_t kAmbientTuneEventFadeIn = 1;
inline constexpr uint32_t kAmbientTuneEventPause = 2;
inline constexpr uint32_t kAmbientTuneEventPopTune = 3;
inline constexpr uint32_t kAmbientTuneEventPushTune = 4;
inline constexpr uint32_t kAmbientTuneEventPopAmbient = 5;
inline constexpr uint32_t kAmbientTuneEventPushAmbient = 6;

// An audio cue list asset's data (its record db::dbAudioCueList_s) and its number of cues.
struct entitySceneControlPinataAmbientTuneCueList_s {
  Ptr<const db::dbAudioCueList_s> list;
  int32_t count;
};

// An event of the tune's time line (44 bytes on the guest): due when its time runs out, for the stream field it
// points at.
struct entitySceneControlPinataAmbientTuneEvent_s {
  ds::dsLinkedListNode_s link;  // +0 the time line's previous and next events
  uint32_t kind;                // +8 kAmbientTuneEvent*
  uint32_t serial;              // +12 numbered by the tune's event count
  float time;                   // +16 seconds until it is due
  Ptr<int32_t> stream;          // +20 the instance's stream field it acts on
  Ptr<const uint32_t> cue;      // +24 the cue a push plays (an entry of a cue list)
  float fade;                   // +28 the fade's length
  float volume;                 // +32 the volume a fade in or push goes to
  uint32_t pause;               // +36 a pause event's pause or resume
  uint32_t mute;                // +40 a push's mute of the streams under it
};

// The flirt and fight parameters (20 bytes, saved as a structure of node 19).
struct entitySceneControlPinataAmbientTuneTemporaryParams_s {
  float ambientTuneFadeOut;
  float ambientTuneFadeIn;
  float tuneFadeIn;
  float tuneFadeOut;
  uint32_t muteAmbient;
};

// The romance dance's tune (16 bytes, saved as "_matingAudio"): the cue playing, its fade, the cue's id and whether it
// is paused.
struct entitySceneControlPinataAmbientTuneMatingAudio_s {
  uint32_t cue;                // +0 the playing cue's handle, 0 for none
  float mateTuneTimeout;       // +4
  uint32_t mateTuneCue;        // +8 an audio cue id
  uint32_t mateTunePaused;     // +12
};

// The jukebox's loop queue (80 bytes on the guest): a ring of 16 cue ids of 4 bytes. A write index at the capacity
// marks it empty.
inline constexpr uint16_t kAmbientTuneLoopQueueCapacity = 16;
struct entitySceneControlPinataAmbientTuneLoopQueue_s {
  uint16_t entrySize;  // +0 bytes of an entry
  uint16_t capacity;   // +2
  uint16_t read;       // +4
  uint16_t write;      // +6
  Ptr<uint8_t> data;   // +8 the entries
  Ptr<uint8_t> end;    // +12 past the last entry
  uint32_t entries[kAmbientTuneLoopQueueCapacity];
};

// The jukebox (12 bytes, saved as "jukebox"): its loop queue, the loop cue playing and whether it is on.
struct entitySceneControlPinataAmbientTuneJukebox_s {
  Ptr<entitySceneControlPinataAmbientTuneLoopQueue_s> queue;
  uint32_t loop;  // the loop's cue id, 0 for none
  uint32_t on;    // the main stream is held for the jukebox
};

// entitySceneControlPinataAmbientTuneInst_s: the ambient tune controller.
struct entitySceneControlPinataAmbientTuneInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<scene::sceneStreamWorkspace_s> streams;                           // +0xA0 the scene's stream stacks
  entitySceneControlPinataAmbientTuneCueList_s nightAmbience;           // +0xA4
  entitySceneControlPinataAmbientTuneCueList_s dayAmbience;             // +0xAC
  entitySceneControlPinataAmbientTuneCueList_s dayTunes;                // +0xB4
  entitySceneControlPinataAmbientTuneCueList_s nightTunes;              // +0xBC
  entitySceneControlPinataAmbientTuneCueList_s fightTunes;              // +0xC4
  entitySceneControlPinataAmbientTuneCueList_s flirtTunes;              // +0xCC
  Ptr<entitySceneControlPinataAmbientTuneCueList_s> tuneList;          // +0xD4 the tune list of the time of day
  Ptr<entitySceneControlPinataAmbientTuneCueList_s> ambientList;       // +0xD8 the ambience list of the time of day
  Ptr<const uint32_t> ambientCue;                                       // +0xDC the ambience cue picked
  int32_t ambientCueIndex;                                              // +0xE0
  Ptr<const uint32_t> tuneCue;                                          // +0xE4 the tune cue picked (or the jukebox's loop)
  int32_t tuneCueIndex;                                                 // +0xE8
  Ptr<const uint32_t> flirtCue;                                         // +0xEC
  Ptr<const uint32_t> fightCue;                                         // +0xF0
  int32_t ambientStream;                                                // +0xF4 stream refs, -1 for none
  int32_t mainStream;                                                   // +0xF8
  int32_t fightStream;                                                  // +0xFC
  int32_t flirtStream;                                                  // +0x100
  ds::dsLinkedListNode_s timeLine;                                      // +0x104 its next is the first event
  int32_t currentEvent;                                                 // +0x10C kAmbientTuneState*
  int32_t frozenEvent;                                                  // +0x110 the state a cutscene froze
  float mainTuneTimer;                                                  // +0x114 the wait before the next tune
  float mainTuneVolume;                                                 // +0x118
  float ambientVolume;                                                  // +0x11C
  float flirtTuneVolume;                                                // +0x120
  float fightTuneVolume;                                                // +0x124
  uint32_t mainTuneNight;                                               // +0x128 the tune list playing is the night one
  uint32_t ambientNight;                                                // +0x12C
  uint32_t mainTuneChangingToNight;                                     // +0x130
  uint32_t playAmbientSounds;                                           // +0x134
  uint32_t flirtIsSceneIndependant;                                     // +0x138
  uint32_t nightTuneHasPlayed;                                          // +0x13C
  uint32_t playingTemporaryTune;                                        // +0x140
  float fadeOutLength;                                                  // +0x144
  float minDelay;                                                       // +0x148
  float maxDelay;                                                       // +0x14C
  float minDelayPinataHours;                                            // +0x150
  float maxDelayPinataHours;                                            // +0x154
  float dawnStart;                                                      // +0x158
  float dawnEnd;                                                        // +0x15C
  float duskStart;                                                      // +0x160
  float duskEnd;                                                        // +0x164
  float requiredTimeRemainingTune;                                      // +0x168
  float requiredTimeRemainingAmbient;                                   // +0x16C
  entitySceneControlPinataAmbientTuneTemporaryParams_s flirtParams;     // +0x170
  entitySceneControlPinataAmbientTuneTemporaryParams_s fightParams;     // +0x184
  int32_t prevPlayedTuneCuesDay[4];                                     // +0x198
  int32_t prevPlayedTuneCuesNight[4];                                   // +0x1A8
  int32_t flirtRefCount;                                                // +0x1B8
  int32_t fightRefCount;                                                // +0x1BC
  int32_t cutsceneRefCount;                                             // +0x1C0
  entitySceneControlPinataAmbientTuneMatingAudio_s matingAudio;         // +0x1C4
  entitySceneControlPinataAmbientTuneJukebox_s jukebox;                 // +0x1D4
  int32_t mode;                                                         // +0x1E0 kAmbientTuneMode*
  uint32_t modeCue;                                                     // +0x1E4 the mode's own cue
  float modeCueVolume;                                                  // +0x1E8
  uint32_t firstWait;                                                   // +0x1EC back in a sub garden the first wait is short
};

// The cue lists of a garden in the parameters, as asset id strings.
struct entitySceneControlPinataAmbientTuneGardenAids_s {
  char dayTunes[kAmbientTuneAidSize];
  char nightTunes[kAmbientTuneAidSize];
  char dayAmbience[kAmbientTuneAidSize];
  char nightAmbience[kAmbientTuneAidSize];
};

// A mode's own cue and its value.
struct entitySceneControlPinataAmbientTuneModeCue_s {
  uint32_t cue;
  float volume;
};

// entitySceneControlPinataAmbientTuneParams_s: the ambient tune controller's parameters.
struct entitySceneControlPinataAmbientTuneParams_s {
  scene::sceneControlObjParams_s base;                                  // its scene is the tune's
  entitySceneControlPinataAmbientTuneGardenAids_s mainGarden;           // +0xD0
  entitySceneControlPinataAmbientTuneGardenAids_s subGardens[2];        // +0x2D0 modes 33 and 34
  char creditsDayTunes[kAmbientTuneAidSize];                            // +0x6D0 while the credits freeze the happy meter
  char creditsNightTunes[kAmbientTuneAidSize];                          // +0x750
  float mainTuneVolume;                                                 // +0x7D0
  float flirtTuneVolume;                                                // +0x7D4
  float fightTuneVolume;                                                // +0x7D8
  float ambientVolume;                                                  // +0x7DC
  float dawnStart;                                                      // +0x7E0
  float dawnEnd;                                                        // +0x7E4
  float duskStart;                                                      // +0x7E8
  float duskEnd;                                                        // +0x7EC
  float fadeOutLength;                                                  // +0x7F0
  float minDelay;                                                       // +0x7F4
  float maxDelay;                                                       // +0x7F8
  float requiredTimeRemainingTune;                                      // +0x7FC
  float requiredTimeRemainingAmbient;                                   // +0x800
  char fightTunes[kAmbientTuneAidSize];                                 // +0x804
  uint32_t fightMuteAmbient;                                            // +0x884
  float fightFades[4];                                                  // +0x888 as the temporary parameters' four floats
  char flirtTunes[kAmbientTuneAidSize];                                 // +0x898
  uint32_t flirtMuteAmbient;                                            // +0x918
  float flirtFades[4];                                                  // +0x91C
  entitySceneControlPinataAmbientTuneModeCue_s modeCues[4];             // +0x92C main garden, sub garden 33, 34, credits
  uint8_t unknown_94C[4];                                               // +0x94C
};

// The music player (g_musicPlayer, 0x83D1DCA8): the main garden's tune and the sub garden's one pushed over it, then the
// mate mini game's and the mate cut scene's uids the garden keeps beside them. The support module's
// supportPinataSceneMusicBlock_s (audio::audioGetMusicBlock) is the same block, so the layouts must stay alike.
struct entitySceneControlPinataAmbientTuneMusicPlayer_s {
  Ptr<entitySceneControlPinataAmbientTuneInst_s> base;    // +0x00 set by supportPinataSceneSetAmbientTuneController
  Ptr<entitySceneControlPinataAmbientTuneInst_s> pushed;  // +0x04 a sub garden's (kinds 33 and 34)
  uint32_t unknown_08;                                    // +0x08
  obj::gameIdComplete_s minigameUid;                      // +0x0C
  obj::gameIdComplete_s cutsceneUid;                      // +0x12
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataAmbientTuneInst_s) == 496 && offsetof(entitySceneControlPinataAmbientTuneInst_s, ambientStream) == 0xF4);
static_assert(offsetof(entitySceneControlPinataAmbientTuneInst_s, timeLine) == 0x104 && offsetof(entitySceneControlPinataAmbientTuneInst_s, currentEvent) == 0x10C);
static_assert(offsetof(entitySceneControlPinataAmbientTuneInst_s, flirtParams) == 0x170 && offsetof(entitySceneControlPinataAmbientTuneInst_s, prevPlayedTuneCuesDay) == 0x198);
static_assert(offsetof(entitySceneControlPinataAmbientTuneInst_s, matingAudio) == 0x1C4 && offsetof(entitySceneControlPinataAmbientTuneInst_s, jukebox) == 0x1D4 && offsetof(entitySceneControlPinataAmbientTuneInst_s, mode) == 0x1E0);
static_assert(sizeof(entitySceneControlPinataAmbientTuneEvent_s) == 44 && sizeof(entitySceneControlPinataAmbientTuneLoopQueue_s) == 80);
static_assert(sizeof(entitySceneControlPinataAmbientTuneParams_s) == 2384 && offsetof(entitySceneControlPinataAmbientTuneParams_s, mainTuneVolume) == 2000);
static_assert(sizeof(entitySceneControlPinataAmbientTuneMusicPlayer_s) == 24 && offsetof(entitySceneControlPinataAmbientTuneMusicPlayer_s, cutsceneUid) == 0x12);
static_assert(offsetof(entitySceneControlPinataAmbientTuneParams_s, fightTunes) == 2052 && offsetof(entitySceneControlPinataAmbientTuneParams_s, flirtMuteAmbient) == 2328 && offsetof(entitySceneControlPinataAmbientTuneParams_s, modeCues) == 2348);
#endif

}  // namespace detip::native::entity::scenecontrol
