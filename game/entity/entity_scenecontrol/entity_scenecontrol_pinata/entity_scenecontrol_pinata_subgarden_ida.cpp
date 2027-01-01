// entity_scenecontrol_pinata_subgarden_ida, native: the sub garden controller's message handler (retail 0x8240D358,
// never decompiled in stage 1 game/entity/entity_scenecontrol/entity_scenecontrol_pinata/
// entity_scenecontrol_pinata_subgarden.cpp, so converted straight from the IDB): the boxes and users that come and go,
// the scene's begin and end (the garden clocks kept in step, the traps, the can do set of a sub garden), leaving, and
// the avatars and traps that arrive; every message then goes on to the scene controller's own handler.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden_ida.h"

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/app/app_trap_areas.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_subgarden.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_tinker.h"
#include "game/game_event/game_event_send.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/traps_manager/traps_manager.h"
#include "game/ui/ui_loctext.h"

namespace detip::native::ui {

// The ui system's signed in user (MeUiSystemInst +44, 0x83DBD4EC). (As in the crate's pending header.)
uint32_t uiSystemInstGetUserIndex();

}  // namespace detip::native::ui

namespace detip::native::entity::scenecontrol {

namespace {

using Inst = entitySceneControlPinataSubGardenInst_s;

// The messages the sub garden answers (objMsg_e, retail numbering).
constexpr uint32_t kMsgBoxLeft = 131;
constexpr uint32_t kMsgLeaveAsked = 135;
constexpr uint32_t kMsgLiveError = 138;
constexpr uint32_t kMsgUserLeft = 139;
constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgSceneBegin = 163;
constexpr uint32_t kMsgSceneEnd = 167;
constexpr uint32_t kMsgRestored = 173;
constexpr uint32_t kMsgSignedOut = 245;
constexpr uint32_t kMsgUsersChanged = 246;
constexpr uint32_t kMsgLeaveNow = 251;
constexpr uint32_t kMsgLeaveNowToo = 252;
constexpr uint32_t kMsgAvatarRemoved316 = 316;
constexpr uint32_t kMsgAvatarRemoved317 = 317;
constexpr uint32_t kMsgTrapAdded = 684;
constexpr uint32_t kMsgCursorReturn = 714;

// The session state of a client (1), and the session the users' changes are watched in (1).
constexpr uint8_t kSessionStateClient = 1;
constexpr uint32_t kWatchedSession = 1;

// The character lines: the gift shop owner (383) asks to leave (247 when hosting, 243 otherwise); the sub garden's
// helper (173) says a user left (249) or another user is busy (250).
constexpr uint32_t kCharacterLeave = 383;
constexpr uint32_t kLineLeaveHosting = 247;
constexpr uint32_t kLineLeave = 243;
constexpr uint32_t kCharacterUsers = 173;
constexpr uint32_t kLineUserLeft = 249;
constexpr uint32_t kLineUserBusy = 250;
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kUserNameLength = 16;

// The gift services a box's key may hold in a sub garden (10 in Pinarctic, 11 in Dessert Desert), and Pinarctic's scene
// id.
constexpr uint32_t kFirstGiftService = 10;
constexpr uint32_t kGiftServices = 12;
constexpr int32_t kSceneIdPinarctic = 33;
constexpr int32_t kSceneIdNone = 29;
constexpr int32_t kSceneIdGarden = 1;

// The can do set of a sub garden (1) and the counter its scene holds (byte offset 0x14).
constexpr int32_t kCanDoSetSubGarden = 1;
constexpr uint32_t kCanDoSubGarden = 0x14;
constexpr uint32_t kCanDoTotal = 0xF4;  // the set's hold count (ui_game_types.h)

// A day in seconds and its reciprocal (0x821611B0, 0x82161198): a garden clock is copied through both.
constexpr float kDaySeconds = std::bit_cast<float>(0x47A8C000u);  // 86400
constexpr float kPerDay = std::bit_cast<float>(0x37422E45u);      // 1 / 86400

// The payloads the handler reads.
struct BoxMsg {
  obj::objMsg_s header;
  uint8_t unknown_04[13];
  uint8_t key;  // +17
};

struct FlagMsg {
  obj::objMsg_s header;
  uint32_t value;    // +4
  uint32_t handled;  // +8
  uint32_t said;     // +12
};

struct UsersMsg {
  obj::objMsg_s header;
  uint32_t left;      // +4 a bit per user who left
  uint32_t busy;      // +8 a bit per user who is busy
  uint32_t said;      // +12
  uint8_t keys[4];    // +16 each user's key
};

struct AvatarMsg {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// The unit of the app's scene table that holds the main garden (id 1), null when none does.
app::appSceneUnit_s* MainGardenUnit() {
  app::appSceneWorkspace_s* const scenes = app::appSceneGetWorkspace();
  for (app::appSceneUnit_s& unit : scenes->scenes) {
    if (unit.id == kSceneIdGarden) {
      return &unit;
    }
  }
  return nullptr;
}

// A scene's garden clock.
pinata::pinataClockState_s* ClockOf(const app::appScene_s* scene) {
  return scene::scenePinataGetGardenMain(app::appSceneGetPinata(scene))->time;
}

// The time of day of one garden's clock put in another's (through a day's fraction, as the original does).
void CopyClock(const app::appScene_s* from, const app::appScene_s* to) {
  ClockOf(to)->time = ClockOf(from)->time * kPerDay * kDaySeconds;
}

// The session key of the ui's signed in user, -1 when the user's slot holds nobody.
uint32_t LocalUserKey() {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) != 0) {
    return live::liveUserGroupGetSessionKey(user, 0);
  }
  return kNone;
}

// The gift service the box with key holds (10 or 11) left, and the sub garden's cursors set up already.
void LeaveGiftService(Inst* inst, uint8_t key) {
  inst->cursorSetUp = 1;
  const uint8_t* const keys = support::supportPinataServiceGetWorkspace()->slotKeys;
  for (uint32_t service = kFirstGiftService; service < kGiftServices; ++service) {
    if (keys[service] == key) {
      support::supportPinataService_meLeaveService(service, 0, key);
      return;
    }
  }
}

// The leave callback as a character line's pip calls it.
void LeaveCallback(void* context, uint32_t unused, uint32_t cancelled) {
  entitySceneControlPinataSubGarden_meLeaveCallback(static_cast<scene::sceneControlObjInst_s*>(context), unused, cancelled);
}

// The helper's line about a user, the user's name as its argument.
void SayUserLine(uint32_t line, uint32_t user) {
  ui::uiLocTextArgList_s* const args = ui::uiLocTextArgListInit();
  ui::uiLocTextArgListAddTextArg(args, live::liveUserGroupGetUserName(user), kUserNameLength);
  game::gameEventSendCharacterFromTableEx(kCharacterUsers, line, kNone, nullptr, nullptr, nullptr, nullptr, nullptr, args, 0, 0, 0, 1, kNone, 0, kNone);
  ui::uiLocTextArgListRelease(args);
}

// The traps tick again (the traps manager's mode, 0x83D1DFB4, written only when it is not 1).
void SetTrapsTicking() {
  traps::trapsManagerWorkspace_s* const traps = traps::trapsManagerGetWorkspace();
  if (traps->mode != 1) {
    traps->mode = 1;
  }
}

// The scene begins: the sub garden's clock set from the main garden's, its cursor still to set up, the traps made
// again and ticking, and the sub garden's can do set made current with its hold counted.
void SceneBegin(Inst* inst) {
  app::appSceneUnit_s* const main = MainGardenUnit();
  // The original reads the main garden through a null scene when no unit holds it.
  CopyClock(main != nullptr ? main->scene.get() : nullptr, inst->base.scene);
  inst->setUpCursor = 1;
  traps::trapsManagerReCreateTrapsInScene(inst->base.scene);
  SetTrapsTicking();
  int32_t& current = ui::uiGameCanDoSetCurrent();
  if (current == kCanDoSetSubGarden) {
    return;
  }
  current = kCanDoSetSubGarden;
  ui::uiGameClearCanDoSet(1);
  if (static_cast<uint32_t>(current) > 1) {
    return;
  }
  ++ui::uiGameCanDoCount(static_cast<uint32_t>(current), kCanDoSubGarden);
  ++ui::uiGameCanDoCount(static_cast<uint32_t>(current), kCanDoTotal);
}

// The scene ends: the traps told, the main garden's clock set from the sub garden's, the main garden's cursor put
// back, the gift service of this scene (10 for scene 33 and one like it, 11 otherwise) left by the local user, and the garden's can do
// set made current again.
void SceneEnd(Inst* inst) {
  traps::trapsManagerSceneEnded(inst->base.scene);
  app::appSceneUnit_s* const main = MainGardenUnit();
  if (main != nullptr && main->scene != nullptr) {
    CopyClock(inst->base.scene, main->scene);
  }
  entitySceneControlPinataSubGarden_meRestoreMainGardenCursor(inst);
  const uint32_t key = LocalUserKey();
  int32_t sceneId = kSceneIdNone;
  if (inst->base.scene != nullptr) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (unit.scene == inst->base.scene) {
        sceneId = unit.id;
        break;
      }
    }
  }
  support::supportPinataServiceLeavingShop(app::TrapAreaLike(sceneId) == kSceneIdPinarctic ? kFirstGiftService : kFirstGiftService + 1, key, 0);
  int32_t& current = ui::uiGameCanDoSetCurrent();
  if (current != 0) {
    current = 0;
    ui::uiGameClearCanDoSet(1);
  }
}

