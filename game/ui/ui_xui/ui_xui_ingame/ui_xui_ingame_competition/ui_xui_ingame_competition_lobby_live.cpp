// ui_xui_ingame_competition_lobby_live, native: the competition lobby's live session work: the shared random numbers,
// the slot, avatar and competitor data sent to and received from the other boxes (the live inbox handler), the host's
// moves, the search and join modes, the slots given to friends, invites, offline players and the ai, the ticks, the
// launch and the game message handler.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_pagelist.h"
#include "game/game_live/game_live_search_result.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_support.h"
#include "game/video/video.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

using namespace lobby;

namespace {

constexpr float kSharedNumberRange = 50.0f;
constexpr float kKeepAliveDue = 0.001f;  // 0x3A83126F
constexpr float kWheelStopped = 0.65f;   // 0x3F266666
constexpr uint32_t kNotYet = 0x00140A05;
constexpr uint32_t kPlayerRemoved = 0x8014060B;
constexpr uint32_t kRemovedByHost = 0x8014060B;
constexpr int32_t kVerifyPending = 4304;
constexpr int32_t kVerifyNoReply = 997;  // a verify's reply code while it has no reply (ERROR_IO_PENDING)
constexpr uint32_t kGroupKindOffline = 2;
constexpr uint32_t kMsgAddPlayer = 58;
constexpr uint32_t kMsgSelectedSlotChanged = 242;
constexpr uint32_t kMsgSlotChanged = 710;
constexpr uint32_t kStatJoined = 9294;
constexpr int32_t kSearchFailed = 2;
constexpr uint32_t kUserCount = 4;

// The character events the lobby says.
constexpr uint32_t kEventTableLobby = 383;
constexpr uint32_t kEventLineLeave = 234;
constexpr uint32_t kEventLineLeft = 89;
constexpr uint32_t kEventLineSessionLost = 96;
constexpr uint32_t kEventLineSessionEnding = 243;
constexpr uint32_t kEventTableUsers = 173;
constexpr uint32_t kEventLineSignedIn = 250;
constexpr uint32_t kPopupKicked = 81;

// The objMsg ids the game message handler takes.
constexpr uint32_t kMsgSessionMember = 127;
constexpr uint32_t kMsgPlayerRemovedObj = 128;
constexpr uint32_t kMsgHostingChanged = 132;
constexpr uint32_t kMsgSessionCreated = 133;
constexpr uint32_t kMsgLeftSession = 134;
constexpr uint32_t kMsgSessionEnding = 135;
constexpr uint32_t kMsgLiveUsersChanged = 246;
constexpr uint32_t kMsgLiveLinkLost = 251;
constexpr uint32_t kMsgLiveSignIn = 252;
constexpr uint32_t kMsgButton = 295;
constexpr uint32_t kMsgSceneChanged = 672;
constexpr uint32_t kMsgSceneKilled = 673;

// The button actions the handler takes (a button message without data is 220).
constexpr uint32_t kButtonNone = 220;
constexpr uint32_t kButtonGamerCard = 2;
constexpr uint32_t kButtonBack = 3;
constexpr uint32_t kButtonAccept = 80;
constexpr uint32_t kButtonExit = 82;
constexpr uint32_t kButtonConfirmYes = 118;
constexpr uint32_t kButtonConfirmNo = 119;
constexpr uint32_t kButtonSlotAction = 143;
constexpr uint32_t kAbilityExit = 82;
constexpr uint32_t kAbilityConfirmYes = 118;
constexpr int32_t kAppSceneIdLobbyRestart = 5;

// The game messages the handler reads, each an objMsg_s with its data after the id.
struct MsgSessionMember {
  obj::objMsg_s head;
  uint8_t session;  // +4
  uint8_t member;   // +5
  uint8_t unknown_06[2];
  uint32_t value;   // +8
};
struct MsgPlayerRemoved {
  obj::objMsg_s head;
  uint8_t member;   // +4
  uint8_t session;  // +5
};
struct MsgSessionCreated {
  obj::objMsg_s head;
  Ptr<live::liveSessionInst_s> session;  // +4
};
struct MsgWords {
  obj::objMsg_s head;
  uint32_t a;        // +4
  uint32_t b;        // +8
  uint32_t handled;  // +12
};
struct MsgButton {
  obj::objMsg_s head;
  Ptr<const uint32_t> button;  // +4 the button's data, its action first
  Ptr<const void> trigger;     // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;            // +12
};
struct MsgScene {
  obj::objMsg_s head;
  Ptr<app::appScene_s> scene;  // +4
};
struct MsgSlot {
  obj::objMsg_s head;
  uint32_t slot;  // +4
};

// A handle given as a popup's or event's context and back.
void* ContextOfHandle(uint32_t handle) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
}
uint32_t HandleOfContext(void* context) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context));
}

// The scrolly list's or popup's callbacks the lobby hands out.
void CloseOrLeaveCallback(void* context) {
  CompetitionLobby_meCloseOrLeaveByHandle(HandleOfContext(context));
}
void CloseByHandleCallback(void* context) {
  CompetitionLobby_meCloseByHandle(HandleOfContext(context));
}
void KickedCallback(void* context) {
  meKickedByHostCallback(HandleOfContext(context));
}
void RestoreFocusCallback(void* context) {
  CompetitionLobby_meRestoreFocus(static_cast<uiCompetitionLobby_s*>(context));
}
void LeaveCallback(void* context, uint32_t a, uint32_t cancelled) {
  CompetitionLobby_meLeaveCallback(static_cast<uiCompetitionLobby_s*>(context), a, cancelled);
}

// The send target of a member key: every member for -1, else that one.
uint32_t SendMode(uint32_t member) {
  return static_cast<int8_t>(member) == -1 ? kSendToAll : kSendToOne;
}

// The node `index` of the search results' list: the walk stops at the end of the list.
live::liveSearchResultsUnit_s* SearchResultNode(int32_t index) {
  live::liveSearchResultsUnit_s* node = live::liveSearchResultsGetFirst();
  for (int32_t i = 0; node != nullptr && i != index; ++i) {
    node = live::liveSearchResultsUnitGetNext(node);
  }
  return node;
}

// The box's title address asked for until it answers.
void WaitForTitleXnAddr(platform::online::XnAddr_s* address) {
  while (platform::online::GetTitleXnAddr(address) == 0) {
  }
}

// The code of a verify's reply (its first result, read inline), kVerifyNoReply without a reply.
int32_t ReplyCode(const live::liveSupportStringVerify_s& verify) {
  return verify.reply != nullptr ? live::liveSupportStringVerifyReplyGetResult(verify.reply.get()) : kVerifyNoReply;
}

// A slot's verified name shown once its string verify has finished: the verified string, or the pinata's kind name
// when the verify turned the name down.
void ShowVerifiedName(uiCompetitionLobbySlot_s* gamer) {
  uint32_t finished = 0;
  const int32_t status = live::liveSupportStringVerifyHasFinishedProcessing(&gamer->verify, &finished);
  if ((status != 0 && status != kVerifyPending) || finished == 0) {
    return;
  }
  const int32_t code = status == 0 ? ReplyCode(gamer->verify) : status;
  const char16_t* text = code == 0 || code == kVerifyPending ? live::liveSupportStringVerifyGetString(&gamer->verify) : pinataobj::pinataobjGetLocName(gamer->record.tag);
  char16_t buffer[kCompetitionNameChars];
  libcmt::wcsncpy_s(buffer, kCompetitionNameChars, text, kCompetitionNameChars - 1);
  uiTextExpandIconTokens(gamer->html[2], buffer, 0, 1, 2, 1);
  libcmt::wcsncpy_s(gamer->record.name, kCompetitionNameChars, buffer, kCompetitionNameChars - 1);
}

// A user's bit in a user mask, as slw makes it (0 from a shift of 32 or more).
uint32_t UserBit(uint32_t user) {
  return (user & 0x20u) != 0 ? 0u : 1u << (user & 0x1Fu);
}

}  // namespace

