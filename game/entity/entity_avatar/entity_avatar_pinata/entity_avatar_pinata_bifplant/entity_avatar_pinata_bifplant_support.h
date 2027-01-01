#pragma once

// entity_avatar_pinata_bifplant_support, native: what the plant's files share: the plant's juice and stats, the
// session tests, the reaction anim names, the anim table calls and the live message steps the plant's net messages
// repeat (a data buffer, the game id packed first, the send to every member of the running session, the buffer let
// go, in entity_avatar_pinata_bifplant_net.h). The helpers live in entity::bifplant so they cannot collide with the other entity folders' helpers.

#include <cstdint>
#include <cstring>

#include "game/app/app_access.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/ds/ds_linkedlist.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bifplant/entity_avatar_pinata_bifplant_pending.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/live/live_session/live_session_send.h"
#include "game/obj/obj.h"
#include "game/obj/obj_message.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity::bifplant {

using avatar::avatarInst_s;
namespace fpu = ml::fpu;

using pinatajuice::JuiceOf;

// The plant's stats. The original reads them through the juice's stats unit; without one it reads the guest's
// address 0 plus the field. A native plant always has its stats.
inline const StatsPlant* Stats(const avatarInst_s* avatar) {
  return BifPlantStats(avatar);
}

using live::IsClient;
using live::IsHosting;

// The plant's reaction anims (the name table at 0x82BD92EC).
enum ReactAnim : uint32_t {
  kAnimImpactReact = 0,
  kAnimWaterReact = 1,
  kAnimWaterReactOutOf = 2,
  kAnimWilt = 3,
  kAnimDie = 4,
  kAnimMature = 5,
  kAnimMature120 = 6,
  kAnimMature150 = 7,
  kAnimMature200 = 8,
  kAnimAttack = 9,
  kAnimShuffle = 10,
  kAnimSquish = 11,
  kAnimSting = 12,
};

inline const char* ReactAnimName(uint32_t anim) {
  static constexpr const char* kNames[] = {"impactreact", "waterreact", "waterreactoutof", "wilt", "die", "mature", "mature120", "mature150", "mature200", "attack", "shuffle", "squish", "sting"};
  return kNames[anim];
}

using avatar::PlayAnim;
using avatar::SendMsg;

using obj::SendMsg;

// The first node of a linked list: from `node`, back along the previous links.
inline ds::dsLinkedListNode_s* ListHead(ds::dsLinkedListNode_s* node) {
  ds::dsLinkedListNode_s* head = node;
  for (ds::dsLinkedListNode_s* prev = node->prevPtr; prev != nullptr; prev = prev->prevPtr) {
    head = prev;
  }
  return head;
}

// The first waiting catalyst of the plant (the node after its list's head), null for none.
inline entityAvatarPinataBifPlantCatalyst_s* FirstCatalyst(entityAvatarPinataBifPlantInst_s* plant) {
  return reinterpret_cast<entityAvatarPinataBifPlantCatalyst_s*>(ListHead(&plant->catalystsWaitingToBeAddedList)->nextPtr.get());
}

inline entityAvatarPinataBifPlantCatalyst_s* NextCatalyst(entityAvatarPinataBifPlantCatalyst_s* catalyst) {
  return reinterpret_cast<entityAvatarPinataBifPlantCatalyst_s*>(catalyst->node.nextPtr.get());
}

using ds::Unlink;

// A catalyst (glMemAlloc'd, 16 bytes on the guest) waiting for a growth stage, put on the end of the plant's list.
inline void AppendCatalyst(entityAvatarPinataBifPlantInst_s* plant, uint32_t catalyst, int32_t stage) {
  auto* node = static_cast<entityAvatarPinataBifPlantCatalyst_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(entityAvatarPinataBifPlantCatalyst_s))));
  node->growthStage = stage;
  node->catalyst = catalyst;
  ds::dsLinkedListNode_s* last = &plant->catalystsWaitingToBeAddedList;
  if (plant->catalystsWaitingToBeAddedList.nextPtr != nullptr) {
    do {
      last = last->nextPtr;
    } while (last->nextPtr != nullptr);
  }
  last->nextPtr = &node->node;
  node->node.prevPtr = last;
  node->node.nextPtr = nullptr;
}

// The venus flytrap lets its target go: no target, and its timer from the stats' rest time. (The original reads the
// stats only when the plant has a juice, and the rest time at guest address 1136 without them.)
inline void ReleaseAttackTarget(avatarInst_s* plant) {
  entityAvatarPinataBifPlantInst_s* part = BifPlantOf(plant);
  part->attackTarget = nullptr;
  part->timer = Stats(plant)->weed.venusflytrap.delayTime;
}

using app::appSceneGetSceneInState;

}  // namespace detip::native::entity::bifplant
