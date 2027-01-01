// live_voice_manager, native: the voice chat manager (stage 1 game/live/live_voice/live_voice_manager.cpp): the voice
// engine set up, whether a user may talk, the talkers being muted or heard, the voice data sent to the session users
// and the voice workspace's current setting.

#include "core/native.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kPrivilegeMultiplayerSessions = 254;  // XPRIVILEGE_MULTIPLAYER_SESSIONS (stage 1 calls it communications)
constexpr uint32_t kModeNone = 0xFFFFFFFFu;
constexpr uint32_t kPlaybackPriorityNever = 0xFFFF;  // XHV_PLAYBACK_PRIORITY_NEVER
constexpr uint32_t kLocalModeCount = 2;
constexpr uint32_t kRemoteModes = 2;  // the remote modes' index in the processing mode words

// liveUserPrivilegeResult_e
constexpr int32_t kPrivilegeNotAllowed = 1;
constexpr int32_t kPrivilegeFriendsOnly = 2;

// The notifications the manager follows: the voice setting, and the changes that refresh the remote talkers.
constexpr uint32_t kSettingNotifyMask = 0x02000009u;
constexpr uint32_t kSignInNotifyMask = 17;
constexpr uint32_t kMuteListNotifyMask = 0x04000002u;
constexpr uint32_t kFriendsNotifyMask = 0x04000003u;

// The voice message (28): its session key, four member sizes and the voice after them, sent unreliably; and the mute
// message (30) on the voice and data channel with properties 6.
constexpr uint32_t kMsgVoice = 28;
constexpr uint32_t kMsgMute = 30;
constexpr uint32_t kMuteProperties = 6;
constexpr uint32_t kVoiceMsgBytes = 5;
constexpr uint32_t kStoragePropertyVoice = 2;

uint64_t TalkerXuid(const liveVoiceRemoteTalker_s* talker) {
  return talker->member->id;
}

// liveVoiceSendVoiceData's step for one session user: a message holding the voice of every local talker the user does
// not mute and whose voice is ready, sent to the user's address in session key 0 or 1 and its packet ended.
void SendVoiceToUser(liveSessionUser_s* user, uint8_t* buffer) {
  const uint32_t flags = user->properties;
  if ((flags & kUserInUse) == 0) {
    return;
  }
  if (user->inSession[0] == 0 && user->inSession[1] == 0) {
    return;
  }
  if ((flags & kUserTalker) == 0) {
    return;
  }
  uint32_t key = 0;
  const liveNetworkAddress_s* address = nullptr;
  for (uint32_t k = 0; k < kSessionKeys; ++k) {
    address = &user->addresses[k];
    if (address->addressSet != 0) {
      key = k;
      break;
    }
  }
  if (address->addressSet == 0) {
    return;
  }
  uint8_t message[kVoiceMsgBytes] = {static_cast<uint8_t>(key), 0, 0, 0, 0};
  Ptr<uint8_t> cursor = buffer;
  uint32_t bits = 0;
  uint8_t packed = 0;
  Ptr<liveMsgsStorage_s> storage = nullptr;
  const liveVoiceRemoteTalker_s& remote = user->remoteTalker;
  for (ds::dsLinkedListNode_s* node = liveVoiceManagerGetWorkspace()->localTalkers.nextPtr; node != nullptr; node = node->nextPtr) {
    liveVoiceLocalTalker_s* talker = OwnerOf<liveVoiceLocalTalker_s>(node);
    const uint32_t index = talker->userIndex;
    if (remote.mutedBy[index][0] != 0 || remote.mutedBy[index][1] != 0 || talker->voiceData == 0) {
      continue;
    }
    liveVoiceLocalTalkerPackVoiceData(key, talker, message, &cursor, &bits, &packed);
  }
  const uint32_t size = bits;
  if (size == 0) {
    return;
  }
  liveMsgsOutboxSendEx(&storage, key, kChannelVoiceAndData, kMsgVoice, packed, message, nullptr, 0, address, size + 7, 0, 0, 0);
  liveMsgsStorage_s* sent = storage;
  meLiveMsgsOutboxTerminatePacket(sent, key, kChannelVoiceAndData, address, buffer, size, 1, 1);
  sent->properties |= kStoragePropertyVoice;
}

}  // namespace