// The lobby's shared numbers sent to every member (name proposed: CompetitionLobby_meSendSharedNumbers)(): message 415
// with a copy of the five numbers, through the competition session.
uint32_t CompetitionLobby_meSendSharedNumbers() {
  uint32_t data[support::kCompetitionSharedNumbers];
  const uint32_t* numbers = support::supportPinataCompetitionGetWorkspace()->shared;
  for (uint32_t i = 0; i < support::kCompetitionSharedNumbers; ++i) {
    data[i] = numbers[i];
  }
  return live::liveSessionGroupSendMessage(live::liveSessionsGetByKey(kSessionCompetition), kSendToAll, kAllMembers, 1, kMsgSharedNumbers, kLiveChannel, data, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825F56C8, CompetitionLobby_meSendSharedNumbers);

// CompetitionLobby::GetNextEmptySlot(this) (the IDA name; it deals the shared numbers): online, each of the five
// numbers is drawn anew from 0 to 49 by the thread's random seed, and the numbers are sent. Returns the send's result
// (0 offline, where the original leaves the lobby's address).
uint32_t CompetitionLobby__GetNextEmptySlot(uiCompetitionLobby_s* self) {
  if (self->live == 0) {
    return 0;
  }
  uint32_t* numbers = support::supportPinataCompetitionGetWorkspace()->shared;
  for (uint32_t i = 0; i < support::kCompetitionSharedNumbers; ++i) {
    const float unit = ml::RandomUnit();
    numbers[i] = static_cast<uint32_t>(static_cast<int32_t>(unit * kSharedNumberRange));
  }
  return CompetitionLobby_meSendSharedNumbers();
}
DETIP_NATIVE(sub_825F5600, CompetitionLobby__GetNextEmptySlot);

// CompetitionLobby::HostMigrated(this): this box became the host. A session request (the show again callback, this,
// active) is queued on the competition session and kept as the lobby's, the competition type is set again from the
// start, its game mode asked for, the competition session marked as joined and the migration noted, then the
// session's properties and contexts are set. Returns 0.
uint32_t CompetitionLobby__HostMigrated(uiCompetitionLobby_s* self) {
  auto* request = static_cast<uiCompetitionSessionRequest_s*>(ds::dsPageListInsert(live::liveSessionInstGetRequests(live::liveSessionsGetByKey(kSessionCompetition))));
  request->callback = CompetitionLobby_meShowAgain;
  request->lobby = self;
  request->active = 1;
  self->search = request;
  CompetitionLobby___MeSetCompetitionType(self, 0);
  support::supportPinataCompetitionGetGameModeFromType(self->type);
  live::liveSessionInstSetWord492(live::liveSessionsGetByKey(kSessionCompetition), 1);
  support::supportPinataCompetitionGetWorkspace()->joining = 1;
  game::gameLiveSessionPropertiesSetDynamicSessionPropertiesAndContexts();
  return 0;
}
DETIP_NATIVE(sub_825F5860, CompetitionLobby__HostMigrated);

// CompetitionLobby's search request given back (name proposed: CompetitionLobby_meReleaseSearch)(this): the request
// pushed on the front of the competition session's requests' free queue and counted.
void CompetitionLobby_meReleaseSearch(uiCompetitionLobby_s* self) {
  uiCompetitionSessionRequest_s* request = self->search;
  if (request == nullptr) {
    return;
  }
  ds::dsPageList_s* requests = live::liveSessionInstGetRequests(live::liveSessionsGetByKey(kSessionCompetition));
  ds::dsLinkedQueueSentinel_s& free = requests->freeListSentinel;
  ds::dsLinkedQueueNode_s* link = ds::PageListFreeNode(request);
  request->active = 0;
  ++requests->numFreeBlocks;
  request->callback = nullptr;
  if (free.last == nullptr) {
    free.last = link;
  }
  link->next = free.first;
  free.first = link;
  self->search = nullptr;
}
DETIP_NATIVE(sub_825F2A40, CompetitionLobby_meReleaseSearch);

// The show again callback (name proposed: CompetitionLobby_meShowAgain)(this): asked for again.
void CompetitionLobby_meShowAgain(uiCompetitionLobby_s* self) {
  self->showAgain = 1;
}
DETIP_NATIVE(sub_825FB020, CompetitionLobby_meShowAgain);

// CompetitionLobby::_MeSyncTweakNumber(this, member): the lobby's tweak number and this box's session key sent as
// message 421 to `member` (every member for -1).
uint32_t CompetitionLobby___MeSyncTweakNumber(uiCompetitionLobby_s* self, uint32_t member) {
  struct {
    uint32_t tweak;
    uint8_t key;
  } data;
  data.tweak = self->tweak;
  data.key = static_cast<uint8_t>(MySessionKey());
  return live::liveSessionGroupSendMessage(live::liveSessionsGetByKey(kSessionCompetition), SendMode(member), member, 1, kMsgTweakNumber, kLiveChannel, &data, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825F6158, CompetitionLobby___MeSyncTweakNumber);

// The lobby's leave announced (name proposed: CompetitionLobby_meSendLeaveEvent)(this): in a multiplayer game with a
// live lobby, character event 383 line 234 is said with the lobby's owner and scene id, its callback closing the lobby
// or leaving the competition.
uint32_t CompetitionLobby_meSendLeaveEvent(uiCompetitionLobby_s* self) {
  const int32_t multiplayer = live::liveSessionInstIsMultiplayerGame(kSessionCompetition);
  if (multiplayer == 0 || self->live == 0) {
    return static_cast<uint32_t>(multiplayer);
  }
  return game::gameEventSendCharacterFromTableEx(kEventTableLobby, kEventLineLeave, 0xFFFFFFFFu, 0u, static_cast<void*>(self->scene.scene.owner.get()), 0u, CloseOrLeaveCallback, ContextOfHandle(self->scene.scene.id), nullptr, 0, 0, 1, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
}
DETIP_NATIVE(sub_825F96D0, CompetitionLobby_meSendLeaveEvent);

// The lobby closed by its handle, or the competition left (name proposed: CompetitionLobby_meCloseOrLeaveByHandle)
// (handle): a live lobby of a valid handle closes; otherwise the garden scene sends that it leaves the competition.
uint32_t CompetitionLobby_meCloseOrLeaveByHandle(uint32_t handle) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
  if (uiXuiHandleIsValid(object) != 0) {
    auto* lobby = static_cast<uiCompetitionLobby_s*>(entity::scenecontrol::CompetitionLobby__GetObjectFromHandle(object));
    if (lobby->live != 0) {
      CompetitionLobby__Close(lobby, 0);
      return 0;
    }
  }
  return SendLeavingCompetition(1);
}
DETIP_NATIVE(sub_825FAF60, CompetitionLobby_meCloseOrLeaveByHandle);

// The lobby closed by its handle (name proposed: CompetitionLobby_meCloseByHandle)(handle): the lobby of a valid
// handle closes.
void CompetitionLobby_meCloseByHandle(uint32_t handle) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
  if (uiXuiHandleIsValid(object) != 0) {
    CompetitionLobby__Close(static_cast<uiCompetitionLobby_s*>(entity::scenecontrol::CompetitionLobby__GetObjectFromHandle(object)), 1);
  }
}
DETIP_NATIVE(sub_825FAF08, CompetitionLobby_meCloseByHandle);

// meKickedByHostCallback(handle): the host kicked this box. The lobby of a valid handle closes when the competition
// scene (state 6) is up, else goes to lobby mode 6. Returns the handle test.
uint32_t meKickedByHostCallback(uint32_t handle) {
  constexpr int32_t kSceneCompetition = 6;
  const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
  const int32_t valid = uiXuiHandleIsValid(object);
  if (valid == 0) {
    return 0;
  }
  auto* lobby = static_cast<uiCompetitionLobby_s*>(entity::scenecontrol::CompetitionLobby__GetObjectFromHandle(object));
  if (app::appSceneGetSceneInState(kSceneCompetition) != nullptr) {
    CompetitionLobby__Close(lobby, 1);
  } else {
    CompetitionLobby___MeSetLobbyMode(lobby, static_cast<uint32_t>(kCompetitionLobbyModeKickedAsked));
  }
  return static_cast<uint32_t>(valid);
}
DETIP_NATIVE(sub_825FB268, meKickedByHostCallback);

// Whether the session holder's own member is in the session and local (name proposed: CompetitionLobby_meHostIsLocal).
uint32_t CompetitionLobby_meHostIsLocal() {
  const uint32_t user = live::liveSessionInstGetOwnMember(live::liveSessionsGetByKey(kSessionGroup));
  if (live::liveSessionGroupUserIsSet(kSessionGroup, user) == 0) {
    return 0;
  }
  return live::liveSessionGroupUserIsLocal(kSessionGroup, user) != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825F5B48, CompetitionLobby_meHostIsLocal);

// Whether the host is a remote player (name proposed: CompetitionLobby_meHostIsRemote)(): 1 while the session runs and
// its own member is not a local one, else 0.
uint32_t CompetitionLobby_meHostIsRemote() {
  if (live::liveSessionInstIsActive(kSessionGroup) == 0) {
    return 0;
  }
  const uint32_t user = live::liveSessionInstGetOwnMember(live::liveSessionsGetByKey(kSessionGroup));
  if (live::liveSessionGroupUserIsSet(kSessionGroup, user) != 0 && live::liveSessionGroupUserIsLocal(kSessionGroup, user) != 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_825FA690, CompetitionLobby_meHostIsRemote);

// CompetitionLobby::AllSlotsUpToDate(this): 0 when a connected member's slot has no user yet and is not offline, else 1.
uint32_t CompetitionLobby__AllSlotsUpToDate(uiCompetitionLobby_s* self) {
  uint32_t upToDate = 1;
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    if (!MemberConnected(MembersOf(session), static_cast<int32_t>(slot))) {
      continue;
    }
    const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    if (static_cast<int8_t>(gamer->user) > -1) {
      continue;
    }
    if (gamer->state != kCompetitionSlotOffline) {
      upToDate = 0;
    }
  }
  return upToDate;
}
DETIP_NATIVE(sub_825F6748, CompetitionLobby__AllSlotsUpToDate);

// The value of a user's slot set and sent (name proposed: CompetitionLobby_meSetUserValue)(this, user, value): the
// slot of the user keeps the value and, for a local user active in the competition session, message 432 carries the
// user and the value to the session.
uint32_t CompetitionLobby_meSetUserValue(uiCompetitionLobby_s* self, uint32_t user, uint32_t value) {
  const int32_t wanted = static_cast<int8_t>(user);
  uint32_t slot = 0;
  while (slot < kCompetitionSlots && static_cast<int8_t>(self->slots[slot]->user) != wanted) {
    ++slot;
  }
  if (slot == kCompetitionSlots) {
    return 0;
  }
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  if (gamer == nullptr) {
    return 0;
  }
  gamer->value = value;
  const int32_t active = live::liveSessionGroupUserIsActive(kSessionCompetition, user);
  if (active == 0) {
    return 0;
  }
  const int32_t local = live::liveSessionGroupUserIsLocal(kSessionCompetition, user);
  if (local == 0) {
    return 0;
  }
  uint8_t data[5];
  data[0] = static_cast<uint8_t>(user);
  StoreMsgWord(data + 1, value);
  live::liveSessionSendMessage(kSessionCompetition, kSendToAll, kAllMembers, 1, kMsgUserValue, kLiveChannel, data, 0, 0);
  return 0;
}
DETIP_NATIVE(sub_825FB760, CompetitionLobby_meSetUserValue);

// The open public places made private (name proposed: CompetitionLobby_meMakeOpenPlacesPrivate)(): with the session
// running and public places left in the competition session, as many are swapped for private ones as the session has
// members playing beyond the first (one fewer when the garden scene has a partner cursor), then the lobby's details
// are sent. Retail quirk: the public places are read through a missing competition session; natively that reads as 0.
uint32_t CompetitionLobby_meMakeOpenPlacesPrivate() {
  if (live::liveSessionInstIsActive(kSessionGroup) == 0) {
    return 0;
  }
  int32_t places = live::liveSessionGroupGetPlaying(MembersOf(live::liveSessionsGetByKey(kSessionGroup))) - 1;
  app::appScene_s* scene = app::appSceneGetSceneInState(1);
  if (scene != nullptr && cursor::cursorMainGetPartnerCursor(cursor::appSceneGetCursorMain(scene)) != nullptr) {
    --places;
  }
  live::liveSessionInst_s* competition = live::liveSessionsGetByKey(kSessionCompetition);
  if (competition != nullptr && live::liveSessionInstGetPublicPlaces(competition) != 0 && places > 0) {
    for (; places > 0; --places) {
      live::liveSessionInstSwapPublicForPrivate(kSessionCompetition);
    }
  }
  support::meSendCompetitionLobbyDetails();
  return 0;
}
DETIP_NATIVE(sub_825F4388, CompetitionLobby_meMakeOpenPlacesPrivate);

// CompetitionLobby::_MeIsMySlot(gamer): for a local user of the competition session, 1 when the user's session key is
// not this box's and otherwise whether its member is set up; 0 for anyone else.
uint32_t CompetitionLobby___MeIsMySlot(const uiCompetitionLobbySlot_s* gamer) {
  const uint32_t user = gamer->user;
  if (live::liveSessionGroupUserIsSet(kSessionCompetition, user) == 0 || live::liveSessionGroupUserIsLocal(kSessionCompetition, user) == 0) {
    return 0;
  }
  const int32_t member = static_cast<int8_t>(user);
  live::liveSessionGroup_s* members = MembersOf(live::liveSessionsGetByKey(kSessionCompetition));
  const uint32_t setUp = live::liveSessionUserGetSetUp(live::liveSessionGroupGetUser(members, member)) != 0 ? 1u : 0u;
  const uint32_t key = MySessionKey();
  if (member != static_cast<int8_t>(key)) {
    return 1;
  }
  return setUp;
}
DETIP_NATIVE(sub_825F2BE8, CompetitionLobby___MeIsMySlot);

// The launch sent (name proposed: CompetitionLobby_meSendLaunch)(this): message 431 to every connected member of the
// running session.
uint32_t CompetitionLobby_meSendLaunch(uiCompetitionLobby_s*) {
  SendToMembers(live::liveSessionsGetByKey(kSessionGroup), kMsgLaunch, nullptr);
  return 0;
}
DETIP_NATIVE(sub_825F47E8, CompetitionLobby_meSendLaunch);

// CompetitionLobby::SendCompetitorData(this): the competition type sent as message 414 to every connected member of
// the competition session.
uint32_t CompetitionLobby__SendCompetitorData(uiCompetitionLobby_s* self) {
  const uint32_t data = self->type;
  SendToMembers(live::liveSessionsGetByKey(kSessionCompetition), kMsgCompetitorData, &data);
  return 0;
}
DETIP_NATIVE(sub_825F6658, CompetitionLobby__SendCompetitorData);

// CompetitionLobby::HandleReceivedCompetitorData(this, a, msg): the host's data unpacked; when this box's slot waits
// for it (ready) the five shared numbers are taken from it, its type's game mode asked for and the competition
// launched. (The original hands back whatever the unpack left in r3; no caller reads it.)
void CompetitionLobby__HandleReceivedCompetitorData(uiCompetitionLobby_s* self, uint32_t a, const uint8_t* msg) {
  uint32_t data[6];
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, data, nullptr, nullptr, a);
  const uint32_t slot = FindMySlot(self);
  if (slot == kCompetitionSlots || self->slots[slot]->ready != 1) {
    return;
  }
  uint32_t* numbers = support::supportPinataCompetitionGetWorkspace()->shared;
  for (uint32_t i = 0; i < support::kCompetitionSharedNumbers; ++i) {
    numbers[i] = data[i];
  }
  support::supportPinataCompetitionGetGameModeFromType(data[5]);
  CompetitionLobby___MeLaunchCompetition(self);
}
DETIP_NATIVE(sub_825F67D8, CompetitionLobby__HandleReceivedCompetitorData);

