// db_texture, native: texture assets: animated frames and binding them, and (placed here by link order) the membrane
// stream sizes and bounds of a scene graph and the banjo cubes' primitive collection.

#include "game/db/db.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <iterator>

#include "core/native.h"
#include "game/db/db_pending.h"
#include "game/db/db_support.h"
#include "game/ds/ds_list.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/render/render_device.h"
#include "render/textures/render_textures.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::db {

namespace {

// The sampler mask of a stage: the top bit shifted right by stage + 32 (srd: 0 from 64 on).
uint64_t SamplerMask(uint32_t stage) {
  const uint64_t shift = static_cast<uint64_t>(static_cast<uint32_t>(stage + 32)) & 0x7F;
  return shift >= 64 ? 0 : (UINT64_C(1) << 63) >> shift;
}

// The membrane units of a scene graph.
const scenegraph::dbScenegraphMembraneUnit_s* MembraneUnits(const scenegraph::dbScenegraph_s* object) {
  return object->membraneUnitList.get();
}

}  // namespace

// meGetStreamDataSize(object, index): the bytes of membrane unit `index`'s fixed joint list as the guest lays it out (its
// save block): 32 a fixed joint and 8 each of its weights. Every joint is fixed for the types other than 0 and 4
// (proposed name).
uint32_t meGetStreamDataSize(const scenegraph::dbScenegraph_s* object, int32_t index) {
  const scenegraph::dbScenegraphMembraneUnit_s& unit = MembraneUnits(object)[index];
  const int32_t count = static_cast<int32_t>(unit.jointCount);
  uint32_t size = 0;
  if (count <= 0) {
    return size;
  }
  const scenegraph::dbScenegraphMembraneJoint_s* joint = unit.joints;
  for (int32_t i = 0; i < count; ++i, ++joint) {
    if (joint->fixed == 0) {
      const int32_t type = unit.type;
      if (type == 0 || type == 4) {
        continue;
      }
    }
    size += (static_cast<uint32_t>(joint->weightCount) + 4) * 8;
  }
  return size;
}
DETIP_NATIVE(sub_821FC000, meGetStreamDataSize);

// dbTextureGetCurrentFrameHeader(texture): the frame to show: an animated texture takes the frame it was asked for, or
// the frame at the game clock, and the request is cleared. On the guest the frame's D3D header; natively the
// renderer's texture and the frame.
render::TextureRef dbTextureGetCurrentFrameHeader(dbTexture_s* texture) {
  if (texture->numFrames > 1) {
    if (texture->requiredFrame == kNoFrameRequired) {
      texture->requiredFrame = dbTextureGetFrameAtTime(texture, app::appGetGameSeconds());
    }
    texture->currentFrameLoaded = texture->requiredFrame;
  }
  const uint32_t frame = texture->currentFrameLoaded;
  texture->requiredFrame = kNoFrameRequired;
  render::TextureRef ref;
  ref.texture = texture->renderTexture;
  ref.frame = static_cast<uint16_t>(frame);
  return ref;
}
DETIP_NATIVE(sub_821FC728, dbTextureGetCurrentFrameHeader);

// dbTextureSetTextureFrame(texture, sampler, frame, device): frame (wrapped to the frame count) bound to the sampler.
// The division traps of the original cannot fire for a byte count above 0.
void dbTextureSetTextureFrame(const dbTexture_s* texture, uint32_t sampler, int32_t frame, gpu::D3DDevice* device) {
  const int32_t count = texture->numFrames;
  int32_t wrapped = 0;
  if (count != 0) {
    wrapped = static_cast<int32_t>(static_cast<uint32_t>(frame) - static_cast<uint32_t>(frame / count) * static_cast<uint32_t>(count));
  }
  const uint32_t shift = (sampler + 32) & 0xFF;
  const uint64_t mask = (shift & 0x40) != 0 ? 0 : (UINT64_C(0x8000000000000000) >> (shift & 0x7F));
  render::renderDeviceSetTexture(device, sampler, texture->renderTexture, static_cast<uint32_t>(wrapped), mask);
}
DETIP_NATIVE(sub_821FC798, dbTextureSetTextureFrame);

