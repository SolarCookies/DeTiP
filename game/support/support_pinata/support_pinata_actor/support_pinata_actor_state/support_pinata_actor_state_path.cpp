// support_pinata_actor_state_path, native: the state a pinata's body takes on a path node (walk, climb and the like)
// and the buttons the path states offer.

#include <cstdint>

#include "core/native.h"
#include "game/db/db_types.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_path.h"
#include "game/entity/entity_types.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

// The path state ids.
constexpr uint32_t kStateNone = 0;
constexpr uint32_t kStatePathWalk = 26;
constexpr uint32_t kStatePathRemote = 53;  // a node an actor this box does not own takes only with the juice's flag
constexpr uint32_t kStatePathClimb = 125;
constexpr uint32_t kStatePathButtons = 80;

// The path query messages (63 to 67) and the answer for no buttons.
constexpr uint32_t kMsgFirstPathQuery = 63;
constexpr uint32_t kMsgNoButtons = 126;

// The buttons the queries offer.
constexpr uint32_t kButtonsQuery0 = 0x8006;
constexpr uint32_t kButtonsQuery1 = 0x3001;
constexpr uint32_t kButtonsQuery3 = 0x4006;
constexpr uint32_t kButtonsQuery4 = 0xC002;

constexpr uint32_t kJuiceFlagsRemotePath = 2;  // the juice's runtime flags: a remote actor may take remote nodes

// The current entry of a body's path stack (the last block of its path list), null when the stack is empty.
entity::entityBodyPinataPath_s* CurrentPathEntry(entity::entityBodyPinataInst_s* body) {
  const ds::dsList2_s& list = body->pathList;
  if (list.top == list.base) {
    return nullptr;
  }
  return reinterpret_cast<entity::entityBodyPinataPath_s*>(static_cast<uint8_t*>(list.top) - list.blockSize);
}

}  // namespace

// supportPinataActorStatePathGetStateId(body, query): the state the body's current path node calls for, for a path
// query (messages 63 to 67: 66 and 67 always answer 80; 65 and any other message need the entry to be occupied). A
// remote node on an actor this box does not own needs the juice's flag 2. 0 for no path or node.
uint32_t supportPinataActorStatePathGetStateId(actor::actorBodyInst_s* body, uint32_t query) {
  const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(PinataBody(body));
  if (entry == nullptr) {
    return 0;
  }
  const avatar::avatarInst_s* path = entry->pathAvatar;
  if (path == nullptr) {
    return 0;
  }
  const uint32_t kind = query - kMsgFirstPathQuery;
  if (kind == 3 || kind == 4) {
    return kStatePathButtons;
  }
  if (kind > 1 && entry->isOccupied == 0) {
    return 0;
  }
  const int32_t index = entry->currentNodeIdx;
  if (index == -1) {
    return 0;
  }
  const db::dbVertexPath_s* nodes = path->_vertexPath.vertexPath;
  if (nodes == nullptr || !(index < nodes->vertexNodeListSize)) {
    return 0;
  }
  avatar::avatarInst_s* actor = body->actor;
  const uint32_t id = supportPinataActorStatePathGetStateIdFromNode(static_cast<const db::dbVertexPathNode_s*>(nodes->vertexNodeList) + index);
  if (id == kStatePathRemote && !IsLocal(actor) && (Juice(actor)->runtime.hasFlagsTo & kJuiceFlagsRemotePath) == 0) {
    return 0;
  }
  return id;
}
DETIP_NATIVE(sub_82553688, supportPinataActorStatePathGetStateId);

// supportPinataActorStatePathGetStateIdFromNode(node): the state a path node's type calls for.
uint32_t supportPinataActorStatePathGetStateIdFromNode(const db::dbVertexPathNode_s* node) {
  switch (node->pathType) {
    case 1:
      return kStatePathWalk;
    case 2:
    case 3:
    case 6:
    case 7:
    case 12:
      return kStatePathClimb;
    case 4:
    case 5:
    case 8:
    case 9:
    case 10:
    case 11:
      return kStatePathRemote;
    default:
      return kStateNone;
  }
}
DETIP_NATIVE(sub_825537B8, supportPinataActorStatePathGetStateIdFromNode);

// supportPinataActorStatePathProcessGetButtonsMsg(state, msg, buttons): the buttons a path query (the message's
// transition) offers, in its value. On a client, or when the current path entry has the node the query needs (its
// current node, or its perch node for queries 66 and 67) and the path is usable, the query's buttons stay and 1 is
// returned; otherwise the value gets buttons (and the query becomes 126 when buttons is 0) and 0 is returned. Query 65
// and unknown messages always take buttons and 126.
uint32_t supportPinataActorStatePathProcessGetButtonsMsg(actor::actorStateInst_s* state, obj::objMsg_s* msg, uint32_t buttons) {
  auto* query = reinterpret_cast<entity::entityMsgStateTransition_s*>(msg);
  bool next = false;
  switch (query->transition - kMsgFirstPathQuery) {
    case 0:
      query->value = static_cast<int32_t>(kButtonsQuery0);
      break;
    case 1:
      query->value = static_cast<int32_t>(kButtonsQuery1);
      break;
    case 3:
      next = true;
      query->value = static_cast<int32_t>(kButtonsQuery3);
      break;
    case 4:
      next = true;
      query->value = static_cast<int32_t>(kButtonsQuery4);
      break;
    default:
      query->value = static_cast<int32_t>(buttons);
      query->transition = kMsgNoButtons;
      return 0;
  }
  entity::entityBodyPinataInst_s* body = PinataBody(static_cast<actor::actorBodyInst_s*>(state->body));
  const entity::entityBodyPinataPath_s* entry = CurrentPathEntry(body);
  if (IsClient()) {
    return 1;
  }
  if (entry != nullptr && entry->pathAvatar != nullptr && (next ? entry->perchIdx : entry->currentNodeIdx) != -1) {
    if (entity::entityBodyPinataPathIsUseable(body->pinataBody.actorBody.actor, body) != 0) {
      return 1;
    }
  }
  query->value = static_cast<int32_t>(buttons);
  if (buttons == 0) {
    query->transition = kMsgNoButtons;
  }
  return 0;
}
DETIP_NATIVE(sub_82553830, supportPinataActorStatePathProcessGetButtonsMsg);

}  // namespace detip::native::support
