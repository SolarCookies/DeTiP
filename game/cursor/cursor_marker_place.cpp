// cursor_marker_place, native: the marker's placing (stage 1 game/cursor/cursor_marker.cpp): the bundles of an item to
// place loaded and the item made and picked up once they are, the post office's crate delivered, picked up and dropped
// (asking the host when this box is a client), planting, the target change, the path object that keeps the A* clear of
// what the marker carries and moving avatars out of its way, directing a carried pinata towards a target, and the
// host's reply to a request the marker waits on.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_mind.h"
#include "game/actor/actor_strategy_types.h"
#include "game/actor/actor_types.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_place_pending.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_netsync.h"
#include "game/cursor/cursor_netsync_pending.h"
#include "game/cursor/cursor_netsync_support.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_money/entity_avatar_pinata_money.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seed/entity_avatar_pinata_seed_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/garden/garden.h"
#include "game/garden/garden_access.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_pinata_astar.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_game.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

namespace online = platform::online;
using avatar::avatarInst_s;
using pinatajuice::pinatajuiceInst_s;

// ---------------------------------------------------------------------------------------------------------------------
// What the marker's placing shares
// ---------------------------------------------------------------------------------------------------------------------

// The tag classes these functions tell apart: an animal, a crate (the storage crate a pinata is directed into), money,
// a seed and a seed hole (the planting target); the class of a contract, which a remote cursor never targets; and the
// class that matches every class.
constexpr int32_t kClassAnimal = 0;
constexpr int32_t kClassContract = 9;
constexpr int32_t kClassCrate = 10;
constexpr int32_t kClassMoney = 22;
constexpr int32_t kClassSeed = 28;
constexpr int32_t kClassSeedHole = 29;
constexpr int32_t kClassAny = 46;

// The class type (util::TagClassType) of the classes a talking pinata belongs to.
constexpr int32_t kClassTypeAnimal = 1;

// The garden region (gardenRegionId_Garden) a pinata is directed in.
constexpr int32_t kRegionGarden = 3;

// The juice owners the marker gives back once it lets go of what it carries: held by a cursor (8) and bought from a
// shop (15).
constexpr int32_t kOwnerCursor = 8;
constexpr int32_t kOwnerBought = 15;

// The create argument of an item placed as an avatar (its defaults applied, its strategy left alone), and the strategy a
// placed pinata is given otherwise.
constexpr uint32_t kPlaceArgumentAvatar = 15;
constexpr uint32_t kStrategyPlaced = 1141;

// The modes an item to place moves the marker on to (cursorMarker_s.placeMode): carry (2, 20), place (5) or buy (10).
constexpr uint32_t kPlaceModeCarry = 2;
constexpr uint32_t kPlaceModePlace = 5;
constexpr uint32_t kPlaceModeBuy = 10;
constexpr uint32_t kPlaceModeCarryPlaced = 20;

// The abilities the placed item is given: whether it may be bought (7) and placed (16).
constexpr uint32_t kAbilityBuy = 7;
constexpr uint32_t kAbilityPlaceable = 16;

// A coin's mode once placed (it rises).
constexpr uint32_t kMoneyModePlaced = 9;

// A placed seed's modes: the mode a scene insert puts it in (2), and the mode it takes once landed: growing as Big
// Brother allows (8) or not (4).
constexpr int32_t kSeedModeInserted = 2;
constexpr int32_t kSeedModeGrowing = 8;
constexpr int32_t kSeedModeWaiting = 4;

// How far above the cursor a placed seed starts.
constexpr float kPlantRaise = 2.0f;  // 0x820E6F80

// The delivered crate: a delivery's gift flag (+40 of its crate table entry) opens it, and the properties it is given
// (delivered, and open for a gift; the drop sends the open one to the host). The marker's mode change is told 13 with
// the delivery mode.
constexpr uint32_t kDeliveryGift = 0x2;
constexpr uint32_t kCrateDelivered = 0x2;
constexpr uint32_t kCrateOpen = 0x4;
constexpr uint32_t kDeliverModeArgument = 13;

// The cursor's request to the host to take its crate (message 469, on channel 4), and the ui told the crate dropped
// (message 699: the crate, then its index in the crate table).
constexpr uint32_t kMsgDropCrate = 469;
constexpr uint32_t kDropCrateChannel = 4;
constexpr uint32_t kMsgCrateDropped = 699;

// The player activity of carrying, cleared once the crate is down.
constexpr uint32_t kActivityCarrying = 2;

// The ability query (292) a pinata is asked whether it goes into a crate with (ability 122).
constexpr uint32_t kMsgAbilityQuery = 292;
constexpr uint32_t kAbilityIntoCrate = 122;

// The player stats that decide whether a pinata may be sent to a target itself (9032 bars it unless 9170 is set), and
// the one sending it sets.
constexpr uint32_t kStatDirectGate = 9032;
constexpr uint32_t kStatDirectAllowed = 9170;
constexpr uint32_t kStatDirected = 9070;

// The marker's action group of the head cam (a pinata is directed to the target's interact position for the cursor).
constexpr int32_t kActionGroupHeadCam = 3;

// The marker's modes the host's reply moves it to.
constexpr uint32_t kModeCombined = kMarkerModeCombined;
constexpr uint32_t kModeOuter = kMarkerModeOuter;
constexpr uint32_t kModePackCrate = kMarkerModePackCrate;
constexpr uint32_t kModeUnpackCrate = kMarkerModeUnpackCrate;

// The mode the marker is set to with (cursorMarkerSetMarkerMode's second word) after a refused reply or a lost avatar.
constexpr uint32_t kModeArgumentReset = 3;

// The kinds of request a client waits on the host for (cursorMarker_s.request.kind).
enum RequestKind : uint32_t {
  kRequestOuter = 0,
  kRequestCarry = 1,
  kRequestShopBuy = 2,
  kRequestShopSell = 3,
  kRequestPack = 4,
  kRequestUnpack = 5,
};

