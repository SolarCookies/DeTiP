#include "render/overlay/overlay.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_textures.h"
#include "render/render_log.h"

namespace detip::native::render::overlay {

namespace {

// ImTextureIDs: images count up from 1; a texture a TextureRef names has the top bit set, its frame in bits 32 to 47
// and its id in the low 32.
constexpr ImTextureID kTextureBit = ImTextureID(1) << 63;

bool g_tools_in_frame = false;  // SetToolsInFrame
std::atomic<uint64_t> g_next_image{1};

// Requests made outside Capture (CreateImage, DestroyImage), handed over with the next captured frame.
std::mutex g_pending_mutex;
std::vector<ImageRequest> g_pending;

// shaders/frame_overlay.hlsl's constants.
struct OverlayConstants {
  float scale[2];
  float offset[2];
};

// The pixels of a rectangle of an ImGui texture as RGBA.
std::vector<uint8_t> PixelsOf(ImTextureData* texture, int x, int y, int w, int h) {
  std::vector<uint8_t> rgba(size_t(w) * h * 4);
  for (int row = 0; row < h; ++row) {
    const auto* source = static_cast<const uint8_t*>(texture->GetPixelsAt(x, y + row));
    uint8_t* out = rgba.data() + size_t(row) * w * 4;
    if (texture->Format == ImTextureFormat_RGBA32) {
      std::memcpy(out, source, size_t(w) * 4);
    } else {
      for (int i = 0; i < w; ++i) {
        out[i * 4 + 0] = out[i * 4 + 1] = out[i * 4 + 2] = 255;
        out[i * 4 + 3] = source[i];
      }
    }
  }
  return rgba;
}

// Answers one ImGui texture's request into `images`.
void AnswerTexture(ImTextureData* texture, std::vector<ImageRequest>& images) {
  if (texture->Status == ImTextureStatus_WantCreate) {
    ImageRequest request;
    request.kind = ImageRequest::Kind::kCreate;
    request.image = g_next_image.fetch_add(1, std::memory_order_relaxed);
    request.width = request.w = uint32_t(texture->Width);
    request.height = request.h = uint32_t(texture->Height);
    request.rgba = PixelsOf(texture, 0, 0, texture->Width, texture->Height);
    images.push_back(std::move(request));
    texture->SetTexID(images.back().image);
    texture->SetStatus(ImTextureStatus_OK);
  } else if (texture->Status == ImTextureStatus_WantUpdates) {
    const ImTextureRect& rect = texture->UpdateRect;
    ImageRequest request;
    request.kind = ImageRequest::Kind::kUpdate;
    request.image = texture->TexID;
    request.x = rect.x;
    request.y = rect.y;
    request.w = rect.w;
    request.h = rect.h;
    request.rgba = PixelsOf(texture, rect.x, rect.y, rect.w, rect.h);
    images.push_back(std::move(request));
    texture->SetStatus(ImTextureStatus_OK);
  } else if (texture->Status == ImTextureStatus_WantDestroy && texture->UnusedFrames >= 2) {
    // Two frames unused: the frame queue and the frames in flight retire it before reusing its index.
    ImageRequest request;
    request.kind = ImageRequest::Kind::kDestroy;
    request.image = texture->TexID;
    images.push_back(std::move(request));
    texture->SetTexID(ImTextureID_Invalid);
    texture->SetStatus(ImTextureStatus_Destroyed);
  }
}

}  // namespace

void InitImGui() {
  ImGuiIO& io = ImGui::GetIO();
  io.BackendRendererName = "detip_render_overlay";
  io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures;
}

void ShutdownImGui() {
  std::vector<ImageRequest> dropped;
  for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) {
    if (texture->RefCount == 1 && texture->TexID != ImTextureID_Invalid) {
      ImageRequest request;
      request.kind = ImageRequest::Kind::kDestroy;
      request.image = texture->TexID;
      dropped.push_back(std::move(request));
      texture->SetTexID(ImTextureID_Invalid);
      texture->SetStatus(ImTextureStatus_Destroyed);
    }
  }
  {
    std::lock_guard lock(g_pending_mutex);
    g_pending.insert(g_pending.end(), std::make_move_iterator(dropped.begin()), std::make_move_iterator(dropped.end()));
  }
  ImGuiIO& io = ImGui::GetIO();
  io.BackendRendererName = nullptr;
  io.BackendFlags &= ~(ImGuiBackendFlags_RendererHasVtxOffset | ImGuiBackendFlags_RendererHasTextures);
}

