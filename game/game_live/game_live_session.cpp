// game_live_session, native: the game's side of a live session, one per session key (stage 1
// game/game_live/game_live_session.cpp): its set up, modes, tick, lobby state, member removal, send budget and the
// state queries by key, and the online stats data a profile's stats are written to Live from.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_netsync/avatar_netsync_support.h"
#include "game/award/award.h"
#include "game/cursor/cursor.h"
#include "game/cutscene/cutscene_cursormain.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/garden/garden.h"
#include "game/game_event/game_event_send.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_pending.h"
#include "game/game_live/game_live_support.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_scene_support.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata/support_pinata_msg_ida.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "game/video/video.h"

namespace detip::native::game {

namespace {

constexpr uint32_t kReasonLeft = 0x8014061Cu;
constexpr uint32_t kBadProfileLeaving = 11;
constexpr float kSecondsPerDay = 86400.0f;  // 0x821611B0

// The messages a leave and a member's departure send: the leave (138) and a member leaving (127).
constexpr uint32_t kMsgSessionLeft = 138;
constexpr uint32_t kMsgMemberLeft = 127;

// The session with the key, 100 being none.
gameLiveSession_s* SessionOf(uint32_t key) {
  return key < kGameLiveSessions ? &gameLiveSessionGetSessions()[key] : nullptr;
}

// Every scene's objects told, from the top of the app scene stack down.
void SendToScenes(obj::objMsg_s* msg) {
  app::appSceneWorkspace_s* scenes = app::appSceneGetWorkspace();
  for (int32_t i = app::kAppSceneUnitCount - 1; i >= 0; --i) {
    app::appScene_s* scene = scenes->scenes[i].scene;
    if (scene != nullptr) {
      scene::sceneObjMsgSendToAllInScene(scene, msg);
    }
  }
}

// The app scene with the id (the first unit that has it), null for none.
app::appSceneUnit_s* AppSceneOfId(int32_t id) {
  for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == id) {
      return &unit;
    }
  }
  return nullptr;
}

// The pinata game's cursors of a scene.
scene::scenePinataCursorTargets_s& CursorsOf(app::appScene_s* scene) {
  return static_cast<scene::sceneMainPinataWorkspace_s*>(scene->game)->cursorTargets;
}

// A timer counted down by the frame's seconds (to 0 at most) while it runs; whether it has run out (under 0.001, or
// NaN).
bool CountDown(float& timer) {
  const float left = timer;
  if (left > 0.0f) {
    const float next = left - app::appGetDeltaTick();
    timer = next;
    if (!(next > 0.0f)) {
      timer = 0.0f;
    }
  }
  return !(timer >= std::bit_cast<float>(0x3A83126Fu));
}

}  // namespace

// The word beside the avatar net sync's scenes (the guest's at 0x83DC23E0): the sessions in the lobby, which also
// keeps the garden clock from the other boxes while set.
int32_t* gameLiveSessionGetLobbyCount() {
  static int32_t count = 0;
  return &count;
}

int32_t gameLiveSessionGetTimeSyncBlocked() {
  return *gameLiveSessionGetLobbyCount();
}

// gameLiveSessionSetTime(garden, days, flag) (name proposed): the garden clock's time of day set to days in seconds and
// sent to the scene's weather; flag marks the clock as having its time from the other boxes.
void gameLiveSessionSetTime(garden::gardenMain_s* garden, const float* days, int32_t flag) {
  pinata::pinataClockState_s* clock = garden->time;
  if (clock == nullptr) {
    return;
  }
  clock->time = *days * kSecondsPerDay;
  support::supportPinataMsg_Send_WeatherSetTime(garden->scene, *days);
  if (flag != 0) {
    clock->hasInitialNetSync = 1;
  }
}
DETIP_NATIVE(sub_824D6640, gameLiveSessionSetTime);

// gameLiveSessionShutdown(sessionKey): an active game session (of the key, the current one for 101) set to shut down.
// Retail quirk: without a session the mode is read at guest address 8; natively nothing happens.
void gameLiveSessionShutdown(uint32_t sessionKey) {
  gameLiveSession_s* session = SessionOf(live::ResolveKey(sessionKey) & 0xFF);
  if (session == nullptr || session->mode != kGameLiveSessionActive) {
    return;
  }
  gameLiveSessionSetMode(session, kGameLiveSessionShutdown);
}
DETIP_NATIVE(sub_824D7120, gameLiveSessionShutdown);

// gameLiveSessionIsActive(sessionKey): whether the key's game session is active.
int32_t gameLiveSessionIsActive(uint32_t sessionKey) {
  const gameLiveSession_s* session = SessionOf(live::ResolveKey(sessionKey) & 0xFF);
  if (session == nullptr) {
    return 0;
  }
  return session->mode == kGameLiveSessionActive ? 1 : 0;
}
DETIP_NATIVE(sub_824D7190, gameLiveSessionIsActive);

// gameLiveSessionIsInactive(sessionKey): whether the key has no game session or it is idle.
uint32_t gameLiveSessionIsInactive(uint32_t sessionKey) {
  const gameLiveSession_s* session = SessionOf(live::ResolveKey(sessionKey) & 0xFF);
  if (session == nullptr) {
    return 1;
  }
  return session->mode == kGameLiveSessionIdle ? 1u : 0u;
}
DETIP_NATIVE(sub_824D7200, gameLiveSessionIsInactive);

// gameLiveSessionGet(sessionKey) (name proposed): the key's game session, null for none.
gameLiveSession_s* gameLiveSessionGet(uint32_t sessionKey) {
  return SessionOf(live::ResolveKey(sessionKey) & 0xFF);
}
DETIP_NATIVE(sub_824D7268, gameLiveSessionGet);

// gameLiveSessionCanSetup(inst) (name proposed; the live module's canSetup callback): whether a session of the
// instance's key may be set up now: a local one (0) while neither the tutorial nor a just for fun game blocks it, a
// Live one (1) while the competition holds no invite; other keys never.
uint32_t gameLiveSessionCanSetup(live::liveSessionInst_s* inst) {
  const uint32_t kind = inst->key & 0xFF;
  if (kind < 1) {
    const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
    if (players->tutorialFlag != 0) {
      return 0;
    }
    return players->justForFunFlag == 0 ? 1u : 0u;
  }
  if (kind != 1) {
    return 0;
  }
  return support::supportPinataCompetitionGetWorkspace()->invite == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_824D7950, gameLiveSessionCanSetup);

// gameLiveSessionLeave(session) (name proposed): out of a session already gone the game session goes idle; a host (or
// a session without an instance) shuts down; a client leaves with its reason.
void gameLiveSessionLeave(gameLiveSession_s* session) {
  const uint32_t key = session->key;
  *ui::uiGameGetBadProfile() = kBadProfileLeaving;
  if (live::liveSessionInstIsActiveOrInLobbyByKey(key) == 0) {
    gameLiveSessionSetMode(session, kGameLiveSessionIdle);
    return;
  }
  const live::liveSessionInst_s* inst = session->session;
  if (inst == nullptr || inst->mode == 0 || inst->hosting != 0) {
    gameLiveSessionSetMode(session, kGameLiveSessionShutdown);
    return;
  }
  gameLiveSessionLeaveWithReason(key, kReasonLeft);
}
DETIP_NATIVE(sub_824D7DF0, gameLiveSessionLeave);

// gameLiveSessionGetFull(sessionKey) (name proposed): as gameLiveSessionGet, comparing the whole key with 101 and 100
// (the inlined copy some callers have).
gameLiveSession_s* gameLiveSessionGetFull(uint32_t sessionKey) {
  uint32_t key = sessionKey;
  if (key == live::kSessionKeyCurrent) {
    key = live::CurrentKey();
  }
  if (key == live::kSessionKeyNone) {
    return nullptr;
  }
  return SessionOf(key);
}
DETIP_NATIVE(sub_824D7E88, gameLiveSessionGetFull);

