#pragma once

// fwaudio_init_types, native: what the game hands fwaudio when it starts the sound (audioInitData, the beta's struct of
// 0xE4 bytes; docs/re/audio.md 2.1): its memory and file callbacks, its listener, time and loudness callbacks, and the
// sizes and switches AudioSystem_c::Init copies into the engine. The words left as callbackNN and settingNN are
// callbacks and settings the game leaves null; AudioSystem_c::Init copies them as null.

#include <cstdint>

#include "core/native_ptr.h"
#include "ml/ml_types.h"

namespace detip::native::fwaudio {

// The game's memory callbacks: the audio heap and the physical (2048 aligned) memory.
using audioAllocFunc = void* (*)(uint32_t size);
using audioFreeFunc = void (*)(void* block);

// What an asynchronous open or read reports when it is done: the file's handle (-1 for none), its size or the bytes
// read (0 when it failed), and the argument the request was made with.
using audioFileDoneFunc = void (*)(uint32_t handle, uint32_t bytes, void* arg);

// The game's file callbacks: an open queued (path, done, arg), a read queued (handle, offset, size, buffer, done, arg),
// a close queued (handle) and the queue worked through.
using audioFileOpenFunc = void (*)(const char* path, audioFileDoneFunc done, void* arg);
using audioFileReadFunc = void (*)(uint32_t handle, uint32_t offset, uint32_t size, void* buffer, audioFileDoneFunc done, void* arg);
using audioFileCloseFunc = void (*)(uint32_t handle);
using audioFileTickFunc = void (*)();

// XACT's own file I/O pair, which overrides the game's file callbacks when both are given (the beta's
// XACT_READFILE_CALLBACK and XACT_GETOVERLAPPEDRESULT_CALLBACK). The game gives neither.
using audioXactReadFileFunc = int32_t (*)(void* file, void* buffer, uint32_t size, uint32_t* read, void* overlapped);
using audioXactOverlappedResultFunc = int32_t (*)(void* file, void* overlapped, uint32_t* transferred, int32_t wait);

// The listener callback: for a listener, each output only when given, its position, velocity, forward and up, and the
// area's reverb type and amount (the beta's ReverbTypes* and float*).
using audioListenerFunc = void (*)(uint32_t listener, ml::mlVec* position, ml::mlVec* velocity, ml::mlVec* forward, ml::mlVec* up, uint32_t* reverbType, float* reverbAmount);

// The game's frame time as the engine reads it: the frame number, the audio's time scale and the rate.
struct audioGameTime_s {
  uint32_t frame;
  float seconds;
  float rate;
};

using audioGameTimeFunc = void (*)(audioGameTime_s* time);

// The radius of a loud sound of a loudness.
using audioLoudnessFunc = float (*)(int32_t loudness);

// Where an owner game object of a 3D sound is: its position, velocity, direction and up for the object and its part
// (the game gives nullsub_1, which does nothing).
using AudioGameObjectFunc = void (*)(void* owner, uint32_t part, ml::mlVec* position, ml::mlVec* velocity, ml::mlVec* direction, ml::mlVec* up);

// audioInitData (0xE4): what audioInitData::audioInitData starts it as, then what audioMainInit sets. The beta's field
// names where docs/re/audio.md 2.1 has them; the AudioSystem_c field each goes to is AudioSystem_c::Init's business.
struct audioInitData_s {
  Fn<audioAllocFunc> alloc;                                // +0x00
  Fn<audioFreeFunc> free;                                  // +0x04
  Fn<audioAllocFunc> allocAligned;                         // +0x08
  Fn<audioFreeFunc> freeAligned;                           // +0x0C
  Fn<audioFileOpenFunc> fileOpen;                          // +0x10
  Fn<audioFileReadFunc> fileRead;                          // +0x14
  Fn<audioFileCloseFunc> fileClose;                        // +0x18
  Fn<audioFileTickFunc> fileTick;                          // +0x1C
  Fn<audioXactReadFileFunc> xactReadFile;                  // +0x20
  Fn<audioXactOverlappedResultFunc> xactOverlappedResult;  // +0x24
  uint16_t dvdPacketSizeSectors;                           // +0x28: 80, the game 64
  uint16_t pad_2A;
  uint32_t xaudioMaxChannels;                              // +0x2C: 16
  uint32_t submixStages;                                   // +0x30: 3
  uint32_t reverbVoiceFlags;                               // +0x34: 2
  uint32_t submixVoice3DConnectionModel;                   // +0x38: -1, the game 2
  uint8_t xaudioEffects;                                   // +0x3C
  uint8_t pad_3D[3];
  float speakerFloats[4];                                  // +0x40
  uint32_t submixVoiceCount;                               // +0x50
  int32_t loudnessThreshold;                               // +0x54: -1
  uint32_t debugLevel;                                     // +0x58: -1
  Fn<audioListenerFunc> listenerCallback;                  // +0x5C
  uint32_t callback60;                                     // +0x60 to +0x6C: callbacks the game leaves null
  uint32_t callback64;
  uint32_t callback68;
  uint32_t callback6C;
  Fn<audioGameTimeFunc> gameTimeCallback;                  // +0x70
  uint32_t callback74;
  Fn<audioLoudnessFunc> loudnessCallback;                  // +0x78
  uint32_t callback7C;                                     // +0x7C to +0x88: callbacks the game leaves null
  uint32_t callback80;
  uint32_t callback84;
  uint32_t callback88;
  uint8_t cullByDistance;                                  // +0x8C
  uint8_t useDistanceSlider;                               // +0x8D
  uint8_t pad_8E[2];
  float distanceScale;                                     // +0x90: 1.0
  float distanceCurveMinimum;                              // +0x94: 0.01
  float distanceCurveMaximum;                              // +0x98: 250
  uint8_t flag9C;                                          // +0x9C: 1, the game 0
  uint8_t useDoppler;                                      // +0x9D
  uint8_t useReverb;                                       // +0x9E
  uint8_t flag9F;                                          // +0x9F: 1
  uint8_t loadWavebanksOnRequest;                          // +0xA0
  uint8_t pad_A1[3];
  float wavebankTimeOut;                                   // +0xA4: seconds, the game 15
  uint32_t wavebankMemoryLimit;                            // +0xA8: bytes, the game 24 MB
  uint8_t flagAC;                                          // +0xAC
  uint8_t pad_AD[3];
  uint32_t settingB0;                                      // +0xB0 to +0xB8
  uint32_t settingB4;
  uint32_t settingB8;
  uint32_t fallbackCue;                                    // +0xBC: the cue played for a missing one, 0 is none
  uint32_t maxCuesToPreparePerFrame;                       // +0xC0: the game 20
  float maxCueDeferTime;                                   // +0xC4: seconds, the game 0.25
  float dspSettings[5];                                    // +0xC8: 0, then the speaker angles 45, 135, 225, 315
  uint8_t flagDC;                                          // +0xDC
  uint8_t pad_DD[3];
  Fn<AudioGameObjectFunc> gameObjectCallback;              // +0xE0
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(audioInitData_s) == 0xE4);
#endif

}  // namespace detip::native::fwaudio