// CompetitionLobby::HandleRecievedSlotAvatarData(this): unless this box's slot is launched already, every quit
// question is put away, the competition launched and the wheel stopped at its start.
uint32_t CompetitionLobby__HandleRecievedSlotAvatarData(uiCompetitionLobby_s* self) {
  const uint32_t slot = FindMySlot(self);
  if (slot == kCompetitionSlots || self->slots[slot]->ready == 2) {
    return 0;
  }
  for (uint32_t i = 0; i < kCompetitionSlots; ++i) {
    uiCompetitionLobbySlot_s* gamer = self->slots[i];
    if (gamer->quitAsked != 0) {
      CompetitionLobby___MeSetConfirmQuit(self, gamer, self->padCursors[i], 0);
    }
  }
  CompetitionLobby___MeLaunchCompetition(self);
  self->allReady = 0;
  CompetitionLobby_meSpinWheel(self->wheel, 0.0f);
  return 0;
}
DETIP_NATIVE(sub_825F6C50, CompetitionLobby__HandleRecievedSlotAvatarData);

// CompetitionLobby::_MeSlotChanged(this, slot, changed): a change of the selected slot tells the ui system (message
// 242) and, when the focus of this box's user is inside the lobby, selects the slot and object under it. Then the ui
// system hears of the slot (message 710), and a change made while live is queued for the other boxes unless the lobby
// is launching.
void CompetitionLobby___MeSlotChanged(uiCompetitionLobby_s* self, uint32_t slot, uint32_t changed) {
  if (static_cast<int32_t>(slot) == self->selectedSlot) {
    obj::objMsg_s selected;
    obj::objMsgInit(&selected, kMsgSelectedSlotChanged);
    uiSystemMessageHandler(&selected);
    const uint8_t mine = self->user;
    uiXuiHandle focus = 0;
    if (mine < 4) {
      focus = uiXuiGetUserFocus(mine);
    } else if (mine == kNoKey) {
      focus = uiXuiGetNoUserFocus();
    }
    if (uiXuiElementIsDescendant(focus, self->scene.scene.handle) != 0) {
      CompetitionLobby___MeSelectSlotAndObject(self, focus);
    }
  }
  const bool queue = changed != 0 && self->live != 0;
  MsgSlot message;
  obj::objMsgInit(&message.head, kMsgSlotChanged);
  message.slot = slot;
  uiSystemMessageHandler(&message);
  if (queue && self->mode != kCompetitionLobbyModeLaunching) {
    *static_cast<uint32_t*>(ds::dsList2Insert(&self->changedSlots)) = slot;
  }
}
DETIP_NATIVE(sub_825F5DB0, CompetitionLobby___MeSlotChanged);

// CompetitionLobby::InitialiseSlots(this): every slot cleaned up, emptied and reported changed, then this box's
// session key sent to the competition session's host as message 411 while the session runs.
void CompetitionLobby__InitialiseSlots(uiCompetitionLobby_s* self) {
  const uint8_t data = static_cast<uint8_t>(MySessionKey());
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    CompetitionLobby___MeCleanUpSlot(self, gamer);
    XuiCompetitionLobbySlot__SetSlotToEmpty(gamer);
    CompetitionLobby___MeSlotChanged(self, slot, 1);
  }
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  if (session == nullptr || !SessionIsRunning(session)) {
    return;
  }
  live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, kMsgSlotsInitialised, kLiveChannel, &data, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825F6558, CompetitionLobby__InitialiseSlots);

// A member's join confirmed (name proposed: CompetitionLobby_meConfirmMemberJoined)(address, announce): each connected
// member of the competition session not yet confirmed whose join address is set and is `address` is marked confirmed,
// and with `announce` message 418 goes to the competition session.
void CompetitionLobby_meConfirmMemberJoined(const live::liveNetworkAddress_s* address, uint32_t announce) {
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  if (session == nullptr) {
    return;
  }
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
  for (int32_t i = 0; i < 4; ++i) {
    live::liveSessionUser_s* member = live::liveSessionGroupGetUser(members, i);
    if (member == nullptr || (*live::liveSessionUserGetFlags(member) & 1u) == 0) {
      continue;
    }
    if (*live::liveSessionUserGetConfirmed(member) != 0 || live::liveMsgAddressIsSet(live::liveSessionUserGetJoinAddress(member)) == 0) {
      continue;
    }
    // The join address is game/live's network address, which live_access.cpp hands out under this module's name.
    if (live::liveNetworkAddressAreEqual(address, reinterpret_cast<const live::liveNetworkAddress_s*>(live::liveSessionUserGetJoinAddress(member))) == 0) {
      continue;
    }
    *live::liveSessionUserGetConfirmed(member) = 1;
    if (announce != 0) {
      live::liveSessionSendMessage(kSessionCompetition, kSendToAll, kAllMembers, 1, kMsgMemberJoined, kLiveChannel, nullptr, 0, 0);
    }
  }
}
DETIP_NATIVE(sub_825FBF88, CompetitionLobby_meConfirmMemberJoined);

// CompetitionLobby::SetSlotToSendingInvite(this, slot, xuid, name): the slot cleaned up and set to sending an invite to
// `xuid`, then reported changed. Unless the competition session runs with this box hosting, the invite is queued: its
// "invite_message" text copied into a new entry of the pending invites with the xuid, and a public place swapped for a
// private one while any is left. Retail quirk: the public places are read through a missing session too; natively
// that reads as none.
void CompetitionLobby__SetSlotToSendingInvite(uiCompetitionLobby_s* self, uint32_t slot, uint64_t xuid, const char* name) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  CompetitionLobby___MeCleanUpSlot(self, gamer);
  XuiCompetitionLobbySlot__SetSlotToSendingInvite(gamer, xuid, name);
  CompetitionLobby___MeSlotChanged(self, slot, 1);
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  if (session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
    return;
  }
  const char16_t* text = uiLocTextGetText(uiCompetitionLobbyDataGetLocText(self->data), "competition", "invite_message");
  auto* entry = static_cast<live::liveInviteUnitHead_s*>(ds::dsList2Insert(live::liveInviteGetList()));
  entry->xuid = xuid;
  const uint32_t length = static_cast<uint32_t>(libcmt::lstrlenW(text));
  auto* copy = static_cast<char16_t*>(gl::glMemAlloc((length + 1) * sizeof(char16_t)));
  entry->message = copy;
  libcmt::wcsncpy_s(copy, length + 1, text, length);
  entry->mode = 0;
  live::liveSessionInst_s* competition = live::liveSessionsGetByKey(kSessionCompetition);
  if (competition != nullptr && live::liveSessionInstGetPublicPlaces(competition) != 0) {
    live::liveSessionInstSwapPublicForPrivate(kSessionCompetition);
  }
}
DETIP_NATIVE(sub_825F7008, CompetitionLobby__SetSlotToSendingInvite);

// CompetitionLobby::_MeSyncSlot(this, slot, member): the slot's state sent as message 410 to `member` (every member for
// -1) of the competition session (or the other session when the competition one is not active): the slot, its state,
// xuid, ready state, user, session value, invite slot, its player's name (19 characters at most) and the 288 bytes of
// its record.
uint32_t CompetitionLobby___MeSyncSlot(uiCompetitionLobby_s* self, uint32_t slot, uint32_t member) {
  uiCompetitionMsgSlot_s data;
  const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  data.slot = slot;
  data.state = gamer->state;
  data.xuid = gamer->xuid;
  data.user = gamer->user;
  data.ready = gamer->ready;
  StoreMsgWord(data.sessionValue, gamer->sessionValue);
  const char16_t* name = gamer->html[0]->source.get();
  StoreMsgWord(data.word488, gamer->inviteSlot);
  if (name != nullptr) {
    char16_t copy[20] = {};
    libcmt::wcsncpy_s(copy, 20, name, 19);
    std::memcpy(data.name, copy, sizeof(data.name));
  } else {
    data.name[0] = 0;
    data.name[1] = 0;
  }
  std::memcpy(&data.record, &gamer->record, sizeof(data.record));
  const uint32_t group = live::liveSessionInstIsActive(kSessionCompetition) != 0 ? kSessionCompetition : kSessionOther;
  return live::liveSessionGroupSendMessage(SessionOfKey(group), SendMode(member), member, 1, kMsgSlot, kLiveChannel, &data, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825F5EA8, CompetitionLobby___MeSyncSlot);

// CompetitionLobby::_MeTickSearchMode(this, seconds): the search's step by its mode. Mode 1 searches on; mode 3 waits
// for the default user's session key and every user added, then takes mode 4 with the accept and back abilities off;
// mode 4 waits for every user added, then frees the lobby, sets it up offline again, drops a waiting invite and goes
// to lobby mode 4; mode 6 waits for the session to end, then searches again.
void CompetitionLobby___MeTickSearchMode(uiCompetitionLobby_s* self, float seconds) {
  switch (self->searchMode) {
    case 1:
      CompetitionLobby___MeSearchTick(self, seconds);
      return;
    case 3:
      if (live::liveUserGroupIsDefaultUserInSession(kSessionCompetition) == 0 || live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0) {
        return;
      }
      self->searchMode = 4;
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 0);
      return;
    case 4:
      if (live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0) {
        return;
      }
      CompetitionLobby___MeFreeLobby(self);
      self->live = 0;
      self->selectedSlot = -1;
      self->holdMode = 0;
      CompetitionLobby___MeInitialiseLobby(self, 0);
      DropPendingInvite(self);
      CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeOffline));
      return;
    case 6:
      if (game::gameLiveSessionIsInactive(kSessionCompetition) != 0) {
        CompetitionLobby___MeSetSearchMode(self);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825F48D0, CompetitionLobby___MeTickSearchMode);

