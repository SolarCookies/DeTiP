// cursor_marker_mode, native: the marker's mode change (stage 1 game/cursor/cursor_marker.cpp, cursorMarkerSetMarkerMode
// and its file local helpers): what the old mode leaves behind, the cursor's target lists rebuilt with the two tokens,
// and what the new mode sets up. The tokens' active flags follow the carrying modes and the cursor takes the appearance
// for its target.

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_camera.h"
#include "game/cursor/cursor_camera_types.h"
#include "game/cursor/cursor_inst_tick_pending.h"
#include "game/cursor/cursor_marker.h"
#include "game/cursor/cursor_marker/cursor_marker_crate.h"
#include "game/cursor/cursor_marker/cursor_marker_crate_pending.h"
#include "game/cursor/cursor_marker/cursor_marker_netsync.h"
#include "game/cursor/cursor_marker_mode_pending.h"
#include "game/cursor/cursor_marker_support.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_support.h"
#include "game/cursor/cursor_tool/cursor_tool_bag.h"
#include "game/cursor/cursor_types.h"
#include "game/db/db_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store/entity_avatar_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_netcorrect.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_test/entity_scenecontrol_test_pinata/entity_scenecontrol_test_pinata_actorpadcontrol.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_test/entity_scenecontrol_test_pinata/entity_scenecontrol_test_pinata_actorpadcontrol_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/obj/obj_types.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_types.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;
using pinatajuice::pinatajuiceInst_s;
using PadControl = entity::scenecontrol::entitySceneControlTestPinataActorPadControlInst_s;

// The cursor's deflection states (cursorDeflectState_e), one word each from the cursor's deflect (+3860).
constexpr uint32_t kDeflectSplit = 1;
constexpr uint32_t kDeflectCallOut = 3;
constexpr uint32_t kDeflectAddingAccessory = 4;
constexpr uint32_t kDeflectSelectingAccessoryAnimal = 5;
constexpr uint32_t kDeflectBuying = 6;
constexpr uint32_t kDeflectSelling = 7;
constexpr uint32_t kDeflectCarrying = 8;
constexpr uint32_t kDeflectPlacing = 9;
constexpr uint32_t kDeflectDeliveringCrate = 10;
constexpr uint32_t kDeflectPackingCrate = 11;
constexpr uint32_t kDeflectUnpackingCrate = 12;

// The accessory the marker is reset to: tag 1 (none) and colour 14. A crate's accessory of 2148 (coins) reads back as
// tag 1.
constexpr int32_t kAccessoryTagNone = 1;
constexpr int32_t kAccessoryColourDefault = 14;
constexpr int32_t kAccessoryCoins = 2148;

// The juice owners: what an avatar without a juice counts as (7), the shop's (8, given back when put down) and the one
// whose carried avatars are removed once put down (15).
constexpr int32_t kOwnerNone = 7;
constexpr int32_t kOwnerShop = 8;
constexpr int32_t kOwnerRemoved = 15;

// The tag classes and tags the modes treat apart: a seed (28) also searches planting targets (29); a crate (41); a
// kind whose forced position lands (36); the kind the tutorial searches for (40); bait (43). The two crate tags get no
// avatar display and no character event.
constexpr int32_t kKindSeed = 28;
constexpr int32_t kKindPlantingTarget = 29;
constexpr int32_t kKindLands = 36;
constexpr int32_t kKindPlaceable = 40;
constexpr int32_t kKindCrate = 41;
constexpr int32_t kKindBait = 43;
constexpr int32_t kTagCrate = 173;
constexpr int32_t kTagCrateOther = 174;

// Abilities (actionCommand_e): the menu (1), place (12), rotate (14) and the two the carrier loses while packing.
constexpr uint32_t kAbilityMenu = 1;
constexpr uint32_t kAbilityPlace = 12;
constexpr uint32_t kAbilityRotate = 14;
constexpr uint32_t kAbilityPackA = 136;
constexpr uint32_t kAbilityPackB = 137;

// Player activities (pinatascriptPlayerActivity_e, retail numbering).
constexpr uint32_t kActivityCarrying = 2;
constexpr uint32_t kActivityDirecting = 9;
constexpr uint32_t kActivityPacking = 11;
constexpr uint32_t kActivityUnpacking = 12;
constexpr uint32_t kActivityDelivering = 15;

// The search flags the modes set (cursorTarget_s.searchFlags.attributes): the sell's, the accessory's, the pack's (and
// the two crate tags' own), and the default the call out falls back to.
constexpr uint32_t kSearchSell = 0x1100;
constexpr uint32_t kSearchAccessory = 0x21000;
constexpr uint32_t kSearchPack = 0x11000;
constexpr uint32_t kSearchPackCrate = 0xA11000;
constexpr uint32_t kSearchPackCrateOther = 0x1211000;
constexpr uint32_t kSearchDefault = 2;

// The interface actions: a delivery's select (group 13, slot 1: 135 from the post office, else 106) and the tutorial's
// (group 3, slot 5, set to 82). An action is four words, the fourth set to change it.
constexpr uint32_t kGroupDelivery = 13;
constexpr uint32_t kSlotDelivery = 1;
constexpr uint32_t kActionSelectFromPostOffice = 135;
constexpr uint32_t kActionSelect = 106;
constexpr uint32_t kGroupTutorial = 3;
constexpr uint32_t kSlotTutorial = 5;
constexpr uint32_t kActionTutorial = 82;
constexpr int kActionWords = 4;
constexpr int kActionSet = 3;

// The messages: the camera owner told to follow an avatar (232); a client telling the host the mail crate is free
// (374, channel 6, to the host's box alone, only while the session is in state 2, 3 or 4; the states are not named yet).
constexpr uint32_t kMsgHeadCam = 232;
constexpr uint32_t kMsgCrateFree = 374;
constexpr uint32_t kCrateFreeChannel = 6;
constexpr uint32_t kSendToAll = 0xFFFFFFFFu;
constexpr int32_t kSessionStateA = 2;
constexpr int32_t kSessionStateB = 3;
constexpr int32_t kSessionStateC = 4;

// The character event a packed avatar gets (character 41's line 1831), and the session key of nobody.
constexpr uint32_t kEventCrate = 1831;
constexpr uint32_t kEventCrateCharacter = 41;
constexpr uint8_t kKeyNobody = 0xFE;
constexpr int32_t kInteractionNobody = -2;

// The pad control scene controller (its object definition) and the garden's region (gardenRegionId_Garden).
constexpr uint32_t kObjDefPadControl = 183;
constexpr int32_t kGardenRegion = 3;

// The ui game's can do counts the shop modes hold: the call out's (+36) and the sell's (+176).
constexpr uint32_t kCanDoCallOut = 36;
constexpr uint32_t kCanDoSell = 176;
constexpr int32_t kCanDoSetSubGarden = 1;

// The carried crate's model in the store.
constexpr const char* kStoreModelName = "cursorStoreModel";  // 0x8212B56C