// The shop a reply opens: buying (kind 0 with the tool kind 2) and selling (kind 2 with 1), in no scene of its own.
constexpr int32_t kShopKindBuy = 0;
constexpr int32_t kShopToolBuy = 2;
constexpr int32_t kShopKindSell = 2;
constexpr int32_t kShopToolSell = 1;
constexpr uint32_t kShopSceneNone = 0xFFFFFFFFu;

// The message every avatar under what the marker carries is told to move out of the way with.
constexpr uint32_t kMsgGetOutOfMyWay = 573;

// The search for those avatars: any avatar (the class type 0 matches all), only pinatas of the first class type, in
// the garden (0x820E897C), the closest first.
constexpr uint32_t kSearchAnyClassType = 0;
constexpr uint32_t kSearchTypeOne = 1;
constexpr uint32_t kSearchClosest = 1;
constexpr scene::scenePinataSearchFlags_s kSearchInGarden = {0, scene::kSearchLocationGarden, 0};

// The path object of what the marker carries: its flags (1, 33 when flagged), its flight model, the surfaces it is
// affected by and its representation.
constexpr uint32_t kPathFlags = 1;
constexpr uint32_t kPathFlagsFlagged = 33;
constexpr uint32_t kPathFlightModel = 0;
constexpr uint32_t kPathSurfaces = 1;
constexpr uint32_t kPathRepresentation = 1;

// The can do count an item to place holds while it loads (and the tutorial's set it counts in).
constexpr uint32_t kCanDoPlacing = marker_util::kCanDoPlacing;

// The can do set the talking pinatas' count is in (+232 of a set: above 0, a talking pinata is not targeted).
constexpr uint32_t kCanDoTalking = 232;

// The tutorial's pinata (tag 734), which a released tutorial never targets, and the tags a remote cursor never
// targets.
constexpr int32_t kTagTutorialPinata = 734;
constexpr int32_t kTagRemoteBarredA = 906;
constexpr int32_t kTagRemoteBarredB = 917;

// The tag class of an avatar, as the signed word the original compares.
int32_t ClassOf(const avatarInst_s* avatar) {
  return static_cast<int32_t>(avatar->_pinata.tagClass);
}

// A member of an avatar's stats record (its juice's stats unit's data), 0 without a juice or a unit. The original reads
// the guest's low memory at the member's offset itself without them.
template <typename T>
uint32_t StatsMember(avatarInst_s* avatar, T stats::statsCommon_s::* member) {
  const pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return 0;
  }
  return static_cast<uint32_t>(juice->statsUnit->common.get()->*member);
}

// The juice's landing flags (+0x324, unknown_1C[1] of its speech events) marked: bit 0, the box placed it.
void MarkPlaced(avatarInst_s* avatar) {
  pinatajuice::JuiceOf(avatar)->speechevents.unknown_1C[1] |= 1u;
}

// The cursor's session key byte, as the word the messages take.
uint32_t SessionKey(const cursorInst_s* cursor) {
  return static_cast<uint8_t>(cursor->sessionKey);
}

// The scene's cursors of the marker's cursor's scene, null without a scene.
cursorMain_s* MarkerSceneCursors(cursorMarker_s* marker) {
  return util::SceneCursors(marker->cursor->base.scene);
}

// The can do set of the marker's scene (the sub garden's index, 0 outside one) and whether its counts are held there:
// always outside a sub garden, inside one only while the tutorial's set in use is the first (stage 1's
// RaiseTutorialCounts and the lowering stage 1 inlines).
bool CanDoSetOfScene(cursorMarker_s* marker, uint32_t* set) {
  const int32_t sub = support::supportSceneIsThisASubGardenScene(marker->cursor->base.scene);
  *set = static_cast<uint32_t>(sub);
  return sub == 0 || ui::uiGameCanDoGetCurrentSet() == 1;
}

void RaiseCanDoForScene(cursorMarker_s* marker, uint32_t offset) {
  uint32_t set = 0;
  if (CanDoSetOfScene(marker, &set)) {
    marker_util::RaiseCanDo(set, offset);
  }
}

void LowerCanDoForScene(cursorMarker_s* marker, uint32_t offset) {
  uint32_t set = 0;
  if (CanDoSetOfScene(marker, &set)) {
    marker_util::LowerCanDo(set, offset);
  }
}

// The shop state the marker starts placing or delivering with: the player who pays, the shop, the cost, and nothing
// marked yet.
void StartShopping(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t cost) {
  marker->shopPlayer = player;
  marker->shop = static_cast<entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s*>(owner);
  marker->shopCost = cost;
  marker->shopTotal = 0;
  marker->shopCount = 0;
}

// The cursor's target info filled again from the avatar its target holds.
void RefreshTargetInfo(cursorMarker_s* marker) {
  cursorTarget_s* target = marker->cursor->target;
  meFillTargetInfoStructureEx(target, target->info.avatar, &target->info.pos, 1u, 1u);
}

// The cursor's target info filled from the avatar the host's reply was about.
void FillTargetFromReply(cursorMarker_s* marker, avatarInst_s* avatar) {
  meFillTargetInfoStructureEx(marker->cursor->target, avatar, nullptr, 0u, 1u);
}

