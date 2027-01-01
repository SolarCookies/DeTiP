// render_photo, native: the camera tool's photo textures and buffers (render_photo.h, docs/native_photos.md).

#include "game/render/render_photo.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include <stb_image.h>
#include <stb_image_write.h>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/render/render_device.h"
#include "platform/platform_log.h"
#include "render/renderer.h"

namespace detip::native::render {

namespace {

// How long a photo's write waits for its resolve to be read back before it gives up (the frame is normally presented a
// frame or two after it was built).
constexpr std::chrono::seconds kResolveTimeout{10};

// The JPEG qualities tried in turn until the file fits; the first is used when any size will do.
constexpr int kJpegQualities[] = {90, 80, 70, 60, 50, 40, 30};

constexpr uint32_t kChannels = 4;  // RGBA8, as the renderer reads targets back and writes render textures

// A picture on the CPU: RGBA8, rows packed.
struct Picture {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> pixels;
};

// A capture's frame as the read back fills it (the whole scene; the photo is cut from it when it is saved, off the
// render thread), shared with the read back's callback so a texture released before the frame is presented is not
// written after it is gone.
struct Capture {
  enum class State : uint8_t { kEmpty, kPending, kReady, kFailed };

  std::mutex mutex;
  std::condition_variable changed;
  State state = State::kEmpty;
  rhi::ReadImage frame;
};

// The part of an image a picture is scaled from.
struct Rect {
  uint32_t x = 0;
  uint32_t y = 0;
  uint32_t width = 0;
  uint32_t height = 0;
};

// The largest 16:9 rectangle in the middle of a width by height image (the console's frame's shape).
Rect MiddleOfPhotoShape(uint32_t width, uint32_t height) {
  Rect rect{0, 0, width, height};
  if (uint64_t(width) * kPhotoHeight > uint64_t(height) * kPhotoWidth) {
    rect.width = static_cast<uint32_t>(uint64_t(height) * kPhotoWidth / kPhotoHeight);
    rect.x = (width - rect.width) / 2;
  } else {
    rect.height = static_cast<uint32_t>(uint64_t(width) * kPhotoHeight / kPhotoWidth);
    rect.y = (height - rect.height) / 2;
  }
  return rect;
}

// `from` (a rectangle of an RGBA8 image whose rows are rowBytes apart) scaled to width by height, opaque: each pixel the
// average of the source pixels it covers when it shrinks, filtered linearly when it grows (D3DX's linear filter does
// both).
Picture Scaled(const uint8_t* pixels, uint32_t rowBytes, const Rect& from, uint32_t width, uint32_t height) {
  Picture out;
  out.width = width;
  out.height = height;
  out.pixels.assign(size_t(width) * height * kChannels, 0xFF);
  if (from.width == 0 || from.height == 0 || width == 0 || height == 0) {
    return out;
  }
  const auto source = [&](uint32_t x, uint32_t y) { return pixels + size_t(from.y + y) * rowBytes + size_t(from.x + x) * kChannels; };
  const bool shrinks = width <= from.width && height <= from.height;
  for (uint32_t y = 0; y < height; ++y) {
    uint8_t* to = out.pixels.data() + size_t(y) * width * kChannels;
    for (uint32_t x = 0; x < width; ++x, to += kChannels) {
      if (shrinks) {
        const uint32_t x0 = x * from.width / width;
        const uint32_t y0 = y * from.height / height;
        const uint32_t x1 = std::max(x0 + 1, (x + 1) * from.width / width);
        const uint32_t y1 = std::max(y0 + 1, (y + 1) * from.height / height);
        uint32_t sum[3] = {};
        for (uint32_t sy = y0; sy < y1; ++sy) {
          for (uint32_t sx = x0; sx < x1; ++sx) {
            const uint8_t* at = source(sx, sy);
            sum[0] += at[0];
            sum[1] += at[1];
            sum[2] += at[2];
          }
        }
        const uint32_t count = (x1 - x0) * (y1 - y0);
        for (uint32_t c = 0; c < 3; ++c) {
          to[c] = static_cast<uint8_t>(sum[c] / count);
        }
        continue;
      }
      // Sample centres mapped onto the source, clamped at its edges.
      const float fx = std::clamp((float(x) + 0.5f) * float(from.width) / float(width) - 0.5f, 0.0f, float(from.width - 1));
      const float fy = std::clamp((float(y) + 0.5f) * float(from.height) / float(height) - 0.5f, 0.0f, float(from.height - 1));
      const uint32_t x0 = static_cast<uint32_t>(fx);
      const uint32_t y0 = static_cast<uint32_t>(fy);
      const uint32_t x1 = std::min(x0 + 1, from.width - 1);
      const uint32_t y1 = std::min(y0 + 1, from.height - 1);
      const float ax = fx - float(x0);
      const float ay = fy - float(y0);
      for (uint32_t c = 0; c < 3; ++c) {
        const float top = float(source(x0, y0)[c]) * (1.0f - ax) + float(source(x1, y0)[c]) * ax;
        const float bottom = float(source(x0, y1)[c]) * (1.0f - ax) + float(source(x1, y1)[c]) * ax;
        to[c] = static_cast<uint8_t>(top * (1.0f - ay) + bottom * ay + 0.5f);
      }
    }
  }
  return out;
}

// A picture decoded from a JPEG, opaque RGBA8; none when it does not decode.
std::optional<Picture> Decoded(const void* data, uint32_t size) {
  int width = 0;
  int height = 0;
  int channels = 0;
  stbi_uc* const pixels = stbi_load_from_memory(static_cast<const stbi_uc*>(data), static_cast<int>(size), &width, &height, &channels, kChannels);
  if (pixels == nullptr || width <= 0 || height <= 0) {
    stbi_image_free(pixels);
    return std::nullopt;
  }
  Picture picture;
  picture.width = static_cast<uint32_t>(width);
  picture.height = static_cast<uint32_t>(height);
  picture.pixels.assign(pixels, pixels + size_t(width) * size_t(height) * kChannels);
  stbi_image_free(pixels);
  return picture;
}

void AppendBytes(void* context, void* data, int size) {
  auto* const bytes = static_cast<std::vector<uint8_t>*>(context);
  const auto* const from = static_cast<const uint8_t*>(data);
  bytes->insert(bytes->end(), from, from + size);
}

}  // namespace

struct renderTexture_s {
  std::shared_ptr<Capture> capture = std::make_shared<Capture>();
};

struct renderBuffer_s {
  std::vector<uint8_t> bytes;  // a JPEG
  TextureId texture;           // or a texture made from one (a render texture the CPU wrote)
};

namespace {

// A picture saved as JPEG at the best quality whose file is at most maxBytes (0: any size); none when even the lowest
// quality is too big.
renderBuffer_s* SavedAsJpeg(const Picture& picture, uint32_t maxBytes) {
  for (const int quality : kJpegQualities) {
    std::vector<uint8_t> bytes;
    if (stbi_write_jpg_to_func(AppendBytes, &bytes, static_cast<int>(picture.width), static_cast<int>(picture.height), kChannels, picture.pixels.data(), quality) == 0) {
      return nullptr;
    }
    if (maxBytes == 0 || bytes.size() <= maxBytes) {
      renderBuffer_s* const buffer = New<renderBuffer_s>();
      buffer->bytes = std::move(bytes);
      return buffer;
    }
  }
  platform::LogWarn("render: a {}x{} photo does not fit in {} bytes even at JPEG quality {}", picture.width, picture.height, maxBytes, kJpegQualities[std::size(kJpegQualities) - 1]);
  return nullptr;
}

}  // namespace

renderTexture_s* renderTextureCreate([[maybe_unused]] uint32_t width, [[maybe_unused]] uint32_t height, [[maybe_unused]] uint32_t depth, [[maybe_unused]] uint32_t levels, [[maybe_unused]] uint32_t usage, [[maybe_unused]] uint32_t format, [[maybe_unused]] uint32_t pool, [[maybe_unused]] uint32_t type) {
  return New<renderTexture_s>();
}
DETIP_NATIVE(sub_8265C168, renderTextureCreate);

void renderTextureRelease(renderTexture_s* texture) {
  Delete(texture);
}

void renderResolveFrameIntoTexture(renderTexture_s* texture) {
  std::shared_ptr<Capture> capture = texture->capture;
  {
    std::lock_guard lock(capture->mutex);
    capture->state = Capture::State::kPending;
  }
  Renderer* const renderer = renderDeviceRenderer();
  if (renderer == nullptr) {
    std::lock_guard lock(capture->mutex);
    capture->state = Capture::State::kFailed;
    capture->changed.notify_all();
    return;
  }
  renderer->ReadScene([capture](std::optional<rhi::ReadImage> image) {
    const bool read = image && image->format == rhi::Format::kRGBA8 && image->width != 0 && image->height != 0;
    std::lock_guard lock(capture->mutex);
    if (read) {
      capture->frame = std::move(*image);
      capture->state = Capture::State::kReady;
    } else {
      capture->state = Capture::State::kFailed;
    }
    capture->changed.notify_all();
  });
}

renderBuffer_s* renderTextureSaveToJpegInMemory(renderTexture_s* texture, uint32_t maxBytes) {
  if (texture == nullptr) {
    return nullptr;
  }
  Capture& capture = *texture->capture;
  std::unique_lock lock(capture.mutex);
  if (!capture.changed.wait_for(lock, kResolveTimeout, [&] { return capture.state != Capture::State::kPending; })) {
    platform::LogWarn("render: a photo's frame was not read back within {} s; the photo is not saved", kResolveTimeout.count());
    return nullptr;
  }
  if (capture.state != Capture::State::kReady) {
    return nullptr;
  }
  const rhi::ReadImage& frame = capture.frame;
  const Picture photo = Scaled(frame.pixels.data(), frame.row_bytes, MiddleOfPhotoShape(frame.width, frame.height), kPhotoWidth, kPhotoHeight);
  return SavedAsJpeg(photo, maxBytes);
}

renderPhotoReader renderTextureGetPhotoReader(renderTexture_s* texture) {
  return [capture = texture->capture]() -> std::optional<renderPhotoPicture_s> {
    std::unique_lock lock(capture->mutex);
    const auto settled = [&] { return capture->state == Capture::State::kReady || capture->state == Capture::State::kFailed; };
    if (!capture->changed.wait_for(lock, kResolveTimeout, settled) || capture->state != Capture::State::kReady) {
      return std::nullopt;
    }
    const rhi::ReadImage& frame = capture->frame;
    const Rect part = MiddleOfPhotoShape(frame.width, frame.height);
    renderPhotoPicture_s picture{part.width, part.height, {}};
    picture.rgb.reserve(size_t(part.width) * part.height * 3);
    for (uint32_t y = 0; y < part.height; ++y) {
      const uint8_t* from = frame.pixels.data() + size_t(part.y + y) * frame.row_bytes + size_t(part.x) * kChannels;
      for (uint32_t x = 0; x < part.width; ++x, from += kChannels) {
        picture.rgb.insert(picture.rgb.end(), from, from + 3);
      }
    }
    return picture;
  };
}

renderBuffer_s* renderJpegResizedInMemory(const renderBuffer_s* jpeg, uint32_t width, uint32_t height, uint32_t maxBytes) {
  if (jpeg == nullptr || jpeg->bytes.empty() || width == 0 || height == 0) {
    return nullptr;
  }
  const std::optional<Picture> decoded = Decoded(jpeg->bytes.data(), static_cast<uint32_t>(jpeg->bytes.size()));
  if (!decoded) {
    return nullptr;
  }
  const Picture picture = Scaled(decoded->pixels.data(), decoded->width * kChannels, Rect{0, 0, decoded->width, decoded->height}, width, height);
  return SavedAsJpeg(picture, maxBytes);
}

std::vector<uint8_t> renderPictureToJpeg(std::span<const uint8_t> pixels, uint32_t channels, uint32_t fromWidth, uint32_t fromHeight, uint32_t width, uint32_t height, uint32_t maxBytes) {
  const size_t count = size_t(fromWidth) * fromHeight;
  if (count == 0 || channels == 0 || pixels.size() != count * channels) {
    return {};
  }
  std::vector<uint8_t> rgba(count * kChannels, 0xFF);
  for (size_t i = 0; i < count; ++i) {
    for (uint32_t c = 0; c < 3; ++c) {
      rgba[i * kChannels + c] = pixels[i * channels + (channels >= 3 ? c : 0)];
    }
  }
  renderBuffer_s* const jpeg = SavedAsJpeg(Scaled(rgba.data(), fromWidth * kChannels, MiddleOfPhotoShape(fromWidth, fromHeight), width, height), maxBytes);
  std::vector<uint8_t> bytes = jpeg != nullptr ? std::move(jpeg->bytes) : std::vector<uint8_t>();
  renderBufferRelease(jpeg);
  return bytes;
}

void* renderBufferGetPointer(renderBuffer_s* buffer) {
  return buffer->bytes.data();
}

uint32_t renderBufferGetSize(renderBuffer_s* buffer) {
  return static_cast<uint32_t>(buffer->bytes.size());
}

void renderBufferRelease(renderBuffer_s* buffer) {
  if (buffer == nullptr) {
    return;
  }
  if (buffer->texture) {
    if (Renderer* const renderer = renderDeviceRenderer(); renderer != nullptr) {
      renderer->ReleaseRenderTexture(buffer->texture);
    }
  }
  Delete(buffer);
}

TextureId renderBufferGetTexture(renderBuffer_s* buffer) {
  return buffer != nullptr ? buffer->texture : TextureId{};
}

TextureId renderBufferGetTextureId(const renderBuffer_s* buffer) {
  return buffer != nullptr ? buffer->texture : TextureId{};
}

int32_t textureCreateFromJpegInMemory(const void* data, uint32_t size, uint32_t width, uint32_t height, renderBuffer_s** texture) {
  constexpr int32_t kFail = static_cast<int32_t>(0x80004005u);  // E_FAIL
  *texture = nullptr;
  Renderer* const renderer = renderDeviceRenderer();
  if (renderer == nullptr || data == nullptr || size == 0 || width == 0 || height == 0) {
    return kFail;
  }
  const std::optional<Picture> decoded = Decoded(data, size);
  if (!decoded) {
    return kFail;
  }
  Picture picture = Scaled(decoded->pixels.data(), decoded->width * kChannels, Rect{0, 0, decoded->width, decoded->height}, width, height);
  const TextureId id = renderer->CreateRenderTexture({width, height, false});
  if (!id) {
    return kFail;
  }
  renderer->WriteRenderTexture(id, std::move(picture.pixels));
  renderBuffer_s* const made = New<renderBuffer_s>();
  made->texture = id;
  *texture = made;
  return 0;
}
DETIP_NATIVE(sub_82717390, textureCreateFromJpegInMemory);

void textureRelease(renderBuffer_s* texture) {
  renderBufferRelease(texture);
}

}  // namespace detip::native::render