// Native only, read inline in the original: a session's kind (its word at +0x34), which the couch join's and the
// competition lobby's requests to the host carry.
uint32_t gameLiveSessionGetKind(const gameLiveSession_s* session) {
  return session->invite;
}

// Native only, read inline in the original: a session's join kind (+0x18), where the competition keeps its mode, and its
// live session's update timer (+0x1F8 of the live session), which the competition restarts on a new mode.
uint32_t* gameLiveSessionGetJoinKind(gameLiveSession_s* session) {
  return &session->joinKind;
}

float* gameLiveSessionGetUpdateTimer(gameLiveSession_s* session) {
  return &session->session->updateTimer;
}

// gameLiveSessionLeaveWithReason(sessionKey, reason) (name proposed): the game live session of key 0 or 1, while it is
// in a mode from 1 to 4, shut down (the session properties stopped first while they run). Leaving session 0 also
// deletes the game session and tells every scene controller (message 138 with the key and the reason).
void gameLiveSessionLeaveWithReason(uint32_t sessionKey, uint32_t reason) {
  const uint32_t key = sessionKey & 0xFF;
  if (key > 1) {
    return;
  }
  gameLiveSession_s* session = gameLiveSessionGetFull(key);
  const int32_t mode = session->mode;
  if (mode <= 0 || mode > kGameLiveSessionActive) {
    return;
  }
  if (gameLiveSessionPropertiesGetState()->mode != 0) {
    gameLiveSessionPropertiesSetMode(0);
  }
  gameLiveSessionSetMode(session, kGameLiveSessionShutdown);
  if (key == 1) {
    return;
  }
  meGameSessionSetMode(kGameSessionDeleting);
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgSessionLeft);
  msg.keyA = static_cast<uint8_t>(sessionKey);
  msg.value = reason;
  msg.extra = 0;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
}
DETIP_NATIVE(sub_824D72C0, gameLiveSessionLeaveWithReason);

// gameLiveSessionMemberLeft(inst, group, memberKey, gamertag, value) (name proposed; the live module's memberLeft
// callback): a member of the instance's group left. A local member of session 1 gets its session 1 flag set; a remote
// one is announced (message 127) to every scene controller and, from the top of the app scene stack down, to every
// scene, and when it held a slot of its own gets its flag for the session's key set.
void gameLiveSessionMemberLeft(live::liveSessionInst_s* inst, live::liveSessionGroup_s* group, uint32_t memberKey, [[maybe_unused]] const char16_t* gamertag, uint32_t value) {
  live::liveSessionUser_s* member = live::GroupMember(group, memberKey);
  if (member == nullptr) {
    return;
  }
  if ((member->properties & live::kUserLocal) != 0) {
    if (inst->key == 1) {
      member->inSession[1] = 1;
    }
    return;
  }
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgMemberLeft);
  msg.keyB = static_cast<uint8_t>(memberKey);
  msg.value = value;
  msg.keyA = static_cast<uint8_t>(inst->key);
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  SendToScenes(&msg.header);
  const uint32_t key = inst->key & 0xFF;
  if (member->slot != 0 && key < live::kSessionKeys) {
    member->inSession[key] = 1;
  }
}
DETIP_NATIVE(sub_824D73A8, gameLiveSessionMemberLeft);

namespace {

// The send budget's tuning (the guest's floats at 0x820E74D0): the frame rate at 50 Hz (+28), the highest update rate
// (+36), the rate per bandwidth scale (0x821611D8), the lowest rate (0x821319B0) and the share of the rate's bytes
// (0x82BC0D44).
constexpr float kFrameRate = 60.0f;                                 // 0x821611C0
constexpr float kFrameRate50Hz = 50.0f;
constexpr float kHighestRate = 30.0f;
constexpr float kRatePerScale = 24.0f;
constexpr float kLowestRate = 6.0f;
constexpr float kBudgetShare = std::bit_cast<float>(0x3F333333u);  // 0.7
constexpr uint32_t kDefaultMemberBytes = 100;
constexpr uint32_t kMemberBytesBuffer = 3;                          // the object sync buffer whose average a member takes
constexpr uint32_t kInitialBudget = 64;
constexpr float kRefreshSeconds = 60.0f;

// The system link session data's pack: the join kind, the garden value, the level, the value band and the open slots
// (the guest's entries at 0x82BC0DD0).
constexpr net::netPackEntry_s kSessionPackEntries[] = {
    net::U32Entry(0, 3),
    net::U32Entry(0, 9999),
    net::U32Entry(0, 0x7FFFFFFFu),
    net::U32Entry(1, 9),
    net::U32Entry(0, 3),
};

uint32_t LowWord(float value) {
  return static_cast<uint32_t>(static_cast<int64_t>(value));
}

}  // namespace

// gameLiveSessionUpdateSendBudget() (name proposed; gameLiveSessionTick calls it): the bytes the session may send each
// update: the larger of four per avatar the active scene syncs a frame (at 60 frames a second, or 50 at 50 Hz) and 0.7
// of the update rate's members' bytes (the rate 24 times the session's quality plus 6, held from 6 to 30, over the frame
// rate and the bytes a member takes); each at least 1. Nothing without an active scene.
void gameLiveSessionUpdateSendBudget() {
  const video::videoMainWorkspace_s* video = video::videoMainGetWorkspace();
  const bool hz50 = video->modeFlags[0] != 0 && video->modeFlags[1] == 0;
  const app::appSceneUnit_s* active = app::appSceneGetWorkspace()->activeScene;
  if (active == nullptr) {
    return;
  }
  const app::appScene_s* scene = active->scene;
  if (scene == nullptr) {
    return;
  }
  const ds::dsLinkedListNode_s* last = &scene->obj.avatarNetSyncUpdateListSentinel;
  for (const ds::dsLinkedListNode_s* node = last->prevPtr; node != nullptr; node = node->prevPtr) {
    last = node;
  }
  uint32_t members = 0;
  for (const ds::dsLinkedListNode_s* node = last->nextPtr; node != nullptr; node = node->nextPtr) {
    ++members;
  }
  const float frameRate = hz50 ? kFrameRate50Hz : kFrameRate;
  const float perFrame = 1.0f / frameRate;
  uint32_t memberBudget = LowWord(static_cast<float>(members << 2) * perFrame);
  if (memberBudget == 0) {
    memberBudget = 1;
  }
  float scale = 1.0f;
  if (live::liveSessionGetWorkspace()->current != nullptr) {
    scale = live::liveSessionUsersGetWorkspace()->qualitySet1;
  }
  const float wanted = scale * kRatePerScale + kLowestRate;
  float rate = kLowestRate;
  if (wanted > kHighestRate) {
    rate = kHighestRate;
  } else if (!(wanted < kLowestRate)) {
    rate = wanted;
  }
  const uint32_t bytes = LowWord(static_cast<float>(LowWord(rate)) * perFrame);
  uint32_t memberBytes = live::liveObjSyncGetWorkspace()->buffers[kMemberBytesBuffer].average;
  if (memberBytes == 0) {
    memberBytes = kDefaultMemberBytes;
  }
  uint32_t rateBudget = LowWord(static_cast<float>(bytes / memberBytes) * kBudgetShare);
  if (rateBudget == 0) {
    rateBudget = 1;
  }
  gameLiveSessionGetNet()->sendBudget = std::max(rateBudget, memberBudget);
}
DETIP_NATIVE(sub_824D66C0, gameLiveSessionUpdateSendBudget);

