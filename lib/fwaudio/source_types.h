#pragma once

// source_types, native: fwaudio's sound sources (stage 1 lib/fwaudio/audiosoundsource.cpp, audiosoundsource3dpoint.cpp,
// audiosoundsource3dline.cpp, audiosoundsourcecentre.cpp and audiosoundsourcemulti.cpp).
//
// A sound source plays cues: AudioSoundSource_c keeps them in a std::map by sound handle, and the sources its loud
// sounds moved to in a second map by the same handle, so a handle not found among the cues is looked for down that
// chain. The kinds derive from it:
//
// * AudioSoundSource3DPoint_c, a point in the world (most 3D sounds): its position, velocity, orientation and
//   X3DAudio cone, its closest listener, and the 3D cluster of the submix voice manager its cues play through.
// * AudioSoundSource3DLine_c, a point source that follows an AudioPath_c (a river, a fence), placed each update at the
//   point of the path nearest its listener.
// * AudioSoundSourceCentre_c, a mono source on the centre channel of a listener (speech, a loud sound close by).
// * AudioSoundSourceMulti_c, a stereo, quad or six channel source playing through the submix voice of its channel
//   count.
//
// The kinds are polymorphic: every source starts with a vtable of 37 slots (AudioSoundSourceFuncs_s), each built from
// the XEX's vtable of the kind (0x8209C188 the base's, 0x8209A7B8 the point's, 0x8209AF68 the line's, 0x8209B0F0 the
// centre's, 0x8209B268 the multi's). Slots the guest fills with a shared do nothing or return 0 function get typed
// stand ins (source.h); the base's pure slots are null.

#include <cstdint>

#include "core/native_ptr.h"
#include "lib/fwaudio/audiosystem_types.h"
#include "lib/fwaudio/fwaudio_std.h"
#include "lib/fwaudio/listener_types.h"
#include "lib/fwaudio/submix_pending.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

struct AudioCueInstance_c;
struct AudioCueInfo_c;
struct AudioPath_c;
struct AudioSoundSource_c;

// ---------------------------------------------------------------------------------------------------------------------
// The maps

// The cues a source plays, by sound handle (the guest's std::map<IXACTCue*, AudioCueInstance_c*>, keyed unsigned).
using audioSoundSourceCueMap_s = msstd::msMap_s<uint32_t, Ptr<AudioCueInstance_c>, FwAllocator>;
using audioSoundSourceCueNode_s = audioSoundSourceCueMap_s::Node;
using audioSoundSourceCueIterator_s = msstd::msMapIterator_s<audioSoundSourceCueMap_s>;
using audioSoundSourceCueInsertResult_s = msstd::msMapInsertResult_s<audioSoundSourceCueMap_s>;

// A pair of the cue map (std::pair<const unsigned int, AudioCueInstance_c*>), as insert takes it.
struct audioSoundSourceCuePair_s {
  uint32_t handle;
  Ptr<AudioCueInstance_c> cue;
};

// The sources a source's loud sounds moved to, by the sound's handle.
using audioSoundSourceLoudMap_s = msstd::msMap_s<uint32_t, Ptr<AudioSoundSource_c>, FwAllocator>;
using audioSoundSourceLoudNode_s = audioSoundSourceLoudMap_s::Node;

// The sound source manager's sources by source handle (std::map<int, AudioSoundSource_c*>), whose _Insert the guest's
// linker placed with the 3D point source.
using audioSoundSourceMap_s = msstd::msMap_s<int32_t, Ptr<AudioSoundSource_c>, FwAllocator>;
using audioSoundSourceNode_s = audioSoundSourceMap_s::Node;
using audioSoundSourceIterator_s = msstd::msMapIterator_s<audioSoundSourceMap_s>;

// A pair of the source map (std::pair<const int, AudioSoundSource_c*>).
struct audioSoundSourcePair_s {
  int32_t handle;
  Ptr<AudioSoundSource_c> source;
};

// ---------------------------------------------------------------------------------------------------------------------
// What the sources hand around