std::shared_ptr<const OverlayFrame> Capture(ImDrawData* draw_data) {
  auto overlay = std::make_shared<OverlayFrame>();
  {
    std::lock_guard lock(g_pending_mutex);
    overlay->images = std::move(g_pending);
    g_pending.clear();
  }
  if (draw_data && draw_data->Textures) {
    for (ImTextureData* texture : *draw_data->Textures) {
      if (texture->Status != ImTextureStatus_OK) {
        AnswerTexture(texture, overlay->images);
      }
    }
  }
  if (draw_data && draw_data->DisplaySize.x > 0.0f && draw_data->DisplaySize.y > 0.0f) {
    overlay->display_pos[0] = draw_data->DisplayPos.x;
    overlay->display_pos[1] = draw_data->DisplayPos.y;
    overlay->display_size[0] = draw_data->DisplaySize.x;
    overlay->display_size[1] = draw_data->DisplaySize.y;
    overlay->framebuffer_scale[0] = draw_data->FramebufferScale.x;
    overlay->framebuffer_scale[1] = draw_data->FramebufferScale.y;
    overlay->vertices.reserve(size_t(draw_data->TotalVtxCount));
    overlay->indices.reserve(size_t(draw_data->TotalIdxCount));
    const ImDrawList* const background = ImGui::GetBackgroundDrawList();
    for (const ImDrawList* list : draw_data->CmdLists) {
      const bool in_frame = list == background || g_tools_in_frame;
      const uint32_t vertex_base = uint32_t(overlay->vertices.size());
      const uint32_t index_base = uint32_t(overlay->indices.size());
      overlay->vertices.insert(overlay->vertices.end(), list->VtxBuffer.begin(), list->VtxBuffer.end());
      overlay->indices.insert(overlay->indices.end(), list->IdxBuffer.begin(), list->IdxBuffer.end());
      for (const ImDrawCmd& command : list->CmdBuffer) {
        // Callbacks (ImDrawCallback_ResetRenderState included) have nothing to do here: every draw sets its state.
        if (command.UserCallback || command.ElemCount == 0) {
          continue;
        }
        overlay->draws.push_back({{command.ClipRect.x, command.ClipRect.y, command.ClipRect.z, command.ClipRect.w}, command.GetTexID(), index_base + command.IdxOffset, vertex_base + command.VtxOffset, command.ElemCount, in_frame});
        overlay->has_in_frame = overlay->has_in_frame || in_frame;
      }
    }
  }
  if (overlay->draws.empty() && overlay->images.empty()) {
    return nullptr;
  }
  return overlay;
}

void SetToolsInFrame(bool in_frame) { g_tools_in_frame = in_frame; }

ImTextureID CreateImage(uint32_t width, uint32_t height, const uint8_t* rgba) {
  ImageRequest request;
  request.kind = ImageRequest::Kind::kCreate;
  request.image = g_next_image.fetch_add(1, std::memory_order_relaxed);
  request.width = request.w = width;
  request.height = request.h = height;
  request.rgba.assign(rgba, rgba + size_t(width) * height * 4);
  const ImTextureID image = request.image;
  std::lock_guard lock(g_pending_mutex);
  g_pending.push_back(std::move(request));
  return image;
}

void UpdateImage(ImTextureID image, uint32_t width, uint32_t height, const uint8_t* rgba) {
  ImageRequest request;
  request.kind = ImageRequest::Kind::kUpdate;
  request.image = image;
  request.w = width;
  request.h = height;
  request.rgba.assign(rgba, rgba + size_t(width) * height * 4);
  std::lock_guard lock(g_pending_mutex);
  g_pending.push_back(std::move(request));
}

void DestroyImage(ImTextureID image) {
  ImageRequest request;
  request.kind = ImageRequest::Kind::kDestroy;
  request.image = image;
  std::lock_guard lock(g_pending_mutex);
  g_pending.push_back(std::move(request));
}

ImTextureID TextureImage(TextureId texture, uint16_t frame) {
  return kTextureBit | ImTextureID(frame) << 32 | texture.value;
}

bool FrameOverlay::Init(rhi::Device* device, frame::FrameBindings& bindings) {
  device_ = device;
  bindings_ = &bindings;
  vs_ = device->GetShader(rhi::Stage::kVertex, "FrameOverlayVS");
  ps_ = device->GetShader(rhi::Stage::kFragment, "FrameOverlayPS");
  if (!vs_ || !ps_) {
    LogError("overlay: could not create the overlay's shaders");
    return false;
  }
  return true;
}

void FrameOverlay::Shutdown() {
  images_.clear();  // the backend keeps an image while the frames in flight read it
  ps_ = nullptr;
  vs_ = nullptr;
  bindings_ = nullptr;
  device_ = nullptr;
}

void FrameOverlay::ApplyImages(rhi::CommandList* commands, const OverlayFrame& overlay) {
  for (const ImageRequest& request : overlay.images) {
    if (request.kind == ImageRequest::Kind::kDestroy) {
      images_.erase(request.image);
      continue;
    }
    rhi::Texture* image = nullptr;
    if (request.kind == ImageRequest::Kind::kCreate) {
      rhi::TextureDesc desc;
      desc.width = request.width;
      desc.height = request.height;
      desc.format = rhi::Format::kRGBA8;
      desc.name = "overlay image";
      rhi::TexturePtr made = device_->CreateTexture(desc);
      if (!made) {
        LogError("overlay: could not create a {}x{} image", request.width, request.height);
        continue;
      }
      image = made.get();
      images_[request.image] = std::move(made);
    } else if (const auto it = images_.find(request.image); it != images_.end()) {
      image = it->second.get();
    }
    if (!image || !request.w || !request.h) {
      continue;
    }
    // A rectangle of the image: the whole of a new one, the changed part of the font atlas.
    rhi::TextureRegion region;
    region.texture = image;
    region.x = request.x;
    region.y = request.y;
    region.width = request.w;
    region.height = request.h;
    commands->UploadTexture(region, request.rgba);
  }
}