// The garden region a juice's garden gives a position (no garden without a juice).
int32_t JuiceRegionOf(avatarInst_s* avatar, const ml::mlVec* pos) {
  const pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  garden::gardenMain_s* garden = juice != nullptr ? juice->garden.get() : nullptr;
  return garden::gardenRegionGetClosestRegionId(garden, pos);
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopMostGarden() {
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  return scene != nullptr ? scene->game->garden.get() : nullptr;
}

// meFindClose's candidate test for the avatars told to move out of the way: the context is the marker (null here, as
// the original passes none), the test cursorMarker_meShouldSendMoveOutOfWayMessageCandidate (0x822E05A0).
int32_t MoveOutOfWayCandidate(void* context, avatarInst_s* candidate) {
  return static_cast<int32_t>(cursorMarker_meShouldSendMoveOutOfWayMessageCandidate(static_cast<cursorMarker_s*>(context), candidate));
}

// ---------------------------------------------------------------------------------------------------------------------
// The delivered crate dropped, and directing a carried pinata
// ---------------------------------------------------------------------------------------------------------------------

// A client's drop: the crate's position, whether it is open and its whole net state (its stored params made avatars
// for the pack, the garden budget off meanwhile) packed and sent to the host with the crate's sender id, which takes
// the crate; the marker then waits for the reply and the game saves.
void SendDropToHost(cursorMarker_s* marker, avatarInst_s* crate, online::liveSessionInst_s* session) {
  entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  const uint64_t fromId = part->fromId;
  uint8_t* buffer = netsync::GetDataBuffer(0u);
  uint32_t bits = 0;
  bits += ml::mlNetPosXZCompressTo(buffer, &crate->position, 0u, crate->scene, 0);
  bits += net::netPackPinataCompressBoolTo(buffer, part->properties & kCrateOpen, bits);
  uint32_t* budgetOff = garden::gardenBudgetGetIgnoreAccessories();
  *budgetOff = 1u;
  // The original passes 1 as a second word the storage call does not read (as the removal below).
  entity::entityAvatarPinataCrateCreateAllThoseThatAreJustParams(crate);
  *budgetOff = 0u;
  obj::objNetSyncPackDOV2Create(&crate->objectInstance, buffer, &bits);
  entity::entityAvatarPinataCrateRemoveAllThoseYouJustCreatedThatWereJustParams(crate);
  const int32_t state = online::liveSessionInstGetState(session);
  if (state == 2 || state == 4 || state == 3) {
    online::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, online::liveSessionInstGetHostAddress(session), 1u, kMsgDropCrate, kDropCrateChannel, &fromId, buffer, bits, 0u);
  }
  netsync::ReleaseDataBuffer(buffer);
  cursorMarkerSetWaitingForLiveReply(marker, 1u, 0u);
  support::supportPinataSaveGameAutoSaveToDefaultSpot(0u, 1u, 0u, 0u);
}

// The crate dropped on this box: marked placed, put at its interact offset, off the ignore list, let go, the ui told,
// its delivery taken out of the crate table, the player no longer carrying, its axis settled, routed around again,
// without an owner; the marker's target cleared and the drop sent. A local marker leaves the shop, a remote one
// recoils.
void DropCrateHere(cursorMarker_s* marker, avatarInst_s* crate) {
  cursorInst_s* cursor = marker->cursor;
  MarkPlaced(crate);
  ml::mlVec pos;
  avatar::avatarPosGet(crate, &pos);
  support::supportPinataAvatarSetPosAndApplyInteractOffset(crate, &pos);
  cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), crate);
  cursor->delivering = 0;
  support::supportPinataPickUpPutMeDownBoth(crate, 0u);
  // The ui's mail alert reads the crate table index as the message's second word; the crate goes in the first as the
  // word the message keeps (its low half in 64 bit).
  support::supportPinataMsgWords2_s dropped{};
  obj::objMsgInit(&dropped.head, kMsgCrateDropped);
  dropped.first = util::AddressWord(crate);
  dropped.second = static_cast<uint32_t>(marker->delivery);
  ui::uiSystemMessageHandler(&dropped);
  ds::dsList2RemoveBlock(support::supportPinataCrateGetTable(), support::supportPinataCrateTableGetCrate(marker->delivery));
  game::meGameDigitalObjectsReassessCrateNumbering();
  marker->delivery = -1;
  if (marker_util::IsLocal(marker)) {
    support::supportPinataMsg_Send_SetPlayerActivity(kActivityCarrying, 0u);
  }
  // Stage 1 calls the rotation's flags the kept axis: while set they are cleared and the axis snapped to the closest.
  pinatajuiceInst_s* juice = pinatajuice::JuiceOf(crate);
  if (juice->rotate.flags != 0) {
    juice->rotate.flags = 0;
    juice->rotate.axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
  }
  pinataobj::pinataobjAffectAStar(crate, 1u);
  support::supportPinataMsg_Send_SetOwner(crate, 0);
  cursorMarkerSyncTarget(marker, nullptr);
  RefreshTargetInfo(marker);
  cursorMarkerNetSyncSendDrop(cursor, nullptr, 0u);
  if (marker_util::IsLocal(marker)) {
    cursorMarkerShopExit(marker, 0u);
  } else {
    cursorMarkerRecoil(marker, 0u, 0u);
  }
}

// The picked up pinata sent to a crate the carrier targets: the pinata is asked whether it goes in (ability 122, for
// the cursor's player and remote flag), and the crate is sent it when it does.
void DirectIntoCrate(cursorMarker_s* marker, avatarInst_s* pinata, avatarInst_s* crate) {
  cursorInst_s* cursor = marker->cursor;
  player::playerInst_s* player = player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
  support::supportPinataMsgAbilityQuery_s query{};
  obj::objMsgInit(&query.head, kMsgAbilityQuery);
  query.a = static_cast<uint32_t>(cursor->couch);
  query.answered = 0;
  query.ability = kAbilityIntoCrate;
  query.player = player;
  obj::objInstSendMsg(&pinata->objectInstance, &query.head);
  if (query.answer != 0) {
    cursorMarkerCrateSendTargetToCrate(marker, crate, pinata);
  }
}