// dbTextureGetFrameAtTime(texture, time): the frame of an animated texture at time, wrapped to its frame count; 0 for
// a texture without a frame rate. A texture with a frame rate and no frames stops the program, as the guest's division
// trap does.
uint8_t dbTextureGetFrameAtTime(const dbTexture_s* texture, float time) {
  const float framesPerSecond = static_cast<float>(texture->framesPerSecond);
  if (framesPerSecond == 0.0f) {
    return 0;
  }
  const float frames = framesPerSecond * time;
  const uint32_t count = texture->numFrames;
  if (count == 0) {
    std::abort();
  }
  const uint32_t frame = static_cast<uint32_t>(fpu::ConvertToInt64TowardZero(frames));
  const uint32_t laps = frame / count;
  return static_cast<uint8_t>(frame - laps * count);
}
DETIP_NATIVE(sub_821FC800, dbTextureGetFrameAtTime);

// dbTextureRelocateFrames(trihit, offset) (IDA's name; it is the banjo cubes' relocate callback, column 0 of the tri hit
// function table's type 1 row): the primitive pointers of the cube arrays moved by offset, those that are set.
void dbTextureRelocateFrames(dbTriHitBanjoCubes_s* trihit, ptrdiff_t offset) {
  for (uint32_t i = 0; i < trihit->numArrays; ++i) {
    Ptr<dbTriHitPrim_s>& prims = trihit->arrays[i].prims;
    if (prims != nullptr) {
      RelocateBy(prims, offset);
    }
  }
}
DETIP_NATIVE(sub_821FC858, dbTextureRelocateFrames);

// dbScenegraphGetMembraneBoundingBox(object, stream, unused, min, max): the bounding box of the rest positions of
// membrane unit `stream`'s joints; zero for a unit without any.
void dbScenegraphGetMembraneBoundingBox(const scenegraph::dbScenegraph_s* object, uint32_t stream, [[maybe_unused]] uint32_t unused, mlVec* min, mlVec* max) {
  const scenegraph::dbScenegraphMembraneUnit_s& entry = MembraneUnits(object)[stream];
  *min = entry.jointCount == 0 ? mlVec{} : entry.joints[0].position;
  *max = *min;
  for (int32_t i = 1; i < static_cast<int32_t>(entry.jointCount); ++i) {
    *min = Min(*min, entry.joints[i].position);
    *max = Max(*max, entry.joints[i].position);
  }
}
DETIP_NATIVE(sub_821FBEF0, dbScenegraphGetMembraneBoundingBox);

// dbTriHitBanjoCubesCollectPrims(object, unused, vertices, triangles): every primitive of the cube arrays collected for
// the hit test: its three corner indices appended to the list held through `vertices` (4 byte blocks), its address to
// the list held through `triangles` (blocks of a Ptr, which the caller sizes the list for). Returns what the original
// leaves in r3: the last list touched, else the object.
void* dbTriHitBanjoCubesCollectPrims(const dbTriHitBanjoCubes_s* object, [[maybe_unused]] uint32_t unused, Ptr<ds::dsList_s>* vertices, Ptr<ds::dsList_s>* triangles) {
  void* last = const_cast<dbTriHitBanjoCubes_s*>(object);
  for (uint32_t i = 0; i < object->numArrays; ++i) {
    const dbTriHitPrimArray_s& array = object->arrays[i];
    const uint32_t count = array.count;
    if (count == 0) {
      continue;
    }
    const dbTriHitPrim_s* first = array.prims;
    const dbTriHitPrim_s* end = first + count;
    for (const dbTriHitPrim_s* prim = first; prim < end; ++prim) {
      for (uint32_t corner = 0; corner < 3; ++corner) {
        void* block = ds::dsListInsert(vertices);
        std::memcpy(block, &prim->corner[corner], sizeof(uint32_t));
        last = vertices->get();
      }
      void* block = ds::dsListInsert(triangles);
      const Ptr<const dbTriHitPrim_s> address = prim;
      std::memcpy(block, &address, sizeof(address));
      last = triangles->get();
    }
  }
  return last;
}
DETIP_NATIVE(sub_821FC8A0, dbTriHitBanjoCubesCollectPrims);

