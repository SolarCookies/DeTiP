// game_live_main, native: the game's side of the live module (stage 1 game/game_live/game_live_main.cpp): its tick (the
// live module, the game sessions and the invites), the fixed message sizes of the game's ids, the session searches it
// starts (Live and system link, with their contexts and properties), the wait for joining players (a list of their
// announcements, messages 53 to 55, kept in step between the boxes, with a waiting screen while any is still to
// arrive), the session properties' state machine, and gameLiveMainInit, which sets the live module up with the game's
// callbacks and initialises every network module of the game.

#include <array>
#include <bit>
#include <cstring>

#include <type_traits>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/action/action_netsync.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_netsync.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate/entity_scenecontrol_pinata_mate_netsync.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/game/game.h"
#include "game/game_event/game_event_send.h"
#include "game/game_live/game_live.h"
#include "game/game_live/game_live_pending.h"
#include "game/game_live/game_live_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"
#include "game/obj/obj.h"
#include "game/net/net_sync/net_sync_bif_parts.h"
#include "game/pinatajuice/pinatajuice_netsync.h"
#include "game/player/player.h"
#include "game/scene/scene_pinata_types.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::game {

namespace {

// The fixed sizes of the game's message ids 52 to 487, in bits (the guest's words at 0x820E6628, by id less 52): the
// ids with a size, every other one 0. Natively 105, the host's garden for a joining box, is 128 bits (the guest's 96):
// the host garden's budget type follows its three words.
constexpr uint32_t kFirstGameMsg = 52;
constexpr uint32_t kMsgIdLimit = 488;
struct GameMsgSizeEntry {
  uint16_t id;
  uint16_t bits;
};
constexpr GameMsgSizeEntry kGameMsgSizeEntries[] = {
    {53, 64}, {54, 64}, {55, 64}, {58, 3720}, {59, 7408}, {61, 144}, {62, 944}, {70, 32}, {87, 248}, {89, 104}, {90, 360}, {91, 104}, {96, 320},
    {97, 32}, {105, 128}, {107, 32}, {109, 96}, {111, 32}, {128, 32}, {129, 32}, {315, 40}, {316, 32}, {317, 40}, {318, 40}, {319, 40}, {320, 8},
    {321, 88}, {345, 32}, {407, 8}, {408, 40}, {409, 72}, {410, 2856}, {411, 8}, {413, 2392}, {414, 32}, {415, 160}, {421, 40}, {425, 192},
    {428, 704}, {432, 40}, {438, 384}, {439, 8}, {440, 488}, {441, 360}, {442, 552}, {443, 72}, {444, 104}, {445, 96}, {446, 256}, {447, 32},
    {448, 64}, {449, 32}, {450, 32}, {451, 96}, {452, 160}, {454, 64}, {455, 160}, {458, 40}, {459, 96}, {462, 16}, {464, 16}, {469, 64}};
constexpr std::array<uint32_t, kMsgIdLimit - kFirstGameMsg> kGameMsgSizes = [] {
  std::array<uint32_t, kMsgIdLimit - kFirstGameMsg> sizes{};
  for (const GameMsgSizeEntry& entry : kGameMsgSizeEntries) {
    sizes[entry.id - kFirstGameMsg] = entry.bits;
  }
  return sizes;
}();

constexpr uint32_t kContextGameType = 0x800A;
constexpr uint32_t kContextGameMode = 0x800B;
constexpr uint32_t kPropertyGameId = 0x10000006;
constexpr uint32_t kPropertyNat = 0x10000011;
constexpr uint32_t kGameId = 0xB1FE;
constexpr uint8_t kDataTypeInt32 = 1;

// The Live searches' procedures: a quick match of the game mode, a custom match and one of the game type.
constexpr uint32_t kSearchQuickMatch = 0;
constexpr uint32_t kSearchCustom = 1;
constexpr uint32_t kSearchGameType = 4;
constexpr uint32_t kNetworkLive = 1;
constexpr uint32_t kNetworkSystemLink = 2;

// The game mode context's value for a search mode: four (mode, value) pairs (the guest's at 0x82BA612C).
struct SearchModeValue {
  uint32_t mode;
  uint32_t value;
};
constexpr SearchModeValue kSearchModeTable[] = {{0, 0}, {1, 3}, {2, 4}, {3, 1}};

constexpr uint32_t kSceneWaiting = 144;  // the XUI scene of the waiting screen
constexpr int32_t kSceneModeAll = 10;
constexpr int32_t kSceneModeNormal = 1;

constexpr uint32_t kMsgAnnounce = 53;
constexpr uint32_t kMsgAnnounceReceived = 54;
constexpr uint32_t kMsgAnnounceRequest = 55;
constexpr uint32_t kPropertyAckRequired = 4;
constexpr uint32_t kSendToMember = 1;
constexpr uint32_t kSendToAll = 2;

constexpr float kResendSeconds = 1.0f;                                // 0x8215C734
constexpr float kExpired = std::bit_cast<float>(0x3A83126Fu);         // 0.001, 0x8204A4A0
constexpr float kClosingTime = std::bit_cast<float>(0x3DCCCCCDu);     // 0.1, 0x8215C720

// The fixed size of a game message id (52 to 487), 0 for the others.
uint32_t GameMsgSize(uint32_t id) {
  if (id <= 51 || id >= kMsgIdLimit) {
    return 0;
  }
  return kGameMsgSizes[id - kFirstGameMsg];
}

// The search's property block: the game's id, and with nat the NAT type as a search value (3 less it, 1 from strict).
uint32_t SetSearchProperties(bool nat) {
  gameLiveSearch_s* search = gameLiveSearchGetWorkspace();
  search->properties[0].propertyId = kPropertyGameId;
  search->properties[0].value.nData = static_cast<int32_t>(kGameId);
  search->properties[0].value.type = kDataTypeInt32;
  if (!nat) {
    return 1;
  }
  search->properties[1].propertyId = kPropertyNat;
  const uint32_t type = static_cast<uint32_t>(live::liveSessionGetNatType());
  search->properties[1].value.nData = static_cast<int32_t>(type < 3 ? 3 - type : 1u);
  search->properties[1].value.type = kDataTypeInt32;
  return 2;
}

// A Live search started with the contexts and properties set up. Retail keeps the procedure in the search's first
// word, which the parse callbacks get as their owner and do not read.
void BeginLiveSearch(uint32_t procedure, uint32_t numProperties, uint32_t numContexts) {
  live::liveSearchInst_s* inst = live::liveSearchGetWorkspace();
  gameLiveSearch_s* search = gameLiveSearchGetWorkspace();
  inst->owner = reinterpret_cast<void*>(static_cast<uintptr_t>(procedure));
  inst->network = kNetworkLive;
  live::liveSearchInstLiveBegin(inst, procedure, numProperties, search->properties, numContexts, search->contexts);
}

// The waiting screen opened over every scene (which go to mode 10), the outbox sending as fast as it can.
void OpenWaitingScreen() {
  app::appSceneSetModeAllScenes(kSceneModeAll);
  live::liveMsgsOutboxGetWorkspace()->turboMode = 1;
  const ui::uiSystemInst_s* system = ui::uiSystemGetInst();
  gameLiveMainGetWaitWorkspace()->screen = ui::uiXuiSystemOpenScene(system->xuiSystem, kSceneWaiting, nullptr, system->user, nullptr, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
}

// The first announcement of a list whose key (or, with byValue, value) is the given one, null for none.
gameLiveAnnouncement_s* FindByKey(ds::dsList2_s* list, bool byValue, uint32_t key) {
  for (uint8_t* unit = list->base; unit < list->top; unit += sizeof(gameLiveAnnouncement_s)) {
    gameLiveAnnouncement_s* announcement = reinterpret_cast<gameLiveAnnouncement_s*>(unit);
    const int8_t own = byValue ? static_cast<int8_t>(announcement->value) : announcement->key;
    if (own == static_cast<int8_t>(key)) {
      return announcement;
    }
  }
  return nullptr;
}

// The inlined dsList2 removal of a unit: the units after it moved down, the list one shorter, and one announcement
// less awaited.
void RemoveUnit(ds::dsList2_s* list, gameLiveAnnouncement_s* unit) {
  uint8_t* const at = reinterpret_cast<uint8_t*>(unit);
  uint8_t* const last = list->top - list->blockSize;
  if (at < last) {
    std::memmove(at, at + list->blockSize, static_cast<size_t>(last - at));
  }
  gameLiveMainGetWaitWorkspace()->count = gameLiveMainGetWaitWorkspace()->count - 1;
  list->top -= list->blockSize;
  list->listSize = static_cast<uint16_t>(list->listSize - 1);
}

// Every announcement of the list whose key (or value) is the given one removed.
void RemoveAllByKey(ds::dsList2_s* list, bool byValue, uint32_t key) {
  for (gameLiveAnnouncement_s* unit = FindByKey(list, byValue, key); unit != nullptr; unit = FindByKey(list, byValue, key)) {
    RemoveUnit(list, unit);
  }
}

// A timer of the wait run down by the frame; true once it has run out (to 0, or under 0.001).
bool RunDown(float& timer) {
  float left = timer;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    timer = left;
    if (!(left > 0.0f)) {
      timer = 0.0f;
      return true;
    }
  }
  return left < kExpired;
}

// The announcement sent to every member in use of the instance's session (the broadcast retail inlines).
void SendToSession(live::liveSessionInst_s* inst, uint32_t msgId, const gameLiveAnnouncement_s* announcement) {
  if (live::IsConnected(inst)) {
    live::SendToMembers(inst, msgId, kPropertyAckRequired, announcement, nullptr, 0);
  }
}

}  // namespace

