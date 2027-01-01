// garden_astar, native: the garden's part in the scene's A* graph (stage 1 game/garden/garden_astar.cpp): its boundary
// nodes, the area visitors are confined to and the rings of positions round the garden; and, by the source map, the
// species unlocked and allowed flags the host sends to the other boxes.

#include "core/native.h"
#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/scene/scene_astar.h"
#include "game/scene/scene_region.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"

namespace detip::native::garden {

using namespace support;

namespace {

// The surface type of a garden boundary node.
constexpr uint8_t kSurfaceBoundary = 21;

// aStarNodeData_s.flags: the node lies outside the confined area.
constexpr uint16_t kNodeOutsideConfined = 1u << astar::kNodeConfinedShift;

// The garden's region kinds: the perimeter's (the confined area) and the one the rings are centred on.
constexpr uint32_t kRegionPerimeter = 2;
constexpr uint32_t kRegionCentre = 3;

constexpr float kRingMargin = 8.0f;  // 82152408, the outer ring past the radius
constexpr float kRingStep = 16.0f;   // 8200843C, between the positions of a ring

// The species messages: the unlocked notice (76) to the session, the flags of every species (101) to one box, both on
// channel 6; the group send to everyone, and the session key and flags of the direct send.
constexpr uint32_t kMsgSpeciesUnlocked = 76;
constexpr uint32_t kMsgSpeciesState = 101;
constexpr uint32_t kMsgChannel = 6;
constexpr uint32_t kSendToAll = 2;
constexpr uint32_t kSendToNobody = 0;
constexpr uint32_t kAnyMember = 0xFFFFFFFFu;
constexpr uint32_t kSessionKey = 101;

// The player ability set to whether any species is unlocked.
constexpr uint32_t kAbilityUnlockedAny = 189;

// The square ring of positions at half size reach round centre (x, y, z), every step: the two rows along x (z at the
// near and far edge), then the two columns along z between them, each position handed to callback. The position is
// read back after each pair of calls, as the original does; a NaN keeps it going, as in the original.
void VisitRing(const gardenMain_s* garden, astar::aStarData_s* aStarData, gardenRingCallback callback, float x, float y, float z, float reach, float step) {
  ml::mlVec position;
  const float left = x - reach;
  position.y = y;
  position.x = left;
  const float right = x + reach;
  const float near = z - reach;
  const float far = z + reach;
  if (!(left > right)) {
    float along = left;
    do {
      position.z = near;
      callback(garden, aStarData, &position);
      position.z = far;
      callback(garden, aStarData, &position);
      along = position.x + step;
      position.x = along;
    } while (!(along > right));
  }
  const float first = near + step;
  position.z = first;
  position.y = y;
  const float last = far - step;
  if (!(first > last)) {
    float along = first;
    do {
      position.x = left;
      callback(garden, aStarData, &position);
      position.x = right;
      callback(garden, aStarData, &position);
      along = position.z + step;
      position.z = along;
    } while (!(along > last));
  }
}

}  // namespace

// gardenAStarIsBoundaryNode(garden, node): 1 when the scene's surface at the node's position is the garden boundary.
int32_t gardenAStarIsBoundaryNode(gardenMain_s* garden, int32_t node) {
  const scene::sceneAStarWorkspace_s* const sceneAStar = &garden->scene->aStar;
  const ml::mlVec pos = astar::Node(sceneAStar->data, node)->position;
  return scene::sceneAStarGetSurfaceTypeAtPosition(sceneAStar, &pos) == kSurfaceBoundary ? 1 : 0;
}
DETIP_NATIVE(sub_824DB148, gardenAStarIsBoundaryNode);

// meCreateConfinedArea(garden, aStarData): every node outside the garden's perimeter region flagged as outside the
// confined area.
void meCreateConfinedArea(const gardenMain_s* garden, astar::aStarData_s* aStarData) {
  const scene::sceneRegionWorkspace_s* const regions = &garden->scene->region;
  const int32_t count = aStarData->numberOfNodes;
  for (int32_t index = 0; index < count; ++index) {
    const ml::mlVec pos = astar::Node(aStarData, index)->position;
    if (gardenRegionContainsPosition(regions, &pos, kRegionPerimeter) != 0) {
      continue;
    }
    astar::aStarNodeData_s* const unit = astar::Node(aStarData, index);
    unit->flags = static_cast<uint16_t>(unit->flags | kNodeOutsideConfined);
  }
}
DETIP_NATIVE(sub_824DB3A0, meCreateConfinedArea);

// meSetAStarBoundaryNode(garden, aStarData, pos): the node of aStarData nearest pos (by the scene's graph) marked as a
// garden boundary.
void meSetAStarBoundaryNode(const gardenMain_s* garden, astar::aStarData_s* aStarData, const ml::mlVec* pos) {
  const astar::aStarData_s* const sceneData = garden->scene->aStar.data;
  if (sceneData == nullptr) {
    return;
  }
  int32_t node = 0;
  if (!astar::aStarDataPPGetClosestNodeToPosition(sceneData, pos, &node)) {
    return;
  }
  if (node < 0) {
    return;
  }
  astar::Node(aStarData, node)->surface = kSurfaceBoundary;
}
DETIP_NATIVE(sub_824DB438, meSetAStarBoundaryNode);

// meResetAStarBoundaryNode(garden, aStarData, pos): when pos is on the scene's graph, the scene's diggable surface
// brings the A* nodes at pos up to date with its ground.
//
// Retail quirk: in a scene without a diggable surface the original hands the update a null surface; natively nothing
// is updated.
void meResetAStarBoundaryNode(const gardenMain_s* garden, [[maybe_unused]] astar::aStarData_s* aStarData, const ml::mlVec* pos) {
  const astar::aStarData_s* const sceneData = garden->scene->aStar.data;
  if (sceneData == nullptr) {
    return;
  }
  int32_t node = 0;
  if (!astar::aStarDataPPGetClosestNodeToPosition(sceneData, pos, &node)) {
    return;
  }
  if (node < 0) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* const surface = SceneSurface(garden->scene);
  if (surface == nullptr) {
    return;
  }
  diggablesurface::diggablesurfaceAStarUpdateRadius(surface, pos, 0.0f, 0u, 0u);
}
DETIP_NATIVE(sub_824DB4A8, meResetAStarBoundaryNode);

// meHandleSpeciesUnlockedMsg(msg, msgOffset) (name proposed; the source map puts it in garden_astar): the host's notice
// of an unlocked species (gardenBudgetSendSpeciesUnlocked) received: the species unlocked in this box's garden, and the
// unlock shown on the bouncer board.
void meHandleSpeciesUnlockedMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  gardenMain_s* const garden = gardenMainGetGarden();
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  uint32_t tag = 0;
  uint32_t flags = 0;
  net::netPackInstCompressFrom(Pack(kTagPack), buffer, &tag, 0u, 0u);
  net::netPackPinataCompressBoolFrom(static_cast<const uint8_t*>(buffer), &flags, FirstEntryBits(kTagPack));
  gardenBudgetUnlockSpecies(garden, static_cast<int32_t>(tag), flags);
  ui::BouncerBoard__meSetSpeciesShown(static_cast<int32_t>(tag), flags);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DB940, meHandleSpeciesUnlockedMsg);

