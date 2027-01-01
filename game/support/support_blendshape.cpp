// support_blendshape, native: the level of detail mapping of an avatar's blend shapes. A model's blend shape names
// come in groups; a base shape "name" may have lower detail versions "name_lod1", "name_lod2" and so on. The mapping
// keeps, for each base shape, its index among all names and the indices of its LOD versions, so the renderer can swap
// them.

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "core/native.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scenegraph/scenegraph_types.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/support/support_core_types.h"

namespace detip::native::support {

namespace {

constexpr const char* kLodSuffix = "_lod";  // 0x82124114
constexpr size_t kLodSuffixLength = 4;
constexpr size_t kNameBuffer = 256;
constexpr int32_t kNoLod = -1;

// The names of a blend shape group's targets and their count.
const Ptr<char>* GroupNames(const scenegraph::dbBlendShapeUnit_s& group) {
  return group.targetNames;
}

const char* GroupName(const scenegraph::dbScenegraph_s* set, int32_t group, int32_t index) {
  return GroupNames(set->blendShapeList[group])[index];
}

int32_t GroupNameCount(const scenegraph::dbScenegraph_s* set, int32_t group) {
  return set->blendShapeList[group].numTargets;
}

}  // namespace

// meStoreLODBlendShapeIndices(set, groupCount, base, prefix, mapping): the indices of the names that are the prefix
// ("name_lod") and one more character stored as the base entry's LOD versions, in the order they come, up to the
// mapping's highest LOD.
void meStoreLODBlendShapeIndices(const scenegraph::dbScenegraph_s* set, int32_t groupCount, uint32_t base, const char* prefix, supportBlendShapeBaseLODMapping_s* mapping) {
  supportBlendShapeIndividualMappingLayout_s* entries = AsBlendShapeMappingLayout(mapping->mapping);
  int32_t index = 0;
  int32_t found = 0;
  for (int32_t group = 0; group < groupCount; ++group) {
    for (int32_t name = 0; name < GroupNameCount(set, group); ++name) {
      const char* string = GroupName(set, group, name);
      if (std::strstr(string, prefix) != nullptr && std::strlen(string) == std::strlen(prefix) + 1) {
        entries[base].lodWeightIndex[found] = index;
        ++found;
        if (found == mapping->numLodLevels) {
          return;
        }
      }
      ++index;
    }
  }
}
DETIP_NATIVE(sub_8228AC10, meStoreLODBlendShapeIndices);

// supportBlendShapeSetBaseLODMapping(avatar, mapping): the mapping built from the avatar's model: one entry for each
// base shape (a name without "_lod"), with its LOD versions found. Nothing is built when no name has a LOD.
void supportBlendShapeSetBaseLODMapping(avatar::avatarInst_s* avatar, supportBlendShapeBaseLODMapping_s* mapping) {
  model::modelInst_s* model = avatar->_model.draw;
  if (model == nullptr) {
    return;
  }
  const scenegraph::dbScenegraph_s* set = gl::glModelGetDbModel(model)->runtime->scenegraph;
  const int32_t groups = set->blendShapeListSize;
  if (groups <= 0) {
    return;
  }
  uint32_t bases = 0;
  uint32_t names = 0;
  int32_t maxLod = 0;
  for (int32_t group = 0; group < groups; ++group) {
    for (int32_t name = 0; name < GroupNameCount(set, group); ++name) {
      const char* found = std::strstr(GroupName(set, group, name), kLodSuffix);
      if (found == nullptr) {
        ++bases;
      } else if (std::isdigit(static_cast<unsigned char>(found[kLodSuffixLength])) != 0) {
        const int32_t lod = static_cast<int32_t>(std::atol(found + kLodSuffixLength));
        maxLod = std::max(maxLod, lod);
      }
      ++names;
    }
  }
  if (names == bases) {
    return;
  }
  auto* entries = static_cast<supportBlendShapeIndividualMappingLayout_s*>(gl::glMemAlloc(bases * static_cast<uint32_t>(sizeof(supportBlendShapeIndividualMappingLayout_s))));
  mapping->numLodLevels = maxLod;
  mapping->mapping = reinterpret_cast<supportBlendShapeIndividualMapping_s*>(entries);
  mapping->numBaseBlendShapes = static_cast<int32_t>(bases);
  char prefix[kNameBuffer] = {};
  int32_t index = 0;
  uint32_t base = 0;
  for (int32_t group = 0; group < groups; ++group) {
    for (int32_t name = 0; name < GroupNameCount(set, group); ++name) {
      const char* string = GroupName(set, group, name);
      if (std::strstr(string, kLodSuffix) == nullptr) {
        supportBlendShapeIndividualMappingLayout_s& entry = entries[base];
        entry.name = string;
        std::snprintf(prefix, kNameBuffer, "%s", string);
        std::strncat(prefix, kLodSuffix, kNameBuffer - 1 - std::strlen(prefix));
        entry.baseWeightIndex = index;
        for (int32_t& lod : entry.lodWeightIndex) {
          lod = kNoLod;
        }
        meStoreLODBlendShapeIndices(set, groups, base, prefix, mapping);
        ++base;
      }
      ++index;
    }
  }
}
DETIP_NATIVE(sub_8228AA08, supportBlendShapeSetBaseLODMapping);

}  // namespace detip::native::support