// The free spot search: the box grows by 5 on each side (twice as much each further try) within the garden's half
// width, five tries; the avatar is set 10 above its collision height. The search's flags word (4) and tag (0), which
// the original passes and the search does not read.
constexpr float kFreeSpotStep = std::bit_cast<float>(0x40A00000u);    // 0x820E6E90, 5
constexpr float kFreeSpotGrowth = std::bit_cast<float>(0x40000000u);  // 0x820E6F80, 2
constexpr float kFreeSpotLift = std::bit_cast<float>(0x41200000u);    // 0x8210A9F4, 10
constexpr int kFreeSpotTries = 5;
constexpr uint32_t kFreeSpotFlags = 4;

// What a mode change works with: the marker, the mode it enters, its cursor's target and the avatar that target held as
// the change began (both read before anything changes).
struct ModeChange {
  cursorMarker_s* marker;
  int32_t mode;
  cursorTarget_s* target;
  avatarInst_s* targeted;
};

avatarInst_s* Token(cursorMarker_s* marker) {
  return marker->tokens[kMarkerTokenFirst];
}

avatarInst_s* Carrier(cursorMarker_s* marker) {
  return marker->tokens[kMarkerTokenCarrier];
}

// The avatar the first token has picked up (that token's juice's carrier).
avatarInst_s* TokenPickedUp(cursorMarker_s* marker) {
  return pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(Token(marker)));
}

// The cursor block of the marker's cursor's scene, null without a scene.
cursorMain_s* MarkerSceneCursors(cursorMarker_s* marker) {
  return util::SceneCursors(marker->cursor->base.scene);
}

// cursorInstSetDeflectionState, inlined: one of the cursor's deflection states on or off. The states are the words from
// the cursor's deflect on (cursor_types.h names only some of them: deflectionFlag is state 2, delivering state 10).
void SetDeflect(cursorMarker_s* marker, uint32_t state, int32_t on) {
  uint8_t* states = reinterpret_cast<uint8_t*>(&marker->cursor->deflect);
  std::memcpy(states + state * sizeof(int32_t), &on, sizeof(on));
}

void SetPlayerActivity(uint32_t activity, uint32_t on) {
  support::supportPinataMsg_Send_SetPlayerActivity(activity, on);
}

// A display box scene closed and forgotten.
void CloseBox(Ptr<ui::uiXuiScene_s>* box) {
  if (*box != nullptr) {
    ui::XuiClass_Scene__Close(*box);
    *box = nullptr;
  }
}

// The can do set of the marker's cursor's scene (a sub garden's is the second), or -1 when that is a sub garden and the
// sub garden's set is not the one in use (the counts are then left alone).
int32_t CanDoSetOf(cursorMarker_s* marker) {
  const int32_t set = support::supportSceneIsThisASubGardenScene(marker->cursor->base.scene);
  if (set != 0 && ui::uiGameCanDoGetCurrentSet() != kCanDoSetSubGarden) {
    return -1;
  }
  return set;
}

// A can do count (and the set's hold count) of the cursor's scene raised, or lowered (each only while above 0).
void RaiseSceneCanDo(cursorMarker_s* marker, uint32_t offset) {
  const int32_t set = CanDoSetOf(marker);
  if (set >= 0) {
    marker_util::RaiseCanDo(static_cast<uint32_t>(set), offset);
  }
}

void LowerSceneCanDo(cursorMarker_s* marker, uint32_t offset) {
  const int32_t set = CanDoSetOf(marker);
  if (set >= 0) {
    marker_util::LowerCanDo(static_cast<uint32_t>(set), offset);
  }
}

// meReleaseAccessory, inlined: the accessory's model killed and the accessory reset to the defaults.
void ReleaseAccessory(cursorMarker_s* marker) {
  gl::glModelKill(marker->accessory.model);
  marker->accessory.model = nullptr;
  marker->accessory.shown = 0;
  marker->accessory.tag = kAccessoryTagNone;
  marker->accessory.colour = kAccessoryColourDefault;
}

// supportPinataMsg_Send_CursorSelect (inlined by the original in most places): the avatar told it is selected by the
// cursor, or no longer. The strategies read the cursor's session key through the message.
void SendCursorSelect(avatarInst_s* avatar, uint32_t select, cursorInst_s* cursor) {
  support::supportPinataMsg_Send_CursorSelect(&avatar->objectInstance, select, cursor);
}

// What the first token carried (or directed) put down, told it is no longer selected and taken off the scene cursors'
// ignore lists.
void LetGo(cursorMarker_s* marker, avatarInst_s* avatar) {
  support::supportPinataPickUpPuttingDown(avatar);
  SendCursorSelect(avatar, 0u, nullptr);
  cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), avatar);
}

// The cursor's target info filled again from the avatar its target holds (cursorTargetResetTarget, inlined).
void RefreshTargetInfo(cursorMarker_s* marker) {
  cursorTarget_s* target = marker->cursor->target;
  meFillTargetInfoStructureEx(target, target->info.avatar, &target->info.pos, 1u, 1u);
}

// The marker targets an avatar still in a scene, else the target info is filled again.
void ResyncOrRefresh(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (avatar->scene != nullptr) {
    cursorMarkerSyncTarget(marker, avatar);
  } else {
    RefreshTargetInfo(marker);
  }
}

// The carry flags cleared (each only when set).
void ClearCarryFlags(cursorMarker_s* marker) {
  if (marker->carrySurface != 0) {
    marker->carrySurface = 0;
  }
  if (marker->carryAligned != 0) {
    marker->carryAligned = 0;
  }
}

// A juice that kept its axis while carried (its rotate flags still set) snaps to the axis nearest its angle.
void ReleaseKeptAxis(cursorMarker_s* marker, avatarInst_s* avatar) {
  if (pinatajuice::JuiceOf(avatar)->rotate.flags == 0) {
    return;
  }
  marker->axisKept = 0;
  pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  juice->rotate.flags = 0;
  juice->rotate.axis = pinatajuice::meGetAxisClosestToCurrentAngle(juice);
}

// The juice's planted flag set (bit 0 of +0x324, unknown_1C[1] of its speech events in pinatajuice_types.h).
void MarkPlanted(avatarInst_s* avatar) {
  pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  juice->speechevents.unknown_1C[1] |= 1u;
}

// The bundles of the item to place freed and its load unit made ready again.
void ResetPlaceUnit(cursorMarker_s* marker) {
  asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&marker->placeUnit);
  asset::assetDbPackageManagerInitLoadUnit(&marker->placeUnit);
}

// cursorTargetSetSearchFlags, inlined: the three flag words, the first 2 when it would be 0.
void SetSearchFlags(cursorTarget_s* target, uint32_t attributes, uint32_t locations, uint32_t ignore) {
  target->searchFlags.attributes = attributes;
  target->searchFlags.locations = locations;
  target->searchFlags.ignore = ignore;
  if (attributes == 0) {
    target->searchFlags.attributes = kSearchDefault;
  }
}