// The loud sound event a source raises when a sound louder than the audio system's threshold starts at a position
// (24, made with the game's operator new and handed to AudioSystem_c::AddAudioEvent): when it started, where, and its
// loudness.
struct AudioLoudSoundEvent_s {
  uint32_t frame;
  uint32_t tick;       // +0x04
  ml::mlVec position;  // +0x08
  int32_t loudness;    // +0x14
};

// ---------------------------------------------------------------------------------------------------------------------
// The vtable

// The slots of a sound source's vtable, by offset. Sound handles are uint32_t (-1 for none), listener ids int32_t (-1
// for none), volumes linear.
using AudioSoundSourceSetListenerFunc = void (*)(AudioSoundSource_c* self, int32_t listener);
using AudioSoundSourceGetFloatFunc = float (*)(AudioSoundSource_c* self);
using AudioSoundSourceVoidFunc = void (*)(AudioSoundSource_c* self);
using AudioSoundSourceGetVecFunc = ml::mlVec* (*)(AudioSoundSource_c* self);
using AudioSoundSourceTestFunc = bool (*)(AudioSoundSource_c* self);
// PrepareSound(self, cue, flags, startOffset, registered, delay): a sound of the cue (its token) prepared; registered
// is cleared when an instance already playing was changed instead. The sound's handle, -1 when none was made.
using AudioSoundSourcePrepareSoundFunc = uint32_t (*)(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool* registered, float delay);
// SetProperties(self, position, flags, path, effectChain, connectionInfo): what the source manager makes a source with.
using AudioSoundSourceSetPropertiesFunc = void (*)(AudioSoundSource_c* self, const ml::mlVec* position, uint32_t flags, AudioPath_c* path, uint32_t effectChain, uint32_t connectionInfo);
using AudioSoundSourceSetVecFunc = void (*)(AudioSoundSource_c* self, const ml::mlVec* value);
using AudioSoundSourceSetConeFunc = void (*)(AudioSoundSource_c* self, float innerAngle, float innerVolume, float innerReverb, float innerLpf, float outerAngle, float outerVolume, float outerReverb, float outerLpf);
using AudioSoundSourceGetConeFunc = cue::X3DCone* (*)(AudioSoundSource_c* self);
using AudioSoundSourceSetOwnerFunc = void (*)(AudioSoundSource_c* self, void* owner, uint32_t part);
using AudioSoundSourceGetOwnerFunc = void (*)(AudioSoundSource_c* self, void** owner, uint32_t* part);
using AudioSoundSourceIsOwnedFunc = bool (*)(AudioSoundSource_c* self, const void* owner);
using AudioSoundSourceDebugDrawConeFunc = void (*)(AudioSoundSource_c* self, float length);
using AudioSoundSourceDebugDraw3DCuesFunc = void (*)(AudioSoundSource_c* self, bool showText, bool drawRange);
using AudioSoundSourceSetFlagsFunc = void (*)(AudioSoundSource_c* self, uint32_t flags);
using AudioSoundSourceSetPathFunc = void (*)(AudioSoundSource_c* self, AudioPath_c* path);
using AudioSoundSourceCompareFunc = bool (*)(AudioSoundSource_c* self, AudioSoundSource_c* other);
using AudioSoundSourceAttachCueFunc = void (*)(AudioSoundSource_c* self, uint32_t handle, AudioCueInstance_c* cue);
using AudioSoundSourcePauseSoundFunc = void (*)(AudioSoundSource_c* self, uint32_t handle, bool pause);
using AudioSoundSourceIsSoundPausedFunc = bool (*)(AudioSoundSource_c* self, uint32_t handle);
using AudioSoundSourceStopSoundFunc = bool (*)(AudioSoundSource_c* self, uint32_t handle, bool immediate);
using AudioSoundSourceStopAllSoundsFunc = void (*)(AudioSoundSource_c* self, bool immediate);
using AudioSoundSourceGetSoundPriorityFunc = uint32_t (*)(AudioSoundSource_c* self, uint32_t handle);
using AudioSoundSourceDeletingDtorFunc = AudioSoundSource_c* (*)(AudioSoundSource_c* self, uint32_t flags);
// CreateSound(self, cue, flags, startOffset, positional, registered, delay): the sound of a cue (its token) made. The
// sound's handle; -1 without one, 0 when it failed to initialise.
using AudioSoundSourceCreateSoundFunc = uint32_t (*)(AudioSoundSource_c* self, uint32_t cue, uint32_t flags, int32_t startOffset, bool positional, bool* registered, float delay);