namespace {

// The frame asked for resolved at `time` when none is, and made the frame to bind, for an animated texture.
void ResolveRequiredFrame(dbTexture_s* texture, float time) {
  if (texture->requiredFrame == kNoFrameRequired) {
    texture->requiredFrame = dbTextureGetFrameAtTime(texture, time);
  }
  texture->currentFrameLoaded = texture->requiredFrame;
}

// The frame to bind clamped to the last frame (-1, so 255, for a texture without frames).
void ClampFrame(dbTexture_s* texture, uint32_t count) {
  const int32_t last = static_cast<int32_t>(count) - 1;
  int32_t frame = static_cast<int32_t>(texture->currentFrameLoaded);
  if (frame < 0) {
    frame = 0;
  } else if (frame > last) {
    frame = last;
  }
  texture->currentFrameLoaded = static_cast<uint8_t>(frame);
}

// The texture's frame to bind set on the stage, and the frame asked for cleared.
void BindFrame(gpu::D3DDevice* device, dbTexture_s* texture, uint32_t stage) {
  const uint32_t frame = texture->currentFrameLoaded;
  texture->requiredFrame = kNoFrameRequired;
  render::renderDeviceSetTexture(device, stage, texture->renderTexture, frame, SamplerMask(stage));
}

}  // namespace

// dbTextureReleaseDbTexture(texture): its physical data freed and the texture cleared, and freed unless it lives
// inside another allocation.
void dbTextureReleaseDbTexture(dbTexture_s* texture) {
  void* data = texture->imageDataStart;
  if (data != nullptr) {
    gl::glMemPhysicalFree(data);
  }
  const bool embedded = (texture->flags & kTextureFlagEmbedded) != 0;
  gl::glMemClear1(texture, 0, sizeof(dbTexture_s));
  if (embedded) {
    return;
  }
  gl::glMemFree(texture);
}
DETIP_NATIVE(sub_821FC288, dbTextureReleaseDbTexture);

namespace {

// dbTextureFormatLookupTable (0x82BF4F38): the D3D format of each db texture format, none for format 0.
constexpr uint32_t kFormatLookup[] = {0xFFFFFFFFu, 0x1A200152u, 0x1A200153u, 0x1A200154u, 0x18280186u, 0x28280186u, 0x18280086u, 0x28280086u, 0x28000102u, 0x0800014Au, 0x28280144u, 0x1828014Fu, 0x1A200171u, 0x1A20017Au, 0x2D20014Au, 0x1A20000Bu};

}  // namespace

uint32_t dbTextureFormatLookup(uint32_t format) {
  return format < std::size(kFormatLookup) ? kFormatLookup[format] : kFormatLookup[0];
}

