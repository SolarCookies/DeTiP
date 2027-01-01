// player_inst, native: a player instance (stage 1 game/player/player_inst.cpp): making and freeing it, whether it is
// this machine's player, the results of the permission, purchase and kick prompts, its permissions, its messages, its
// play time and garden value, its rich presence, the new game's script stats, what it saves into a save's description,
// and its serialisers (the instance, its played times and its value).

#include <algorithm>
#include <bit>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/award/award.h"
#include "game/cheats/cheats_shops.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_pending.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/garden/garden.h"
#include "game/garden/garden_main_ida.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"
#include "game/player/player.h"
#include "game/player/player_pending.h"
#include "game/player/player_support.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_world.h"
#include "ml/ml_fpu.h"

namespace detip::native::player {

using serialise::serialiseStream_s;

namespace {

constexpr float kPresenceStart = 10.0f;  // 0x8210A9F4
constexpr uint32_t kPermissionsLocal = 2;
constexpr int32_t kAwardsGrowth = 10;
constexpr int32_t kHistoryGrowth = 1;

// The messages a player sends and is sent.
constexpr uint32_t kMsgPlayerTime = 319;
constexpr uint32_t kMsgPermissionsChanged = 702;
constexpr uint32_t kMsgUiRefreshA = 665;
constexpr uint32_t kMsgUiRefreshB = 661;
constexpr int32_t kMsgAnimalStatsReset = 160;
constexpr int32_t kMsgAnimalValueChanged = 290;
constexpr int32_t kMsgAnimalRenamed = 291;
constexpr int32_t kMsgAnimalProfileValue = 325;
constexpr int32_t kMsgIncrementStat = 645;
constexpr int32_t kMsgQueryStat = 646;
constexpr int32_t kMsgSetClearStat = 647;
constexpr int32_t kMsgSetStat = 648;
constexpr int32_t kMsgSetAutoStat = 649;
constexpr int32_t kMsgActivity = 650;
constexpr int32_t kMsgQueryActivity = 651;
constexpr int32_t kMsgIncrementAutoStat = 652;
constexpr int32_t kMsgQueryAutoStat = 653;
constexpr int32_t kMsgSceneLeft = 672;

// The app scene whose leaving resets the player's tools (scene unit id 19).
constexpr int32_t kSceneIdToolReset = 19;

// The chat line the permissions show (table 383, lines 124 to 126 by the new permissions) and its argument's kind.
constexpr uint32_t kPermissionsChatTable = 383;
constexpr uint32_t kPermissionsChatLine = 124;
constexpr uint32_t kTextArgKind = 17;

// The services a player may hold: the gift services (slots 0 to 8, slot 6 also allowed with permissions 1) and the
// shop's (10 and 11); 12 for none. A service handed back is held by nobody (-2).
constexpr int32_t kGiftSlots = 9;
constexpr int32_t kShopSlotFirst = 10;
constexpr int32_t kShopSlotEnd = 12;
constexpr int32_t kNoSlot = 12;
constexpr int32_t kSlotGuestAllowed = 6;
constexpr uint32_t kServiceNobody = 0xFFFFFFFEu;

// The cursor's marker modes a lost permission leaves alone, and the shop's.
constexpr int32_t kMarkerShop = 10;

// The kick: a kicked player's id kept in the session's kicked list with the seconds before it may rejoin, and the
// reason the group is given.
constexpr float kKickedWait = 600.0f;  // 0x82161920
constexpr uint32_t kKickReason = 0x8014060B;

// The garden whose value never counts.
constexpr char kExcludedGardenName[] = "aid_script_pinata_game_newfrontend_garden";  // 0x82112088

// The rich presence: the context's id, the entry kinds, and the modes (not in an online garden 1, an online garden
// offline 2, hosting 3, a guest 4; in a competition 5 or 6 (the final) as a guest, 7 or 8 hosting, 9 or 10 offline;
// the just for fun mode 11 outside a competition).
constexpr uint32_t kPresenceContextId = 0x20000002;
constexpr int32_t kPresenceEntryValue = 3;
constexpr int32_t kPresenceEntryMode = 1;
constexpr int32_t kGameModeGarden = 2;
constexpr uint32_t kPresenceJustForFun = 11;
constexpr uint32_t kPresenceFirstCompetitionMode = 5;
constexpr int32_t kSessionTypeHost = 1;

// The new game's script stats: the tool levels, the how tos and the first unlocks, the tag whose being usable means
// the game was played before, and the game event it sends.
constexpr uint32_t kStatShovel = 9025;
constexpr uint32_t kStatWateringCan = 9026;
constexpr uint32_t kStatSpadeA = 9027;
constexpr uint32_t kStatSpadeB = 9028;
constexpr uint32_t kStatPacket = 9181;
constexpr uint32_t kStatWand = 9171;
constexpr uint32_t kStatStartLevel = 9343;
constexpr uint32_t kStatStartUnlock = 9344;
constexpr int32_t kTagPlayedBefore = 77;
constexpr uint32_t kStartLevel = 12;
constexpr uint32_t kGameEventStart = 12;
constexpr uint32_t kUnlockedAlways[] = {9078};
constexpr uint32_t kUnlockedAfterWand[] = {4640, 9113, 9119};
constexpr uint32_t kUnlockedJustForFun[] = {4632, 4636, 4635, 4634, 4638, 4637, 4639, 4636, 4633};
constexpr uint32_t kUnlockedFirstGame[] = {4638, 4632, 4637, 136, 55, kStatStartUnlock, 4604};

// The description components a save is made of (type, version), and what goes in them.
struct SaveComponent {
  uint32_t type;
  uint32_t version;
};
constexpr SaveComponent kSaveAward = {5, 9};
constexpr SaveComponent kSaveSelection = {8, 3};
constexpr SaveComponent kSaveCredits = {1, 12};
constexpr SaveComponent kSaveTimes = {2, 7};
constexpr SaveComponent kSaveVision = {3, 7};
constexpr SaveComponent kSavePoints = {4, 8};
constexpr SaveComponent kSaveLabel = {11, 1};
constexpr SaveComponent kSaveSettings = {17, 1};

// A gained award's component: 4 bytes past the data, its category name, its own name, then its stats aid.
struct descComAward_s {
  uint8_t unknown_00[4];
  char catId[award::kCategoryIdSize];
  char name[award::kAwardNameSize];
  uint8_t aid[8];
};

// The points component: the points, the pending points and whether the points are valid.
struct descComPoints_s {
  uint32_t points;
  uint32_t pendingPoints;
  uint32_t pointsValid;
};

// The settings component: the three category volumes, then (from 16 bytes on) the gamma's changed word, contrast and
// brightness.
struct descComSettings_s {
  float volumes[3];
  uint8_t unknown_0C[4];
  uint32_t gammaChanged;
  float contrast;
  float brightness;
};

// The ui refresh a permissions change sends (665 with a word set).
struct uiRefreshMsg_s {
  obj::objMsg_s header;
  uint32_t value;
};

// The splitting of a played time: each unit's share in double (1 / 86400 at 0x82161438, 1 / 3600 at 0x82161428 and
// 1 / 60 at 0x82161410), less 0.49999999 (0x821611A0) and rounded to nearest to drop the whole units, and the rest back
// in seconds (86400.0 at 0x82161430, 3600.0 at 0x82161420, 60.0 at 0x82161408); then the whole units in single
// precision (1 / 86400 at 0x82161198, 1 / 3600 at 0x82161418, 1 / 60 at 0x82161294).
constexpr double kPerDay = std::bit_cast<double>(0x3EE845C8A0CE5129ull);
constexpr double kPerHour = std::bit_cast<double>(0x3F323456789ABCDFull);
constexpr double kPerMinute = std::bit_cast<double>(0x3F91111111111111ull);
constexpr double kHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);
constexpr double kDay = 86400.0;
constexpr double kHour = 3600.0;
constexpr double kMinute = 60.0;
constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);
constexpr float kHoursPerSecond = std::bit_cast<float>(0x3991A2B4u);
constexpr float kMinutesPerSecond = std::bit_cast<float>(0x3C888889u);