// CompetitionLobby::_MeJoinGame(this, session): when the competition lets this box join `session`, the lobby shows
// "joinstatus_joining" and the join is set up for group 1 (from the search, channel 4, 46 places), the player stat
// 9294 is cleared, the session mode set to joining, the group's session marked as joined, the join flagged for the
// competition and the search ended.
void CompetitionLobby___MeJoinGame(uiCompetitionLobby_s* self, uint32_t session) {
  if (support::supportPinataCompetitionJoin(session) == 0) {
    return;
  }
  XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusBar, "joinstatus_joining");
  XuiElementSetShow(self->statusBar, 1);
  game::gameLiveSession_s* join = game::gameLiveSessionGetCompetition();
  join->key = 1;
  join->kind = 2;
  join->value = session;
  join->checkPending = 0;
  join->booted = 0;
  join->timerA = 0.0f;
  join->timerB = 0.0f;
  join->user = static_cast<uint32_t>(live::liveUserGroupGetDefault());
  join->network = support::supportPinataCompetitionGetWorkspace()->kind;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatJoined);
  join->invite = 0;
  live::liveSessionInstJoinFromSearch(join->network, join->key, session, 46, 0, kLiveChannel, 0, nullptr);
  game::gameLiveSessionSetMode(join, 2);
  const uint32_t group = join->key;
  join->session = SessionOfKey(group);
  live::liveSessionInstSetWord492(SessionOfKey(group), 1);
  if (join->key == 1) {
    *live::liveMsgsInboxGetSessionFlags() |= 2u;
  }
  live::liveSearchInstEnd();
}
DETIP_NATIVE(sub_825F99C8, CompetitionLobby___MeJoinGame);

// CompetitionLobby::_MeSetSearchMode(this): once the competition session has ended, every slot is cleaned up, emptied,
// reported changed and given its holder's texture, the two search arrows hidden and the old search ended; the next
// search asks for as many places as the running session has members playing (1 without one), by the competition's
// type (1, 2 or 3 for type 0, 1 and above), and the lobby shows "searchstatus_searching" in search mode 1 with the
// accept and back abilities off.
void CompetitionLobby___MeSetSearchMode(uiCompetitionLobby_s* self) {
  if (game::gameLiveSessionIsInactive(kSessionCompetition) == 0) {
    return;
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    CompetitionLobby___MeCleanUpSlot(self, gamer);
    XuiCompetitionLobbySlot__SetSlotToEmpty(gamer);
    CompetitionLobby___MeSlotChanged(self, slot, 1);
    XuiCompetitionLobbySlot__SetTexture(self->slots[slot], uiCompetitionLobbyDataGetHolder(self->data, slot));
  }
  XuiElementSetShow(self->searchResultsDownArrow, 0);
  XuiElementSetShow(self->searchResultsUpArrow, 0);
  live::liveSearchInstEnd();
  live::liveSessionInst_s* holder = live::liveSessionsGetByKey(kSessionGroup);
  uint32_t places = 1;
  if (holder != nullptr) {
    const int32_t state = live::liveSessionInstGetState(holder);
    if (state == 4 || state == 3) {
      places = static_cast<uint32_t>(live::liveSessionGroupGetPlaying(live::liveSessionInstGetMembers(holder)));
    }
  }
  live::liveSearchInstSetNumUsers(places);
  const uint32_t type = self->type;
  const uint32_t searchType = type < 1 ? 1u : (type == 1 ? 2u : 3u);
  game::gameLiveMainBeginSearch(support::supportPinataCompetitionGetWorkspace()->kind, searchType, 2, nullptr);
  self->searchMode = 1;
  XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusBar, "searchstatus_searching");
  XuiElementSetShow(self->statusBar, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 0);
}
DETIP_NATIVE(sub_825F4CD8, CompetitionLobby___MeSetSearchMode);

// CompetitionLobby::SetSlotToAi(this, slot): a slot that is not this box's, has a user who is set in the competition
// session and whose member has not left sends that user away first: a member of this box leaves both sessions; any
// other is removed from both with 0x8014060B (from the session holder only when its user is set up). Then the slot is
// cleaned up, made an ai slot and reported changed.
void CompetitionLobby__SetSlotToAi(uiCompetitionLobby_s* self, uint32_t slot) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  const uint32_t user = gamer->user;
  if (gamer->pad != self->user && user != kNoKey && gamer->memberLeft == 0 && live::liveSessionGroupUserIsSet(kSessionCompetition, user) != 0) {
    const auto memberSetUp = [user] {
      const live::liveSessionUser_s* member = live::liveSessionGroupGetUser(kSessionCompetition, user);
      return member != nullptr && live::liveSessionUserGetBoxKey(member) > -1;
    };
    if (static_cast<int8_t>(user) != -1 && CompetitionLobby___MeIsMySlot(gamer) != 0) {
      if (memberSetUp()) {
        live::liveSessionInstRemoveBox(live::liveSessionsGetByKey(kSessionGroup), user);
      }
      live::liveSessionInstRemoveBox(live::liveSessionsGetByKey(kSessionCompetition), user);
    } else {
      if (memberSetUp()) {
        live::liveSessionGroupRemoveByKeyOrAddress(MembersOf(live::liveSessionsGetByKey(kSessionGroup)), user, nullptr, kRemovedByHost);
      }
      live::liveSessionGroupRemoveByKeyOrAddress(MembersOf(live::liveSessionsGetByKey(kSessionCompetition)), user, nullptr, kRemovedByHost);
    }
  }
  CompetitionLobby___MeCleanUpSlot(self, gamer);
  XuiCompetitionLobbySlot__SetSlotToAi(gamer);
  CompetitionLobby___MeSlotChanged(self, slot, 1);
}
DETIP_NATIVE(sub_825F6D48, CompetitionLobby__SetSlotToAi);

// CompetitionLobby::_MeSyncAvatarData(this, gamer, member): the slot's record sent as message 413 to `member` (every
// member for -1) of the competition session, with its player's label (or zeros, the last of them 1 for a slot with a
// user) and this box's session key.
uint32_t CompetitionLobby___MeSyncAvatarData(uiCompetitionLobby_s*, uiCompetitionLobbySlot_s* gamer, uint32_t member) {
  uiCompetitionMsgAvatarData_s data;
  data.key = static_cast<uint8_t>(MySessionKey());
  std::memcpy(&data.record, &gamer->record, sizeof(data.record));
  const support::supportPinataLabel_s* label = gamer->label;
  if (label != nullptr) {
    std::memcpy(&data.label, &label->rawData, sizeof(data.label));
  } else {
    const bool hasUser = static_cast<int8_t>(gamer->user) > -1;
    gl::glMemClear1(&data.label, 0, sizeof(data.label));
    if (hasUser) {
      data.label.flags = 1;
    }
  }
  return live::liveSessionGroupSendMessage(live::liveSessionsGetByKey(kSessionCompetition), SendMode(member), member, 1, kMsgAvatarData, kLiveChannel, &data, nullptr, 0, 0);
}
DETIP_NATIVE(sub_825F5FE8, CompetitionLobby___MeSyncAvatarData);

// CompetitionLobby::SetSlotToFriend(this, slot, xuid, inviteSlot): the slot cleaned up, given to the friend `xuid` and
// put in state 9 (an invited friend), then reported changed; online that is all, offline this box's session key is
// sent as message 407 to every connected member of the competition session.
void CompetitionLobby__SetSlotToFriend(uiCompetitionLobby_s* self, uint32_t slot, uint64_t xuid, uint32_t inviteSlot) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  CompetitionLobby___MeCleanUpSlot(self, gamer);
  XuiCompetitionLobbySlot__SetSlotToFriend(gamer, xuid, inviteSlot);
  gamer->state = kCompetitionSlotInvitedFriend;
  CompetitionLobby___MeSlotChanged(self, slot, 1);
  if (self->live != 0) {
    return;
  }
  const uint8_t data = static_cast<uint8_t>(MySessionKey());
  SendToMembers(live::liveSessionsGetByKey(kSessionCompetition), kMsgSessionKey, &data);
}
DETIP_NATIVE(sub_825F7118, CompetitionLobby__SetSlotToFriend);

// The local players whose pads went away dropped (name proposed: CompetitionLobby_meDropDisconnectedPlayers)(this):
// unless holding, with a competition session, each slot with a cursor and a pad that is not connected (pad 255 counts
// as gone) has its cursor stopped and hidden, the garden partner's cursor of that pad let go, the user's leave of the
// competition session sent, the slot marked left and, online, made an ai slot; then the cursor is forgotten. Retail
// quirk: the lobby's cursor word is cleared by the slot's user, not its pad (natively only a user of 0 to 3 clears
// one).
void CompetitionLobby_meDropDisconnectedPlayers(uiCompetitionLobby_s* self) {
  if (self->holdMode != 0 || live::liveSessionsGetByKey(kSessionCompetition) == nullptr) {
    return;
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    uiCompetitionLobbyCursor_s* cursor = gamer->cursor;
    if (cursor == nullptr) {
      continue;
    }
    const uint32_t pad = gamer->pad;
    if (pad == 0) {
      continue;
    }
    if (pad != kNoKey && (pad::padGetBit(pad) & pad::padGetConnected()) != 0) {
      continue;
    }
    JournalCursor_s* mover = cursor->mover;
    JournalCursorSetWantedOpacity(mover, kWheelStopped);
    JournalCursorSetLit(mover, 0);
    XuiElementSetShow(cursor->element, 0);
    app::appScene_s* workspace = app::appSceneGetThreadWorkspace(1);
    if (workspace == nullptr) {
      continue;
    }
    cursor::cursorInst_s* partner = cursor::cursorMainGetPartnerCursor(cursor::appSceneGetCursorMain(workspace));
    if (partner != nullptr && static_cast<uint32_t>(static_cast<int32_t>(cursor::cursorInstGetPadByte(partner))) == gamer->pad) {
      // Stage 1 passes a second argument (1) the function does not read.
      cursor::cursorCookieCutterRemoveSceneCursor(workspace);
    }
    const uint32_t user = gamer->user;
    if (static_cast<int8_t>(user) > -1) {
      live::liveSessionInstRemoveBox(live::liveSessionsGetByKey(kSessionCompetition), user);
    }
    gamer->memberLeft = 1;
    if (self->live != 0) {
      CompetitionLobby__SetSlotToAi(self, slot);
    }
    const int32_t byUser = static_cast<int8_t>(gamer->user);
    if (byUser >= 0 && byUser < static_cast<int32_t>(kCompetitionSlots)) {
      self->padCursors[byUser] = nullptr;
    }
    self->slots[slot]->cursor = nullptr;
  }
}
DETIP_NATIVE(sub_825F3A38, CompetitionLobby_meDropDisconnectedPlayers);