// cursorTargetClassTypeAllowSpecific, inlined: one more kind searched for.
void AllowKind(cursorTarget_s* target, int32_t kind) {
  target->kinds[target->kindCount] = kind;
  ++target->kindCount;
}

// The target clamped to the nearest, or made idle (its candidates emptied): cursorTargetSetMode, which the original
// inlines.
void ClampTarget(cursorTarget_s* target) {
  cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeClamp));
}

void IdleTarget(cursorTarget_s* target) {
  cursorTargetSetMode(target, static_cast<uint32_t>(kCursorTargetModeNone));
}

// The avatar put at the head of the scene cursors' first ignore list for the marker's cursor.
void AddToSceneCursors(cursorMarker_s* marker, avatarInst_s* avatar) {
  cursorInst_s* cursor = marker->cursor;
  cursorTargetListAddAvatarToHead(MarkerSceneCursors(marker)->ignoreLists[0], avatar, cursor);
}

// The avatar picks the token up, with no offset (the token hangs from what it selects).
void PickUp(avatarInst_s* avatar, avatarInst_s* token) {
  support::supportPinataPickUpPickingUp(avatar, token, 0.0f, 0u);
}

// The cursor told its new target is the carrier, in the scene type given. The message keeps the carrier as a word.
void SayCarrierTargeted(cursorMarker_s* marker, int32_t sceneType) {
  support::supportPinataMsg_Send_CursorHasNewTargetEx(marker->cursor, Carrier(marker), nullptr, static_cast<uint32_t>(marker->helpMode), static_cast<uint32_t>(sceneType));
}

// The shop display box opened for an avatar: its value, its name and its icon.
void ShowShopItem(cursorMarker_s* marker, avatarInst_s* avatar) {
  cursorMarkerInitShopDisplayBox(marker);
  ui::ShopDisplayBox__SetItemValue(reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get()), marker->shopCost);
  const char16_t* name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
  ui::ShopDisplayBox__SetItemName(reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get()), name);
  const pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  const stats::statsManagerUnit_s* unit = juice != nullptr ? juice->statsUnit.get() : nullptr;
  const stats::statsCommon_s* stats = unit != nullptr ? unit->common.get() : nullptr;
  uint8_t aid[asset::kAidSize] = {};
  stats::statsCommonGetIconAid(stats, aid);
  support::supportPinataXuiImageSetAsset(reinterpret_cast<ui::uiShopDisplayBox_s*>(marker->shopBox.get()), aid);
}

// The height the free spot search lifts an avatar by: the float at +36 of its model's first volume record, times its
// model's and its own z scale, as a distance; 0 without a model volume. Every other reader of this record takes its
// radius (+16); the original reads +36 here (a cylinder's axis x, past the record's 20 byte common part), kept as it is.
float CollisionHeight(const avatarInst_s* avatar) {
  const db::dbModel_s* model = avatar->_model.model;
  const db::dbExtent_s* volume = model != nullptr ? model->runtime->unit5.get() : nullptr;
  if (volume == nullptr) {
    return 0.0f;
  }
  const float lift = volume->boundingCylinderRadius;
  return std::fabs(lift * avatar->_model.scale.z * avatar->scale.z);
}

// The carried avatar moved to a free spot of the garden: a box around it, widened by 5 on each side and by twice as
// much each further try (within the garden's half width), is searched by the A* for room for its bounding cylinder, five
// tries at most. Where found it is set 10 above its collision height, its matrix rebuilt and its position forced on the
// net.
void MoveToFreeSpot(cursorMarker_s* marker, avatarInst_s* avatar) {
  app::appScene_s* scene = marker->cursor->base.scene;
  scene::sceneAStarWorkspace_s* astar = &scene->aStar;
  garden::gardenMain_s* garden = scene->game->garden;
  const float halfWidth = static_cast<float>(garden->gardenHalfWidth);
  ml::mlVec pos;
  avatar::avatarPosGet(avatar, &pos);
  float step = kFreeSpotStep;
  ml::mlVec low = pos;
  ml::mlVec high = pos;
  ml::mlVec spot{};
  for (int tries = 0; tries < kFreeSpotTries; ++tries) {
    low.x = std::max(-halfWidth, low.x - step);
    low.z = std::max(-halfWidth, low.z - step);
    high.x = std::min(halfWidth, high.x + step);
    high.z = std::min(halfWidth, high.z + step);
    step *= kFreeSpotGrowth;
    const scene::sceneRegion_s* region = garden::gardenRegionGetSceneRegion(garden, kGardenRegion);
    const float radius = avatar::avatarExtentGetBoundingCylinderRadius(avatar);
    if (scene::sceneAStarGetUnoccupiedCylinderWithinXZBoxSource(astar, &pos, &low, &high, radius, region, nullptr, &spot, kFreeSpotFlags, 0u, 0.0f, nullptr) != 0) {
      spot.y = CollisionHeight(avatar) + kFreeSpotLift;
      avatar::avatarPosSet(avatar, &spot);
      avatar::avatarMtxBuild(avatar);
      support::supportPinataAvatarNetSyncSendForcePositionAndLand(avatar, &avatar->position, static_cast<int32_t>(avatar->_pinata.tagClass) == kKindLands ? 1u : 0u);
      return;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Leaving the old mode
// ---------------------------------------------------------------------------------------------------------------------

// Leaving Place (and BuyFromShop after its own part): the item being placed put down and removed, its kept axis given
// back, the target cleared, the bundles freed and the player no longer carrying.
void LeavePlace(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  cursorTarget_s* target = marker->cursor->target;
  avatarInst_s* placing = cursorMarkerGetPickedUp(marker);
  if (placing != nullptr) {
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), placing);
    SetDeflect(marker, kDeflectPlacing, 0);
    support::supportPinataPickUpPutMeDownBoth(placing, 0u);
    ReleaseKeptAxis(marker, placing);
  }
  ClearCarryFlags(marker);
  cursorMarkerSyncTarget(marker, nullptr);
  if (marker_util::IsLocal(marker)) {
    SetPlayerActivity(kActivityCarrying, 0u);
  }
  if (target->info.avatar == placing) {
    meFillTargetInfoStructureEx(target, nullptr, nullptr, 1u, 0u);
  }
  if (placing != nullptr) {
    scene::sceneAvatarRemoveInstX(placing);
  }
  ResetPlaceUnit(marker);
  RefreshTargetInfo(marker);
}

// Leaving Carry (unless to wait for the host in Processing): the carried avatar put down on the entry target. A host
// first marks its juice planted, adds it to the net corrections and, when the marker lifted avatars or the cursor aims
// at a crate, moves it to a free spot. The shop's is given back and owner 15's removed; the player no longer carries.
void LeaveCarry(const ModeChange& change) {
  if (change.mode == kMarkerModeProcessing) {
    return;
  }
  cursorMarker_s* marker = change.marker;
  avatarInst_s* carried = cursorMarkerGetPickedUp(marker);
  avatarInst_s* aimed = marker->cursor->target->info.avatar;
  if (carried != nullptr) {
    const pinatajuiceInst_s* juice = pinatajuice::JuiceOf(carried);
    const bool remove = (juice != nullptr ? juice->owner : kOwnerNone) == kOwnerRemoved;
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), carried);
    ReleaseKeptAxis(marker, carried);
    if (live::liveSessionInstIsClient(0u) == 0 && game::gameLiveSessionGetBootedFromGame() == 0) {
      MarkPlanted(carried);
      entity::scenecontrol::entitySceneControlPinataNetCorrectAddObject(carried, 1, static_cast<uint8_t>(marker->cursor->sessionKey));
      const bool crate = aimed != nullptr && static_cast<int32_t>(aimed->_pinata.tagClass) == kKindCrate;
      if (marker->lifted.listSize != 0 || crate) {
        MoveToFreeSpot(marker, carried);
      }
    }
    // The original puts it down on the target held at the start, passed as a word.
    support::supportPinataPickUpPutMeDownBoth(carried, change.targeted);
    const pinatajuiceInst_s* owned = pinatajuice::JuiceOf(carried);
    if (owned != nullptr && owned->owner == kOwnerShop) {
      support::supportPinataMsg_Send_SetOwner(carried, 0);
    }
    if (remove) {
      scene::sceneAvatarRemoveInstX(carried);
    }
  }
  ClearCarryFlags(marker);
  if (marker_util::IsLocal(marker)) {
    SetPlayerActivity(kActivityCarrying, 0u);
  }
  SetDeflect(marker, kDeflectCarrying, 0);
}