// The serialise node types of playerInst_s's structures.
constexpr uint32_t kNodeTime = 0xFFFFB3DBu;             // -19493 as the original passes it
constexpr int32_t kNodeHistory = -19495;
constexpr uint32_t kNodeVision = 0xFFFFB3E5u;           // -19483 as the original passes it
constexpr uint32_t kNodeSubStructure = 19;
constexpr int32_t kNodeAwardManager = 9018;
constexpr int32_t kNodeProfile = -19487;
constexpr uint32_t kNodeValue = 0xFFFFB3DCu;            // -19492 as the original passes it
constexpr uint32_t kNodeToolConfiscated = 0xFFFFB3E2u;  // -19486 as the original passes it

// The awards part a player saves as one structure (40 bytes on the guest, from the gained awards to the update flag)
// and its rich presence (12 bytes, saved empty).
constexpr uint32_t kAwardsPartSize = static_cast<uint32_t>(offsetof(playerInst_s, profile) - offsetof(playerInst_s, awardsGained));
constexpr uint32_t kRichPresenceSize = static_cast<uint32_t>(offsetof(playerInst_s, flags) - offsetof(playerInst_s, presenceMode));

// The service slot in [first, end) whose key is key, or 12.
int32_t FindSlot(int32_t first, int32_t end, int32_t key) {
  const support::supportPinataServiceWorkspace_s* services = support::supportPinataServiceGetWorkspace();
  for (int32_t slot = first; slot < end; ++slot) {
    if (static_cast<int8_t>(services->slotKeys[slot]) == key) {
      return slot;
    }
  }
  return kNoSlot;
}

// A cursor whose tool needs permissions the player lost: the tool closed (kind 3 always, kinds 1, 2, 5 and 6 when the
// player has none left), a shop marker of the first gift slot's user left, and with no permissions any other marker
// recoiled (all but modes 1, 9, 10 and 16).
void RestrictCursor(const playerInst_s* player, cursor::cursorInst_s* cursor) {
  const cursor::cursorTool_s* tool = cursor->tool;
  cursor::cursorMarker_s* marker = cursor->marker;
  if (tool != nullptr) {
    const int32_t kind = tool->type;
    const bool none = player->permissions == 0;
    if (kind == 3 || (none && (kind == 1 || kind == 2 || kind == 5 || kind == 6))) {
      cursor::cursorOpenTool(cursor, 0u);
    }
  }
  const int32_t key = cursor->sessionKey;
  if (FindSlot(0, kGiftSlots, key) == 0 && cursor::cursorMarkerGetMode(marker) == kMarkerShop) {
    cursor::cursorMarkerShopExit(marker, 0u);
  }
  if (player->permissions != 0) {
    return;
  }
  const int32_t mode = cursor::cursorMarkerGetMode(marker);
  if (mode == 1 || mode == 9 || mode == 10 || mode == 16) {
    return;
  }
  cursor::cursorMarkerRecoil(marker, 1u, 0u);
}

// An animal the player's records follow: its tag class word 0, its juice's owner 0, and (checkBody) with no body or an
// active one.
bool AnimalCounts(const avatar::avatarInst_s* animal, bool checkBody) {
  if (animal->_pinata.tagClass != 0) {
    return false;
  }
  if (checkBody) {
    const uint8_t* active = avatar::avatarInstGetResidentFlag(animal);
    if (active != nullptr && *active == 0) {
      return false;
    }
  }
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(animal);
  return juice != nullptr && juice->owner == 0;
}

// The auto stats a client player without permissions may not raise.
bool IsGuardedAutoStat(int32_t stat) {
  if (stat >= 2 && stat < 21) {
    return true;
  }
  if (stat == 22 || stat == 24 || (stat >= 25 && stat < 27) || (stat >= 29 && stat < 36)) {
    return true;
  }
  return stat == 6;
}

// The player's activity list loses activity: the entry found is closed up over and the list shortened.
void RemoveActivity(playerInst_s* player, uint32_t activity) {
  ds::dsList_s* list = player->activity->activities;
  const uint32_t count = list->listSize;
  for (uint32_t index = 0; index < count; ++index) {
    uint8_t* entry = list->base + list->blockSize * index;
    int32_t value = 0;
    std::memcpy(&value, entry, sizeof(value));
    if (value == static_cast<int32_t>(activity)) {
      const uint32_t blockSize = list->blockSize;
      uint8_t* const last = list->top - blockSize;
      if (entry < last) {
        std::memmove(entry, entry + blockSize, static_cast<size_t>(last - entry));
      }
      --list->listSize;
      list->top -= list->blockSize;
      return;
    }
  }
}

// The top pad hud (a co-op hud) shows no message any more (its message -1), when there is one.
void ClearTopCoOpHudMessage() {
  constexpr int32_t kNoMessage = -1;
  int32_t depth = static_cast<int32_t>(ui::uiGamePadHudGetCount()) - 1;
  depth = std::max(depth, 0);
  ui::uiXuiScene_s* hud = ui::uiGamePadHudGet(static_cast<uint32_t>(depth));
  if (hud != nullptr) {
    reinterpret_cast<ui::uiCoOpHud_s*>(hud)->message = kNoMessage;
  }
}

// The player a script stat is read for: the tutorial player while the tutorial or (orJustForFun) the just for fun mode
// runs and one exists, else the local player.
playerInst_s* ScriptPlayer(bool orJustForFun) {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  const bool tutorial = workspace->tutorialFlag != 0 || (orJustForFun && workspace->justForFunFlag != 0);
  if (tutorial && workspace->tutorialPlayer) {
    return workspace->tutorialPlayer;
  }
  return workspace->localPlayer;
}

