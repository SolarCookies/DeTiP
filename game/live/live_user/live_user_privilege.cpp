// live_user_privilege, native: what a user's profile allows (stage 1 game/live/live_user/live_user_privilege.cpp):
// talking to others and seeing what others made. The source file map also puts the local voice talkers here: their
// modes, their removal and their tick.

#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/obj/obj.h"

namespace detip::native::live {

namespace {

// XPRIVILEGE_*: each pair is the full privilege and its friends only form.
constexpr uint32_t kPrivilegeCommunications = 252;
constexpr uint32_t kPrivilegeCommunicationsFriendsOnly = 251;
constexpr uint32_t kPrivilegeUserCreatedContent = 247;
constexpr uint32_t kPrivilegeUserCreatedContentFriendsOnly = 246;

constexpr uint32_t kLocalModeCount = 2;
constexpr uint32_t kModeNone = 0xFFFFFFFFu;
constexpr float kTimerSendBy = std::bit_cast<float>(0x3E4CCCCDu);  // 0.2, 0x82BF12BC: how long voice data may wait
constexpr float kTimerKeepAlive = 0.5f;                            // 0x820CC70C
constexpr uint32_t kErrorPending = 0x8000000Au;                   // E_PENDING
constexpr uint32_t kErrorOutOfMemory = 0x8007000Eu;               // E_OUTOFMEMORY

// liveUserPrivilegeResult_e: 0 allowed, 1 not allowed, 2 with friends only. The result of a failed check is what the
// frame held before (natively not allowed).
int32_t CheckPrivilege(uint32_t userIndex, uint32_t full, uint32_t friendsOnly) {
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(userIndex, full, &allowed);
  if (allowed != 0) {
    return 0;
  }
  platform::online::UserCheckPrivilege(userIndex, friendsOnly, &allowed);
  return (allowed != 0 ? 1 : 0) + 1;
}

// The voice engine's local processing mode `mode` started or stopped for the user, when it is one of the local modes.
void StartLocalMode(platform::online::VoiceEngine_s* voice, uint32_t user, uint32_t mode) {
  if (mode < kLocalModeCount) {
    platform::online::VoiceEngineStartLocalProcessingModes(voice, user, &liveVoiceGetProcessingModes()[mode], 1);
  }
}

void StopLocalMode(platform::online::VoiceEngine_s* voice, uint32_t user, uint32_t mode) {
  if (mode < kLocalModeCount) {
    platform::online::VoiceEngineStopLocalProcessingModes(voice, user, &liveVoiceGetProcessingModes()[mode], 1);
  }
}

// The talker's member key in the session of a key (101 the current one).
uint32_t TalkerMemberKey(const liveVoiceLocalTalker_s* talker, uint32_t sessionKey) {
  return static_cast<uint8_t>(talker->member->memberKeys[ResolveKey(sessionKey) & 0xFF]);
}

// The chat data of the talker's user read from the voice engine (at most 100 bytes a read) until it has no more,
// each read appended to the talker's buffer.
void GatherChatData(liveVoiceLocalTalker_s* talker, uint32_t dataReadyFlags, platform::online::VoiceEngine_s* voice) {
  const uint32_t user = talker->userIndex;
  const uint32_t bit = (user & 0x20) != 0 ? 0u : (1u << (user & 0x3F));
  if ((bit & dataReadyFlags) == 0 || static_cast<int32_t>(obj::objNetSyncCanSync(0)) < 0) {
    return;
  }
  int32_t result = 0;
  do {
    uint8_t data[kVoiceDataCapacity];
    uint32_t packets = 0;
    uint32_t read = kVoiceDataCapacity;
    result = platform::online::VoiceEngineGetLocalChatData(voice, talker->userIndex, data, &read, &packets);
    const uint32_t code = static_cast<uint32_t>(result);
    if (code != kErrorPending && code != kErrorOutOfMemory && result == 0) {
      uint32_t size = read;
      if (kVoiceDataCapacity - talker->voiceSize < size) {
        talker->voiceData = 1;
        liveVoiceSendVoiceData();
        size = read;
      }
      uint8_t* dst = talker->voiceBytes + talker->voiceSize;
      if (size != 0 && dst != data) {
        std::memcpy(dst, data, size);
        size = read;
      }
      talker->voiceSize += size;
      if (talker->timerB == 0.0f) {
        talker->timerB = kTimerSendBy;
      }
      talker->timerA = kTimerKeepAlive;
    }
  } while (static_cast<int32_t>(obj::objNetSyncCanSync(static_cast<uint32_t>(result))) >= 0);
}

}  // namespace

// liveVoiceLocalTalkerSetMode(talker, voice, mode) (name proposed): the local talker moved to another processing mode:
// the old one stopped and the new one started on the voice engine. Always 0.
uint32_t liveVoiceLocalTalkerSetMode(liveVoiceLocalTalker_s* talker, platform::online::VoiceEngine_s* voice, uint32_t mode) {
  const uint32_t current = talker->mode;
  if (current == mode) {
    return 0;
  }
  StopLocalMode(voice, talker->userIndex, current);
  talker->mode = mode;
  StartLocalMode(voice, talker->userIndex, mode);
  return 0;
}
DETIP_NATIVE(sub_8223F670, liveVoiceLocalTalkerSetMode);

// liveVoiceLocalTalkerRemove(talker, voice) (name proposed): the local talker unlinked, its processing mode stopped,
// unregistered from the voice engine and reset. Always 0.
uint32_t liveVoiceLocalTalkerRemove(liveVoiceLocalTalker_s* talker, platform::online::VoiceEngine_s* voice) {
  if (talker->link.prevPtr) {
    talker->link.prevPtr->nextPtr = talker->link.nextPtr;
  }
  if (talker->link.nextPtr) {
    talker->link.nextPtr->prevPtr = talker->link.prevPtr;
  }
  const uint32_t mode = talker->mode;
  talker->link.prevPtr = nullptr;
  talker->link.nextPtr = nullptr;
  if (mode != kModeNone) {
    StopLocalMode(voice, talker->userIndex, mode);
    talker->mode = kModeNone;
  }
  platform::online::VoiceEngineUnregisterLocalTalker(voice, talker->userIndex);
  talker->userIndex = kModeNone;
  talker->flag = 0;
  talker->registered = 0;
  talker->timerA = 0.0f;
  talker->timerB = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_8223F5A0, liveVoiceLocalTalkerRemove);

// liveVoiceLocalTalkerPackVoiceData(sessionKey, talker, sizes, cursor, bits, packed) (name proposed): the talker's
// waiting voice data appended at *cursor, *cursor and *bits moved on, *packed set and the data's size written in the
// member's byte of sizes (one past the member key in the session). Whether the talker had data waiting.
uint32_t liveVoiceLocalTalkerPackVoiceData(uint32_t sessionKey, liveVoiceLocalTalker_s* talker, uint8_t* sizes, Ptr<uint8_t>* cursor, uint32_t* bits, uint8_t* packed) {
  if (talker->voiceData == 0) {
    return talker->voiceData;
  }
  const uint32_t size = talker->voiceSize;
  const uint8_t* source = talker->voiceBytes;
  uint8_t* destination = *cursor;
  if (size != 0 && destination != source) {
    std::memcpy(destination, source, size);
  }
  const uint32_t copied = talker->voiceSize;
  const uint32_t key = ResolveKey(sessionKey);
  *cursor = static_cast<uint8_t*>(*cursor) + copied;
  *bits += copied * 8;
  *packed = 1;
  const int32_t member = talker->member->memberKeys[key & 0xFF];
  sizes[member + 1] = static_cast<uint8_t>(copied);
  return talker->voiceData;
}
DETIP_NATIVE(sub_8223F708, liveVoiceLocalTalkerPackVoiceData);

// liveUserPrivilegeCanCommunicate(userIndex): whether the user may talk to everybody (0), nobody (1) or friends only
// (2).
int32_t liveUserPrivilegeCanCommunicate(uint32_t user) {
  return CheckPrivilege(user, kPrivilegeCommunications, kPrivilegeCommunicationsFriendsOnly);
}
DETIP_NATIVE(sub_8223F198, liveUserPrivilegeCanCommunicate);

// liveUserPrivilegeCanViewUserCreateContent(userIndex): whether the user may see content made by everybody (0),
// nobody (1) or friends only (2).
int32_t liveUserPrivilegeCanViewUserCreateContent(uint32_t user) {
  return CheckPrivilege(user, kPrivilegeUserCreatedContent, kPrivilegeUserCreatedContentFriendsOnly);
}
DETIP_NATIVE(sub_8223F218, liveUserPrivilegeCanViewUserCreateContent);

// liveVoiceLocalTalkerTick(talker, dataReadyFlags, voice) (name proposed): the talker's timers counted down; a change
// of its headset or of the voice setting sent to the session's members; then, while a session runs and the voice
// engine has chat data for the talker's user, the data gathered into the talker's buffer (sent first when it would
// overflow 100 bytes), with the send timer started and the keep alive timer reset. The talker has data waiting while
// its buffer holds any. Always 0.
uint32_t liveVoiceLocalTalkerTick(liveVoiceLocalTalker_s* talker, uint32_t dataReadyFlags, platform::online::VoiceEngine_s* voice) {
  CountDown(talker->timerA);
  CountDown(talker->timerB);
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  const uint32_t headset = platform::online::VoiceEngineIsHeadsetPresent(voice, talker->userIndex);
  if (static_cast<int32_t>(headset) != static_cast<int32_t>(talker->headset)) {
    const uint32_t sessionKey = CurrentKey();
    liveSessionInstSendMemberFlagA(TalkerMemberKey(talker, sessionKey), sessionKey, headset);
    talker->headset = headset;
    manager->refreshRemote = 1;
  }
  const uint32_t setting = manager->setting;
  if (static_cast<int32_t>(setting) != static_cast<int32_t>(manager->settingSent)) {
    const uint32_t sessionKey = CurrentKey();
    liveSessionInstSendMemberFlagB(TalkerMemberKey(talker, sessionKey), sessionKey, setting);
    const uint32_t sent = manager->setting;
    manager->settingSent = sent;
    talker->setting = sent;
  }
  if (liveSessionInstIsActiveOrInLobby() != 0) {
    GatherChatData(talker, dataReadyFlags, voice);
    talker->voiceData = talker->voiceSize != 0 ? (talker->voiceData != 0 ? 1u : 0u) : 0u;
  }
  return 0;
}
DETIP_NATIVE(sub_8223F298, liveVoiceLocalTalkerTick);

}  // namespace detip::native::live