// Leaving Outer: the directed avatar let go, the cursor back at the carrier (the put down sound for a local cursor) and
// the player no longer directing.
void LeaveOuter(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* directed = TokenPickedUp(marker);
  if (directed != nullptr) {
    LetGo(marker, directed);
  }
  SetDeflect(marker, kDeflectSplit, 0);
  cursorMarkerMoveCursorToCarrier(marker);
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->putDownCue);
    SetPlayerActivity(kActivityDirecting, 0u);
  }
}

// cursorMarkerHide(marker, 0) as the camera modes end, which the original inlines: the hidden tokens shown again (not
// while the camera tool is in hand), their effects started for a target and the garden's can do counts given back.
void ShowTokens(cursorMarker_s* marker) {
  cursorMarkerHide(marker, 0u, 0u, 1u);
}

// Leaving HeadCam: the cursor detached, its camera (the partner's for a couch cursor) reset, the tokens shown.
void LeaveHeadCam(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  cursorInstAttachToAvatar(marker->cursor, nullptr);
  cursorInst_s* cursor = marker->cursor;
  if (cursor->camera != nullptr) {
    if (cursor->couch != 0) {
      cursor = cursorInstGetPartnerCursor(cursor);
    }
    cursorCameraResetDefaultCamera(cursor->camera, 0u, 0u);
  }
  ShowTokens(marker);
}

// Leaving MindMeld: the controlled avatar put down, the cursor detached, the active scene's pad control controller lets
// go of it (kept as the one to release), the tokens shown.
void LeaveMindMeld(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  avatarInst_s* controlled = pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(token));
  support::supportPinataPickUpPuttingDown(controlled);
  cursorInstAttachToAvatar(marker->cursor, nullptr);
  // Without an active scene the original looks the controller up in guest address 236; natively there is none.
  app::appScene_s* scene = app::appSceneGetActiveScene();
  scene::sceneControl_s* found = scene != nullptr ? scene::sceneControlFindControllerFromObjDefId(&scene->control, kObjDefPadControl) : nullptr;
  if (found != nullptr) {
    PadControl* padControl = reinterpret_cast<PadControl*>(found);
    avatarInst_s* held = padControl->avatar;
    if (held == controlled && held != nullptr) {
      padControl->released = held;
      padControl->avatar = nullptr;
    }
  }
  ShowTokens(marker);
}

// Leaving Accessory: the accessory released and the first token's place and rotate abilities back.
void LeaveAccessory(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  ReleaseAccessory(marker);
  SetDeflect(marker, kDeflectAddingAccessory, 0);
  support::supportPinataMsg_Send_AbilityModify(Token(marker), kAbilityPlace, 1u);
  support::supportPinataMsg_Send_AbilityModify(Token(marker), kAbilityRotate, 1u);
}

// A local player's mail crate freed: the host frees the crate's user itself, a client of a session that is joining,
// running or starting tells the host.
void FreeMailCrate() {
  if (live::liveSessionInstIsClient(0u) == 0) {
    support::supportPinataServiceGetWorkspace()->slotKeys[support::kServiceCrateUser] = kKeyNobody;
    return;
  }
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  const int32_t state = session != nullptr ? platform::online::liveSessionInstGetState(session) : 0;
  if (state == kSessionStateA || state == kSessionStateC || state == kSessionStateB) {
    platform::online::meLiveSessionGroupSendToSingleBox(session, kSendToAll, platform::online::liveSessionInstGetHostAddress(session), 1u, kMsgCrateFree, kCrateFreeChannel, nullptr, nullptr, 0u, 0u);
  }
}

// Leaving DeliverCrate (unless to wait for the host): the delivered crate put down and removed, the target cleared; a
// local player's mail crate freed, then the delivery forgotten.
void LeaveDeliverCrate(const ModeChange& change) {
  if (change.mode == kMarkerModeProcessing) {
    return;
  }
  cursorMarker_s* marker = change.marker;
  avatarInst_s* crate = cursorMarkerGetPickedUp(marker);
  if (crate != nullptr) {
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), crate);
    support::supportPinataPickUpPutMeDownBoth(crate, 0u);
    scene::sceneAvatarRemoveInstX(crate);
    cursorMarkerSyncTarget(marker, nullptr);
    RefreshTargetInfo(marker);
  }
  if (marker_util::IsLocal(marker)) {
    SetPlayerActivity(kActivityDelivering, 0u);
    FreeMailCrate();
  }
  SetDeflect(marker, kDeflectDeliveringCrate, 0);
  marker->delivery = -1;
  ClearCarryFlags(marker);
}

// Leaving PackCrate: the crate let go and targeted again, the cursor back at the carrier; a local player's display,
// sound and crate box closed, and the host lets the avatar it held be interacted with again.
void LeavePackCrate(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* crate = TokenPickedUp(marker);
  if (marker_util::IsLocal(marker)) {
    ui::uiGameAvatarCloseDisplay(marker->cursor, crate, 0u);
  }
  LetGo(marker, crate);
  SetDeflect(marker, kDeflectPackingCrate, 0);
  ResyncOrRefresh(marker, crate);
  cursorMarkerMoveCursorToCarrier(marker);
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->putDownCue);
    SetPlayerActivity(kActivityPacking, 0u);
    CloseBox(&marker->crateBox);
  }
  if (live::liveSessionInstIsHosting(0u) != 0) {
    avatarInst_s* directed = marker->directed;
    if (directed != nullptr) {
      pinataobj::pinataobjSetInteractionPossible(directed, 1u);
    }
  }
  marker->directed = nullptr;
}