// The picked up pinata sent to the target itself (stat 9070 set): the host directs it when the target's interact
// position is in the garden, a local client asks the host to.
void DirectToTarget(cursorMarker_s* marker, avatarInst_s* pinata, avatarInst_s* target) {
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatDirected, 1u);
  if (live::liveSessionInstIsClient(0u) == 0) {
    ml::mlVec pos;
    float radius;
    const uint32_t headCam = marker->cursor->marker->helpMode == kActionGroupHeadCam ? 1u : 0u;
    support::supportPinataAvatarGetInteractPosAndRadius(target, &pos, &radius, headCam);
    // The original loads the position as floats and stores it back unchanged here.
    if (JuiceRegionOf(target, &pos) == kRegionGarden) {
      support::supportPinataMsg_Send_DirectedTowardsAvatar(pinata, target, SessionKey(marker->cursor));
    }
    return;
  }
  cursorInst_s* cursor = marker->cursor;
  if (util::IsLocal(cursor)) {
    cursorMarkerNetSyncSend2xAvatar(cursor, pinata, target, marker->gift.extra);
  }
}

// The picked up pinata directed towards where the second token is, when that is in the garden (a local client asks
// the host to).
void DirectToCarrier(cursorMarker_s* marker, avatarInst_s* pinata) {
  ml::mlVec pos;
  avatar::avatarPosGet(marker->tokens[kMarkerTokenCarrier], &pos);
  if (JuiceRegionOf(pinata, &pos) != kRegionGarden) {
    return;
  }
  if (live::liveSessionInstIsClient(0u) == 0) {
    support::supportPinataMsg_Send_DirectedTowardsPosition(pinata, &pos, SessionKey(marker->cursor));
    return;
  }
  cursorInst_s* cursor = marker->cursor;
  if (util::IsLocal(cursor)) {
    cursorMarkerNetSyncSendAvatarAndPos(cursor, pinata, &pos);
  }
}

}  // namespace

// ---------------------------------------------------------------------------------------------------------------------
// The item to place
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarker_meLoadBundlesForPlacingItem(marker, owner, player, tag, argument, cost, mode, ownSurface, count,
// callback): the bundles of the item's stats loaded into the marker's load unit (kept with the scene when it is the
// active one), and the placing state set: the item, its create argument, the mode to go to, whether it is carried on
// its own surface, the callback, the shop's player, shop and cost with nothing marked and count the most that may be.
// The ui game's placing count is raised.
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t tag, uint32_t argument, int32_t cost, uint32_t mode, uint32_t ownSurface, uint32_t count, cursorMarkerPlaceFunc callback) {
  app::appScene_s* scene = marker->cursor->base.scene;
  app::appScene_s* active = app::appSceneGetActiveScene();
  char stats[stats::kAidTextSize];
  uint8_t aid[asset::kAidSize];
  stats::statsCommonGetStatsAidFromTag(tag, stats);
  asset::statsCommonGetStatsAidFromTag(stats, aid);
  asset::assetDbPackageManagerLoadBundlesX(aid, &marker->placeUnit, 0u, active == scene ? 1 : 0);
  marker->placeTag = tag;
  marker->placing = 1;
  marker->placeArgument = argument;
  marker->placeMode = mode;
  marker->placeOwnSurface = ownSurface;
  marker->placeCallback = callback;
  StartShopping(marker, owner, player, cost);
  marker->shopLimit = count;
  marker->placeDone = 0;
  RaiseCanDoForScene(marker, kCanDoPlacing);
}
DETIP_NATIVE(sub_822DE4B0, cursorMarker_meLoadBundlesForPlacingItem);

// The callers that still pass the player and the callback as words (the bag tool and the slot machine; the ui's vision
// card passes a function). The words are turned back into pointers; in 64 bit the callers truncate them until they are
// retyped (every caller passes no callback word but 0).
void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g) {
  player::playerInst_s* player = reinterpret_cast<player::playerInst_s*>(static_cast<uintptr_t>(a));
  const cursorMarkerPlaceFunc callback = reinterpret_cast<cursorMarkerPlaceFunc>(static_cast<uintptr_t>(g));
  cursorMarker_meLoadBundlesForPlacingItem(marker, owner, player, tag, b, static_cast<int32_t>(c), d, e, f, callback);
}

void cursorMarker_meLoadBundlesForPlacingItem(cursorMarker_s* marker, void* owner, uint32_t a, int32_t tag, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, cursorMarkerPlaceFunc callback) {
  player::playerInst_s* player = reinterpret_cast<player::playerInst_s*>(static_cast<uintptr_t>(a));
  cursorMarker_meLoadBundlesForPlacingItem(marker, owner, player, tag, b, static_cast<int32_t>(c), d, e, f, callback);
}

