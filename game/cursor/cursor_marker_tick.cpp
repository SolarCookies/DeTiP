// cursor_marker_tick, native: the marker's frame, and the marker made and taken apart (stage 1
// game/cursor/cursor_marker.cpp: cursorMarkerTick, cursorMarkerInit and cursorMarkerKill with their file local helpers).
//
// The tick takes up the item to place once its bundles load, lights the disco paving under the cursor, lets go of the
// avatars it lifted out of the way, waits for a live reply, then does what the mode does each frame: Combined offers
// the co-op hud's ability, Outer lets go of what it can no longer hold, HeadCam ends with the followed actor's script,
// MindMeld reads the tool cycle input, the carrying modes judge, show and offer where the carried avatar may go, settle
// it into the A* and turn it, and FertiliserFromShop prices the fertiliser.

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_ptr.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_controls.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_shop.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_tick.h"
#include "game/cursor/cursor_marker_tick_pending.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_surfacemonitor.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/scene/scene_region.h"
#include "game/scene/scene_region_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_types.h"
#include "ml/ml_fpu.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using pinatajuice::pinatajuiceInst_s;
namespace fpu = ml::fpu;

// The colour a quarter of the way between a marker's two colours, shared by every marker (0x83DBD5D8 on the guest).
uint8_t g_quarterColour[3] = {};

// The waits of a live reply: 15 seconds when it starts over, and what is left when a request gives up (0x820E6E90, 5).
constexpr float kReplyTimeout = std::bit_cast<float>(0x41700000u);  // 0x82109684
constexpr float kReplyGrace = std::bit_cast<float>(0x40A00000u);

// How long the carried avatar has to stand still before the A* routes around it (0x8212BF74, 0.75).
constexpr float kSettleDelay = std::bit_cast<float>(0x3F400000u);

// A quarter (0x8212F904): how far from the first colour to the second the shared colour lies.

// The reason a client that waited too long for a live reply takes its own user out of the running session (key 0).
constexpr uint32_t kReasonReplyTimedOut = 0x8014061Fu;
constexpr uint32_t kRunningSessionKey = 0;

// The ability the first token offers while the top pad hud shows gamer tags (the co-op hud's).
constexpr uint32_t kAbilityCoOpHud = 145;

// The status a followed actor's last goal ends with when its script failed.
constexpr uint32_t kGoalStatusFailed = 5;

// The cursor controls' inputs the tick reads: the tool cycle (5) and the two that turn what is carried (1 and 2).
constexpr uint32_t kInputCycle = 5;
constexpr uint32_t kInputTurnA = 1;
constexpr uint32_t kInputTurnB = 2;

// Abilities (actionCommand_e, retail numbering) the tick sets: buy (7), place (12), place and plant (13), drop (15), the
// removed owner's 16, plant (22), pour (27, queried before buying fertiliser), the shop's place and plant items (100,
// 101) and two more of placing (102, 175); and the outer mode's hold (3).
constexpr uint32_t kAbilityBuy = 7;
constexpr uint32_t kAbilityPlace = 12;
constexpr uint32_t kAbilityPlaceAndPlant = 13;
constexpr uint32_t kAbilityDrop = 15;
constexpr uint32_t kAbilityOwnerRemoved = 16;
constexpr uint32_t kAbilityPlant = 22;
constexpr uint32_t kAbilityPour = 27;
constexpr uint32_t kAbilityShopPlace = 100;
constexpr uint32_t kAbilityShopPlant = 101;
constexpr uint32_t kAbilityPlaceExtra = 102;
constexpr uint32_t kAbilityPlaceMore = 175;
constexpr uint32_t kAbilityOuterHold = 3;

// What placing looks at: the surfaces a carried avatar may not stand on (hard soil 677 unless the marker carries to the
// surface, shallow and deep water 674 and 675 unless it aligns to it), the action group that buys (20), the tags the
// outer mode keeps without searching (394, 388), the target a seed can't be dropped on (tag 499), the region the outer
// mode holds in (the garden, 3), the kinds of a crate (41) and a seed (28) and the owner of a removed avatar (15).
constexpr uint32_t kSurfaceHardSoil = 677;
constexpr uint32_t kSurfaceShallowWater = 674;
constexpr uint32_t kSurfaceDeepWater = 675;
constexpr int32_t kActionGroupBuy = 20;
constexpr int32_t kTagOuterKeptA = 394;
constexpr int32_t kTagOuterKeptB = 388;
constexpr int32_t kTagNoSeedDrop = 499;
constexpr int32_t kRegionGarden = 3;
constexpr int32_t kKindCrate = 41;
constexpr int32_t kKindSeed = 28;
constexpr int32_t kOwnerRemoved = 15;