// gameLiveMainTick() (name proposed): the live module ticked with the garden's extra tick held off, then the game
// sessions, the invites (the finished ones removed) and the leaderboards; the garden's extra tick is restored unless
// the scene stack asked otherwise. Retail quirk: the invites' count is lowered once by each quick removal and again by
// the number removed after the loop.
void gameLiveMainTick() {
  app::appSceneWorkspace_s* scenes = app::appSceneGetWorkspace();
  const int32_t gardenTicking = scenes->gardenTickEnabled;
  scenes->gardenTickEnabled = 0;
  live::liveMainTick(1);
  gameLiveSessionTick();
  ds::dsList2_s* invites = live::liveInviteGetList();
  uint32_t removed = 0;
  for (uint8_t* unit = invites->base; unit < invites->top; unit += invites->blockSize) {
    if (live::meLiveInviteUnitTick(reinterpret_cast<live::liveInviteUnit_s*>(unit)) != 0) {
      ds::dsList2RemoveBlockQuick(invites, unit);
      ++removed;
      unit -= invites->blockSize;
    }
  }
  invites->listSize = static_cast<uint16_t>(invites->listSize - removed);
  support::supportPinataLeaderboardsTick();
  if (scenes->gardenTickStaysOff != 0) {
    scenes->gardenTickStaysOff = 0;
    return;
  }
  if (gardenTicking != 0) {
    scenes->gardenTickEnabled = 1;
    scenes->gardenTickLast = 0;
  }
}
DETIP_NATIVE(sub_824CD740, gameLiveMainTick);

// gameLiveMainGetMsgSizeFromData(data, bit) (name proposed): the fixed size of the message's id, read from its header.
uint32_t gameLiveMainGetMsgSizeFromData(const uint8_t* data, uint32_t bit) {
  uint32_t id = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), data, &id, 0, bit);
  return GameMsgSize(id & 0xFFFF);
}
DETIP_NATIVE(sub_824CD828, gameLiveMainGetMsgSizeFromData);

// gameLiveMainGetMsgSize(id) (name proposed): the live module's size callback for the game's ids (52 to 487).
uint32_t gameLiveMainGetMsgSize(uint32_t id) {
  return GameMsgSize(id & 0xFFFF);
}
DETIP_NATIVE(sub_824CD8A8, gameLiveMainGetMsgSize);