uint32_t QueryStat(uint32_t stat, playerInst_s* player) {
  return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player);
}

void SetStat(uint32_t stat, uint32_t value) {
  support::supportPinataMsg_Send_CheekilySetPlayerStat(stat, value);
}

void Unlock(uint32_t stat) {
  support::supportPinataMsg_Send_SetClearPlayerStat(stat, 1u);
}

// The presence mode by where the player is.
uint32_t PresenceMode(bool justForFun) {
  const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
  if (game::gameSessionGetMode() != kGameModeGarden || session == nullptr) {
    return justForFun ? kPresenceJustForFun : 1u;
  }
  const bool competition = support::supportPinataCompetitionIsRunning() != 0;
  const uint32_t isFinal = support::supportPinataCompetitionGetStage() != 0 ? 1u : 0u;
  if (live::liveSessionInstGetMultiplayer(session) == 0) {
    return competition ? isFinal + 9 : (justForFun ? kPresenceJustForFun : 2u);
  }
  if (live::liveSessionInstGetType(session) == kSessionTypeHost) {
    return competition ? isFinal + 7 : (justForFun ? kPresenceJustForFun : 3u);
  }
  return competition ? isFinal + 5 : (justForFun ? kPresenceJustForFun : 4u);
}

// The whole units in single precision, as the original keeps them in a float register: fctid, fcfid, frsp.
float WholeUnits(double units) {
  return static_cast<float>(ml::fpu::ConvertToInt64(units - kHalf));
}

// The seconds left over after the whole units of seconds in units of perUnit seconds.
float Remainder(float seconds, double perUnit, double unit) {
  const double units = static_cast<double>(seconds) * perUnit;
  return static_cast<float>((units - static_cast<double>(WholeUnits(units))) * unit);
}

}  // namespace

// playerInstFree(player): everything the player owns freed, then the player itself.
void playerInstFree(playerInst_s* player) {
  ds::dsList2Destruct(&player->awardsGained);
  award::awardManager_s* awards = player->awMan;
  if (awards != nullptr) {
    award::awardManagerReset(awards);
    gl::glMemFree(awards);
    player->awMan = nullptr;
  }
  playerHistory_s* history = player->history;
  gl::glMemFree(history->events);
  gl::glMemFree(history);
  gl::glMemFree(player->toolConfiscated);
  playerProfileKill(&player->profile);
  pinatascript::pinatascriptPlayerActivityInst_s* activity = player->activity;
  gl::glMemFree(activity->activities);
  gl::glMemFree(activity);
  gl::glMemFree(player);
}
DETIP_NATIVE(sub_8252C148, playerInstFree);

// playerInstIsLocal(player): whether the player is this machine's active player.
int32_t playerInstIsLocal(const playerInst_s* player) {
  return playerInstGetCurrentPlayer() == player ? 1 : 0;
}
DETIP_NATIVE(sub_8252C660, playerInstIsLocal);

// playerInstHandlePermissionPipResult(a, b, result): a permission result (0 to 2) given to the prompt's player, and the
// prompt marked as answered.
void playerInstHandlePermissionPipResult(uint32_t a, uint32_t b, uint32_t result) {
  if (!(result < 3)) {
    return;
  }
  playerInst_s* player = playerInstGetFromKey(*playerGetPromptPlayerKey());
  if (player != nullptr) {
    playerInstSetPermissions(player, result);
  }
  ClearTopCoOpHudMessage();
}
DETIP_NATIVE(sub_8252D1E8, playerInstHandlePermissionPipResult);

// playerInstHandlePurchasePipResult(a, result) (name proposed): a confirmed purchase (1) for the prompt's player starts
// its net sync and takes the price from the active player; the prompt is marked as answered either way.
void playerInstHandlePurchasePipResult(uint32_t a, uint32_t result) {
  const uint8_t key = *playerGetPromptPlayerKey();
  playerInst_s* player = playerInstGetFromKey(key);
  playerInst_s* active = playerInstGetCurrentPlayer();
  if (active != nullptr && player != nullptr && static_cast<int32_t>(result) == 1) {
    const uint32_t price = static_cast<uint32_t>(support::supportPinataHelperGiveMoneyAmount());
    playerNetSyncStartupCreate(key, price);
    playerCreditsDebit(active, price);
  }
  ClearTopCoOpHudMessage();
}
DETIP_NATIVE(sub_8252D378, playerInstHandlePurchasePipResult);

// playerInstValue_Serialise(stream, value): the value as one int field (a 4 byte structure); always 1.
int32_t playerInstValue_Serialise(serialiseStream_s* stream, uint32_t* value) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(*value));
  serialise::RWInt(stream, value, "gardenValue");
  return 1;
}
DETIP_NATIVE(sub_8252D930, playerInstValue_Serialise);

// A destructor that does nothing (it only keeps this in its home slot).
void XtsNoOpDestroy(void* self) {}
DETIP_NATIVE(sub_82AB6088, XtsNoOpDestroy);

// Contextual::set_Context(self, context): the context byte stored.
void Contextual_set_Context(uint8_t* self, uint32_t context) {
  *self = static_cast<uint8_t>(context);
}
DETIP_NATIVE(sub_82AB6090, Contextual_set_Context);

// playerInstSetTime(player, time) (name proposed): the player's clock time set; for this machine's active player it is
// also sent to the session (its key byte, then the float's bits). The workspace keeps the highest of the players'
// garden times.
void playerInstSetTime(playerInst_s* player, float time) {
  player->time.playedPinataSecs = time;
  if (player == playerInstGetCurrentPlayer()) {
    playerMsgRecord_s data{};
    data.key = player->key;
    StoreWordBigEndian(data.value, std::bit_cast<uint32_t>(time));
    live::liveSessionGroupSendMessage(live::liveSessionsGetGroupZero(), kSendToAll, 0xFFFFFFFFu, 1u, kMsgPlayerTime, kMsgChannel, &data, nullptr, 0u, 0u);
  }
  const float best = player->time.playedRealSecs;
  playerInstWorkspace_s* workspace = playerGetWorkspace();
  workspace->highestTime = std::max(workspace->highestTime, best);
}
DETIP_NATIVE(sub_8252C378, playerInstSetTime);

