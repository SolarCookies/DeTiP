#pragma once

// playback, native: the functions of the R1Engine playback library, the clock an animation runs on. Each is marked with
// its guest symbol where it is defined.

#include <cstdint>

#include "lib/playback/playback_types.h"

namespace detip::native::playback {

// playback.cpp
int16_t playbackGetPlayCount(const playback* time);
uint32_t playbackGetPlayDirection(const playback* time);
uint32_t playbackGetPlayMode(const playback* time);
float playbackGetPosition(const playback* time);
float playbackGetSpeed(const playback* time);
uint16_t playbackGetRuntimeFrameskip(const playback* time);
void playbackSetPlayDirection(playback* time, uint32_t direction);
void playbackSetPlayMode(playback* time, uint32_t mode);
void playbackSetPosition(playback* time, float position);
void playbackSetSpeed(playback* time, float speed, float frameRate);
void playbackSetSpeedAsDuration(playback* time, float duration, float frameRate);
void playbackInit(playback* time);
void playbackUpdateState(playback* time, float elapsedTime);

}  // namespace detip::native::playback
