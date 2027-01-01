#pragma once

// The overlay: Dear ImGui drawn through the render hardware interface over the presented image. It is the draw backend of the game's whole UI (the
// installed XUI scenes drawn with ImGui widgets) and of the tools' windows. It replaces the old game's frame_overlay.
//
// Two halves, on two threads:
//
// * The thread that runs ImGui (the game thread): InitImGui once after ImGui::CreateContext, then each frame after
//   ImGui::Render, Capture(ImGui::GetDrawData()) copies the draw lists into an OverlayFrame that the frame carries to
//   the render thread (Frame::SetOverlay). ImGui leaves its textures (the font atlas, growing as glyphs are needed) to
//   the renderer (ImGuiBackendFlags_RendererHasTextures): Capture answers their requests at once, giving each an id and
//   copying the pixels to create or update into the OverlayFrame, so ImGui's own data is never read by another thread.
// * The render thread: FrameOverlay applies the frame's texture requests, then draws its lists into the swapchain
//   image, each draw's texture bound to its slot.
//
// An ImTextureID is either one of those images, or (top bit set) any texture a TextureRef names: an installed texture
// or a target (TextureImage), so the UI shows installed pictures and the game's frame without copies.
//
// Two layers: what ImGui's background draw list holds is part of the game's frame (the program's own screens in the
// game's look, such as the PC settings), drawn into the front image before it is presented or read back, so screenshots
// show it; everything else (the tools' windows, the frame rate) is drawn over the presented image only.

#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include <imgui.h>

#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render::frame {
class FrameBindings;
class FrameTextures;
}

namespace detip::native::render::overlay {

// One draw: a run of indices of the frame's lists with its texture and clip rectangle (ImGui's display space).
struct OverlayDraw {
  float clip[4];  // left, top, right, bottom
  ImTextureID texture;
  uint32_t first_index;
  uint32_t vertex_offset;
  uint32_t index_count;
  bool in_frame;  // from ImGui's background draw list: drawn into the game's front image
};

// An image to make, fill part of or drop, in the order ImGui asked.
struct ImageRequest {
  enum class Kind : uint8_t { kCreate, kUpdate, kDestroy };
  Kind kind = Kind::kCreate;
  ImTextureID image = 0;
  uint32_t width = 0, height = 0;          // kCreate: the image's size
  uint32_t x = 0, y = 0, w = 0, h = 0;     // kCreate, kUpdate: the rectangle `rgba` fills
  std::vector<uint8_t> rgba;               // w times h pixels, 4 bytes each
};

// One frame of the overlay, owned by the frame that carries it.
struct OverlayFrame {
  float display_pos[2] = {};
  float display_size[2] = {};
  float framebuffer_scale[2] = {1.0f, 1.0f};
  std::vector<ImDrawVert> vertices;
  std::vector<ImDrawIdx> indices;
  std::vector<OverlayDraw> draws;
  std::vector<ImageRequest> images;
  bool has_in_frame = false;  // any draw is in_frame
};

// ImGui's thread: sets up the current ImGui context for this backend (its name and flags). Once after CreateContext.
void InitImGui();
// ImGui's thread, before DestroyContext: ImGui's textures are dropped (the renderer releases them with its next frame,
// or at Stop).
void ShutdownImGui();

// ImGui's thread, after ImGui::Render: the frame's overlay. Null when there is nothing to draw and no request.
std::shared_ptr<const OverlayFrame> Capture(ImDrawData* draw_data);

// ImGui's thread: from the next Capture on, the tools' windows are part of the game's frame too, as the background draw list
// is, so a test's screenshots show them. Off until asked for.
void SetToolsInFrame(bool in_frame);

// Any thread: an image the app makes from RGBA pixels (icons, pictures), made with the next captured frame.
ImTextureID CreateImage(uint32_t width, uint32_t height, const uint8_t* rgba);
// Any thread: an image CreateImage made filled again, all of it, with pixels of its own size (`width` by `height`), with
// the next captured frame.
void UpdateImage(ImTextureID image, uint32_t width, uint32_t height, const uint8_t* rgba);
void DestroyImage(ImTextureID image);

// Any texture a TextureRef can name, as an ImTextureID, sampled linearly and clamped.
ImTextureID TextureImage(TextureId texture, uint16_t frame = 0);

// The render thread's half.
class FrameOverlay {
 public:
  bool Init(rhi::Device* device, frame::FrameBindings& bindings);
  void Shutdown();

  // The frame's image requests, uploaded with the frame `commands` records. Before Draw, and also for a frame that is
  // not shown.
  void ApplyImages(rhi::CommandList* commands, const OverlayFrame& overlay);
  // Draws the frame's lists of one layer in the open render pass on `target` (`width` x `height` pixels): the in_frame
  // draws into the game's front image (`in_frame`), or the others onto the presented image. The front image takes the
  // whole display, stretched to its own size.
  void Draw(rhi::CommandList* commands, const rhi::RenderPassDesc& target, uint32_t width, uint32_t height, const OverlayFrame& overlay, bool in_frame, frame::FrameTextures& textures);

 private:
  rhi::TextureBinding Image(rhi::CommandList* commands, ImTextureID image, frame::FrameTextures& textures);

  rhi::Device* device_ = nullptr;
  frame::FrameBindings* bindings_ = nullptr;
  const rhi::Shader* vs_ = nullptr;
  const rhi::Shader* ps_ = nullptr;
  std::unordered_map<ImTextureID, rhi::TexturePtr> images_;  // the font atlas and the app's pictures
};

}  // namespace detip::native::render::overlay