// playerInstCalculateGardenValue(player): the worth of the garden scene's avatars (each not being deleted counted once),
// kept by the garden for the scene's tick count and stored in the player (never below 0). The excluded garden is worth
// 0. Retail quirk: a garden without a scene reads its tick count and avatars from guest address 0 on; natively it is
// worth 0.
void playerInstCalculateGardenValue(playerInst_s* player) {
  int32_t value = 0;
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden != nullptr) {
    app::appScene_s* scene = garden->scene;
    if (scene != nullptr && gl::glStringCompare(scene->sceneName, kExcludedGardenName) == 0) {
      player->gardenValue = 0;
      return;
    }
    if (scene != nullptr) {
      const uint32_t changes = scene->timer.elapsedTicks;
      if (garden->cachedGardenValueTick == changes) {
        value = garden->cachedGardenValue;
      } else {
        const auto avatarOf = [](ds::dsLinkedListNode_s* node) { return reinterpret_cast<avatar::avatarInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(avatar::avatarInst_s, avatarListNode)); };
        const auto skipDeleted = [&](ds::dsLinkedListNode_s* node) {
          while (node != nullptr && avatarOf(node)->deleteListNode.prevPtr) {
            node = node->nextPtr;
          }
          return node;
        };
        ds::dsLinkedListNode_s* node = skipDeleted(scene->obj.avatarListSentinel.nextPtr);
        while (node != nullptr) {
          ds::dsLinkedListNode_s* next = skipDeleted(node->nextPtr);
          value += support::supportPinataObjGetWorth(avatarOf(node), 0u, 0u);
          node = next;
        }
        garden->cachedGardenValueTick = changes;
        garden->cachedGardenValue = value;
      }
    }
  }
  player->gardenValue = value < 0 ? 0u : static_cast<uint32_t>(value);
}
DETIP_NATIVE(sub_8252C568, playerInstCalculateGardenValue);

// playerInstHandleKickPipResult(a, b, result) (name proposed): a confirmed kick (0) of the prompt's player: its member's
// id remembered in the sessions' kicked list (with the rejoin wait) unless it is there, and the player removed from the
// session group. The prompt is marked as answered either way. Retail quirk: without a session the original reads the
// member from guest address 0 on; natively its id is 0.
void playerInstHandleKickPipResult(uint32_t a, uint32_t b, uint32_t result) {
  uint8_t key = *playerGetPromptPlayerKey();
  if (playerInstGetFromKey(key) != nullptr && result == 0) {
    live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
    const uint64_t id = session != nullptr ? live::liveSessionInstGetMemberXuid(session, static_cast<int8_t>(key)) : 0u;
    ds::dsList2_s* kicked = live::liveSessionsGetKickedList();
    uint8_t* const top = kicked->top;
    bool listed = false;
    for (uint8_t* block = kicked->base; block < top; block += sizeof(live::liveSessionKicked_s)) {
      if (id == reinterpret_cast<const live::liveSessionKicked_s*>(block)->id) {
        listed = true;
        break;
      }
    }
    if (!listed) {
      live::liveSessionKicked_s* block = static_cast<live::liveSessionKicked_s*>(ds::dsList2Insert(kicked));
      key = *playerGetPromptPlayerKey();
      block->wait = kKickedWait;
      block->id = id;
      session = live::liveSessionsGetGroupZero();
    }
    live::liveSessionGroupRemoveByKeyOrAddress(session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr, key, nullptr, kKickReason);
  }
  ClearTopCoOpHudMessage();
}
DETIP_NATIVE(sub_8252D268, playerInstHandleKickPipResult);

// meSplitPlayedTime(seconds, days, hours, minutes, wholeSeconds): a played time in seconds split into whole days, hours
// and minutes and the whole seconds left, each written where asked (any may be null).
void meSplitPlayedTime(float seconds, float* days, float* hours, float* minutes, float* wholeSeconds) {
  const float inDay = Remainder(seconds, kPerDay, kDay);
  if (days != nullptr) {
    *days = (seconds - inDay) * kDaysPerSecond;
  }
  const float inHour = Remainder(inDay, kPerHour, kHour);
  if (hours != nullptr) {
    *hours = (inDay - inHour) * kHoursPerSecond;
  }
  const float inMinute = Remainder(inHour, kPerMinute, kMinute);
  if (minutes != nullptr) {
    *minutes = (inHour - inMinute) * kMinutesPerSecond;
  }
  if (wholeSeconds != nullptr) {
    const float fraction = inMinute - WholeUnits(static_cast<double>(inMinute));
    *wholeSeconds = inMinute - fraction;
  }
}
DETIP_NATIVE(sub_8252C448, meSplitPlayedTime);

// playerInstUpdatePresence(player) (name proposed): the player's rich presence: its mode and value (its level, or 9999
// for the just for fun mode's tutorial player in a competition) written to two entries of the user's presence queue,
// the context value (kind 3, property 0x20000002) and the mode (kind 1). Returns 1, as the original leaves in r3.
uint32_t playerInstUpdatePresence(playerInst_s* player) {
  const uint8_t pad = static_cast<uint8_t>(ui::uiSystemInstGetUserIndex());
  const bool justForFun = playerGetWorkspace()->justForFunFlag != 0;
  const uint32_t mode = PresenceMode(justForFun);
  uint32_t value = 0;
  if (mode >= kPresenceFirstCompetitionMode && justForFun && playerGetWorkspace()->tutorialPlayer.get() == player) {
    value = kJustForFunLevel;
  } else {
    value = player->level;
  }
  player->presenceValue = value;
  const uint32_t context = presence::mePresenceGetFreeEntry(pad, kPresenceEntryValue, kPresenceContextId);
  presence::presenceQueueEntry_s* contextEntry = presence::presenceGetQueueEntry(pad, context);
  contextEntry->type = static_cast<uint32_t>(kPresenceEntryValue);
  contextEntry->propertyID = kPresenceContextId;
  contextEntry->value = value;
  player->presenceMode = mode;
  const uint32_t modeIndex = presence::mePresenceGetFreeEntry(pad, kPresenceEntryMode, 0xFFFFFFFFu);
  presence::presenceQueueEntry_s* modeEntry = presence::presenceGetQueueEntry(pad, modeIndex);
  modeEntry->type = static_cast<uint32_t>(kPresenceEntryMode);
  modeEntry->context = mode;
  return 1;
}
DETIP_NATIVE(sub_8252D758, playerInstUpdatePresence);

