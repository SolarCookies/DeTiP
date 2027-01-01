#pragma once

// support_pinata_garden, native: what the garden group's support files share: an actor's own part, its body and
// juice, the message send through an object's class, the scene's controllers and avatars as the original walks them,
// the scene units' ids, the session tests and the random number the original inlines. The helpers live in
// support::pinata_garden so they cannot collide with what the other support groups define.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_types.h"
#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/entity/entity_body_types.h"
#include "game/live/live_msgs/live_msgs_buffer.h"
#include "game/live/live_session/live_session_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_body_types.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_garden_pending.h"

namespace detip::native::support::pinata_garden {

// The actor's own part of an actor (guest +0x960), found after the avatar's as the actor module finds it.
inline actor::actorInst_s* ActorOf(avatar::avatarInst_s* actor) {
  const uint32_t offset = PartOffset<actor::actorInst_s>(entity::avatar_support::AvatarSizes().instance);
  return reinterpret_cast<actor::actorInst_s*>(reinterpret_cast<uint8_t*>(actor) + offset);
}

// An actor's body and mind (guest +0x970, +0x96C) and strategy (+0x968).
inline actor::actorBodyInst_s* BodyOf(avatar::avatarInst_s* actor) {
  return ActorOf(actor)->body;
}

// A body as the entity pinata body and the entity pinata animal body it is in the game.
inline entity::entityBodyPinataInst_s* PinataBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(body);
}

inline entity::entityBodyPinataAnimalInst_s* AnimalBodyOf(actor::actorBodyInst_s* body) {
  return reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(body);
}

// A flag byte of a pinata body (pinataactorBodyInst_s._flag, from +1040). The original reads a missing body's flags
// from guest address 0; natively a missing body reads as all flags clear.
inline uint8_t BodyFlag(actor::actorBodyInst_s* body, uint32_t flag) {
  return body != nullptr ? reinterpret_cast<pinataactor::pinataactorBodyInst_s*>(body)->flags[flag] : 0;
}

// The flags of a pinata body the garden wide script actions test (+1120 wants to live in the garden, +1123, +1070,
// +1048 sick and +1156).
inline constexpr uint32_t kBodyFlagSick = 8;
inline constexpr uint32_t kBodyFlag1070 = 30;
inline constexpr uint32_t kBodyFlagWantResident = 80;
inline constexpr uint32_t kBodyFlagLeaving = 83;
inline constexpr uint32_t kBodyFlag1156 = 116;

using pinatajuice::JuiceOf;

inline stats::statsCommon_s* JuiceStats(pinatajuice::pinatajuiceInst_s* juice) {
  stats::statsManagerUnit_s* const unit = juice->statsUnit;
  return unit != nullptr ? unit->common.get() : nullptr;
}

using avatar::AsObj;
using obj::SendMsg;

using avatar::SendMsg;

// A message of `Msg`'s layout (its objMsg_s first, as `head`): cleared, then its id set by objMsgInit (which clears the
// guest's size of it). Every layout here is at least the guest's size of its id.
template <typename Msg>
Msg MakeMsg(uint32_t id) {
  Msg msg{};
  obj::objMsgInit(&msg.head, id);
  return msg;
}

using ml::RandomUnit;
using live::IsHosting;

using live::IsClient;

// The scene's controllers (its listeners): each linked through its listNode, the first after the controller list's
// sentinel.
inline scene::sceneControlObjInst_s* ControllerOfNode(ds::dsLinkedListNode_s* node) {
  return reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
}

inline ds::dsLinkedListNode_s* FirstControllerNode(app::appScene_s* scene) {
  return scene->control.sentinel.nextPtr;
}

// The scene's avatar list (its first node at +1572), each an avatar's avatarListNode.
inline ds::dsLinkedListNode_s* FirstAvatarNode(app::appScene_s* scene) {
  return scene->obj.avatarListSentinel.nextPtr;
}

// The scene stack's units (five): the scene of the first unit of an id, and the id of the unit running a scene.
inline constexpr uint32_t kSceneUnits = 5;

using app::appSceneGetSceneInState;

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

// The first player's cursor of a scene (the pinata workspace's ui game block, its +20), null without a scene or a
// pinata workspace. (The original reads guest memory near 0 for a scene without a pinata workspace.)
inline cursor::cursorInst_s* SceneFirstCursor(app::appScene_s* scene) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  return scene->game->cursorTargets.cursorShown;
}

// The ground an avatar of the scene stands on: the scene's first background when it is the diggable surface's avatar
// (class 23), and its surface; null when it is not one.
inline constexpr uint32_t kClassDiggableSurface = 23;

inline diggablesurface::diggablesurfaceInst_s* SceneDiggableSurface(const app::appScene_s* scene) {
  avatar::avatarInst_s* const background = app::appSceneGetFirstBackground(scene);
  if (background == nullptr || background->objectInstance.defId != kClassDiggableSurface) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// The players the pinata code's stats are kept for: the tutorial's player during the tutorial or just for fun when there
// is one, else the local player.
inline player::playerInst_s* StatsPlayer() {
  player::playerInst_s* const tutorial = player::playerInstGetTutorialPlayer();
  if ((player::playerInstGetTutorialFlag() != 0 || player::playerInstGetJustForFunFlag() != 0) && tutorial != nullptr) {
    return tutorial;
  }
  return player::playerInstGetLocalPlayer();
}

// The bits a game id takes at the start of a pinata message, and the live message buffers: a send buffer (its 1264 bytes
// zeroed first when `clear` is 1), let go again (the outbox buffer's use count lowered, inlined by the original), and a
// received message unpacked from `offset` into a receive buffer.
inline constexpr uint32_t kGameIdBits = 21;

using live::GetDataBuffer;
using live::ReleaseDataBuffer;

using live::UnpackLiveMsg;

// An object's game id (its +20).
inline const obj::gameIdComplete_s* GameIdOf(const avatar::avatarInst_s* inst) {
  return &inst->objectInstance._id.complete;
}

using live::SendToSessionMembers;

}  // namespace detip::native::support::pinata_garden
