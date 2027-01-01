#include "render/terrain/ground_surfaces_frame.h"

#include <algorithm>
#include <bit>
#include <span>

#include "render/render_log.h"

namespace detip::native::render::terrain {

namespace {

// The layers the pictures' array starts with; it doubles when it is full.
constexpr uint32_t kFirstLayers = 4;

// The texels of a row of the looks' texture (shaders/render_terrain_surfaces.hlsli).
constexpr uint32_t kLookTexels = 2;
static_assert(sizeof(GroundLook) == kLookTexels * 4 * sizeof(float));

}  // namespace

bool GroundSurfaceTextures::Prepare(const frame::FrameContext& context, const GroundSurfaces& surfaces, Views* views) {
  if (device_ != context.device) {
    *this = {};
    device_ = context.device;
  }
  if (!looks_ || !pictures_ || looks_serial_ < surfaces.looks_serial) {
    if (!PrepareLooks(context, surfaces) || !PreparePictures(context, surfaces)) {
      return false;
    }
    looks_serial_ = surfaces.looks_serial;
  }
  *views = {PrepareMaps(context, surfaces), looks_.get(), pictures_.get()};
  return views->maps != nullptr;
}

const rhi::Texture* GroundSurfaceTextures::PrepareMaps(const frame::FrameContext& context, const GroundSurfaces& surfaces) {
  const auto held = std::ranges::find_if(maps_, [&](const Maps& maps) { return maps.texture && maps.serial == surfaces.maps_serial; });
  Maps& maps = held != maps_.end() ? *held : maps_[0].used_frame == context.frame ? maps_[1] : maps_[0];
  if (held == maps_.end()) {
    if (!maps.texture) {
      maps.texture = device_->CreateTexture({.type = rhi::TextureType::k2DArray, .width = kGridVertices, .height = kGridVertices, .depth_or_layers = 1 + GroundSurfaces::kTintCount, .name = "ground surface maps"});
      if (!maps.texture) {
        return nullptr;
      }
    }
    context.commands->UploadTexture({maps.texture.get(), 0}, surfaces.ids);
    for (uint32_t tint = 0; tint < GroundSurfaces::kTintCount; ++tint) {
      context.commands->UploadTexture({maps.texture.get(), 1 + tint}, surfaces.tints[tint]);
    }
    maps.serial = surfaces.maps_serial;
  }
  maps.used_frame = context.frame;
  return maps.texture.get();
}

bool GroundSurfaceTextures::PrepareLooks(const frame::FrameContext& context, const GroundSurfaces& surfaces) {
  if (!looks_) {
    looks_ = device_->CreateTexture({.format = rhi::Format::kRGBA32Float, .width = kLookTexels, .height = GroundSurfaces::kMostLooks, .name = "ground surface looks"});
    if (!looks_) {
      return false;
    }
  }
  std::array<GroundLook, GroundSurfaces::kMostLooks> rows{};
  std::copy_n(surfaces.looks.begin(), std::min(surfaces.looks.size(), rows.size()), rows.begin());
  context.commands->UploadTexture({looks_.get()}, rhi::BytesOf(rows));
  return true;
}

bool GroundSurfaceTextures::PreparePictures(const frame::FrameContext& context, const GroundSurfaces& surfaces) {
  const auto read = std::ranges::find_if(surfaces.pictures, [](const auto& picture) { return picture != nullptr; });
  const uint32_t side = read != surfaces.pictures.end() ? (*read)->side : 1;
  const uint32_t needed = std::max(static_cast<uint32_t>(surfaces.pictures.size()), kFirstLayers);
  if (!pictures_ || pictures_->desc.width != side || pictures_->layers() < needed) {
    // The array before stays with the frames that read it; this one takes every picture again.
    const uint32_t layers = std::bit_ceil(needed);
    pictures_ = device_->CreateTexture({.type = rhi::TextureType::k2DArray, .width = side, .height = side, .depth_or_layers = layers, .levels = static_cast<uint32_t>(std::bit_width(side)), .name = "ground surface pictures"});
    uploaded_.assign(layers, nullptr);
    if (!pictures_) {
      LogError("terrain: the device refused {} ground pictures of {} by {}", layers, side, side);
      return false;
    }
  }
  for (uint32_t layer = 0; layer < surfaces.pictures.size(); ++layer) {
    const std::shared_ptr<const GroundPicture>& picture = surfaces.pictures[layer];
    if (picture == nullptr || uploaded_[layer] == picture) {
      continue;
    }
    for (uint32_t level = 0; level < picture->levels.size(); ++level) {
      context.commands->UploadTexture({pictures_.get(), layer, level}, picture->levels[level]);
    }
    uploaded_[layer] = picture;
  }
  return true;
}

}  // namespace detip::native::render::terrain