rhi::TextureBinding FrameOverlay::Image(rhi::CommandList* commands, ImTextureID image, frame::FrameTextures& textures) {
  if (image & kTextureBit) {
    const TextureRef ref{TextureId{uint32_t(image)}, uint16_t(image >> 32), kLinearClamp};
    return bindings_->Slot(textures.Bind(commands, ref));
  }
  const auto it = images_.find(image);
  return it != images_.end() ? rhi::TextureBinding{it->second.get(), bindings_->Sampler(kLinearClamp)} : bindings_->Empty();
}

void FrameOverlay::Draw(rhi::CommandList* commands, const rhi::RenderPassDesc& target, uint32_t width, uint32_t height, const OverlayFrame& overlay, bool in_frame, frame::FrameTextures& textures) {
  if (!vs_ || overlay.draws.empty() || overlay.display_size[0] <= 0.0f || overlay.display_size[1] <= 0.0f || (in_frame && !overlay.has_in_frame)) {
    return;
  }
  rhi::GraphicsPipelineDesc desc;
  target.TargetFormats(desc);
  using F = rhi::VertexFormat;
  desc.SetVertices(sizeof(ImDrawVert), {{0, F::kFloat2, offsetof(ImDrawVert, pos)}, {0, F::kFloat2, offsetof(ImDrawVert, uv)}, {0, F::kUByte4Norm, offsetof(ImDrawVert, col)}});
  desc.vertex = vs_;
  desc.fragment = ps_;
  desc.blend[0].enable = true;
  desc.blend[0].src = rhi::BlendFactor::kSrcAlpha;
  desc.blend[0].dst = rhi::BlendFactor::kInvSrcAlpha;
  desc.blend[0].src_alpha = rhi::BlendFactor::kOne;
  desc.blend[0].dst_alpha = rhi::BlendFactor::kInvSrcAlpha;
  const rhi::GraphicsPipeline* pipeline = device_->GetPipeline(desc);
  const uint64_t vertex_bytes = overlay.vertices.size() * sizeof(ImDrawVert);
  const uint64_t index_bytes = overlay.indices.size() * sizeof(ImDrawIdx);
  const rhi::TransientSpan vertices = commands->Allocate(vertex_bytes, 16);
  const rhi::TransientSpan indices = commands->Allocate(index_bytes, 16);
  if (!pipeline || !vertices || !indices) {
    return;
  }
  std::memcpy(vertices.host, overlay.vertices.data(), vertex_bytes);
  std::memcpy(indices.host, overlay.indices.data(), index_bytes);

  // ImGui's display space to clip space.
  OverlayConstants constants = {};
  constants.scale[0] = 2.0f / overlay.display_size[0];
  constants.scale[1] = -2.0f / overlay.display_size[1];
  constants.offset[0] = -1.0f - overlay.display_pos[0] * constants.scale[0];
  constants.offset[1] = 1.0f - overlay.display_pos[1] * constants.scale[1];

  const float scale_x = in_frame ? float(width) / overlay.display_size[0] : overlay.framebuffer_scale[0];
  const float scale_y = in_frame ? float(height) / overlay.display_size[1] : overlay.framebuffer_scale[1];
  const rhi::BufferBinding vertex_buffer = {vertices.buffer, vertices.offset};
  commands->SetPipeline(pipeline);
  commands->SetViewport({0.0f, 0.0f, overlay.display_size[0] * scale_x, overlay.display_size[1] * scale_y});
  commands->PushUniforms(rhi::Stage::kVertex, 0, constants);
  commands->SetVertexBuffers(0, std::span(&vertex_buffer, 1));
  commands->SetIndexBuffer({indices.buffer, indices.offset}, sizeof(ImDrawIdx) == 2 ? rhi::IndexFormat::k16 : rhi::IndexFormat::k32);
  for (const OverlayDraw& draw : overlay.draws) {
    if (draw.in_frame != in_frame) {
      continue;
    }
    // The clip rectangle in framebuffer pixels.
    const int left = std::max(int((draw.clip[0] - overlay.display_pos[0]) * scale_x), 0);
    const int top = std::max(int((draw.clip[1] - overlay.display_pos[1]) * scale_y), 0);
    const int right = std::min(int((draw.clip[2] - overlay.display_pos[0]) * scale_x), int(width));
    const int bottom = std::min(int((draw.clip[3] - overlay.display_pos[1]) * scale_y), int(height));
    if (right <= left || bottom <= top) {
      continue;
    }
    const rhi::TextureBinding image = Image(commands, draw.texture, textures);
    commands->SetScissor({left, top, right - left, bottom - top});
    commands->SetTextures(rhi::Stage::kFragment, 0, std::span(&image, 1));
    commands->DrawIndexed(draw.index_count, draw.first_index, int32_t(draw.vertex_offset));
  }
}

}  // namespace detip::native::render::overlay
