// entity_avatar_pinata_spade_mode, native: the spade's modes: what leaving one undoes and what entering one starts.

#include <cstdint>

#include "core/native.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_cursor/entity_avatar_pinata_cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_support.h"
#include "game/support/support_pinata_animal_types.h"
#include "game/support/support_pinata_shop.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::entity {

using namespace spade;

namespace {

// The avatar dirty flag a mode change sets.
constexpr uint32_t kDirtySpadeMode = 0x200000;

// The area's glides start their timer at 0.1 (0x8215C720).
constexpr float kAreaTimerStart = 0.1f;

// A queued dig action (supportPinataSpadeAction_s.type 3), whose anim speed a dig mode left changed.
constexpr uint32_t kActionDig = 3;

// GetTickCount when the multi hit started (the guest word at 0x83E9A20C).
uint32_t g_multiStartTick = 0;

// Leaving the pond dig and fill modes (8 and 10): the pond hole back to the stats' size (its growth cleared), the dig
// action at the head of the dig list dropped (its anim speed reset first), and the marker's hole avatars and the
// cursor's target put back.
void LeaveDigMode(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  if (part->digList.get() != nullptr) {
    part->pondHole.growth = 0.0f;
    const stats::statsAvatarSpade_s* stats = SpadeStats(spade);
    part->pondHole.depth = stats->pondHole.depth;
    part->pondHole.radius = stats->pondHole.radius;
    ds::dsList2_s* list = part->digList;
    auto* action = reinterpret_cast<support::supportPinataSpadeAction_s*>(list->base.get());
    if (action->type == kActionDig) {
      const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(spade);
      anim::animMixer_s* mixer = spade->_anim.mixer;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycleTime(mixer, 0u, cycle);
      }
    }
    ds::dsList2RemoveBlock(list, action);
  }
  cursor::cursorInst_s* cursor = part->parentCursor;
  if (cursor == nullptr) {
    return;
  }
  cursor::cursorMarker_s* marker = cursor::cursorInstGetMarker(cursor);
  if (marker != nullptr) {
    avatarInst_s* seedHole = marker->tokens[0];
    avatarInst_s* pondHole = marker->tokens[1];
    const float reach = part->pondHole.growth + part->pondHole.radius;
    entity::CursorAvatarOf(seedHole)->size.target = part->seedHole.radius;
    entity::CursorAvatarOf(pondHole)->size.target = reach;
  }
  if (part->targetLocked != 0) {
    RestoreCursorTargetMode(part->parentCursor);
    part->targetLocked = 0;
  }
}

// The area glides' start: the mean of the cursor area's points (with none, a division by 0), the glide's timer at 0.1,
// and the cursor's look.
void SetAreaCentre(avatarInst_s* spade) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  cursor::cursorArea_s* area = cursor::cursorInstGetArea(part->parentCursor);
  ml::mlVec& centre = part->areaCentre;
  part->timer = kAreaTimerStart;
  centre = {};
  const uint32_t count = cursor::cursorAreaGetVertexCount(area);
  for (uint32_t i = 0; i < cursor::cursorAreaGetVertexCount(area); ++i) {
    const ml::mlVec* vertex = cursor::cursorAreaVertexGetPos(cursor::cursorAreaGetVertex(area, i));
    centre += *vertex;
  }
  const float points = static_cast<float>(count);
  const float inverse = 1.0f / points;
  centre *= inverse;
  SetCursorAppearance(part->parentCursor);
}

}  // namespace

// The multi hit's start tick (native only, unmarked).
uint32_t entityAvatarPinataSpadeGetMultiStartTick() {
  return g_multiStartTick;
}

