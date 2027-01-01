// live_online_voice, native: the console's voice engine (XHV, live_online_pending.h), always muted. There is no voice
// chat until a voice service backs it (the Discord SDK is the plan). The engine is made and answers every call the way
// a console with no headset plugged in does: no local talker has a headset, so no chat data is ever ready, and the
// voice that arrives from other players is taken and dropped, so no remote talker is ever heard talking. The game's
// voice code runs its usual paths around it, the same as for a player without a headset.

#include <cstdint>

#include "game/live/live_online_pending.h"

namespace detip::native::platform::online {

// The one engine the game makes (liveVoiceManagerInit). It keeps nothing: every talker is muted.
struct VoiceEngine_s {
  uint32_t maxLocalTalkers = 0;
  uint32_t maxRemoteTalkers = 0;
};

namespace {

constexpr int32_t kOk = 0;                                       // S_OK
constexpr int32_t kPending = static_cast<int32_t>(0x8000000Au);  // E_PENDING: no chat data to read

VoiceEngine_s& Engine() {
  static VoiceEngine_s engine;
  return engine;
}

}  // namespace

// XAudioInitialize: the game's audio is the platform's; nothing to start for voice.
int32_t AudioInitialize() {
  return kOk;
}

// XHVCreateEngine: the muted engine, whatever the talker counts and processing modes.
int32_t VoiceEngineCreate(uint32_t maxLocalTalkers, uint32_t maxRemoteTalkers, [[maybe_unused]] const uint32_t* localModes, [[maybe_unused]] uint32_t localModeCount, [[maybe_unused]] const uint32_t* remoteModes, [[maybe_unused]] uint32_t remoteModeCount, VoiceEngine_s** engine) {
  Engine().maxLocalTalkers = maxLocalTalkers;
  Engine().maxRemoteTalkers = maxRemoteTalkers;
  *engine = &Engine();
  return kOk;
}

// The processing modes and the talkers: taken, nothing changes, since nobody is heard.
void VoiceEngineStartLocalProcessingModes([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user, [[maybe_unused]] const uint32_t* modes, [[maybe_unused]] uint32_t count) {}

void VoiceEngineStopLocalProcessingModes([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user, [[maybe_unused]] const uint32_t* modes, [[maybe_unused]] uint32_t count) {}

void VoiceEngineStartRemoteProcessingModes([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid, [[maybe_unused]] const uint32_t* modes, [[maybe_unused]] uint32_t count) {}

void VoiceEngineStopRemoteProcessingModes([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid, [[maybe_unused]] const uint32_t* modes, [[maybe_unused]] uint32_t count) {}

void VoiceEngineRegisterLocalTalker([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user) {}

void VoiceEngineUnregisterLocalTalker([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user) {}

uint32_t VoiceEngineRegisterRemoteTalker([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid) {
  return kOk;
}

void VoiceEngineUnregisterRemoteTalker([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid) {}

void VoiceEngineSetPlaybackPriority([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid, [[maybe_unused]] uint32_t user, [[maybe_unused]] uint32_t priority) {}

// No local talker has a headset, so no chat data is ready, and a read finds none.
uint32_t VoiceEngineIsHeadsetPresent([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user) {
  return 0;
}

uint32_t VoiceEngineGetDataReadyFlags([[maybe_unused]] VoiceEngine_s* engine) {
  return 0;
}

int32_t VoiceEngineGetLocalChatData([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint32_t user, [[maybe_unused]] uint8_t* data, uint32_t* size, uint32_t* packets) {
  *size = 0;
  *packets = 0;
  return kPending;
}

// Voice from another player: all of it taken (*size left as given, the bytes consumed) and dropped. Nobody is heard.
uint32_t VoiceEngineSubmitIncomingChatData([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid, [[maybe_unused]] const uint8_t* data, [[maybe_unused]] uint32_t* size) {
  return kOk;
}

uint32_t VoiceEngineIsRemoteTalking([[maybe_unused]] VoiceEngine_s* engine, [[maybe_unused]] uint64_t xuid) {
  return 0;
}

}  // namespace detip::native::platform::online
