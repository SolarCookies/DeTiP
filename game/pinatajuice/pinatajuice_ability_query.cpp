// pinatajuice_ability_query, native (part of stage 1's pinatajuiceInstMessageHandler, 0x8251CF58): message 292, whether
// an ability of the juice is allowed to a player: the cursor that asks found, the tutorial's say, the juice's ability
// table, and each ability's own rules. The answers are the original's words: 0 or 1, or what the ability table holds.

#include <cstdint>

#include "game/cursor/cursor_marker.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_slotmachine/entity_avatar_pinata_slotmachine_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store.h"
#include "game/game/game_digitalobjects.h"
#include "game/garden/garden_access.h"
#include "game/live/live_session/live_session_send.h"
#include "game/pinatajuice/pinatajuice_message_support.h"
#include "game/player/player_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_shop_types.h"
#include "game/support/support_pinata_sweet.h"
#include "game/tags/sweet_tags.h"
#include "game/ui/ui_game.h"

namespace detip::native::pinatajuice {

namespace {

using namespace message_support;
using entity::CrateOf;
using entity::CursorAvatarOf;

using AbilityQuery = support::supportPinataMsgAbilityQuery_s;

// Property bits of the juice (props).
constexpr uint32_t kPropertiesNoMarking = 0xE0;  // any of them: abilities 10 and 155 refused
constexpr uint32_t kPropertyCrateable = 0x8000000;

// The tag classes (supportPinataTagClass_e, as the beta names them) the query tests.
constexpr uint32_t kClassCrate = 10;
constexpr uint32_t kClassCursor = 11;
constexpr uint32_t kClassEgg = 12;
constexpr uint32_t kClassFertiliserPile = 15;
constexpr uint32_t kClassSlotMachine = 31;

// The tags the query tests.
constexpr int32_t kTagCrateA = 171;
constexpr int32_t kTagCrateB = 173;
constexpr int32_t kTagFirstLocked = 467;  // juice tags 467 to 474 refuse abilities 7, 8 and 22 below mode 2
constexpr int32_t kTagLastLocked = 474;
constexpr int32_t kTagSlotA = 29;
constexpr int32_t kTagSlotB = 32;

// The garden region (supportPinataAvatarGetGardenRegionAtPosition) the tutorial and ability 17 test, and the body flag
// that says an actor is in it.
constexpr uint32_t kRegionHome = 3;
constexpr uint32_t kBodyFlagInHomeRegion = 99;

// The cursor modes that take no tools and the one whose cursor is refused, and the marker's action groups tested.
constexpr int32_t kCursorModeFirstBusy = 6;
constexpr int32_t kCursorModeLastBusy = 7;
constexpr int32_t kCursorModeRefused = 2;
constexpr int32_t kMarkerHelpOwn = 10;  // the marker's own abilities (no active token)
constexpr int32_t kMarkerHelpRotate = 14;

constexpr uint32_t kCanDoHoldsAbility128 = 180;  // the can do count that holds ability 128 back
constexpr uint32_t kGiftServices = 9;            // the services whose player's key ability 104 looks through
constexpr int32_t kSceneStateActive = 1;
constexpr uint32_t kBoxCursors = 2;
constexpr int32_t kUserStateActiveLocally = 1;  // liveUserState_e: signed in, but not to Live

bool IsSlotTag(int32_t tag) {
  return tag == kTagSlotA || tag == kTagSlotB;
}

// One of the box's two cursors in a scene: 0 the main one, 1 the couch one.
cursor::cursorInst_s* BoxCursor(app::appScene_s* scene, uint32_t index) {
  const cursor::cursorMain_s* cursors = cursor::cursorMainGetWorkspace(scene);
  return index == 0 ? cursors->main : cursors->couch;
}

// The avatar a cursor's marker holds, found through the juice of the marker's first token.
avatarInst_s* MarkerHeld(const cursor::cursorInst_s* cursor) {
  return pinatajuiceGetPickedUp(JuiceOf(cursor->marker->tokens[0]));
}

const avatarInst_s* TargetOf(const cursor::cursorInst_s* cursor) {
  return cursor->target->info.avatar;
}

// Whether a cursor takes no tools: it may not open them, and is in one of its two busy modes.
bool TakesNoTools(cursor::cursorInst_s* cursor) {
  return cursor::cursorInstCanOpenTools(cursor) == 0 && cursor->wantedMode >= kCursorModeFirstBusy && cursor->wantedMode <= kCursorModeLastBusy;
}

// Whether the avatar stands in the home region: an actor by its body's flag.
bool IsInHomeRegion(avatarInst_s* avatar) {
  return IsActorKind(avatar) ? BodyFlag(avatar, kBodyFlagInHomeRegion) : support::supportPinataAvatarGetGardenRegionAtPosition(avatar) == kRegionHome;
}

// The query's cursor of the asking player in a scene: the scene's cursor for the player's key, or its partner when the
// query asks. Null when there is none.
cursor::cursorInst_s* QueryCursor(app::appScene_s* scene, const player::playerInst_s* player, const AbilityQuery* msg) {
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(CursorsOf(scene), player->key);
  if (msg->a == 0) {
    return cursor;
  }
  return cursor != nullptr ? cursor::cursorInstGetPartnerCursor(cursor) : nullptr;
}

// Whether the tutorial holds back abilities 3, 4, 5, 94, 152 and 154 on the pinata: not a slot machine; a cursor avatar
// while its cursor takes no tools; anything else out of the home region.
bool TutorialHoldsBack(const pinatajuiceInst_s* juice) {
  avatarInst_s* owner = juice->avatar;
  const uint32_t kind = ClassOf(owner);
  if (kind == kClassSlotMachine) {
    return false;
  }
  if (kind == kClassCursor && !IsActorKind(owner)) {
    return TakesNoTools(CursorAvatarOf(owner)->player);
  }
  return !IsInHomeRegion(owner);
}

// Abilities 103 and 106: the abilities of the cursor in the garden scene (the marker's token's, unless the marker shows
// its own). Ability 103 is refused for mode 1 players while the marker shows neither its own nor the rotate actions.
// The cursor found, which replaces the query's, is returned.
cursor::cursorInst_s* QueryMarkerAbility(AbilityQuery* msg, const player::playerInst_s* player, uint32_t mode, const uint32_t* abilities) {
  cursor::cursorInst_s* cursor = QueryCursor(garden::gardenMainGetTopMostGardenScene(), player, msg);
  if (cursor == nullptr || cursor->marker == nullptr) {
    return cursor;
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  if (marker->helpMode != kMarkerHelpOwn) {
    abilities = JuiceOf(cursor::cursorMarkerGetActiveToken(marker))->abilities;
  }
  msg->answer = abilities[msg->ability];
  if (mode == 1 && marker->helpMode != kMarkerHelpOwn && marker->helpMode != kMarkerHelpRotate && msg->ability == 103) {
    msg->answer = 0;
  }
  return cursor;
}

// Ability 104: allowed when the shop whose player the cursor's is (found by its key among the nine) has items in its
// list. With a key of no shop the guest reads a half word past the lists; natively that is no items.
uint32_t QueryShopListAbility(const cursor::cursorInst_s* cursor) {
  const support::supportPinataServiceWorkspace_s* services = support::supportPinataServiceGetWorkspace();
  for (uint32_t index = 0; index < kGiftServices; ++index) {
    if (static_cast<int8_t>(services->slotKeys[index]) == cursor->sessionKey) {
      return services->lists[index].listSize != 0 ? 1u : 0u;
    }
  }
  return 0;
}

// Ability 129: a host only crate the marker holds needs a count on the marker, others need contents; both mode 2.
uint32_t QueryCrateAbility(const cursor::cursorInst_s* cursor, uint32_t mode) {
  const avatarInst_s* held = MarkerHeld(cursor);
  if (held == nullptr || mode != 2) {
    return 0;
  }
  const entity::entityAvatarPinataCrateInst_s* crate = CrateOf(held);
  if ((crate->properties & entity::kCratePropertyHostOnly) != 0) {
    return cursor->marker->shopCount > 0 ? 1u : 0u;
  }
  return crate->storage.numOfObj != 0 ? 1u : 0u;
}

// Ability 130: with the rotate tool, whether the marker has a count, else the table's; mode 2 only.
uint32_t QueryRotateAbility(const cursor::cursorInst_s* cursor, uint32_t mode, uint32_t allowed) {
  const cursor::cursorMarker_s* marker = cursor->marker;
  const uint32_t answer = marker->mode != kToolRotate ? allowed : marker->shopCount != 0 ? 1u : 0u;
  return (mode == 2 ? 1u : 0u) & answer;
}

// Ability 184: refused for a client; for others allowed when the active scene's store has room (a slot not yet full of
// pinatas) and the marker holds nothing. Without a scene the guest reads the store through address 0, which gives no
// slots; natively a missing scene, garden or store is refused.
uint32_t QueryStoreAbility(const cursor::cursorInst_s* cursor) {
  const avatarInst_s* held = cursor::cursorMarkerGetPickedUp(cursor->marker);
  if (live::IsClient()) {
    return 0;
  }
  const app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateActive);
  const garden::gardenMain_s* garden = scene != nullptr ? scene->game->garden.get() : nullptr;
  const entity::scenecontrol::entitySceneControlPinataStoreInst_s* store = garden != nullptr ? garden::gardenMainGetStore(garden) : nullptr;
  if (store == nullptr) {
    return 0;
  }
  for (uint32_t index = 0; index < store->numStoreSlots; ++index) {
    const auto* slot = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataStoreSlot_s*>(store->slotList.base.get() + index * store->slotList.blockSize);
    if (store->numItems - slot->itemCount < store->numItems) {
      return held == nullptr ? 1u : 0u;
    }
  }
  return 0;
}

// Ability 17 on a crate: the cursor (of the two in the crate's scene) targeting it holds an avatar that may go in. Only
// the crates of tags 171 and 173 take it so, with room for it, and 173 takes only an animal marked crateable.
uint32_t CrateTakesHeld(avatarInst_s* crate, const AbilityQuery* msg) {
  if (crate->scene == nullptr) {
    return 0;
  }
  for (uint32_t index = 0; index < kBoxCursors; ++index) {
    cursor::cursorInst_s* cursor = BoxCursor(crate->scene, index);
    if (cursor == nullptr || TargetOf(cursor) != crate) {
      continue;
    }
    avatarInst_s* held = MarkerHeld(cursor);
    if (held == nullptr) {
      return 0;
    }
    const uint32_t takes = static_cast<uint32_t>(support::meCanAvatarGoInCrate(held, msg->a, msg->player));
    const int32_t tag = TagOf(crate);
    if (takes == 0 || (tag != kTagCrateA && tag != kTagCrateB) || entity::entityAvatarPinataCrateStorageCanAdd(crate, held, nullptr, cursor) == 0) {
      return 0;
    }
    if (tag == kTagCrateB && (ClassOf(held) != kClassAnimal || (JuiceOf(held)->props & kPropertyCrateable) == 0)) {
      return 0;
    }
    return takes;
  }
  return 0;
}

// Ability 17: for a crate whether it takes what is held, for a cursor avatar not while its cursor takes no tools, for
// anything else whether it stands in the home region. A mode 1 player is then refused when one of the two cursors
// targeting it holds an animal while the target is an animal of another tag, an egg, or of tag 1355 or 1374.
void QueryAbility17(const pinatajuiceInst_s* juice, avatarInst_s* avatar, AbilityQuery* msg, uint32_t allowed, uint32_t mode) {
  if (allowed == 0) {
    return;
  }
  const uint32_t kind = ClassOf(avatar);
  if (kind == kClassCrate) {
    msg->answer = CrateTakesHeld(avatar, msg);
  } else if (kind != kClassCursor) {
    msg->answer = IsInHomeRegion(juice->avatar) ? 1u : 0u;
  } else if (TakesNoTools(CursorAvatarOf(avatar)->player)) {
    msg->answer = 0;
  }
  if (msg->answer == 0 || mode != 1) {
    return;
  }
  for (uint32_t index = 0; index < kBoxCursors; ++index) {
    const cursor::cursorInst_s* cursor = BoxCursor(app::appSceneGetThreadWorkspace(kSceneStateActive), index);
    if (cursor == nullptr) {
      continue;
    }
    const avatarInst_s* held = MarkerHeld(cursor);
    const avatarInst_s* target = TargetOf(cursor);
    if (target != avatar || held == nullptr || ClassOf(held) != kClassAnimal) {
      continue;
    }
    const int32_t targetTag = TagOf(target);
    const bool otherAnimal = TagOf(held) != targetTag && ClassOf(target) == kClassAnimal;
    if (otherAnimal || ClassOf(target) == kClassEgg || tags::IsBadSweet(targetTag)) {
      msg->answer = 0;
    }
  }
}

// Ability 126 on a slot machine: allowed (with the table's answer) when the default user is present and the crate of
// the selected item was not sent by that user.
uint32_t SlotMachineCrateAllowed(avatarInst_s* machine, uint32_t allowed) {
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  if (live::liveUserGroupIsUserSet(user) == 0) {
    return 0;
  }
  const entity::SlotMachineItem* item = entity::entityAvatarPinataSlotMachineGetSelectedItem(machine);
  const support::supportPinataCrate_s* crate = support::supportPinataCrateTableGetCrate(item->label);
  return (live::liveUserGroupGetUserId(user) == crate->header.senderId ? 0u : 1u) & allowed;
}

// Ability 131: on a client, a crate the marker holds is refused while it holds special avatars, and a slot crate (tag 29
// or 32); so is a default user signed in locally only.
void QueryCrateOpenAbility(AbilityQuery* msg, const cursor::cursorInst_s* cursor) {
  if (!live::IsClient()) {
    return;
  }
  avatarInst_s* held = MarkerHeld(cursor);
  if (held != nullptr && ClassOf(held) == kClassCrate && (CrateOf(held)->numWildcards > 0 || IsSlotTag(support::meGetCrateContentTag(held)))) {
    msg->answer = 0;
  }
  if (live::liveUserGroupGetDefaultUsersState() == kUserStateActiveLocally) {
    msg->answer = 0;
  }
}

// The rest of the abilities: the ability table's answer (already in the message, and `allowed`), narrowed by the
// ability's own rules. Most need the player's mode to be 2, or not 0.
void QueryTableAbility(const pinatajuiceInst_s* juice, avatarInst_s* avatar, AbilityQuery* msg, uint32_t allowed, uint32_t mode, const cursor::cursorInst_s* cursor) {
  const uint32_t anyMode = mode != 0 ? 1u : 0u;
  const uint32_t mode2 = mode == 2 ? 1u : 0u;
  switch (msg->ability) {
    case 3: case 21: case 115: case 124: case 125: case 152: case 153: case 155: case 171: case 172: case 173: case 207: case 209: case 211:
      msg->answer = anyMode & allowed;
      return;
    case 83:
      if (ClassOf(avatar) == kClassFertiliserPile) {
        msg->answer = anyMode & allowed;
      }
      return;
    case 7: case 8: case 22:
      if (mode < 2 && juice->tag >= kTagFirstLocked && juice->tag <= kTagLastLocked) {
        msg->answer = 0;
      }
      return;
    case 94:
      msg->answer = support::meIsHolderIdle(avatar) & allowed;
      [[fallthrough]];
    case 9:
      msg->answer &= support::supportPinataShopCanItemReallyBeMarkedForSale(avatar);
      [[fallthrough]];
    case 24: case 25: case 110: case 111: case 112: case 127: case 129: case 154: case 156: case 157: case 158: case 159: case 163: case 164: case 208:
      msg->answer &= mode2;
      return;
    case 10:
      msg->answer = (juice->props & kPropertiesNoMarking) != 0 ? 0u : anyMode & allowed;
      return;
    case 12: {
      if (allowed == 0 || ClassOf(avatar) != kClassCursor) {
        return;
      }
      pinatajuiceInst_s* avatarJuice = JuiceOf(avatar);
      if (avatarJuice->pickup.pickingUp.id.id == 0) {
        return;
      }
      const avatarInst_s* picked = pinatajuiceGetPickingUp(avatarJuice);
      if (ClassOf(picked) == kClassCrate) {
        msg->answer = JuiceOf(picked)->abilities.get()[msg->ability];
      }
      return;
    }
    case 17:
      QueryAbility17(juice, avatar, msg, allowed, mode);
      return;
    case 19:
      if (allowed == 0) {
        return;
      }
      msg->answer = support::supportPinataActorTalkToPlayerCheckCanTalk(avatar) & anyMode;
      if (live::IsClient() && cursor->couch != 0) {
        msg->answer = 0;
      }
      return;
    case 122:
      msg->answer = IsSlotTag(TagOf(avatar)) && live::IsClient() ? 0u : mode2 & msg->answer;
      return;
    case 126:
      if (ClassOf(avatar) == kClassSlotMachine) {
        msg->answer = SlotMachineCrateAllowed(avatar, allowed);
      }
      msg->answer &= mode2;
      return;
    case 128:
      msg->answer = mode2 & allowed;
      if (msg->answer != 0 && ui::uiStateGetWord(kCanDoHoldsAbility128) != 0) {
        msg->answer = 0;
      }
      return;
    case 131:
      QueryCrateOpenAbility(msg, cursor);
      return;
    case 137:
      if (live::IsClient()) {
        msg->answer = 0;
      }
      return;
    case 190: case 191:
      if (allowed != 0) {
        msg->answer = anyMode;
      }
      return;
    default:
      return;
  }
}

// The query refused, with whether that counts as answered.
void Refuse(AbilityQuery* msg, uint32_t answered) {
  msg->answer = 0;
  msg->answered = answered;
}

}  // namespace

// pinatajuiceHandleAbilityQuery(juice, avatar, msg) (inlined in the message handler): the cursor of the asking player in
// the scene is found (none: refused and answered); the tutorial may refuse first; then the juice's ability table
// answers (no table, or answered already: refused and not answered), narrowed by each ability's rules. An allowed
// ability is finally refused when the cursor's marker is between modes, when it is a local cursor in mode 2, or when the
// cursor's partner is blocked from it. The player's mode is its permissions (0 none, 1 the starter stage, 2 full).
void pinatajuiceHandleAbilityQuery(pinatajuiceInst_s* juice, avatar::avatarInst_s* avatar, support::supportPinataMsgAbilityQuery_s* msg) {
  const player::playerInst_s* player = msg->player;
  if (player == nullptr) {
    Refuse(msg, 1);
    return;
  }
  const uint32_t mode = player->permissions;
  const bool remote = live::liveSessionInstIsActive(0) != 0 && live::liveSessionInstIsUserLocal(0, player->key) == 0;
  app::appScene_s* scene = remote ? app::appSceneGetSceneInState(kSceneStateActive) : garden::gardenMainGetTopMostGardenScene();
  cursor::cursorInst_s* cursor = QueryCursor(scene, player, msg);
  if (cursor == nullptr || cursor->marker == nullptr) {
    Refuse(msg, 1);
    return;
  }
  switch (msg->ability) {
    case 3: case 4: case 5: case 94: case 152: case 154:
      if (ui::uiTutorialGetReleased() == 0 && TutorialHoldsBack(juice)) {
        Refuse(msg, 1);
      }
      break;
    default:
      break;
  }
  const uint32_t* abilities = juice->abilities;
  if (abilities == nullptr || msg->answered != 0) {
    Refuse(msg, 0);
    return;
  }
  msg->answered = 1;
  bool fromTable = false;
  switch (msg->ability) {
    case 103: case 106:
      cursor = QueryMarkerAbility(msg, player, mode, abilities);
      break;
    case 104:
      msg->answer = QueryShopListAbility(cursor);
      break;
    case 129:
      msg->answer = QueryCrateAbility(cursor, mode);
      break;
    case 130:
      msg->answer = QueryRotateAbility(cursor, mode, abilities[msg->ability]);
      break;
    case 155:
      fromTable = (juice->props & kPropertiesNoMarking) == 0;
      if (!fromTable) {
        msg->answer = 0;
      }
      break;
    case 183:
      msg->answer = entity::scenecontrol::entitySceneControlPinataStoreGetStoreFull() == 0 && mode != 0 ? 1u : 0u;
      break;
    case 184:
      msg->answer = QueryStoreAbility(cursor);
      break;
    default:
      fromTable = true;
      break;
  }
  if (fromTable) {
    const uint32_t allowed = abilities[msg->ability];
    msg->answer = allowed;
    QueryTableAbility(juice, avatar, msg, allowed, mode, cursor);
  }
  if (msg->answer == 0 || cursor == nullptr) {
    return;
  }
  const cursor::cursorMarker_s* marker = cursor->marker;
  if ((marker != nullptr && marker->mode != marker->enteringMode) || (IsLocalCursor(cursor) && cursor->mode == kCursorModeRefused)) {
    msg->answer = 0;
    return;
  }
  cursor::cursorInst_s* partner = cursor::cursorInstGetPartnerCursor(cursor);
  if (partner != nullptr) {
    msg->answer = cursor::cursorInstIsActionBlocked(partner, cursor, msg->ability, avatar) == 0 ? 1u : 0u;
  }
}

}  // namespace detip::native::pinatajuice