// ColourSolidWhite (0x820E8FF8): the colour word of an affordable fertiliser, white with full alpha.
constexpr uint32_t kColourSolidWhite = 0xFFFFFFFFu;

// What cursorMarkerInit sets up: the shop's count limit (50), the gift's tag (2260), the previous action group (23),
// the accessory's tag (1) and colour (14), and the -1 of the unknown word, the star menu and the delivery.
constexpr uint32_t kShopLimit = 50;
constexpr int32_t kGiftTag = 2260;
constexpr int32_t kPreviousInterface = 23;
constexpr int32_t kAccessoryTag = 1;
constexpr int32_t kAccessoryColour = 14;
constexpr int32_t kNone = -1;

// The lifted list grows by 8 blocks; the traps list under the cursor by 1.
constexpr int32_t kLiftedGrowth = 8;
constexpr int32_t kTrapsGrowth = 1;

// What may be done with the carried avatar where it is: placed, dropped, planted.
struct Placement {
  uint32_t place;
  uint32_t drop;
  uint32_t plant;
};

// The player whose key the cursor holds (its +173, a session key byte).
player::playerInst_s* CursorPlayer(const cursorInst_s* cursor) {
  return player::playerInstGetFromKey(static_cast<uint8_t>(cursor->playerKey));
}

// The garden of the cursor's scene. Retail quirk: without a scene the original reads the garden through guest address
// 0 + 18944; natively there is none.
garden::gardenMain_s* CursorGarden(const cursorInst_s* cursor) {
  app::appScene_s* const scene = util::SceneOf(cursor);
  return scene != nullptr ? scene->game->garden.get() : nullptr;
}

// A marker colour as the big endian word the guest loads from its four bytes.
uint32_t ColourWord(const uint8_t* colour) {
  return (static_cast<uint32_t>(colour[0]) << 24) | (static_cast<uint32_t>(colour[1]) << 16) | (static_cast<uint32_t>(colour[2]) << 8) | static_cast<uint32_t>(colour[3]);
}

// The avatars the marker lifted out of the way (pointer blocks of its lifted list).
Ptr<avatarInst_s>* LiftedBegin(cursorMarker_s* marker) {
  return reinterpret_cast<Ptr<avatarInst_s>*>(marker->lifted.base.get());
}

Ptr<avatarInst_s>* LiftedEnd(cursorMarker_s* marker) {
  return reinterpret_cast<Ptr<avatarInst_s>*>(marker->lifted.top.get());
}

// uiSystemGetDefaultUserSessionKey(0), inlined by the original: the session key of the default user's group, -1 when
// the group is empty.
uint32_t DefaultUserSessionKey() {
  return ui::uiSystemGetDefaultUserSessionKey(0u);
}

// pinataobjClearUeberColour, inlined: both of the avatar's uber colours (its drawn model's +592 and +588) cleared.
// Returns whether it has them.
bool ClearUeberColour(avatarInst_s* avatar) {
  model::modelInst_s* const model = avatar->_model.draw;
  if (model == nullptr) {
    return false;
  }
  model::modelInstClearPavingLight(model);
  return true;
}

// The marker's path object freed (cursorMarkerPickedUpAffectAStar off, inlined).
void FreeMarkerPath(cursorMarker_s* marker) {
  scene::scenePathObject_s* const path = marker->pathObject;
  if (path == nullptr) {
    return;
  }
  path->avatar = nullptr;
  scene::scenePathObjectFree(marker->pathObject);
  marker->pathObject = nullptr;
}

