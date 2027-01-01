#pragma once

// entity_avatar_pinata_home_support, native: what the home's files share: its juice and stats, the session tests, its
// anim table, object messages, game id copies and the fly fx it lets die out. The helpers live in entity::home so they
// cannot collide with the other entity folders' helpers.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/fx/fx_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity::home {

using avatar::avatarInst_s;
using pinatajuice::JuiceOf;

// The home's stats: its stats unit's data (the pinata avatar's juice +0x30), null without a unit. The original reads
// through a missing unit from guest address 0; a native home always has its stats.
inline const stats::statsAvatarHome_s* Stats(const avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarHome_s>(unit->common.get()) : nullptr;
}

inline const stats::statsCommon_s* CommonStats(const avatarInst_s* avatar) {
  return &Stats(avatar)->avatarCommon.common;
}

using live::IsClient;
using live::IsHosting;

// Whether this box may send the home's news: no running session (none, or idle), or its host.
inline bool MaySend() {
  const platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  return session == nullptr || platform::online::liveSessionInstGetState(session) == 0 || platform::online::liveSessionInstGetIsHost(session) != 0;
}

using avatar::PlayAnim;
using avatar::SendMsg;

// A message with room for any payload the home sends (cleared, then objMsgInit).
struct HomeMsg_s {
  obj::objMsg_s base;
  uint32_t words[15];
};

inline HomeMsg_s MakeMsg(uint32_t id) {
  HomeMsg_s msg{};
  obj::objMsgInit(&msg.base, id);
  return msg;
}

// A game id as the code inlines it: copied (skipped onto itself), cleared (key -1, id, save count and user index 0,
// the byte at +5 left alone) and compared (key, id, save count and user index).
inline void CopyGameId(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  if (dst != src) {
    *dst = *src;
  }
}

inline void ClearGameId(obj::gameIdComplete_s* id) {
  id->key = 0xFF;
  id->id = 0;
  id->unknown_03 = 0;
  id->save = 0;
}

inline bool SameGameId(const obj::gameIdComplete_s* a, const obj::gameIdComplete_s* b) {
  return static_cast<int8_t>(a->key) == static_cast<int8_t>(b->key) && b->id == a->id && b->unknown_03 == a->unknown_03 && b->save == a->save;
}

// The game id of an avatar.
inline const obj::gameIdComplete_s* GameId(const avatarInst_s* avatar) {
  return &avatar->objectInstance._id.complete;
}

// The emitter of an fx handle in a scene's fx tables: its list (bits 8 to 15) and slot (bits 0 to 7).
inline fx::fxNextGenEmitter_s* FxEmitter(fx::fxNextGenSceneWorkspace_s* workspace, int32_t handle) {
  const fx::fxNextGenEmitterGroup_s* group = workspace->lists[(static_cast<uint32_t>(handle) >> 8) & 0xFFu];
  return group->slots[static_cast<uint32_t>(handle) & 0xFFu];
}

// An emitter left to die out: it stops spawning and is deleted once its particles are gone.
inline void EndEmitter(fx::fxNextGenEmitter_s* emitter) {
  const uint32_t flags = emitter->flags;
  emitter->spawnPeriod = -1.0f;  // 0x820F5ABC
  emitter->flags = flags | fx::kEmitterDeleteWhenDone;
}

// The produce's fly fx left to die out and forgotten.
inline void StopFlyFx(entityAvatarPinataHomeInst_s* home) {
  EndEmitter(home->produce.flyFx);
  home->produce.flyFxHandle = -1;
  home->produce.flyFx = nullptr;
}

}  // namespace detip::native::entity::home