// cursorMarker_meEnterPlaceItemModeAfterBundlesLoaded(marker): the item the marker waited on made at the cursor (the
// callback told before and after), set up for being placed by its class (an animal's strategy set to placed, a crate
// carried on its own surface, money in its placed mode, a seed placed as an avatar given its modes), picked up by the
// active token, the ui game's placing count lowered, and the marker's mode moved on (to carrying or buying, the buy
// ability set by whether the player can afford it and has room). The bundles are let go. Returns the item.
avatarInst_s* cursorMarker_meEnterPlaceItemModeAfterBundlesLoaded(cursorMarker_s* marker) {
  if (const cursorMarkerPlaceFunc callback = marker->placeCallback; callback != nullptr) {
    callback(nullptr, marker->placeTag, 1u, marker);
  }
  cursorInst_s* cursor = marker->cursor;
  // The original leaves its incoming fourth word in the create's unused word, and a string address in the other.
  avatarInst_s* item = spawn::spawn_supportPinataCreateGeneralEx(cursor->base.scene, &cursor->position, nullptr, marker->placeTag, 0u, marker->placeArgument, 1.0f, 1.0f);
  if (marker->placeArgument == kPlaceArgumentAvatar) {
    support::supportPinataAvatarPlaceApplyDefaults(item, marker->cursor->base.scene);
  }
  switch (ClassOf(item)) {
    case kClassAnimal:
      if (marker->placeArgument != kPlaceArgumentAvatar) {
        actor::actorStrategyInst_s* strategy = entity::avatar_support::AvatarPartOf<actor::actorInst_s>(item)->strategy;
        if (strategy->actor->scene != nullptr) {
          actor::actorStrategyInstSetStrategyId(strategy, kStrategyPlaced);
        } else {
          strategy->initialStrategyId = kStrategyPlaced;
        }
      }
      break;
    case kClassCrate:
      marker->placeOwnSurface = 1;
      break;
    case kClassMoney:
      entity::entityAvatarPinataMoneySetMode(item, kMoneyModePlaced);
      break;
    case kClassSeed:
      if (marker->placeArgument == kPlaceArgumentAvatar) {
        entity::entityAvatarPinataSeedInst_s* seed = entity::SeedOf(item);
        seed->wantedMode = kSeedModeInserted;
        seed->nextWantedMode = kSeedModeWaiting;
      }
      break;
    default:
      break;
  }
  _cursorMarkerSetCarrySurfaceFlags(marker, item, marker->placeOwnSurface);
  const float offset = _cursorMarkerGetPickingUpOffset(marker, item);
  support::supportPinataPickUpPickingUp(cursorMarkerGetActiveToken(marker), item, offset, 0u);
  if (const cursorMarkerPlaceFunc callback = marker->placeCallback; callback != nullptr) {
    callback(item, marker->placeTag, 0u, marker);
  }
  LowerCanDoForScene(marker, kCanDoPlacing);
  const uint32_t next = marker->placeMode;
  switch (next) {
    case kPlaceModeCarry:
      cursorMarkerSetMarkerMode(marker, kMarkerModeCarry, next);
      break;
    case kPlaceModePlace:
      cursorMarkerSetMarkerMode(marker, kMarkerModePlace, next);
      break;
    case kPlaceModeBuy: {
      uint32_t canBuy = 1;
      if (util::IsLocal(marker->cursor)) {
        canBuy = player::playerCreditsGetCanAfford(marker->shopPlayer, static_cast<uint32_t>(marker->shopCost)) != 0 && marker->shopCount < marker->shopLimit ? 1u : 0u;
      }
      support::supportPinataMsg_Send_AbilityModify(item, kAbilityBuy, canBuy);
      cursorMarkerSetMarkerMode(marker, kMarkerModeBuyFromShop, marker->placeMode);
      break;
    }
    case kPlaceModeCarryPlaced:
      cursorMarkerSetMarkerMode(marker, kMarkerModeCarry, next);
      support::supportPinataMsg_Send_AbilityModify(item, kAbilityPlaceable, 0u);
      break;
    default:
      break;
  }
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&marker->placeUnit);
  asset::assetDbPackageManagerInitLoadUnit(&marker->placeUnit);
  return item;
}
DETIP_NATIVE(sub_822DE5E8, cursorMarker_meEnterPlaceItemModeAfterBundlesLoaded);

// cursorMarkerDeliverCrateFromPostOffice(marker, owner, player, index): the crate table's delivery made into a crate
// avatar (delivered, and open when it is a gift; received, with its sender's id), picked up by the active token at its
// carry offset, and the marker in the delivery mode; without an owner it came from the post office itself.
void cursorMarkerDeliverCrateFromPostOffice(cursorMarker_s* marker, void* owner, player::playerInst_s* player, uint32_t extra) {
  support::supportPinataCrate_s* delivery = support::supportPinataCrateTableGetCrate(static_cast<int32_t>(extra));
  avatarInst_s* crate = game::gameDigitalObjectsDeliver(delivery);
  const uint32_t flags = support::supportPinataCrateGetFlags(delivery);
  const uint64_t fromId = support::supportPinataCrateGetFromId(delivery);
  entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  part->properties = ((flags & kDeliveryGift) != 0 ? kCrateDelivered | kCrateOpen : kCrateDelivered) | part->properties;
  entity::_entityAvatarPinataCrateInstSetMode(crate, entity::kCrateModeReceived);
  part->fromId = fromId;
  marker->delivery = static_cast<int32_t>(extra);
  _cursorMarkerSetCarrySurfaceFlags(marker, crate, 1u);
  const float offset = _cursorMarkerGetPickingUpOffset(marker, crate);
  support::supportPinataPickUpPickingUp(cursorMarkerGetActiveToken(marker), crate, offset, 0u);
  StartShopping(marker, owner, player, 0);
  if (owner == nullptr) {
    marker->fromShop = 1;
  }
  cursorMarkerSetMarkerMode(marker, kMarkerModeDeliverCrate, kDeliverModeArgument);
}
DETIP_NATIVE(sub_822DE9E8, cursorMarkerDeliverCrateFromPostOffice);

