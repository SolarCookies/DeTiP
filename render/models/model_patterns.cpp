#include "render/models/model_patterns.h"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_constants.h"
#include "render/models/model_work.h"
#include "render/render_log.h"
#include "render/textures/pattern_pictures.h"

namespace detip::native::render::models {

namespace {

bool SameName(std::string_view a, std::string_view b) {
  return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) { return std::tolower(x) == std::tolower(y); });
}

// The draw's eight texture slots none of its material's roles takes, lowest first.
struct FreeSlots {
  std::array<uint32_t, kModelTextures> slots{};
  uint32_t count = 0;
};
FreeSlots FreeSlotsOf(const ModelDraw& draw) {
  const uint32_t roles = draw.material != nullptr ? RolesOf(*draw.material) : 0;
  uint32_t taken = 0;
  for (uint32_t role = 0; role < kModelRoles; ++role) {
    taken |= (roles >> role & 1) != 0 ? 1u << kModelRoleSlots[role] : 0;
  }
  FreeSlots free;
  for (uint32_t slot = 0; slot < kModelTextures; ++slot) {
    if ((taken & (1u << slot)) == 0) {
      free.slots[free.count++] = slot;
    }
  }
  return free;
}

void SayOnce(bool& said, const char* what) {
  if (!std::exchange(said, true)) {
    LogWarn("models: a material leaves too few of its eight texture slots free for a pattern: {}", what);
  }
}

}  // namespace

const PatternPicture* PatternOver(const PatternLook& look, const char* slot_name) {
  if (slot_name == nullptr) {
    return nullptr;
  }
  const auto found = std::ranges::find_if(look.pictures, [&](const PatternPicture& picture) { return SameName(picture.slot, slot_name); });
  return found != look.pictures.end() ? &*found : nullptr;
}

std::optional<PatternBinding> BindPattern(const frame::FrameContext& context, const ModelDraw& draw, const PatternLook& look, bool* reading) {
  const PatternPicture* const picture = draw.pattern.picture;
  if (picture == nullptr) {
    return std::nullopt;
  }
  static bool said_parts = false;
  static bool said_maps = false;
  const FreeSlots free = FreeSlotsOf(draw);
  if (free.count == 0) {
    SayOnce(said_parts, "it is not drawn");
    return std::nullopt;
  }
  const auto bind = [&](uint32_t slot, TextureId texture, const Sampling& sampling) { return PatternSlot{slot, context.textures->Bind(context.commands, {texture, 0, sampling})}; };
  PatternBinding binding{.parts = bind(free.slots[0], picture->parts, kPointWrap)};
  uint32_t next = 1;
  bool found = binding.parts.texture.found;
  // The face first, as a pinata without its eyes looks worse than one that does not glow.
  for (const auto& [texture, slot] : {std::pair(picture->features, &binding.features), std::pair(picture->maps, &binding.maps)}) {
    if (!texture) {
      continue;
    }
    if (next == free.count) {
      SayOnce(said_maps, "its face, glow or metal is left out");
      break;
    }
    *slot = bind(free.slots[next++], texture, draw.pattern.sampling);
    found &= (*slot)->texture.found;
  }
  *reading = !found;
  if (!found) {
    return std::nullopt;
  }
  if (draw.pattern.metal > 0.0f && look.chrome) {
    if (const TextureBinding chrome = context.textures->Bind(context.commands, {look.chrome, 0, kLinearClamp}); chrome.found && chrome.kind == TextureKind::kCube) {
      binding.chrome = chrome;
    }
  }
  return binding;
}

void FillPatternConstants(const WornLook& worn, const PatternDraw& draw, const PatternBinding& binding, PatternConstants& constants) {
  const float blend = std::clamp(worn.blend, 0.0f, 1.0f);
  const PatternPicture& picture = *draw.picture;
  const TextureBinding& parts = binding.parts.texture;
  // A glow or a metal whose picture found no slot is none; one that is everywhere needs no picture.
  const PatternMode glow = binding.maps && draw.glows() ? picture.glow_mode : PatternMode::kNone;
  const bool metal = binding.chrome && (binding.maps || picture.metal_mode == PatternMode::kFull);
  constants.texture[0] = binding.parts.slot;
  constants.texture[1] = draw.uv_set;
  constants.texture[2] = PatternLevels(parts.width, parts.height);
  constants.texture[3] = (draw.sampling.u == Address::kWrap ? 0 : kPatternClampU) | (draw.sampling.v == Address::kWrap ? 0 : kPatternClampV);
  constants.maps[0] = binding.features ? binding.features->slot : 0;
  constants.maps[1] = uint32_t(binding.features ? picture.features_mode : PatternMode::kNone);
  constants.maps[2] = binding.maps ? binding.maps->slot : 0;
  constants.maps[3] = uint32_t(glow) | uint32_t(metal ? picture.metal_mode : PatternMode::kNone) << 8;
  constants.size[0] = float(parts.width);
  constants.size[1] = float(parts.height);
  constants.look[0] = blend;
  constants.look[1] = worn.look->keep_game_glow ? 1.0f : 1.0f - blend;
  constants.look[2] = glow != PatternMode::kNone ? draw.glow : 0.0f;
  constants.look[3] = metal ? draw.metal : 0.0f;
  constants.colours = worn.look->colours;
}

}  // namespace detip::native::render::models
