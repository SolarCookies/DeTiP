#pragma once

// entity_avatar_pinata_prop_support, native: what the prop's files share besides their declarations: the juice, the
// box's role in the session, messages and callouts, the fx emitters of a handle, the garden's order counter and the
// ward of a tag. It reads the scene's structures (game/scene/scene_types.h), so the net sync file, which brings in
// game/avatar/avatar_pending.h, does not include it.

#include <algorithm>
#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop_pending.h"
#include "game/fx/fx_types.h"
#include "game/generator2/generator2_types.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/tags/tags.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::prop {

using avatar::avatarInst_s;

constexpr float kEndLife = -1.0f;  // 0x820F5ABC
constexpr int32_t kNoFx = -1;
constexpr uint32_t kFxFlagKeepAlive = 8;  // fxNextGenEmitter_s.flags: the emitter is left to die out
constexpr uint32_t kSplineKeys = 40;
constexpr uint32_t kSplineLengthIndex = 40;  // a spline's length (+160) and its size (+164), as float indices
constexpr uint32_t kSplineScaleIndex = 41;

using pinatajuice::JuiceOf;
using live::IsClient;

using live::IsHosting;
using avatar::IsLocal;

using avatar::SendMsg;

// avatarCalloutExec(inst + callout, id, 0, 0, inst, inst): the avatar runs one of its callouts on itself.
inline int32_t CalloutExec(avatarInst_s* avatar, int32_t id) {
  return avatar::avatarCalloutExec(&avatar->_callout, id, nullptr, nullptr, avatar, avatar);
}

// The emitter of a slot handle in the avatar's scene: the list in bits 8 to 15, the slot in bits 0 to 7.
inline fx::fxNextGenEmitter_s* Emitter(const avatarInst_s* avatar, int32_t handle) {
  const uint32_t list = static_cast<uint32_t>(handle >> 8) & 0xFFu;
  const uint32_t slot = static_cast<uint32_t>(handle) & 0xFFu;
  return avatar->scene->fxNextGen.lists[list]->slots[slot];
}

// An emitter of a handle field left to die out and the field forgotten (-1).
inline void EndEmitter(const avatarInst_s* avatar, int32_t* handle) {
  fx::fxNextGenEmitter_s* emitter = Emitter(avatar, *handle);
  const uint32_t flags = emitter->flags;
  emitter->spawnPeriod = kEndLife;
  emitter->flags = flags | kFxFlagKeepAlive;
  *handle = kNoFx;
}

// The scene's game workspace.
inline scene::sceneMainPinataWorkspace_s* Game(const avatarInst_s* avatar) {
  return avatar->scene->game;
}

// An ordered prop without an order takes the game workspace's next (its order counter, the first flag byte, 1 to 127).
inline void TakeOrder(avatarInst_s* prop) {
  entityAvatarPinataPropInst_s* part = PropOf(prop);
  scene::sceneMainPinataWorkspace_s* game = Game(prop);
  if (part->order != 0) {
    return;
  }
  part->order = game->flags[0];
  const uint8_t next = static_cast<uint8_t>(game->flags[0] + 1);
  game->flags[0] = next;
  if (next > 127) {
    game->flags[0] = 1;
  }
}

// The garden generator's entry of a warded tag (the wards from tag 3, 132 bytes each, as the generator's species); its
// activation stopped while it is usable.
inline void StopWard(const avatarInst_s* prop, int32_t tag) {
  generator2::generator2ActivationData_s* wards = Game(prop)->generator->activeList->activeData;
  generator2::generator2ActivationData_s* ward = &wards[tags::SpeciesOf(tag)];
  if (ward->isUsable != 0 && ward != nullptr) {
    ward->isActivated = 0;
  }
}

// The gramophones playing in the garden counted up or down on the host; outside a session or as its host, the garden
// is told when the count is 0 or 1.
inline void CountGramophones(avatarInst_s* prop, int32_t change) {
  uint32_t* count = garden::gardenMainGetGramophonesPlaying(Game(prop)->garden);
  const uint32_t now = *count + static_cast<uint32_t>(change);
  *count = now;
  platform::online::liveSessionInst_s* session = platform::online::liveSessionsGetByKey(0u);
  const bool canSend = session == nullptr || platform::online::liveSessionInstGetState(session) == 0 || platform::online::liveSessionInstGetIsHost(session) != 0;
  if (canSend && (now == 0 || now == 1)) {
    game::gameLiveSessionSyncSendGardenBool(now);
  }
}

// The time through a spline (0 to 1, all of it with no length) of a timer counting its length down.
inline float SplineTime(const float* spline, float timer) {
  const float length = spline[kSplineLengthIndex];
  float t = 1.0f;
  if (!(length == 0.0f)) {
    const float left = (timer - length) / -length;
    if (!(left > 1.0f)) {
      t = std::max(0.0f, left);
    }
  }
  return t;
}

}  // namespace detip::native::entity::prop