// gameLiveMainBeginSearch(network, mode, kind, params) (name proposed): any search ended, then a new one. Live (1): by
// kind, a quick match of the game mode (0), a custom match from the params (1) or one of the game type (2). System
// link (2): the game mode context and the two words the search message carries, then the search started.
void gameLiveMainBeginSearch(uint32_t network, uint32_t mode, uint32_t kind, const uint32_t* params) {
  live::liveSearchInstEnd();
  gameLiveSearch_s* search = gameLiveSearchGetWorkspace();
  platform::online::UserContext_s* contexts = search->contexts;
  if (network == kNetworkLive) {
    if (kind == 1) {
      gameLiveMainBeginCustomSearch(params);
      return;
    }
    if (kind == 2) {
      gameLiveMainBeginGameTypeSearch(mode);
      return;
    }
    if (kind >= 3) {
      return;
    }
    contexts[0] = {kContextGameType, 1};
    contexts[1].contextId = kContextGameMode;
    uint32_t value = 0;
    for (const SearchModeValue& entry : kSearchModeTable) {
      if (static_cast<int32_t>(entry.mode) == static_cast<int32_t>(mode)) {
        value = entry.value;
        break;
      }
    }
    contexts[1].value = value;
    SetSearchProperties(false);
    BeginLiveSearch(kSearchQuickMatch, 1, 2);
    return;
  }
  if (network != kNetworkSystemLink) {
    return;
  }
  uint32_t count = 0;
  if (mode < 1) {
    contexts[0] = {kContextGameMode, 0};
    count = 1;
  } else if (mode < 4) {
    contexts[0] = {kContextGameMode, 1};
    count = 1;
    if (mode != 3) {
      contexts[1] = {0, mode == 1 ? 3u : 4u};
      count = 2;
    }
  }
  live::liveSearchInst_s* inst = live::liveSearchGetWorkspace();
  live::liveSearchSystemLink_s* systemLink = live::liveSearchGetSystemLink();
  inst->owner = nullptr;
  inst->network = kNetworkSystemLink;
  systemLink->inSession = 0;
  systemLink->joinCode = 0;
  for (uint32_t i = 0; i < count; ++i) {
    if (contexts[i].contextId == 0) {
      systemLink->joinCode = contexts[i].value;
    } else if (contexts[i].contextId == kContextGameMode) {
      systemLink->inSession = contexts[i].value;
    }
  }
  live::liveSearchInstSystemLinkSetMode(inst, 1);
}
DETIP_NATIVE(sub_824CD8E0, gameLiveMainBeginSearch);

// gameLiveMainBeginCustomSearch(params) (name proposed): a Live custom match: the game type, mode 0, then the two
// optional contexts of the params (2 from the first word, at most 9, and 3 from the second, at most 5), the game id and
// NAT properties.
void gameLiveMainBeginCustomSearch(const uint32_t* params) {
  platform::online::UserContext_s* contexts = gameLiveSearchGetWorkspace()->contexts;
  contexts[0] = {kContextGameType, 1};
  contexts[1] = {kContextGameMode, 0};
  uint32_t count = 2;
  if (params[0] != 0) {
    contexts[2] = {2, params[0] <= 9 ? params[0] : 0u};
    count = 3;
  }
  if (params[1] != 0) {
    contexts[count] = {3, params[1] <= 5 ? params[1] : 0u};
    ++count;
  }
  SetSearchProperties(true);
  BeginLiveSearch(kSearchCustom, 2, count);
}
DETIP_NATIVE(sub_824CDB40, gameLiveMainBeginCustomSearch);

// gameLiveMainBeginGameTypeSearch(mode) (name proposed): a Live match of a game type: mode 1, then (but for mode 3)
// context 0 with 2, 3 or 4 by mode (0 above 3), the game id and NAT properties.
void gameLiveMainBeginGameTypeSearch(uint32_t mode) {
  platform::online::UserContext_s* contexts = gameLiveSearchGetWorkspace()->contexts;
  contexts[0] = {kContextGameType, 1};
  contexts[1] = {kContextGameMode, 1};
  uint32_t count = 2;
  if (static_cast<int32_t>(mode) != 3) {
    uint32_t value = 0;
    if (mode < 1) {
      value = 2;
    } else if (mode == 1) {
      value = 3;
    } else if (mode < 3) {
      value = 4;
    }
    contexts[2] = {0, value};
    count = 3;
  }
  SetSearchProperties(true);
  BeginLiveSearch(kSearchGameType, 2, count);
}
DETIP_NATIVE(sub_824CDD60, gameLiveMainBeginGameTypeSearch);