// The stats of the carried avatar's juice, or null.
const stats::statsCommon_s* CarriedStats(const avatarInst_s* avatar) {
  const pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(avatar);
  if (juice == nullptr || juice->statsUnit == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

// Whether the carried avatar's stats have it block the A*. Retail quirk: without stats the original reads the flag at
// guest address 0 + 728; natively that counts as not blocking.
int32_t StatsAffectsAStar(const stats::statsCommon_s* stats) {
  if (stats == nullptr) {
    return 0;
  }
  return stats->effectsAStarWhenPickedUp;
}

// The item to place taken up once its bundles have loaded.
void FinishPlaceItemLoad(cursorMarker_s* marker) {
  if (marker->placing == 0 || asset::assetDbPackageManagerIsUnitLoaded(&marker->placeUnit) == 0) {
    return;
  }
  marker->placing = 0;
  cursorMarker_meEnterPlaceItemModeAfterBundlesLoaded(marker);
}

// The paving slab under the cursor lit (the one lit before put out) while its garden has paving. Only a disco slab
// (+3784) that is not being removed counts (stage 1 calls that word laid).
void LightPavingUnderCursor(cursorMarker_s* marker) {
  cursorInst_s* const cursor = marker->cursor;
  garden::gardenMain_s* const garden = CursorGarden(cursor);
  if (garden == nullptr) {
    return;
  }
  avatarInst_s* paving = garden::gardenPavingIsPavingPresentAtPos(garden, &cursor->position);
  if (paving != nullptr && (entity::PavingOf(paving)->isDiscoPaving == 0 || avatar::IsBeingDeleted(paving))) {
    paving = nullptr;
  }
  if (marker->litPaving != paving) {
    if (paving != nullptr) {
      entity::entityAvatarPinataPavingSetLit(paving, 1u, 1u);
    }
    if (avatarInst_s* const lit = marker->litPaving; lit != nullptr) {
      entity::entityAvatarPinataPavingSetLit(lit, 0u, 1u);
    }
  }
  marker->litPaving = paving;
}

// meClearBlockingAvatarsList, inlined: every avatar lifted out of the way loses its uber colour and the list empties.
void ClearLiftedAvatars(cursorMarker_s* marker) {
  Ptr<avatarInst_s>* const end = LiftedEnd(marker);
  for (Ptr<avatarInst_s>* entry = LiftedBegin(marker); entry < end; ++entry) {
    ClearUeberColour(*entry);
  }
  uint8_t* const first = marker->lifted.base;
  marker->lifted.listSize = 0;
  marker->lifted.top = first;
}

// While a live reply is awaited (or the marker is Processing) its time runs down by the active token's tick; once it
// is down to the grace (5 with a request, else 0) it starts over at 15 and gives up: with a request the wait ends, the
// marker recoils and the tool opens again; without one the default user takes itself out of the running session.
void TickLiveReply(cursorMarker_s* marker) {
  if (marker->busy == 0 && marker->mode != kMarkerModeProcessing) {
    return;
  }
  avatarInst_s* const token = cursorMarkerGetActiveToken(marker);
  const float left = marker->waitTime - token->_timer.secs;
  const uint32_t request = marker->waitRequest;
  marker->waitTime = left;
  const float grace = request != 0 ? kReplyGrace : 0.0f;
  if (left > grace) {
    return;
  }
  marker->waitTime = kReplyTimeout;
  if (request != 0) {
    cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
    cursorMarkerRecoil(marker, 1u, 1u);
    cursorInstOpenToolEx(marker->cursor, 0u, 1u, 1u, nullptr, 0u);
    return;
  }
  const uint32_t key = DefaultUserSessionKey();
  if (!(static_cast<int8_t>(key) > -1)) {
    return;
  }
  live::liveSessionInst_s* const session = live::liveSessionsGetByKey(kRunningSessionKey);
  live::liveSessionGroupRemoveByKeyOrAddress(session != nullptr ? live::liveSessionInstGetMembers(session) : nullptr, key, nullptr, kReasonReplyTimedOut);
}

// Combined: on this box the first token may offer ability 145 while the top pad hud (the co-op hud) shows gamer tags,
// the cursor is not a couch cursor and no player is in the shop.
void TickCombined(cursorMarker_s* marker) {
  cursorInst_s* const cursor = marker->cursor;
  if (!util::IsLocal(cursor)) {
    return;
  }
  uint32_t offered = 0;
  int32_t depth = static_cast<int32_t>(ui::uiGamePadHudGetCount()) - 1;
  depth = std::max(depth, 0);
  ui::uiXuiScene_s* const top = ui::uiGamePadHudGet(static_cast<uint32_t>(depth));
  if (top != nullptr && reinterpret_cast<const ui::uiCoOpHud_s*>(top)->tagCount > 0 && cursor->couch == 0 && support::supportPinataServiceIsAnyPlayerInShop() == 0) {
    offered = 1;
  }
  support::supportPinataMsg_Send_AbilityModify(marker->tokens[kMarkerTokenFirst], kAbilityCoOpHud, offered);
}

// Whether the outer mode keeps what the first token holds: it can still be held (ability 3) and interacted with, it
// passes the target's search flags (except tags 394 and 388) and it stands in the garden region.
bool OuterKeepsHeld(cursorMarker_s* marker, avatarInst_s* held) {
  cursorInst_s* cursor = marker->cursor;
  player::playerInst_s* const player = CursorPlayer(cursor);
  if (support::supportPinataMsg_Send_AbilityQuery(held, kAbilityOuterHold, static_cast<uint32_t>(cursor->couch), player) == 0) {
    return false;
  }
  if (pinataobj::pinataobjGetInteractionPossible(held) == 0) {
    return false;
  }
  const int32_t tag = held->_pinata.tag;
  if (tag != kTagOuterKeptA && tag != kTagOuterKeptB) {
    cursor = marker->cursor;
    const scene::scenePinataSearchFlags_s flags = cursor->target->searchFlags;
    player::playerInst_s* const searcher = CursorPlayer(cursor);
    if (scene::scenePinataSearchFlagsTestAvatarAgainst(held, &flags, static_cast<uint32_t>(cursor->couch), searcher) == 0) {
      return false;
    }
  }
  ml::mlVec pos;
  avatar::avatarPosGet(held, &pos);
  return garden::gardenRegionGetClosestRegionId(CursorGarden(marker->cursor), &pos) == kRegionGarden;
}

// Outer: when the first token holds something the mode can no longer keep, the marker goes back to its default mode
// and refocuses.
void TickOuter(cursorMarker_s* marker) {
  avatarInst_s* const held = pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(marker->tokens[kMarkerTokenFirst]));
  if (held == nullptr || OuterKeepsHeld(marker, held)) {
    return;
  }
  cursorMarkerSetMarkerMode(marker, marker_util::DefaultMode(), 3u);
  cursorMarkerRefocus(marker);
}

// HeadCam: once the last goal of the actor the camera follows (the partner's camera for a couch cursor) ended failed,
// the marker goes back to its default mode.
void TickHeadCam(cursorMarker_s* marker) {
  cursorInst_s* owner = marker->cursor;
  if (owner->couch != 0) {
    owner = cursorInstGetPartnerCursor(owner);
  }
  avatarInst_s* const followed = owner->camera->avatar;
  if (actor::ActorOf(followed)->mind->_goal.lastExitStatus != kGoalStatusFailed) {
    return;
  }
  cursorMarkerSetMarkerMode(marker, marker_util::DefaultMode(), 3u);
}

// MindMeld: the tool cycle input's delta over the controls' scene step (none while paused; the original inlines
// cursorControlsGetDeltaValue, which gives the same for this input). When it moves, the active token's picked up
// avatar is looked up (the beta opened its stats helper here; retail keeps only the lookup).
void TickMindMeld(cursorMarker_s* marker) {
  cursorControls_s* const controls = marker->cursor->controls;
  const app::appScene_s* const scene = util::SceneOf(controls->cursor);
  float step = 0.0f;
  if (!(scene->timer.pauseTimer > 0.0f)) {
    step = scene->timer.scale * app::appGetDeltaTick();
  }
  const float delta = cursorControlsGetDeltaValue(controls, kInputCycle, controls->inputs[kInputCycle].value, step);
  if (delta == 0.0f) {
    return;
  }
  avatarInst_s* const token = cursorMarkerGetActiveToken(marker);
  pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(token));
}