// The users changed: a local user who left leaves the gift service its key holds; otherwise, when nothing in the
// session watches it and the cursors are not set up yet, the helper says the first busy user is busy.
void UsersChanged(Inst* inst, UsersMsg* msg) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (((1u << user) & msg->left) != 0) {
    LeaveGiftService(inst, msg->keys[user]);
    msg->said = 1;
    return;
  }
  if (live::liveSessionInstIsActive(kWatchedSession) != 0 || inst->cursorSetUp != 0 || msg->said != 0) {
    return;
  }
  for (uint32_t busy = 0; busy < 4; ++busy) {
    if (((1u << busy) & msg->busy) == 0) {
      continue;
    }
    if (live::liveUserGroupIsUserSet(busy) != 0) {
      SayUserLine(kLineUserBusy, busy);
      msg->said = 1;
    }
    return;
  }
}

}  // namespace

// entitySceneControlPinataSubGarden_meInstMessage(inst, msg): the sub garden's messages (see the helpers above), each
// then handed to the scene controller's own handler.
void entitySceneControlPinataSubGarden_meInstMessage(entitySceneControlPinataSubGardenInst_s* inst, obj::objMsg_s* msg) {
  switch (msg->id) {
    case kMsgBoxLeft: {
      auto* const box = reinterpret_cast<BoxMsg*>(msg);
      support::supportPinataShop_meClearPlayersList(inst->base.scene, box->key);
      if (support::supportPinataCompetitionIsRunning() == 0) {
        LeaveGiftService(inst, box->key);
        reinterpret_cast<FlagMsg*>(msg)->handled = 1;
      }
      break;
    }
    case kMsgLeaveAsked: {
      auto* const ask = reinterpret_cast<FlagMsg*>(msg);
      if (ask->handled != 0 || live::liveSessionGetCurrentState() == kSessionStateClient) {
        break;
      }
      const bool hosting = static_cast<uint8_t>(ask->value) == 1 && live::liveSessionInstIsHosting(0) != 0;
      game::gameEventSendCharacterFromTableWithArgs(kCharacterLeave, hosting ? kLineLeaveHosting : kLineLeave, 0, nullptr, 0, 1, LeaveCallback, inst, 0, kNone);
      ask->said = 1;
      ask->handled = 1;
      break;
    }
    case kMsgLiveError:
      support::supportPinataMsg_meShowLiveError(msg, nullptr, nullptr, nullptr, nullptr, nullptr);
      break;
    case kMsgUserLeft: {
      auto* const left = reinterpret_cast<FlagMsg*>(msg);
      if (left->handled != 0 || live::liveUserGroupIsUserSet(left->value) == 0) {
        break;
      }
      SayUserLine(kLineUserLeft, left->value);
      left->handled = 1;
      break;
    }
    case kMsgAvatarRemoved:
    case kMsgAvatarRemoved316:
    case kMsgAvatarRemoved317:
      entitySceneControlPinataSubGarden_meYoinkAvatar(reinterpret_cast<AvatarMsg*>(msg)->avatar);
      break;
    case kMsgSceneBegin:
      SceneBegin(inst);
      break;
    case kMsgSceneEnd:
      SceneEnd(inst);
      break;
    case kMsgRestored:
      SetTrapsTicking();
      break;
    case kMsgSignedOut: {
      auto* const signedOut = reinterpret_cast<FlagMsg*>(msg);
      if (signedOut->value != 0) {
        LeaveGiftService(inst, static_cast<uint8_t>(LocalUserKey()));
        signedOut->handled = 1;
      }
      break;
    }
    case kMsgUsersChanged:
      UsersChanged(inst, reinterpret_cast<UsersMsg*>(msg));
      break;
    case kMsgLeaveNow:
    case kMsgLeaveNowToo: {
      auto* const leave = reinterpret_cast<FlagMsg*>(msg);
      if (leave->value == 0 && live::liveSessionGetCurrentState() != kSessionStateClient) {
        entitySceneControlPinataSubGarden_meLeave(&inst->base);
        leave->value = 1;
      }
      break;
    }
    case kMsgTrapAdded:
      traps::trapsManagerAddTrap(reinterpret_cast<AvatarMsg*>(msg)->avatar);
      break;
    case kMsgCursorReturn:
      if (reinterpret_cast<FlagMsg*>(msg)->value == 0) {
        entitySceneControlPinataSubGarden_meSetMainGardenCursorReturnState(inst);
      }
      break;
    default:
      break;
  }
  scene::_sceneControlObjMessageHandler(&inst->base, msg);
}
DETIP_NATIVE(sub_8240D358, entitySceneControlPinataSubGarden_meInstMessage);

}  // namespace detip::native::entity::scenecontrol
