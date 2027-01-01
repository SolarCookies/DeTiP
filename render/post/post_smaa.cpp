#include "render/post/post_smaa.h"

#include <array>
#include <span>

#include "render/render_log.h"
#include "thirdparty/smaa/AreaTex.h"
#include "thirdparty/smaa/SearchTex.h"

namespace detip::native::render::post {

namespace {

constexpr rhi::Format kImageFormat = rhi::Format::kRGBA8;
constexpr rhi::Format kEdgeFormat = rhi::Format::kRG8;
constexpr rhi::Format kWeightFormat = rhi::Format::kRGBA8;

const rhi::GraphicsPipeline* MakePipeline(rhi::Device* device, const char* vertex, const char* fragment, rhi::Format format) {
  rhi::GraphicsPipelineDesc desc;
  desc.vertex = device->GetShader(rhi::Stage::kVertex, vertex);
  desc.fragment = device->GetShader(rhi::Stage::kFragment, fragment);
  desc.colour_count = 1;
  desc.colour_formats[0] = format;
  return desc.vertex && desc.fragment ? device->GetPipeline(desc) : nullptr;
}

rhi::TexturePtr MakeTexture(rhi::Device* device, uint32_t width, uint32_t height, rhi::Format format, uint8_t usage, const char* name) {
  rhi::TextureDesc desc;
  desc.width = width;
  desc.height = height;
  desc.format = format;
  desc.usage = usage;
  desc.name = name;
  return device->CreateTexture(desc);
}

}  // namespace

bool PostSmaa::Init(rhi::Device* device) {
  device_ = device;
  edge_ = MakePipeline(device, "SmaaEdgeVS", "SmaaEdgePS", kEdgeFormat);
  weight_ = MakePipeline(device, "SmaaWeightVS", "SmaaWeightPS", kWeightFormat);
  blend_ = MakePipeline(device, "SmaaBlendVS", "SmaaBlendPS", kImageFormat);
  point_ = device->GetSampler({rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Filter::kPoint, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge});
  linear_ = device->GetSampler({rhi::Filter::kLinear, rhi::Filter::kLinear, rhi::Filter::kPoint, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge, rhi::Address::kClampToEdge});
  if (!edge_ || !weight_ || !blend_ || !point_ || !linear_) {
    LogError("post: the SMAA pipelines could not be created, so the anti-aliasing is off");
    return false;
  }
  return true;
}

void PostSmaa::Shutdown() {
  copy_ = edges_ = weights_ = area_ = search_ = nullptr;
  edge_ = weight_ = blend_ = nullptr;
  width_ = height_ = 0;
  lookups_ = false;
  device_ = nullptr;
}

bool PostSmaa::Ensure(uint32_t width, uint32_t height) {
  if (width == width_ && height == height_ && copy_) {
    return true;
  }
  const uint8_t target = rhi::kUsageSampled | rhi::kUsageColourTarget;
  copy_ = MakeTexture(device_, width, height, kImageFormat, target, "smaa image");
  edges_ = MakeTexture(device_, width, height, kEdgeFormat, target, "smaa edges");
  weights_ = MakeTexture(device_, width, height, kWeightFormat, target, "smaa weights");
  if (!copy_ || !edges_ || !weights_) {
    LogError("post: the SMAA targets could not be made at {} by {}", width, height);
    copy_ = edges_ = weights_ = nullptr;
    width_ = height_ = 0;
    return false;
  }
  width_ = width;
  height_ = height;
  return true;
}

bool PostSmaa::EnsureLookups(rhi::CommandList* commands) {
  if (lookups_) {
    return true;
  }
  area_ = MakeTexture(device_, AREATEX_WIDTH, AREATEX_HEIGHT, rhi::Format::kRG8, rhi::kUsageSampled, "smaa area");
  search_ = MakeTexture(device_, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, rhi::Format::kR8, rhi::kUsageSampled, "smaa search");
  if (!area_ || !search_) {
    LogError("post: the SMAA area and search textures could not be made");
    return false;
  }
  commands->UploadTexture({area_.get()}, std::span<const uint8_t>(areaTexBytes, AREATEX_SIZE));
  commands->UploadTexture({search_.get()}, std::span<const uint8_t>(searchTexBytes, SEARCHTEX_SIZE));
  lookups_ = true;
  return true;
}

void PostSmaa::Pass(rhi::CommandList* commands, const rhi::GraphicsPipeline* pipeline, rhi::Texture* target, std::span<const rhi::TextureBinding> sources, const float (&metrics)[4]) {
  rhi::RenderPassDesc pass;
  pass.colour_count = 1;
  pass.colours[0].texture = target;
  pass.colours[0].load = rhi::LoadOp::kClear;
  pass.colours[0].clear = {0.0f, 0.0f, 0.0f, 0.0f};
  commands->BeginRenderPass(pass);
  commands->SetPipeline(pipeline);
  commands->SetViewport({0.0f, 0.0f, float(width_), float(height_)});
  commands->SetScissor({0, 0, int32_t(width_), int32_t(height_)});
  commands->SetTextures(rhi::Stage::kFragment, 0, sources);
  commands->PushUniformsBoth(0, metrics);
  commands->Draw(3);
  commands->EndRenderPass();
}

void PostSmaa::Apply(rhi::CommandList* commands, rhi::Texture* image) {
  if (!device_ || !blend_ || !image || image->desc.format != kImageFormat) {
    return;
  }
  if (commands->in_render_pass()) {
    commands->EndRenderPass();
  }
  if (!Ensure(image->desc.width, image->desc.height) || !EnsureLookups(commands)) {
    return;
  }
  const float metrics[4] = {1.0f / float(width_), 1.0f / float(height_), float(width_), float(height_)};
  commands->CopyTexture({copy_.get()}, {image});
  const std::array<rhi::TextureBinding, 1> edge_sources = {rhi::TextureBinding{copy_.get(), point_}};
  Pass(commands, edge_, edges_.get(), edge_sources, metrics);
  const std::array<rhi::TextureBinding, 3> weight_sources = {rhi::TextureBinding{edges_.get(), linear_}, rhi::TextureBinding{area_.get(), linear_}, rhi::TextureBinding{search_.get(), point_}};
  Pass(commands, weight_, weights_.get(), weight_sources, metrics);
  const std::array<rhi::TextureBinding, 2> blend_sources = {rhi::TextureBinding{copy_.get(), linear_}, rhi::TextureBinding{weights_.get(), linear_}};
  Pass(commands, blend_, image, blend_sources, metrics);
}

}  // namespace detip::native::render::post