// Leaving UnpackCrate: the accessory released (or the unpacked items cleared), the crate (the cursor's when nothing is
// picked up) let go, the tokens' targets cleared, the host's cursor back at the carrier and the carrier's place ability
// back; a local player's sound and crate box closed.
void LeaveUnpackCrate(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  if (marker->accessory.shown != 0) {
    ReleaseAccessory(marker);
    support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPlace, 1u);
  } else {
    cursorMarkerCrateClearUnpackedItems(marker, nullptr);
  }
  avatarInst_s* crate = TokenPickedUp(marker);
  if (crate == nullptr) {
    crate = marker->cursor->crate;
  }
  if (crate != nullptr) {
    if (marker_util::IsLocal(marker)) {
      ui::uiGameAvatarCloseDisplay(marker->cursor, crate, 0u);
      support::supportPinataPickUpPuttingDown(crate);
    }
    SendCursorSelect(crate, 0u, nullptr);
    cursorMainRemoveAvatarFromIgnoreList(MarkerSceneCursors(marker), crate);
    if (live::liveSessionInstIsClient(0u) == 0) {
      pinataobj::pinataobjSetInteractionPossible(crate, 1u);
    }
  }
  SetDeflect(marker, kDeflectUnpackingCrate, 0);
  // meSetBothTokensTarget(marker, 0), inlined.
  if (entity::entityAvatarPinataCursorSetTarget(Token(marker), nullptr, 0u, 0u) != 0) {
    entity::entityAvatarPinataCursorSetTarget(Carrier(marker), nullptr, 0u, 0u);
  }
  if (live::liveSessionInstIsHosting(0u) != 0) {
    cursorMarkerMoveCursorToCarrier(marker);
  }
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPlace, 1u);
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->putDownCue);
    SetPlayerActivity(kActivityUnpacking, 0u);
    CloseBox(&marker->crateBox);
  }
  marker->cursor->crate = nullptr;
}

// Leaving UnpackCrateRemote: the accessory released, what is picked up put down on the entry target, the target info
// filled again; the host lets the cursor's crate be interacted with again and forgets it.
void LeaveUnpackCrateRemote(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  if (marker->accessory.shown != 0) {
    ReleaseAccessory(marker);
    support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPlace, 1u);
  }
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  if (picked != nullptr) {
    // The original puts it down on the target held at the start, passed as a word.
    support::supportPinataPickUpPutMeDownBoth(picked, change.targeted);
  }
  RefreshTargetInfo(marker);
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPlace, 1u);
  if (marker_util::IsLocal(marker)) {
    CloseBox(&marker->crateBox);
  }
  if (live::liveSessionInstIsClient(0u) == 0) {
    pinataobj::pinataobjSetInteractionPossible(marker->cursor->crate, 1u);
    marker->cursor->crate = nullptr;
  }
}

// Leaving Store: the carried crate's model killed, the items on sale taken back (and the store's interaction freed when
// this cursor held it), the store item let go and targeted again, the store closed.
void LeaveStore(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  gl::glModelKill(marker->crateModel);
  marker->crateModel = nullptr;
  avatarInst_s* item = TokenPickedUp(marker);
  if (marker_util::IsLocal(marker)) {
    ui::uiGameAvatarCloseDisplay(marker->cursor, item, 0u);
  }
  entity::scenecontrol::entitySceneControlPinataStoreTakeBackAllOnSale();
  if (live::liveSessionInstIsClient(0u) == 0) {
    const int8_t state = static_cast<int8_t>(entity::scenecontrol::entitySceneControlPinataStoreGetInteractionState());
    if (state == marker->cursor->sessionKey) {
      entity::scenecontrol::entitySceneControlPinataStoreSetInteractionState(kInteractionNobody);
    }
  }
  LetGo(marker, item);
  SetDeflect(marker, kDeflectPackingCrate, 0);
  ResyncOrRefresh(marker, item);
  cursorMarkerMoveCursorToCarrier(marker);
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->putDownCue);
  }
  entity::entityAvatarPinataStoreClose(item);
}

