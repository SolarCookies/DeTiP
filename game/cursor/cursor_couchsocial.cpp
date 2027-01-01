// cursor_couchsocial, native: a second player joining the garden on the same console (couch social): whether the game
// button press may start it, and the second cursor given a place (a session member that already has a local guest's
// cursor, or the player added to the running session; the host asked when the session is closed). Both answer with the
// couch social HRESULTs the xui system turns into messages (stage 1 game/cursor/cursor_couchsocial.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_cookiecutter_pending.h"
#include "game/cursor/cursor_couchsocial.h"
#include "game/cursor/cursor_support.h"
#include "game/garden/garden.h"
#include "game/live/live.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/ui/ui_xui/ui_xui_pinata_types.h"
#include "platform/platform_log.h"

namespace detip::native::cursor {

namespace {

// The press that starts couch social: the pad's start button, pressed.
constexpr uint16_t kJoinButton = 22548;  // VK_PAD_START
constexpr uint16_t kKeystrokeDown = 1;

// The least time between two joins being started.
constexpr float kJoinInterval = 0.001f;  // 0x8204A4A0

// The can do set's counts the start reads: couch social on (+20), forced (+72) and busy (+168).
constexpr uint32_t kCanDoCouch = 20;
constexpr uint32_t kCanDoForced = 72;
constexpr uint32_t kCanDoBusy = 168;

int32_t CanDo(uint32_t offset) {
  return *ui::uiGameCanDoGetCount(ui::uiGameCanDoGetCurrentSet(), offset);
}

// The app scene units and the type of the game screen's.
constexpr uint32_t kSceneUnits = 5;
constexpr int32_t kSceneTypeGameScreen = 20;

// A second player's join refused, logged with the code (native only): on the console the Start press just does nothing.
int32_t Refused(const ui::uiXuiKeystroke_s* press, int32_t why) {
  if (press->userIndex != ui::uiSystemInstGetUserIndex()) {
    platform::LogInfo("cursor: the second player's join from pad {} is refused: 0x{:08X}", press->userIndex, static_cast<uint32_t>(why));
  }
  return why;
}

}  // namespace

// cursorCouchSocialCanStart(system, press) (name proposed): 0 when the game button press may start couch social, else
// why not: not the join button, a second cursor pending, too soon after the last one, visiting a garden, the cursor
// (and the one it follows) not ready while couch social is on but not forced, the game busy or a cutscene allocated, a
// game screen up, or a menu open.
int32_t cursorCouchSocialCanStart(ui::uiXuiSystem_s* system, const ui::uiXuiKeystroke_s* press) {
  if ((press->flags & kKeystrokeDown) == 0 || press->virtualKey != kJoinButton) {
    return kCouchSocialNotTheJoinButton;
  }
  if (ui::uiXuiGetSecondCursorPending() != 0) {
    return Refused(press, kCouchSocialSecondCursorPending);
  }
  if (ui::uiXuiSystemGetJoinTimer(system) > kJoinInterval) {
    return Refused(press, kCouchSocialTooSoon);
  }
  if (player::playerGetWorkspace()->tutorialFlag != 0) {
    return Refused(press, kCouchSocialVisiting);
  }
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  cursorInst_s* cursor = nullptr;
  if (scene != nullptr && util::SceneCursors(scene) != nullptr) {
    cursor = util::SceneCursors(scene)->main;
  }
  if (CanDo(kCanDoCouch) > 0 && !(CanDo(kCanDoForced) > 0) && cursor != nullptr) {
    cursorInst_s* followed = cursorInstGetPartnerCursor(cursor);
    const int32_t ready = cursor->locks.busy;
    if (followed == nullptr ? ready == 0 : (ready == 0 && followed->locks.busy == 0)) {
      return Refused(press, kCouchSocialCursorNotReady);
    }
  }
  if (CanDo(kCanDoBusy) > 0 || app::appGetAllocatedCutscenes() != 0) {
    return Refused(press, kCouchSocialSetsBusy);
  }
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitState(unit) == 0 && app::appSceneWorkspaceGetUnitType(unit) == kSceneTypeGameScreen) {
      return Refused(press, kCouchSocialGameScreenUp);
    }
  }
  if (ui::uiXuiSystemIsMenuOpen(system) != 0) {
    return Refused(press, kCouchSocialMenuOpen);
  }
  return 0;
}
DETIP_NATIVE(sub_82647448, cursorCouchSocialCanStart);

