// render movie, native only: the platform's movie pictures drawn into the game's frame (render_movie.h).

#include "game/render/render_movie.h"

#include <algorithm>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "game/render/render_device.h"
#include "platform/platform_movie.h"
#include "render/renderer.h"
#include "render/ui/ui_draw.h"

namespace detip::native::render {

namespace {

using ui::UiDraw;
using ui::UiProgram;
using ui::UiVertex;

// XuiVideo took the BT.709 shader for pictures taller than standard definition's 576 lines.
constexpr uint32_t kStandardDefinitionLines = 576;

// A player's planes, and whether XUI's video element draws them.
struct Planes : MoviePlanes {
  bool shown = false;
  bool drawnByUi = false;
};

UiVertex Corner(float x, float y, float u, float v) {
  UiVertex vertex{};
  vertex.position[0] = x;
  vertex.position[1] = y;
  vertex.uv[0] = u;
  vertex.uv[1] = v;
  vertex.colour[0] = vertex.colour[1] = vertex.colour[2] = vertex.colour[3] = 1.0f;
  return vertex;
}

// Two triangles over a box of the canvas.
std::vector<UiVertex> Quad(float x0, float y0, float x1, float y1) {
  const UiVertex a = Corner(x0, y0, 0.0f, 0.0f), b = Corner(x1, y0, 1.0f, 0.0f), c = Corner(x0, y1, 0.0f, 1.0f), d = Corner(x1, y1, 1.0f, 1.0f);
  return {a, b, c, c, b, d};
}

// A draw of one of XUI's pairs with the canvas as its space: WorldViewProj the identity, InvViewport the canvas's, half a
// canvas pixel for the pixel centres (as the UI runtime's MakeDraw sets them), every clip plane open.
UiDraw CanvasDraw(UiProgram program) {
  UiDraw draw;
  draw.program = program;
  draw.blend = kOpaqueBlend;
  ui::UiConstants& c = draw.constants;
  c.vs[0][0] = 1.0f;
  c.vs[1][1] = 1.0f;
  c.vs[3][3] = 1.0f;
  c.vs[4][0] = 2.0f / ui::kCanvasWidth;
  c.vs[4][3] = -1.0f;
  c.vs[5][1] = -2.0f / ui::kCanvasHeight;
  c.vs[5][3] = 1.0f;
  c.vs[7][3] = 1.0f;
  for (auto& plane : c.clip_planes) {
    plane[3] = 1.0f;
  }
  c.target[2] = 1.0f / ui::kCanvasWidth;
  c.target[3] = -1.0f / ui::kCanvasHeight;
  return draw;
}

class GameMovieScreen final : public platform::movie::MovieScreen {
 public:
  void Draw(const void* player, const platform::movie::Picture* picture, bool fresh, const int32_t rectangle[4]) override {
    Renderer* renderer = renderDeviceRenderer();
    const float frameWidth = static_cast<float>(renderDevicePixelWidth());
    const float frameHeight = static_cast<float>(renderDevicePixelHeight());
    if (renderer == nullptr || picture == nullptr) {
      return;
    }
    const Planes planes = PlanesOf(*renderer, player, *picture);
    if (!planes.y) {
      return;
    }
    if (fresh) {
      renderer->UpdateStreamTexture(planes.y, picture->y);
      renderer->UpdateStreamTexture(planes.cb, picture->cb);
      renderer->UpdateStreamTexture(planes.cr, picture->cr);
    }
    if (planes.drawnByUi || frameWidth <= 0.0f || frameHeight <= 0.0f || rectangle[2] <= rectangle[0] || rectangle[3] <= rectangle[1]) {
      return;
    }

    // The rectangle is in the back buffer's pixels, which natively are the frame's; on the canvas it is the same share
    // of the canvas. The UI pass places the 16:9 canvas on the display keeping its shape, so canvas units are square
    // there and the picture is fitted inside the rectangle keeping its own shape in canvas units.
    const float toCanvasX = ui::kCanvasWidth / frameWidth, toCanvasY = ui::kCanvasHeight / frameHeight;
    const float left = static_cast<float>(rectangle[0]) * toCanvasX, top = static_cast<float>(rectangle[1]) * toCanvasY;
    const float right = static_cast<float>(rectangle[2]) * toCanvasX, bottom = static_cast<float>(rectangle[3]) * toCanvasY;
    const float width = right - left, height = bottom - top;
    const float pictureAspect = static_cast<float>(planes.width) / static_cast<float>(planes.height);
    const float fit = std::min(width / pictureAspect, height);
    const float fitWidth = fit * pictureAspect, fitHeight = fit;
    const float x0 = left + (width - fitWidth) * 0.5f, y0 = top + (height - fitHeight) * 0.5f;

    // A black box over the rectangle, then the picture. A rectangle over the whole screen (the boot movies') covers the
    // screen: the display beyond the canvas is black too (UiDraw::covers_screen).
    auto work = std::make_shared<ui::UiWork>();
    UiDraw backdrop = CanvasDraw(UiProgram::kSolid);
    backdrop.constants.ps[0][3] = 1.0f;  // black
    backdrop.constants.ps[1][0] = backdrop.constants.ps[1][1] = backdrop.constants.ps[1][2] = backdrop.constants.ps[1][3] = 1.0f;
    backdrop.vertices = Quad(left, top, right, bottom);
    ui::MeasureExtent(&backdrop);
    backdrop.covers_screen = ui::CoversCanvas(backdrop);
    work->draws.push_back(std::move(backdrop));
    UiDraw video = CanvasDraw(planes.height > kStandardDefinitionLines ? UiProgram::kVideo709 : UiProgram::kVideo601);
    video.constants.ps[0][0] = video.constants.ps[0][1] = video.constants.ps[0][2] = video.constants.ps[0][3] = 1.0f;  // ColorFactor
    video.textures[0] = {planes.y, 0, kLinearClamp};
    video.textures[1] = {planes.cb, 0, kLinearClamp};
    video.textures[2] = {planes.cr, 0, kLinearClamp};
    video.vertices = Quad(x0, y0, x0 + fitWidth, y0 + fitHeight);
    ui::MeasureExtent(&video);
    work->draws.push_back(std::move(video));
    renderDeviceAddToFrame(PassId::kUi, View{}, {std::move(work)});
  }