// playerInstAlloc(key, dummy): a new player for the session key (negative for none): cleared, its times 0, its level,
// tools and points reset, its awards (its own award manager when local, none for a dummy), history, confiscated tools,
// profile, activities, permissions (2 for a local user) and presence. Local means no key, an inactive session, or a
// user of this machine.
playerInst_s* playerInstAlloc(uint8_t key, uint32_t dummy) {
  const int32_t signedKey = static_cast<int8_t>(key);
  uint32_t local = 1;
  if (signedKey > -1 && live::liveSessionInstIsInactive(0u) == 0) {
    local = live::liveSessionInstIsUserLocal(0u, key) != 0 ? 1u : 0u;
  }
  playerInst_s* player = static_cast<playerInst_s*>(gl::glMemAllocCleared(sizeof(playerInst_s)));
  playerInstTime_s& time = player->time;
  time.playedPinataSecs = 0.0f;
  player->key = key;
  time.playedRealSecs = 0.0f;
  player->level = 0;
  time.playedRealSecsCouchSocial = 0.0f;
  player->points = 0;
  time.playedRealSecsOnline = 0.0f;
  player->credits = 0;
  time.playedRealSecsOnlineFullGarden = 0.0f;
  time.playedRealSecsLongestSessionOnline = 0.0f;
  time.playedRealSecsCurrentSessionOnline = 0.0f;
  playerLevelReset(player);
  player->updateTime = 0;
  if (dummy != 0) {
    player->awMan = nullptr;
    player->update = 0;
  } else {
    if (local != 0) {
      award::awardManager_s* manager = static_cast<award::awardManager_s*>(gl::glMemAlloc(sizeof(award::awardManager_s)));
      manager->awardListSentinel.prevPtr = nullptr;
      manager->awardListSentinel.nextPtr = nullptr;
      manager->currentNodePtr = nullptr;
      player->awMan = manager;
    }
    player->update = 0;
    ds::dsList2ConstructX(&player->awardsGained, sizeof(award::awardId_s), kAwardsGrowth, 0);
  }
  playerHistory_s* history = static_cast<playerHistory_s*>(gl::glMemAlloc(sizeof(playerHistory_s)));
  history->events = ds::dsListAllocX(sizeof(playerHistory_Unit_s), kHistoryGrowth);
  player->history = history;
  player->toolConfiscated = static_cast<playerToolConfiscated_s*>(gl::glMemAlloc(sizeof(playerToolConfiscated_s) * kPlayerTools));
  playerToolReset(player);
  player->pointsValid = 1;
  meSetPlayerPoints(player, 0u, 1u);
  playerProfileInit(&player->profile, (signedKey == 0 ? 1u : 0u) | local);
  playerAwardsCreateAwards(player, static_cast<int32_t>(local));
  player->unknown_1E68 = 0;
  player->activity = pinatascript::pinatascriptPlayerActivityInstInit();
  player->flags = 0;
  player->syncedFlag = 0;
  player->permissions = live::liveSessionInstIsUserLocal(0u, key) != 0 ? kPermissionsLocal : 0u;
  player->presenceMode = 0;
  player->presenceValue = 0xFFFFFFFFu;
  player->presenceTimer = kPresenceStart;
  playerInstUpdatePresence(player);
  return player;
}
DETIP_NATIVE(sub_8252BF70, playerInstAlloc);

// playerInstSaveToProfile(player, desc): the player written into a save's description, one component at a time: its
// profile's script avatar, alerts, each gained award (its names and stats aid), lines heard, shop unlockables, garden
// width, credits (999999999 for the just for fun mode's tutorial player), history events, times, wildcard cards,
// points, most valuable pinatas, label, and the audio volumes and gamma. (The original's second argument is not read.)
void playerInstSaveToProfile(playerInst_s* player, desc::descList_s* desc) {
  profileInst_s* profile = player->profile;
  const support::supportPinataLabelRawData_s* label = &profile->label;
  playerConversations_s* conversations = profile->conversations;
  playerAlerts_s* alerts = profile->alerts;
  const uint32_t credits = IsJustForFunPlayer(player) ? kJustForFunCredits : player->credits;
  ui::uiGameShopUnlockablesManagerInst_s* unlockables = profile->unlockables;
  const playerMVPInst_s* mvp = profile->mvp;
  desc::descAddPinatascriptAvatar(profile, 0u, desc);
  playerAlertsSave(alerts, desc);
  for (const uint8_t* block = player->awardsGained.base; block < player->awardsGained.top.get(); block += player->awardsGained.blockSize) {
    const award::awardId_s* award = reinterpret_cast<const award::awardId_s*>(block);
    uint8_t* component = desc::descComAdd(desc, kSaveAward.type, kSaveAward.version);
    if (component == nullptr) {
      continue;
    }
    descComAward_s* data = reinterpret_cast<descComAward_s*>(component + desc::kDescComData);
    libcmt::strncpy_s(data->catId, award::kCategoryIdSize, award->catId.string, award::kCategoryIdSize - 1);
    libcmt::strncpy_s(data->name, award::kAwardNameSize, award->string, award::kAwardNameSize - 1);
    std::memcpy(data->aid, award->aid, sizeof(data->aid));
  }
  playerConversationsSave(conversations, desc);
  ui::uiGameShopUnlockablesManagerInstSave(unlockables, 0u, desc);
  uint8_t* selection = desc::descComAdd(desc, kSaveSelection.type, kSaveSelection.version);
  if (selection != nullptr) {
    *reinterpret_cast<int32_t*>(selection + desc::kDescComData) = profile->gardenWidth;
  }
  uint8_t* creditsComponent = desc::descComAdd(desc, kSaveCredits.type, kSaveCredits.version);
  if (creditsComponent != nullptr) {
    *reinterpret_cast<uint32_t*>(creditsComponent + desc::kDescComData) = credits;
  }
  playerSaveEvents_s events{};
  events.desc = desc;
  events.mask = 0;
  events.unknown_08 = 0;
  ds::dsListIterateAll(player->history->events, meSaveEvents, &events);
  uint8_t* times = desc::descComAdd(desc, kSaveTimes.type, kSaveTimes.version);
  if (times != nullptr && static_cast<void*>(times + desc::kDescComData) != static_cast<void*>(&player->time)) {
    std::memcpy(times + desc::kDescComData, &player->time, sizeof(player->time));
  }
  uint8_t* vision = desc::descComAdd(desc, kSaveVision.type, kSaveVision.version);
  if (vision != nullptr && static_cast<void*>(vision + desc::kDescComData) != static_cast<void*>(&player->vision)) {
    std::memcpy(vision + desc::kDescComData, &player->vision, sizeof(player->vision));
  }
  uint8_t* points = desc::descComAdd(desc, kSavePoints.type, kSavePoints.version);
  if (points != nullptr) {
    descComPoints_s* data = reinterpret_cast<descComPoints_s*>(points + desc::kDescComData);
    data->points = player->points;
    data->pendingPoints = player->pendingPoints;
    data->pointsValid = player->pointsValid;
  }
  playerMVPSave(mvp, desc);
  if (label != nullptr) {
    uint8_t* labelComponent = desc::descComAdd(desc, kSaveLabel.type, kSaveLabel.version);
    if (labelComponent != nullptr && static_cast<const void*>(labelComponent + desc::kDescComData) != static_cast<const void*>(label)) {
      std::memcpy(labelComponent + desc::kDescComData, label, sizeof(*label));
    }
  }
  uint8_t* settings = desc::descComAdd(desc, kSaveSettings.type, kSaveSettings.version);
  if (settings != nullptr) {
    descComSettings_s* data = reinterpret_cast<descComSettings_s*>(settings + desc::kDescComData);
    const float* volumes = desc::descAudioVolumesGet();
    data->volumes[0] = volumes[0];
    const float third = volumes[2];
    const float second = volumes[1];
    data->volumes[2] = third;
    data->volumes[1] = second;
    const draw::drawGamma_s* gamma = draw::drawGetGamma();
    data->gammaChanged = gamma->changed;
    data->contrast = gamma->contrast;
    data->brightness = gamma->brightness;
  }
}
DETIP_NATIVE(sub_8252D440, playerInstSaveToProfile);