namespace {

// The running session's key; a join needs it to be the current one too.
constexpr uint32_t kRunningSession = 0;

// The current session's states a join may go ahead in (in the lobby or playing).
constexpr int32_t kLiveStateLobby = 3;
constexpr int32_t kLiveStatePlaying = 4;

// The members whose local guests are looked at, and the flags of a member's user: connected, a local guest.
constexpr int32_t kGuestMembers = 4;
constexpr uint32_t kUserConnected = 1;
constexpr uint32_t kUserLocalGuest = 2;

// The free places a session needs before its members are looked at for a guest.
constexpr int32_t kPlacesForGuest = 2;

// The live session kinds: 1 and from 3 on take the public places as they are.
constexpr uint32_t kLiveKindOpen = 1;
constexpr uint32_t kLiveKindFirstOther = 3;

// A member's user that is connected, or null.
live::liveSessionUser_s* ConnectedUser(live::liveSessionGroup_s* members, int32_t member) {
  live::liveSessionUser_s* user = live::liveSessionGroupGetUser(members, member);
  if (user == nullptr || (*live::liveSessionUserGetFlags(user) & kUserConnected) == 0) {
    return nullptr;
  }
  return user;
}

}  // namespace

// cursorCouchSocialCreateSecondCursor(system, press, scene, slot) (name proposed): the second player's cursor given a
// place: a member of the session's first four whose user is a set up local guest (slot set to it), else with no
// session or an open one the user added to the session (slot set to the add's result); when the session is closed the
// host is asked. Returns 0, or why not.
int32_t cursorCouchSocialCreateSecondCursor([[maybe_unused]] ui::uiXuiSystem_s* system, const ui::uiXuiKeystroke_s* press, app::appScene_s* scene, uint8_t* slot) {
  *slot = kCouchSocialNoSlot;
  if (ui::uiGameCanDoCreateSecondCursor() == 0) {
    return Refused(press, kCouchSocialJoinNotAllowed);
  }
  const int32_t allowed = cursorCouchSocialCanJoin(scene, 0);
  if (allowed < 0) {
    return Refused(press, allowed);
  }
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(kRunningSession);
  if (session != nullptr) {
    live::liveSessionInst_s* current = live::liveSessionsGetCurrentGroup();
    if (current == nullptr) {
      return Refused(press, kCouchSocialNoLiveSession);
    }
    const int32_t liveState = live::liveSessionInstGetState(current);
    if ((liveState != kLiveStatePlaying && liveState != kLiveStateLobby) || live::liveSessionInstGetKey(current) != 0) {
      return Refused(press, kCouchSocialNoLiveSession);
    }
    live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
    if (static_cast<int32_t>(live::liveSessionInstGetPlaces(session) - live::liveSessionInstGetPlacesUsed(session)) >= kPlacesForGuest) {
      *slot = kCouchSocialNoSlot;
      for (int32_t index = 0; index < kGuestMembers; ++index) {
        // The original reads the member's user a second time through the session for the guest test.
        if (ConnectedUser(members, index) != nullptr) {
          live::liveSessionUser_s* guest = live::liveSessionGroupGetUser(members, index);
          if ((*live::liveSessionUserGetFlags(guest) & kUserLocalGuest) != 0 && live::liveSessionUserGetSetUp(guest) != 0) {
            *slot = static_cast<uint8_t>(index);
            return 0;
          }
        }
        if (*slot != kCouchSocialNoSlot) {
          break;
        }
      }
    }
    const uint32_t joinable = live::liveSessionInstGetWord492(session);
    if (joinable != 0) {
      bool checkBoth = true;
      if (live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
        const uint32_t kind = game::gameLiveSessionGetKind(game::gameLiveSessionGet(0));
        if (kind >= kLiveKindFirstOther) {
          checkBoth = false;
        } else if (kind != kLiveKindOpen) {
          if (live::liveSessionInstGetPublicPlaces(session) == 0) {
            return Refused(press, kCouchSocialSessionClosed);
          }
          checkBoth = false;
        }
      }
      if (checkBoth && live::liveSessionInstGetPublicPlaces(session) == 0 && live::liveSessionInstGetPrivatePlaces(session) == 0) {
        return Refused(press, kCouchSocialSessionClosed);
      }
    }
    if (live::liveSessionInstGetState(session) != 0 && joinable != 0 && live::liveSessionInstGetIsHost(session) == 0) {
      const int32_t host = static_cast<int8_t>(live::liveSessionInstGetOwnMember(session));
      if (ConnectedUser(members, host) == nullptr) {
        return Refused(press, kCouchSocialHostGone);
      }
      cursorCouchSocialAskHost(press->userIndex);
      return kCouchSocialAskedHost;
    }
  }
  *slot = static_cast<uint8_t>(cursorCouchSocialAddToSession(press->userIndex));
  return 0;
}
DETIP_NATIVE(sub_82647658, cursorCouchSocialCreateSecondCursor);

}  // namespace detip::native::cursor