// What the old mode leaves behind (None, Combined, Processing and Tutorial leave nothing).
void LeaveMode(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  switch (marker->mode) {
    case kMarkerModePlace:
      LeavePlace(change);
      break;
    case kMarkerModeCarry:
      LeaveCarry(change);
      break;
    case kMarkerModeOuter:
      LeaveOuter(change);
      break;
    case kMarkerModeHeadCam:
      LeaveHeadCam(change);
      break;
    case kMarkerModeMindMeld:
      LeaveMindMeld(change);
      break;
    case kMarkerModeAccessory:
      LeaveAccessory(change);
      break;
    case kMarkerModeBuyFromShop:
      if (marker_util::IsLocal(marker)) {
        CloseBox(&marker->shopBox);
      }
      SetDeflect(marker, kDeflectBuying, 0);
      LeavePlace(change);
      break;
    case kMarkerModeSellToShop:
      if (marker_util::IsLocal(marker)) {
        LowerSceneCanDo(marker, kCanDoSell);
      }
      [[fallthrough]];
    case kMarkerModeFertiliserFromShop:
      if (marker_util::IsLocal(marker)) {
        CloseBox(&marker->shopBox);
      }
      SetDeflect(marker, kDeflectSelling, 0);
      break;
    case kMarkerModeDeliverCrate:
      LeaveDeliverCrate(change);
      break;
    case kMarkerModePackCrate:
      LeavePackCrate(change);
      break;
    case kMarkerModeUnpackCrate:
      LeaveUnpackCrate(change);
      break;
    case kMarkerModeUnpackCrateRemote:
      LeaveUnpackCrateRemote(change);
      break;
    case kMarkerModeCallOut:
      if (marker_util::IsLocal(marker)) {
        LowerSceneCanDo(marker, kCanDoCallOut);
        CloseBox(&marker->shopBox);
      }
      SetDeflect(marker, kDeflectCallOut, 0);
      break;
    case kMarkerModeSelectAccessoryAnimal:
      SetDeflect(marker, kDeflectSelectingAccessoryAnimal, 0);
      break;
    case kMarkerModeStore:
      LeaveStore(change);
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Between the modes
// ---------------------------------------------------------------------------------------------------------------------

// The cursor's nodes taken out of the scene cursors' three ignore lists (unlinked and freed).
void ForgetCursorInSceneLists(cursorInst_s* cursor, cursorMain_s* cursors) {
  for (cursorTargetList_s* list : cursors->ignoreLists) {
    cursorTargetListNode_s* node = static_cast<cursorTargetListNode_s*>(list->first.get());
    while (node != nullptr) {
      cursorTargetListNode_s* next = node->next;
      if (node->owner == cursor) {
        cursorTargetListNode_s* previous = node->previous;
        if (previous != nullptr) {
          previous->next = node->next;
        }
        cursorTargetListNode_s* after = node->next;
        if (after != nullptr) {
          after->previous = node->previous;
        }
        node->previous = nullptr;
        node->next = nullptr;
        gl::glMemFree(node);
      }
      node = next;
    }
  }
}

// The mode being entered noted; unless it is Processing the display boxes are closed and, in a scene, the cursor's list
// nodes rebuilt with the two tokens (the target reset unless the scene is ending). A pending item load is cancelled.
void RebuildTargetLists(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  marker->enteringMode = change.mode;
  if (change.mode != kMarkerModeProcessing) {
    CloseBox(&marker->shopBox);
    CloseBox(&marker->crateBox);
    cursorInst_s* cursor = marker->cursor;
    if (cursor->base.scene != nullptr) {
      ForgetCursorInSceneLists(cursor, util::SceneCursors(cursor->base.scene));
      cursorTargetListClear(marker->cursor->targetList);
      if (marker->ended == 0) {
        cursorTargetReset(change.target);
      }
      for (avatarInst_s* token : {Token(marker), Carrier(marker)}) {
        cursorInst_s* owner = marker->cursor;
        cursorTargetListAddAvatarToHead(owner->targetList, token, owner);
        AddToSceneCursors(marker, token);
      }
    }
  }
  if (marker->placing != 0) {
    asset::assetDbPackageManagerCancelLoad(&marker->placeUnit);
    marker->placing = 0;
  }
}

// ---------------------------------------------------------------------------------------------------------------------
// Entering the new mode
// ---------------------------------------------------------------------------------------------------------------------

// Entering Combined (and SellToShop after its own part): the target clamps to the nearest, the tool bag's targets
// ticked (not when selling) and the place unit made ready again.
void EnterCombined(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  ClampTarget(change.target);
  if (marker->mode != kMarkerModeSellToShop) {
    cursorToolBagTickTargets(change.target);
  }
  ResetPlaceUnit(marker);
}

// Entering Place, Carry or DeliverCrate (BuyFromShop after its own part): what is picked up becomes the target, searched
// for as a crate (a seed also searches planting targets, bait kind 43). A delivery from the post office itself idles
// the target; a local delivery checks the select action (135 from the post office, else 106). The player carries and
// the cursor's deflection state follows the mode. False when nothing is picked up (the caller recoils).
bool EnterCarrying(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  cursorTarget_s* target = change.target;
  avatarInst_s* picked = cursorMarkerGetPickedUp(marker);
  if (picked == nullptr) {
    return false;
  }
  const int32_t tag = picked->_pinata.tag;
  const int32_t kind = static_cast<int32_t>(picked->_pinata.tagClass);
  AddToSceneCursors(marker, picked);
  if (marker->mode == kMarkerModeDeliverCrate && marker->shop == nullptr && marker->fromShop != 0) {
    meFillTargetInfoStructureEx(target, picked, nullptr, 1u, 1u);
    IdleTarget(target);
  } else {
    if (kind != kKindSeed) {
      meFillTargetInfoStructureEx(target, picked, nullptr, 1u, 0u);
    }
    ClampTarget(target);
  }
  target->kindCount = 0;
  AllowKind(target, kKindCrate);
  if (kind == kKindSeed) {
    AllowKind(target, kKindPlantingTarget);
  }
  if (support::supportPinataTagIsBait(tag) != 0) {
    AllowKind(target, kKindBait);
  }
  cursorMarkerSyncTarget(marker, picked);
  if (marker_util::IsLocal(marker)) {
    uint32_t activity = kActivityCarrying;
    if (marker->mode == kMarkerModeDeliverCrate) {
      const bool fromPostOffice = marker->shop == nullptr && marker->fromShop != 0;
      uint32_t action[kActionWords] = {};
      support::supportPinataMsg_Send_ActionQuery(picked, kGroupDelivery, kSlotDelivery, action);
      const uint32_t select = fromPostOffice ? kActionSelectFromPostOffice : kActionSelect;
      if (select != action[0]) {
        action[0] = select;
        action[kActionSet] = 1;
        support::supportPinataMsg_Send_ActionModify(picked, kGroupDelivery, kSlotDelivery, action);
      }
      activity = kActivityDelivering;
    }
    SetPlayerActivity(activity, 1u);
  }
  switch (marker->mode) {
    case kMarkerModePlace:
      SetDeflect(marker, kDeflectPlacing, 1);
      break;
    case kMarkerModeCarry:
      SetDeflect(marker, kDeflectCarrying, 1);
      break;
    case kMarkerModeDeliverCrate:
      SetDeflect(marker, kDeflectDeliveringCrate, 1);
      break;
    default:
      break;
  }
  return true;
}

// Entering Outer: the target avatar directed (one another cursor directs makes that marker recoil), selected and picks
// up the first token, the cursor told; a local player directs and hears the select sound. Without a target the marker
// recoils.
void EnterOuter(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = change.targeted;
  if (avatar == nullptr) {
    cursorMarkerRecoil(marker, 1u, 0u);
    return;
  }
  cursorInst_s* directing = cursorMainGetCursorDirectingActor(avatar);
  if (directing != nullptr) {
    cursorMarkerRecoil(directing->marker, 0u, 0u);
  }
  ClampTarget(change.target);
  AddToSceneCursors(marker, avatar);
  SetDeflect(marker, kDeflectSplit, 1);
  SendCursorSelect(avatar, 1u, marker->cursor);
  const int32_t sceneType = app::appSceneGetThreadId(marker->cursor->base.scene);
  SayCarrierTargeted(marker, sceneType);
  PickUp(avatar, Token(marker));
  if (marker_util::IsLocal(marker)) {
    SetPlayerActivity(kActivityDirecting, 1u);
  }
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->selectCue);
    cursorMarkerNetSyncSendSelect(marker->cursor, avatar);
  }
}

// Entering HeadCam: the cursor attached to the target avatar, which the camera's avatar (the partner's for a couch
// cursor) is told to follow; the tokens hidden.
void EnterHeadCam(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = change.targeted;
  cursorInstAttachToAvatar(marker->cursor, avatar);
  meFillTargetInfoStructureEx(change.target, avatar, nullptr, 1u, 0u);
  cursorInst_s* cursor = marker->cursor;
  if (cursor->couch != 0) {
    cursor = cursorInstGetPartnerCursor(cursor);
  }
  avatarInst_s* owner = cursor->camera->avatar;
  support::supportPinataMsgAvatar_s msg;
  obj::objMsgInit(&msg.head, kMsgHeadCam);
  msg.avatar = avatar;
  obj::objInstSendMsg(&owner->objectInstance, &msg.head);
  cursorMarkerHide(marker, 1u, 0u, 1u);
}