// CompetitionLobby::SetSlotToOffline(this, user, slot): an offline player of `user` joins when the competition session
// has a free slot id (1 to 3). Online it is added to the session's group with this box's xuid, gamertag and title
// address (a private place when the session has no public ones). The slot's cursor is shown and moved to its pinata
// button; given no slot (-1), the slot to fill next is taken, cleaned up (unless an ai one), made the user's offline
// slot, given the pinata nearest its cursor and reported changed. The slot keeps the cursor.
void CompetitionLobby__SetSlotToOffline(uiCompetitionLobby_s* self, uint32_t user, uint32_t slot) {
  const uint32_t me = live::liveUiSystemGetUser();
  const char16_t* gamertag = live::liveUserGroupGetName(me);
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(live::liveSessionsGetByKey(kSessionCompetition));
  const uint64_t xuid = live::liveUserGroupGetXuid(me);
  const int32_t slotId = live::liveSessionGroupFindFreeSlotId(members);
  if (slotId < 1 || slotId > 3) {
    return;
  }
  platform::online::XnAddr_s xnaddr;
  WaitForTitleXnAddr(&xnaddr);
  const int32_t publicPlaces = live::liveSessionInstGetPublicPlaces(live::liveSessionsGetByKey(kSessionCompetition));
  uint32_t key = 0xFFFFFFFFu;
  if (self->live != 0) {
    key = live::liveSessionGroupAdd(reinterpret_cast<live::liveSessionGroup_s*>(members), 0xFFFFFFFFu, kGroupKindOffline, &xuid, gamertag, user, static_cast<uint32_t>(slotId), &xnaddr, 0, 0, publicPlaces == 0 ? 1u : 0u, nullptr, 0);
  }
  bool chosen = false;
  if (static_cast<int32_t>(slot) == -1) {
    slot = static_cast<uint32_t>(CompetitionLobby_meChooseSlot(self, 0));
    chosen = true;
  }
  // Retail quirk: with no slot to fill the original works on the cursor before the lobby's first; natively nothing
  // more is done.
  if (slot >= kCompetitionSlots) {
    return;
  }
  uiCompetitionLobbyCursor_s* cursor = &self->cursors[slot];
  JournalCursor_s* mover = cursor->mover;
  JournalCursorSetWantedOpacity(mover, 1.0f);
  JournalCursorSetLit(mover, 1);
  XuiElementSetShow(cursor->element, 1);
  self->padCursors[slot] = cursor;
  CompetitionLobby__OnNotifySelChanged(self, cursor, self->slots[slot]->playerPinata);
  if (chosen) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    if (gamer->state != kCompetitionSlotAi) {
      CompetitionLobby___MeCleanUpSlot(self, gamer);
    }
    XuiCompetitionLobbySlot__SetSlotToOffline(gamer, xuid, user & 0xFFu, static_cast<uint32_t>(slotId), key);
    avatar::avatarInst_s* pinata = CompetitionLobby___MeGetClosestPinataToCursor(self, gamer);
    if (pinata != nullptr) {
      CompetitionLobby___MeUpdateLocalPinata(self, gamer, pinata);
      CompetitionLobby__SetPinataForSlot_825F7530(self, slot, pinata);
    }
    CompetitionLobby___MeSlotChanged(self, slot, 1);
  }
  self->slots[slot]->cursor = cursor;
}
DETIP_NATIVE(sub_825F4460, CompetitionLobby__SetSlotToOffline);

// CompetitionLobby::_MeAskHostToAddPlayer(this, user): unless the competition session is ending (states 5 to 7), the
// host is asked to add an offline player of `user` (message 58 to the session's host): the session's kind and NAT
// type, with a free slot id this box's xuid and gamertag, and this box's title address.
void CompetitionLobby___MeAskHostToAddPlayer(uiCompetitionLobby_s*, uint32_t user) {
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  const int32_t state = live::liveSessionInstGetState(session);
  if (state == 5 || state == 7 || state == 6) {
    return;
  }
  uiCompetitionMsgAddPlayer_s data;
  data.bytes[0] = 1;
  const live::liveNetworkAddress_s* host = live::liveSessionInstGetHostAddress(session);
  const game::gameLiveSession_s* game = game::gameLiveSessionGet(kSessionCompetition);
  StoreMsgWord(data.bytes + 1, 1);
  StoreMsgWord(data.bytes + 5, game->invite);
  StoreMsgWord(data.bytes + 9, static_cast<uint32_t>(live::liveSessionGetNatType()));
  StoreMsgWord(data.bytes + 54, user);
  const uint32_t slotId = static_cast<uint32_t>(live::liveSessionGroupFindFreeSlotId(live::liveSessionInstGetMembers(session)));
  StoreMsgWord(data.bytes + 66, 1);
  StoreMsgWord(data.bytes + 58, slotId);
  StoreMsgWord(data.bytes + 62, 0);
  if (slotId != 0) {
    const uint32_t me = live::liveUiSystemGetUser();
    const uint64_t xuid = live::liveUserGroupGetXuid(me);
    StoreMsgWord(data.bytes + 13, static_cast<uint32_t>(xuid >> 32));
    StoreMsgWord(data.bytes + 17, static_cast<uint32_t>(xuid));
    char16_t gamertag[16] = {};
    libcmt::wcsncpy_s(gamertag, 16, live::liveUserGroupGetName(me), 15);
    std::memcpy(data.bytes + 22, gamertag, sizeof(gamertag));
  }
  platform::online::XnAddr_s xnaddr;
  WaitForTitleXnAddr(&xnaddr);
  std::memcpy(data.bytes + 74, &xnaddr, sizeof(xnaddr));
  live::liveMsgsOutboxSendEx(nullptr, kSessionCompetition, 1, kMsgAddPlayer, kLiveChannel, &data, nullptr, 0, host, 0, 1, 0, 0);
}
DETIP_NATIVE(sub_825F4670, CompetitionLobby___MeAskHostToAddPlayer);

// CompetitionLobby::_MeSearchTick(this, seconds): the search spinner turned on by half a turn a second about its axis.
// When the search has failed the status text shows "searchstatus_failure" unless results came in, the search mode
// ends, a waiting invite is dropped, the accept and back abilities come back and the top results are shown.
void CompetitionLobby___MeSearchTick(uiCompetitionLobby_s* self, float seconds) {
  constexpr double kInvTwoPi = std::bit_cast<double>(0x3FC45F306446F9B4ull);        // 0x82161D48
  constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);   // 0x821611A0
  constexpr double kTwoPi = std::bit_cast<double>(0x401921FB60000000ull);           // 0x821612B0
  const ml::mlVec axis{0.0f, 0.0f, 1.0f};
  ml::mlQuat rotation;
  ml::mlVec axisOut;
  float angle = 0.0f;
  uiXuiElementGetRotation(self->refreshIcon, &rotation);
  d3dx::D3DXQuaternionToAxisAngle(&rotation, &axisOut, &angle);
  // The angle wrapped into one turn: (seconds * pi + angle) / 2pi less its nearest whole, back in radians.
  const double turns = (seconds * ml::kPi + angle) * kInvTwoPi;
  const double whole = static_cast<double>(static_cast<float>(ml::fpu::ConvertToInt64(turns - kJustUnderHalf)));
  const float wrapped = static_cast<float>((turns - whole) * kTwoPi);
  d3dx::D3DXQuaternionRotationAxis(&rotation, &axis, wrapped);
  uiXuiElementSetRotation(self->refreshIcon, &rotation);
  if (live::liveSearchInstGetState() != kSearchFailed) {
    return;
  }
  uint32_t show = 0;
  if (*live::liveSearchResultsGetCount() == 0) {
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->statusBar, "searchstatus_failure");
    show = 1;
  }
  XuiElementSetShow(self->statusBar, show);
  DropPendingInvite(self);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 1);
  CompetitionLobby___MeSetTopSearchResult(self, 0);
}
DETIP_NATIVE(sub_825F4A18, CompetitionLobby___MeSearchTick);

// CompetitionLobby::_MeSetTopSearchResult(this, first): the search results without a session are released first (the
// walk skips the result after each one released, as in the original). Then each slot shows result `first` + slot (its
// session, xuid and holder texture) or is emptied past the last, and is reported changed; the two scroll arrows show
// while there are more results below the last slot or above the first. Retail quirk: the release walk reads through
// the null node past the list's end; natively it stops there.
void CompetitionLobby___MeSetTopSearchResult(uiCompetitionLobby_s* self, uint32_t first) {
  int32_t count = *live::liveSearchResultsGetCount();
  for (int32_t index = 0; index < count; ++index) {
    live::liveSearchResultsUnit_s* node = SearchResultNode(index);
    if (node == nullptr) {
      break;
    }
    if (live::liveSearchResultGetJoinKind(live::liveSearchResultsUnitGetResult(node)) == 0) {
      live::liveSearchResultsUnitRelease(node);
      --count;
      *live::liveSearchResultsGetCount() = *live::liveSearchResultsGetCount() - 1;
    }
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    const int32_t index = static_cast<int32_t>(slot + first);
    if (index < count) {
      CompetitionLobby___MeCleanUpSlot(self, gamer);
      gamer->searchIndex = index;
      const live::liveSearchResult_s* result = live::liveSearchResultsUnitGetResult(SearchResultNode(index));
      const uint32_t session = live::liveSearchResultGetJoinKind(result);
      gamer->sessionValue = session;
      gamer->xuid = live::liveSearchResultGetXuid(result);
      XuiCompetitionLobbySlot__SetSlotToSearchResult(gamer, live::liveSearchResultGetHostName(result), session);
    } else {
      CompetitionLobby___MeCleanUpSlot(self, gamer);
      XuiCompetitionLobbySlot__SetSlotToEmpty(gamer);
    }
    CompetitionLobby___MeSlotChanged(self, slot, 1);
    XuiCompetitionLobbySlot__SetTexture(self->slots[slot], uiCompetitionLobbyDataGetHolder(self->data, static_cast<uint32_t>(index % 4)));
  }
  const uiCompetitionLobbySlot_s* last = self->slots[3];
  const uiCompetitionLobbySlot_s* top = self->slots[0];
  const bool more = last->state == kCompetitionSlotSearchResult && count > last->searchIndex + 1;
  XuiElementSetShow(self->searchResultsDownArrow, more ? 1u : 0u);
  const bool earlier = top->state == kCompetitionSlotSearchResult && top->searchIndex > 0;
  XuiElementSetShow(self->searchResultsUpArrow, earlier ? 1u : 0u);
}
DETIP_NATIVE(sub_825F4E50, CompetitionLobby___MeSetTopSearchResult);

