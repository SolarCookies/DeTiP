#pragma once

// net_deadreckoning, native: a remote object's position guessed between updates, and the movie player the linker
// placed among the dead reckoning code (stage 1 game/net/net_deadreckoning.cpp; the player's source is game/movie).
//
// netDeadReckoningInst_s is laid out in game/actor/actor_types.h, which had it first.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_types.h"
#include "ml/ml_types.h"

namespace detip::native::platform {

struct XmvPlayer_s;  // a movie being played (the console's IXMediaXmvPlayer, natively our own mp4 player)

}  // namespace detip::native::platform

namespace detip::native::net {

void netDeadReckoningInit(netDeadReckoningInst_s* deadReckoning, const ml::mlVec* currentPos, float interval);
int32_t netDeadReckoningGenerateNewPos(const netDeadReckoningInst_s* deadReckoning, const ml::mlVec* currentPos, ml::mlVec* newPosition);
void netDeadReckoningUpdate(netDeadReckoningInst_s* deadReckoning, const ml::mlVec* actualPos, const ml::mlVec* whereWeThinkWeAre, const ml::mlVec* velocity);

}  // namespace detip::native::net

namespace detip::native::movie {

// The player's callbacks: the start callback (kind 1) and the status callback (kind 2), each with its context.
using moviePlayerWmvCallback = void (*)(void* context);

// The screen rectangle a movie is drawn in (a RECT: left, top, right, bottom).
struct moviePlayerWmvRect_s {
  int32_t left;
  int32_t top;
  int32_t right;
  int32_t bottom;
};

// moviePlayerWmv_s: a movie player (stage 1 game/movie; offsets from the functions in net_deadreckoning.cpp).
struct moviePlayerWmv_s {
  uint32_t started;  // set once a player is made, cleared on release
  uint32_t unknown_04;  // cleared on release
  uint32_t paused;
  Ptr<platform::XmvPlayer_s> player;
  moviePlayerWmvRect_s rectangle;
  float volume;
  Fn<moviePlayerWmvCallback> startCallback;
  Ptr<void> startCallbackContext;
  Fn<moviePlayerWmvCallback> statusCallback;
  Ptr<void> statusCallbackContext;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(moviePlayerWmv_s) == 52);
#endif

uint32_t moviePlayerWmvGetSize();
void moviePlayerWmvSetWindowed(moviePlayerWmv_s* player, uint32_t windowed);

// The console's XMV player as the video scenes name it, natively the platform's player.
using xmvPlayer_s = platform::XmvPlayer_s;

// A player's fields as the video scenes read and write them inline: its XMV player (+12), its frame callback and
// context (+36, +40: the player's start callback), its volume (+32), its first words (+0 started, +4, +8 windowed).
xmvPlayer_s* moviePlayerWmvGetXmv(const moviePlayerWmv_s* player);
xmvPlayer_s* moviePlayerWmvGetXmvPlayer(const moviePlayerWmv_s* player);
void moviePlayerWmvSetFrameCallback(moviePlayerWmv_s* player, moviePlayerWmvCallback callback, void* context);
float* moviePlayerWmvVolume(moviePlayerWmv_s* player);
int32_t* moviePlayerWmvUnknown08(moviePlayerWmv_s* player);
uint32_t* moviePlayerWmvGetTimerWanted(moviePlayerWmv_s* player);
uint32_t* moviePlayerWmvGetPlaying(moviePlayerWmv_s* player);

// IXMediaXmvPlayer_GetStatus (sub_82968390), IXMediaXmvPlayer_SetCallback (sub_829683F8) and the volume of the XMV
// player's voice: the platform's player.
void xmvPlayerGetStatus(xmvPlayer_s* xmv, int32_t* status);
void xmvPlayerSetCallback(xmvPlayer_s* xmv, uint32_t kind, moviePlayerWmvCallback callback, void* context);
void xmvPlayerSetVolume(xmvPlayer_s* xmv, float volume);
int32_t moviePlayerWmvRelease(moviePlayerWmv_s* movie);
int32_t moviePlayerWmvSetStatusCallback(moviePlayerWmv_s* movie, moviePlayerWmvCallback callback, void* context);
int32_t moviePlayerWmvRenderFrame(moviePlayerWmv_s* movie);
int32_t moviePlayerWmvStop(moviePlayerWmv_s* movie);
platform::XmvPlayer_s* moviePlayerWmvPlayMemory(moviePlayerWmv_s* movie, const void* data, uint32_t size);
platform::XmvPlayer_s* moviePlayerWmvPlayFile(moviePlayerWmv_s* movie, const char* tag);
void moviePlayerWmvSetFullscreen(moviePlayerWmv_s* movie);
int32_t meGetFileNameForMovieCopy(moviePlayerWmv_s* unused, const char* movie, char* out);

}  // namespace detip::native::movie