// gameLiveSessionInit(): the game live state set up: the two game sessions (no key, timers 10 and 3, no user), the
// inbox handlers of messages 52 to 56 and 57 to 64, the avatar net sync, the wait for joining players and its two
// lists, the session sync, the system link session pack, the property state stopped, the send budget (64) and the
// refresh timer (60), and the inbox handler of messages 457 to 460. Returns 1.
uint32_t gameLiveSessionInit() {
  constexpr float kSessionLeaveSeconds = 10.0f;   // 0x8210A9F4
  constexpr float kSessionResendSeconds = 3.0f;   // 0x8212B3DC
  for (uint32_t i = 0; i < kGameLiveSessions; ++i) {
    gameLiveSession_s& session = gameLiveSessionGetSessions()[i];
    session.key = static_cast<uint8_t>(live::kSessionKeyNone);
    session.session = nullptr;
    session.mode = kGameLiveSessionIdle;
    session.timerA = kSessionLeaveSeconds;
    session.timerB = kSessionResendSeconds;
    session.unknown_14 = 0;
    session.joinKind = 0;
    session.kind = 0;
    session.network = 0;
    session.user = 0xFFFFFFFFu;
    session.checkPending = 0;
    session.booted = 0;
    session.value = 0;
  }
  gameLiveHandlers_s* handlers = gameLiveGetHandlers();
  handlers->settings = live::liveMsgsInboxRegisterHandler(gameLiveMainWaitMessageHandler, 52, 56, 0, nullptr);
  handlers->properties = live::liveMsgsInboxRegisterHandler(gameLiveSessionPropertiesMessageHandler, 57, 64, 0, nullptr);
  avatar::avatarNetSyncInit();
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  wait->mode = kWaitIdle;
  wait->count = 0;
  wait->number = 0;
  wait->resend = 1.0f;
  wait->closing = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1
  wait->screen = 0xFFFFFFFFu;
  ds::dsList2ConstructX(&wait->awaited, static_cast<int32_t>(sizeof(gameLiveAnnouncement_s)), 2, 0);
  ds::dsList2ConstructX(&wait->own, static_cast<int32_t>(sizeof(gameLiveAnnouncement_s)), 2, 0);
  gameLiveSessionSyncInit();
  gameLiveSessionNet_s* net = gameLiveSessionGetNet();
  net::netPackInstInit(&net->sessionPack, kSessionPackEntries);
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  state->uiScene = 0xFFFFFFFFu;
  net->sendBudget = kInitialBudget;
  state->mode = 0;
  state->hostArgument = 1;
  net->refreshTimer = kRefreshSeconds;
  handlers->gameMode = live::liveMsgsInboxRegisterHandler(gameLiveSessionPropertiesGameModeMessageHandler, 457, 460, 0, nullptr);
  return 1;
}
DETIP_NATIVE(sub_824D6888, gameLiveSessionInit);

namespace {

constexpr float kResendSeconds = 3.0f;   // 0x8212B3DC
constexpr float kJoinSeconds = 10.0f;    // 0x8210A9F4
constexpr float kActiveSeconds = 300.0f;  // 0x821614D4
constexpr uint32_t kPermissionsOnline = 2;
constexpr uint32_t kXuiSceneCompetition = 108;

// An active session's pending member check: once the member (by the check's user) is no longer being joined, the
// session instance is told to check its members again (unless a competition runs) and the check ends. Retail reads the
// slot of a member key of -1 before the first; natively there is none to wait on.
void TickMemberCheck(gameLiveSession_s* session) {
  if (session->checkPending == 0) {
    return;
  }
  const uint32_t key = session->key;
  const uint32_t member = live::liveUserGroupGetSessionKey(session->user, key);
  live::liveSessionInst_s* inst = live::SessionInst(key);
  const live::liveSessionGroupSlot_s* slot = live::GroupSlot(live::GroupOf(inst), member);
  if (slot != nullptr && slot->join != 0) {
    return;
  }
  if (support::supportPinataCompetitionGetWorkspace()->joining == 0 && inst != nullptr) {
    inst->startRequested = 1;
  }
  session->checkPending = 0;
}

// The competition scene closed when it is open: its first instance's scene closed, its transitions stopped and its
// object destroyed (what leaving the shutting down mode does on a box that is not hosting).
void CloseCompetitionScene() {
  ui::uiXuiSystem_s* xui = ui::uiSystemGetInst()->xuiSystem;
  if (xui == nullptr) {
    return;
  }
  ui::uiXuiHandleManager_s* manager = xui->handleManager;
  const ui::uiXuiHandleList_s* handles = manager->lists[kXuiSceneCompetition];
  if (handles == nullptr) {
    return;
  }
  uint32_t id = 0xFFFFFFFFu;
  const ds::dsList_s* list = handles->list;
  if (list != nullptr && list->listSize != 0) {
    id = reinterpret_cast<const ui::uiXuiHandleNode_s*>(static_cast<uint8_t*>(list->base))->handle;
  }
  if (static_cast<int32_t>(id) == -1) {
    return;
  }
  ui::uiXuiScene_s* instance = ui::XuiSystem_c__GetInstance(manager, id);
  if (instance == nullptr) {
    return;
  }
  ui::XuiClass_Scene___MeCloseFromHandle(instance);
  const uint32_t object = ui::uiXuiHandleManagerGetObj(instance->system->handleManager, instance->id);
  if (object == 0) {
    return;
  }
  ui::uiXuiSceneInterruptTransitions(object);
  ui::uiXuiDestroyObject(object);
}

// Leaving the shutting down mode: the instance's host key cleared, the player's permissions back to online (session
// 0), the instance left, and, when not hosting, the competition scene closed.
void LeaveShutdown(gameLiveSession_s* session) {
  live::liveSessionInst_s* inst = live::SessionInst(session->key);
  if (inst != nullptr) {
    inst->hostKey = 0;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player != nullptr && session->key == 0) {
    player::playerInstSetPermissions(player, kPermissionsOnline);
  }
  session->session = nullptr;
  live::liveSessionInstLeaveSession(session->key);
  if (live::liveSessionInstIsHosting(0) != 0) {
    return;
  }
  CloseCompetitionScene();
}

// Entering the active mode: a 300 second timer, and the player's member key: a host adds its user to the session's
// group (with the member check pending), a client looks up the current user's key (or -1 without one). The key is the
// player's for session 0.
void EnterActive(gameLiveSession_s* session) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  session->timerA = kActiveSeconds;
  uint32_t member = 0xFFFFFFFFu;
  live::meLiveUserGroup_s* users = live::liveUserGroupGetWorkspace();
  if (live::liveSessionInstIsHosting(session->key) != 0) {
    const uint32_t user = session->user;
    session->checkPending = 1;
    const live::liveUserInst_s& inst = users->users[user];
    member = live::liveSessionGroupAdd(&session->session->group, 0xFFFFFFFFu, 2, &inst.userId, inst.tag, user, 0, nullptr, 1, 1, 0, nullptr, 0);
  } else {
    const uint32_t user = ui::uiSystemGetInst()->user;
    if (users->users[user].set != 0) {
      member = live::liveUserGroupGetSessionKey(user, session->session->key & 0xFF);
    }
  }
  if (player != nullptr && session->key == 0) {
    player->key = static_cast<uint8_t>(member);
    player->unknown_1E68 = 0;
  }
}

