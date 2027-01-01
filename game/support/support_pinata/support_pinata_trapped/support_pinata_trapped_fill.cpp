// support_pinata_trapped_fill, native: the flood fill over the A* nodes that finds whether a pinata is trapped. A
// node's visited mark is its scratch bit (bit 3 of flags2), kept only for the nodes inside the fill's box; a node
// outside counts as visited, so the fill never leaves the box. Stage 1 keeps the transmutation and the linked tag
// actions in this file too.

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/avatar/avatar.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_world.h"
#include "game/support/support_pinata_avatar_support.h"
#include "game/support/support_pinata_world_pending.h"
#include "game/support/support_pinata_world_support.h"

namespace detip::native::support {

using namespace world;

namespace {

constexpr uint8_t kNodeVisited = 1u << astar::kNodeScratchShift;
constexpr int32_t kNoParent = -1;

// The solid count bits of a node's flags, which send the fill's first node to its own layer when it lies on the second.
constexpr uint16_t kNodeSolidCountMask = 0x78;

// The successor directions the iterator walks (aStarDataPPGetNodeSuccessor); the fill skips the diagonals (bits 16 to
// 128 of the direction's mask).
constexpr uint32_t kSuccessorDirections = 12;

// The node lies in the fill's box. Only the comparisons the original makes, so a NaN counts as inside.
bool InBox(const supportPinataTrappedFill_s* fill, const astar::aStarNodeData_s* node) {
  if (node->position.x < fill->min.x || node->position.z < fill->min.z) {
    return false;
  }
  return !(node->position.x > fill->max.x || node->position.z > fill->max.z);
}

// A node put on the queue (with where it came from and its depth) and marked visited.
void Enqueue(supportPinataTrappedFill_s* fill, int32_t node, int32_t parent, uint32_t depth) {
  supportPinataTrappedFillQueueEntry_s* entry = fill->write;
  fill->write = entry + 1;
  entry->node = node;
  entry->parent = parent;
  entry->depth = depth;
  supportPinataTrappedFill_meSetIsVisited(fill, node, 1u);
}

}  // namespace

// supportPinataTrappedFill_meSetIsVisited(fill, node, visited): the node's visited mark set from bit 0 of visited, for
// a node in the box.
void supportPinataTrappedFill_meSetIsVisited(supportPinataTrappedFill_s* fill, int32_t node, uint32_t visited) {
  astar::aStarNodeData_s* entry = NodeOf(fill->data, node);
  if (!InBox(fill, entry)) {
    return;
  }
  entry->flags2 = static_cast<uint8_t>(((visited << astar::kNodeScratchShift) & kNodeVisited) | (entry->flags2 & ~kNodeVisited));
}
DETIP_NATIVE(sub_825A5F40, supportPinataTrappedFill_meSetIsVisited);

// supportPinataTrappedFill_meGetIsVisited(fill, node): the node's visited mark, 1 for a node outside the box.
uint32_t supportPinataTrappedFill_meGetIsVisited(const supportPinataTrappedFill_s* fill, int32_t node) {
  const astar::aStarNodeData_s* entry = NodeOf(fill->data, node);
  if (!InBox(fill, entry)) {
    return 1;
  }
  return (static_cast<uint32_t>(entry->flags2) >> astar::kNodeScratchShift) & 1u;
}
DETIP_NATIVE(sub_825A5FB0, supportPinataTrappedFill_meGetIsVisited);

// supportPinataTrappedFillSeedFill(fill, centre, params, result): a breadth first flood over the A* nodes from the node
// closest to centre (on its own layer when it lies on the second), within the fill's box and depth. A node stops the
// flood when it is solid or reaches the params' block height (except the first node). Every node reached is counted in
// the result (and put on its list when it has one) until the result's limit; from each, the successors in the four
// main directions not yet visited are queued. Visited marks are cleared afterwards.
void supportPinataTrappedFillSeedFill(supportPinataTrappedFill_s* fill, const ml::mlVec* centre, const supportPinataTrappedFillParams_s* params, supportPinataTrappedFillResult_s* result) {
  const astar::aStarData_s* data = fill->data;
  const auto* grid = reinterpret_cast<const astar::aStarDataPP_s*>(data);
  int32_t start = 0;
  astar::aStarDataPPGetClosestNodeToPosition(data, centre, &start);
  if ((NodeOf(data, start)->flags & kNodeSolidCountMask) != 0 && !(start < grid->numberOfNodesBase)) {
    const int32_t across = grid->numberOfNodesBaseX;
    int32_t column = 0;
    int32_t row = 0;
    astar::meGetClosestNodeToPositionOnLayer(centre, grid->nodeSize, grid->minBaseX, grid->minBaseZ, across, grid->numberOfNodesBaseZ, &column, &row);
    start = across * row + column;
  }
  // The successor iterator's context: the data, the node, connectivity checked, solid and occupied nodes allowed.
  astar::aStarDataGetNodeSuccessorContextIn_s context{};
  context.data = data;
  context.node = start;
  context.extraCostSolid = 0;
  context.excludeDiagonalsAcrossSolid = 0;
  context.surfacesAffectedBy = 0xFFFFFFFFu;
  const float zero = 0.0f;  // 0x8215C724
  context.freeSpaceRadius = zero;
  context.surfaceTable = nullptr;
  context.queryInfo = nullptr;
  context.requiresFreeSpaceTest = 0;
  context.isSurfaceTransitionCostEnabled = 0;
  context.checkConnectivity = 1;
  context.allowSolid = 1;
  context.allowOccupied = 1;
  bool first = true;
  if (fill->clearQueued == 0 || supportPinataTrappedFill_meGetIsVisited(fill, start) == 0) {
    Enqueue(fill, start, kNoParent, 0);
  }
  while (fill->read != fill->write) {
    supportPinataTrappedFillQueueEntry_s* entry = fill->read;
    const uint32_t maxDepth = fill->maxDepth;
    fill->neighbourCount = 0;
    const uint32_t depth = entry->depth;
    const int32_t index = entry->node;
    fill->read = entry + 1;
    if (!(depth < maxDepth)) {
      continue;
    }
    const astar::aStarData_s* solidData = params->data;
    const float blockHeight = params->blockHeight;
    bool blocked = astar::aStarDataIsSolid(solidData, index, params->surfaces);
    if (!blocked) {
      if (blockHeight != zero) {
        const float height = NodeOf(solidData, index)->freeSpaceRadius;
        blocked = height != zero && blockHeight > height;
      }
    }
    if (blocked && !first) {
      continue;
    }
    first = false;
    if (result->list != nullptr) {
      SetListUnit(ds::dsList2Insert(&(*result->list)->nodeList), index);
    }
    ++result->count;
    if (!(result->count < result->limit)) {
      break;
    }
    // The node's successors, skipping directions 4 to 7 (the diagonals).
    context.node = index;
    int32_t direction = 0;
    do {
      const uint32_t bit = (1u << direction) & 0xFFu;
      if (static_cast<int32_t>(bit) >= 16 && static_cast<int32_t>(bit) <= 128) {
        ++direction;
      } else {
        int32_t successor = 0;
        const astar::aStarNodeData_s* got = astar::aStarDataPPGetNodeSuccessor(&context, nullptr, &successor, &direction);
        if (got != nullptr) {
          fill->neighbours[fill->neighbourCount] = successor;
          ++fill->neighbourCount;
        }
      }
    } while (static_cast<uint32_t>(direction) < kSuccessorDirections);
    const uint32_t neighbours = fill->neighbourCount;
    for (uint32_t k = 0; k < neighbours; ++k) {
      const int32_t neighbour = fill->neighbours[k];
      if (!InBox(fill, NodeOf(fill->data, neighbour))) {
        continue;
      }
      if (supportPinataTrappedFill_meGetIsVisited(fill, neighbour) != 0) {
        continue;
      }
      Enqueue(fill, neighbour, index, depth + 1);
    }
  }
  // What is left on the queue is dropped, its nodes' visited marks cleared when the fill clears as it goes.
  while (fill->read != fill->write) {
    supportPinataTrappedFillQueueEntry_s* entry = fill->read;
    const uint32_t clear = fill->clearQueued;
    const int32_t index = entry->node;
    fill->read = entry + 1;
    if (clear == 0) {
      continue;
    }
    astar::aStarNodeData_s* node = NodeOf(fill->data, index);
    if (InBox(fill, node)) {
      node->flags2 = static_cast<uint8_t>(node->flags2 & ~kNodeVisited);
    }
  }
  if (fill->clearQueued != 0) {
    return;
  }
  const astar::aStarData_s* nodes = fill->data;
  if (nodes->numberOfNodes <= 0) {
    return;
  }
  int32_t i = 0;
  do {
    astar::aStarNodeData_s* node = NodeOf(nodes, i);
    ++i;
    node->flags2 = static_cast<uint8_t>(node->flags2 & ~kNodeVisited);
  } while (i < nodes->numberOfNodes);
}
DETIP_NATIVE(sub_825A5B38, supportPinataTrappedFillSeedFill);

namespace {

// The tags meChangeAvatarToTag treats on their own: 1 (none), and 723 to 725 (sent home as a crate instead).
constexpr int32_t kTagNone = 1;
constexpr int32_t kCrateTagFirst = 723;
constexpr int32_t kCrateTagLast = 725;

// The scene workspace's units and the garden's scene type.
constexpr uint32_t kAppSceneUnits = 5;
constexpr int32_t kSceneTypeGarden = 1;

constexpr uint32_t kKindCrate = 171;
constexpr uint32_t kCharacterLottie = 388;
constexpr uint32_t kLineCrateSentHome = 185;
constexpr uint32_t kTagClassProduce = 25;
constexpr uint32_t kTagClassSweet = 35;
constexpr int32_t kProduceModeFalling = 3;
constexpr uint32_t kSweetState = 3776;  // a sweet's supportPinataAvatarSweet_s, by its guest offset

constexpr float kZeroValue = 0.0f;  // 0x8215C724
constexpr float kOneValue = 1.0f;   // 0x8215C734

// The tag the transmute tells the new avatar as its creator's: the old avatar's word at +0x974, read whatever its
// class. For a pinata avatar that is its own juice's tag; for an actor (an animal, kind 0) it is the actor's unnamed
// word there (as the cursor marker's StoreTag reads the same word).
constexpr int32_t kKindAnimal = 0;

int32_t CreatorTag(avatar::avatarInst_s* avatar) {
  if (static_cast<int32_t>(avatar->_pinata.tagClass) == kKindAnimal) {
    int32_t word;
    std::memcpy(&word, world::ActorOf(avatar)->unknown_974, sizeof(word));
    return word;
  }
  return entity::avatar_support::PinataAvatarOf(avatar)->juice.tag;
}

}  // namespace

// supportPinataTag_meChangeAvatarToTag(avatar, tag): the avatar replaced by one of the tag (its transmutation). Tags 723
// to 725 are sent to the player's garden as a crate (to the signed in user, the tinker told the tag) with Lottie saying
// so; any other tag the garden's budget allows is created where the avatar stands (not below the ground) and told the
// creator's tag; a produce is set falling (not telling the animals when it rests) and a sweet resting on the floor.
// The old avatar is removed either way. Returns 0 for tag 1 or a tag the budget refuses, else 1.
uint32_t supportPinataTag_meChangeAvatarToTag(avatar::avatarInst_s* avatar, int32_t tag) {
  const int32_t creator = CreatorTag(avatar);
  if (tag == kTagNone) {
    return 0;
  }
  if (tag >= kCrateTagFirst && tag <= kCrateTagLast) {
    const uint32_t user = ui::uiSystemGetSignedInUser();
    const uint64_t xuid = live::liveUserGroupGetUserXuid(user);
    app::appScene_s* garden = nullptr;
    for (uint32_t unit = 0; unit < kAppSceneUnits; ++unit) {
      if (app::appSceneWorkspaceGetUnitType(unit) == kSceneTypeGarden) {
        garden = app::appSceneWorkspaceGetUnitScene(unit);
        break;
      }
    }
    supportPinataCrateSendInstantly(garden, 0u, 0u, 1u, kKindCrate, tag, 1u, 1u, 0u, creator, nullptr, xuid, live::liveUserGroupGetUserName(user), 1u, 0u, 0u, 0u);
    if (auto* tinker = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataTinkerInst_s*>(supportPinataSceneGetTinkerController()); tinker != nullptr) {
      *entity::scenecontrol::entitySceneControlPinataTinkerGetSentTag(tinker) = tag;
    }
    // The frame's stack words as the original leaves them: the eleventh holds the xuid's high word, so its low word,
    // the one read, is 0.
    game::gameEventSendCharacterFromTableEx(kCharacterLottie, kLineCrateSentHome, 0xFFFFFFFFu, 0u, 0u, 0u, 0u, 0u, nullptr, 0u, 0u, 0u, 1u, 0xFFFFFFFFu, 0u, 0xFFFFFFFFu);
    scene::sceneAvatarRemoveInstX(avatar);
    return 1;
  }
  const int32_t tagClass = supportPinataTagClassify(tag);
  if (garden::gardenBudgetGetIsTagAvailable(tag, tagClass) == 0) {
    return 0;
  }
  ml::mlVec pos;
  ml::mlRot_s rot;
  avatar::avatarPosGet(avatar, &pos);
  avatar::avatarRotGetPYR(avatar, &rot);
  pos.y = std::max(pos.y, kZeroValue);
  avatar::avatarInst_s* made = spawn::spawn_supportPinataCreateGeneralEx(avatar->scene, &pos, &rot, tag, 0u, 0u, kOneValue, kOneValue);
  supportPinataMsg_Send_CreatedByTransmute(made, creator);
  const uint32_t madeClass = made->_pinata.tagClass;
  if (madeClass == kTagClassProduce) {
    *entity::entityAvatarPinataProduceWantedMode(made) = kProduceModeFalling;
    *entity::entityAvatarPinataProduceNotifyOnRest(made) = 0;
  } else if (madeClass == kTagClassSweet) {
    supportPinataAvatarSweetSetInitialActionRestOnFloor(made, pinata_avatar::ClassField<supportPinataAvatarSweet_s>(made, kSweetState), nullptr, 0u, 0u);
  }
  scene::sceneAvatarRemoveInstX(avatar);
  return 1;
}
DETIP_NATIVE(sub_825A5780, supportPinataTag_meChangeAvatarToTag);

namespace {

constexpr int32_t kTagNoLinkA = 173;
constexpr int32_t kTagNoLinkB = 2221;
constexpr int32_t kLinkModeMessage = 8;
constexpr uint32_t kBodyFlagAwake = 1120 - 1040;
constexpr uint32_t kMsgLinkQuery = 553;
constexpr uint32_t kMsgLinkAmount = 452;
constexpr uint32_t kAbilityLinked = 190;
constexpr uint32_t kAbilityLinkedMore = 191;
constexpr uint32_t kActionLinkGroup = 3;
constexpr uint32_t kActionLinkSlot = 2;
constexpr uint32_t kActionNone = 1;

// Message 553 (whether the avatar is linked: its answer word is 0 for yes) and 452 (how much, a float).
struct LinkQueryMsg {
  obj::objMsg_s head;
  uint32_t answer;
};

struct LinkAmountMsg {
  obj::objMsg_s head;
  float amount;
};

}  // namespace

// supportPinataTag_meModifyLinkedTagActions(avatar, cursor, check): the abilities and action of an avatar its cursor
// may link to another set from the link. Only for a cursor driven remotely. When check is set and the cursor's link
// mode asks the avatar itself (8), a pinata that is awake (or has no body) answers two messages: whether it is linked
// (553, answer 0 for yes) and how much (452, above 0 for more); otherwise the tag is linked when its linked tag is not
// 1. Abilities 190 and 191 follow those, and the link action (group 3, slot 2) becomes 191, 190 or 1 when it differs.
// Stage 1 names the cursor "stats".
void supportPinataTag_meModifyLinkedTagActions(avatar::avatarInst_s* avatar, cursor::cursorInst_s* cursor, uint32_t check) {
  const int32_t tag = avatar->_pinata.tag;
  if (tag == kTagNoLinkA || tag == kTagNoLinkB || cursor::cursorInstGetRemote(cursor) == 0) {
    return;
  }
  uint32_t more = 0;
  uint32_t linked = 0;
  if (check != 0 && cursor::cursorInstGetLinkMode(cursor) == kLinkModeMessage) {
    bool ask = false;
    if (avatar->_pinata.tagClass == 0) {
      actor::actorBodyInst_s* body = BodyOf(avatar);
      ask = body == nullptr || BodyFlag(body, kBodyFlagAwake) != 0;
    }
    if (ask) {
      LinkQueryMsg query{};
      MsgInit(query, kMsgLinkQuery);
      query.answer = 0;
      SendMsg(avatar, query);
      linked = query.answer == 0 ? 1u : 0u;
      LinkAmountMsg amount{};
      MsgInit(amount, kMsgLinkAmount);
      SendMsg(avatar, amount);
      if (amount.amount > kZeroValue) {
        more = 1;
      }
    } else {
      linked = supportPinataTag_meGetLinkedTagOfTag(tag) - 1 != 0 ? 1u : 0u;
    }
  }
  uint32_t action[4] = {};  // the query fills all four words of the interface action
  supportPinataMsg_Send_ActionQuery(avatar, kActionLinkGroup, kActionLinkSlot, action);
  const uint32_t wanted = more != 0 ? kAbilityLinkedMore : (linked != 0 ? kAbilityLinked : kActionNone);
  supportPinataMsg_Send_AbilityModify(avatar, kAbilityLinked, linked);
  supportPinataMsg_Send_AbilityModify(avatar, kAbilityLinkedMore, more);
  if (static_cast<int32_t>(wanted) != static_cast<int32_t>(action[0])) {
    action[0] = wanted;
    supportPinataMsg_Send_ActionModify(avatar, kActionLinkGroup, kActionLinkSlot, action);
  }
}
DETIP_NATIVE(sub_825A59B8, supportPinataTag_meModifyLinkedTagActions);

}  // namespace detip::native::support
