#pragma once

// ui_xui_ingame_competition_lobby, native: what the lobby's files share: the session and slot lookups stage 1 inlines,
// the slot ready body two functions inline, and the sends to every member.

#include <cstdint>
#include <cstring>

#include "game/asset/asset.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_pending.h"

namespace detip::native::ui::lobby {

inline constexpr uint32_t kSessionGroup = 0;
inline constexpr uint32_t kSessionCompetition = 1;
inline constexpr uint32_t kSessionOther = 101;
inline constexpr uint32_t kLiveChannel = 4;
inline constexpr uint32_t kSendToOne = 1;
inline constexpr uint32_t kSendToAll = 2;
inline constexpr uint32_t kAllMembers = 0xFFFFFFFFu;
inline constexpr uint8_t kNoKey = 0xFF;
inline constexpr uint32_t kTextChars = 2048;
inline constexpr uint32_t kAbilityClose = 194;
inline constexpr uint32_t kAbilityAccept = 80;
inline constexpr uint32_t kAbilityBack = 3;

// The lobby messages and their ids.
inline constexpr uint32_t kMsgSessionKey = 407;
inline constexpr uint32_t kMsgSlotReady = 409;
inline constexpr uint32_t kMsgSlot = 410;
inline constexpr uint32_t kMsgSlotsInitialised = 411;
inline constexpr uint32_t kMsgAskHostForSlots = 412;
inline constexpr uint32_t kMsgAvatarData = 413;
inline constexpr uint32_t kMsgCompetitorData = 414;
inline constexpr uint32_t kMsgSharedNumbers = 415;
inline constexpr uint32_t kMsgLaunching = 416;
inline constexpr uint32_t kMsgKeepAlive = 417;
inline constexpr uint32_t kMsgMemberJoined = 418;
inline constexpr uint32_t kMsgTweakNumber = 421;
inline constexpr uint32_t kMsgLaunch = 431;
inline constexpr uint32_t kMsgUserValue = 432;

using asset::assetManCloseData;

// The members of a session, null without one.
inline live::liveSessionGroup_s* MembersOf(live::liveSessionInst_s* session) {
  return session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr;
}

// The session is starting, running or ending (states 2, 4 and 3), the states the messages go out in.
inline bool SessionIsRunning(const live::liveSessionInst_s* session) {
  const int32_t state = live::liveSessionInstGetState(session);
  return state == 2 || state == 4 || state == 3;
}

// Whether a member of a member table has a connected user.
inline bool MemberConnected(live::liveSessionGroup_s* members, int32_t member) {
  live::liveSessionUser_s* user = live::liveSessionGroupGetUser(members, member);
  return user != nullptr && (*live::liveSessionUserGetFlags(user) & 1u) != 0;
}

// The ui system's user's session key in the competition session, -1 when the user is not signed in.
inline uint32_t MySessionKey() {
  const uint32_t me = live::liveUiSystemGetUser();
  return live::liveUserGroupIsSignedIn(me) != 0 ? live::liveUserGroupGetSessionKey(me, kSessionCompetition) : 0xFFFFFFFFu;
}

// A session's group as liveSessionGroupGet inlines it: the other session for key 101, else the session of the key.
inline live::liveSessionInst_s* SessionOfKey(uint32_t key) {
  return live::liveSessionsGetByKey(key);
}

// The index of the lobby's own slot among the four (the one whose pad is this box's), or 4 when none is.
inline uint32_t FindMySlot(const uiCompetitionLobby_s* self) {
  const uint8_t mine = self->user;
  uint32_t slot = 0;
  while (slot < kCompetitionSlots && self->slots[slot]->pad != mine) {
    ++slot;
  }
  return slot;
}

// The focus element of this box's user (none for a user that is neither a pad nor 255).
inline uiXuiHandle MyFocus(const uiCompetitionLobby_s* self) {
  const uint8_t mine = self->user;
  if (mine < 4) {
    return uiXuiGetUserFocus(mine);
  }
  return mine == kNoKey ? uiXuiGetNoUserFocus() : 0;
}

// The slot index whose player, pinata or ready button is `element`, or -1.
inline int32_t SlotOfButton(const uiCompetitionLobby_s* self, uiXuiHandle element) {
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    if (element == gamer->playerItem || element == gamer->playerPinata || element == gamer->playerCheck) {
      return static_cast<int32_t>(slot);
    }
  }
  return -1;
}

// A message without data sent to every connected member of `session` (liveMsgsOutboxSendEx to each member's address
// on channel 4).
inline void SendToMembers(live::liveSessionInst_s* session, uint32_t messageId, const void* data) {
  if (session == nullptr || !SessionIsRunning(session)) {
    return;
  }
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
  for (int32_t i = 0; i < count; ++i) {
    const uint8_t member = live::liveSessionInstGetMemberKey(session, i);
    if (!MemberConnected(members, static_cast<int8_t>(member))) {
      continue;
    }
    // The member's address is game/live's network address (live_access.cpp hands it out under this module's name).
    const auto* address = reinterpret_cast<const live::liveNetworkAddress_s*>(live::liveSessionGroupGetAddress(members, member));
    if (address == nullptr) {
      continue;
    }
    live::liveMsgsOutboxSendEx(nullptr, kSessionOther, 1, messageId, kLiveChannel, data, nullptr, 0, address, 0, 1, 0, 0);
  }
}