// playerInstReset() (the IDA name; it sets up a new game's script stats): the just for fun mode unlocks the basics;
// otherwise the shovel and spades get at least level 2 (the first spade 2, or 3 for a game played before), the watering
// can at least 1, and a first game unlocks the packet and all four watering can levels. Then the wand's three levels and
// the how tos, the just for fun mode's own unlocks, and for a first game the starting points (given now when the
// player's points are valid, else made pending), game event 12, the start level and the first unlocks.
void playerInstReset_82593398() {
  const playerInstWorkspace_s* workspace = playerGetWorkspace();
  if (workspace->justForFunFlag != 0) {
    support::supportPinataScriptUnlockBasics();
  } else {
    if (QueryStat(kStatShovel, ScriptPlayer(false)) < 2) {
      SetStat(kStatShovel, 2);
    }
    if (QueryStat(kStatWateringCan, ScriptPlayer(true)) == 0) {
      SetStat(kStatWateringCan, 1);
    }
    const uint32_t spade = (support::supportPinataTagIsUsable(kTagPlayedBefore) == 0 ? 1u : 0u) + 2;
    if (spade > QueryStat(kStatSpadeA, ScriptPlayer(true))) {
      SetStat(kStatSpadeA, spade);
    }
    if (QueryStat(kStatSpadeB, ScriptPlayer(true)) < 2) {
      SetStat(kStatSpadeB, 2);
    }
    if (support::supportPinataTagIsUsable(kTagPlayedBefore) == 0) {
      Unlock(kStatPacket);
      for (uint32_t level = 1; level <= 4; ++level) {
        SetStat(kStatWateringCan, level);
      }
    }
  }
  for (const uint32_t stat : kUnlockedAlways) {
    Unlock(stat);
  }
  for (uint32_t level = 1; level <= 3; ++level) {
    SetStat(kStatWand, level);
  }
  for (const uint32_t stat : kUnlockedAfterWand) {
    Unlock(stat);
  }
  support::supportPinataScriptUnlockAllHowTos();
  if (workspace->justForFunFlag != 0) {
    for (const uint32_t stat : kUnlockedJustForFun) {
      Unlock(stat);
    }
  }
  if (support::supportPinataTagIsUsable(kTagPlayedBefore) != 0) {
    return;
  }
  playerInst_s* player = ScriptPlayer(true);
  const uint32_t points = (*playerLevelGetPointsTable())->levels[kStartLevel].points;
  if (player->pointsValid != 0) {
    meSetPlayerPoints(player, points, 1u);
  } else {
    player->pendingPoints = points;
  }
  support::supportPinataGameEvent_s event{};
  event.type = kGameEventStart;
  event.alert[0] = kGameEventStart;
  support::supportPinataMsg_Send_GameEvent(&event);
  SetStat(kStatStartLevel, kStartLevel);
  for (const uint32_t stat : kUnlockedFirstGame) {
    Unlock(stat);
  }
}
DETIP_NATIVE(sub_82593398, playerInstReset_82593398);

// playerInstSetPermissions(player, permissions): the player's permissions changed, when the garden scene is there: every
// scene told (message 702 with the player); for this machine's player a chat line about it when its member is
// connected, the cursors' tools and markers it may no longer use closed (below 2), and the ui refreshed. A host then
// sends the permissions and, for a player left without, takes back the store, the gift service (also slot 6 with
// permissions 1) and the shop service the player held. (The original leaves the last call's r3; nothing reads it.)
void playerInstSetPermissions(playerInst_s* player, uint32_t permissions) {
  app::appScene_s* scene = garden::gardenMainGetGardenScene();
  if (player->permissions == permissions) {
    return;
  }
  player->permissions = permissions;
  if (scene == nullptr) {
    return;
  }
  playerMsgPermissions_s msg;
  obj::objMsgInit(&msg.header, kMsgPermissionsChanged);
  msg.player = player;
  app::appSceneSendMsgToAllSceneControllersInAllScenes(&msg.header);
  app::appSceneUnit_s* const units = app::appSceneGetWorkspace()->scenes;
  for (int32_t unit = app::kAppSceneUnitCount - 1; unit >= 0; --unit) {
    app::appScene_s* unitScene = units[unit].scene;
    if (unitScene != nullptr) {
      scene::sceneObjMsgSendToAllInScene(unitScene, &msg.header);
    }
  }
  if (playerInstIsLocal(player) != 0) {
    const live::liveSessionInst_s* session = live::liveSessionsGetGroupZero();
    if (session != nullptr) {
      const uint8_t localKey = live::liveSessionInstGetOwnMember(session);
      if (live::liveSessionInstIsMemberConnected(session, localKey) != 0) {
        ui::uiLocTextArgList_s* args = ui::uiLocTextArgListInit();
        const char16_t* tag = live::liveSessionGroupUserGetTag(0u, localKey);
        ui::uiLocTextArgListAddTextArg(args, tag, kTextArgKind);
        uint32_t line = 0;
        if (permissions < 3) {
          line = kPermissionsChatLine + permissions;
        }
        game::gameEventSendCharacterFromTableArgList(kPermissionsChatTable, line, nullptr, nullptr, nullptr, args, 1u);
        ui::uiLocTextArgListRelease(args);
      }
    }
    if (player->permissions < 2) {
      for (uint32_t index = 0; index < 2; ++index) {
        cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(scene);
        cursor::cursorInst_s* cursor = index == 0 ? cursors->main.get() : cursors->couch.get();
        if (cursor != nullptr) {
          RestrictCursor(player, cursor);
        }
      }
    }
    ui::HarvestMenu__MeUpdateAcceptAbility();
    uiRefreshMsg_s refreshA;
    obj::objMsgInit(&refreshA.header, kMsgUiRefreshA);
    refreshA.value = 1;
    ui::uiSystemMessageHandler(&refreshA);
    obj::objMsg_s refreshB;
    obj::objMsgInit(&refreshB, kMsgUiRefreshB);
    ui::uiSystemMessageHandler(&refreshB);
  }
  if (live::liveSessionInstIsHosting(0u) == 0) {
    return;
  }
  const uint8_t key = player->key;
  playerNetSyncSendPermissions(player);
  if (player->permissions == 0 && static_cast<int8_t>(entity::scenecontrol::entitySceneControlPinataStoreGetInteractionState()) == static_cast<int8_t>(key)) {
    entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
    entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(-2);
  }
  const int32_t signedKey = static_cast<int8_t>(key);
  const int32_t giftSlot = FindSlot(0, kGiftSlots, signedKey);
  const int32_t shopSlot = FindSlot(kShopSlotFirst, kShopSlotEnd, signedKey);
  const uint32_t now = player->permissions;
  if ((now == 0 || (now == 1 && giftSlot == kSlotGuestAllowed)) && giftSlot != kNoSlot) {
    const int32_t slot = FindSlot(0, kGiftSlots, signedKey);
    support::supportPinataServiceNetSync_meSendKickUser(key, static_cast<uint32_t>(slot));
    support::supportPinataShopNetSyncRollbackForUser(key);
    ds::dsList2_s& list = support::supportPinataServiceGetWorkspace()->lists[slot];
    uint8_t* const first = list.base;
    list.listSize = 0;
    list.top = first;
    support::supportPinataServiceSetServiceInUse(0u, static_cast<uint32_t>(giftSlot), kServiceNobody);
  }
  if (player->permissions == 0 && shopSlot != kNoSlot) {
    const int32_t slot = FindSlot(kShopSlotFirst, kShopSlotEnd, signedKey);
    support::supportPinataServiceNetSync_meSendKickUser(key, static_cast<uint32_t>(slot));
    support::supportPinataServiceSetServiceInUse(0u, static_cast<uint32_t>(shopSlot), kServiceNobody);
  }
  playerMainReassessHighScores();
}
DETIP_NATIVE(sub_8252CCC0, playerInstSetPermissions);