// gardenBudgetSendSpeciesUnlocked(tag, flags) (name proposed; the source map puts it in garden_astar): the notice of an
// unlocked species sent to the session of group 0 (to everyone, or to nobody when this box is a client of a running
// session), read by meHandleSpeciesUnlockedMsg.
void gardenBudgetSendSpeciesUnlocked(int32_t tag, uint32_t flags) {
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  uint32_t value = static_cast<uint32_t>(tag);
  net::netPackInstCompressTo(Pack(kTagPack), buffer, &value, 0u, 0u);
  value = flags != 0 ? 1u : 0u;
  const uint32_t tagBits = FirstEntryBits(kTagPack);
  net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, tagBits);
  live::liveSessionInst_s* const session = live::liveSessionsGetGroupZero();
  const uint32_t sendTo = SendsToAll() ? kSendToAll : kSendToNobody;
  live::liveSessionGroupSendMessage(session, sendTo, kAnyMember, 1u, kMsgSpeciesUnlocked, kMsgChannel, nullptr, buffer, FirstEntryBits(kBoolPack) + tagBits, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DB818, gardenBudgetSendSpeciesUnlocked);

// gardenAStarSendSpeciesState(target) (name proposed; the source map puts it in garden_astar): both flags of every
// species (unlocked, allowed) packed as bools and sent straight to the target's address (message 101).
void gardenAStarSendSpeciesState(void* target) {
  const gardenMain_s* const garden = gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(1u);
  const gardenSpeciesFlags_s& board = gardenBouncerBoardFlags(&garden->bouncerBoard);
  uint32_t bits = 0;
  for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
    uint32_t value = board.unlocked[species] != 0 ? 1u : 0u;
    net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, bits);
    value = board.allowed[species] != 0 ? 1u : 0u;
    bits += FirstEntryBits(kBoolPack);
    net::netPackInstCompressTo(Pack(kBoolPack), buffer, &value, 0u, bits);
    bits += FirstEntryBits(kBoolPack);
  }
  live::liveMsgsOutboxSendEx(0u, kSessionKey, 1u, kMsgSpeciesState, kMsgChannel, nullptr, buffer, bits, target, 0u, 1u, 0u, 0u);
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DB558, gardenAStarSendSpeciesState);

