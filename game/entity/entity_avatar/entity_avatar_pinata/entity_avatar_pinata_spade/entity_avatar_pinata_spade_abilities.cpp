// entity_avatar_pinata_spade_abilities, native: what the spade can do where it is: the modes that lock it or keep it
// busy, its hit and tap, seed hole and pond hole checks, the area abilities, and its abilities enabled or not.

#include <cmath>
#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/support/support_pinata_msg.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// How far the cursor may be from the marker's heights for a seed hole (0x820CC430: 0.6).
constexpr float kSeedHoleHeightRange = 0.6f;

// The points an area may hold.
constexpr uint32_t kAreaPointsMax = 16;

// The seed hole's class for the garden budget.
constexpr int32_t kTagClassSeedHole = 29;

// The abilities: the seed hole dig and fill, the pond hole dig and fill, the scythe, the area's start, take back, fill
// and dig, and the two the spade keeps on (16 and 82).
constexpr uint32_t kAbilitySeedDig = 33;
constexpr uint32_t kAbilityPondDig = 34;
constexpr uint32_t kAbilitySeedFill = 35;
constexpr uint32_t kAbilityPondFill = 36;
constexpr uint32_t kAbilityScythe = 70;
constexpr uint32_t kAbilityAreaStart = 72;
constexpr uint32_t kAbilityAreaPop = 73;
constexpr uint32_t kAbilityAreaDig = 75;
constexpr uint32_t kAbilityAreaFill = 76;
constexpr uint32_t kAbilityPut = 16;
constexpr uint32_t kAbilityDrop = 82;

// The class of a target, 0 for none.
uint32_t TargetClass(const avatarInst_s* target) {
  return target != nullptr ? target->_pinata.tagClass : 0u;
}

// No target, or one the spade works the ground under (classes 3 and 34).
bool GroundTarget(const avatarInst_s* target) {
  const int32_t kind = static_cast<int32_t>(TargetClass(target));
  return target == nullptr || kind == 3 || kind == 34;
}

bool IsWater(int32_t surface) {
  return surface == kSurfaceShallowWater || surface == kSurfaceDeepWater;
}

// The cursor's area point count (its area's +1000).
uint32_t AreaPointCount(cursor::cursorInst_s* cursor) {
  return cursor::cursorAreaGetVertexCount(cursor::cursorInstGetArea(cursor));
}

}  // namespace

// entityAvatarPinataSpade_meGetIsPositionLocked(spade, moving): whether the spade's mode keeps it where it is: locked
// in modes 2, 3, 6, 8 to 12 and 18 to 29, free in 4, 5, 7 and 13 to 15; in 16, 17 and any other mode locked while it
// prepares an action and is not moving.
uint32_t entityAvatarPinataSpade_meGetIsPositionLocked(avatarInst_s* spade, uint32_t moving) {
  const entityAvatarPinataSpadeInst_s* part = Spade(spade);
  switch (static_cast<uint32_t>(part->mode)) {
    case 2: case 3: case 6: case 8: case 9: case 10: case 11: case 12:
    case 18: case 19: case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
      return 1;
    case 4: case 5: case 7: case 13: case 14: case 15:
      return 0;
    default:
      if (moving != 0) {
        return 0;
      }
      return static_cast<uint32_t>(part->preppingForAction);
  }
}
DETIP_NATIVE(sub_8236BFD8, entityAvatarPinataSpade_meGetIsPositionLocked);

// entityAvatarPinataSpadeGetIsBusy(spade): busy while digging, in modes 16 to 21, 28 and 29, and (in any other mode)
// while it prepares an action.
uint32_t entityAvatarPinataSpadeGetIsBusy(avatarInst_s* spade) {
  const entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (part->digList.get() != nullptr) {
    return 1;
  }
  switch (static_cast<uint32_t>(part->mode)) {
    case 16: case 17: case 18: case 19: case 20: case 21: case 28: case 29:
      return 1;
    default:
      return static_cast<uint32_t>(part->preppingForAction);
  }
}
DETIP_NATIVE(sub_8236C090, entityAvatarPinataSpadeGetIsBusy);

// entityAvatarPinataSpadeNotifySurfaceChange(spade): the hit and tap, seed hole and pond hole abilities checked again
// (not in mode 17).
void entityAvatarPinataSpadeNotifySurfaceChange(avatarInst_s* spade) {
  if (Spade(spade)->mode == kSpadeModeAreaLocked) {
    return;
  }
  entityAvatarPinataSpade_meCanSpadeHitTap(spade, 1u, 0u);
  entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 1u, 0u);
  entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 1u, 0u);
}
DETIP_NATIVE(sub_8236C940, entityAvatarPinataSpadeNotifySurfaceChange);