// ---------------------------------------------------------------------------------------------------------------------
// Planting, the target change, and clearing the way for what the marker carries
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerPlantAvatar(marker, avatar, target, place): the carried avatar planted. With `place` a new one is placed
// 2 above the cursor (a seed given its modes, growing when Big Brother allows), else the avatar itself is put down on
// the target, corrected on the net for the cursor's session key, given back by its cursor or shop owner (the marker
// recoils), marked as directed by the cursor and set to plant. Either is marked placed. On a seed hole the hole dies at
// once and the planted seed is marked planted in it; the marker then syncs its target.
void cursorMarkerPlantAvatar(cursorMarker_s* marker, avatarInst_s* avatar, avatarInst_s* target, uint32_t place) {
  const float delay = -1.0f;
  avatarInst_s* placed = nullptr;
  if (place != 0) {
    const cursorInst_s* cursor = marker->cursor;
    const ml::mlVec pos = {cursor->position.x, cursor->position.y + kPlantRaise, cursor->position.z};
    const bool seed = ClassOf(avatar) == kClassSeed;
    placed = support::supportPinataAvatarPlaceEx(avatar, delay, delay, &pos);
    if (seed && placed != nullptr) {
      // The original reads the plant's tag from a missing stats record at the guest's low memory; 0 here.
      const stats::statsAvatarSeed_s* stats = entity::SeedStats(placed);
      const int32_t plantTag = stats != nullptr ? stats->produceDb : 0;
      entity::entityAvatarPinataSeedInst_s* part = entity::SeedOf(placed);
      part->wantedMode = kSeedModeInserted;
      part->nextWantedMode = entity::entityAvatarPinataSeedBigBrotherSaysYes(placed, plantTag, 0u) != 0 ? kSeedModeGrowing : kSeedModeWaiting;
    }
    // The original marks a failed placement's juice at the guest's low memory; nothing here.
    if (placed != nullptr) {
      MarkPlaced(placed);
    }
  } else {
    // The put down's value is the target, as the word the message keeps (its low half in 64 bit); the original
    // passes a 1 the put down does not read.
    support::supportPinataPickUpPutMeDownBoth(avatar, target);
    entity::scenecontrol::entitySceneControlPinataNetCorrectAddObject(avatar, 1, SessionKey(marker->cursor));
    const int32_t owner = support::supportPinataMsg_Send_GetOwner(avatar);
    if (owner == kOwnerCursor || owner == kOwnerBought) {
      support::supportPinataMsg_Send_SetOwner(avatar, 0);
      cursorMarkerRecoil(marker, 0u, 0u);
    }
    pinatajuice::JuiceOf(avatar)->lastDirectedBy = static_cast<uint8_t>(marker->cursor->sessionKey);
    entity::entityAvatarPinataSeedSetActionPlant(avatar);
    MarkPlaced(avatar);
  }
  if (target == nullptr || ClassOf(target) != kClassSeedHole) {
    cursorMarkerSyncTarget(marker, nullptr);
    return;
  }
  cursorMarkerSyncTarget(marker, avatar);
  support::supportPinataMsg_Send_Die(target, 0u, delay);
  avatarInst_s* planted = place != 0 ? placed : avatar;
  // As above, a failed placement is marked at the guest's low memory in the original.
  if (planted != nullptr) {
    entity::SeedOf(planted)->wasPlantedInASeedHole = 1;
  }
}
DETIP_NATIVE(sub_822DF468, cursorMarkerPlantAvatar);

// cursorMarkerTargetChange(marker, info, current, refill): whether the cursor takes the new target (info) in the
// marker's mode: without a tool a target is refused (*refill cleared); the carrying modes take any; the accessory modes
// ask meSetTargetAccessory; the delivery mode keeps only what it carries; the unpacking mode only what it carries or
// nothing. Otherwise a busy cursor keeps its target, a talking pinata is refused while the can do set says so, the
// tutorial's pinata and a remote cursor's barred targets are refused (*refill cleared), and the target is set (taken
// when that worked or *refill is set). The info takes the marker's action group.
uint32_t cursorMarkerTargetChange(cursorMarker_s* marker, cursorTargetInfo_s* info, cursorTargetInfo_s* current, uint32_t* refill) {
  const auto refuse = [refill]() {
    *refill = 0;
    return 0u;
  };
  if (marker->cursor->tool == nullptr && info->avatar != nullptr) {
    return refuse();
  }
  info->interfaceId = marker->helpMode;
  switch (marker->mode) {
    case kMarkerModePlace:
    case kMarkerModeCarry:
    case kMarkerModeHeadCam:
    case kMarkerModeMindMeld:
    case kMarkerModeBuyFromShop:
    case kMarkerModeFertiliserFromShop:
      return 1;
    case kMarkerModeAccessory:
      return cursorMarker_meSetTargetAccessory(marker, info->avatar, current->avatar);
    case kMarkerModeDeliverCrate: {
      avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
      avatarInst_s* target = info->avatar;
      if (target == nullptr) {
        return 1;
      }
      return carried == target ? 1u : 0u;
    }
    case kMarkerModeUnpackCrate: {
      if (marker->accessory.shown != 0) {
        return cursorMarker_meSetTargetAccessory(marker, info->avatar, current->avatar);
      }
      avatarInst_s* target = info->avatar;
      if (target == cursorMarkerGetPickedUp(marker)) {
        return cursorMarker_meSetTarget(marker, target);
      }
      if (target == nullptr) {
        return cursorMarker_meSetTarget(marker, nullptr);
      }
      return 0;
    }
    default:
      break;
  }
  const cursorInst_s* cursor = marker->cursor;
  if (cursor->busyCount > 0 && *refill == 0) {
    return 1;
  }
  const int32_t set = ui::uiGameCanDoGetCurrentSet();
  if (*ui::uiGameCanDoGetCount(set, kCanDoTalking) > 0) {
    avatarInst_s* pinata = current->avatar;
    if (pinata != nullptr) {
      const int32_t kind = ClassOf(pinata);
      if (kind != kClassAny && util::TagClassType(kind) == kClassTypeAnimal && support::supportPinataActorTalkToPlayerIsTalking(pinata) != 0) {
        return 0;
      }
    }
  }
  avatarInst_s* target = info->avatar;
  if (target != nullptr) {
    if (ui::uiTutorialGetReleased() != 0 && target->_pinata.tag == kTagTutorialPinata) {
      return refuse();
    }
    if (cursor->couch != 0) {
      const int32_t tag = target->_pinata.tag;
      if (ClassOf(target) == kClassContract || tag == kTagRemoteBarredA || tag == kTagRemoteBarredB) {
        return refuse();
      }
    }
  }
  const uint32_t result = cursorMarker_meSetTarget(marker, target);
  if (result != 0 || *refill != 0) {
    return 1;
  }
  return result;
}
DETIP_NATIVE(sub_822DB678, cursorMarkerTargetChange);

