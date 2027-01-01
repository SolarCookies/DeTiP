// entity_avatar_pinata_biftree_climbpath, native: the paths pinatas climb a tree along, and the links of a perch path.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_biftree/entity_avatar_pinata_biftree.h"
#include "game/serialise/serialise.h"
#include "ml/ml_fpu.h"

namespace detip::native::entity {

namespace {

// avatarVertexPathBranch_s.type of a climb path; the others are perches.
constexpr int32_t kBranchClimb = 1;
constexpr float kMaxOccupancy = 4.0f;  // 0x8216118C

}  // namespace

// perchPathLink_Serialise(stream, link): a perch path link (8 bytes): the path it follows and its branch.
int32_t perchPathLink_Serialise(serialise::serialiseStream_s* stream, perchPathLink_s* link) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(perchPathLink_s)));
  RWInt(stream, &link->mayaPathId, "mayaPathId");
  RWInt(stream, &link->branchId, "branchId");
  return 1;
}
DETIP_NATIVE(sub_823136F8, perchPathLink_Serialise);

// entityAvatarPinataBifTreeClimbPathSetFullyGrown(tree, path, grown): the tree's climb path `path` opens once the tree
// is fully grown (closed while not), and then takes one more climber, at most 4; the perch branches hanging from it
// open or close with it.
void entityAvatarPinataBifTreeClimbPathSetFullyGrown(avatar::avatarInst_s* tree, int32_t path, int32_t grown) {
  const int32_t closed = grown == 0 ? 1 : 0;
  avatar::avatarVertexPath_s& vertexPath = tree->_vertexPath;
  const int32_t count = vertexPath.maxBranchId;
  for (int32_t i = 0; i < count; ++i) {
    avatar::avatarVertexPathBranch_s* branch = &vertexPath.branch.get()[i];
    if (branch->mayaPathId != path || branch->type != kBranchClimb) {
      continue;
    }
    branch->isDisabled = closed;
    if (grown != 0) {
      const float wanted = static_cast<float>(branch->maxFreeCount + 1);
      const float clamped = std::min(wanted, kMaxOccupancy);
      avatar::avatarVertexPathBranchIncreaseMaxOccupancy(branch, ml::fpu::ConvertToInt32TowardZero(clamped));
    }
    break;
  }
  const perchPathLink_s* end = reinterpret_cast<const perchPathLink_s*>(BifTreeOf(tree)->perchPathLinks.top.get());
  for (const perchPathLink_s* link = reinterpret_cast<const perchPathLink_s*>(BifTreeOf(tree)->perchPathLinks.base.get()); link < end; ++link) {
    if (link->branchId != path) {
      continue;
    }
    const int32_t branches = vertexPath.maxBranchId;
    for (int32_t i = 0; i < branches; ++i) {
      avatar::avatarVertexPathBranch_s* other = &vertexPath.branch.get()[i];
      if (other->mayaPathId == link->mayaPathId && other->type != kBranchClimb) {
        other->isDisabled = closed;
        break;
      }
    }
  }
}
DETIP_NATIVE(sub_823135D0, entityAvatarPinataBifTreeClimbPathSetFullyGrown);

}  // namespace detip::native::entity