// CompetitionLobby::HandleReceivedSlotChanged(this, a, msg): another box's slot (message 410). Its record is copied in
// and the slot set to the state sent: empty, the host's (slot 0), ai, a friend (this box's own slot then takes the
// focus), open, invited, inviting or a search result. Its ready state follows; another box's slot shows the pinata
// sent, while this box's own slot takes the pinata nearest its cursor (a random one without). A local user of the
// competition session with an invite slot takes the slot as an offline player. The slot is reported changed.
void CompetitionLobby__HandleReceivedSlotChanged(uiCompetitionLobby_s* self, uint32_t a, const uint8_t* msg) {
  uiCompetitionMsgSlot_s data;
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, &data, nullptr, nullptr, a);
  uiCompetitionLobbySlot_s* gamer = self->slots[data.slot];
  std::memcpy(&gamer->record, &data.record, sizeof(gamer->record));
  const auto resetSlot = [self, &data](void (*set)(uiCompetitionLobbySlot_s*)) {
    const uint32_t slot = data.slot;
    uiCompetitionLobbySlot_s* record = self->slots[slot];
    CompetitionLobby___MeCleanUpSlot(self, record);
    set(record);
    CompetitionLobby___MeSlotChanged(self, slot, 1);
  };
  switch (data.state) {
    case kCompetitionSlotEmpty:
      resetSlot(XuiCompetitionLobbySlot__SetSlotToEmpty);
      break;
    case kCompetitionSlotHost: {
      uiCompetitionLobbySlot_s* host = self->slots[0];
      CompetitionLobby___MeCleanUpSlot(self, host);
      XuiCompetitionLobbySlot__SetSlotToHost(host);
      CompetitionLobby___MeSlotChanged(self, 0, 1);
      break;
    }
    case kCompetitionSlotAi:
      CompetitionLobby__SetSlotToAi(self, data.slot);
      break;
    case kCompetitionSlotFriend: {
      const uint32_t slot = data.slot;
      const uint32_t inviteSlot = LoadMsgWord(data.word488);
      uiCompetitionLobbySlot_s* record = self->slots[slot];
      CompetitionLobby___MeCleanUpSlot(self, record);
      XuiCompetitionLobbySlot__SetSlotToFriend(record, data.xuid, inviteSlot);
      CompetitionLobby___MeSlotChanged(self, slot, 1);
      uiCompetitionLobbySlot_s* friendSlot = self->slots[data.slot];
      if (friendSlot->pad != self->user) {
        break;
      }
      XuiElementSetShow(self->padCursors[self->selectedCursor]->element, 0);
      self->padCursors[self->selectedCursor] = &self->cursors[data.slot];
      uiXuiElementSetFocus(friendSlot->playerItem, self->user);
      CompetitionLobby___MeSelectSlotAndObject(self, friendSlot->playerItem);
      break;
    }
    case kCompetitionSlotOpen:
      resetSlot(XuiCompetitionLobbySlot__SetSlotToOpen);
      break;
    case kCompetitionSlotOffline:
    case kCompetitionSlotInvitedFriend:
      CompetitionLobby__SetSlotToFriend(self, data.slot, data.xuid, LoadMsgWord(data.word488));
      break;
    case kCompetitionSlotSendingInvite:
      CompetitionLobby__SetSlotToSendingInvite(self, data.slot, data.xuid, nullptr);
      break;
    case kCompetitionSlotSearchResult: {
      const uint32_t slot = data.slot;
      const uint32_t sessionValue = LoadMsgWord(data.sessionValue);
      uiCompetitionLobbySlot_s* record = self->slots[slot];
      CompetitionLobby___MeCleanUpSlot(self, record);
      char16_t name[sizeof(data.name) / sizeof(char16_t)];
      std::memcpy(name, data.name, sizeof(name));
      XuiCompetitionLobbySlot__SetSlotToSearchResult(record, name, sessionValue);
      CompetitionLobby___MeSlotChanged(self, slot, 1);
      break;
    }
    default:
      break;
  }
  CompetitionLobby__SetSlotReady(self, data.slot, static_cast<uint32_t>(data.ready), 0);
  const bool mine = gamer->pad == self->user || (gamer->user != kNoKey && CompetitionLobby___MeIsMySlot(gamer) != 0);
  if (!mine) {
    CompetitionLobby__SetPinataForSlotWithoutIndex(self, self->slots[data.slot], data.record.tag, data.record.name, &data.record.avatarData);
  } else {
    avatar::avatarInst_s* pinata = CompetitionLobby___MeGetClosestPinataToCursor(self, gamer);
    if (pinata != nullptr) {
      CompetitionLobby___MeUpdateLocalPinata(self, gamer, pinata);
      CompetitionLobby__SetPinataForSlot_825F7530(self, gamer->index, pinata);
    } else {
      CompetitionLobby__SetPinataForSlot(gamer, 1);
    }
  }
  const uint32_t user = data.user;
  if (user != kNoKey && live::liveSessionGroupUserIsSet(kSessionCompetition, user) != 0 && live::liveSessionGroupUserIsLocal(kSessionCompetition, user) != 0 && LoadMsgWord(data.word488) != 0) {
    CompetitionLobby__SetSlotToOffline(self, gamer->pad, data.slot);
  }
  CompetitionLobby___MeSlotChanged(self, data.slot, 0);
}
DETIP_NATIVE(sub_825F68C0, CompetitionLobby__HandleReceivedSlotChanged);

// CompetitionLobby::SetSlotReady(this, slot, state, send): the slot's ready state (0 not ready, 1 ready, 2 launched)
// and its ready image; the wheel follows every slot's (ApplySlotReady). With `send` the slot and state go to every
// connected member as message 409.
void CompetitionLobby__SetSlotReady(uiCompetitionLobby_s* self, uint32_t slot, uint32_t state, uint32_t send) {
  ApplySlotReady(self, slot, static_cast<int32_t>(state), send);
}
DETIP_NATIVE(sub_825F7FE0, CompetitionLobby__SetSlotReady);

// CompetitionLobby::OnTick(this, seconds): each slot's cursor follows its element when that moved (only while the
// display is not wide, where the scenes are scaled) and its mover ticks, and a finished name verify shows its result. Then disconnected players are dropped
// and the search or lobby mode ticks. A show again request takes the session's own live state (and the competition
// type again, with every slot whose member left made an ai slot), and the first changed slot is sent to every member
// once all users are added.
void CompetitionLobby__OnTick(uiCompetitionLobby_s* self, float seconds) {
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbyCursor_s* cursor = &self->cursors[slot];
    const bool follows = video::videoMainGetWideScreen() == 0 && cursor->mover != nullptr && cursor->on != 0;
    if (follows && uiXuiHandleIsValid(cursor->on) != 0) {
      // Retail quirk: without an element object the frame's old words are compared; natively the transform kept.
      ml::mlMtx44 transform = cursor->transform;
      if (ElementObjectOfClass(cursor->on, uiXuiElementClass()) != nullptr) {
        uiXuiElementGetFullXForm(cursor->on, &transform);
      }
      if (std::memcmp(&transform, &cursor->transform, sizeof(transform)) != 0) {
        cursor->hidden = 1;
        CompetitionLobby__OnNotifySelChanged(self, cursor, cursor->on);
      }
    }
    if (cursor->mover != nullptr) {
      JournalCursor__Tick(cursor->mover, seconds);
    }
    ShowVerifiedName(self->slots[slot]);
  }
  CompetitionLobby_meDropDisconnectedPlayers(self);
  if (self->holdMode != 0) {
    CompetitionLobby___MeTickSearchMode(self, seconds);
  } else {
    CompetitionLobby___MeTickLobbyMode(self, seconds);
  }
  if (self->showAgain != 0) {
    live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
    const int32_t live = session == nullptr || live::liveSessionInstGetState(session) == 0 ? 1 : live::liveSessionInstGetIsHost(session);
    self->live = live;
    if (live != 0) {
      CompetitionLobby___MeSetCompetitionType(self, self->type);
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        const int32_t user = static_cast<int8_t>(self->slots[slot]->user);
        if (user == -1) {
          continue;
        }
        if (!MemberConnected(MembersOf(live::liveSessionsGetByKey(kSessionCompetition)), user)) {
          CompetitionLobby__SetSlotToAi(self, slot);
        }
      }
    }
  }
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
  if (self->changedSlots.listSize == 0) {
    return;
  }
  auto* first = reinterpret_cast<uint32_t*>(self->changedSlots.base.get());
  const uint32_t slot = *first;
  if (session != nullptr) {
    const int32_t state = live::liveSessionInstGetState(session);
    if ((state == 4 || state == 3) && live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0) {
      return;
    }
  }
  if (support::supportPinataCompetitionGetWorkspace()->padLocked == 0) {
    CompetitionLobby___MeSyncSlot(self, slot, kAllMembers);
  }
  ds::dsList2RemoveBlockQuick(&self->changedSlots, first);
}
DETIP_NATIVE(sub_825F3690, CompetitionLobby__OnTick);

// CompetitionLobby::_MeTickLobbyMode(this, seconds): the lobby's step by its mode. Mode 1 waits for the default user's
// session, then sets the lobby up again (mode 2); mode 2 waits until no slot is empty (mode 5); mode 3, once every
// user is added, sends this box's session key (message 407) and online the shared numbers (mode 5); mode 4 waits for
// every user and every slot, then gives the accept and back abilities and the focus to this box's slot (mode 5). Mode
// 5 runs the lobby: the wheel counts down while every slot is ready (message 416 and the launch when it runs out with
// a session of members), new friends reach the open player lists, and a keep alive (message 417) goes out every
// second. Mode 6 goes to mode 7, mode 7 closes the lobby and mode 12 leaves the competition scene once the session is
// gone.
void CompetitionLobby___MeTickLobbyMode(uiCompetitionLobby_s* self, float seconds) {
  constexpr int32_t kSceneLeaving = 5;
  const auto send = [](uint32_t messageId, const void* data) { live::liveSessionSendMessage(kSessionCompetition, kSendToAll, kAllMembers, 1, messageId, kLiveChannel, data, 0, 0); };
  switch (self->mode) {
    case 1:
      if (live::liveUserGroupIsDefaultUserInSession(kSessionCompetition) != 0) {
        CompetitionLobby___MeInitialiseLobby(self, 1);
        CompetitionLobby___MeSetLobbyMode(self, 2);
      }
      return;
    case 2:
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        if (self->slots[slot]->state == kCompetitionSlotEmpty) {
          return;
        }
      }
      CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeRunning));
      return;
    case 3: {
      if (live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0) {
        return;
      }
      const uint8_t data = static_cast<uint8_t>(MySessionKey());
      send(kMsgSessionKey, &data);
      if (self->live != 0) {
        CompetitionLobby_meSendSharedNumbers();
      }
      CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeRunning));
      return;
    }
    case 4: {
      if (live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0 || CompetitionLobby__AllSlotsUpToDate(self) == 0) {
        return;
      }
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 1);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 1);
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
        const uint8_t mine = self->user;
        if (gamer->pad == mine) {
          uiXuiElementSetFocus(gamer->playerItem, mine);
          CompetitionLobby___MeSelectSlotAndObject(self, self->slots[slot]->playerItem);
          break;
        }
      }
      CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeRunning));
      return;
    }
    case 5: {
      if (self->allReady != 0) {
        const float left = self->countdown;
        if (!(left < 0.0f)) {
          self->countdown = left - seconds;
          const float total = uiCompetitionLobbyDataGetWheelSeconds(self->data);
          const float turn = std::max(0.0f, self->countdown) / total;
          CompetitionLobby_meSpinWheel(self->wheel, turn);
          live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
          if (self->live != 0 && session != nullptr && live::liveSessionGroupGetPlaying(live::liveSessionInstGetMembers(session)) != 0 && !(self->countdown > 0.0f)) {
            send(kMsgLaunching, nullptr);
            CompetitionLobby___MeLaunchCompetition(self);
            self->allReady = 0;
          }
        }
      }
      live::liveFriendsList_s* friends = self->friends;
      if (friends != nullptr && live::liveFriendsListGetState(friends) != 2 && live::liveFriendsListTick(friends) != 0) {
        CompetitionLobby___MeAddNewFriendsToAnyScrollyLists(self);
      }
      self->keepAlive -= seconds;
      if (self->keepAlive >= kKeepAliveDue) {
        return;
      }
      self->keepAlive = 1.0f;
      send(kMsgKeepAlive, nullptr);
      return;
    }
    case 6:
      CompetitionLobby___MeSetLobbyMode(self, 7);
      return;
    case 7:
      CompetitionLobby__Close(self, 1);
      return;
    case 12:
      if (live::liveSessionInstIsActiveOrInLobbyByKey(kSessionCompetition) == 0) {
        support::supportPinataCompetitionExitLobby(app::appSceneGetSceneInState(kSceneLeaving), 1);
      }
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825F3B98, CompetitionLobby___MeTickLobbyMode);