// dbTextureCreateDbTextureFromExistingD3DTexture(d3dTexture, texture): a texture the game made itself (a pinata label,
// a save game's picture) wrapped as a db texture: in `texture` when given (then marked as living inside its owner, so
// its release does not free it), else in a new one. One 2D frame, marked made (0x80). On the console its size, format
// and mip levels came from the D3D texture's description (XGGetTextureDesc, the format found in the game's format
// table). Natively the textures the game makes are render textures (CreateGameTexture), A8R8G8B8 of one level, which
// the device describes; another texture keeps them zero.
dbTexture_s* dbTextureCreateDbTextureFromExistingD3DTexture(render::TextureId d3dTexture, dbTexture_s* texture) {
  constexpr uint8_t kTextureFlagMade = 0x80;
  constexpr uint32_t kFormatA8R8G8B8 = 4;  // dbTextureFormatLookupTable's entry of D3DFMT_A8R8G8B8 (0x18280186)
  dbTexture_s* const wrapped = texture != nullptr ? texture : static_cast<dbTexture_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(dbTexture_s))));
  gl::glMemClear1(wrapped, 0, sizeof(dbTexture_s));
  render::RenderTextureDesc desc;
  if (render::renderDeviceDescribeRenderTexture(d3dTexture, &desc)) {
    wrapped->format = kFormatA8R8G8B8;
    wrapped->width = static_cast<uint16_t>(desc.width);
    wrapped->height = static_cast<uint16_t>(desc.height);
    wrapped->maxLOD = 1;
  }
  wrapped->renderTexture = d3dTexture;
  wrapped->type = kTextureType2D;
  wrapped->numFrames = 1;
  wrapped->flags = texture != nullptr ? kTextureFlagMade | kTextureFlagEmbedded : kTextureFlagMade;
  return wrapped;
}
DETIP_NATIVE(sub_821FC070, dbTextureCreateDbTextureFromExistingD3DTexture);

namespace {

// The camera frame's texels (dbTextureCreateDbTexture640x480): 640 by 480 of the console's packed 4:2:2 YUV format
// (0x1A20000B, two bytes a texel, linear), whose rows the header lays out without padding.
constexpr uint16_t kCameraFrameWidth = 640;
constexpr uint16_t kCameraFrameHeight = 480;
constexpr uint32_t kCameraFrameD3DFormat = 0x1A20000Bu;
constexpr uint32_t kCameraFramePitch = kCameraFrameWidth * 2u;

}  // namespace

// dbTextureCreateDbTexture640x480() (sub_821FC160): a texture for one Vision camera frame, made by VisionGlobal for each
// of its five frame buffers: 640 by 480 of the camera's YUV format (its index in the format table), one level, marked
// made (0x80), and its texels in physical memory the game frees with it. On the console a D3D header was set over the
// texels so the camera's feed could be drawn; natively the texels are only ever read by the card reader on the CPU
// (dbTextureLockTexels), so there is no renderer texture.
dbTexture_s* dbTextureCreateDbTexture640x480() {
  constexpr uint8_t kTextureFlagMade = 0x80;
  auto* const texture = static_cast<dbTexture_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(dbTexture_s))));
  gl::glMemClear1(texture, 0, sizeof(dbTexture_s));
  uint32_t format = 0;
  for (uint32_t index = 0; index < std::size(kFormatLookup); ++index) {
    if (kFormatLookup[index] == kCameraFrameD3DFormat) {
      format = index;
      break;
    }
  }
  texture->format = format;
  texture->type = kTextureType2D;
  texture->width = kCameraFrameWidth;
  texture->flags = static_cast<uint8_t>(texture->flags | kTextureFlagMade);
  texture->height = kCameraFrameHeight;
  texture->maxLOD = 1;
  texture->sizeOfOneFrame = kCameraFramePitch * kCameraFrameHeight;
  texture->imageDataStart = gl::mePhysicalAlloc(texture->sizeOfOneFrame);
  return texture;
}
DETIP_NATIVE(sub_821FC160, dbTextureCreateDbTexture640x480);

// D3D__LockSurface(header, 0, 0, 0, 0, &pitch, &bits, ...) (sub_8265B6E0) over a texture whose texels the game
// allocated itself (a camera frame): the texels' first byte and the row pitch. Natively those texels are plain memory,
// so the lock hands them out as they are.
void dbTextureLockTexels(dbTexture_s* texture, uint32_t* pitch, uint8_t** texels) {
  *pitch = texture->height != 0 ? texture->sizeOfOneFrame / texture->height : 0;
  *texels = static_cast<uint8_t*>(texture->imageDataStart.get());
}

