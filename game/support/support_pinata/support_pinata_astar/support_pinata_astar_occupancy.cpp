// support_pinata_astar_occupancy, native: the avatars that occupy A* nodes: each obstructing avatar of a list made to
// affect (or stop affecting) the A* graph.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_move.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_world_pending.h"

namespace detip::native::support {

// meAffectAStarCallback(list, affect): every avatar of the list that is not on its way out (its delete list link
// unset) and is an obstruction affects the A* graph (or stops, by affect).
void meAffectAStarCallback(ds::dsLinkedListNode_s* list, uint32_t affect) {
  ds::dsLinkedListNode_s* link = list->nextPtr;
  while (link != nullptr) {
    avatar::avatarInst_s* avatar = avatar::avatarInstFromListNode(link);
    const bool deleting = avatar->deleteListNode.prevPtr != nullptr;
    ds::dsLinkedListNode_s* next = link->nextPtr;
    if (!deleting && entity::meIsAvatarAnObstruction(avatar) != 0) {
      pinataobj::pinataobjAffectAStar(avatar, affect);
    }
    link = next;
  }
}
DETIP_NATIVE(sub_8255E688, meAffectAStarCallback);

}  // namespace detip::native::support