// Entering the shutting down mode: a client of session 0 leaves the lobby count; when this is the last game session the
// players that are not local are deleted (outside the tutorial and just for fun games) and the net sync's scenes and the
// wait's lists emptied; an instance still active or in its lobby leaves everyone.
void EnterShutdown(gameLiveSession_s* session) {
  gameLiveSession_s* sessions = gameLiveSessionGetSessions();
  uint32_t alive = 0;
  for (uint32_t i = 0; i < kGameLiveSessions; ++i) {
    if (sessions[i].key != live::kSessionKeyNone) {
      ++alive;
    }
  }
  const bool last = alive == 1;
  if (session->key == 0 && live::liveSessionInstIsClient(0) != 0) {
    *gameLiveSessionGetLobbyCount() = *gameLiveSessionGetLobbyCount() - 1;
  }
  if (last) {
    const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
    if (players->tutorialFlag == 0 && players->justForFunFlag == 0) {
      for (uint32_t slot = 0; slot < player::kPlayerKeys; ++slot) {
        player::playerInst_s* player = players->players[slot];
        if (player != nullptr && player::playerInstIsLocal(player) == 0) {
          player::playerMainDelete(player);
        }
      }
    }
    ds::dsList2_s* scenes = &avatar::netsync::avatarNetSyncGetWorkspace()->scenes;
    gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
    scenes->listSize = 0;
    wait->awaited.listSize = 0;
    scenes->top = scenes->base;
    wait->awaited.top = wait->awaited.base;
    wait->own.top = wait->own.base;
    wait->own.listSize = 0;
    wait->count = 0;
  }
  const uint32_t key = session->key;
  if (live::liveSessionInstIsActiveOrInLobbyByKey(key) != 0) {
    live::liveSessionInstLeaveAll(live::SessionInst(key));
  }
}

}  // namespace

// gameLiveSessionTick(): each game session moved on by its mode: a joining session goes active once its instance is in
// the lobby (or idle once it is inactive) and leaves when its timer runs out; a starting one goes to the lobby or
// leaves on its timer; one in the lobby resends every 3 seconds while users are signed in and leaves on its timer (at
// once when none is); an active one finishes its member check; one shutting down goes idle once its instance is
// inactive. Then the wait, the properties' refresh, the avatar net sync, the session sync, the send budget and the
// properties' state machine. Returns 1.
uint32_t gameLiveSessionTick() {
  for (uint32_t index = 0; index < kGameLiveSessions; ++index) {
    gameLiveSession_s* session = &gameLiveSessionGetSessions()[index];
    const uint32_t key = session->key;
    switch (session->mode) {
      case kGameLiveSessionJoining:
        if (live::liveSessionInstIsInLobby(key) != 0) {
          gameLiveSessionSetMode(session, kGameLiveSessionActive);
        } else if (live::liveSessionInstIsInactive(key) != 0) {
          gameLiveSessionSetMode(session, kGameLiveSessionIdle);
        }
        if (CountDown(session->timerA)) {
          gameLiveSessionLeave(session);
        }
        break;
      case kGameLiveSessionStarting:
        if (live::liveSessionInstIsInLobby(key) != 0) {
          gameLiveSessionSetMode(session, kGameLiveSessionLobby);
        } else if (CountDown(session->timerA)) {
          gameLiveSessionLeave(session);
        }
        break;
      case kGameLiveSessionLobby:
        if (live::liveUserGroupGetWorkspace()->numUsers != 0) {
          if (CountDown(session->timerB)) {
            gameLiveSessionSendLobbyState(session);
            session->timerB = kResendSeconds;
          }
          if (!CountDown(session->timerA)) {
            break;
          }
        }
        gameLiveSessionLeave(session);
        break;
      case kGameLiveSessionActive:
        TickMemberCheck(session);
        break;
      case kGameLiveSessionShutdown:
        if (live::liveSessionInstIsInactive(key) != 0) {
          gameLiveSessionSetMode(session, kGameLiveSessionIdle);
        }
        break;
      default:
        break;
    }
  }
  gameLiveMainWaitTick();
  gameLiveSessionPropertiesRefresh();
  avatar::avatarNetSyncTick();
  gameLiveSessionSyncTick();
  gameLiveSessionUpdateSendBudget();
  gameLiveMainPropertiesTick();
  return 1;
}
DETIP_NATIVE(sub_824D6AB8, gameLiveSessionTick);

// gameLiveSessionSetMode(session, mode): the game session moved to a new mode (nothing when it is in it already),
// leaving the shutting down mode first when it was in it: idle (0) frees its key, joining and starting (1, 2) give it
// 10 seconds, the lobby (3) sends its state and counts it with 10 and 3 second timers, active (4) and shutting down
// (5) as above. Retail quirk: idle frees the key of the session the session's own key indexes (itself for keys 0 and
// 1).
void gameLiveSessionSetMode(gameLiveSession_s* session, uint32_t mode) {
  if (static_cast<uint32_t>(session->mode) == mode) {
    return;
  }
  if (session->mode == kGameLiveSessionShutdown) {
    LeaveShutdown(session);
  }
  session->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case kGameLiveSessionIdle: {
      gameLiveSession_s* own = SessionOf(session->key);
      if (own != nullptr) {
        own->key = static_cast<uint8_t>(live::kSessionKeyNone);
      }
      break;
    }
    case kGameLiveSessionJoining:
    case kGameLiveSessionStarting:
      session->timerA = kJoinSeconds;
      break;
    case kGameLiveSessionLobby:
      gameLiveSessionSendLobbyState(session);
      *gameLiveSessionGetLobbyCount() = *gameLiveSessionGetLobbyCount() + 1;
      session->timerA = kJoinSeconds;
      session->timerB = kResendSeconds;
      break;
    case kGameLiveSessionActive:
      EnterActive(session);
      break;
    case kGameLiveSessionShutdown:
      EnterShutdown(session);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_824D79B0, gameLiveSessionSetMode);

namespace {

constexpr int32_t kAppSceneMain = 1;
constexpr int32_t kAppSceneShop = 5;
constexpr int32_t kAppSceneKinds = 49;

// The main scene, or null.
app::appScene_s* MainScene() {
  app::appSceneUnit_s* unit = AppSceneOfId(kAppSceneMain);
  return unit != nullptr ? static_cast<app::appScene_s*>(unit->scene) : nullptr;
}

// The couch cursor of a scene (the cursors' +24), or null.
cursor::cursorInst_s* CouchCursor(app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  return CursorsOf(scene).cursorOther;
}

}  // namespace

// gameLiveSessionIsUserInLobby(session, user, skipFirst, isCursorUser) (name proposed; the lobby's resend asks it for
// each user): whether the user is listed in the session's lobby. Not for session 0 when skipFirst is set, nor for a user
// signed out who is not the couch cursor's. Session 0 lists the current user; session 1 the current user, or (while
// session 0 is active) the couch cursor's user, which *isCursorUser says; any other key every user.
uint32_t gameLiveSessionIsUserInLobby(const gameLiveSession_s* session, uint32_t user, uint32_t skipFirst, uint32_t* isCursorUser) {
  *isCursorUser = 0;
  uint32_t cursorUser = 0xFFFFFFFFu;
  const cursor::cursorInst_s* cursor = CouchCursor(MainScene());
  if (cursor != nullptr) {
    cursorUser = static_cast<uint32_t>(static_cast<int32_t>(cursor->params.user));
  }
  const uint32_t key = session->key;
  if (key == 0 && skipFirst != 0) {
    return 0;
  }
  if (live::liveUserGroupGetWorkspace()->users[user].set == 0 && user != cursorUser) {
    return 0;
  }
  const uint32_t current = ui::uiSystemGetInst()->user;
  if (key < 1) {
    return current == user ? 1u : 0u;
  }
  if (key != 1) {
    return 1;
  }
  if (live::liveSessionInstIsActive(0) == 0) {
    return current == user ? 1u : 0u;
  }
  const cursor::cursorInst_s* mainCursor = CouchCursor(MainScene());
  if (mainCursor != nullptr) {
    *isCursorUser = static_cast<uint32_t>(static_cast<int32_t>(mainCursor->params.user)) == user ? 1u : 0u;
  }
  if (current == user) {
    return 1;
  }
  return *isCursorUser != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_824D8330, gameLiveSessionIsUserInLobby);

