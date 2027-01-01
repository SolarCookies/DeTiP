#pragma once

// pinataactor, native: the structures of other modules that a pinata actor holds in place (so they need a layout here)
// while those modules have no native version. Each is laid out as far as the pinata actor files reach, with the guest
// sizes checked in 32 bit pointer mode, and moves to its own module when that module goes native.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/live/live_string_verify_types.h"

namespace detip::native::scene {

struct scenePinataTrigger_s;        // a garden trigger (scenePinataTriggerInit, 82549708; scenePinataTrigger_Serialise, 82549B98)
struct scenePinataTriggerAvatar_s;  // an avatar that sets triggers off (scenePinataTriggerRegisterAvatar, 82549860)

}  // namespace detip::native::scene

namespace detip::native::support {

// supportPinataTalkToPlayerData_s (stage 1 support, supportPinataTalkToPlayerData_Serialise 82557F78; 180 bytes): a
// pinata's talk to the player. _pinataactorInstConstruct clears it and keeps this box's session key at +176.
// The fields are the serialiser's.
inline constexpr uint32_t kTalkSpeechAssetSize = 128;

struct supportPinataTalkToPlayerData_s {
  uint32_t state;                          // +0x00 nonzero while the pinata talks to the player (the message handler's stop test)
  char speechAsset[kTalkSpeechAssetSize];  // +0x04 the speech's asset id (a name)
  uint32_t playerMustListen;               // +0x84
  int32_t standState;                      // +0x88
  float optionalParams[4];                 // +0x8C the speech bubble's params (uiXuiClassSpeechBubbleParams)
  uint32_t hasOptionalParams;              // +0x9C
  uint32_t saveSpeech;                     // +0xA0
  int32_t phraseType;                      // +0xA4
  float oldCamPitch;                       // +0xA8
  float oldCamDist;                        // +0xAC
  uint8_t sessionKey;                      // +0xB0 this box's key in the session, 0xFF without a signed in user
  uint8_t unknown_B1[3];                   // +0xB1
};

static_assert(sizeof(supportPinataTalkToPlayerData_s) == 180 && offsetof(supportPinataTalkToPlayerData_s, sessionKey) == 0xB0);

}  // namespace detip::native::support

namespace detip::native::live {

struct liveMsg_s;  // a received live message (stage 1 game/live)

}  // namespace detip::native::live