// playerInstSendMessage(player, msg): a message to the player: its animals' records (most valuable pinata entries, a
// name copied in, values changed), its script stats (query, set, increment, by stat or by an animal tag's auto stat),
// its activity list, and a scene leaving the tool reset scene resets its tools. Returns what the original leaves in r3
// where that is a value (a stat asked for, a stat's new value, the name copy's result, the client test); where it is a
// pointer (the player for a message it ignores, the last call's block), 0.
uint32_t playerInstSendMessage(playerInst_s* player, void* msg) {
  if (player == nullptr) {
    return 0;
  }
  const int32_t id = static_cast<int32_t>(static_cast<obj::objMsg_s*>(msg)->id);
  profileInst_s* profile = player->profile;
  playerMsgAnimal_s* animalMsg = static_cast<playerMsgAnimal_s*>(msg);
  playerMsgStat_s* statMsg = static_cast<playerMsgStat_s*>(msg);
  playerMsgAutoStat_s* autoMsg = static_cast<playerMsgAutoStat_s*>(msg);
  switch (id) {
    case kMsgAnimalRenamed: {
      avatar::avatarInst_s* animal = animalMsg->animal;
      if (!AnimalCounts(animal, true)) {
        return 0;
      }
      if (mePlayerMVPCanCountAnimal(animal) == 0) {
        return 0;
      }
      playerMVPEntry_s* entry = playerMVPGetAnimalEntry(player->profile->mvp, animal);
      if (entry == nullptr) {
        return 0;
      }
      const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(animal));
      if (name == nullptr) {
        name = pinataobj::pinataobjGetLocName(animal->_pinata.tag);
      }
      return static_cast<uint32_t>(libcmt::wcsncpy_s(entry->name, kMVPNameCharacters, name, kMVPNameCharacters - 1));
    }
    case kMsgAnimalValueChanged: {
      avatar::avatarInst_s* animal = animalMsg->animal;
      if (!AnimalCounts(animal, true)) {
        return 0;
      }
      playerMVPAnimalValueChanged(player->profile->mvp, animal);
      return 0;
    }
    case kMsgAnimalStatsReset: {
      avatar::avatarInst_s* animal = animalMsg->animal;
      if (!AnimalCounts(animal, false)) {
        return 0;
      }
      if (mePlayerMVPCanCountAnimal(animal) == 0) {
        return 0;
      }
      playerMVPEntry_s* entry = playerMVPGetAnimalEntry(player->profile->mvp, animal);
      if (entry == nullptr) {
        return 0;
      }
      gl::glMemClear1(entry->globalId, 0, sizeof(entry->globalId));
      entry->gameId.id = 0;
      entry->gameId.key = 0xFF;
      entry->gameId.unknown_03 = 0;
      entry->gameId.save = 0;
      return 0;
    }
    case kMsgAnimalProfileValue: {
      avatar::avatarInst_s* animal = animalMsg->animal;
      if (!AnimalCounts(animal, false)) {
        return 0;
      }
      playerProfileNotifyAnimalValueChanged(profile, animal, animalMsg->changed);
      return 0;
    }
    case kMsgSetClearStat:
      return pinatascript::pinatascriptPlayerStatInstSetStat(profile->stats, statMsg->stat, statMsg->value != 0 ? 1u : 0u, 1u, player);
    case kMsgQueryStat: {
      uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(profile->stats, statMsg->stat);
      value = cheats::cheatsShopStatAnswer(statMsg->stat, value);  // native only: the cheat Unlock All Shops (game/cheats)
      statMsg->value = value;
      return value;
    }
    case kMsgIncrementStat: {
      pinatascript::pinatascriptPlayerStatInst_s* stats = profile->stats;
      if (statMsg->value != 0) {
        return pinatascript::pinatascriptPlayerStatInstIncrementStat(stats, statMsg->stat, player);
      }
      const uint32_t stat = statMsg->stat;
      const uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(stats, stat);
      if (value == 0) {
        return 0;
      }
      return pinatascript::pinatascriptPlayerStatInstSetStat(stats, stat, value - 1, 1u, player);
    }
    case kMsgSetStat:
      return pinatascript::pinatascriptPlayerStatInstSetStat(profile->stats, statMsg->stat, statMsg->value, 1u, player);
    case kMsgSetAutoStat: {
      const uint32_t value = autoMsg->value;
      const int32_t baseTag = support::supportPinataAnimalGetBaseTag(autoMsg->tag);
      const uint32_t stat = pinatascript::pinatascriptPlayerStatInstGetAutoStat(autoMsg->stat, baseTag);
      return pinatascript::pinatascriptPlayerStatInstSetStat(player->profile->stats, stat, value, 1u, player);
    }
    case kMsgActivity: {
      playerMsgActivity_s* activityMsg = static_cast<playerMsgActivity_s*>(msg);
      if (activityMsg->add != 0) {
        const uint32_t activity = activityMsg->activity;
        ds::dsListInsertAndSetBlock(&player->activity->activities, &activity);
        return 0;
      }
      RemoveActivity(player, activityMsg->activity);
      return 0;
    }
    case kMsgQueryActivity: {
      const ds::dsList_s* list = player->activity->activities;
      uint32_t last = 0;
      std::memcpy(&last, list->top - list->blockSize, sizeof(last));
      static_cast<playerMsgActivity_s*>(msg)->activity = last;
      return 0;
    }
    case kMsgIncrementAutoStat: {
      pinatascript::pinatascriptPlayerStatInst_s* stats = profile->stats;
      if (autoMsg->value != 0) {
        const int32_t autoStat = static_cast<int32_t>(autoMsg->stat);
        const int32_t baseTag = support::supportPinataAnimalGetBaseTag(autoMsg->tag);
        const uint32_t stat = pinatascript::pinatascriptPlayerStatInstGetAutoStat(static_cast<uint32_t>(autoStat), baseTag);
        const uint32_t client = live::liveSessionInstIsClient(0u);
        if (client != 0 && player->permissions == 0 && IsGuardedAutoStat(autoStat)) {
          return client;
        }
        return pinatascript::pinatascriptPlayerStatInstIncrementStat(stats, stat, player);
      }
      const int32_t baseTag = support::supportPinataAnimalGetBaseTag(autoMsg->tag);
      const uint32_t stat = pinatascript::pinatascriptPlayerStatInstGetAutoStat(autoMsg->stat, baseTag);
      const uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(stats, stat);
      if (value == 0) {
        return 0;
      }
      return pinatascript::pinatascriptPlayerStatInstSetStat(stats, stat, value - 1, 1u, player);
    }
    case kMsgQueryAutoStat: {
      const uint32_t stat = pinatascript::pinatascriptPlayerStatInstGetAutoStat(autoMsg->stat, autoMsg->tag);
      const uint32_t value = pinatascript::pinatascriptPlayerStatInstGetStat(player->profile->stats, stat);
      autoMsg->value = value;
      return value;
    }
    case kMsgSceneLeft: {
      const app::appScene_s* scene = static_cast<playerMsgScene_s*>(msg)->scene;
      if (scene == nullptr) {
        return 0;
      }
      for (app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
        if (unit.scene.get() == scene) {
          if (unit.id == kSceneIdToolReset) {
            playerToolReset(player);
          }
          return 0;
        }
      }
      return 0;
    }
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8252C6B8, playerInstSendMessage);

