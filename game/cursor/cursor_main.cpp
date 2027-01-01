// cursor_main, native: the scene's cursors: found by the player's session key, by the avatar one carries or the actor
// one directs, the avatars the cursors ignore, a tool opened, and an item another box picked up carried by its cursor
// (stage 1 game/cursor/cursor_main.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_pending.h"
#include "game/cursor/cursor_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::cursor {

namespace {

using avatar::avatarInst_s;

constexpr int32_t kMarkerDirecting = 4;

// Whether a target list holds the avatar.
bool ListHolds(cursorTargetList_s* list, const avatarInst_s* avatar) {
  for (cursorTargetListNode_s* node = reinterpret_cast<cursorTargetListNode_s*>(list)->next; node != nullptr; node = node->next) {
    if (avatar == node->avatar.get()) {
      return true;
    }
  }
  return false;
}

}  // namespace

// cursorMainRemoveAvatarFromIgnoreList(cursors, avatar): the avatar taken out of the three ignore lists. Returns 1 when
// it was in any.
uint32_t cursorMainRemoveAvatarFromIgnoreList(cursorMain_s* cursors, avatarInst_s* avatar) {
  if (cursors == nullptr || cursors->active == 0) {
    return 0;
  }
  uint32_t removed[kCursorMainIgnoreLists];
  for (int index = 0; index < kCursorMainIgnoreLists; ++index) {
    removed[index] = cursorTargetListRemoveAvatarIfInList(cursors->ignoreLists[index], avatar);
  }
  return removed[0] != 0 || removed[2] != 0 || removed[1] != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_822CC470, cursorMainRemoveAvatarFromIgnoreList);

// cursorMainIsAvatarInIgnoreList(cursors, avatar, second): 1 when the avatar is in the first ignore list, or in the
// second or third (by second).
uint32_t cursorMainIsAvatarInIgnoreList(cursorMain_s* cursors, avatarInst_s* avatar, uint32_t second) {
  if (avatar != nullptr && ListHolds(cursors->ignoreLists[0], avatar)) {
    return 1;
  }
  cursorTargetList_s* list = cursors->ignoreLists[second != 0 ? 2 : 1];
  if (avatar != nullptr && ListHolds(list, avatar)) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_822CC500, cursorMainIsAvatarInIgnoreList);

// cursorMainGetDefaultCursor(cursors) (name proposed): the default cursor, or null without cursors.
cursorInst_s* cursorMainGetDefaultCursor(cursorMain_s* cursors) {
  return cursors == nullptr ? nullptr : cursors->main.get();
}
DETIP_NATIVE(sub_822CC580, cursorMainGetDefaultCursor);

// cursorMainGetCursor(cursors, key): the cursor of a session key; a negative key takes the local user group's key, and
// a key still negative the default cursor.
cursorInst_s* cursorMainGetCursor(cursorMain_s* cursors, uint8_t key) {
  if (cursors == nullptr) {
    return nullptr;
  }
  uint32_t found = key;
  if (!(static_cast<int8_t>(key) > -1)) {
    const int32_t group = live::liveGetLocalUserGroup();
    found = group == -1 ? 0xFFFFFFFFu : live::liveUserGroupGetSessionKey(static_cast<uint32_t>(group), 101);
  }
  const int32_t index = static_cast<int8_t>(found);
  if (index < 0) {
    return cursors->main;
  }
  // The original reads the word (index + 1) * 4 in: the four key slots, then the main and couch cursors for keys 4 and
  // 5 (session keys never go past 3).
  if (index < kCursorMainKeys) {
    return cursors->byKey[index];
  }
  return index == kCursorMainKeys ? cursors->main.get() : cursors->couch.get();
}
DETIP_NATIVE(sub_822CC598, cursorMainGetCursor);