// Entering MindMeld: the cursor attached to the target avatar, which picks up the active token and the pad control
// controller takes; the tokens hidden.
void EnterMindMeld(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = change.targeted;
  cursorInstAttachToAvatar(marker->cursor, avatar);
  meFillTargetInfoStructureEx(change.target, avatar, nullptr, 1u, 1u);
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  PickUp(avatar, token);
  scene::sceneControlObjInst_s* controller = entity::scenecontrol::entitySceneControlTestPinataActorPadControl_meGetController();
  if (controller != nullptr) {
    reinterpret_cast<PadControl*>(controller)->wanted = avatar;
  }
  cursorMarkerHide(marker, 1u, 0u, 1u);
}

// Entering Accessory: the target clamps to the nearest and the first token can no longer place or rotate.
void EnterAccessory(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  ClampTarget(change.target);
  support::supportPinataMsg_Send_AbilityModify(Token(marker), kAbilityPlace, 0u);
  support::supportPinataMsg_Send_AbilityModify(Token(marker), kAbilityRotate, 0u);
  SetDeflect(marker, kDeflectAddingAccessory, 1);
}

// Entering SellToShop: its search flags, and for a local player the sell count raised and the shop box opened.
void EnterSellToShop(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  SetSearchFlags(change.target, kSearchSell, 0u, 0u);
  if (marker_util::IsLocal(marker)) {
    RaiseSceneCanDo(marker, kCanDoSell);
    cursorMarkerInitShopDisplayBox(marker);
  }
  SetDeflect(marker, kDeflectSelling, 1);
}

// Entering FertiliserFromShop: a local player's shop box shows the tool's avatar; the target takes the tool's mode.
void EnterFertiliserFromShop(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  if (marker_util::IsLocal(marker)) {
    ShowShopItem(marker, marker->cursor->tool->avatar);
  }
  SetDeflect(marker, kDeflectBuying, 1);
  cursorTargetSetMode(change.target, static_cast<uint32_t>(marker->cursor->tool->targetMode));
}

// Entering PackCrate with a target: its search flags (by crate tag; other avatars get their display), selected and
// picks up the first token, the carrier loses its pack abilities and is targeted. A local player gets the crate box, the
// select sound and message, the packing activity and (but for the crate tags) the crate character event; the host
// keeps the avatar from being interacted with.
void EnterPackCrate(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = change.targeted;
  if (avatar == nullptr) {
    return;
  }
  const int32_t tag = avatar->_pinata.tag;
  uint32_t flags = kSearchPack;
  if (tag == kTagCrate) {
    flags = kSearchPackCrate;
  } else if (tag == kTagCrateOther) {
    flags = kSearchPackCrateOther;
  } else {
    ui::uiGameAvatarShowDisplay(marker->cursor, avatar);
  }
  SetSearchFlags(change.target, flags, 0u, 0u);
  marker->crateBlocked = 0;
  ClampTarget(change.target);
  AddToSceneCursors(marker, avatar);
  SendCursorSelect(avatar, 1u, marker->cursor);
  PickUp(avatar, Token(marker));
  if (marker_util::IsLocal(marker)) {
    cursorMarkerInitCrateDisplayBox(marker);
  }
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPackA, 0u);
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPackB, 0u);
  SayCarrierTargeted(marker, util::AppSceneType(marker->cursor->base.scene));
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->selectCue);
    cursorMarkerNetSyncSendSelect(marker->cursor, avatar);
    SetPlayerActivity(kActivityPacking, 1u);
    const int32_t packed = avatar->_pinata.tag;
    if (packed != kTagCrate && packed != kTagCrateOther) {
      const uint32_t user = pad::padInfoGetUser(marker->cursor->controls->pad);
      // The cursor is the line's avatar, as the original passes it.
      game::gameEventSendCharacterFromTableWithArgs(kEventCrate, kEventCrateCharacter, 0u, reinterpret_cast<avatarInst_s*>(marker->cursor.get()), 0u, 1u, nullptr, nullptr, 0u, user);
    }
  }
  if (live::liveSessionInstIsHosting(0u) != 0) {
    marker->directed = avatar;
    pinataobj::pinataobjSetInteractionPossible(avatar, 0u);
  }
  SetDeflect(marker, kDeflectPackingCrate, 1);
}

// Entering UnpackCrate with a target, for a local player: the crate's display, the target idled, the crate selected and
// picks up the first token with the crate box open, the carrier targeted without its pack abilities, the unpack sound
// and activity. A crate holding avatars unpacks the first; one holding an accessory sets it up on the marker (the
// carrier can no longer place). The crate is then not interactable.
void EnterUnpackCrate(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* crate = change.targeted;
  if (crate == nullptr || !marker_util::IsLocal(marker)) {
    return;
  }
  if (crate->scene != nullptr) {  // native only: a picture's crate is in no scene and shows nothing
    ui::uiGameAvatarShowDisplay(marker->cursor, crate);
  }
  IdleTarget(change.target);
  AddToSceneCursors(marker, crate);
  SetDeflect(marker, kDeflectUnpackingCrate, 1);
  SendCursorSelect(crate, 1u, marker->cursor);
  PickUp(crate, Token(marker));
  cursorMarkerInitCrateDisplayBox(marker);
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPackA, 0u);
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPackB, 0u);
  SayCarrierTargeted(marker, util::AppSceneType(marker->cursor->base.scene));
  marker->shopCount = 0;
  mePlaySoundEffect(marker->selectCue);
  SetPlayerActivity(kActivityUnpacking, 1u);
  const pinataactor::pinataactorAccessoryTypeInTransit_s& held = entity::CrateOf(crate)->accessory;
  if (held.tag == kAccessoryCoins || held.tag == kAccessoryTagNone) {
    cursorMarkerCrateUnpackAvatarFromCrate(marker, crate);
    pinataobj::pinataobjSetInteractionPossible(crate, 0u);
    return;
  }
  SetSearchFlags(change.target, kSearchAccessory, 0u, 0u);
  // entityAvatarPinataCrateInstGetAccessory and its colour, inlined.
  const int32_t tag = held.tag == kAccessoryCoins ? kAccessoryTagNone : held.tag;
  const int32_t colour = held.colour;
  cursorMarker_meInitAccessory(marker, tag, static_cast<uint32_t>(colour), 0u, -1);
  ClampTarget(change.target);
  support::supportPinataMsg_Send_AbilityModify(Carrier(marker), kAbilityPlace, 0u);
  pinataobj::pinataobjSetInteractionPossible(crate, 0u);
}

// Entering UnpackCrateRemote: what is picked up (else the target avatar) becomes the target, no kinds searched for.
void EnterUnpackCrateRemote(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = cursorMarkerGetPickedUp(marker);
  if (avatar == nullptr) {
    avatar = change.targeted;
  }
  AddToSceneCursors(marker, avatar);
  meFillTargetInfoStructureEx(change.target, avatar, nullptr, 1u, 0u);
  ClampTarget(change.target);
  change.target->kindCount = 0;
  cursorMarkerSyncTarget(marker, avatar);
}

