// gl_model_texoverride, native: textures swapped into a model's texture mappings by name, optionally animated.

#include <cstring>

#include "core/native.h"
#include "game/db/db.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_model.h"
#include "game/scenegraph/scenegraph.h"
#include "game/serialise/serialise.h"

#pragma clang fp contract(off)

namespace detip::native::gl {

namespace {

constexpr int32_t kUnresolved = -1;   // glModelTexOverride_s::index before the mapping is found

int32_t TextureMappingIndex(const glModelTexOverride_s* texOverride) {
  return scenegraph::scenegraphInstGetTextureMappingIndex(&texOverride->draw->sgInst, texOverride->name);
}

// The texture mapping texOverride replaces, in its model's mapping table.
scenegraph::scenegraphInstTextureTable_s* Mapping(const glModelTexOverride_s* texOverride) {
  return &texOverride->draw->sgInst.textureTable[texOverride->index];
}

// strncpy_s(dest, size, source, count) with count below size, as the original calls it: at most count characters,
// always terminated.
void CopyName(char* dest, const char* source, uint32_t count) {
  uint32_t i = 0;
  for (; i < count && source[i] != '\0'; ++i) {
    dest[i] = source[i];
  }
  dest[i] = '\0';
}

}  // namespace

// glModelTexOverrideAlloc(model, name): a new override for the texture mapping of that name, with no texture yet, or
// null when the model has no such mapping.
glModelTexOverride_s* glModelTexOverrideAlloc(model::modelInst_s* model, const char* name) {
  const int32_t index = scenegraph::scenegraphInstGetTextureMappingIndex(&model->sgInst, name);
  if (index <= -1) {
    return nullptr;
  }
  glModelTexOverride_s* const texOverride = static_cast<glModelTexOverride_s*>(glMemAlloc(static_cast<uint32_t>(sizeof(glModelTexOverride_s))));
  texOverride->clock = 0.0f;
  texOverride->texture = nullptr;
  texOverride->index = index;
  texOverride->draw = model;
  texOverride->animMode = kTexOverrideAnimOnce;
  CopyName(texOverride->name, name, static_cast<uint32_t>(sizeof(texOverride->name)) - 1);
  return texOverride;
}
DETIP_NATIVE(sub_822241E0, glModelTexOverrideAlloc);

// glModelTexOverrideUpdate(texOverride, time): advances the override's clock and sets its texture's frame. In the play
// once mode the last frame holds from one second on (a NaN clock too).
void glModelTexOverrideUpdate(glModelTexOverride_s* texOverride, float time) {
  const float clock = time + texOverride->clock;
  texOverride->clock = clock;
  if (texOverride->index == kUnresolved) {
    texOverride->index = TextureMappingIndex(texOverride);
  }
  db::dbTexture_s* const texture = texOverride->texture;
  if (texture == nullptr) {
    return;
  }
  const uint32_t mode = texOverride->animMode;
  int32_t frame;
  if (mode == kTexOverrideAnimOnce) {
    if (clock < 1.0f) {
      frame = db::dbTextureGetFrameAtTime(texture, clock);
    } else {
      frame = texture->numFrames - 1;
    }
  } else if (mode == kTexOverrideAnimTimed) {
    frame = db::dbTextureGetFrameAtTime(texture, clock);
  } else {
    return;
  }
  if (frame == -1 || frame >= texture->numFrames) {
    return;
  }
  texture->requiredFrame = static_cast<uint8_t>(frame);
}
DETIP_NATIVE(sub_82224268, glModelTexOverrideUpdate);

// glModelTexOverrideReplaceTexture(override, texture, animMode): puts texture into the override's mapping from its first
// frame, or with a null texture gives the mapping its own texture back.
void glModelTexOverrideReplaceTexture(glModelTexOverride_s* override, void* texture, uint32_t frame) {
  const int32_t index = override->index;
  override->animMode = frame;
  override->clock = 0.0f;
  override->texture = static_cast<db::dbTexture_s*>(texture);
  if (index == kUnresolved) {
    override->index = TextureMappingIndex(override);
  }
  if (texture != nullptr) {
    db::dbTexture_s* const replacement = override->texture;
    if (replacement->numFrames != 0) {
      replacement->requiredFrame = 0;
    }
    Mapping(override)->currentTexture = override->texture;
  } else {
    scenegraph::scenegraphInstTextureTable_s* const mapping = Mapping(override);
    mapping->currentTexture = mapping->originalTexture;
  }
}
DETIP_NATIVE(sub_82224328, glModelTexOverrideReplaceTexture);

// The override's fields its owners read and write inline (native only, unmarked).
int32_t* glModelTexOverrideGetMappingIndex(glModelTexOverride_s* override) {
  return &override->index;
}

model::modelInst_s* glModelTexOverrideGetModel(glModelTexOverride_s* override) {
  return override->draw;
}

const void* glModelTexOverrideGetTexture(const glModelTexOverride_s* override) {
  return override->texture.get();
}

const char* glModelTexOverrideGetName(glModelTexOverride_s* override) {
  return override->name;
}

void glModelTexOverrideClearTexture(glModelTexOverride_s* override) {
  override->texture = nullptr;
}

// A mapping of the model given back its own texture (its current texture set to its original), as the original does
// inline where an override is undone.
void glModelRestoreMappingTexture(model::modelInst_s* model, int32_t index) {
  scenegraph::scenegraphInstTextureTable_s* const mapping = &model->sgInst.textureTable[index];
  mapping->currentTexture = mapping->originalTexture;
}

void glModelTexOverrideRestore(glModelTexOverride_s* override) {
  override->clock = 0.0f;
  override->texture = nullptr;
  override->animMode = 0;
  if (override->index == -1) {
    override->index = scenegraph::scenegraphInstGetTextureMappingIndex(&override->draw->sgInst, override->name);
  }
  glModelRestoreMappingTexture(override->draw, override->index);
}

// glModelTexOverride_Serialise(stream, toBeSerialised): saves or loads an override: draw, texture (pointers), animMode,
// clock and name. A loaded override resolves its mapping again by name. Returns 1.
int32_t glModelTexOverride_Serialise(serialise::serialiseStream_s* stream, glModelTexOverride_s* toBeSerialised) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(glModelTexOverride_s)));
  const uint32_t mode = stream->streamType;
  RWPointer(stream, &toBeSerialised->draw, "draw");
  toBeSerialised->index = mode == kStreamRead ? kUnresolved : toBeSerialised->index;
  RWPointer(stream, &toBeSerialised->texture, "texture");
  RWInt(stream, &toBeSerialised->animMode, "animMode");
  RWFloat(stream, &toBeSerialised->clock, "clock");
  RWString(stream, toBeSerialised->name, 128, "name");
  return 1;
}
DETIP_NATIVE(sub_822243F8, glModelTexOverride_Serialise);

}  // namespace detip::native::gl