// liveVoiceManagerUserCanTalk(mode, user) (name proposed): whether the signed in user may use voice: always for a mode
// above 1, for mode 1 only signed in to Live, with the multiplayer privilege and allowed to communicate.
int32_t liveVoiceManagerUserCanTalk(uint32_t mode, uint32_t user) {
  const liveUserInst_s& inst = liveUserGroupGetWorkspace()->users[user];
  if (inst.set == 0 || mode < 1) {
    return 0;
  }
  if (mode != 1) {
    return 1;
  }
  if (inst.state != kUserStateActiveLive) {
    return 0;
  }
  int32_t allowed = 0;
  platform::online::UserCheckPrivilege(user, kPrivilegeMultiplayerSessions, &allowed);
  if (allowed == 0) {
    return 0;
  }
  return liveUserPrivilegeCanCommunicate(user) == kPrivilegeNotAllowed ? 0 : 1;
}
DETIP_NATIVE(sub_8223F800, liveVoiceManagerUserCanTalk);

// liveVoiceManagerSetSetting(setting) (name proposed): the voice workspace's setting from the notification's data.
void liveVoiceManagerSetSetting(const game::gameNotifyData_s* setting) {
  liveVoiceManagerGetWorkspace()->setting = setting->data;
}
DETIP_NATIVE(sub_8223F8B0, liveVoiceManagerSetSetting);

// liveVoiceRemoteTalkerRemove(talker, voice) (name proposed): the remote talker unlinked, its remote processing
// stopped and unregistered from the voice engine. The remote talker count is left as it was. Always 0.
uint32_t liveVoiceRemoteTalkerRemove(liveVoiceRemoteTalker_s* talker, platform::online::VoiceEngine_s* voice) {
  Unlink(&talker->link);
  const uint32_t mode = talker->mode;
  if (mode != kModeNone) {
    if (mode == 0) {
      platform::online::VoiceEngineStopRemoteProcessingModes(voice, TalkerXuid(talker), &liveVoiceGetProcessingModes()[kRemoteModes], 1);
    }
    talker->mode = kModeNone;
  }
  platform::online::VoiceEngineUnregisterRemoteTalker(voice, TalkerXuid(talker));
  return 0;
}
DETIP_NATIVE(sub_8223F8C8, liveVoiceRemoteTalkerRemove);

// liveVoiceManagerSetTalkerState(talker, voice, state) (name proposed): a remote talker's processing mode changed:
// its remote processing stopped when it leaves mode 0 and started when it enters it. Always 0.
uint32_t liveVoiceManagerSetTalkerState(liveVoiceRemoteTalker_s* talker, platform::online::VoiceEngine_s* voice, uint32_t state) {
  const uint32_t current = talker->mode;
  if (current == state) {
    return 0;
  }
  if (current == 0) {
    platform::online::VoiceEngineStopRemoteProcessingModes(voice, TalkerXuid(talker), &liveVoiceGetProcessingModes()[kRemoteModes], 1);
  }
  talker->mode = state;
  if (state == 0) {
    platform::online::VoiceEngineStartRemoteProcessingModes(voice, TalkerXuid(talker), &liveVoiceGetProcessingModes()[kRemoteModes + state], 1);
  }
  return 0;
}
DETIP_NATIVE(sub_8223F998, liveVoiceManagerSetTalkerState);

// liveVoiceRemoteTalkerRefreshMute(talker, userIndex, voice) (name proposed): for a local user signed in to Live,
// whether it hears the remote talker: not when any signed in local user (not a guest) may not freely communicate
// (checked only while no local talker has a headset), when the talker is on its mute list, or when its privilege
// allows nobody or only friends and the talker is not one. The result is kept per user, sent to the talker and set as
// its playback priority on the voice engine.
void liveVoiceRemoteTalkerRefreshMute(liveVoiceRemoteTalker_s* talker, uint32_t userIndex, platform::online::VoiceEngine_s* voice) {
  const meLiveUserGroup_s* group = liveUserGroupGetWorkspace();
  if (group->users[userIndex].state != kUserStateActiveLive) {
    return;
  }
  int32_t restricted = 0;
  if (liveVoiceManagerGetWorkspace()->headsets == 0) {
    for (uint32_t user = 0; user < kLocalUsers; ++user) {
      const liveUserInst_s& inst = group->users[user];
      if (inst.set != 0 && inst.guest == 0) {
        restricted |= liveUserPrivilegeCanCommunicate(user) != 0 ? 1 : 0;
      }
    }
  }
  const uint64_t xuid = TalkerXuid(talker);
  int32_t muted = restricted;
  if (restricted == 0) {
    platform::online::UserMuteListQuery(userIndex, xuid, &muted);
    if (muted == 0) {
      const int32_t privilege = liveUserPrivilegeCanCommunicate(userIndex);
      if (privilege == kPrivilegeNotAllowed) {
        muted = 1;
      } else if (privilege == kPrivilegeFriendsOnly) {
        muted = liveFriendsListAreUsersFriends(userIndex, xuid) == 0 ? 1 : 0;
      }
    }
  }
  talker->mutedBy[userIndex][0] = static_cast<uint32_t>(muted);
  liveVoiceRemoteTalkerSendMute(talker, userIndex, static_cast<uint32_t>(muted));
  platform::online::VoiceEngineSetPlaybackPriority(voice, xuid, userIndex, muted != 0 ? kPlaybackPriorityNever : 0);
}
DETIP_NATIVE(sub_8223FA30, liveVoiceRemoteTalkerRefreshMute);

