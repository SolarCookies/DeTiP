// live_voice, native: voice chat over the voice and data channel (stage 1 game/live/live_voice.cpp): the voice
// manager's start up and shut down, the remote talkers registered with the voice engine, incoming voice handed to it,
// and the remote muting messages.

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

// The voice header's pack (the guest's entries at 0x82BF19E0) and the size the guest keeps before it.
constexpr net::netPackEntry_s kVoicePackEntries[] = {
    net::U32Entry(0, 3),
    net::U32Entry(0, 1),
    net::U32Entry(0, 100),
};
constexpr uint32_t kVoicePackSize = 78;

// The messages the voice module takes: 27 to 31, of which it handles the remote muting (30).
constexpr uint32_t kVoiceMsgFirst = 27;
constexpr uint32_t kVoiceMsgLast = 31;
constexpr uint32_t kMsgRemoteMuting = 30;

// A voice message (28) unpacked: its session key, then a size per member key of the voice that follows it.
constexpr uint32_t kVoiceMsgBytes = 8;
constexpr uint32_t kVoiceMsgSizes = 1;

}  // namespace

// liveVoiceRefreshRemoteTalkers() (name proposed): every remote talker's muting refreshed for each of the four local
// users.
void liveVoiceRefreshRemoteTalkers() {
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  for (ds::dsLinkedListNode_s* node = manager->remoteTalkers.nextPtr; node != nullptr; node = node->nextPtr) {
    for (uint32_t local = 0; local < kLocalUsers; ++local) {
      liveVoiceRemoteTalkerRefreshMute(OwnerOf<liveVoiceRemoteTalker_s>(node), local, manager->engine);
    }
  }
}
DETIP_NATIVE(sub_822403D0, liveVoiceRefreshRemoteTalkers);

// liveVoiceAddRemoteTalker(talker, user) (name proposed): the session user registered with the voice engine as a
// remote talker, set up for every local user and appended to the remote talkers.
void liveVoiceAddRemoteTalker(liveVoiceRemoteTalker_s* talker, liveSessionUser_s* user) {
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  platform::online::VoiceEngine_s* engine = manager->engine;
  talker->link.prevPtr = nullptr;
  talker->link.nextPtr = nullptr;
  talker->flagA = 0;
  talker->member = user;
  talker->mode = 0xFFFFFFFFu;
  talker->flags = 1;
  platform::online::VoiceEngineRegisterRemoteTalker(engine, user->id);
  liveVoiceManagerSetTalkerState(talker, engine, 0);
  for (uint32_t local = 0; local < kLocalUsers; ++local) {
    talker->mutedBy[local][0] = 0;
    talker->mutedBy[local][1] = 0;
    liveVoiceRemoteTalkerRefreshMute(talker, local, engine);
  }
  Append(&manager->remoteTalkers, &talker->link);
  ++manager->remoteTalkerCount;
}
DETIP_NATIVE(sub_82240428, liveVoiceAddRemoteTalker);

// liveVoiceRefreshRemoteTalkersAgain(data) (name proposed): the same refresh as a notify callback (the j_ entry the
// linker kept).
void liveVoiceRefreshRemoteTalkersAgain([[maybe_unused]] const game::gameNotifyData_s* data) {
  liveVoiceRefreshRemoteTalkers();
}
DETIP_NATIVE(sub_82240518, liveVoiceRefreshRemoteTalkersAgain);