// What the carried avatar may do where it is: nothing unless it is in a scene and not turning; else what
// supportPinataMsg_Send_CanBePlaced says (with the baitable trap under the cursor, the lifted avatars, and buying in
// mode BuyFromShop or the buy action group; its answers in *drop and *plant), placing also allowed by a drop when
// unpacking a crate; placing refused on hard soil or water the marker does not allow (on water nothing is allowed), and
// when buying, by a refused buy.
Placement JudgePlacement(cursorMarker_s* marker, avatarInst_s* carried, uint32_t* dropAt, uint32_t* plantAt) {
  if (carried->scene == nullptr || pinatajuice::JuiceOf(carried)->rotate.flags != 0) {
    return {0, 0, 0};
  }
  ds::dsList2_s traps;
  ds::dsList2ConstructX(&traps, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), kTrapsGrowth, 0);
  support::meAddBaitableTrapUnderCursor(marker->cursor, &traps);
  const bool buying = marker->mode == kMarkerModeBuyFromShop || marker->helpMode == kActionGroupBuy;
  app::appScene_s* const scene = util::SceneOf(marker->cursor);
  uint32_t place = support::supportPinataMsg_Send_CanBePlaced(carried, scene, dropAt, plantAt, 0u, &marker->lifted, &traps, buying ? 1u : 0u);
  ds::dsList2Destruct(&traps);
  const uint32_t drop = *dropAt;
  const int32_t mode = marker->mode;
  if (mode == kMarkerModeUnpackCrate) {
    place |= drop;
  }
  if (place == 0) {
    return {0, drop, *plantAt};
  }
  cursorInst_s* const cursor = marker->cursor;
  cursorSurfaceMonitor_s* const monitor = cursor->surfaceMonitor;
  // A surface test that passes leaves placing at 1; without one it keeps what CanBePlaced returned.
  if (monitor != nullptr && marker->carrySurface == 0) {
    if (cursorSurfaceMonitorSurfaceTargeted(monitor, kSurfaceHardSoil) != 0) {
      return {0, drop, *plantAt};
    }
    place = 1;
  }
  if (monitor != nullptr && marker->carryAligned == 0) {
    if (cursorSurfaceMonitorSurfaceTargeted(monitor, kSurfaceShallowWater) != 0 || cursorSurfaceMonitorSurfaceTargeted(monitor, kSurfaceDeepWater) != 0) {
      return {0, 0, 0};
    }
    place = 1;
  }
  const uint32_t plant = *plantAt;
  if (mode != kMarkerModeBuyFromShop) {
    return {place, drop, plant};
  }
  player::playerInst_s* const player = CursorPlayer(cursor);
  if (support::supportPinataMsg_Send_AbilityQuery(carried, kAbilityBuy, static_cast<uint32_t>(cursor->couch), player) == 0) {
    return {0, drop, 0};
  }
  return {place, drop, plant};
}