// D3D_UnlockResource(header, start, end) (sub_8265CB48) over the same texels: on the console the CPU's cache over them
// was flushed for the GPU. Natively nothing reads them but the CPU, so there is nothing to do.
void dbTextureUnlockTexels(dbTexture_s*) {
}

// dbTextureInitTexture(texture): a texture asset made ready to draw after its load (the texture type's init in the
// Types table): no frame loaded yet, the user flag cleared, frame 0 asked for when it has one frame and none (255) for a
// flipbook. Then, when it has texels, a D3D header made over each frame's texels by its type (XGSetTextureHeader,
// XGSetCubeTextureHeader, each frame sizeOfOneFrame on), or for an array texture one header over every slice, which then
// counts as one frame. Not decompiled in stage 1; converted from the IDB.
//
// Natively the texels are the renderer's texture of the installed DDS, which the texture loader found and asked to be
// uploaded (assets/loaders/texture.cpp): the record's renderTexture stands for the headers, and having one is having
// texels. Only the array's frame count is left to set; its slices are textures of their own in the renderer
// (docs/native_renderer.md 9), so frame 0 is the first slice.
void dbTextureInitTexture(dbTexture_s* texture) {
  const uint32_t numFrames = texture->numFrames;
  texture->currentFrameLoaded = 0;
  texture->userDefined = 0;
  texture->requiredFrame = numFrames <= 1 ? 0 : kNoFrameRequired;
  if (!texture->renderTexture) {
    return;
  }
  if (texture->type == kTextureTypeArray) {
    texture->numFrames = 1;
  }
}
DETIP_NATIVE(sub_821FC308, dbTextureInitTexture);

// dbTextureSetTextureAnimated(texture, stage): the texture bound on the stage, an animated one at the game clock's
// frame unless one was asked for.
void dbTextureSetTextureAnimated(dbTexture_s* texture, uint32_t stage) {
  if (texture->numFrames > 1) {
    ResolveRequiredFrame(texture, app::appGetGameSeconds());
  }
  BindFrame(render::renderGetDevice(), texture, stage);
}
DETIP_NATIVE(sub_821FC518, dbTextureSetTextureAnimated);

// dbTextureSetTextureNow(texture, stage, device): as dbTextureSetTextureAnimated on the device given, the frame
// clamped to the texture's frames.
void dbTextureSetTextureNow(dbTexture_s* texture, uint32_t stage, gpu::D3DDevice* device) {
  const uint32_t count = texture->numFrames;
  if (count > 1) {
    ResolveRequiredFrame(texture, app::appGetGameSeconds());
  }
  ClampFrame(texture, count);
  BindFrame(device, texture, stage);
}
DETIP_NATIVE(sub_821FC5A8, dbTextureSetTextureNow);

// dbTextureSetTextureAtTime(texture, stage, unused, device, time): the texture bound on the stage at the frame of the
// time given (frame 0 when it is not animated). The guest's D3DDevice_SetTexture builds the entry it queues for the
// texture it replaces from an uninitialised word of its frame; that bookkeeping is the renderer's here.
void dbTextureSetTextureAtTime(dbTexture_s* texture, uint32_t stage, [[maybe_unused]] uint32_t unused, gpu::D3DDevice* device, float time) {
  const uint32_t count = texture->numFrames;
  if (count > 1) {
    if (texture->requiredFrame == kNoFrameRequired) {
      texture->requiredFrame = dbTextureGetFrameAtTime(texture, time);
    }
    texture->currentFrameLoaded = texture->requiredFrame;
    ClampFrame(texture, count);
  } else {
    texture->currentFrameLoaded = 0;
  }
  BindFrame(device, texture, stage);
}
DETIP_NATIVE(sub_821FC670, dbTextureSetTextureAtTime);

// A texture's frame count, which the effects read inline (native only, unmarked).
uint8_t dbTextureGetFrameCount(const dbTexture_s* texture) {
  return texture->numFrames;
}

}  // namespace detip::native::db