// playerInstTime_Serialise(stream, time): the seven played time counters. Returns 1.
int32_t playerInstTime_Serialise(serialiseStream_s* stream, playerInstTime_s* time) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerInstTime_s));
  serialise::RWFloat(stream, &time->playedPinataSecs, "playedPinataSecs");
  serialise::RWFloat(stream, &time->playedRealSecs, "playedRealSecs");
  serialise::RWFloat(stream, &time->playedRealSecsCouchSocial, "playedRealSecsCouchSocial");
  serialise::RWFloat(stream, &time->playedRealSecsOnline, "playedRealSecsOnline");
  serialise::RWFloat(stream, &time->playedRealSecsOnlineFullGarden, "playedRealSecsOnlineFullGarden");
  serialise::RWFloat(stream, &time->playedRealSecsLongestSessionOnline, "playedRealSecsLongestSessionOnline");
  serialise::RWFloat(stream, &time->playedRealSecsCurrentSessionOnline, "playedRealSecsCurrentSessionOnline");
  return 1;
}
DETIP_NATIVE(sub_8252D9C8, playerInstTime_Serialise);

// playerInst_Serialise(stream, player): the whole player: a read first takes the local player's key (0xFF without one),
// then the values, times, history, wildcard cards, awards, profile, garden value, confiscated tools (a read allocates
// them, and makes the activities) and the rich presence (saved empty). Returns 1.
int32_t playerInst_Serialise(serialiseStream_s* stream, playerInst_s* player) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, sizeof(playerInst_s));
  if (IsReading(stream)) {
    const playerInst_s* local = playerGetWorkspace()->localPlayer;
    player->key = local != nullptr ? local->key : 0xFFu;
  }
  serialise::RWInt(stream, &player->credits, "credits");
  serialise::RWBool(stream, &player->pointsValid, "pointsValid");
  serialise::RWInt(stream, &player->pendingPoints, "pendingPoints");
  serialise::RWInt(stream, &player->points, "points");
  serialise::RWInt(stream, &player->level, "level");
  serialise::RWInt(stream, &player->category, "category");
  serialise::RWInt(stream, &player->permissions, "permissions");
  serialise::RWBool(stream, &player->updateTime, "updateTime");
  serialise::RWStructure(stream, &player->time, "time", kNodeTime, 1u, playerInstTime_Serialise);
  SerialiseOwnedStructure(stream, &player->history, "history", kNodeHistory, sizeof(playerHistory_s), playerHistory_Serialise);
  serialise::RWStructure(stream, &player->vision, "vision", kNodeVision, 1u, playerWildcards_Serialise);
  SerialiseSubStructure(stream, &player->awardsGained, "awards", kNodeSubStructure, kAwardsPartSize, [&] {
    serialise::serialiseStreamSetStructureSizeIfUnset(stream, kAwardsPartSize);
    for (uint8_t* award = ds::dsList2SerialiseInitX(stream, &player->awardsGained, sizeof(award::awardId_s), "awardsGained"); award != nullptr; award = ds::dsList2SerialiseLoopX(stream, &player->awardsGained, award)) {
      award::awardId_Serialise(stream, reinterpret_cast<award::awardId_s*>(award));
    }
    SerialiseOwnedStructure(stream, &player->awMan, "awMan", kNodeAwardManager, sizeof(award::awardManager_s), award::awardManager_Serialise);
    serialise::RWInt(stream, &player->playedHours, "playedHours");
    serialise::RWInt(stream, &player->playedDays, "playedDays");
    serialise::RWBool(stream, &player->update, "update");
  });
  SerialiseOwnedStructure(stream, &player->profile, "profile", kNodeProfile, sizeof(profileInst_s), playerProfileInst_Serialise);
  serialise::RWStructure(stream, &player->gardenValue, "value", kNodeValue, 1u, playerInstValue_Serialise);
  // The confiscated tools: a read allocates them first; each is a member structure, in a serialising loop.
  if (IsReading(stream)) {
    player->toolConfiscated = static_cast<playerToolConfiscated_s*>(gl::glMemAlloc(sizeof(playerToolConfiscated_s) * kPlayerTools));
  }
  if (player->toolConfiscated) {
    stream->isSerialisingLoop = 1;
    for (uint32_t tool = 0; tool < kPlayerTools; ++tool) {
      serialise::RWStructure(stream, &player->toolConfiscated[tool], "toolConfiscated", kNodeToolConfiscated, 1u, playerToolConfiscated_Serialise);
    }
    stream->isSerialisingLoop = 0;
  }
  if (IsReading(stream)) {
    player->activity = pinatascript::pinatascriptPlayerActivityInstInit();
  }
  SerialiseSubStructure(stream, &player->presenceMode, "richPresenceState", kNodeSubStructure, kRichPresenceSize, [&] { serialise::serialiseStreamSetStructureSizeIfUnset(stream, kRichPresenceSize); });
  return 1;
}
DETIP_NATIVE(sub_8252DC38, playerInst_Serialise);

}  // namespace detip::native::player