namespace {

// The lobby state message (58): +0 the session key, unaligned words +1 how many entries, +5 the session's invite word
// and +9 the NAT type, then from +13 an entry of 113 bytes for each user or member: +0 its XUID, +8 -1, +9 its gamertag
// (16 big endian characters), unaligned words +41 its user index, +45 its member key (or slot), +49 and +57 two flags,
// +53 set for a remote entry, +61 its 36 byte XNADDR (copied, or the title's).
constexpr uint32_t kMsgLobbyState = 58;
constexpr uint32_t kLobbyEntries = 13;
constexpr uint32_t kLobbyEntrySize = 113;
constexpr uint32_t kEntryMark = 8;
constexpr uint32_t kEntryName = 9;
constexpr uint32_t kEntryUser = 41;
constexpr uint32_t kEntryMember = 45;
constexpr uint32_t kEntryFlagA = 49;
constexpr uint32_t kEntryRemote = 53;
constexpr uint32_t kEntryFlagB = 57;
constexpr uint32_t kEntryKey = 61;
constexpr uint32_t kLobbyEntriesMax = 8;  // four local users and four members

// A gamertag written as the message has it: big endian characters.
void PutName(uint8_t* bytes, const char16_t* name) {
  for (uint32_t i = 0; i < kGameLiveTagLength; ++i) {
    const char16_t c = name[i];
    bytes[i * 2] = static_cast<uint8_t>(c >> 8);
    bytes[i * 2 + 1] = static_cast<uint8_t>(c);
  }
}

// An entry's gamertag: up to 15 characters of a name appended to its empty one (wcsncat_s), terminated.
void SetEntryName(uint8_t* entry, const char16_t* name) {
  char16_t tag[kGameLiveTagLength] = {};
  for (uint32_t i = 0; i < kGameLiveTagLength - 1 && name[i] != 0; ++i) {
    tag[i] = name[i];
  }
  PutName(entry + kEntryName, tag);
}

// An entry's XNADDR: the member's copied, or the title's (asked again until the console has it).
void SetEntryKey(uint8_t* entry, const live::liveSessionUser_s* member, bool own) {
  platform::online::XnAddr_s address{};
  if (own) {
    while (platform::online::GetTitleXnAddr(&address) == 0) {
    }
  } else {
    address = member->xboxAddresses[0];
  }
  std::memcpy(entry + kEntryKey, &address, sizeof(address));
}

// The local users in the lobby added: the current user with its own details, any other with the current user's XUID
// and gamertag as a remote entry.
void AddLocalUsers(const gameLiveSession_s* session, uint8_t* msg) {
  live::meLiveUserGroup_s* users = live::liveUserGroupGetWorkspace();
  uint8_t* entries = msg + kLobbyEntries;
  for (uint32_t user = 0; user < live::kLocalUsers; ++user) {
    uint8_t* slot = entries + user * kLobbyEntrySize;
    std::memset(slot, 0, 8);
    slot[kEntryName] = 0;
    slot[kEntryName + 1] = 0;
    slot[kEntryMark] = 0xFF;
    live::StoreMsgWord(slot + kEntryUser, 0xFFFFFFFFu);
    live::StoreMsgWord(slot + kEntryMember, 0);
    const uint32_t count = live::LoadMsgWord(msg + 1);
    uint32_t isCursorUser = 0;
    if (gameLiveSessionIsUserInLobby(session, user, count, &isCursorUser) == 0) {
      continue;
    }
    const uint32_t current = ui::uiSystemGetInst()->user;
    uint8_t* entry = entries + count * kLobbyEntrySize;
    const live::liveUserInst_s* details = &users->users[user];
    const live::liveSessionUser_s* member = nullptr;
    if (current == user) {
      live::StoreMsgWord(entry + kEntryRemote, 0);
      live::StoreMsgWord(entry + kEntryMember, 0);
      member = details->member;
      live::StoreMsgWord(entry + kEntryFlagA, static_cast<uint32_t>(live::liveVoiceManagerUserCanTalk(session->network, user)));
    } else {
      live::StoreMsgWord(entry + kEntryRemote, 1);
      details = &users->users[current];
      live::StoreMsgWord(entry + kEntryMember, static_cast<uint32_t>(live::liveSessionGroupFindFreeSlotId(&session->session->group)));
      live::StoreMsgWord(entry + kEntryFlagA, 0);
    }
    live::StoreMsgWord(entry + kEntryFlagB, 1);
    live::StoreMsg64(entry, details->userId);
    SetEntryName(entry, details->tag);
    live::StoreMsgWord(entry + kEntryUser, user);
    entry[kEntryMark] = 0xFF;
    SetEntryKey(entry, member, member == nullptr || (member->properties & live::kUserLocal) != 0);
    live::StoreMsgWord(msg + 1, live::LoadMsgWord(msg + 1) + 1);
  }
}

// The remote members of session 0's instance added (when it runs, or hosts): each member in use that is not local,
// with its XUID, gamertag (by its member key), user index and flags.
void AddRemoteMembers(uint8_t* msg) {
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->instances[0];
  if (inst == nullptr || (inst->mode != 0 && inst->hosting == 0)) {
    return;
  }
  live::liveSessionGroup_s* group = &inst->group;
  uint8_t* entries = msg + kLobbyEntries;
  for (uint32_t index = 0; index < live::kGroupSlots; ++index) {
    const live::liveSessionUser_s* member = group->slots[index].member;
    if (member == nullptr || (member->properties & live::kUserInUse) == 0 || (member->properties & live::kUserLocal) != 0) {
      continue;
    }
    const uint32_t count = live::LoadMsgWord(msg + 1);
    if (count >= kLobbyEntriesMax) {
      break;
    }
    uint8_t* entry = entries + count * kLobbyEntrySize;
    live::StoreMsgWord(entry + kEntryMember, member->slot);
    const uint32_t key = live::liveSessionGroupGetSessionKeyFromIdAndSlot(group, member->id, 0);
    const live::liveSessionUser_s* named = live::GroupMember(live::GroupOf(live::liveSessionGetWorkspace()->instances[0]), key);
    live::StoreMsg64(entry, member->id);
    if (named != nullptr) {
      SetEntryName(entry, named->name);
    }
    entry[kEntryMark] = 0xFF;
    live::StoreMsgWord(entry + kEntryUser, member->valueA);
    live::StoreMsgWord(entry + kEntryRemote, 0);
    live::StoreMsgWord(entry + kEntryFlagA, member->properties & live::kUserTalker);
    const uint32_t local = member->properties & live::kUserLocal;
    live::StoreMsgWord(entry + kEntryFlagB, local);
    SetEntryKey(entry, member, local != 0);
    live::StoreMsgWord(msg + 1, live::LoadMsgWord(msg + 1) + 1);
  }
}

}  // namespace

// gameLiveSessionSendLobbyState(session) (name proposed): the lobby's state (message 58) sent to the session's host: its
// key, the session's invite word, the NAT type, and an entry for each local user in the lobby and each remote member
// of session 0. Returns what the send returns. Retail quirk: the entries are not bounded by the original's frame; past
// the sixth they run into its caller's. Natively the buffer holds eight; the message carries the first four.
uint32_t gameLiveSessionSendLobbyState(const gameLiveSession_s* session) {
  uint8_t msg[kLobbyEntries + kLobbyEntriesMax * kLobbyEntrySize] = {};
  const uint32_t key = session->key;
  live::liveSessionInst_s* inst = live::SessionInst(key);
  msg[0] = static_cast<uint8_t>(key);
  live::StoreMsgWord(msg + 1, 0);
  live::StoreMsgWord(msg + 5, session->invite);
  live::StoreMsgWord(msg + 9, static_cast<uint32_t>(live::liveSessionGetNatType()));
  AddLocalUsers(session, msg);
  AddRemoteMembers(msg);
  if (inst == nullptr) {
    return 0;
  }
  return live::liveMsgsOutboxSendEx(nullptr, session->key, live::kChannelVoiceAndData, kMsgLobbyState, 0, msg, nullptr, 0, &inst->hostAddress, 0, 1, 0, 0);
}
DETIP_NATIVE(sub_824D7EE0, gameLiveSessionSendLobbyState);

