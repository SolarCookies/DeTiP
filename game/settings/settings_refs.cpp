// settings refs, native only: the capture of the settings comparison's reference pictures (settings_refs.h).

#include "game/settings/settings_refs.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <stb_image_write.h>

#include "game/render/render_device.h"
#include "game/settings/settings.h"
#include "game/settings/settings_preview.h"
#include "platform/platform_log.h"
#include "render/renderer.h"

namespace detip::native::settings {

namespace {

namespace rhi = render::rhi;

// The frames a value is held before its picture is read: the game makes part of a frame a frame ahead, and the options
// read as a frame is recorded remake what they need (the shadow maps, the G-buffer), so every option has settled by then.
constexpr int kSettleFrames = 10;
// The renderer's switch to deferred warms its pipelines over some frames first (docs/native_deferred.md), so it is held
// longer.
constexpr int kRendererSettleFrames = 120;
// The ray traced options gather their samples over the frames (docs/native_sdl_raytracing.md 12): held until they have.
constexpr int kRaySettleFrames = 60;
// The pictures are at most this wide; an enlarged option's cut is kept at the frame's own pixels, never stretched.
constexpr uint32_t kRefWidth = 960;
constexpr int kJpegQuality = 85;

struct Item {
  std::string name;
  std::string value;
};

// The capture queued: its folder, the option values left, and where it is.
struct Capture {
  std::filesystem::path folder;
  std::vector<Item> items;
  size_t next = 0;
  int wait = 0;
  bool applied = false;
  std::shared_ptr<std::atomic<bool>> reading;  // a picture asked for and not yet written
  int written = 0;
};

Capture& TheCapture() {
  static Capture capture;
  return capture;
}

// The middle 16:9 of a frame read back, cut `zoom` times smaller about its middle, shrunk by averaging to at most
// kRefWidth wide, as RGB.
std::vector<uint8_t> Cut(const rhi::ReadImage& image, float zoom, uint32_t& width, uint32_t& height) {
  const float aspect = float(image.width) / float(image.height);
  float cutWidth = aspect > 16.0f / 9.0f ? float(image.height) * 16.0f / 9.0f : float(image.width);
  float cutHeight = cutWidth * 9.0f / 16.0f;
  cutWidth /= zoom;
  cutHeight /= zoom;
  const float x0 = (float(image.width) - cutWidth) * 0.5f;
  const float y0 = (float(image.height) - cutHeight) * 0.5f;
  width = std::min(kRefWidth, uint32_t(cutWidth));
  height = uint32_t(float(width) * 9.0f / 16.0f + 0.5f);
  const float scale = cutWidth / float(width);
  std::vector<uint8_t> rgb(size_t(width) * height * 3);
  for (uint32_t y = 0; y < height; ++y) {
    const uint32_t sy0 = uint32_t(y0 + float(y) * scale);
    const uint32_t sy1 = std::max(sy0 + 1, std::min(image.height, uint32_t(y0 + float(y + 1) * scale)));
    for (uint32_t x = 0; x < width; ++x) {
      const uint32_t sx0 = uint32_t(x0 + float(x) * scale);
      const uint32_t sx1 = std::max(sx0 + 1, std::min(image.width, uint32_t(x0 + float(x + 1) * scale)));
      uint32_t sum[3] = {};
      for (uint32_t sy = sy0; sy < sy1; ++sy) {
        const uint8_t* in = image.pixels.data() + size_t(sy) * image.row_bytes + size_t(sx0) * 4;
        for (uint32_t sx = sx0; sx < sx1; ++sx, in += 4) {
          sum[0] += in[0];
          sum[1] += in[1];
          sum[2] += in[2];
        }
      }
      const uint32_t area = (sy1 - sy0) * (sx1 - sx0);
      uint8_t* out = rgb.data() + (size_t(y) * width + x) * 3;
      out[0] = uint8_t(sum[0] / area);
      out[1] = uint8_t(sum[1] / area);
      out[2] = uint8_t(sum[2] / area);
    }
  }
  return rgb;
}

// The scene of the frame being handed over now read back and written as the item's picture.
void Read(Capture& capture, const Item& item) {
  render::Renderer* renderer = render::renderDeviceRenderer();
  if (renderer == nullptr) {
    platform::LogWarn("settings refs: no renderer; {} at {} is not taken", item.name, item.value);
    capture.reading = std::make_shared<std::atomic<bool>>(false);
    return;
  }
  capture.reading = std::make_shared<std::atomic<bool>>(true);
  const std::filesystem::path path = capture.folder / settingsPreviewRefFile(item.name, item.value);
  const float zoom = settingsPreviewZoom(item.name);
  renderer->ReadScene([reading = capture.reading, path, zoom](std::optional<rhi::ReadImage> image) {
    if (image && image->format == rhi::Format::kRGBA8 && image->width != 0 && image->height != 0) {
      uint32_t width = 0, height = 0;
      const std::vector<uint8_t> rgb = Cut(*image, zoom, width, height);
      std::vector<uint8_t> jpeg;
      const auto append = [](void* context, void* data, int size) {
        auto* out = static_cast<std::vector<uint8_t>*>(context);
        out->insert(out->end(), static_cast<const uint8_t*>(data), static_cast<const uint8_t*>(data) + size);
      };
      std::ofstream file(path, std::ios::binary);
      if (stbi_write_jpg_to_func(append, &jpeg, int(width), int(height), 3, rgb.data(), kJpegQuality) == 0 || !file.write(reinterpret_cast<const char*>(jpeg.data()), std::streamsize(jpeg.size()))) {
        platform::LogWarn("settings refs: {} could not be written", path.string());
      }
    } else {
      platform::LogWarn("settings refs: no scene read back for {}", path.string());
    }
    reading->store(false);
  });
}

void Finish(Capture& capture) {
  settingsApplyGraphicsPreview({}, {});
  platform::LogInfo("settings refs: {} pictures written to {}", capture.written, capture.folder.string());
  capture = Capture{};
}

}  // namespace

bool settingsRefsConfigure(std::string_view value) {
  const size_t bar = value.find('|');
  if (bar == std::string_view::npos || bar == 0 || bar + 1 >= value.size()) {
    return false;
  }
  Capture& capture = TheCapture();
  capture.folder = std::filesystem::path(std::string(value.substr(0, bar)));
  // The route pauses the game on its ring, so every value shows the same moment; the pause blurs the scene behind the
  // ring with the screen blur, which Screen Effects draws. Screen Effects is held off for the rest of this run (a test
  // run), so the pictures are sharp; Screen Effects itself has no reference pictures (it shows on the player's scene).
  settingsOverride(kScreenEffects, "false");
  std::error_code error;
  std::filesystem::create_directories(capture.folder, error);
  std::string_view list = value.substr(bar + 1);
  while (!list.empty()) {
    const size_t comma = list.find(',');
    std::string name(list.substr(0, comma));
    list = comma == std::string_view::npos ? std::string_view() : list.substr(comma + 1);
    if (name.find('.') == std::string::npos) {
      name += "graphics.";
    }
    const Setting* setting = settingsFind(name);
    if (setting == nullptr) {
      platform::LogWarn("settings refs: no option {}", name);
      return false;
    }
    if (setting->kind == SettingKind::kBool) {
      capture.items.push_back({name, "false"});
      capture.items.push_back({name, "true"});
    } else if (setting->kind == SettingKind::kChoice) {
      for (const SettingChoice& choice : setting->choices) {
        capture.items.push_back({name, choice.value});
      }
    }
  }
  return !capture.items.empty();
}

void settingsRefsFrame() {
  Capture& capture = TheCapture();
  if (capture.items.empty()) {
    return;
  }
  if (capture.reading && capture.reading->load()) {
    return;
  }
  if (capture.reading) {
    capture.reading.reset();
    ++capture.written;
    ++capture.next;
    capture.applied = false;
  }
  if (capture.next >= capture.items.size()) {
    Finish(capture);
    return;
  }
  const Item& item = capture.items[capture.next];
  if (!capture.applied) {
    settingsApplyGraphicsPreview(item.name, item.value);
    capture.applied = true;
    capture.wait = item.name == kRenderer ? kRendererSettleFrames : (item.name == kRayShadows || item.name == kRayOcclusion || item.name == kRayBounce || item.name == kRayReflections || item.name == kRayLights) ? kRaySettleFrames : kSettleFrames;
    return;
  }
  if (--capture.wait > 0) {
    return;
  }
  Read(capture, item);
}

}  // namespace detip::native::settings