// cursorMainGetCursorCarryingAvatar(avatar): the cursor of the avatar's scene whose active token is picking the avatar
// up, or null.
cursorInst_s* cursorMainGetCursorCarryingAvatar(avatarInst_s* avatar) {
  app::appScene_s* scene = avatar->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  for (int32_t key = -1; key < 4; key = static_cast<int8_t>(key + 1)) {
    cursorInst_s* cursor = cursorMainGetCursor(cursorMainGetWorkspace(scene), static_cast<uint8_t>(key));
    if (cursor == nullptr) {
      continue;
    }
    cursorMarker_s* marker = cursor->marker;
    if (marker == nullptr) {
      continue;
    }
    pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(cursorMarkerGetActiveToken(marker));
    const avatarInst_s* picking = juice != nullptr ? pinatajuice::pinatajuiceGetPickingUp(juice) : nullptr;
    if (picking == avatar) {
      return cursor;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822CC720, cursorMainGetCursorCarryingAvatar);

// cursorMainGetCursorDirectingActor(actor): the cursor of the actor's scene whose marker is directing (mode 4) with the
// actor picked up by its token, or null.
cursorInst_s* cursorMainGetCursorDirectingActor(avatarInst_s* actor) {
  app::appScene_s* scene = actor->scene;
  if (scene == nullptr) {
    return nullptr;
  }
  for (int32_t key = -1; key < 4; key = static_cast<int8_t>(key + 1)) {
    cursorInst_s* cursor = cursorMainGetCursor(cursorMainGetWorkspace(scene), static_cast<uint8_t>(key));
    if (cursor == nullptr) {
      continue;
    }
    cursorMarker_s* marker = cursor->marker;
    if (marker == nullptr) {
      continue;
    }
    if (pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(cursorMarkerGetWedge(marker, 0))) == actor && cursorMarkerGetMode(marker) == kMarkerDirecting) {
      return cursor;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_822CCA18, cursorMainGetCursorDirectingActor);

// cursorOpenTool(cursor, type): the tool of that type opened at level 1: the current tool killed (with its explodo)
// and the cursor sent to its tool opening mode. Returns 0 when that tool is already out at level 1, else 1.
uint32_t cursorOpenTool(cursorInst_s* cursor, uint32_t type) {
  cursorTool_s* tool = cursor->tool;
  const int32_t current = tool != nullptr ? tool->type : kCursorNoTool;
  if (current == static_cast<int32_t>(type) && tool != nullptr && tool->level == 1) {
    return 0;
  }
  cursor->nextKind = static_cast<int32_t>(type);
  cursor->nextSub = 1;
  if (tool != nullptr) {
    cursorToolKill(&cursor->tool, 1);
    cursor_meSetCursorMode(cursor, kCursorModeIdle, 0);
  }
  cursor_meSetCursorMode(cursor, kCursorModeOpeningTool, 0);
  return 1;
}
DETIP_NATIVE(sub_822CC638, cursorOpenTool);

namespace {

// The carry modes a remote pick up passes on (cursorMarkerCarry's last argument) and the abilities taken off the item.
constexpr uint32_t kCarryForced = 2;
constexpr uint32_t kCarryCrate = 3;
constexpr uint32_t kCarryUnpacked = 14;
constexpr int32_t kJuiceOwnerHeld = 1;
constexpr int32_t kJuiceOwnerNoAbilities = 15;
constexpr uint32_t kAbilitiesOff[] = {3, 4, 6, 10, 2};
constexpr int32_t kMarkerCrateOpen = 14;

}  // namespace

// cursorMainCarryNewRemoteItem(key, avatar, mode, scene): the cursor of another box's session key in the scene made to
// carry the avatar that box picked up: its target set to it, the marker synced, both tokens sized, the marker
// recoiled, the cursor tool opened and noted, then carried in the given mode (2 for an item already held). A carried
// item has its abilities 3, 4, 6, 10 and 2 turned off unless its juice is owned as 15; in mode 14 the marker's carry
// state is kept round a crate carry. A local cursor whose marker is in crate mode 14 is left alone.
void cursorMainCarryNewRemoteItem(uint8_t key, avatarInst_s* avatar, uint32_t mode, app::appScene_s* scene) {
  if (static_cast<int8_t>(key) < 0) {
    return;
  }
  cursorInst_s* cursor = cursorMainGetCursor(util::SceneCursors(scene), key);
  if (cursor == nullptr || cursor->base.scene == nullptr) {
    return;
  }
  cursorMarker_s* marker = cursor->marker;
  if (marker == nullptr) {
    return;
  }
  if (util::IsLocal(cursor) && cursorMarkerGetMode(marker) == kMarkerCrateOpen) {
    return;
  }
  meFillTargetInfoStructureEx(cursor->target, avatar, 0, 1, 0);
  cursorMarkerSyncTarget(marker, cursor->target->info.avatar);
  entity::entityAvatarPinataCursor_meGetTargetWaistSize(cursorMarkerGetWedge(marker, 0), 1);
  entity::entityAvatarPinataCursor_meGetTargetWaistSize(cursorMarkerGetWedge(marker, 1), 1);
  cursorMarkerRecoil(marker, 0, 0);
  cursorInstOpenToolEx(cursor, 0, 1, 1, nullptr, 0);
  if (cursorTool_s* tool = cursor->tool; tool != nullptr) {
    cursor->openKind = tool->type;
    cursor->openSub = tool->level;
  }
  uint32_t carry = mode;
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(avatar);
  if (juice != nullptr && juice->owner == kJuiceOwnerHeld) {
    carry = kCarryForced;
  }
  switch (carry) {
    case 2:
    case 3:
    case 9:
    case 12: {
      cursorMarkerCarry(marker, avatar, 1, 1, carry);
      const pinatajuice::pinatajuiceInst_s* held = pinatajuice::JuiceOf(avatar);
      if (held != nullptr && held->owner == kJuiceOwnerNoAbilities) {
        return;
      }
      for (const uint32_t ability : kAbilitiesOff) {
        support::supportPinataMsg_Send_AbilityModify(avatar, ability, 0);
      }
      return;
    }
    case kCarryUnpacked: {
      uint32_t* state = cursorMarkerGetCarryState(marker);
      const uint32_t kept = *state;
      cursorMarkerRecoil(marker, 0, 0);
      meFillTargetInfoStructureEx(cursor->target, avatar, 0, 0, 1);
      cursorMarkerCarry(marker, avatar, 1, 1, kCarryCrate);
      *cursorMarkerGetCarryState(marker) = kept;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_822CC7B8, cursorMainCarryNewRemoteItem);

}  // namespace detip::native::cursor
