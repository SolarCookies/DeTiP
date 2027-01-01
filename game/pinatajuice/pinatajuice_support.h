#pragma once

// pinatajuice, native: what the native juice files share: the constants they load, the patterns the original inlines
// everywhere (the local test of an instance, the actor test of a tag class, the stats close, the global random number,
// the game id copies and clears, a scene's diggable surface) and the messages the juice sends.

#include <cstdint>
#include <cstring>

#include "game/avatar/avatar_message_support.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_pending.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/requirements/requirements.h"
#include "game/stats/stats_types.h"

namespace detip::native::pinatajuice {

// supportPinataTagClassify's answer for a tag of no class, and the object type of an actor's class.
inline constexpr uint32_t kTagClassNone = 46;
inline constexpr int32_t kObjTypeActor = 1;

// The colour word of no tint (0x820E8FF8), white with full alpha.
inline constexpr uint32_t kNoColour = 0xFFFFFFFFu;

// The deflect mask a juice keeps while nothing carries it.
inline constexpr uint32_t kNoDeflectMask = 0x40000000u;

// The juice properties (pinatajuiceInst_s.props) the shared code tests: the relations need sending (0x01000000), and
// the properties that never go to the network.
inline constexpr uint32_t kPropertyDirtyRelations = 0x01000000u;
inline constexpr uint32_t kPropertiesLocalOnly = 0x01240004u;

using avatar::IsLocal;

// An avatar as the object it is: its instance starts with its objInst_s.
inline obj::objInst_s* AsObjInst(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<obj::objInst_s*>(avatar);
}

inline const obj::objInst_s* AsObjInst(const avatar::avatarInst_s* avatar) {
  return reinterpret_cast<const obj::objInst_s*>(avatar);
}

// Whether the avatar's class is an actor's: not class 46, and its class's object type is 1.
inline bool IsActorKind(const avatar::avatarInst_s* avatar) {
  const uint32_t kind = avatar::avatarInstGetType(avatar);
  return kind != kTagClassNone && support::supportPinataTagClassObjType(kind) == kObjTypeActor;
}

// statsManagerClose, inlined: the unit's use count dropped.
inline void StatsClose(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// The stats data of the juice's stats unit, null without a unit.
inline const stats::statsCommon_s* JuiceStats(const pinatajuiceInst_s* juice) {
  const stats::statsManagerUnit_s* unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

// requirementsManagerClose, inlined: the unit's reference count dropped.
inline void RequirementsClose(requirements::requirementsManagerUnit_s* unit) {
  --unit->refCount;
}

using ml::RandomUnit;

// An int as the generated code turns it into a float: through a 64 bit integer and a rounding to single.
inline float IntToFloat(int32_t value) {
  return static_cast<float>(value);
}

// Whether an assetId_s is set (its 8 bytes not all zero).
inline bool IsAidSet(const uint8_t* aid) {
  uint64_t value;
  std::memcpy(&value, aid, sizeof(value));
  return value != 0;
}

// A game id cleared as the juice clears one: no id, key 0xFF.
inline void ClearGameId(gameIdComplete_s* id) {
  id->id = 0;
  id->key = game::kGameIdKeyNone;
  id->save = 0;
  id->index = 0;
}

// A game id copied as the code inlines it (6 bytes), nothing when the two are the same.
inline void CopyGameId(gameIdComplete_s* dst, const gameIdComplete_s* src) {
  *dst = *src;
}

// The diggable surface of a scene: its first background's (pinatabgInst_s +3712) when that is a scene control of type
// 23, else null.
inline diggablesurface::diggablesurfaceInst_s* SceneSurface(const app::appScene_s* scene) {
  constexpr int32_t kSceneControlSurface = 23;
  const avatar::avatarInst_s* background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr || avatar::avatarInstGetDefId(background) != kSceneControlSurface) {
    return nullptr;
  }
  return diggablesurface::pinatabgInstGetDiggableSurface(background);
}

// The scene the juice's garden is in (the garden's +0).
inline app::appScene_s* JuiceScene(const pinatajuiceInst_s* juice) {
  return garden::gardenMainGetScene(juice->garden);
}

// A message of one word after its id (objMsg_s): what the juice sends and asks.
struct pinatajuiceMsg1_s {
  obj::objMsg_s header;
  uint32_t arg;
};

// The reaction message (517): the reaction and its priority, in 16 bytes.
struct pinatajuiceReactMsg_s {
  obj::objMsg_s header;
  uint32_t reaction;
  uint32_t priority;
  uint32_t unknown_0C;
};

}  // namespace detip::native::pinatajuice