  void SetDrawnByUi(const void* player) {
    std::lock_guard lock(mutex_);
    planes_[player].drawnByUi = true;
  }

  bool Get(const void* player, MoviePlanes* planes) {
    std::lock_guard lock(mutex_);
    const auto found = planes_.find(player);
    if (found == planes_.end() || !found->second.y || !found->second.shown) {
      return false;
    }
    *planes = found->second;
    return true;
  }

  void Forget(const void* player) override {
    std::lock_guard lock(mutex_);
    const auto found = planes_.find(player);
    if (found == planes_.end()) {
      return;
    }
    if (Renderer* renderer = renderDeviceRenderer()) {
      renderer->ReleaseStreamTexture(found->second.y);
      renderer->ReleaseStreamTexture(found->second.cb);
      renderer->ReleaseStreamTexture(found->second.cr);
    }
    planes_.erase(found);
  }

 private:
  // The player's planes, made at the picture's size the first time; none when the renderer has no slots left.
  Planes PlanesOf(Renderer& renderer, const void* player, const platform::movie::Picture& picture) {
    std::lock_guard lock(mutex_);
    Planes& planes = planes_[player];
    if (!planes.y || planes.width != picture.width || planes.height != picture.height) {
      renderer.ReleaseStreamTexture(planes.y);
      renderer.ReleaseStreamTexture(planes.cb);
      renderer.ReleaseStreamTexture(planes.cr);
      planes.width = picture.width;
      planes.height = picture.height;
      planes.y = renderer.CreateStreamTexture(picture.width, picture.height);
      planes.cb = renderer.CreateStreamTexture(picture.width / 2, picture.height / 2);
      planes.cr = renderer.CreateStreamTexture(picture.width / 2, picture.height / 2);
      if (!planes.y || !planes.cb || !planes.cr) {
        renderer.ReleaseStreamTexture(planes.y);
        renderer.ReleaseStreamTexture(planes.cb);
        renderer.ReleaseStreamTexture(planes.cr);
        planes.y = planes.cb = planes.cr = {};
      }
    }
    planes.shown = static_cast<bool>(planes.y);
    return planes;
  }

  std::mutex mutex_;
  std::unordered_map<const void*, Planes> planes_;
};

GameMovieScreen& TheScreen() {
  static GameMovieScreen* const screen = new GameMovieScreen;
  return *screen;
}

}  // namespace

void renderMovieDrawnByUi(const void* player) {
  TheScreen().SetDrawnByUi(player);
}

bool renderMovieGetPlanes(const void* player, MoviePlanes* planes) {
  return TheScreen().Get(player, planes);
}

void renderMovieScreenInstall() {
  platform::movie::SetMovieScreen(&TheScreen());
}

void renderMovieScreenRemove() {
  platform::movie::SetMovieScreen(nullptr);
}

}  // namespace detip::native::render