namespace {

// The setup kinds: 0 and 1 host a new session (System Link and Live), 2 joins one found by a search, 3 and 4 join one
// from an invite, each also setting the player stat of its kind.
constexpr uint32_t kSetupHostLink = 0;
constexpr uint32_t kSetupHostLive = 1;
constexpr uint32_t kSetupJoinSearch = 2;
constexpr uint32_t kSetupJoinInvite = 3;
constexpr uint32_t kSetupJoinInviteOther = 4;
constexpr uint32_t kStatHostLink = 9292;
constexpr uint32_t kStatHostLive = 9293;
constexpr uint32_t kStatJoin = 9294;
constexpr uint32_t kHostContextLink = 1798;
constexpr uint32_t kHostContextLive = 1838;
constexpr uint32_t kJoinPort = 46;
constexpr uint32_t kMsgsFlagSession1 = 0x2;

// A new session hosted: its instance made in the key's slot, the key added to the sessions list, the current session
// updated, and, when the user may start it and it can sync, the instance begun with the flags of its kind, the private
// and public slots (4 less the private ones) and the setup's last value.
void HostSession(gameLiveSession_s* session, uint32_t privateSlots, void* last) {
  const uint32_t kind = session->kind;
  uint32_t flags = 0;
  if (kind < 1) {
    flags = kHostContextLink;
  } else if (kind == 1) {
    flags = kHostContextLive;
  }
  const uint32_t key = session->key;
  live::liveSessionWorkspace_s* sessions = live::liveSessionGetWorkspace();
  Ptr<live::liveSessionInst_s>* slot = &sessions->instances[key];
  live::liveSessionInstCreate(slot, key, session->network);
  *static_cast<uint32_t*>(ds::dsList2Insert(&sessions->keys)) = key;
  live::liveSessionInstUpdateCurrent(0);
  live::liveSessionInst_s* inst = *slot;
  const uint32_t canStart = live::liveSessionInstCanStartSession(session->user, inst->network);
  if (static_cast<int32_t>(obj::objNetSyncCanSync(canStart)) >= 0) {
    live::liveSessionInstBegin(inst, 1, flags, 0, 4 - privateSlots, privateSlots, last);
  }
}

}  // namespace

// gameLiveSessionSetup(sessionKey, hostArgument, user, kind, value, privateSlots, last): the key's game session set up
// for kind (the default user when user is -1): its key, user, kind and values stored, its timers cleared, the kind's
// player stat set, then hosted (mode 1) or joined from a search or an invite (mode 2); its instance kept and told
// whether the game takes it, and session 1 flags the inbox's white noise. Retail quirk: the record keeps the key as
// given (101 for the current session), and a key with no session writes the record at guest address 0; natively
// nothing happens.
void gameLiveSessionSetup(uint32_t sessionKey, uint32_t hostArgument, uint32_t user, uint32_t kind, uint32_t value, uint32_t privateSlots, void* last) {
  gameLiveSession_s* session = SessionOf(live::ResolveKey(sessionKey) & 0xFF);
  if (session == nullptr) {
    return;
  }
  session->user = static_cast<int32_t>(user) == -1 ? static_cast<uint32_t>(live::liveUserGroupGetWorkspace()->defaultUser) : user;
  session->key = static_cast<uint8_t>(sessionKey);
  session->value = value;
  session->checkPending = 0;
  session->kind = kind;
  session->network = hostArgument;
  session->booted = 0;
  session->timerA = 0.0f;
  session->timerB = 0.0f;
  if (kind <= kSetupJoinInviteOther) {
    const uint32_t stat = kind == kSetupHostLink ? kStatHostLink : (kind == kSetupHostLive ? kStatHostLive : kStatJoin);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
    session->invite = kind == kSetupJoinInvite ? 1u : (kind == kSetupJoinInviteOther ? 2u : 0u);
    uint32_t mode = kGameLiveSessionStarting;
    switch (kind) {
      case kSetupHostLink:
      case kSetupHostLive:
        HostSession(session, privateSlots, last);
        mode = kGameLiveSessionJoining;
        break;
      case kSetupJoinSearch:
        live::liveSessionInstJoinFromSearch(session->network, session->key, value, kJoinPort, 0, 4, 0, last);
        break;
      case kSetupJoinInvite:
      case kSetupJoinInviteOther:
        live::liveSessionInstJoinFromInvite(session->network, session->key, session->user, kJoinPort, 0, 4, 0, last);
        session->invite = kind == kSetupJoinInvite ? 1u : 2u;
        break;
      default:
        break;
    }
    gameLiveSessionSetMode(session, mode);
  }
  const uint32_t key = session->key;
  live::liveSessionInst_s* inst = live::SessionInst(key);
  session->session = inst;
  if (inst != nullptr) {
    if (kind < 1) {
      inst->isMultiplayerGame = 0;
    } else if (kind < 5) {
      inst->isMultiplayerGame = 1;
    }
  }
  if (session->key == 1) {
    live::liveMsgsInboxGetWorkspace()->handleWhiteNoise |= kMsgsFlagSession1;
  }
}
DETIP_NATIVE(sub_824D6DC0, gameLiveSessionSetup);

namespace {

constexpr uint32_t kMsgPlayerRemoved = 128;
constexpr uint32_t kTextPlayerLeft = 383;
constexpr uint32_t kTextTable = 95;
constexpr uint32_t kTagArgLength = 17;
constexpr uint32_t kGameStateFull = 2;

// A local member removed: every scene's couch cursor (scenes 0 to 48) told to go, when the member held a slot of its
// own.
void RefreshCursors(uint32_t heldSlot) {
  if (heldSlot == 0) {
    return;
  }
  for (int32_t kind = 0; kind < kAppSceneKinds; ++kind) {
    app::appSceneUnit_s* unit = AppSceneOfId(kind);
    if (unit == nullptr) {
      continue;
    }
    cursor::cursorInst_s* cursor = CouchCursor(unit->scene);
    if (cursor != nullptr) {
      cursor->removeMe = 1;
    }
  }
}

// A remote member's player removed from the main scene: its cursor taken out (with the couch cursor's player's synced
// flag cleared) and its player deleted; in a full game the others are told who left.
void RemoveRemotePlayer(uint32_t memberKey, player::playerInst_s* player, const char16_t* name, uint32_t gameState) {
  app::appScene_s* scene = MainScene();
  cursor::cursorMain_s* cursors = scene != nullptr ? cursor::cursorMainGetWorkspace(scene) : nullptr;
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(memberKey));
  if (cursor != nullptr) {
    if (cursor->couch != 0) {
      player::playerInst_s* owner = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
      if (owner != nullptr) {
        owner->syncedFlag = 0;
      }
    }
    scene::sceneControlRemoveInst(reinterpret_cast<scene::sceneControlObjInst_s*>(cursor));
  }
  if (player != nullptr) {
    player::playerMainDelete(player);
  }
  if (gameState != kGameStateFull) {
    return;
  }
  ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(args, name, kTagArgLength);
  gameEventSendCharacterFromTableArgList(kTextPlayerLeft, kTextTable, nullptr, nullptr, nullptr, args, 1);
  ui::uiLocTextArgListRelease(args);
}

// The member's avatars taken out of every scene, from the top of the stack down: each with its member key and session
// key that is not in the delete list already.
void RemoveMemberAvatars(int32_t member, uint32_t sessionKey) {
  app::appSceneWorkspace_s* scenes = app::appSceneGetWorkspace();
  for (int32_t i = app::kAppSceneUnitCount - 1; i >= 0; --i) {
    app::appScene_s* scene = scenes->scenes[i].scene;
    if (scene == nullptr) {
      continue;
    }
    for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
      avatar::avatarInst_s* avatar = reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode));
      const obj::gameIdComplete_s& id = avatar->objectInstance._id.complete;
      if (static_cast<int8_t>(id.key) != member || sessionKey != id.save || avatar->deleteListNode.prevPtr != nullptr) {
        continue;
      }
      scene::meRecursiveRemove(avatar->tickTreeNode.childPtr, avatar);
      scene::meRemoveInst(avatar);
    }
  }
}