// cursorMarker_meSendMoveOutOfWayMessageToAllUnderneath(marker, carried): every avatar in the garden within the
// carried avatar's reach of its cylinder's base (that the candidate test lets through) told to get out of the way
// (message 573 with the position and the reach). The list the search filled is let go.
void cursorMarker_meSendMoveOutOfWayMessageToAllUnderneath(cursorMarker_s* marker, avatarInst_s* carried) {
  const avatar::avatarExtentCylinder_s& cylinder = carried->_extent.animatedCylinder;
  const float reach = std::fabs(cylinder.radius * carried->scale.z);
  const ml::mlVec pos = cylinder.base;
  app::appScene_s* where = marker->tokens[kMarkerTokenCarrier]->scene;
  ds::dsList2_s found;
  ds::dsList2ConstructX(&found, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), 0, 0);
  // The original looks the class type up in the tools table only for a class other than any, so it is always 0.
  const uint32_t classType = kSearchAnyClassType;
  scene::meFindClose(where, nullptr, &pos, kSearchTypeOne, scene::meMatchPinataClassType, &classType, &kSearchInGarden, 0u, reach, nullptr, kSearchClosest, MoveOutOfWayCandidate, nullptr, &found);
  for (uint8_t* entry = found.base; entry < found.top.get(); entry += sizeof(Ptr<avatarInst_s>)) {
    avatarInst_s* avatar = *reinterpret_cast<Ptr<avatarInst_s>*>(entry);
    support::supportPinataMsgGetOutOfMyWay_s msg{};
    obj::objMsgInit(&msg.head, kMsgGetOutOfMyWay);
    msg.actor = nullptr;
    msg.pos = pos;
    msg.moved = 0;
    msg.radius = reach;
    obj::objInstSendMsg(&avatar->objectInstance, &msg.head);
  }
  // The original frees the list's allocation unless it is unowned or kept as a spare, as the destruct does.
  ds::dsList2Destruct(&found);
}
DETIP_NATIVE(sub_822E0420, cursorMarker_meSendMoveOutOfWayMessageToAllUnderneath);

// cursorMarkerPickedUpAffectAStar(marker, carried, flagged, on): with `on`, a path object made for the carried avatar
// (once) so the A* routes around it: its cylinder's radius scaled, the span of its cylinder scaled and the radius of
// its model's first volume, from its cylinder's base, flagged 33 instead of 1 when `flagged`; else the path object let
// go.
void cursorMarkerPickedUpAffectAStar(cursorMarker_s* marker, avatarInst_s* carried, uint32_t flagged, uint32_t on) {
  scene::scenePathObject_s* path = marker->pathObject;
  if (on == 0) {
    if (path != nullptr) {
      path->avatar = nullptr;
      scene::scenePathObjectFree(marker->pathObject);
      marker->pathObject = nullptr;
    }
    return;
  }
  if (path != nullptr) {
    return;
  }
  const avatar::avatarExtentCylinder_s& cylinder = carried->_extent.animatedCylinder;
  const float scaleZ = carried->scale.z;
  const float span = (cylinder.above - cylinder.below) * carried->scale.y;
  const float radius = std::fabs(cylinder.radius * scaleZ);
  const ml::mlVec pos = cylinder.base;
  float pathingRadius = 0.0f;
  const db::dbModel_s* model = carried->_model.model;
  const db::dbExtent_s* volume = model != nullptr ? model->runtime->unit5.get() : nullptr;
  if (volume != nullptr) {
    pathingRadius = std::fabs(carried->_model.scale.z * volume->boundingSphereRadius * scaleZ);
  }
  const uint32_t volumeMask = StatsMember(carried, &stats::statsCommon_s::aStarVolumeMask);
  const uint32_t occupancyModel = StatsMember(carried, &stats::statsCommon_s::aStarOccupancyModel);
  scene::scenePathObjectSystem_s* pathObjects = &carried->scene->pathobject;
  const uint32_t flags = flagged != 0 ? kPathFlagsFlagged : kPathFlags;
  marker->pathObject = scene::scenePathObjectInsert(pathObjects, carried, flags, kPathFlightModel, kPathSurfaces, occupancyModel, volumeMask, kPathRepresentation, &pos, radius, std::fabs(span), pathingRadius, scene::sceneMainPinataAStarPathObjectNodeListPreRelease, scene::sceneMainPinataAStarPathObjectNodeListUpdated);
}
DETIP_NATIVE(sub_822E0298, cursorMarkerPickedUpAffectAStar);

// ---------------------------------------------------------------------------------------------------------------------
// The delivered crate dropped, directing a carried pinata and the host's reply
// ---------------------------------------------------------------------------------------------------------------------

// cursorMarkerDropDeliveredCrate(marker): the delivered crate the active token picks up dropped. In a running session
// this box does not host, a local cursor asks the host to take it (and waits) and a remote cursor puts what it carries
// down and recoils; otherwise the crate is dropped here.
void cursorMarkerDropDeliveredCrate(cursorMarker_s* marker) {
  if (marker == nullptr) {
    return;
  }
  pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursorMarkerGetActiveToken(marker));
  if (juice == nullptr) {
    return;
  }
  avatarInst_s* crate = pinatajuice::pinatajuiceGetPickingUp(juice);
  if (crate == nullptr) {
    return;
  }
  online::liveSessionInst_s* session = online::liveSessionsGetByKey(0u);
  if (session == nullptr || online::liveSessionInstGetState(session) == 0 || online::liveSessionInstGetIsHost(session) != 0) {
    DropCrateHere(marker, crate);
    return;
  }
  if (marker_util::IsLocal(marker)) {
    SendDropToHost(marker, crate, session);
    return;
  }
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  if (carried != nullptr) {
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), carried);
    support::supportPinataPickUpPutMeDownBoth(carried, 0u);
  }
  cursorMarkerRecoil(marker, 0u, 0u);
}
DETIP_NATIVE(sub_822DF0B8, cursorMarkerDropDeliveredCrate);

