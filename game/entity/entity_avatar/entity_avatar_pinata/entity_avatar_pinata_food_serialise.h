#pragma once

// entity_avatar_pinata_food_serialise, native: the food source member the produce avatars (the plants, buds, eggs,
// flower heads, fruit, produce, seeds and vegetables) serialise inline. A read stream (or its stub) finds the member's
// node and, when it is there, makes the food source anew: a block of the scene's food source list cleared, its owner
// the list, its partition entry set up and filed in the food list, and the read begun on it; any other stream writes
// the food source the avatar has, when it has one. Then the food source's own serialiser and the end of the
// structure, whose results the original ignores.

#include <cstdint>

#include "game/ds/ds_pagelist.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_misc.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_pinata_foodsource_types.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_types.h"

namespace detip::native::entity::food_serialise {

// The structure type of a food source (-26530).
inline constexpr uint32_t kNodeFoodSource = 0xFFFF985Eu;

// The food source at `field` of an avatar, made in the scene's food sources `sources` when read.
inline void SerialiseFoodSource(serialise::serialiseStream_s* stream, Ptr<scene::scenePinataFoodSource_s>* field, scene::scenePinataFoodSourceWorkspace_s* sources, const char* name) {
  const uint32_t type = stream->streamType;
  scene::scenePinataFoodSource_s* source = nullptr;
  if (type == serialise::kStreamRead || type == serialise::kStreamReadStub) {
    serialise::serialiseTreeNode_s* node = serialise::serialiseStreamReadFindStructureNodeX(stream, kNodeFoodSource, name, 1u);
    if (node == nullptr) {
      return;
    }
    source = static_cast<scene::scenePinataFoodSource_s*>(ds::dsPageListInsert(&sources->list));
    gl::glMemClear1(source, 0, scene::scenePinataFoodSourceSize());
    source->manager = sources;
    scene::scenePartitionInstInitialise(&source->partition, source);
    source->partition.listMask |= scene::kFoodSourceListMask;
    serialise::serialiseStreamReadBeginStructureX2(stream, node, source, name, kNodeFoodSource);
    *field = source;
  } else {
    source = field->get();
    if (source == nullptr) {
      return;
    }
    serialise::serialiseStreamWriteBeginStructureX(stream, source, name, kNodeFoodSource, 1u);
  }
  scene::scenePinataFoodSource_Serialise(stream, source);
  serialise::serialiseStreamRW_EndStructureX2(stream);
}

}  // namespace detip::native::entity::food_serialise