// The host's own member gone: unless the instance migrates its host, a competition runs or the shop is open, the
// session marked as booted, the main and couch cursors of the top garden scene kicked from any service whose slot they
// hold (session 0), and the local slot's service left.
void HostMemberGone(live::liveSessionInst_s* inst, uint32_t sessionKey) {
  if (inst->hostMigration.mode == 1 && live::liveSessionInstMigrateHost(inst) != 0) {
    return;
  }
  if (support::supportPinataCompetitionGetWorkspace()->joining != 0) {
    return;
  }
  app::appSceneUnit_s* shop = AppSceneOfId(kAppSceneShop);
  if (shop != nullptr && shop->scene != nullptr) {
    return;
  }
  gameLiveSession_s* session = SessionOf(live::ResolveKey(sessionKey) & 0xFF);
  if (session != nullptr) {
    session->booted = 1;
  }
  if (garden::gardenMainGetTopMostGardenScene() != nullptr && sessionKey == 0) {
    for (uint32_t which = 0; which < 2; ++which) {
      cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetTopMostGardenScene());
      const cursor::cursorInst_s* cursor = which == 0 ? cursors->main : cursors->couch;
      if (cursor == nullptr) {
        continue;
      }
      const int8_t slot = cursor->sessionKey;
      const support::supportPinataServiceWorkspace_s* services = support::supportPinataServiceGetWorkspace();
      for (uint32_t index = 0; index < 9; ++index) {
        if (static_cast<int8_t>(services->slotKeys[index]) != slot) {
          continue;
        }
        if (index != support::kServiceCount) {
          support::supportPinataServiceClientHandleBeingKickedFromShop(index, static_cast<uint8_t>(slot));
        }
        break;
      }
    }
  }
  const uint32_t localSlot = support::supportPinataService_meGetLocalSlot();
  if (localSlot != support::kServiceCount) {
    support::supportPinataService_meLeaveService(localSlot, 1, 0xFFFFFFFFu);
  }
}

}  // namespace

// meGameLiveSessionRemovePlayer(inst, memberKey, reason) (the live module's removePlayer callback): a member out of the
// session: every scene controller and scene told (message 128 with the member and session keys), the package loads it
// asked for freed; in session 0 its player let go of its key, the services and interactions told, and its cursors
// refreshed (a local member) or its cursor and player removed (a remote one); then its announcements forgotten, its
// avatars removed, the host's own member's departure handled, and a remote member's join record taken out of the
// avatar net sync. Retail quirk: without an instance the member is read at guest address 0 plus its offset; natively
// nothing happens.
void meGameLiveSessionRemovePlayer(live::liveSessionInst_s* inst, uint32_t memberKey, [[maybe_unused]] uint32_t reason) {
  if (inst == nullptr) {
    return;
  }
  const int32_t member = static_cast<int8_t>(memberKey);
  bool hostsMember = false;
  if (inst->mode != 0 && inst->hosting == 0) {
    hostsMember = member == inst->hostKey;
  }
  const uint32_t sessionKey = inst->key & 0xFF;
  const live::liveSessionUser_s* details = live::GroupMember(&inst->group, memberKey);
  if (details == nullptr) {
    return;
  }
  const char16_t* name = details->name;
  const uint32_t local = details->properties & live::kUserLocal;
  const uint32_t heldSlot = details->slot;
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgPlayerRemoved);
  msg.keyA = static_cast<uint8_t>(memberKey);
  msg.keyB = static_cast<uint8_t>(sessionKey);
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  SendToScenes(&msg.header);
  asset::assetDbPackageManagerNetSyncWorkspace_s* netSync = asset::assetDbPackageManagerGetNetSyncWorkspace();
  for (asset::assetDbPackageManagerLoadUnit_s& view : netSync->dynamicPackages) {
    uint64_t aid = 0;
    std::memcpy(&aid, view.aidHash, sizeof(aid));
    if (aid != 0 && static_cast<int8_t>(view.netSyncPlayer) == member) {
      asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&view);
    }
  }
  if (sessionKey == 0) {
    const uint32_t gameState = gameLiveSessionPropertiesGetJoinCode();
    player::playerInst_s* player = player::playerInstGetFromKey(memberKey);
    if (player != nullptr) {
      player->key = 0xFF;
    }
    if (inst->mode == 0 || inst->hosting != 0) {
      support::supportPinataServiceNetSyncUserLeft(memberKey);
    }
    support::supportPinataActorInteractionUserLeft(memberKey);
    if (local != 0) {
      RefreshCursors(heldSlot);
    } else {
      RemoveRemotePlayer(memberKey, player, name, gameState);
    }
  }
  gameLiveMainForgetMember(memberKey);
  RemoveMemberAvatars(member, sessionKey);
  if (hostsMember) {
    HostMemberGone(inst, sessionKey);
  }
  const live::liveSessionUser_s* now = live::GroupMember(&inst->group, memberKey);
  if (now != nullptr && (now->properties & live::kUserLocal) == 0) {
    avatar::avatarNetSyncRemoveScene(memberKey);
  }
}
DETIP_NATIVE(sub_824D7488, meGameLiveSessionRemovePlayer);

namespace {

// The online stats block (640 bytes, big endian words as the server takes them).
constexpr uint32_t kOnlineStatsVersion = 43947;  // 0xABAB
constexpr uint32_t kTutorialGardenerId = 9999;
constexpr uint32_t kTutorialMoney = 999999999;
constexpr uint32_t kRosettes = 841;
constexpr uint32_t kMvpLeaderboardRosettes = 3;
constexpr uint32_t kStatAllRosettesSeen = 9382;
constexpr uint32_t kEventAlertTable = 383;
constexpr uint32_t kEventAllRosettes = 244;
constexpr float kPercent = std::bit_cast<float>(0x3C23D70Au);  // 0x820E62A4, 0.01
constexpr int32_t kSurfaceKind = 23;

struct StatField {
  uint32_t stat;
  uint32_t offset;
};

constexpr StatField kGardenStats[] = {{9135, 12}, {9177, 16}, {9225, 20}};
constexpr StatField kVisitorStats[] = {{9301, 80}, {9302, 84}, {9305, 88}, {9306, 92}, {9303, 96}, {9304, 100}, {9254, 104}};
constexpr StatField kAnimalStats[] = {{9247, 116}, {9248, 120}, {9250, 124}, {9251, 128}, {9252, 132}, {9253, 136}, {9270, 140}, {9271, 144}, {9273, 148}, {9322, 152}, {9323, 156}, {9307, 160}, {9308, 164}, {9307, 168}, {9308, 172}};
constexpr StatField kMoneyStats[] = {{9315, 184}, {9316, 188}, {9318, 204}};
constexpr StatField kRecordStats[] = {
    {9320, 212}, {9321, 216}, {9324, 220}, {9351, 224}, {9352, 228}, {9353, 232}, {9354, 236}, {9355, 240}, {9356, 244}, {9357, 248}, {9358, 252}, {9359, 256}, {9360, 260},
    {9361, 264}, {9362, 268}, {9363, 272}, {9364, 276}, {9366, 280}, {9365, 284}, {9367, 288}, {9272, 292}, {9311, 296}, {9312, 300}, {9239, 304}, {9240, 308}, {9241, 312},
    {9242, 316}, {9053, 336}, {9264, 340}, {9265, 344}, {9262, 348}, {9263, 352}, {9277, 320}, {9278, 324}, {9279, 328}, {9280, 332}, {9243, 356}, {9244, 360}, {9245, 364},
    {9246, 368}, {9347, 372}, {9348, 376}, {9349, 380}, {9350, 384}, {9258, 388}, {9259, 392}, {9260, 396}, {9261, 400}, {9256, 404}, {9255, 408}, {9257, 412}, {9368, 416},
    {9369, 420}, {9370, 424}, {9371, 428}, {9372, 432}, {9373, 436}, {9374, 440}, {9375, 444}, {9376, 448}, {9377, 452}, {9266, 456}, {9267, 460}, {9268, 464}, {9269, 468},
    {9274, 472}, {9275, 476}, {9276, 480}, {9300, 484}, {9230, 488}, {9281, 492}, {9282, 496}, {9283, 500}, {9284, 504}, {9285, 508}, {9286, 512}, {9287, 516}, {9288, 520},
    {9289, 524}, {9290, 528}, {9291, 532}};
constexpr StatField kCompetitionStats[] = {{9292, 584}, {9293, 588}, {9294, 592}, {9295, 596}, {9296, 600}, {9297, 604}, {9298, 608}, {9210, 612}, {9211, 616}};
constexpr StatField kLastStats[] = {{9249, 624}, {9325, 628}, {9326, 632}, {9327, 636}};

// The alert's callback, meGameProfileSetStatSaved (retail hands the game profile's function itself to the alert).
void StatSaved([[maybe_unused]] void* context, [[maybe_unused]] uint32_t result, [[maybe_unused]] uint32_t value) {
  meGameProfileSetStatSaved();
}

uint32_t QueryStat(uint32_t stat, player::playerInst_s* player) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player);
}