// The carried avatar and the lifted avatars tinted for the placement: over a crate that can pack it, the carried one as
// fully allowed; over nothing, as judged when it has an uber colour; the lifted ones always as judged.
void ShowPlacement(cursorMarker_s* marker, avatarInst_s* carried, const Placement& placement) {
  avatarInst_s* const target = marker->cursor->target->info.avatar;
  if (target != nullptr) {
    if (static_cast<int32_t>(target->_pinata.tagClass) == kKindCrate && entity::scenecontrol::entitySceneControlPinataStoreCanPackTag(carried->_pinata.tag, 0u) != 0) {
      ClearUeberColour(carried);
      cursorMarkerAdjustAvatarColourAndTransparency(marker, carried, 1u, 1u, 1u, 1u);
    }
  } else if (ClearUeberColour(carried)) {
    cursorMarkerAdjustAvatarColourAndTransparency(marker, carried, placement.place, placement.drop, placement.plant, 1u);
  }
  Ptr<avatarInst_s>* const end = LiftedEnd(marker);
  for (Ptr<avatarInst_s>* entry = LiftedBegin(marker); entry < end; ++entry) {
    cursorMarkerAdjustAvatarColourAndTransparency(marker, *entry, placement.place, placement.drop, placement.plant, 0u);
  }
}

// The carried avatar's placing abilities set; a seed over tag 499 can't be dropped, and a removed owner's avatar (juice
// owner 15) gets ability 16.
void OfferPlacementAbilities(cursorMarker_s* marker, avatarInst_s* carried, const Placement& placement) {
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityPlace, placement.place);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityPlant, placement.plant);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityPlaceAndPlant, placement.plant);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityShopPlace, placement.place);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityShopPlant, placement.plant);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityPlaceExtra, placement.place);
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityPlaceMore, placement.place);
  uint32_t drop = placement.drop;
  if (static_cast<int32_t>(carried->_pinata.tagClass) == kKindSeed) {
    const avatarInst_s* const target = marker->cursor->target->info.avatar;
    if (target != nullptr && target->_pinata.tag == kTagNoSeedDrop) {
      drop = 0;
    }
  }
  support::supportPinataMsg_Send_AbilityModify(carried, kAbilityDrop, drop);
  const pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(carried);
  if (juice != nullptr && juice->owner == kOwnerRemoved) {
    support::supportPinataMsg_Send_AbilityModify(carried, kAbilityOwnerRemoved, 1u);
  }
}

// Whether a token stands where it stood last frame (each coordinate equal, so a NaN counts as moved).
bool TokenStill(const avatarInst_s* token, const ml::mlVec& pos) {
  return token->prevPosition.x == pos.x && token->prevPosition.y == pos.y && token->prevPosition.z == pos.z;
}

// A carried avatar whose stats block the A*: while both tokens and the avatar stand still, a settle time of 0.75 runs
// down by the first token's tick; when it runs out the A* routes around it, what is under it moves out of the way and
// placing is asked again (to apply). Any move frees the path object.
void SettleCarried(cursorMarker_s* marker, avatarInst_s* carried, uint32_t* dropAt, uint32_t* plantAt) {
  if (avatar::IsBeingDeleted(carried) || carried->scene == nullptr) {
    return;
  }
  if (StatsAffectsAStar(CarriedStats(carried)) == 0) {
    return;
  }
  cursorMarker_s* const owner = marker->cursor->marker;
  ml::mlVec first;
  ml::mlVec second;
  avatar::avatarPosGet(owner->tokens[kMarkerTokenFirst], &first);
  avatar::avatarPosGet(owner->tokens[kMarkerTokenCarrier], &second);
  if (!TokenStill(owner->tokens[kMarkerTokenFirst], first) || !TokenStill(owner->tokens[kMarkerTokenCarrier], second) || pinatajuice::JuiceOf(carried)->rotate.flags != 0) {
    FreeMarkerPath(marker);
    return;
  }
  if (marker->settle == 0.0f) {
    marker->settle = kSettleDelay;
    return;
  }
  // As the original: the word is tested too, though only a zero float can have a zero word.
  if (std::bit_cast<uint32_t>(marker->settle) == 0) {
    return;
  }
  const float left = marker->settle - marker->tokens[kMarkerTokenFirst]->_timer.secs;
  const float settled = std::max(left, 0.0f);
  marker->settle = settled;
  if (settled != 0.0f) {
    return;
  }
  cursorMarkerPickedUpAffectAStar(marker, carried, 0u, 1u);
  cursorMarker_meSendMoveOutOfWayMessageToAllUnderneath(marker, carried);
  const uint32_t buying = marker->mode == kMarkerModeBuyFromShop ? 1u : 0u;
  app::appScene_s* const scene = util::SceneOf(marker->cursor);
  support::supportPinataMsg_Send_CanBePlaced(carried, scene, dropAt, plantAt, 1u, nullptr, nullptr, buying);
}

