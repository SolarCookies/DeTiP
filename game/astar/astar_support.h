#pragma once

// astar, native: what the path finder's files share beyond its types: the node lookup every function inlines, the bit
// fields of a node, the distance the vector code measures, and the serialise steps the _Serialise functions repeat.

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "game/astar/astar_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::astar {

// aStarDataGetNode, inlined everywhere: node `index` (signed, so the -1 some callers can reach lands before the first
// node, as the guest's address arithmetic does).
template <typename T = aStarNodeData_s>
T* Node(const aStarData_s* data, int32_t index) {
  return reinterpret_cast<T*>(data->nodes.get() + static_cast<std::ptrdiff_t>(index) * static_cast<std::ptrdiff_t>(data->nodeStride));
}

// The search state of node `index`.
inline aStarNodeInst_s* NodeInst(const aStarInst_s* inst, int32_t index) {
  return inst->nodeInstances.get() + index;
}

// A bit field of `width` bits at `shift`.
inline uint32_t GetBits(uint32_t word, uint32_t shift, uint32_t width) {
  return (word >> shift) & ((1u << width) - 1u);
}

inline uint32_t InsertBits(uint32_t word, uint32_t shift, uint32_t width, uint32_t value) {
  const uint32_t mask = ((1u << width) - 1u) << shift;
  return (word & ~mask) | ((value << shift) & mask);
}

template <typename Word>
void SetBits(Word& word, uint32_t shift, uint32_t width, uint32_t value) {
  word = static_cast<Word>(InsertBits(word, shift, width, value));
}

inline uint32_t SolidCount(const aStarNodeData_s* node) {
  return GetBits(node->flags, kNodeSolidCountShift, 4);
}

inline uint32_t OccupancyCount(const aStarNodeData_s* node) {
  return GetBits(node->flags, kNodeOccupancyCountShift, 5);
}

// The surface a node counts as: its override when it has one.
inline uint8_t SurfaceOf(const aStarNodeData_s* node) {
  return node->overrideSurface != 0 ? node->overrideSurface : node->surface;
}

// Whether a surface table bit array has the bit of a surface pair.
inline bool TransitionBit(const ds::dsBitArray_s* mask, uint32_t pair) {
  return (mask->base[pair >> 3] & (1u << (pair & 7u))) != 0;
}

// The structure type ids the path finder's _Serialise functions pass to serialiseStreamRW_BeginStructureX.
inline constexpr uint32_t kTypeIdData = 13001;          // aStarData_s
inline constexpr uint32_t kTypeIdNodeData = 13005;      // aStarNodeData_s
inline constexpr uint32_t kTypeIdNodeData2D = 13006;    // aStarNodeData2D_s
inline constexpr uint32_t kTypeIdSurfaceTable = 13011;  // aStarSurfaceTable_s

// serialiseStreamRW_BitsX on a bit field: the field's value goes in, the value that comes back is stored.
template <typename Word>
void SerialiseBits(serialise::serialiseStream_s* stream, Word* word, uint32_t shift, uint32_t width, const char* name) {
  const uint32_t value = serialise::serialiseStreamRW_BitsX(stream, GetBits(*word, shift, width), width, name);
  SetBits(*word, shift, width, value);
}

}  // namespace detip::native::astar
