#pragma once

// support pinata_msg group, native: what the group's tag, object, model, time and small helper files share: an actor's
// own parts found after the avatar's, the stats and requirement units opened and closed as the original inlines it,
// the thread's random number, the aid copy and test, and the scene units' ids. The helpers live in
// support::pinata_msg so they cannot collide with what the other support groups define.

#include <cstdint>
#include <cstring>

#include "core/part_offset.h"
#include "game/actor/actor_types.h"
#include "game/asset/asset_aid.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/requirements/requirements.h"
#include "game/requirements/requirements_types.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_msg_pending.h"

namespace detip::native::support::pinata_msg {

// The avatar class's instance size, as avatar_meGetSize reports it.
inline uint32_t AvatarInstanceSize() {
  static const uint32_t size = [] {
    obj::objSizeInfo_s info{};
    avatar::avatar_meGetSize(&info);
    return info.instance;
  }();
  return size;
}

// The actor's own part of an actor (guest +0x960) and the pinata actor's part after it (guest +0xAA0).
inline uint32_t ActorPartOffset() {
  return PartOffset<actor::actorInst_s>(AvatarInstanceSize());
}

inline uint32_t PinataActorPartOffset() {
  return PartOffset<pinataactor::pinataactorInst_s>(ActorPartOffset() + static_cast<uint32_t>(sizeof(actor::actorInst_s)));
}

inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + ActorPartOffset());
}

inline pinataactor::pinataactorInst_s* PinataActorOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorInst_s*>(reinterpret_cast<uint8_t*>(actor) + PinataActorPartOffset());
}

// The pinata body of an actor (actorInst_s.body, guest +2416) as the pinata body it is in the game.
inline pinataactor::pinataactorBodyInst_s* PinataBodyOf(avatar::avatarInst_s* actor) {
  return reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(ActorOf(actor)->body.get());
}

using pinatajuice::JuiceOf;

// A tag's stats unit opened (meLoadStats) and closed again (its use count lowered, as the original inlines it), and
// the stats it holds (null for no unit). Retail quirk, kept where the callers keep it: closing a missing unit lowers
// the word at guest address 8; natively closing nothing does nothing.
inline stats::statsManagerUnit_s* StatsOpen(int32_t tag) {
  return stats::meLoadStats(tag);
}

inline void StatsClose(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

inline stats::statsCommon_s* StatsData(stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// A requirement unit closed again (its use count lowered, as the original inlines it).
inline void RequirementsClose(requirements::requirementsManagerUnit_s* unit) {
  --unit->refCount;
}

// The requirement indices of a unit the tag files read: what an animal eats (+8), what it lives in (+16), what it likes
// as bait (+96), and the just for fun requirement of index 5 (+104), whose presence keeps an animal from appearing
// freely.
inline constexpr uint32_t kReqEat = 2;
inline constexpr uint32_t kReqHome = 4;
inline constexpr uint32_t kReqBait = 24;

using ml::NextRandomSeed;
using ml::RandomUnit;

// The inlined 8 byte aid copy (none when dst is src) and test (its 8 bytes read as one word are not 0).
inline constexpr uint32_t kAidSize = 8;

using asset::CopyAid;

inline uint64_t AidWord(const uint8_t* aid) {
  uint64_t word = 0;
  std::memcpy(&word, aid, kAidSize);
  return word;
}

// The app's scene units (five), and the id of the unit holding `scene` (`fallback` when none does or there is none).
inline constexpr uint32_t kSceneUnits = 5;

inline int32_t SceneIdOf(const app::appScene_s* scene, int32_t fallback) {
  if (scene == nullptr) {
    return fallback;
  }
  for (uint32_t unit = 0; unit < kSceneUnits; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return app::appSceneWorkspaceGetUnitType(unit);
    }
  }
  return fallback;
}

}  // namespace detip::native::support::pinata_msg
