#include "game/modding/ui/stage/stage_picture.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <utility>
#include <vector>

#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "ml/ml_d3dx.h"
#include "render/device/device_work.h"
#include "render/overlay/overlay.h"
#include "render/render_frame.h"
#include "render/renderer.h"
#include "render/textures/render_textures.h"

namespace detip::native::modding::ui {

namespace {

namespace device = render::device;

constexpr float kDrawnLarger = 2.0f;       // the picture is drawn this much larger than it is shown
constexpr uint32_t kSideStep = 256;        // a texture's sides: the renderer keeps a depth texture for each size it has met
constexpr uint32_t kLargestSide = 2048;
constexpr float kBackground[4] = {0.13f, 0.135f, 0.15f, 1.0f};

constexpr uint32_t kGridCells = 20;        // across the floor
constexpr uint32_t kGridSide = 1024;       // its texture's
constexpr uint32_t kGridLine = 2;          // a line's width in it
constexpr uint8_t kGridAlpha = 150;
constexpr uint8_t kGroundAlpha = 40;       // between the lines
constexpr uint8_t kGridGrey = 170;

uint32_t RoundedSide(uint32_t side) { return std::clamp((side + kSideStep - 1) / kSideStep * kSideStep, kSideStep, kLargestSide); }

// The whole floor: its lines, fading out towards its edge.
std::vector<uint8_t> GridTexels() {
  std::vector<uint8_t> texels(size_t{kGridSide} * kGridSide * 4, kGridGrey);
  constexpr float kMiddle = kGridSide * 0.5f;
  const auto on_line = [](uint32_t at) { return (at * kGridCells) % kGridSide < kGridLine * kGridCells; };
  for (uint32_t y = 0; y < kGridSide; ++y) {
    for (uint32_t x = 0; x < kGridSide; ++x) {
      const float from_middle = std::hypot(static_cast<float>(x) - kMiddle, static_cast<float>(y) - kMiddle) / kMiddle;
      const float left = std::clamp(1.0f - from_middle, 0.0f, 1.0f);
      const uint8_t alpha = on_line(x) || on_line(y) ? kGridAlpha : kGroundAlpha;
      texels[(size_t{y} * kGridSide + x) * 4 + 3] = static_cast<uint8_t>(static_cast<float>(alpha) * left);
    }
  }
  return texels;
}

// A texture made of texels and kept for the program's life.
render::TextureId KeptTexture(uint32_t side, std::vector<uint8_t> texels) {
  const render::TextureId texture = render::renderDeviceCreateRenderTexture({side, side, false});
  if (texture) {
    render::renderDeviceRenderer()->WriteRenderTexture(texture, std::move(texels));
  }
  return texture;
}

render::TextureId GridTexture() {
  static const render::TextureId texture = KeptTexture(kGridSide, GridTexels());
  return texture;
}

render::TextureId WhiteTexture() {
  constexpr uint32_t kSide = 4;
  static const render::TextureId texture = KeptTexture(kSide, std::vector<uint8_t>(size_t{kSide} * kSide * 4, 255));
  return texture;
}

// A draw's constants name a matrix by its columns.
void SetRows(float (&rows)[4][4], const ml::mlMtx44& matrix) {
  ml::mlMtx44 transposed;
  d3dx::D3DXMatrixTranspose(&transposed, &matrix);
  std::memcpy(rows, transposed.m, sizeof(rows));
}

device::DeviceVertex Corner(float x, float y, float z, float u, float v) {
  return {.position = {x, y, z}, .colour = {255, 255, 255, 255}, .uv = {u, v}, .colour1 = {}};
}

void Record(const device::DeviceDraw& draw, const std::array<device::DeviceVertex, 4>& corners) {
  auto work = std::make_shared<device::DeviceWork>();
  work->draws.push_back(draw);
  work->draws.back().topology = device::DeviceTopology::kQuadList;
  work->draws.back().vertex_count = static_cast<uint32_t>(corners.size());
  work->vertices.assign(corners.begin(), corners.end());
  render::renderCommandBufferAdd(render::renderGetDevice(), std::move(work));
}

// The picture is blended over the window by its alpha, which the game's draws use for ends of their own.
void MakeOpaque() {
  constexpr ml::mlMtx44 kIdentity{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}}};
  device::DeviceDraw draw;
  draw.program = device::DeviceProgram::kScreenQuadCopy;
  draw.blend.write_mask = render::kWriteAlpha;
  draw.depth = render::kNoDepth;
  draw.textures[0] = {WhiteTexture(), 0, render::kPointClamp};
  SetRows(draw.constants.vertex_rows, kIdentity);
  Record(draw, {Corner(-1.0f, 1.0f, 0.5f, 0.0f, 0.0f), Corner(1.0f, 1.0f, 0.5f, 1.0f, 0.0f), Corner(1.0f, -1.0f, 0.5f, 1.0f, 1.0f), Corner(-1.0f, -1.0f, 0.5f, 0.0f, 1.0f)});
}

}  // namespace

