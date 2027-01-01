#pragma once

// entity_avatar_pinata_spade_support, native: what the spade's files share: the spade's part, cursor, stats and
// garden, the session tests, the anim and ability calls they repeat, and the cursor target locking the modes do. The
// helpers live in entity::spade so they cannot collide with the other entity folders' helpers.

#include <algorithm>
#include <bit>
#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/live/live_session/live_session_send.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/settings/settings.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::spade {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

// The surface tags the spade tells apart (diggablesurface_query.h): dried ground it cannot dig, long grass, and the
// shallow and deep water it fills instead of digging.
inline constexpr int32_t kSurfaceLongGrass = 669;
inline constexpr int32_t kSurfaceShallowWater = 674;
inline constexpr int32_t kSurfaceDeepWater = 675;
inline constexpr int32_t kSurfaceHardSoil = 677;

// The interfaces the spade switches to itself: the seed hole's, the dig's and the area's.
inline constexpr int32_t kInterfaceSeedHole = 17;
inline constexpr int32_t kInterfaceDig = 19;
inline constexpr int32_t kInterfaceArea = 23;

// A seed hole's tag, and the tag of a target that takes four hits (its head part below level 5 only tells the cursor).
inline constexpr int32_t kTagSeedHole = 499;
inline constexpr int32_t kTagHardTarget = 402;

// The ground an area may cover before no new point is taken (0x82161A58), and one over it, the area's ground to the
// blade's fill (0x82161CB0).
inline constexpr float kAreaLimit = 7000.0f;
inline constexpr float kBladeScale = std::bit_cast<float>(0x3915CBECu);

// Native only (10x Dig Area, settings.h): how many times the original's ground an area may cover.
inline float AreaScale() {
  constexpr float kLargeAreaScale = 10.0f;
  return settings::settingsBool(settings::kLargeDigArea) ? kLargeAreaScale : 1.0f;
}

// How full the blade shows an area's ground, 1 at the most it may cover.
inline float BladeFill(float ground) {
  const float fill = ground * kBladeScale / AreaScale();
  return std::min(fill, 1.0f);
}

// The spade's own fields and its cursor.
inline entityAvatarPinataSpadeInst_s* Spade(avatarInst_s* spade) {
  return SpadeOf(spade);
}

inline cursor::cursorInst_s* Cursor(avatarInst_s* spade) {
  return SpadeOf(spade)->parentCursor;
}

// The interface row the spade shows (kSpadeInterfaces by its interface id).
inline const entityAvatarPinataSpadeInterface_s& Row(int32_t id) {
  return kSpadeInterfaces[id];
}

using live::IsClient;
using live::IsHosting;

// objIdIsLocal on the cursor's game id: whether this box owns it (the original tests the result's low byte).
inline bool IsLocal(const cursor::cursorInst_s* cursor) {
  const obj::gameIdComplete_s& id = cursor::cursorInstAsObj(cursor)->_id.complete;
  return static_cast<int8_t>(obj::objIdIsLocal(id.key, id.save)) == -1;
}

// The cursor's tool event for the spade.
inline void ToolEvent(avatarInst_s* spade, uint32_t event) {
  cursor::cursorInstRunCallout(Cursor(spade), spade, event, nullptr);
}

using avatar::PlayAnim;

inline bool AnimAtEnd(avatarInst_s* avatar) {
  return avatar::avatarAnimIsStreamAtEnd(avatar, 0u) != 0;
}

inline void AbilityModify(avatarInst_s* spade, uint32_t ability, uint32_t on) {
  support::supportPinataMsg_Send_AbilityModify(spade, ability, on);
}

using avatar::SendMsg;

// The stats record of an avatar's juice (its _teamData's stats unit), null without one.
inline const stats::statsCommon_s* JuiceStats(const avatarInst_s* avatar) {
  const auto* juice = static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get());
  if (juice == nullptr || juice->statsUnit.get() == nullptr) {
    return nullptr;
  }
  return juice->statsUnit->common;
}

inline const stats::statsAvatarSpade_s* SpadeStats(const avatarInst_s* spade) {
  return stats::StatsAs<stats::statsAvatarSpade_s>(JuiceStats(spade));
}

// The garden the spade's juice is in, and that garden's diggable surface when its garden object is the garden. The
// original reads the garden's scene without testing for a garden; a native spade without one has no surface.
inline garden::gardenMain_s* Garden(avatarInst_s* spade) {
  return avatar_support::PinataAvatarOf(spade)->juice.garden;
}

inline diggablesurface::diggablesurfaceInst_s* GardenDiggableSurface(avatarInst_s* spade) {
  garden::gardenMain_s* garden = Garden(spade);
  return garden != nullptr ? garden::gardenMainGetLinkedDiggableSurface(garden) : nullptr;
}

// Whether the cursor is busy elsewhere for the spade: in help mode, or with nothing targeted but an avatar near.
inline bool CursorBusy(avatarInst_s* spade, cursor::cursorInst_s* cursor) {
  const entityAvatarPinataSpadeInst_s* part = SpadeOf(spade);
  return cursor != nullptr && (cursor::cursorInstGetHelpMode(cursor) != 0 || (part->target.get() == nullptr && part->nearbyAvatar != 0));
}

// The cursor's look set for its target: the tool's avatar when it has a tool, else the cursor target's avatar.
inline void SetCursorAppearance(cursor::cursorInst_s* cursor) {
  const cursor::cursorTool_s* tool = cursor::cursorInstGetTool(cursor);
  avatarInst_s* target = tool != nullptr ? cursor::cursorToolGetAvatar(tool) : cursor::cursorTargetGetAvatar(cursor::cursorInstGetTarget(cursor));
  cursor::cursor_meSetAppearanceForTarget(cursor, target);
}

// The cursor's target set back to the mode it had before the spade locked it.
inline void RestoreCursorTargetMode(cursor::cursorInst_s* cursor) {
  cursor::cursorTarget_s* target = cursor::cursorInstGetTarget(cursor);
  cursor::cursorTargetSetMode(target, static_cast<uint32_t>(*cursor::cursorTargetPrevMode(target)));
}

// The cursor's target cleared and locked (mode 0, the mode before kept), a cursor holding it let go first.
inline void LockCursorTarget(avatarInst_s* spade) {
  cursor::cursorTarget_s* target = cursor::cursorInstGetTarget(Cursor(spade));
  if (*cursor::cursorTargetMode(target) == 3) {
    cursor::cursorInst_s* holder = cursor::cursorTargetGetHolder(target);
    int32_t* held = cursor::cursorInstGetTargetHeld(holder);
    if (*held != 0) {
      int32_t* holds = cursor::cursorInstGetHoldCount(holder);
      const int32_t count = *holds;
      *held = 0;
      *holds = count - 1;
    }
  }
  const int32_t previous = *cursor::cursorTargetMode(target);
  *cursor::cursorTargetMode(target) = 0;
  cursor::cursorTargetList_s* list = cursor::cursorTargetGetList(target);
  *cursor::cursorTargetPrevMode(target) = previous;
  cursor::cursorTargetListClear(list);
  SpadeOf(spade)->targetLocked = 1;
}

}  // namespace detip::native::entity::spade
