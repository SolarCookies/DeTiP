// astar_data_2d, native: the single layer grid graph; retail keeps only its serialisation.

#include <cstdint>

#include "game/astar/astar.h"
#include "game/astar/astar_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::astar {

namespace {

// A radius constraint of a 2D node: which word, its shift and width, and its name.
struct aStarRadiusConstraint2D_s {
  uint32_t word;
  uint32_t shift;
  uint32_t width;
  const char* name;
};

// In the order the original serialises them: 1 to 6 and 13 in the first word, 7 to 12 in the second.
constexpr aStarRadiusConstraint2D_s kRadiusConstraints2D[13] = {
    {0, 27, 5, "radiusConstraint1"},
    {0, 23, 4, "radiusConstraint2"},
    {0, 18, 5, "radiusConstraint3"},
    {0, 13, 5, "radiusConstraint4"},
    {0, 9, 4, "radiusConstraint5"},
    {0, 4, 5, "radiusConstraint6"},
    {0, 0, 4, "radiusConstraint13"},
    {1, 27, 5, "radiusConstraint7"},
    {1, 22, 5, "radiusConstraint8"},
    {1, 17, 5, "radiusConstraint9"},
    {1, 11, 6, "radiusConstraint10"},
    {1, 6, 5, "radiusConstraint11"},
    {1, 1, 5, "radiusConstraint12"},
};

}  // namespace

// aStarData2D_Serialise(stream, data): the common header, then every node as a loop. The node stride is the 2D one
// built in, not the header's. Returns 1.
int32_t aStarData2D_Serialise(serialise::serialiseStream_s* stream, aStarData2D_s* data) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarData2D_s));
  RWStructure(stream, &data->data, "__data", kTypeIdData, 1, aStarData_Serialise);
  if (data->data.nodes == nullptr) {
    return 1;
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (int32_t i = 0; i < data->data.numberOfNodes; ++i) {
    auto* const node = reinterpret_cast<aStarNodeData2D_s*>(data->data.nodes.get()) + i;
    RWStructure(stream, node, "nodes", kTypeIdNodeData2D, 1, aStarNodeData2D_Serialise);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  return 1;
}
DETIP_NATIVE(sub_821D3948, aStarData2D_Serialise);

// aStarNodeData2D_Serialise(stream, node): the common node data, then the thirteen radius constraints. Returns 1.
int32_t aStarNodeData2D_Serialise(serialise::serialiseStream_s* stream, aStarNodeData2D_s* node) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(aStarNodeData2D_s));
  RWStructure(stream, &node->nodeData, "__nodeData", kTypeIdNodeData, 1, aStarNodeData_Serialise);
  for (const aStarRadiusConstraint2D_s& constraint : kRadiusConstraints2D) {
    uint32_t* const word = constraint.word == 0 ? &node->radiusConstraints1To13 : &node->radiusConstraints7To12;
    SerialiseBits(stream, word, constraint.shift, constraint.width, constraint.name);
  }
  return 1;
}
DETIP_NATIVE(sub_821D3AB8, aStarNodeData2D_Serialise);

}  // namespace detip::native::astar