// liveVoiceRemoteTalkerSendMute(talker, userIndex, muted) (name proposed): the mute message (30) sent to the talker's
// member in the current session: the session key, the talker's member key, the user's key and the flag. Nothing when
// the user has no key in the session. Retail quirk: the current session's key is read before it is tested for none
// (guest address 4 without a session, and the send then fails its state test at address 12); natively nothing is
// sent without a session.
void liveVoiceRemoteTalkerSendMute(liveVoiceRemoteTalker_s* talker, uint32_t userIndex, uint32_t muted) {
  liveSessionInst_s* session = liveSessionGetWorkspace()->current;
  if (session == nullptr) {
    return;
  }
  const uint32_t sessionKey = session->key & 0xFF;
  const uint32_t resolved = ResolveKey(sessionKey) & 0xFF;
  if (resolved >= kSessionKeys) {
    return;
  }
  const uint32_t memberKey = static_cast<uint8_t>(talker->member->memberKeys[resolved]);
  const uint32_t userKey = liveUserGroupGetSessionKey(userIndex, sessionKey);
  if (static_cast<int8_t>(userKey) <= -1) {
    return;
  }
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(0));
  net::netPackCommonWorkspace_s* packs = net::netPackCommonGetWorkspace();
  uint32_t value = sessionKey;
  net::netPackInstCompressTo(&packs->sceneId, buffer, &value, 0, 0);
  uint32_t bits = net::netPackInstGetSizeInBits(&packs->sceneId);
  bits += net::netPackCommonCompressSessionKeyTo(buffer, memberKey, bits);
  bits += net::netPackCommonCompressSessionKeyTo(buffer, userKey, bits);
  bits += net::netPackPinataCompressBoolTo(buffer, muted, bits);
  if (IsConnected(session) && static_cast<int8_t>(memberKey) != -1) {
    if (MemberInUse(GroupMember(&session->group, memberKey))) {
      const liveNetworkAddress_s* address = liveSessionGroupGetAddress(&session->group, memberKey);
      if (address != nullptr) {
        liveMsgsOutboxSendEx(nullptr, kSessionKeyCurrent, kChannelVoiceAndData, kMsgMute, kMuteProperties, nullptr, buffer, bits, address, 0, 1, 0, 0);
      }
    }
  }
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_8223FBA0, liveVoiceRemoteTalkerSendMute);

// liveVoiceManagerInit(params): voice set up with the params' talker counts: the audio, the voice engine (two local
// processing modes and one remote), no talkers yet, and the notify callbacks for the setting and the remote talkers.
// The console's XHVCreateEngine also hands back a worker thread; natively there is none. Always 0.
uint32_t liveVoiceManagerInit(const liveMainParams_s* params) {
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  manager->running = 0;
  manager->localTalkerCount = 0;
  manager->headsets = 0;
  manager->maxLocalPlayers = params->voiceMaxLocalPlayers;
  manager->remoteTalkerCount = 0;
  manager->refreshRemote = 0;
  manager->maxRemotePlayers = params->voiceMaxRemotePlayers;
  platform::online::AudioInitialize();
  const uint32_t* modes = liveVoiceGetProcessingModes();
  platform::online::VoiceEngine_s* engine = nullptr;
  platform::online::VoiceEngineCreate(params->voiceMaxLocalPlayers, params->voiceMaxRemoteTalkers, modes, kLocalModeCount, &modes[kRemoteModes], 1, &engine);
  manager->engine = engine;
  manager->workerThread = nullptr;
  manager->remoteTalkers.nextPtr = nullptr;
  manager->localTalkers.prevPtr = nullptr;
  manager->localTalkers.nextPtr = nullptr;
  manager->remoteTalkers.prevPtr = nullptr;
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&manager->settingNotify), 1, kSettingNotifyMask, liveVoiceManagerSetSetting, nullptr);
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&manager->remoteNotify[0]), 0, kSignInNotifyMask, liveVoiceRefreshRemoteTalkersAgain, nullptr);
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&manager->remoteNotify[1]), 2, kMuteListNotifyMask, liveVoiceRefreshRemoteTalkersAgain, nullptr);
  game::gameNotifyCallbackInit(reinterpret_cast<Ptr<game::gameNotifyNode_s>*>(&manager->remoteNotify[2]), 2, kFriendsNotifyMask, liveVoiceRefreshRemoteTalkersAgain, nullptr);
  return 0;
}
DETIP_NATIVE(sub_8223FD78, liveVoiceManagerInit);