// Entering CallOut: the marker's own search flags (the gift's look), and for a local player the call out count taken
// and the shop box.
void EnterCallOut(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  SetSearchFlags(change.target, marker->gift.look[0], marker->gift.look[1], marker->gift.look[2]);
  if (marker_util::IsLocal(marker)) {
    const int32_t set = support::supportSceneIsThisASubGardenScene(marker->cursor->base.scene);
    ui::uiGameCanDoTake(static_cast<uint32_t>(set), ui::uiGameCanDoGetCount(set, kCanDoCallOut));
    cursorMarkerInitShopDisplayBox(marker);
  }
  ClampTarget(change.target);
  SetDeflect(marker, kDeflectCallOut, 1);
}

// Entering SelectAccessoryAnimal: its search flags and the target clamps to the nearest.
void EnterSelectAccessoryAnimal(const ModeChange& change) {
  SetSearchFlags(change.target, kSearchAccessory, 0u, 0u);
  ClampTarget(change.target);
  SetDeflect(change.marker, kDeflectSelectingAccessoryAnimal, 1);
}

// Entering the tutorial mode: only kind 40 searched for, the active token's menu ability off and its action for group
// 3, slot 5 set to 82; the place unit made ready again.
void EnterTutorial(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  change.target->kindCount = 0;
  ClampTarget(change.target);
  AllowKind(change.target, kKindPlaceable);
  avatarInst_s* token = cursorMarkerGetActiveToken(marker);
  support::supportPinataMsg_Send_AbilityModify(token, kAbilityMenu, 0u);
  uint32_t action[kActionWords] = {};
  support::supportPinataMsg_Send_ActionQuery(token, kGroupTutorial, kSlotTutorial, action);
  action[0] = kActionTutorial;
  support::supportPinataMsg_Send_ActionModify(token, kGroupTutorial, kSlotTutorial, action);
  ResetPlaceUnit(marker);
}

// Entering Store: the target avatar selected, the carried crate's model made, the avatar picks up the first token; a
// local player gets the select sound and message; the store opened.
void EnterStore(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  avatarInst_s* avatar = change.targeted;
  ClampTarget(change.target);
  AddToSceneCursors(marker, avatar);
  SendCursorSelect(avatar, 1u, marker->cursor);
  SayCarrierTargeted(marker, util::AppSceneType(marker->cursor->base.scene));
  uint8_t aid[asset::kAidSize] = {};
  game::gameAssetRefGetAid(kStoreModelName, aid);
  marker->crateModel = gl::glModelMake(aid, 1u);
  marker->crateBlocked = 0;
  PickUp(avatar, Token(marker));
  if (marker_util::IsLocal(marker)) {
    mePlaySoundEffect(marker->selectCue);
    cursorMarkerNetSyncSendSelect(marker->cursor, avatar);
  }
  SetDeflect(marker, kDeflectPackingCrate, 1);
  entity::entityAvatarPinataStoreOpen(avatar);
}

// What the new mode sets up. False when a carrying mode has nothing picked up and the marker recoiled instead.
bool EnterMode(const ModeChange& change) {
  cursorMarker_s* marker = change.marker;
  switch (change.mode) {
    case kMarkerModeCombined:
      EnterCombined(change);
      break;
    case kMarkerModeSellToShop:
      EnterSellToShop(change);
      EnterCombined(change);
      break;
    case kMarkerModeBuyFromShop:
      if (marker_util::IsLocal(marker)) {
        ShowShopItem(marker, cursorMarkerGetPickedUp(marker));
      }
      SetDeflect(marker, kDeflectBuying, 1);
      [[fallthrough]];
    case kMarkerModePlace:
    case kMarkerModeCarry:
    case kMarkerModeDeliverCrate:
      if (!EnterCarrying(change)) {
        cursorMarkerRecoil(marker, 0u, 0u);
        return false;
      }
      break;
    case kMarkerModeOuter:
      EnterOuter(change);
      break;
    case kMarkerModeHeadCam:
      EnterHeadCam(change);
      break;
    case kMarkerModeMindMeld:
      EnterMindMeld(change);
      break;
    case kMarkerModeAccessory:
      EnterAccessory(change);
      break;
    case kMarkerModeFertiliserFromShop:
      EnterFertiliserFromShop(change);
      break;
    case kMarkerModePackCrate:
      EnterPackCrate(change);
      break;
    case kMarkerModeUnpackCrate:
      EnterUnpackCrate(change);
      break;
    case kMarkerModeUnpackCrateRemote:
      EnterUnpackCrateRemote(change);
      break;
    case kMarkerModeCallOut:
      EnterCallOut(change);
      break;
    case kMarkerModeSelectAccessoryAnimal:
      EnterSelectAccessoryAnimal(change);
      break;
    case kMarkerModeTutorial:
      EnterTutorial(change);
      break;
    case kMarkerModeStore:
      EnterStore(change);
      break;
    default:
      break;
  }
  return true;
}

}  // namespace

// cursorMarkerSetMarkerMode(marker, mode, actionInterface): the marker changes mode under the action interface (kept,
// with the one before, when it changes): the old mode lets go of what it carried, directed or showed, the cursor's
// target lists are rebuilt with the tokens, and the new mode picks up, selects and shows what it works on. The tokens'
// active flags follow the carrying modes and the cursor takes the appearance for its target (the tool's avatar first).
// A carrying mode with nothing picked up recoils and stops there. The original returns what the appearance (or the
// recoil) left in r3, which no caller reads.
void cursorMarkerSetMarkerMode(cursorMarker_s* marker, uint32_t mode, uint32_t a) {
  const int32_t actionInterface = static_cast<int32_t>(a);
  const int32_t previous = marker->helpMode;
  cursorTarget_s* target = marker->cursor->target;
  const ModeChange change{marker, static_cast<int32_t>(mode), target, target->info.avatar};
  if (actionInterface != previous) {
    marker->previousInterface = previous;
    marker->helpMode = actionInterface;
  }
  LeaveMode(change);
  RebuildTargetLists(change);
  marker->mode = change.mode;
  if (!EnterMode(change)) {
    return;
  }
  const bool carrier = marker_util::CarrierMode(marker);
  entity::CursorAvatarOf(Token(marker))->active = carrier ? 0u : 1u;
  entity::CursorAvatarOf(Carrier(marker))->active = carrier ? 1u : 0u;
  cursorInst_s* cursor = marker->cursor;
  cursorTool_s* tool = cursor->tool;
  avatarInst_s* focus = tool != nullptr ? tool->avatar.get() : cursor->target->info.avatar.get();
  cursor_meSetAppearanceForTarget(cursor, focus);
}
DETIP_NATIVE(sub_822DBA30, cursorMarkerSetMarkerMode);

}  // namespace detip::native::cursor
