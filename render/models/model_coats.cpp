#include "render/models/model_coats.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <string_view>

#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_work.h"

namespace detip::native::render::models {

namespace {

// How bright a picture is on average while its own average is not known yet: about the middle of the game's textures.
constexpr float kUsualBrightness = 0.35f;
// The least a picture's brightness counts as: a darker one is raised to it as a whole, so a coat over black fur is no black coat
// and the few light texels of one do not turn white.
constexpr float kLeastBrightness = 0.12f;

float Brightness(const float (&colour)[3]) { return colour[0] * 0.299f + colour[1] * 0.587f + colour[2] * 0.114f; }

// Whether a name is one a pattern stands for: '*' for any letters, without case.
bool Names(std::string_view pattern, std::string_view name) {
  if (pattern.empty()) {
    return name.empty();
  }
  if (pattern.front() == '*') {
    return Names(pattern.substr(1), name) || (!name.empty() && Names(pattern, name.substr(1)));
  }
  return !name.empty() && std::tolower(static_cast<unsigned char>(pattern.front())) == std::tolower(static_cast<unsigned char>(name.front())) && Names(pattern.substr(1), name.substr(1));
}

// The frame that last had a coat keep its colour.
struct HeldFrame {
  uint64_t frame = UINT64_MAX;
};

// The alpha a coat leaves in the scene for the night to read; 0 for one that holds nothing, or drawn elsewhere, such as on a card,
// where alpha is what the picture is cut out by.
float HeldAlpha(const frame::FrameContext& context, const Coat& coat) {
  const int steps = static_cast<int>(std::lround(coat.hold * kHeldSteps));
  const bool scene = context.lights != nullptr || (context.colour_count != 0 && context.colours[0] == Target::kMain);  // the lights are the G-buffer's fill
  if (steps == 0 || !scene) {
    return 0.0f;
  }
  context.cache->Get<HeldFrame>().frame = context.frame;
  return static_cast<float>(kHeldAlpha + steps) / 255.0f;
}

bool NamedIn(const std::vector<std::string>& patterns, std::string_view name) {
  return std::ranges::any_of(patterns, [&](const std::string& pattern) { return Names(pattern, name); });
}

// How bright the picture under the draw's coat is on average: 1 for a draw without one, whose colour is all there is of it.
float PictureBrightness(const frame::FrameContext& context, const ModelDraw& draw) {
  for (const TextureRole role : {TextureRole::kFurColour, TextureRole::kAlbedo}) {
    const MaterialTexture* const texture = draw.material->Find(role);
    if (texture == nullptr || texture->slot >= kModelTextures || !draw.textures[texture->slot].texture) {
      continue;
    }
    float average[3];
    return context.textures->Average(draw.textures[texture->slot], average) ? Brightness(average) : kUsualBrightness;
  }
  return 1.0f;
}

}  // namespace

bool IsHide(const PixelMaterial& material, bool greys) {
  if ((material.features & (kFeatureFurShell | kFeatureGrayscale)) != 0) {
    return true;
  }
  return !greys && (material.features & (kFeatureRamp | kFeatureColourDisplacement)) != 0 && (material.features & kFeatureNormalMap) == 0;
}

const Coat* CoatOver(const CoatLook& look, const char* texture_name, bool hide) {
  const std::string_view name = texture_name != nullptr ? texture_name : "";
  const auto found = std::ranges::find_if(look.coats, [&](const Coat& coat) { return (hide || coat.parts == CoatParts::kAll) && (coat.slots.empty() || NamedIn(coat.slots, name)) && !NamedIn(coat.except, name); });
  return found != look.coats.end() ? &*found : nullptr;
}

std::array<float, 3> CoatSurface(const Coat& coat, const std::array<float, 3>& own) {
  const float shade = own[0] * 0.299f + own[1] * 0.587f + own[2] * 0.114f;
  return {coat.colour[0] * shade, coat.colour[1] * shade, coat.colour[2] * shade};
}

bool FrameHoldsColours(const frame::FrameContext& context) {
  return context.cache->Get<HeldFrame>().frame == context.frame;
}

std::optional<TextureBinding> BindCoatChrome(const frame::FrameContext& context, const ModelDraw& draw, const CoatLook& look) {
  if (draw.coat->metal <= 0.0f || !look.chrome) {
    return std::nullopt;
  }
  const TextureBinding chrome = context.textures->Bind(context.commands, {look.chrome, 0, kLinearClamp});
  return chrome.found && chrome.kind == TextureKind::kCube ? std::optional(chrome) : std::nullopt;
}

CoatConstants CoatConstantsOf(const frame::FrameContext& context, const ModelDraw& draw, bool mirrors) {
  const Coat& coat = *draw.coat;
  CoatConstants constants;
  std::ranges::copy(coat.colour, constants.colour);
  constants.colour[3] = coat.picture;
  constants.look[0] = mirrors ? coat.metal : 0.0f;
  constants.look[1] = coat.shine;
  const float brightness = PictureBrightness(context, draw);
  constants.look[2] = 1.0f / std::max(brightness, kLeastBrightness);
  constants.look[3] = coat.bare;
  std::ranges::copy(coat.glow, constants.glow);
  constants.glow[3] = HeldAlpha(context, coat);
  constants.more[0] = coat.relief;
  constants.more[1] = std::max(kLeastBrightness - brightness, 0.0f);
  return constants;
}

}  // namespace detip::native::render::models
