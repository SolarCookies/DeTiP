#pragma once

// entity scenecontrol pinata show, native: what the competition show and the credits share (the stage 1 files keep the
// show's helpers in the credits' file): the inlined glModelTexOverrideFree and the adapters that hand their functions
// to the callbacks of the game events and the ui.

#include <cstdint>

#include "core/native_ptr.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_show_pending.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_support.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scenegraph/scenegraph.h"
#include "game/scenegraph/scenegraph_types.h"

namespace detip::native::entity::scenecontrol {

// glModelTexOverrideFree, inlined by the show and the credits: the override's clock, texture and animation mode
// cleared, its mapping index looked up when not known yet (-1), the mapping's texture given back its original and the
// override freed.
inline void RestoreAndFreeTexOverride(gl::glModelTexOverride_s* texOverride) {
  texOverride->clock = 0.0f;
  texOverride->texture = nullptr;
  texOverride->animMode = 0;
  if (texOverride->index == -1) {
    texOverride->index = scenegraph::scenegraphInstGetTextureMappingIndex(gl::glModelGetScenegraphInst(texOverride->draw), texOverride->name);
  }
  scenegraph::scenegraphInstTextureTable_s* const mapping = &gl::glModelGetScenegraphInst(texOverride->draw)->textureTable[texOverride->index];
  mapping->currentTexture = mapping->originalTexture;
  gl::glMemFree(texOverride);
}

// A pip line's callback (gameEventSendCharacterFromTablePipCallback's) as the function of an owner type it calls; the
// pip's result and value are not read.
template <auto F>
void PipCallbackOf(void* user, [[maybe_unused]] uint32_t result, [[maybe_unused]] uint32_t value) {
  using T = FunctionTraits<decltype(F)>;
  F(static_cast<typename T::template Arg<0>>(user));
}

// The animal card's close callback as the function of an owner type it calls.
template <auto F>
void CardCallbackOf(void* owner) {
  using T = FunctionTraits<decltype(F)>;
  F(static_cast<typename T::template Arg<0>>(owner));
}

}  // namespace detip::native::entity::scenecontrol