// gameLiveMainWaitTick() (name proposed): the wait for joining players. Idle: with announcements awaited, the sync
// begun and the active scene in mode 1, the waiting screen opens. Waiting: with none left it closes; else each second
// every awaited announcement is asked for again (message 55) from a member still in the first session, and dropped
// when its member has gone. Closing: after 0.1 seconds the wait ends (new announcements reopen it first). Retail quirk:
// without an active scene its mode is read at guest address 132; natively the wait does not open.
void gameLiveMainWaitTick() {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  const int32_t mode = wait->mode;
  if (mode < kWaitWaiting) {
    const app::appSceneUnit_s* active = app::appSceneGetWorkspace()->activeScene;
    const app::appScene_s* scene = active != nullptr ? static_cast<app::appScene_s*>(active->scene) : nullptr;
    if (wait->count == 0 || gameLiveSessionSyncGetWorkspace()->state != 1 || scene == nullptr || scene->mode != 1) {
      return;
    }
    OpenWaitingScreen();
    wait->mode = kWaitWaiting;
    return;
  }
  if (mode == kWaitWaiting) {
    if (wait->count == 0) {
      gameLiveMainSetWaitMode(kWaitClosing);
      return;
    }
    if (!RunDown(wait->resend)) {
      return;
    }
    live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->instances[0];
    live::liveSessionGroup_s* group = live::GroupOf(inst);
    ds::dsList2_s* awaited = &wait->awaited;
    uint8_t* top = awaited->top;
    for (uint8_t* unit = awaited->base; unit < top; unit += sizeof(gameLiveAnnouncement_s)) {
      gameLiveAnnouncement_s* announcement = reinterpret_cast<gameLiveAnnouncement_s*>(unit);
      if (group != nullptr && live::MemberInUse(live::GroupMember(group, static_cast<uint8_t>(announcement->key)))) {
        const gameLiveAnnouncement_s copy = *announcement;
        live::liveSessionSendMessage(live::kSessionKeyCurrent, kSendToMember, static_cast<uint8_t>(announcement->key), 1, kMsgAnnounceRequest, kPropertyAckRequired, &copy, nullptr, 0);
        continue;
      }
      gameLiveAnnouncement_s* found = gameLiveMainFindAnnouncement(awaited, announcement);
      if (found != nullptr) {
        ds::dsList2RemoveBlock(awaited, found);
        --wait->count;
      }
      unit -= sizeof(gameLiveAnnouncement_s);
      top -= sizeof(gameLiveAnnouncement_s);
    }
    wait->resend = kResendSeconds;
    return;
  }
  if (mode >= 3) {
    return;
  }
  float left = wait->closing;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    wait->closing = left;
    if (!(left > 0.0f)) {
      wait->closing = 0.0f;
      gameLiveMainSetWaitMode(kWaitIdle);
      return;
    }
  }
  if (left < kExpired) {
    gameLiveMainSetWaitMode(kWaitIdle);
    return;
  }
  if (wait->count > 0) {
    wait->mode = kWaitWaiting;
  }
}
DETIP_NATIVE(sub_824CDE80, gameLiveMainWaitTick);

// gameLiveMainAnnounce(value) (name proposed): one of our own announcements (our user's key in the current session,
// the value, the next number) kept and sent to everyone in the session (message 53). Returns the kept announcement.
// Retail quirk: without a current session its key is read at guest address 4 and its state at 12; natively the
// announcement is kept with the key of no session and not sent.
gameLiveAnnouncement_s* gameLiveMainAnnounce(uint32_t value) {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->current;
  const uint32_t sessionKey = inst != nullptr ? inst->key : 0u;
  gameLiveAnnouncement_s* unit = static_cast<gameLiveAnnouncement_s*>(ds::dsList2Insert(&wait->own));
  unit->number = wait->number;
  const int32_t userIndex = live::liveUserGroupGetWorkspace()->defaultUser;
  uint32_t key = static_cast<uint32_t>(userIndex);
  if (userIndex != -1) {
    key = live::liveUserGroupGetSessionKey(static_cast<uint32_t>(userIndex), sessionKey & 0xFF);
  }
  unit->key = static_cast<int8_t>(key);
  unit->value = static_cast<uint8_t>(value);
  const gameLiveAnnouncement_s copy = *unit;
  if (inst != nullptr) {
    SendToSession(inst, kMsgAnnounce, &copy);
  }
  ++wait->count;
  ++wait->number;
  return unit;
}
DETIP_NATIVE(sub_824CE188, gameLiveMainAnnounce);

// gameLiveMainWithdraw(value) (name proposed): our announcement of the value withdrawn: everyone in the session told
// (message 54); a client in a multiplayer game whose host made it also refocuses the main scene's cursor marker,
// frees the package manager's preloaded units and cancels the save; then the announcement is dropped.
void gameLiveMainWithdraw(uint32_t value) {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  gameLiveAnnouncement_s* unit = FindByKey(&wait->own, true, value);
  if (unit == nullptr) {
    return;
  }
  const gameLiveAnnouncement_s copy = *unit;
  live::liveSessionInst_s* inst = live::liveSessionGetWorkspace()->current;
  if (inst != nullptr) {
    SendToSession(inst, kMsgAnnounceReceived, &copy);
    const live::liveSessionInst_s* current = live::liveSessionGetWorkspace()->current;
    if (current != nullptr && current->mode != 0 && current->isMultiplayerGame != 0 && current->hosting == 0 && unit->value == static_cast<uint8_t>(current->hostKey)) {
      for (const app::appSceneUnit_s& sceneUnit : app::appSceneGetWorkspace()->scenes) {
        if (sceneUnit.id != 1) {
          continue;
        }
        app::appScene_s* scene = sceneUnit.scene;
        if (scene != nullptr) {
          const scene::scenePinataCursorTargets_s& cursors = static_cast<scene::sceneMainPinataWorkspace_s*>(scene->game)->cursorTargets;
          if (cursors.cursorShown != nullptr) {
            cursor::cursorMarkerRefocus(cursors.cursorShown->marker);
          }
        }
        break;
      }
      ds::dsList2_s* units = &asset::assetDbPackageManagerGetNetSyncWorkspace()->preloadedPackages;
      uint8_t* const end = units->top;
      for (uint8_t* load = units->base; load < end; load += units->blockSize) {
        asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(reinterpret_cast<asset::assetDbPackageManagerLoadUnit_s*>(load));
      }
      units->top = units->base;
      units->listSize = 0;
      ui::LoadingBorder__CancelSave();
    }
  }
  ds::dsList2_s* own = &wait->own;
  uint8_t* const at = reinterpret_cast<uint8_t*>(unit);
  uint8_t* const last = own->top - own->blockSize;
  if (at < last) {
    std::memmove(at, at + own->blockSize, static_cast<size_t>(last - at));
  }
  own->top -= own->blockSize;
  own->listSize = static_cast<uint16_t>(own->listSize - 1);
  --wait->count;
}
DETIP_NATIVE(sub_824CE320, gameLiveMainWithdraw);