template <size_t N>
void CopyStats(uint8_t* data, player::playerInst_s* player, const StatField (&fields)[N]) {
  for (const StatField& field : fields) {
    StoreBig32(data + field.offset, QueryStat(field.stat, player));
  }
}

// A stat kept in hundredths, stored as a float (its unsigned value converted, times 0.01).
void CopyPercentStat(uint8_t* data, player::playerInst_s* player, uint32_t stat, uint32_t offset) {
  live::StoreBeFloat(data + offset, static_cast<float>(QueryStat(stat, player)) * kPercent);
}

// A played time split into days, hours and minutes at data + offset (three floats); the seconds left are dropped.
void SplitPlayedTime(uint8_t* data, uint32_t offset, float seconds) {
  float days = 0.0f;
  float hours = 0.0f;
  float minutes = 0.0f;
  float left = 0.0f;
  player::meSplitPlayedTime(seconds, &days, &hours, &minutes, &left);
  live::StoreBeFloat(data + offset, days);
  live::StoreBeFloat(data + offset + 4, hours);
  live::StoreBeFloat(data + offset + 8, minutes);
}

// The garden's diggable surface for its coverage, or null. Retail quirk: without an active scene the cursors are read
// at guest address 18944; natively there is none.
diggablesurface::diggablesurfaceInst_s* GardenSurface() {
  app::appScene_s* scene = live::ActiveScene();
  if (scene == nullptr) {
    return nullptr;
  }
  avatar::avatarInst_s* background = scene::sceneMainGetDiggableSurfaceAvatar(scene);
  if (background == nullptr || static_cast<int32_t>(background->objectInstance.defId) != kSurfaceKind) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The value (or, with tag, the tag) of the first entry of an MVP list, or none when it is empty.
uint32_t FirstMvpValue(const player::playerMVPList_s& list, bool tag, uint32_t none) {
  if (list.entries.top == list.entries.base) {
    return none;
  }
  const player::playerMVPEntry_s* first = reinterpret_cast<const player::playerMVPEntry_s*>(static_cast<uint8_t*>(list.entries.base));
  return tag ? static_cast<uint32_t>(first->tag) : static_cast<uint32_t>(first->data.intValue);
}

}  // namespace

// gameProfileBuildOnlineStatsData(data): the local player's online stats block (640 bytes, big endian) filled for the
// profile's Live stats: its level and credits (fixed for the tutorial's just for fun game), the played time, the
// rosettes still to win (counted from the awards without a rosette; outside a just for fun game they update the MVP
// value on the host and, once all are won, tell the player once), the MVP values, the garden's dig coverage and a long
// run of player stats, some kept in hundredths and some as played times.
void gameProfileBuildOnlineStatsData(uint8_t* data) {
  player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  player::playerInst_s* player = players->localPlayer;
  player::playerMVPInst_s* mvp = static_cast<player::profileInst_s*>(player->profile)->mvp;
  diggablesurface::diggablesurfaceInst_s* surface = GardenSurface();
  const bool tutorialGame = players->justForFunFlag != 0 && players->tutorialPlayer == player;
  StoreBig32(data, kOnlineStatsVersion);
  StoreBig32(data + 4, tutorialGame ? kTutorialGardenerId : player->level);
  StoreBig32(data + 8, tutorialGame ? kTutorialMoney : player->credits);
  CopyStats(data, player, kGardenStats);
  SplitPlayedTime(data, 24, player->time.playedPinataSecs);
  uint32_t missing = 0;
  const award::awardManager_s* awards = player->awMan;
  for (const ds::dsLinkedListNode_s* node = awards->awardListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    const award::awardInst_s* award = reinterpret_cast<const award::awardInst_s*>(node);
    const award::awardCategory_Insert_Structure_s* texture = award::awardCategoryGetRosetteTexture(reinterpret_cast<const char*>(&award->id));
    int32_t rosette = 0;
    if (texture != nullptr) {
      rosette = static_cast<int32_t>(texture->rosette);
    }
    if (rosette == 0) {
      ++missing;
    }
  }
  const uint32_t won = kRosettes - missing;
  StoreBig32(data + 40, missing);
  StoreBig32(data + 36, won);
  if (players->justForFunFlag == 0) {
    if (live::liveSessionInstIsClient(0) == 0) {
      player::mePlayerMVPValueChanged(mvp, kMvpLeaderboardRosettes, static_cast<int32_t>(won), nullptr);
    }
    if (missing == 0 && QueryStat(kStatAllRosettesSeen, player) == 0) {
      gameEventSendCharacterFromTableWithArgs(kEventAlertTable, kEventAllRosettes, 0, nullptr, 0, 1, StatSaved, nullptr, 0, 0xFFFFFFFFu);
    }
  }
  StoreBig32(data + 44, FirstMvpValue(mvp->lists[1], false, 0));
  float coverage[8] = {};
  diggablesurface::diggablesurfaceInstGetCoverageStats(surface, &coverage[0], &coverage[1], &coverage[2], &coverage[3], &coverage[4], &coverage[5], &coverage[6], &coverage[7]);
  for (uint32_t i = 0; i < 8; ++i) {
    live::StoreBeFloat(data + 48 + i * 4, coverage[i]);
  }
  CopyStats(data, player, kVisitorStats);
  StoreBig32(data + 108, FirstMvpValue(mvp->lists[2], false, 0));
  StoreBig32(data + 112, FirstMvpValue(mvp->lists[2], true, 1));
  CopyStats(data, player, kAnimalStats);
  CopyPercentStat(data, player, 9313, 176);
  CopyPercentStat(data, player, 9314, 180);
  CopyStats(data, player, kMoneyStats);
  SplitPlayedTime(data, 192, static_cast<float>(QueryStat(9317, player)));
  CopyPercentStat(data, player, 9319, 208);
  CopyStats(data, player, kRecordStats);
  const float playedTimes[] = {player->time.playedRealSecsOnline, player->time.playedRealSecsOnlineFullGarden, player->time.playedRealSecsCouchSocial, player->time.playedRealSecsLongestSessionOnline};
  const uint32_t playedOffsets[] = {536, 548, 560, 572};
  for (uint32_t i = 0; i < 4; ++i) {
    SplitPlayedTime(data, playedOffsets[i], playedTimes[i]);
  }
  CopyStats(data, player, kCompetitionStats);
  CopyPercentStat(data, player, 9299, 620);
  CopyStats(data, player, kLastStats);
}
DETIP_NATIVE(sub_824D84F0, gameProfileBuildOnlineStatsData);

}  // namespace detip::native::game