// meIsAvatarGardenSurface(spade): whether the spade's mode is one of the ground's: the pond dig and fill (8 and 10)
// and their preparations (22 to 27).
uint32_t meIsAvatarGardenSurface(avatarInst_s* spade) {
  switch (static_cast<uint32_t>(Spade(spade)->mode)) {
    case 8: case 10: case 22: case 23: case 24: case 25: case 26: case 27:
      return 1;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_8236D048, meIsAvatarGardenSurface);

// entityAvatarPinataSpadeStopUsing(spade, stop) (name proposed): when asked, the cursor's area cleared and mode 1.
void entityAvatarPinataSpadeStopUsing(avatarInst_s* spade, uint32_t stop) {
  if (stop == 0) {
    return;
  }
  cursor::cursorAreaClear(cursor::cursorInstGetArea(Cursor(spade)));
  entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeIdle));
}
DETIP_NATIVE(sub_8236D378, entityAvatarPinataSpadeStopUsing);

// entityAvatarPinataSpade_meCanSpadeHitTap(spade, update, unlocked): whether the spade can hit and tap: without a
// target (or one of class 3 or 34) it can hit the hard soil and the long grass; a tree (class 6) as the cursor's tool
// allows, and tap it; any other target as it answers the interface's hit and tap abilities for the cursor's player (no
// tap in modes 4 and 13). A cursor busy elsewhere, or a spade locked in place, can do neither. When asked, the hit and
// tap abilities are set to match.
uint32_t entityAvatarPinataSpade_meCanSpadeHitTap(avatarInst_s* spade, uint32_t update, uint32_t unlocked) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorInst_s* cursor = part->parentCursor;
  uint32_t hit = 0;
  uint32_t tap = 0;
  bool blocked = false;
  if (CursorBusy(spade, cursor)) {
    blocked = true;
  } else {
    avatarInst_s* target = part->target;
    const int32_t kind = static_cast<int32_t>(TargetClass(target));
    if (GroundTarget(target)) {
      const int32_t surface = part->surface;
      hit = surface == kSurfaceHardSoil || surface == kSurfaceLongGrass ? 1u : 0u;
    } else {
      if (kind == 6) {
        hit = cursor::cursorToolSpadeCanCutTrees(cursor);
        tap = 1;
      } else {
        player::playerInst_s* player = player::playerInstGetFromKey(cursor::cursorInstGetOwnerKey(cursor));
        hit = static_cast<uint32_t>(support::supportPinataMsg_Send_AbilityQuery(target, Row(part->interfaceId).hit.ability, static_cast<uint32_t>(cursor::cursorInstGetRemote(cursor)), player));
        cursor::cursorInst_s* cursorNow = part->parentCursor;
        player::playerInst_s* playerNow = player::playerInstGetFromKey(cursor::cursorInstGetOwnerKey(cursorNow));
        tap = static_cast<uint32_t>(support::supportPinataMsg_Send_AbilityQuery(part->target, Row(part->interfaceId).tap.ability, static_cast<uint32_t>(cursor::cursorInstGetRemote(cursorNow)), playerNow));
      }
      if (tap != 0 && (part->mode == kSpadeModeWhackInto || part->mode == kSpadeModeMultiInto)) {
        tap = 0;
      }
    }
    if ((hit != 0 || tap != 0) && unlocked == 0 && entityAvatarPinataSpade_meGetIsPositionLocked(spade, 1u) != 0) {
      blocked = true;
    }
  }
  if (blocked) {
    hit = 0;
    tap = 0;
  }
  if (update != 0) {
    entityAvatarPinataSpade_meSetSpadeHitTapAbility(spade, hit, tap);
  }
  return hit != 0 || tap != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8236C388, entityAvatarPinataSpade_meCanSpadeHitTap);

// entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, update, unlocked): whether the spade (with a head of level
// 2 or more) can dig a seed hole (on a surface its stats allow, the cursor's height within 0.6 of the marker's heights,
// while the garden's budget has room for one) or fill one (a class 29 target). A cursor busy elsewhere, or a spade
// locked in place, can do neither. When asked, abilities 33 (dig) and 35 (fill) are set to match.
uint32_t entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(avatarInst_s* spade, uint32_t update, uint32_t unlocked) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorInst_s* cursor = part->parentCursor;
  uint32_t dig = 0;
  uint32_t fill = 0;
  bool check = false;  // whether a possible action still needs the lock test
  if (CursorBusy(spade, cursor)) {
    // neither
  } else if (static_cast<uint32_t>(part->parts.head.level) >= 2u) {
    avatarInst_s* target = part->target;
    if (!GroundTarget(target)) {
      if (TargetClass(target) == 29u) {
        fill = 1;
        check = true;
      }
    } else {
      const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(spade)->juice.statsUnit;
      const auto* stats = stats::StatsAs<stats::statsAvatarSpade_s>(unit != nullptr ? unit->common.get() : nullptr);
      const uint32_t type = support::supportPinataSurfaceGetTypeFromTag(static_cast<uint32_t>(part->surface)) & 0xFFu;
      dig = ((type & 0x20u) != 0 ? 0u : (1u << (type & 0x1Fu))) & stats->seedHole.preferredSurfaces;
      if (dig != 0) {
        cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
        bool inRange = true;
        if (marker != nullptr) {
          const avatarInst_s* markerAvatar = marker->tokens[0];
          const float height = cursor::cursorInstGetPos(cursor)->y;
          inRange = std::fabs(entity::CursorAvatarOf(markerAvatar)->bumpHighest - height) < kSeedHoleHeightRange && std::fabs(height - entity::CursorAvatarOf(markerAvatar)->bumpLowest) < kSeedHoleHeightRange;
        }
        if (!inRange) {
          dig = 0;
        } else {
          dig = static_cast<uint32_t>(garden::gardenBudgetGetIsTagAvailable(kTagSeedHole, kTagClassSeedHole));
          check = dig != 0;
        }
      }
    }
  }
  if (check && unlocked == 0 && entityAvatarPinataSpade_meGetIsPositionLocked(spade, 1u) != 0) {
    dig = 0;
    fill = 0;
  }
  if (update != 0) {
    AbilityModify(spade, kAbilitySeedDig, dig);
    AbilityModify(spade, kAbilitySeedFill, fill);
  }
  return dig != 0 || fill != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8236C528, entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles);

// entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, update, unlocked): whether the spade (with a head of level
// 3 or more, and no target or one of class 3 or 34) can dig a pond hole (off the hard soil and the water) or fill one
// (on the water). A cursor busy elsewhere can do neither. A spade locked in place does neither, unless it is preparing
// on the ground: then in modes 22 and 23 it ends the dig preparation (mode 24) when it cannot dig, and in 25 and 26 the
// fill preparation (mode 27) when it cannot fill. When asked, abilities 34 (dig) and 36 (fill) are set, and the seed
// hole interface (17) shows the matching action in slot 2, marked while the cursor's controller is in state 0 or 2.
uint32_t entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(avatarInst_s* spade, uint32_t update, uint32_t unlocked) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorInst_s* cursor = part->parentCursor;
  uint32_t dig = 0;
  uint32_t fill = 0;
  if (!CursorBusy(spade, cursor) && static_cast<uint32_t>(part->parts.head.level) >= 3u && GroundTarget(part->target)) {
    const int32_t surface = part->surface;
    dig = surface == kSurfaceHardSoil || IsWater(surface) ? 0u : 1u;
    fill = IsWater(surface) ? 1u : 0u;
    if ((dig != 0 || fill != 0) && unlocked == 0 && entityAvatarPinataSpade_meGetIsPositionLocked(spade, 1u) != 0) {
      if (part->preppingForAction == 0 || meIsAvatarGardenSurface(spade) == 0) {
        dig = 0;
        fill = 0;
      } else {
        const int32_t mode = part->mode;
        if ((mode == kSpadeModePondPrep || mode == kSpadeModePondPrepGrow) && dig == 0) {
          part->preppingForAction = 0;
          entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModePondPrepEnd));
          SetCursorAppearance(part->parentCursor);
        } else if ((mode == kSpadeModeFillPrep || mode == kSpadeModeFillPrepGrow) && fill == 0) {
          part->preppingForAction = 0;
          entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeFillPrepEnd));
          SetCursorAppearance(part->parentCursor);
        }
      }
    }
  }
  if (update != 0) {
    AbilityModify(spade, kAbilityPondDig, dig);
    AbilityModify(spade, kAbilityPondFill, fill);
    if (part->interfaceId == kInterfaceSeedHole) {
      cursor::cursorInst_s* holder = part->parentCursor;
      bool marked = false;
      if (holder != nullptr) {
        const cursor::cursorController_s* controller = cursor::cursorInstGetController(holder);
        if (controller != nullptr) {
          const int32_t state = cursor::cursorControllerGetState(controller);
          marked = state == 0 || state == 2;
        }
      }
      const uint32_t action = IsWater(part->surface) ? kAbilityPondFill : kAbilityPondDig;
      entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 2u, action, marked ? 3u : 0u);
    }
  }
  return dig != 0 || fill != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_8236C6C0, entityAvatarPinataSpade_meCanSpadeDigFillPondHoles);