// pinataobjRotateStart, inlined: the carried avatar's juice set turning (`turn` 1 or 2) unless it already turns, its
// axis the one nearest its angle stepped a quarter: back for an odd turn (3 below 0), on for an even one (0 past 3).
void StartTurning(avatarInst_s* carried, uint32_t turn) {
  pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(carried);
  if (juice->rotate.flags != 0) {
    return;
  }
  juice->rotate.flags = turn;
  const int32_t axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
  const uint32_t turning = juice->rotate.flags;
  juice->rotate.axis = axis;
  int32_t next = 0;
  if ((turning & 1u) != 0) {
    next = axis - 1;
    if (next < 0) {
      next = 3;
    }
  } else {
    next = axis + 1;
    if (next >= 4) {
      next = 0;
    }
  }
  juice->rotate.axis = next;
}

// pinataobjRotateStop, inlined: a turning juice stops at the axis nearest its angle.
void StopTurning(avatarInst_s* carried) {
  pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(carried);
  if (juice->rotate.flags == 0) {
    return;
  }
  juice->rotate.flags = 0;
  juice->rotate.axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
}

// The carried avatar turned by the controls: schemes 0 and 2 turn with input 1, schemes 1 and 3 with input 1 when the
// scene has a couch cursor, else against input 2; other schemes stop it, and so does no input.
void TurnCarried(cursorMarker_s* marker, avatarInst_s* carried) {
  cursorInst_s* const cursor = marker->cursor;
  const cursorControls_s* const controls = cursor->controls;
  const uint32_t scheme = controls->type;
  if (scheme > 3) {
    StopTurning(carried);
    return;
  }
  bool sideways = true;
  if (scheme == 1 || scheme == 3) {
    const cursorMain_s* const cursors = util::SceneCursors(util::SceneOf(cursor));
    sideways = cursors != nullptr && cursors->couch != nullptr;
  }
  const float turn = sideways ? controls->inputs[kInputTurnA].value : -controls->inputs[kInputTurnB].value;
  if (turn > 0.0f) {
    StartTurning(carried, 1u);
  } else if (turn < 0.0f) {
    StartTurning(carried, 2u);
  } else {
    StopTurning(carried);
  }
}

// The carrying modes (Place, Carry, BuyFromShop, DeliverCrate, UnpackCrate): the blocked placement fade ticks, and for
// a carried avatar what it may do is judged, shown and offered, it settles into the A* when it stays put, and while
// the marker keeps its axis the controls turn it.
void TickCarrying(cursorMarker_s* marker) {
  avatarInst_s* const carried = cursorMarkerGetPickedUp(marker);
  cursorMarkerTickBlockedPlacementColours(marker);
  if (carried == nullptr) {
    return;
  }
  uint32_t dropAt = 0;
  uint32_t plantAt = 0;
  const Placement placement = JudgePlacement(marker, carried, &dropAt, &plantAt);
  ShowPlacement(marker, carried, placement);
  OfferPlacementAbilities(marker, carried, placement);
  SettleCarried(marker, carried, &dropAt, &plantAt);
  if (marker->axisKept == 0) {
    return;
  }
  TurnCarried(marker, carried);
}

// FertiliserFromShop: on this box the tool's avatar may be bought (ability 7) when it can pour (27) and the shop's
// player can afford the cost; it is tinted white when affordable, else the marker's second colour. Retail quirk: the
// tool is not checked for null.
void TickFertiliserFromShop(cursorMarker_s* marker) {
  cursorInst_s* const cursor = marker->cursor;
  avatarInst_s* const avatar = cursor->tool->avatar;
  if (!util::IsLocal(cursor)) {
    return;
  }
  player::playerInst_s* const player = CursorPlayer(cursor);
  uint32_t affordable = 0;
  if (support::supportPinataMsg_Send_AbilityQuery(avatar, kAbilityPour, static_cast<uint32_t>(cursor->couch), player) != 0) {
    affordable = static_cast<uint32_t>(player::playerCreditsGetCanAfford(marker->shopPlayer, static_cast<uint32_t>(marker->shopCost)));
    const uint32_t colour = affordable != 0 ? kColourSolidWhite : ColourWord(marker->colours[kMarkerTokenCarrier]);
    if (pinatajuiceInst_s* const juice = pinatajuice::JuiceOf(avatar); juice != nullptr) {
      juice->colour.rgb = colour;
    }
  }
  support::supportPinataMsg_Send_AbilityModify(avatar, kAbilityBuy, affordable);
}

}  // namespace