// entityAvatarPinataSpade_meSetMode(spade, mode): the spade leaves its mode (a client tapping limits its actions again
// afterwards; the pond dig and fill put their hole and marker back; the multi hit gives the cursor its tool value back;
// the area and its dig and fill give the cursor its target back) and enters the new one with its anim: 1 stand, 2 tap,
// 3 whack, 4 to 7 the held whack, 8 and 18 dig a pond, 9 and 29 dig a seed hole, 10, 11 and 19 fill, 12 scythe, 13 to
// 15 the multi hit, 16 the area (the cursor's target locked, the area's interface), 20 and 21 the glide to the area's
// centre, 22 and 25 the cursor's target locked for a preparation, 24 and 27 on to the pond dig or fill when one was
// prepared (else stand), 28 erect. Its abilities are then set again (forced when it had no mode).
void entityAvatarPinataSpade_meSetMode(avatarInst_s* spade, uint32_t mode) {
  entityAvatarPinataSpadeInst_s* part = Spade(spade);
  const int32_t old = part->mode;
  const int32_t next = static_cast<int32_t>(mode);
  if (old == next) {
    if (next == kSpadeModeIdle) {
      part->preppingForAction = 0;
    }
    return;
  }
  bool client = false;
  switch (old) {
    case kSpadeModeTap:
      client = IsClient();
      break;
    case kSpadeModePondDig:
    case kSpadeModeFill:
      LeaveDigMode(spade);
      break;
    case kSpadeModeMulti:
      if (part->parentCursor.get() != nullptr) {
        *cursor::cursorInstGetToolValue(part->parentCursor) = part->cursorMoveDelta;
      }
      break;
    case kSpadeModeArea:
      if (next == kSpadeModeAreaSeedDig) {
        break;
      }
      if (next != kSpadeModeAreaGlideDig && next != kSpadeModeAreaGlideFill) {
        RestoreCursorTargetMode(part->parentCursor);
        part->targetLocked = 0;
      }
      part->bladeReady = 0;
      break;
    case kSpadeModeAreaDig:
    case kSpadeModeAreaFill: {
      RestoreCursorTargetMode(part->parentCursor);
      part->targetLocked = 0;
      cursor::cursorInst_s* cursor = part->parentCursor;
      cursor::cursorSurfaceMonitor_meDoFullGrabAtPos(cursor::cursorInstGetSurfaceMonitor(cursor), cursor::cursorInstGetPos(cursor));
      break;
    }
    default:
      break;
  }
  part->mode = next;
  spade->objectInstance._netsync.actualDirtyFlags |= kDirtySpadeMode;
  switch (next) {
    case kSpadeModeIdle:
      if (old == kSpadeModeArea) {
        SetCursorAppearance(part->parentCursor);
      }
      part->preppingForAction = 0;
      PlayAnim(spade, "stand");
      break;
    case kSpadeModeTap:
      PlayAnim(spade, "tap");
      break;
    case kSpadeModeWhack:
      PlayAnim(spade, "whack");
      break;
    case kSpadeModeWhackInto:
      part->timer = part->hitHoldDuration;
      PlayAnim(spade, "whackinto");
      break;
    case kSpadeModeWhackLoop:
      PlayAnim(spade, "whackloop");
      break;
    case kSpadeModeWhackHit:
      PlayAnim(spade, "whackhit");
      break;
    case kSpadeModeWhackOut:
      PlayAnim(spade, "whackoutof");
      break;
    case kSpadeModePondDig:
    case kSpadeModeAreaDig:
      PlayAnim(spade, "digpond");
      break;
    case kSpadeModeSeedDig:
      PlayAnim(spade, "digseed");
      part->hasDugSeedHole = 0;
      break;
    case kSpadeModeFill:
    case kSpadeModeSeedFill:
    case kSpadeModeAreaFill:
      PlayAnim(spade, "fill");
      break;
    case kSpadeModeScythe:
      PlayAnim(spade, "scythe");
      break;
    case kSpadeModeMultiInto:
      PlayAnim(spade, "multiinto");
      g_multiStartTick = platform::TickCount();
      break;
    case kSpadeModeMulti: {
      cursor::cursorInst_s* cursor = part->parentCursor;
      if (cursor != nullptr) {
        float* toolValue = cursor::cursorInstGetToolValue(cursor);
        const float moveDelta = part->moveDelta;
        part->cursorMoveDelta = *toolValue;
        *toolValue = moveDelta;
      }
      PlayAnim(spade, "multihitfloor1");
      part->animInterfaceId = part->interfaceId;
      break;
    }
    case kSpadeModeMultiOut:
      PlayAnim(spade, "multioutof");
      platform::TickCount();  // the original asks for the tick count and drops it
      break;
    case kSpadeModeArea:
      if (old != kSpadeModeAreaSeedDig || cursor::cursorAreaGetVertexCount(cursor::cursorInstGetArea(part->parentCursor)) == 1u) {
        SetCursorAppearance(part->parentCursor);
        LockCursorTarget(spade);
      }
      if (part->interfaceId != kInterfaceArea) {
        part->interfaceId = kInterfaceArea;
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 0u, 75u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 2u, 76u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 3u, 72u, 0u);
        entityAvatarPinataSpade_meUpdateInterfaceAction(spade, 1u, 73u, 0u);
      }
      entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 1u);
      support::supportPinataPermissionsLimitSpadeActions(spade, part->target);
      entityAvatarPinataSpadeUpdateAbilities(spade, 0u);
      break;
    case kSpadeModeAreaGlideDig:
    case kSpadeModeAreaGlideFill:
      SetAreaCentre(spade);
      break;
    case kSpadeModePondPrep:
    case kSpadeModeFillPrep:
      LockCursorTarget(spade);
      part->preppingForAction = 1;
      entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, 1u);
      break;
    case kSpadeModePondPrepEnd:
    case kSpadeModeFillPrepEnd:
      if (part->preppingForAction != 0) {
        part->preppingForAction = 0;
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(next == kSpadeModePondPrepEnd ? kSpadeModePondDig : kSpadeModeFill));
      } else {
        entityAvatarPinataSpade_meSetMode(spade, static_cast<uint32_t>(kSpadeModeIdle));
      }
      break;
    case kSpadeModeErect:
      PlayAnim(spade, "erect");
      break;
    case kSpadeModeAreaSeedDig: {
      PlayAnim(spade, "digseed");
      const float cycle = avatar::avatarAnimGetStreamDefaultCycleTime(spade);
      anim::animMixer_s* mixer = spade->_anim.mixer;
      const float half = cycle * 0.5f;
      if (mixer != nullptr) {
        avatar::animMixerSetStreamCycleTime(mixer, 0u, half);
      }
      break;
    }
    default:
      break;
  }
  entityAvatarPinataSpade_meSetAbilitiesEnabled(spade, old == 0 ? 1u : 0u);
  if (client) {
    support::supportPinataPermissionsLimitSpadeActions(spade, part->target);
  }
}
DETIP_NATIVE(sub_823688A8, entityAvatarPinataSpade_meSetMode);

}  // namespace detip::native::entity