// entityAvatarPinataSpadeUpdateAbilities(spade, stopWhenEmpty) (name proposed): the area abilities: 72 (start an area:
// with a head of level 3 or more and nothing being prepared, in the area mode while it holds under 16 points and
// covers under 7000, ten times that with 10x Dig Area on, with nothing near), 73 (with points), 76 and 75 (with 3 or more), 16 and 82 on; all off in the
// tutorial. An emptied area stops the spade when asked.
void entityAvatarPinataSpadeUpdateAbilities(avatarInst_s* spade, uint32_t stopWhenEmpty) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorInst_s* cursor = part->parentCursor;
  const uint32_t count = AreaPointCount(cursor);
  if (player::playerInstGetTutorialFlag() != 0) {
    AbilityModify(spade, kAbilityAreaStart, 0u);
    AbilityModify(spade, kAbilityAreaPop, 0u);
    AbilityModify(spade, kAbilityAreaFill, 0u);
    AbilityModify(spade, kAbilityAreaDig, 0u);
  } else {
    // Retail quirk: the busy test also asks for nothing near the target position, so only the help mode counts.
    const bool busy = CursorBusy(spade, cursor) && part->nearbyAvatar == 0;
    uint32_t start = !busy && static_cast<uint32_t>(part->parts.head.level) >= 3u && part->preppingForAction == 0 ? 1u : 0u;
    if (part->mode == kSpadeModeArea && start != 0) {
      start = count < kAreaPointsMax ? 1u : 0u;
      if (start != 0) {
        uint32_t measured = 0;
        const float size = cursor::cursorAreaGetSize(cursor::cursorInstGetArea(cursor), &part->targetPos, &measured);
        start = size < kAreaLimit * AreaScale() && part->nearbyAvatar == 0 ? 1u : 0u;
      }
    }
    AbilityModify(spade, kAbilityAreaStart, start);
    AbilityModify(spade, kAbilityAreaPop, count != 0 && !busy ? 1u : 0u);
    AbilityModify(spade, kAbilityAreaFill, count >= 3u && !busy ? 1u : 0u);
    AbilityModify(spade, kAbilityAreaDig, count >= 3u && !busy ? 1u : 0u);
    AbilityModify(spade, kAbilityPut, 1u);
    AbilityModify(spade, kAbilityDrop, 1u);
  }
  if (stopWhenEmpty != 0 && count == 0) {
    entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeIdle));
  }
}
DETIP_NATIVE(sub_8236CC58, entityAvatarPinataSpadeUpdateAbilities);

// entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, force): the spade's abilities are on in modes 1, 4, 5, 13, 14
// and 22 to 27 unless the cursor is busy elsewhere. On a change (or forced) they are set: on, the hit and tap, seed and
// pond hole checks, the scythe, the area abilities and (unless busy) 16 and 82; off, all of them off and the hit and
// tap too (16 and 82 as the cursor is busy).
void entityAvatarPinataSpade_meSetAbilitiesEnabled(avatarInst_s* spade, uint32_t force) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  uint32_t enabled = 0;
  uint32_t busy = 0;
  switch (static_cast<uint32_t>(part->mode)) {
    case 1: case 4: case 5: case 13: case 14: case 22: case 23: case 24: case 25: case 26: case 27: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor != nullptr) {
        busy = CursorBusy(spade, cursor) ? 1u : 0u;
        enabled = busy == 0 ? 1u : 0u;
      }
      break;
    }
    default:
      break;
  }
  if (static_cast<int32_t>(enabled) == static_cast<int32_t>(part->abilitiesOn) && force == 0) {
    return;
  }
  part->abilitiesOn = enabled;
  if (enabled != 0) {
    entityAvatarPinataSpade_meCanSpadeHitTap(spade, 1u, 0u);
    entityAvatarPinataSpade_meCanSpadeDigFillSeedHoles(spade, 1u, 0u);
    entityAvatarPinataSpade_meCanSpadeDigFillPondHoles(spade, 1u, 0u);
    AbilityModify(spade, kAbilityScythe, 1u);
    const uint32_t free = entityAvatarPinataSpadeGetIsBusy(spade) == 0 ? 1u : 0u;
    entityAvatarPinataSpadeUpdateAbilities(spade, 0u);
    AbilityModify(spade, kAbilityPut, free);
    AbilityModify(spade, kAbilityDrop, free);
    return;
  }
  for (const uint32_t ability : {kAbilityPondDig, kAbilitySeedDig, kAbilityPondFill, kAbilitySeedFill, kAbilityScythe, kAbilityAreaStart, kAbilityAreaPop, kAbilityAreaDig, kAbilityAreaFill}) {
    AbilityModify(spade, ability, 0u);
  }
  AbilityModify(spade, kAbilityPut, busy);
  AbilityModify(spade, kAbilityDrop, busy);
  entityAvatarPinataSpade_meSetSpadeHitTapAbility(spade, 0u, 0u);
}
DETIP_NATIVE(sub_8236D4D8, entityAvatarPinataSpade_meSetAbilitiesEnabled);

}  // namespace detip::native::entity