const uint8_t* cursorMarkerGetQuarterColour() {
  return g_quarterColour;
}

// cursorMarkerTick(marker): the marker's frame: the item to place taken up once loaded, the disco paving under the
// cursor lit, the lifted avatars let go, a live reply waited for, then the mode's work. Modes other than the carrying
// ones and FertiliserFromShop end with the shop's float icon, shown for a cursor of another user than the default one.
void cursorMarkerTick(cursorMarker_s* marker) {
  FinishPlaceItemLoad(marker);
  LightPavingUnderCursor(marker);
  ClearLiftedAvatars(marker);
  TickLiveReply(marker);
  switch (marker->mode) {
    case kMarkerModeCombined:
      TickCombined(marker);
      break;
    case kMarkerModeOuter:
      TickOuter(marker);
      break;
    case kMarkerModeHeadCam:
      TickHeadCam(marker);
      break;
    case kMarkerModeMindMeld:
      TickMindMeld(marker);
      break;
    case kMarkerModePlace:
    case kMarkerModeCarry:
    case kMarkerModeBuyFromShop:
    case kMarkerModeDeliverCrate:
    case kMarkerModeUnpackCrate:
      TickCarrying(marker);
      return;
    case kMarkerModeFertiliserFromShop:
      TickFertiliserFromShop(marker);
      return;
    default:
      break;
  }
  const uint32_t key = DefaultUserSessionKey();
  if (marker->cursor->playerKey != static_cast<int8_t>(key)) {
    cursorMarkerShopDisplayShopFloatIcon(marker);
  }
}
DETIP_NATIVE(sub_822DA750, cursorMarkerTick);

// cursorMarkerInit(holder, cursor, scene, params): a new marker for the cursor from the description asset params names:
// its two token avatars made, its cue names and colours copied (with the colour a quarter of the way between them kept
// for all markers), its shop, item, lifted list and gift set up and its modes, boxes and paths cleared; *holder set to
// it.
void cursorMarkerInit(Ptr<cursorMarker_s>* holder, cursorInst_s* cursor, app::appScene_s* scene, const char* params) {
  auto* marker = static_cast<cursorMarker_s*>(gl::glMemAlloc(sizeof(cursorMarker_s)));
  gl::glMemClear1(marker, 0, sizeof(cursorMarker_s));
  marker->cursor = cursor;
  const auto* desc = static_cast<const cursorMarkerDesc_s*>(asset::assetManOpen(params));
  marker->showRing = 1;
  cursorMarker_meCreateTokenAvatar(marker, scene, &marker->tokens[kMarkerTokenFirst], desc->tokenTags[kMarkerTokenFirst], desc);
  cursorMarker_meCreateTokenAvatar(marker, scene, &marker->tokens[kMarkerTokenCarrier], desc->tokenTags[kMarkerTokenCarrier], desc);
  libcmt::strncpy_s(marker->putDownCue, kMarkerCueNameSize, desc->putDownCue.c_str(), kMarkerCueNameSize - 1);
  libcmt::strncpy_s(marker->selectCue, kMarkerCueNameSize, desc->selectCue.c_str(), kMarkerCueNameSize - 1);
  for (uint32_t token = 0; token < kMarkerTokens; ++token) {
    for (uint32_t c = 0; c < 4; ++c) {
      marker->colours[token][c] = desc->colours[token][c];
    }
  }
  marker->carrySurface = 0;
  marker->carryAligned = 0;
  marker->shopPlayer = nullptr;
  marker->shop = nullptr;
  marker->shopCost = 0;
  marker->shopTotal = 0;
  marker->shopCount = 0;
  marker->shopLimit = kShopLimit;
  marker->shopShortcut = 0;
  asset::assetDbPackageManagerInitLoadUnit(&marker->placeUnit);
  marker->placing = 0;
  marker->fromShop = 0;
  marker->fadeRising = 1;
  marker->replyAction = 0;
  marker->fade = 0.0f;
  ds::dsList2ConstructX(&marker->lifted, static_cast<int32_t>(sizeof(Ptr<avatarInst_s>)), kLiftedGrowth, 0);
  for (uint32_t c = 0; c < 3; ++c) {
    const uint32_t from = marker->colours[kMarkerTokenFirst][c];
    const uint32_t to = marker->colours[kMarkerTokenCarrier][c];
    const float start = static_cast<float>(from);
    const float span = static_cast<float>(static_cast<double>(static_cast<int64_t>(to) - static_cast<int64_t>(from)));
    g_quarterColour[c] = static_cast<uint8_t>(fpu::ConvertToInt64TowardZero(static_cast<double>(span * 0.25f + start)));
  }
  cursorMarkerGift_s& gift = marker->gift;
  std::memset(gift.image, 0, sizeof(gift.image));
  gift.imageSize = 0;
  gl::glMemClear1(gift.look, 0, sizeof(gift.look));
  gift.extra = 0;
  gift.tag = kGiftTag;
  marker->carryOffset = desc->carryOffset;
  marker->axisKept = 0;
  marker->mode = kMarkerModeCombined;
  marker->enteringMode = kMarkerModeCombined;
  const int32_t help = desc->helpMode;
  marker->previousInterface = kPreviousInterface;
  marker->accessory.shown = 0;
  marker->accessory.model = nullptr;
  marker->accessory.tag = kAccessoryTag;
  marker->helpMode = help;
  marker->accessory.colour = kAccessoryColour;
  marker->attached = 0;
  marker->hidden = 0;
  marker->shopBox = nullptr;
  marker->crateBox = nullptr;
  marker->unknown_400 = kNone;
  marker->starMenuScene = kNone;
  marker->hideHeld = 0;
  marker->crateModel = nullptr;
  marker->crateBlocked = 0;
  marker->litPaving = nullptr;
  marker->delivery = kNone;
  marker->frontend = nullptr;
  marker->ended = 0;
  pinatajuice::pinatajuiceFloatIconsConstruct(nullptr, &marker->floatIcons);
  asset::assetManCloseUnitX(asset::meFindUnitByData(desc));
  *holder = marker;
}
DETIP_NATIVE(sub_822DA110, cursorMarkerInit);