// meHandleSpeciesStateMsg(msg, msgOffset) (name proposed): the host's species flags received by a client of a running
// session: both flags of every species set, each unlocked one shown on the bouncer board, and the board's ability 189
// set to whether any was.
//
// Retail quirk: the original does not test for a garden and writes through guest address 0 without one; natively the
// flags are only read with a garden.
void meHandleSpeciesStateMsg(live::liveMsg_s* msg, uint32_t msgOffset) {
  gardenMain_s* const garden = gardenMainGetGarden();
  void* const buffer = live::meLiveMsgsInstGetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, msgOffset);
  if (IsClientOfRunningSession() && garden != nullptr) {
    gardenSpeciesFlags_s& board = gardenBouncerBoardFlags(&garden->bouncerBoard);
    uint32_t any = 0;
    uint32_t bits = 0;
    uint32_t unlocked = 0;
    uint32_t allowed = 0;
    for (uint32_t species = 0; species < tags::SpeciesCount(); ++species) {
      net::netPackInstCompressFrom(Pack(kBoolPack), buffer, &unlocked, 0u, bits);
      board.unlocked[species] = unlocked != 0 ? 1u : 0u;
      bits += FirstEntryBits(kBoolPack);
      net::netPackInstCompressFrom(Pack(kBoolPack), buffer, &allowed, 0u, bits);
      const uint32_t second = allowed != 0 ? 1u : 0u;
      board.allowed[species] = second;
      bits += FirstEntryBits(kBoolPack);
      if (board.unlocked[species] != 0) {
        ui::BouncerBoard__meSetSpeciesShown(tags::SpeciesTag(species), second);
        any = 1;
      }
    }
    ::detip::native::support::supportPinataMsg_Send_AbilityModify(garden->bouncerBoard.board, kAbilityUnlockedAny, any);
  }
  live::meLiveMsgsInstReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_824DB6A0, meHandleSpeciesStateMsg);

// gardenAStarForEachRingPosition(garden, aStarData, radius, callback) (name proposed): round the centre of the scene's
// first region of kind 3, two square rings of positions 16 apart, at radius + 8 and at radius, each handed to
// callback(garden, aStarData, pos) (meSetAStarBoundaryNode, meResetAStarBoundaryNode).
//
// Retail quirk: without a region of kind 3 the centre is what the original's stack held; natively it is 0.
void gardenAStarForEachRingPosition(const gardenMain_s* garden, astar::aStarData_s* aStarData, float radius, gardenRingCallback callback) {
  ml::mlVec centre = {0.0f, 0.0f, 0.0f};
  scene::sceneRegionGetFirstOfKind3Position(&garden->scene->region, kRegionCentre, &centre);
  const float outer = radius + kRingMargin;
  VisitRing(garden, aStarData, callback, centre.x, centre.y, centre.z, outer, kRingStep);
  VisitRing(garden, aStarData, callback, centre.x, centre.y, centre.z, radius, kRingStep);
}
DETIP_NATIVE(sub_824DB1B8, gardenAStarForEachRingPosition);

}  // namespace detip::native::garden