// CompetitionLobby::_MeLaunchCompetition(this): this box's slot is marked launched (SetSlotReady inlined with state 2,
// sent to every member), the competition keeps the tweak number and the competition border of the top scene goes to
// sub state 2 while the competition's state is 0 or 1.
void CompetitionLobby___MeLaunchCompetition(uiCompetitionLobby_s* self) {
  constexpr int32_t kLaunched = 2;
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  const uint32_t mine = FindMySlot(self);
  if (mine < kCompetitionSlots) {
    ApplySlotReady(self, mine, kLaunched, 1);
  }
  support::supportPinataCompetitionGetWorkspace()->laps = self->tweak;
  uiXuiHandleManager_s* manager = system->handleManager;
  const uint32_t handle = uiXuiHandleManagerGetListHead(manager, 432);
  const uiXuiHandle object = handle != 0xFFFFFFFFu ? uiXuiHandleManagerGetObj(manager, handle) : 0;
  uiCompetitionBorder_s* border = CompetitionBorder__GetObjectFromHandle(object);
  if (support::supportPinataCompetitionGetWorkspace()->mode <= 1) {
    CompetitionBorder___MeSetSubState(border, static_cast<uint32_t>(kLaunched));
  }
}
DETIP_NATIVE(sub_825F4000, CompetitionLobby___MeLaunchCompetition);

// meLobbyLiveMessageHandler(member, msg, offset, address, self): the lobby's live inbox handler. The message id comes
// from the header pack; messages that need the session settled answer "not yet" (0x140A05) until every user is added
// and every slot is up to date. 16: a player left with 0x8014060B (this box's own user is told and the lobby leaves,
// mode 10); 407: a member's session key (online, the tweak number and every slot's avatar data go to it); 408: a
// slot's pinata tag; 409: a slot's ready state; 410: a slot changed; 411: a member asks the host for every slot;
// 412: the competitor data asked for; 413: a slot's avatar data and label; 414: the competition type; 415: the shared
// numbers; 416: the avatar data is complete; 417 and 418: a member joined (announced or not); 421: the tweak number;
// 425: the competitor data; 432: the random number seeds. Returns 0, or 0x140A05.
uint32_t meLobbyLiveMessageHandler(live::liveSessionUser_s* member, const uint8_t* msg, uint32_t offset, const live::liveNetworkAddress_s* address, void* context) {
  auto* self = static_cast<uiCompetitionLobby_s*>(context);
  uint32_t header[6] = {};
  net::netPackInstCompressFrom(net::liveMsgsInstGetLiveHeaderPack(), msg, header, 0, offset);
  const uint32_t messageId = header[0] & 0xFFFFu;
  uint32_t key = 0xFFFFFFFFu;
  if (member != nullptr && messageId != 16 && (*live::liveSessionUserGetFlags(member) & 1u) != 0) {
    key = live::liveSessionUserGetMemberKey(member);
  }
  const auto unpack = [msg, offset](void* data) { live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, data, nullptr, nullptr, offset); };
  const auto settled = [self] { return live::liveSessionInstIsActive(kSessionCompetition) != 0 && live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) != 0 && CompetitionLobby__AllSlotsUpToDate(self) != 0; };
  switch (messageId) {
    case 16: {
      uint8_t removed[24] = {};
      unpack(removed);
      if (LoadMsgWord(removed + 5) != kPlayerRemoved) {
        return 0;
      }
      const int32_t user = static_cast<int8_t>(removed[1]);
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
        if (static_cast<int8_t>(gamer->user) != user || gamer->pad != self->user || self->mode == kCompetitionLobbyModeLeaving) {
          continue;
        }
        game::gameEventSendCharacterFromTableEx(kEventTableLobby, kEventLineLeft, 0xFFFFFFFFu, 0u, static_cast<void*>(self->scene.scene.owner.get()), 0u, CloseByHandleCallback, ContextOfHandle(self->scene.scene.id), nullptr, 0, 0, 1, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
        CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeLeaving));
      }
      return 0;
    }
    case kMsgSessionKey: {
      if (!settled()) {
        return kNotYet;
      }
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        if (self->slots[slot]->state == kCompetitionSlotEmpty) {
          return kNotYet;
        }
      }
      uint8_t small[8] = {};
      unpack(small);
      // The original looks for this box's slot here and drops what it finds.
      if (self->live == 0) {
        return 0;
      }
      const uint32_t from = small[0];
      CompetitionLobby___MeSyncTweakNumber(self, from);
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        CompetitionLobby___MeSyncAvatarData(self, self->slots[slot], from);
      }
      return 0;
    }
    case 408: {
      if (!settled()) {
        return kNotYet;
      }
      struct {
        int32_t tag;
        uint8_t user;
      } data{};
      unpack(&data);
      const int32_t user = static_cast<int8_t>(data.user);
      uiCompetitionLobbySlot_s* gamer = nullptr;
      for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
        if (user == static_cast<int8_t>(self->slots[slot]->user)) {
          gamer = self->slots[slot];
          break;
        }
      }
      // Retail quirk: without the user's slot the tag is written to address 268; natively nothing is done.
      if (gamer == nullptr) {
        return 0;
      }
      gamer->record.tag = data.tag;
      CompetitionLobby__SetPinataForSlotWithoutIndex(self, gamer, data.tag, u"Temp", nullptr);
      return 0;
    }
    case kMsgSlotReady: {
      uiCompetitionMsgSlotReady_s data{};
      unpack(&data);
      CompetitionLobby__SetSlotReady(self, data.slot, data.state, 0);
      return 0;
    }
    case kMsgSlot:
      if (live::liveSessionGroupAreAllUsersAddedByAll(kSessionCompetition) == 0) {
        return kNotYet;
      }
      CompetitionLobby__HandleReceivedSlotChanged(self, offset, msg);
      return 0;
    case kMsgSlotsInitialised: {
      uint8_t small[8] = {};
      unpack(small);
      if (live::liveSessionInstIsHosting(kSessionCompetition) != 0) {
        const uint32_t from = small[0];
        for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
          CompetitionLobby___MeSyncSlot(self, slot, from);
        }
      }
      return 0;
    }
    case kMsgAskHostForSlots:
      CompetitionLobby__SendCompetitorData(self);
      return 0;
    case kMsgAvatarData: {
      uiCompetitionMsgAvatarData_s data;
      unpack(&data);
      uiCompetitionLobbySlot_s* gamer = self->slots[data.record.avatarIndex];
      if (gamer->pad == self->user) {
        return 0;
      }
      if (gamer->user != kNoKey && CompetitionLobby___MeIsMySlot(gamer) != 0) {
        return 0;
      }
      const char16_t* name = data.record.hasName != 0 ? data.record.name : nullptr;
      CompetitionLobby__SetPinataForSlotWithoutIndex(self, gamer, data.record.tag, name, &data.record.avatarData);
      if (support::supportPinataLabelRawDataIsValid(&data.label) != 0) {
        XuiCompetitionLobbySlot__SetLabel(gamer, &data.label);
      }
      return 0;
    }
    case kMsgCompetitorData: {
      uint32_t type[6] = {};
      unpack(type);
      CompetitionLobby___MeSetCompetitionType(self, type[0]);
      return 0;
    }
    case kMsgSharedNumbers: {
      uint32_t numbers[8] = {};
      unpack(numbers);
      uint32_t* shared = support::supportPinataCompetitionGetWorkspace()->shared;
      for (uint32_t i = 0; i < support::kCompetitionSharedNumbers; ++i) {
        shared[i] = numbers[i];
      }
      return 0;
    }
    case kMsgLaunching:
      CompetitionLobby__HandleRecievedSlotAvatarData(self);
      return 0;
    case kMsgKeepAlive:
      CompetitionLobby_meConfirmMemberJoined(address, 1);
      return 0;
    case kMsgMemberJoined:
      CompetitionLobby_meConfirmMemberJoined(address, 0);
      return 0;
    case kMsgTweakNumber: {
      uint32_t tweak[6] = {};
      unpack(tweak);
      self->tweak = tweak[0];
      ShowTweakNumber(self);
      return 0;
    }
    case 425:
      CompetitionLobby__HandleReceivedCompetitorData(self, offset, msg);
      return 0;
    case kMsgUserValue: {
      uint8_t data[24] = {};
      unpack(data);
      // supportPinataCompetitionGetRandomNumberSeeds takes the value through a pointer natively (the original passes
      // the word itself).
      uint32_t value = LoadMsgWord(data + 1);
      support::supportPinataCompetitionGetRandomNumberSeeds(data[0], &value);
      return 0;
    }
    default:
      static_cast<void>(key);
      return 0;
  }
}
DETIP_NATIVE(sub_825FA830, meLobbyLiveMessageHandler);

namespace {

// Message 127, a remote member of the competition session announced, online: the member takes the slot meChooseSlot
// picks (by the member's invited word). An invited member has the slot cleaned up and made its friend slot (its xuid
// and the message's value), then marked changed; otherwise the lobby sets the slot to the friend. The slot's user
// value is cleared, the lobby adds users (mode 3) and sends its competitor data. Retail quirk: with no slot to take
// the original reads the slot from the lobby's mode word; natively nothing more is done.
void OnSessionMember(uiCompetitionLobby_s* self, const MsgSessionMember* msg) {
  if (self->live == 0 || msg->session != kSessionCompetition) {
    return;
  }
  live::liveSessionGroup_s* members = MembersOf(SessionOfKey(msg->session));
  const int32_t member = static_cast<int8_t>(msg->member);
  const uint32_t invited = live::liveSessionGroupGetInvited(members, member);
  const int32_t slot = CompetitionLobby_meChooseSlot(self, invited);
  if (slot < 0) {
    return;
  }
  const uint64_t xuid = live::liveSessionUserGetXuid(live::liveSessionGroupGetUser(members, member));
  if (invited != 0) {
    uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    CompetitionLobby___MeCleanUpSlot(self, gamer);
    XuiCompetitionLobbySlot__SetSlotToFriend(gamer, xuid, msg->value);
    CompetitionLobby___MeSlotChanged(self, static_cast<uint32_t>(slot), 1);
  } else {
    CompetitionLobby__SetSlotToFriend(self, static_cast<uint32_t>(slot), xuid, msg->value);
  }
  CompetitionLobby_meSetUserValue(self, self->slots[slot]->user, 0);
  CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeAddingUsers));
  CompetitionLobby__SendCompetitorData(self);
}

// Message 128, a player removed from the competition session: online, every slot of that member is marked left and
// given to the ai; offline, the removal of the competition session's own member kicks this box (mode 9) unless the
// lobby is launching or leaving.
void OnPlayerRemoved(uiCompetitionLobby_s* self, const MsgPlayerRemoved* msg) {
  if (msg->session != kSessionCompetition) {
    return;
  }
  if (self->live != 0) {
    for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
      uiCompetitionLobbySlot_s* gamer = self->slots[slot];
      if (gamer->user == msg->member) {
        gamer->memberLeft = 1;
        CompetitionLobby__SetSlotToAi(self, slot);
      }
    }
    return;
  }
  if (msg->member != live::liveSessionInstGetOwnMember(live::liveSessionsGetByKey(kSessionCompetition))) {
    return;
  }
  const int32_t mode = self->mode;
  if (mode != kCompetitionLobbyModeLeaving && mode != kCompetitionLobbyModeLaunching) {
    CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeKicked));
  }
}

// Message 133, a session created: for the competition session this box took over as host, the lobby's search mode
// becomes 3, and a hosting box with a running session sends the competition lobby's details.
void OnSessionCreated(uiCompetitionLobby_s* self, const MsgSessionCreated* msg) {
  if (live::liveSessionInstGetKey(msg->session) != kSessionCompetition) {
    return;
  }
  CompetitionLobby__HostMigrated(self);
  self->searchMode = 3;
  if (live::liveSessionInstIsActive(kSessionGroup) != 0 && live::liveSessionInstIsHosting(kSessionGroup) != 0) {
    support::meSendCompetitionLobbyDetails();
  }
}