// liveVoiceManagerTick() (name proposed): while voice runs, each local talker ticked (the users with a headset
// collected) and each registered remote talker's talking state read; the remote talkers refreshed when asked. Always 0.
int32_t liveVoiceManagerTick() {
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  manager->headsets = 0;
  if (manager->running != 0) {
    const uint32_t ready = platform::online::VoiceEngineGetDataReadyFlags(manager->engine);
    for (ds::dsLinkedListNode_s* node = manager->localTalkers.nextPtr; node != nullptr; node = node->nextPtr) {
      liveVoiceLocalTalker_s* talker = OwnerOf<liveVoiceLocalTalker_s>(node);
      liveVoiceLocalTalkerTick(talker, ready, manager->engine);
      if (talker->headset != 0) {
        manager->headsets |= KeyBit(talker->userIndex);
      }
    }
    for (ds::dsLinkedListNode_s* node = manager->remoteTalkers.nextPtr; node != nullptr; node = node->nextPtr) {
      liveVoiceRemoteTalker_s* talker = OwnerOf<liveVoiceRemoteTalker_s>(node);
      if ((talker->flags & 1) != 0) {
        talker->talking = platform::online::VoiceEngineIsRemoteTalking(manager->engine, TalkerXuid(talker));
      }
    }
  }
  if (manager->refreshRemote != 0) {
    liveVoiceRefreshRemoteTalkers();
    manager->refreshRemote = 0;
  }
  return 0;
}
DETIP_NATIVE(sub_8223FF10, liveVoiceManagerTick);

// liveVoiceLocalTalkerAdd(talker, member, userIndex) (name proposed): the user registered with the voice engine as a
// local talker, the talker set up and started in processing mode 0, then appended to the local talkers. Retail asks
// whether the ui's current user has a headset, not the talker's. liveVoiceLocalTalkerSetMode's result.
uint32_t liveVoiceLocalTalkerAdd(liveVoiceLocalTalker_s* talker, liveSessionUser_s* member, uint32_t userIndex) {
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  platform::online::VoiceEngine_s* engine = manager->engine;
  platform::online::VoiceEngineRegisterLocalTalker(engine, userIndex);
  talker->member = member;
  talker->userIndex = userIndex;
  talker->link.prevPtr = nullptr;
  talker->registered = 1;
  talker->mode = kModeNone;
  talker->timerB = 0.0f;
  talker->flag = 0;
  talker->timerA = 0.0f;
  talker->voiceSize = 0;
  talker->link.nextPtr = nullptr;
  talker->headset = platform::online::VoiceEngineIsHeadsetPresent(engine, ui::uiSystemInstGetUserIndex());
  talker->setting = manager->setting;
  const uint32_t result = liveVoiceLocalTalkerSetMode(talker, engine, 0);
  Append(&manager->localTalkers, &talker->link);
  ++manager->localTalkerCount;
  return result;
}
DETIP_NATIVE(sub_82240008, liveVoiceLocalTalkerAdd);

// liveVoiceSendVoiceData() (name proposed): while a session runs, every session machine in use with a voice flag, a
// talker and an address in session key 0 or 1 is sent (message 28) the voice of every local talker it does not mute
// whose voice is ready, one message per machine. The data buffer is let go of and the local talkers' voice cleared.
void liveVoiceSendVoiceData() {
  if (liveSessionInstIsActiveOrInLobby() == 0 || liveSessionGetWorkspace()->current == nullptr) {
    return;
  }
  liveSessionUsers_s* users = liveSessionUsersGetWorkspace();
  const int32_t count = static_cast<int32_t>(users->machineCount);
  uint8_t* buffer = static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(1));
  for (int32_t i = 0; i < count; ++i) {
    SendVoiceToUser(users->machines[i], buffer);
  }
  ReleaseDataBuffer(buffer);
  for (ds::dsLinkedListNode_s* node = liveVoiceManagerGetWorkspace()->localTalkers.nextPtr; node != nullptr; node = node->nextPtr) {
    liveVoiceLocalTalker_s* talker = OwnerOf<liveVoiceLocalTalker_s>(node);
    if (talker->voiceData != 0) {
      talker->voiceData = 0;
      talker->voiceSize = 0;
    }
  }
}
DETIP_NATIVE(sub_82240110, liveVoiceSendVoiceData);

}  // namespace detip::native::live