// cursorMarkerKill(holder): the marker taken apart: its patch up tasks, live reply wait and hidden hold let go, its mode
// ended, both tokens out of the cursor's target list and the ignore list, untargeted and removed (unless already in
// the delete list), the lit paving put out, its path object, display boxes, float icons, lifted list and item load unit
// freed, and the marker freed.
void cursorMarkerKill(Ptr<cursorMarker_s>* holder) {
  cursorMarker_s* const marker = *holder;
  // The patch up tasks are keyed by any object; the pending declaration takes an avatar.
  game::meGameIdPatchupRemoveTaskThorough(reinterpret_cast<avatarInst_s*>(marker));
  if (marker->busy != 0) {
    cursorMarkerSetWaitingForLiveReply(marker, 0u, 0u);
  }
  if (marker->hideHeld != 0) {
    ui::uiGameCanDoReleaseForScene88(util::SceneOf(marker->cursor));
    marker->hideHeld = 0;
  }
  cursorMarkerSetMarkerMode(marker, static_cast<uint32_t>(kMarkerModeKilled), 0u);
  for (uint32_t slot = 0; slot < kMarkerTokens; ++slot) {
    cursorTargetListRemoveAvatarIfInList(marker->cursor->targetList, marker->tokens[slot]);
    cursorMainRemoveAvatarFromIgnoreList(util::SceneCursors(util::SceneOf(marker->cursor)), marker->tokens[slot]);
  }
  entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenFirst], nullptr, 0u, 1u);
  entity::entityAvatarPinataCursorSetTarget(marker->tokens[kMarkerTokenCarrier], nullptr, 0u, 1u);
  for (uint32_t slot = 0; slot < kMarkerTokens; ++slot) {
    avatarInst_s* const token = marker->tokens[slot];
    if (!avatar::IsBeingDeleted(token)) {
      scene::meRecursiveRemove(token->tickTreeNode.childPtr, token);
      scene::meRemoveInst(token);
    }
  }
  if (avatarInst_s* const paving = marker->litPaving; paving != nullptr) {
    entity::entityAvatarPinataPavingSetLit(paving, 0u, 0u);
  }
  FreeMarkerPath(marker);
  for (Ptr<ui::uiXuiScene_s>* box : {&marker->shopBox, &marker->crateBox}) {
    if (*box != nullptr) {
      ui::XuiClass_Scene__Close(*box);
      *box = nullptr;
    }
  }
  pinatajuice::pinatajuiceFloatIconsDestruct(&marker->floatIcons);
  uint8_t* const first = marker->lifted.base;
  marker->lifted.listSize = 0;
  marker->lifted.top = first;
  ds::dsList2Destruct(&marker->lifted);
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&marker->placeUnit);
  asset::assetDbPackageManagerInitLoadUnit(&marker->placeUnit);
  gl::glMemFree(marker);
  *holder = nullptr;
}
DETIP_NATIVE(sub_822DA408, cursorMarkerKill);

}  // namespace detip::native::cursor