// gameLiveMainWaitMessageHandler(user, data, bit, address, context) (name proposed): an announcement (53) awaited
// once, its receipt (54) dropping it, and a request (55) for one of ours we no longer have answered with its receipt.
// Returns 0.
uint32_t gameLiveMainWaitMessageHandler([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, [[maybe_unused]] const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  uint32_t header = 0;
  net::netPackInstCompressFrom(live::liveMsgsGetPack(), data, &header, 0, bit);
  const uint32_t id = header & 0xFFFF;
  gameLiveAnnouncement_s announcement{};
  if (id == kMsgAnnounce) {
    live::liveMsgsInstUnpackUsingStaticBufferForEx(data, &announcement, nullptr, nullptr, bit);
    if (gameLiveMainFindAnnouncement(&wait->awaited, &announcement) != nullptr) {
      return 0;
    }
    *static_cast<gameLiveAnnouncement_s*>(ds::dsList2Insert(&wait->awaited)) = announcement;
    ++wait->count;
    return 0;
  }
  if (id == kMsgAnnounceReceived) {
    live::liveMsgsInstUnpackUsingStaticBufferForEx(data, &announcement, nullptr, nullptr, bit);
    gameLiveAnnouncement_s* found = gameLiveMainFindAnnouncement(&wait->awaited, &announcement);
    if (found != nullptr) {
      ds::dsList2RemoveBlock(&wait->awaited, found);
      --wait->count;
    }
    return 0;
  }
  if (id != kMsgAnnounceRequest) {
    return 0;
  }
  live::liveMsgsInstUnpackUsingStaticBufferForEx(data, &announcement, nullptr, nullptr, bit);
  if (gameLiveMainFindAnnouncement(&wait->own, &announcement) == nullptr) {
    live::liveSessionSendMessage(live::kSessionKeyCurrent, kSendToAll, 0xFFFFFFFFu, 1, kMsgAnnounceReceived, kPropertyAckRequired, &announcement, nullptr, 0);
  }
  return 0;
}
DETIP_NATIVE(sub_824CE5E0, gameLiveMainWaitMessageHandler);

// gameLiveMainForgetMember(key) (name proposed): every announcement of a member key that left, awaited or our own, by
// either of its keys, dropped.
void gameLiveMainForgetMember(uint32_t key) {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  RemoveAllByKey(&wait->awaited, false, key);
  RemoveAllByKey(&wait->awaited, true, key);
  RemoveAllByKey(&wait->own, false, key);
  RemoveAllByKey(&wait->own, true, key);
}
DETIP_NATIVE(sub_824CE798, gameLiveMainForgetMember);

// gameLiveMainForgetAll() (name proposed; inline in LoadingBorder::PanicButton, 0x8261FBE8): every announcement, awaited
// or our own, dropped and none awaited, the lists' memory kept. A failed save (panic 2) does it, so no wait for joining
// players outlives the save.
void gameLiveMainForgetAll() {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  wait->count = 0;
  for (ds::dsList2_s* list : {&wait->awaited, &wait->own}) {
    list->top = list->base;
    list->listSize = 0;
  }
}

// gameLiveMainSetWaitMode(mode) (name proposed): idle to anything opens the waiting screen; back to idle restores the
// scenes, closes the screen and clears the session users; closing starts its 0.1 seconds.
void gameLiveMainSetWaitMode(uint32_t mode) {
  gameLiveMainWait_s* wait = gameLiveMainGetWaitWorkspace();
  const int32_t previous = wait->mode;
  if (previous == static_cast<int32_t>(mode)) {
    return;
  }
  if (previous == kWaitIdle) {
    OpenWaitingScreen();
  }
  wait->mode = static_cast<int32_t>(mode);
  if (static_cast<int32_t>(mode) == kWaitIdle) {
    app::appSceneSetModeAllScenes(kSceneModeNormal);
    live::liveMsgsOutboxGetWorkspace()->turboMode = 0;
    ui::uiGamePlayBackScene(0, wait->screen);
    wait->screen = 0xFFFFFFFFu;
    live::liveSessionUserClear();
    return;
  }
  if (static_cast<int32_t>(mode) == kWaitClosing) {
    wait->closing = kClosingTime;
  }
}
DETIP_NATIVE(sub_824CEB30, gameLiveMainSetWaitMode);

// gameLiveMainFindAnnouncement(list, announcement) (name proposed): the first announcement of the list with the same
// key, number and value, null for none.
gameLiveAnnouncement_s* gameLiveMainFindAnnouncement(ds::dsList2_s* list, const gameLiveAnnouncement_s* announcement) {
  for (uint8_t* unit = list->base; unit < list->top; unit += sizeof(gameLiveAnnouncement_s)) {
    gameLiveAnnouncement_s* entry = reinterpret_cast<gameLiveAnnouncement_s*>(unit);
    if (announcement->key == entry->key && announcement->number == entry->number && announcement->value == entry->value) {
      return entry;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_824CEC10, gameLiveMainFindAnnouncement);

namespace {

constexpr uint32_t kReasonLeft = 0x8014061Cu;
constexpr uint32_t kMsgPropertiesLeft = 138;
constexpr uint32_t kMsgPropertiesResend = 20;
constexpr uint32_t kQosComplete = 2;
constexpr uint32_t kFoundSessionSize = 60;
constexpr uint32_t kInviteSessionInfo = 20;
constexpr uint32_t kInviteSessionKey = 84;

// A timer counted down by the frame's seconds while it runs (to 0 at most); whether it has run out (under 0.001, or
// NaN).
bool CountDownTimer(float& timer) {
  float left = timer;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    timer = left;
    if (!(left > 0.0f)) {
      left = 0.0f;
      timer = 0.0f;
    }
  }
  return !(left >= kExpired);
}

// The properties moved to state, unless they are in it.
void MoveTo(int32_t current, uint32_t state) {
  if (current != static_cast<int32_t>(state)) {
    gameLiveSessionPropertiesSetMode(state);
  }
}

// State 2 with its QoS result: the found session (the 60 bytes of the session info at the start of the result's data,
// and its key after them) copied into the owner's invite slot (its info at +20, the key at +84), the key kept, and on
// to state 3; a result without data leaves (force). The data is copied first, as retail does into a heap block.
void TakeResult(gameLiveSessionPropertiesState_s* state) {
  const platform::online::QosInfo_s& info = static_cast<platform::online::Qos_s*>(state->qos.qos)->info[0];
  const uint32_t size = info.dataSize;
  if (size == 0) {
    gameLiveSessionPropertiesLeave(1);
    return;
  }
  uint8_t* copy = static_cast<uint8_t*>(live::liveMemAlloc(size));
  std::memcpy(copy, static_cast<const uint8_t*>(info.data), size);
  live::liveSessionInvite_s& invite = live::liveSessionGetWorkspace()->invites[state->owner];
  const uint8_t key = copy[kFoundSessionSize];
  std::memcpy(invite.info + kInviteSessionInfo, copy, kFoundSessionSize);
  invite.info[kInviteSessionKey] = key;
  state->sessionKey = copy[kFoundSessionSize];
  MoveTo(state->mode, 3);
  live::liveMemFree(copy);
}

// State 2 without a result, once its timer runs out: every scene controller told the session left (message 138), the
// properties stopped, and session 1 shut down while it is active.
void ResultTimedOut(gameLiveSessionPropertiesState_s* state) {
  gameLiveSessionMsg_s msg{};
  obj::objMsgInit(&msg.header, kMsgPropertiesLeft);
  msg.keyA = state->sessionKey;
  msg.value = kReasonLeft;
  msg.extra = 0;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  if (state->mode != 0) {
    gameLiveSessionPropertiesSetMode(0);
  }
  const uint32_t now = state->sessionKey;
  if (live::liveSessionInstIsActive(now) != 0 && now == 1) {
    gameLiveSessionShutdown(1);
  }
}

}  // namespace

// gameLiveMainPropertiesTick() (name proposed; gameLiveSessionTick calls it last): the session properties' state
// machine: stopped when its user is no longer the current one signed in; the state timer counted down; then by state:
// 1 waits for the wait to end and goes to 3 (hosted) or 2, 2 takes the QoS result (or times out), 3 goes to 4 once it
// may start or resends the end on its timer, 4 goes to 5 once the game session joined (or leaves), 5 goes to 6 once its
// session is active, 6 goes to 7 once its members are in (asking every second), 7 waits for its session to go, 8 sets
// the game mode context and goes to 9, 9 stops.
void gameLiveMainPropertiesTick() {
  gameLiveSessionPropertiesState_s* state = gameLiveSessionPropertiesGetState();
  int32_t mode = state->mode;
  if (mode != 0) {
    const uint32_t user = state->owner;
    if (user != ui::uiSystemGetInst()->user || live::liveUserGroupGetWorkspace()->users[user].set == 0) {
      gameLiveSessionPropertiesSetMode(0);
      mode = state->mode;
    }
  }
  const bool stateTimerOut = CountDownTimer(state->stateTimer);
  switch (mode) {
    case 1:
      if (gameLiveMainGetWaitWorkspace()->mode != 0) {
        break;
      }
      MoveTo(mode, state->hosted != 0 ? 3u : 2u);
      break;
    case 2:
      if (state->qos.running == kQosComplete) {
        TakeResult(state);
      } else if (stateTimerOut) {
        ResultTimedOut(state);
      }
      break;
    case 3:
      if (gameLiveSessionPropertiesCanStart() != 0) {
        MoveTo(mode, 4);
      } else if (state->endRequested != 0 && CountDownTimer(state->resendTimer)) {
        gameLiveSessionPropertiesSendEnd();
      }
      break;
    case 4: {
      const int32_t outcome = gameSessionGetWorkspace()->mode;
      if (outcome == kGameSessionActive) {
        MoveTo(mode, 5);
      } else {
        gameLiveSessionPropertiesLeave(outcome == kGameSessionInactive ? 1u : 0u);
      }
      break;
    }
    case 5: {
      const uint32_t key = state->sessionKey;
      if (live::liveSessionInstIsActive(key) != 0) {
        MoveTo(mode, 6);
      } else {
        gameLiveSessionPropertiesLeave(live::liveSessionInstIsInactive(key));
      }
      break;
    }
    case 6: {
      uint32_t key = state->sessionKey;
      if (live::liveSessionGroupAreAllUsersAddedByAll(key) != 0) {
        MoveTo(mode, 7);
        break;
      }
      if (CountDownTimer(state->resendTimer)) {
        live::liveSessionSendMessage(key & 0xFF, 0, 0xFFFFFFFFu, 1, kMsgPropertiesResend, kPropertyAckRequired, nullptr, nullptr, 0);
        state->resendTimer = kResendSeconds;
        key = state->sessionKey;
      }
      gameLiveSessionPropertiesLeave(live::liveSessionInstIsInactive(key));
      break;
    }
    case 7:
      gameLiveSessionPropertiesLeave(live::liveSessionInstIsInactive(state->sessionKey));
      break;
    case 8:
      platform::online::UserSetContext(state->owner, state->gameMode.contextId, state->gameMode.value);
      MoveTo(state->mode, 9);
      break;
    case 9:
      MoveTo(mode, 0);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_824CEC78, gameLiveMainPropertiesTick);

namespace {

constexpr uint32_t kMaxPlayers = 4;

// The inbox handlers the game registers, each taking the message ids first to last. The other modules' handlers take
// a user word or pointer they do not read, the message and its offset; the adapter hands the live inbox's call on.
template <typename Result, typename User, typename Msg>
uint32_t CallHandler(Result (*handler)(User, Msg, uint32_t), live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit) {
  User first{};
  if constexpr (std::is_pointer_v<User>) {
    first = reinterpret_cast<User>(user);
  } else {
    first = static_cast<User>(reinterpret_cast<uintptr_t>(user));
  }
  return static_cast<uint32_t>(handler(first, reinterpret_cast<Msg>(const_cast<uint8_t*>(data)), bit));
}

template <auto Handler>
uint32_t HandOn(live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, [[maybe_unused]] const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  return CallHandler(Handler, user, data, bit);
}

// The traps manager's handler takes the sender's address, which HandOn leaves out; its first word is unused.
uint32_t TrapsHandOn([[maybe_unused]] live::liveSessionUser_s* user, const uint8_t* data, uint32_t bit, const live::liveNetworkAddress_s* address, [[maybe_unused]] void* context) {
  return static_cast<uint32_t>(traps::trapsManagerNetHandleMessage(0, data, bit, address));
}

uint32_t Register(live::liveMsgsInboxHandlerFunc handler, uint32_t first, uint32_t last, int32_t whiteNoise) {
  return live::liveMsgsInboxRegisterHandler(handler, first, last, whiteNoise, nullptr);
}

// liveMainInit with the game's sizes and callbacks.
void InitLiveMain() {
  live::liveMainParams_s params{};
  params.maxNumOfPlayers = kMaxPlayers;
  params.maxNumOfMessages = kMsgIdLimit;
  params.logonNumber = 0;
  params.getSizeFromData = gameLiveMainGetMsgSizeFromData;
  params.getSize = gameLiveMainGetMsgSize;
  params.setPropertiesAndContexts = gameLiveSessionPropertiesSetDefaultSessionPropertiesAndContexts;
  params.getJoinability = gameLiveSessionPropertiesGetJoinability;
  params.packForSystemLink = gameLiveSessionPropertiesPackForSystemLink;
  params.canSetup = gameLiveSessionCanSetup;
  params.memberLeft = gameLiveSessionMemberLeft;
  params.removePlayer = meGameLiveSessionRemovePlayer;
  params.propertiesStart = gameLiveSessionPropertiesStart;
  params.parseDataSize = sizeof(gameLiveSessionInfo_s);
  params.parseSystemLinkData = gameLiveSessionPropertiesUnpackForSystemLink;
  params.parseLiveData = gameLiveSessionPropertiesUnpackForLive;
  params.voiceMaxLocalPlayers = 1;
  params.voiceMaxRemotePlayers = kMaxPlayers;
  params.voiceMaxRemoteTalkers = kMaxPlayers;
  live::liveMainInit(&params);
}

// gameLiveSearchInit: the search contexts and properties cleared, and the search values asset opened.
void InitSearch() {
  gameLiveSearch_s* search = gameLiveSearchGetWorkspace();
  gl::glMemClear1(search->contexts, 0, sizeof(search->contexts));
  gl::glMemClear1(search->properties, 0, sizeof(search->properties));
  uint8_t aid[asset::kAidSize] = {};
  gameAssetRefGetAid("search_values", aid);
  search->values = static_cast<const gameLiveSearchValues_s*>(asset::assetManOpen_821D1CD0(aid));
}

// A pack table row: the guest's pack instance, its entries and their count, as gameLiveMainInit inlines them.
struct PackTableRow {
  uint32_t instance;
  uint32_t entries;
  uint32_t count;
};

template <size_t N>
void InitPackTable(const PackTableRow (&rows)[N]) {
  for (const PackTableRow& row : rows) {
    net::netPackInitGuestPackTable(row.instance, row.entries, row.count);
  }
}

// The pack tables of the network modules whose InitDataTable the original inlines, in its order. The groups follow the
// beta's gameLiveMainInit (and the retail IDB's pack names where it has them).
constexpr PackTableRow kShopPacks[] = {{0x83DC1F80, 0x82BA476C, 1}, {0x83DC1F90, 0x82BA47A0, 1}};
constexpr PackTableRow kAudioPacks[] = {{0x83DBF958, 0x82BA4FD4, 1}};
// Award ids, bif lifespans (0x83DBD588, its DOV2 0x83DBD578), bif part heads and bif parts.
constexpr PackTableRow kBifPacks[] = {{0x83DBD554, 0x82BDA6C4, 1}, {0x83DBD588, 0x82BDA6F8, 6}, {0x83DBD578, 0x82BDA830, 6}, {0x83DBD598, 0x82BDA620, 3}, {0x83DBE7D0, 0x82BBEB18, 2}, {0x83DBE730, 0x82BBF130, 2}};
// Buds and their DOV2, the cursor avatar and the crates' DOV2.
constexpr PackTableRow kBudPacks[] = {{0x83DBD700, 0x82BD880C, 1}, {0x83DBD710, 0x82BD8840, 6}, {0x83DBD6E0, 0x82BD8978, 1}, {0x83DBD6F0, 0x82BD89E0, 6}, {0x83DBD7B0, 0x82BD8338, 2}, {0x83DBD740, 0x82BD84D8, 10}};
// Fences and their DOV2, fertiliser piles and flower heads.
constexpr PackTableRow kFencePacks[] = {{0x83DBD810, 0x82BD7F20, 1}, {0x83DBD800, 0x82BD7F54, 1}, {0x83DBD820, 0x82BD7E48, 4}, {0x83DBD840, 0x82BD7DAC, 1}, {0x83DBD850, 0x82BD7DE0, 2}};
// Eggs, homes, house blocks, money, packets, produce and its DOV2, props, seeds and their DOV2, spades and toys.
constexpr PackTableRow kEggToToyPacks[] = {{0x83DBD7E0, 0x82BD7FF0, 5}, {0x83DBD7D0, 0x82BD8128, 5}, {0x83DBD910, 0x82BD7530, 1}, {0x83DBD900, 0x82BD7564, 1}, {0x83DBD920, 0x82BD74C8, 1}, {0x83DBD930, 0x82BD74FC, 1}, {0x83DBD944, 0x82BD73F8, 3}, {0x83DBD954, 0x82BD6554, 1}, {0x83DBD9D4, 0x82BD6660, 2}, {0x83DBD9A4, 0x82BD66C8, 2}, {0x83DBD9F4, 0x82BD64B8, 3}, {0x83DBDA04, 0x82BD6588, 3}, {0x83DBDA40, 0x82BD6108, 6}, {0x83DBDA50, 0x82BD5F8C, 1}, {0x83DBDA24, 0x82BD6240, 6}, {0x83DBDA84, 0x82BD5D7C, 1}, {0x83DBDA94, 0x82BD5B74, 1}, {0x83DBDAA4, 0x82BD5FC0, 6}};
// Vegetables and their DOV2, and watering cans.
constexpr PackTableRow kVegetablePacks[] = {{0x83DBDB08, 0x82BD59A0, 9}, {0x83DBDAF8, 0x82BD5BA8, 9}, {0x83DBDB18, 0x82BD5930, 1}};
// Pinata bodies (feelings, paths), the scene controls and the pinata states (anim2stand, cocoon, fight, impact, path,
// perch).
constexpr PackTableRow kBodyAndStatePacks[] = {{0x83DBDB88, 0x82BD48D4, 1}, {0x83DBDB98, 0x82BD4A64, 1}, {0x83DBDB68, 0x82BD5508, 1}, {0x83DBDB78, 0x82BD553C, 1}, {0x83A58820, 0x82BD48A0, 1}, {0x83A58830, 0x82BD4908, 5}, {0x83DBDBF8, 0x82BD451C, 1}, {0x83DBE0A0, 0x82BD3DB8, 17}, {0x83DBE0B0, 0x82BD4140, 10}, {0x83A58F48, 0x82BD3CD0, 2}, {0x83DBE168, 0x82BD3C9C, 1}, {0x83DBE178, 0x82BD3C00, 1}, {0x83DBE188, 0x82BD3C34, 1}, {0x83DBE198, 0x82BD3BC0, 1}, {0x83A58F58, 0x82BD3B8C, 1}, {0x83DBE1A8, 0x82BD3B50, 1}};
constexpr PackTableRow kPinataAvatarPacks[] = {{0x83DBEB00, 0x82BBD320, 34}, {0x83DBEB10, 0x82BBDA08, 1}};
// Sweets and their DOV2, labels.
constexpr PackTableRow kSweetAndLabelPacks[] = {{0x83DBF9A8, 0x82BA6268, 3}, {0x83DBF988, 0x82BA6338, 6}, {0x83DC1B18, 0x82BA4DA8, 2}, {0x83DC1B28, 0x82BA4E10, 3}};

}  // namespace

// gameLiveMainInit(): the live module set up with the game's sizes and callbacks (4 players, 488 message ids), then
// every network module of the game in the beta's order: the invites, the sessions, the search, the inbox handlers of
// the players, services, traps, shop, audio, mates, actions, the package manager, game events, owner changes, vision
// and the store, the net pack tables of every network object (most of their InitDataTable functions inlined), and last
// the leaderboards. The package manager's preload list is made by its own workspace natively, and its member views
// cleared by assetDbPackageManagerNetSyncInit, as the inlined clearing here repeats on the guest.
void gameLiveMainInit() {
  InitLiveMain();
  ds::dsList2ConstructX(live::liveInviteGetList(), static_cast<int32_t>(sizeof(live::liveInviteUnit_s)), 1, 0);  // liveInviteInit
  gameLiveSessionInit();
  InitSearch();
  gameLiveHandlers_s* handlers = gameLiveGetHandlers();
  handlers->player = Register(HandOn<player::mePlayerNetSyncMsgHandler>, 314, 329, 1);
  cursor::cursorNetSyncInit();
  Register(HandOn<support::meServiceNetSyncMsgHandler>, 364, 375, 1);
  Register(TrapsHandOn, 376, 383, 1);
  Register(HandOn<support::meShopNetSyncMsgHandler>, 330, 363, 1);
  InitPackTable(kShopPacks);
  handlers->audio = Register(HandOn<support::meAudioNetSyncMsgHandler>, 392, 394, 1);
  InitPackTable(kAudioPacks);
  Register(HandOn<entity::scenecontrol::entitySceneControlPinataMate_meMateNetSyncMsgHandler>, 384, 391, 1);
  ds::dsList2ConstructX(support::supportPinataSceneGetMatings(), 40, 5, 0);
  Register(HandOn<action::meActionMsgHandler>, 308, 313, 1);
  Register(HandOn<asset::meLiveMsgHandler>, 461, 467, 0);
  asset::assetDbPackageManagerNetSyncInit();
  InitPackTable(kBifPacks);
  cursor::cursorMarkerNetSyncInitDataTable();
  diggablesurface::diggablesurfaceNetInitDataTable();
  entity::entityAvatarPinataBifPlantInstInitDataTable();
  entity::entityAvatarPinataBifTreeInstInitDataTable();
  InitPackTable(kBudPacks);
  entity::entityAvatarPinataCrateNetsyncInitDataTables();
  InitPackTable(kFencePacks);
  entity::entityAvatarPinataFruitNetSyncInitDataTables();
  entity::entityAvatarPinataFruitDOV2NetSyncInitDataTables();
  InitPackTable(kEggToToyPacks);
  ds::dsList2ConstructX(entity::entityAvatarPinataToyGetToyList(), static_cast<int32_t>(sizeof(Ptr<void>)), 8, 0);
  InitPackTable(kVegetablePacks);
  entity::entityBodyPinataAnimalInitDataTable();
  InitPackTable(kBodyAndStatePacks);
  handlers->gameEvent = Register(HandOn<gameEventNetSyncHandleMessage>, 395, 405, 1);
  net::netPackPinataInitDataTable();
  net::netSyncBifInit();
  net::netSyncDOV2BifInit();
  pinataactor::pinataactorNetSyncInitDataTable();
  InitPackTable(kPinataAvatarPacks);
  Register(HandOn<pinataavatar::pinataavatarHandleOwnerChangeMessage>, 249, 252, 1);
  pinatajuice::pinatajuiceNetSyncInit();
  pinatajuice::pinatajuiceDOV2NetSyncInit();
  InitPackTable(kSweetAndLabelPacks);
  Register(HandOn<support::meVisionNetSyncUnpack>, 472, 475, 1);
  Register(HandOn<entity::scenecontrol::entitySceneControlPinataStoreNetSyncHandleMessage>, 476, 487, 1);
  support::supportPinataLeaderboardsInit();
}
DETIP_NATIVE(sub_824CC4A0, gameLiveMainInit);

}  // namespace detip::native::game