PictureTarget::~PictureTarget() { Release(); }

void PictureTarget::Release() {
  if (texture_) {
    render::renderDeviceReleaseRenderTexture(texture_);
  }
  texture_ = {};
  drawn_ = false;
}

bool PictureTarget::Fit(ImVec2 shown, uint32_t* width, uint32_t* height) {
  const float larger = std::min(kDrawnLarger, static_cast<float>(kLargestSide) / std::max({shown.x, shown.y, 1.0f}));
  width_ = *width = std::max(static_cast<uint32_t>(shown.x * larger), 1u);
  height_ = *height = std::max(static_cast<uint32_t>(shown.y * larger), 1u);
  const uint32_t wide = RoundedSide(width_);
  const uint32_t high = RoundedSide(height_);
  if (!texture_ || wide != texture_width_ || high != texture_height_) {
    Release();
    texture_ = render::renderDeviceCreateRenderTexture({wide, high, false});
    texture_width_ = wide;
    texture_height_ = high;
  }
  return static_cast<bool>(texture_);
}

bool PictureTarget::Begin(const StageView& view) {
  gpu::D3DDevice* const target = render::renderGetDevice();
  if (target == nullptr || target->offscreen != 0) {
    return false;
  }
  render::renderDeviceBeginOffscreen(target, view.Pass());
  return true;
}

void PictureTarget::End() {
  MakeOpaque();
  render::renderDeviceEndOffscreen(render::renderGetDevice(), render::Offscreen{.texture = texture_, .face = 0, .clear = true, .clear_colour = {kBackground[0], kBackground[1], kBackground[2], kBackground[3]}});
  drawn_ = true;
}

fabric::ui::StagePicture PictureTarget::Shown() const {
  if (!drawn_) {
    return {};
  }
  return {.texture = render::overlay::TextureImage(texture_), .used = ImVec2(static_cast<float>(width_) / static_cast<float>(texture_width_), static_cast<float>(height_) / static_cast<float>(texture_height_))};
}

void PictureTarget::Copy(std::function<void(std::optional<fabric::ui::Image>)> done) const {
  if (!drawn_) {
    return done(std::nullopt);
  }
  // The picture is the top left part of its texture.
  const auto cut = [width = width_, height = height_, done = std::move(done)](std::optional<render::rhi::ReadImage> read, bool whole) {
    if (!read || !whole || read->width < width || read->height < height) {
      return done(std::nullopt);
    }
    fabric::ui::Image image{.width = width, .height = height, .rgba = {}};
    image.rgba.reserve(size_t{width} * height * 4);
    for (uint32_t y = 0; y < height; ++y) {
      const auto row = read->pixels.begin() + static_cast<ptrdiff_t>(size_t{y} * read->row_bytes);
      image.rgba.insert(image.rgba.end(), row, row + static_cast<ptrdiff_t>(size_t{width} * 4));
    }
    done(std::move(image));
  };
  render::renderDeviceRenderer()->ReadRenderTexture(texture_, cut);
}

void DrawFloor(const StageView& view, float cell) {
  const float half = cell * kGridCells * 0.5f;
  device::DeviceDraw draw;
  draw.program = device::DeviceProgram::kSprite2dTexC0;
  draw.blend = render::kAlphaBlend;
  draw.depth = {.test = true, .write = false, .func = render::Compare::kGreaterEqual};
  draw.textures[0] = {GridTexture(), 0, render::kLinearClamp};
  draw.constants.flags[0] = device::kFlagReversedDepth;
  std::fill(std::begin(draw.constants.pixel_c0), std::end(draw.constants.pixel_c0), 1.0f);
  SetRows(draw.constants.vertex_rows, view.view);
  SetRows(draw.constants.vertex_rows_c4, view.projection);
  Record(draw, {Corner(-half, 0.0f, -half, 0.0f, 0.0f), Corner(half, 0.0f, -half, 1.0f, 0.0f), Corner(half, 0.0f, half, 1.0f, 1.0f), Corner(-half, 0.0f, half, 0.0f, 1.0f)});
}

}  // namespace detip::native::modding::ui