struct AudioSoundSourceFuncs_s {
  Fn<AudioSoundSourceSetListenerFunc> setListener;                // +0x00
  Fn<AudioSoundSourceGetFloatFunc> getDistanceFromListener;       // +0x04
  Fn<AudioSoundSourceVoidFunc> checkSoundCulling;                 // +0x08
  Fn<AudioSoundSourceGetVecFunc> getPosition;                     // +0x0C
  Fn<AudioSoundSourceVoidFunc> update;                            // +0x10
  Fn<AudioSoundSourceTestFunc> is3D;                              // +0x14
  Fn<AudioSoundSourceTestFunc> isActive;                          // +0x18
  Fn<AudioSoundSourcePrepareSoundFunc> prepareSound;              // +0x1C
  Fn<AudioSoundSourceSetPropertiesFunc> setProperties;            // +0x20
  Fn<AudioSoundSourceSetVecFunc> setPosition;                     // +0x24
  Fn<AudioSoundSourceSetConeFunc> setCone;                        // +0x28
  Fn<AudioSoundSourceSetVecFunc> setDirection;                    // +0x2C
  Fn<AudioSoundSourceSetVecFunc> setUp;                           // +0x30
  Fn<AudioSoundSourceSetVecFunc> setVelocity;                     // +0x34
  Fn<AudioSoundSourceGetConeFunc> getCone;                        // +0x38
  Fn<AudioSoundSourceGetVecFunc> getDirection;                    // +0x3C
  Fn<AudioSoundSourceGetVecFunc> getUp;                           // +0x40
  Fn<AudioSoundSourceGetVecFunc> getVelocity;                     // +0x44
  Fn<AudioSoundSourceSetOwnerFunc> setOwnerGameObject;            // +0x48
  Fn<AudioSoundSourceGetOwnerFunc> getOwnerGameObject;            // +0x4C
  Fn<AudioSoundSourceIsOwnedFunc> isOwnedByGameObject;            // +0x50
  Fn<AudioSoundSourceDebugDrawConeFunc> debugDrawCone;            // +0x54
  Fn<AudioSoundSourceDebugDraw3DCuesFunc> debugDraw3DCues;        // +0x58
  Fn<AudioSoundSourceVoidFunc> debugShowPlayingCues;              // +0x5C
  Fn<AudioSoundSourceSetFlagsFunc> setFlags;                      // +0x60
  Fn<AudioSoundSourceSetPathFunc> setPath;                        // +0x64
  Fn<AudioSoundSourceCompareFunc> isCloserThan;                   // +0x68
  Fn<AudioSoundSourceCompareFunc> isFurtherThan;                  // +0x6C
  Fn<AudioSoundSourceTestFunc> unknown_70;                        // +0x70: false in every kind (the base's is pure)
  Fn<AudioSoundSourceAttachCueFunc> attachCue;                    // +0x74
  Fn<AudioSoundSourcePauseSoundFunc> pauseSound;                  // +0x78
  Fn<AudioSoundSourceIsSoundPausedFunc> isSoundPaused;            // +0x7C
  Fn<AudioSoundSourceStopSoundFunc> stopSound;                    // +0x80
  Fn<AudioSoundSourceStopAllSoundsFunc> stopAllSounds;            // +0x84
  Fn<AudioSoundSourceGetSoundPriorityFunc> getSoundPriority;      // +0x88
  Fn<AudioSoundSourceDeletingDtorFunc> deletingDtor;              // +0x8C
  Fn<AudioSoundSourceCreateSoundFunc> createSound;                // +0x90
};

// ---------------------------------------------------------------------------------------------------------------------
// The sources