// The body of CompetitionLobby::SetSlotReady, which _MeProcessOfflinePlayerButtonPress, _MeLaunchCompetition and the
// game message handler inline: the slot's ready state and ready image; when every slot turns ready the wheel's
// seconds are set (with more than one session member playing, else 0) and online the shared numbers, the competitor
// data, the tweak number and every slot's avatar data are sent; when one stops the wheel is put back. With `send` the
// slot and state go to every connected member as message 409.
inline void ApplySlotReady(uiCompetitionLobby_s* self, uint32_t slot, int32_t state, uint32_t send) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  XuiElementSetShow(gamer->checkImage, 1);
  if (gamer->ready == state) {
    return;
  }
  gamer->ready = state;
  if (state < 3) {
    const void* texture = state == 0 ? gamer->crossIcon.get() : (state == 1 ? gamer->tickIcon.get() : gamer->inCompetitionIcon.get());
    uiXuiSystemImageElementSetTexture(gamer->checkImage, texture);
  }
  int32_t allReady = 1;
  for (uint32_t other = 0; other < kCompetitionSlots; ++other) {
    if (self->slots[other]->ready != 1) {
      allReady = 0;
    }
  }
  if (self->allReady != allReady) {
    self->allReady = allReady;
    if (allReady != 0) {
      live::liveSessionGroup_s* members = MembersOf(live::liveSessionsGetByKey(kSessionCompetition));
      const float seconds = live::liveSessionGroupGetPlaying(members) > 1 ? uiCompetitionLobbyDataGetWheelSeconds(self->data) : 0.0f;
      self->countdown = seconds;
      if (self->live != 0) {
        CompetitionLobby_meSendSharedNumbers();
        CompetitionLobby__SendCompetitorData(self);
        const uint32_t mine = FindMySlot(self);
        if (mine != kCompetitionSlots && self->slots[mine] != nullptr && self->live != 0) {
          CompetitionLobby___MeSyncTweakNumber(self, kAllMembers);
          for (uint32_t other = 0; other < kCompetitionSlots; ++other) {
            CompetitionLobby___MeSyncAvatarData(self, self->slots[other], kAllMembers);
          }
        }
      }
    } else {
      CompetitionLobby_meSpinWheel(self->wheel, 0.0f);
    }
  }
  if (send == 0) {
    return;
  }
  uiCompetitionMsgSlotReady_s data;
  data.slot = slot;
  data.state = static_cast<uint32_t>(state);
  data.key = static_cast<uint8_t>(MySessionKey());
  SendToMembers(live::liveSessionsGetByKey(kSessionCompetition), kMsgSlotReady, &data);
}

// The quit question of a slot asked of the lobby, about the slot's cursor.
inline void ConfirmQuit(uiCompetitionLobby_s* lobby, uiCompetitionLobbySlot_s* slot) {
  CompetitionLobby___MeSetConfirmQuit(lobby, slot, lobby->padCursors[slot->index], 1);
}

// A word of a lobby message stored at an unaligned address, and read back, in host order: the message pack reads and
// writes the words it compresses as host words.
inline void StoreMsgWord(uint8_t* at, uint32_t value) {
  std::memcpy(at, &value, sizeof(value));
}

inline uint32_t LoadMsgWord(const uint8_t* at) {
  uint32_t value;
  std::memcpy(&value, at, sizeof(value));
  return value;
}

// The garden scene told the lobby is leaving the competition (supportPinataMsg_Send_LeavingCompetition(scene, 1,
// flag)). The lobby passes a flag word where the native definition types the third argument as a competitor avatar
// (the message's +8 word either way); the word is handed over as it is.
inline uint32_t SendLeavingCompetition(uint32_t flag) {
  return support::supportPinataMsg_Send_LeavingCompetition(app::appSceneGetSceneInState(1), 1, reinterpret_cast<avatar::avatarInst_s*>(static_cast<uintptr_t>(flag)));
}

// The tweak number shown in its text.
inline void ShowTweakNumber(uiCompetitionLobby_s* self) {
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kTextChars, u"%u", self->tweak);
  uiXuiTextElementSetText(self->tweakNumber, text);
}

// A waiting invite scene played back and forgotten.
inline void DropPendingInvite(uiCompetitionLobby_s* self) {
  const int32_t invite = self->pendingInvite;
  self->searchMode = 0;
  if (invite != -1) {
    uiGamePlayBackScene(0, static_cast<uint32_t>(invite));
    self->pendingInvite = -1;
  }
}

}  // namespace detip::native::ui::lobby