// _cursorMarkerDirectTowardsTarget(marker): the pinata the first token picks up directed, when it stands in the garden:
// into a crate the second token targets, to another target (unless the player has stat 9032 without 9170), else
// towards the second token. The marker then recoils and the ui is told. Returns 0 when nothing is picked up, else 1.
uint32_t _cursorMarkerDirectTowardsTarget(cursorMarker_s* marker) {
  avatarInst_s* pinata = pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(marker->tokens[kMarkerTokenFirst]));
  if (pinata == nullptr) {
    return 0;
  }
  ml::mlVec pos;
  avatar::avatarPosGet(pinata, &pos);
  garden::gardenMain_s* garden = marker->cursor->base.scene->game->garden;
  if (garden::gardenRegionGetClosestRegionId(garden, &pos) == kRegionGarden) {
    avatarInst_s* target = entity::CursorAvatarOf(marker->tokens[kMarkerTokenCarrier])->target.inst;
    if (target != nullptr && ClassOf(target) == kClassCrate) {
      DirectIntoCrate(marker, pinata, target);
    } else if (target != nullptr && (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDirectGate, player::playerInstGetCurrentPlayer()) == 0 || support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatDirectAllowed, player::playerInstGetCurrentPlayer()) != 0)) {
      DirectToTarget(marker, pinata, target);
    } else {
      DirectToCarrier(marker, pinata);
    }
  }
  cursorMarkerRecoil(marker, 1u, 0u);
  marker_util::NotifyUi();
  return 1;
}
DETIP_NATIVE(sub_822DF660, _cursorMarkerDirectTowardsTarget);

// cursorMarkerHandleProcessingReply(marker, granted): the host's reply to the request the marker waits on. Granted,
// the avatar it was about is targeted and the request carried out (the outer mode, carrying, the shop's buy or sell,
// packing or unpacking a crate); a missing avatar (or one being removed, for the outer mode and carrying) has the
// cursor's ignore list told and the marker go back to the combined mode. Refused, the access denied sound plays and
// the marker goes back to the combined mode unless it was a shop request.
void cursorMarkerHandleProcessingReply(cursorMarker_s* marker, uint32_t granted) {
  if (marker->busy == 0) {
    return;
  }
  cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  if (granted == 0) {
    bool combined = true;
    const uint32_t kind = marker->request.kind;
    if (kind == kRequestShopBuy || kind == kRequestShopSell) {
      combined = false;
    }
    player::mePlayAccessDeniedSound();
    if (combined) {
      cursorMarkerSetMarkerMode(marker, kModeCombined, kModeArgumentReset);
    }
    return;
  }
  const obj::gameIdComplete_s* gameId = &marker->request.gameId;
  avatarInst_s* avatar = game::gameIdFindOwner(gameId, 1u, 1u);
  switch (marker->request.kind) {
    case kRequestOuter:
      if (avatar == nullptr || avatar->deleteListNode.prevPtr != nullptr) {
        break;
      }
      FillTargetFromReply(marker, avatar);
      cursorMarkerSetMarkerMode(marker, kModeOuter, marker->selectArgument);
      return;
    case kRequestCarry:
      if (avatar == nullptr || avatar->deleteListNode.prevPtr != nullptr) {
        break;
      }
      support::supportPinataMsg_Send_ForceAvatarUnSquashAndLand(avatar);
      cursorMarkerCarry(marker, avatar, marker->request.argument, 0u, 0u);
      return;
    case kRequestShopBuy:
      garden::gardenShopOpenShop(TopMostGarden(), marker->cursor, kShopKindBuy, kShopToolBuy, kShopSceneNone, avatar);
      return;
    case kRequestShopSell:
      garden::gardenShopOpenShop(TopMostGarden(), marker->cursor, kShopKindSell, kShopToolSell, kShopSceneNone, avatar);
      return;
    case kRequestPack:
      if (avatar == nullptr) {
        break;
      }
      FillTargetFromReply(marker, avatar);
      cursorMarkerSetMarkerMode(marker, kModePackCrate, marker->selectArgument);
      marker->directed = avatar;
      // The crate takes its units from its stats record (the original reads the guest's low memory without one).
      entity::CrateOf(avatar)->storage.maxObj = StatsMember(avatar, &stats::statsCommon_s::trading);
      marker_util::NotifyUi();
      return;
    case kRequestUnpack:
      if (avatar == nullptr) {
        break;
      }
      FillTargetFromReply(marker, avatar);
      cursorMarkerSetMarkerMode(marker, kModeUnpackCrate, marker->selectArgument);
      if (live::liveSessionInstIsHosting(0u) != 0 && marker_util::IsLocal(marker)) {
        cursorMarkerNetSyncSendSelect(marker->cursor, avatar);
      }
      marker_util::NotifyUi();
      return;
    default:
      break;
  }
  // The avatar is missing (or being removed): the cursor's ignore list is told and the marker goes back. The original
  // passes a -1 the send does not read.
  cursorNetSyncSendIgnoreListRemove(marker->cursor, gameId);
  cursorMarkerSetMarkerMode(marker, kModeCombined, kModeArgumentReset);
}
DETIP_NATIVE(sub_822DFA20, cursorMarkerHandleProcessingReply);

}  // namespace detip::native::cursor