// AudioSoundSource_c (100).
struct AudioSoundSource_c {
  Ptr<const AudioSoundSourceFuncs_s> vtable;
  Ptr<AudioSystem_c> system;                     // +0x04
  Ptr<AudioWorkspace_c> workspace;               // +0x08: the workspace it was made in
  Ptr<AudioListenerManager_c> listeners;         // +0x0C: the workspace's
  Ptr<AudioSubmixVoiceManager_c> submixVoices;   // +0x10: the workspace's
  audioSoundSourceCueMap_s cues;                 // +0x14
  audioSoundSourceLoudMap_s loudSources;         // +0x20
  int32_t listener;                              // +0x2C: the closest listener (a centre source's own), -1 for none
  uint32_t workspaceId;                          // +0x30
  int32_t ownHandle;                             // +0x34: the handle the source manager knows it by, -1 until set
  float volume;                                  // +0x38: every sound's volume is scaled by it
  int32_t channels;                              // +0x3C: 0 until the first sound sets it (1 for a centre source)
  uint32_t effectChain;                          // +0x40: the DSP chain its voices are made with, -1 for none
  uint32_t connectionInfo;                       // +0x44: what its cues' voices are connected with, -1 for none
  uint8_t releasable;                            // +0x48: cleared by flag 8 (the source manager keeps it)
  uint8_t pad_49[3];
  uint32_t reverbType;                           // +0x4C: the reverb type at the source
  uint32_t lastReverbType;                       // +0x50
  uint32_t connectionModel;                      // +0x54: the audio system's 3D connection model, 0 without reverb
  float delayScale;                              // +0x58: the audio system's +0x144, what distances are scaled by
  float delayDivisor;                            // +0x5C: the audio system's +0x148, what the scaled distance is divided by
  uint8_t fireAndForget;                         // +0x60: deleted by the source manager once its sounds have ended
  uint8_t pad_61[3];
};

// AudioSoundSource3DPoint_c (216).
struct AudioSoundSource3DPoint_c : AudioSoundSource_c {
  uint8_t cullingEnabled;    // +0x64: cleared by flag 1
  uint8_t defaultSpatial;    // +0x65: only default spatial values, so it may share a cluster (cleared by flag 4)
  uint8_t pad_66[2];
  ml::mlVec position;        // +0x68
  ml::mlVec lastPosition;    // +0x74
  float maxDistance;         // +0x80: the largest of its cues', scaled by the workspace
  int32_t cluster;           // +0x84: its cluster's id, -1 for none
  ml::mlVec velocity;        // +0x88
  ml::mlVec direction;       // +0x94
  ml::mlVec up;              // +0xA0
  cue::X3DCone cone;         // +0xAC: X3DAUDIO_CONE
  float emitterRadius;       // +0xCC
  Ptr<void> owner;           // +0xD0: the game object that owns it, null for none
  uint32_t ownerPart;        // +0xD4: -1 for none
};

// AudioSoundSource3DLine_c (220).
struct AudioSoundSource3DLine_c : AudioSoundSource3DPoint_c {
  Ptr<AudioPath_c> path;     // +0xD8: the path followed, referenced while followed
};

// AudioSoundSourceCentre_c (100).
struct AudioSoundSourceCentre_c : AudioSoundSource_c {};

// AudioSoundSourceMulti_c (100).
struct AudioSoundSourceMulti_c : AudioSoundSource_c {};

// The flags SetFlags takes.
inline constexpr uint32_t kSourceFlagNoCulling = 1;
inline constexpr uint32_t kSourceFlagAdvancedSpatial = 4;
inline constexpr uint32_t kSourceFlagNotReleasable = 8;

// No sound handle, or no listener. (No cluster is submix_types.h's kNoCluster.)
inline constexpr uint32_t kNoSoundHandle = 0xFFFFFFFFu;
inline constexpr int32_t kNoSourceListener = -1;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioSoundSourceCueNode_s) == 24 && sizeof(audioSoundSourceLoudNode_s) == 24 && sizeof(audioSoundSourceNode_s) == 24);
static_assert(sizeof(AudioLoudSoundEvent_s) == 24 && sizeof(AudioSoundSourceFuncs_s) == 148);
static_assert(sizeof(AudioSoundSource_c) == 100 && sizeof(AudioSoundSource3DPoint_c) == 216 && sizeof(AudioSoundSource3DLine_c) == 220);
static_assert(sizeof(AudioSoundSourceCentre_c) == 100 && sizeof(AudioSoundSourceMulti_c) == 100);
#endif

}  // namespace detip::native::fwaudio