// liveVoiceHandleVoiceMessage(engine, data, bit, voice) (name proposed): a voice message: for each of the four member
// keys of its session, that many bytes of voice at *voice handed to the engine for the key's member (when in use);
// *voice moves on past them either way.
void liveVoiceHandleVoiceMessage(platform::online::VoiceEngine_s* engine, const uint8_t* data, uint32_t bit, const uint8_t** voice) {
  uint8_t message[kVoiceMsgBytes] = {};
  liveMsgsInstUnpackUsingStaticBufferForEx(data, message, nullptr, nullptr, bit);
  liveSessionGroup_s* group = GroupOf(SessionInst(message[0]));
  if (group == nullptr) {
    return;
  }
  for (uint32_t key = 0; key < kGroupSlots; ++key) {
    const uint32_t bytes = message[kVoiceMsgSizes + key];
    if (bytes != 0) {
      const liveSessionUser_s* member = GroupMember(group, key);
      if (MemberInUse(member)) {
        uint32_t size = bytes;
        platform::online::VoiceEngineSubmitIncomingChatData(engine, member->id, *voice, &size);
      }
    }
    *voice += bytes;
  }
}
DETIP_NATIVE(sub_82240520, liveVoiceHandleVoiceMessage);

// liveVoiceInit(params): the voice manager started, the voice header's pack set up, and the remote muting handler
// registered. Returns 0.
int32_t liveVoiceInit(const liveMainParams_s* params) {
  liveVoiceManagerInit(params);
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  net::netPackInstInit(&manager->pack, kVoicePackEntries);
  manager->packSize = kVoicePackSize;
  manager->packPlayers = params->maxNumOfPlayers;
  const uint32_t handler = liveMsgsInboxRegisterHandler(meLiveVoiceMessageHandler, kVoiceMsgFirst, kVoiceMsgLast, 0, nullptr);
  liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
  voice->active = 1;
  voice->handler = handler;
  voice->sessions = 0;
  return 0;
}
DETIP_NATIVE(sub_82240628, liveVoiceInit);

// meLiveVoiceShutdown(): the handler unregistered and voice inactive. Returns 0.
int32_t meLiveVoiceShutdown() {
  liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
  if (voice->active != 0) {
    liveMsgsInboxUnregisterHandler(voice->handler);
    voice->handler = 0;
    voice->active = 0;
  }
  return 0;
}
DETIP_NATIVE(sub_822406F8, meLiveVoiceShutdown);

// meLiveVoiceMessageHandler(user, data, bit, address, context): remote muting (message 30): whether the talking member
// of one key is muted by the listening member of another, in the session the message names, kept in the listener's
// remote talker under the talker's user index. Returns 0.
uint32_t meLiveVoiceMessageHandler([[maybe_unused]] liveSessionUser_s* user, const uint8_t* data, uint32_t bit, [[maybe_unused]] const liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  uint32_t id = 0;
  net::netPackInstCompressFrom(liveMsgsGetPack(), data, &id, 0, bit);
  if ((id & 0xFFFF) != kMsgRemoteMuting) {
    return 0;
  }
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  liveMsgsInstUnpackUsingStaticBufferForEx(data, nullptr, buffer, nullptr, bit);
  uint8_t sessionKey = 0;
  uint8_t talkingKey = 0;
  uint8_t listeningKey = 0;
  uint32_t muted = 0;
  const uint32_t first = net::netPackCommonCompressSceneIdFrom(buffer, &sessionKey, 0);
  const uint32_t second = net::netPackCommonCompressSessionKeyFrom(buffer, &talkingKey, first) + first;
  const uint32_t third = net::netPackCommonCompressSessionKeyFrom(buffer, &listeningKey, second) + second;
  net::netPackPinataCompressBoolFrom(buffer, &muted, third);
  liveSessionGroup_s* group = GroupOf(SessionInst(sessionKey));
  const liveSessionUser_s* talking = GroupMember(group, talkingKey);
  liveSessionUser_s* listening = GroupMember(group, listeningKey);
  if (talking != nullptr && listening != nullptr) {
    // Retail indexes by the talker's user index unchecked: -1 (no user) lands on the listener's member flag B, any
    // other index past the four users outside the talker; natively only the former is kept.
    const uint32_t index = talking->valueA;
    if (index < kLocalUsers) {
      listening->remoteTalker.mutedBy[index][1] = muted;
    } else if (index == 0xFFFFFFFFu) {
      listening->remoteTalker.flagB = muted;
    }
  }
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_82240750, meLiveVoiceMessageHandler);

}  // namespace detip::native::live