// Message 134, this box left the session: the search request is given back, the session shut down and the waiting
// text hidden; unless the lobby is in mode 12 the session lost event (383, line 96) opens. The search mode becomes 6.
void OnLeftSession(uiCompetitionLobby_s* self) {
  CompetitionLobby_meReleaseSearch(self);
  game::gameLiveSessionShutdown(kSessionCompetition);
  XuiElementSetShow(self->statusBar, 0);
  if (self->mode != 12) {
    game::gameEventSendCharacterFromTableEx(kEventTableLobby, kEventLineSessionLost, 0xFFFFFFFFu, 0u, static_cast<void*>(self->scene.scene.owner.get()), 0u, RestoreFocusCallback, self, nullptr, 0, 0, 1, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
  }
  self->searchMode = 6;
}

// Message 246, users signed in or out: unless this box's user signed out or the message is handled, the first user
// that signed in and is signed in to a session is announced (event 173, line 250, with the user's gamertag), and the
// message is handled.
void OnLiveUsersChanged(uiCompetitionLobby_s* self, MsgWords* msg) {
  const uint32_t me = live::liveUiSystemGetUser();
  if ((UserBit(me) & msg->a) != 0 || msg->handled != 0) {
    return;
  }
  const uint32_t signedIn = msg->b;
  uint32_t user = 0;
  while (user < kUserCount && (UserBit(user) & signedIn) == 0) {
    ++user;
  }
  if (user == kUserCount || live::liveUserGroupIsSignedIn(user) == 0) {
    return;
  }
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiLocTextArgListAddTextArg(args, live::liveUserGroupGetName(user), 16);
  game::gameEventSendCharacterFromTableEx(kEventTableUsers, kEventLineSignedIn, 0xFFFFFFFFu, 0, nullptr, 0, RestoreFocusCallback, self, args, 0, 0, 0, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
  uiLocTextArgListRelease(args);
  msg->handled = 1;
}

// Messages 251 and 252, the live link lost or a sign in changed: unless the message is answered already or the
// competition border (the first of the handle manager's list 432) is showing, the lobby announces its leave and answers.
void OnLiveLost(uiCompetitionLobby_s* self, MsgWords* msg) {
  uiXuiHandleManager_s* manager = uiSystemInstGetXuiSystem()->handleManager;
  const auto* border = reinterpret_cast<const uiCompetitionBorder_s*>(uiXuiSystemGetSceneInstance(manager, uiXuiHandleManagerGetListHead(manager, 432)));
  if (msg->a != 0 || CompetitionBorderGetShowing(border) != 0) {
    return;
  }
  CompetitionLobby_meSendLeaveEvent(self);
  msg->a = 1;
}

// Button 82 (exit) for this box's slot. Not while every slot is ready; without a slot the lobby closes. Unless
// holding, a ready slot stops being ready (SetSlotReady inlined, sent), and when the session's users are ready the
// slot is asked whether to quit.
void OnExitPressed(uiCompetitionLobby_s* self) {
  const uint32_t mine = FindMySlot(self);
  uiCompetitionLobbySlot_s* gamer = mine != kCompetitionSlots ? self->slots[mine].get() : nullptr;
  if (self->allReady != 0) {
    return;
  }
  if (gamer == nullptr) {
    CompetitionLobby__Close(self, 1);
    return;
  }
  if (self->holdMode != 0) {
    return;
  }
  if (gamer->ready == 1) {
    ApplySlotReady(self, gamer->index, 0, 1);
  }
  if (meSessionUsersReady() != 0) {
    CompetitionLobby___MeSetConfirmQuit(self, gamer, self->padCursors[self->selectedCursor], 1);
  }
}

// A button message: the action of its data (220 without data). Every handled action marks the message handled.
void OnButton(uiCompetitionLobby_s* self, MsgButton* msg) {
  const uint32_t* button = msg->button;
  const uint32_t action = button != nullptr ? *button : kButtonNone;
  const auto selectedGamer = [self] { return self->slots[self->selectedSlot].get(); };
  switch (action) {
    case kButtonGamerCard:
      platform::online::ShowGamerCardUI(self->user, selectedGamer()->xuid);
      break;
    case kButtonBack:
      CompetitionLobby___MeSetSearchMode(self);
      break;
    case kButtonAccept:
      if (self->selectedSlot == -1) {
        CompetitionLobby___MeHandleSelectAtTop(self);
      } else {
        CompetitionLobby___MeHandleSelectAtSlot(self);
      }
      break;
    case kButtonExit:
      OnExitPressed(self);
      break;
    case kButtonConfirmYes: {
      uiCompetitionLobbySlot_s* gamer = selectedGamer();
      if (gamer->quitAsked != 0) {
        CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeQuitting));
        XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityConfirmYes, 0);
      } else {
        CompetitionLobby___MeSetConfirmBoot(self, gamer, 0);
        CompetitionLobby__SetSlotToAi(self, static_cast<uint32_t>(self->selectedSlot));
      }
      break;
    }
    case kButtonConfirmNo: {
      uiCompetitionLobbySlot_s* gamer = selectedGamer();
      if (gamer->quitAsked != 0) {
        CompetitionLobby___MeSetConfirmQuit(self, gamer, self->padCursors[self->selectedCursor], 0);
      } else {
        CompetitionLobby___MeSetConfirmBoot(self, gamer, 0);
      }
      break;
    }
    case kButtonSlotAction:
      CompetitionLobby___MeSetConfirmBoot(self, selectedGamer(), 1);
      break;
    default:
      // The table's other entries (actions 4 to 79, 81, 83 to 117 and 120 to 142) and every action outside 2 to 143
      // leave the message alone.
      return;
  }
  msg->handled = 1;
}

// The lobby started over when its restart scene came back on top: offline players are allowed and the random number
// seeds reset. In mode 11 or 12 the session is shut down instead. Otherwise the focus and selection go to the first
// slot's player button, the shared numbers are dealt and, online, every slot in state 2, 4, 6 or 9 stops being ready
// (SetSlotReady inlined, sent).
void RestartLobby(uiCompetitionLobby_s* self) {
  self->offlineAllowed = 1;
  support::supportPinataCompetitionGetRandomNumberSeeds(0xFFFFFFFFu, nullptr);
  const int32_t mode = self->mode;
  if (mode == 12 || mode == 11) {
    game::gameLiveSessionShutdown(kSessionCompetition);
    return;
  }
  uiXuiElementSetFocus(self->slots[0]->playerItem, self->user);
  CompetitionLobby___MeSelectSlotAndObject(self, self->slots[0]->playerItem);
  CompetitionLobby__GetNextEmptySlot(self);
  if (self->live == 0) {
    return;
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    switch (self->slots[slot]->state) {
      case kCompetitionSlotHost:
      case kCompetitionSlotFriend:
      case kCompetitionSlotOffline:
      case kCompetitionSlotInvitedFriend:
        ApplySlotReady(self, slot, 0, 1);
        break;
      default:
        break;
    }
  }
}

// Message 672, an app scene on top: when it is the restart scene (id 5) the lobby starts over. Then the wheel stops
// counting as all ready, the confirming quit state follows the online flag and the exit, accept and back abilities get
// back what a covering scene saved. A kicked lobby (mode 9) opens its kicked popup again unless the scene's word at
// +132 is 9. Retail quirk: a message without a scene reads that word at guest address 132; natively it reads as not 9.
void OnSceneChanged(uiCompetitionLobby_s* self, const MsgScene* msg) {
  app::appScene_s* scene = msg->scene;
  if (scene != nullptr) {
    for (uint32_t index = 0; index < app::kAppSceneSlotCount; ++index) {
      const app::appSceneSlot_s* slot = app::appSceneGetSlot(index);
      if (app::appSceneSlotGetScene(slot) != scene) {
        continue;
      }
      if (app::appSceneSlotGetId(slot) == kAppSceneIdLobbyRestart) {
        RestartLobby(self);
      }
      break;
    }
  }
  self->allReady = 0;
  CompetitionLobby___MeSetSlotConfirmingQuit(self, static_cast<uint32_t>(self->live));
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityExit, self->savedExit);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, self->savedAccept);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, self->savedAccept);
  if (self->mode == kCompetitionLobbyModeKicked && (msg->scene == nullptr || app::appSceneGetWord132(msg->scene) != 9)) {
    game::gameEventCreateButtonsAndPopup(nullptr, reinterpret_cast<uint32_t*>(&self->popup), nullptr, kPopupKicked, KickedCallback, ContextOfHandle(self->scene.scene.id));
  }
}

// Message 673, a scene covers the lobby: the exit and accept abilities are saved (0 without an ability table), the
// exit, accept and back abilities switched off and offline players no longer allowed.
void OnSceneKilled(uiCompetitionLobby_s* self) {
  self->savedExit = XuiClass_Scene_PinataGetAbility(&self->scene, kAbilityExit);
  self->savedAccept = XuiClass_Scene_PinataGetAbility(&self->scene, kAbilityAccept);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityExit, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 0);
  self->offlineAllowed = 0;
}

}  // namespace

// CompetitionLobby::GameMessageHandler(this, msg): the lobby's part of the game messages (ids 127 to 135, the users and
// live link messages, the button message and the app scene messages), then the pinata scene's own handler.
void CompetitionLobby__GameMessageHandler(uiCompetitionLobby_s* self, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgSessionMember:
      OnSessionMember(self, reinterpret_cast<const MsgSessionMember*>(msg));
      break;
    case kMsgPlayerRemovedObj:
      OnPlayerRemoved(self, reinterpret_cast<const MsgPlayerRemoved*>(msg));
      break;
    case kMsgHostingChanged: {
      const uint32_t hosting = live::liveSessionInstIsHosting(kSessionCompetition);
      self->live = static_cast<int32_t>(hosting);
      if (hosting != 0) {
        CompetitionLobby___MeSetCompetitionType(self, self->type);
      }
      break;
    }
    case kMsgSessionCreated:
      OnSessionCreated(self, reinterpret_cast<const MsgSessionCreated*>(msg));
      break;
    case kMsgLeftSession:
      OnLeftSession(self);
      break;
    case kMsgSessionEnding: {
      auto* ending = reinterpret_cast<MsgWords*>(msg);
      if (ending->b == 0) {
        game::gameEventSendCharacterFromTableWithArgs(kEventTableLobby, kEventLineSessionEnding, 0, reinterpret_cast<avatar::avatarInst_s*>(self->scene.scene.owner.get()), 0, 1, LeaveCallback, self, 0, 0xFFFFFFFFu);
        ending->handled = 1;
        ending->b = 1;
      }
      break;
    }
    case kMsgLiveUsersChanged:
      OnLiveUsersChanged(self, reinterpret_cast<MsgWords*>(msg));
      break;
    case kMsgLiveLinkLost:
    case kMsgLiveSignIn:
      OnLiveLost(self, reinterpret_cast<MsgWords*>(msg));
      break;
    case kMsgButton:
      OnButton(self, reinterpret_cast<MsgButton*>(msg));
      break;
    case kMsgSceneChanged:
      OnSceneChanged(self, reinterpret_cast<const MsgScene*>(msg));
      break;
    case kMsgSceneKilled:
      OnSceneKilled(self);
      break;
    default:
      // Ids 129 to 131 (entries of the table that go straight on) and every other id.
      break;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825F8638, CompetitionLobby__GameMessageHandler);

}  // namespace detip::native::ui
