#include "game/modding/variants/variant_look_maker.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <functional>
#include <mutex>
#include <utility>

#include "fabric/content/content.h"
#include "game/modding/variants/variant_pictures.h"
#include "game/render/render_device.h"
#include "platform/platform_log.h"
#include "render/renderer.h"

namespace detip::native::modding::variants {

namespace {

namespace fs = std::filesystem;

// The cube the game's own shiny things reflect, first of the reading glasses' textures (aid_texture_pinata_shared_089377b0).
constexpr render::Aid kChromeAid = 0x0216C5E779972658;
// The most a picture for the ray traced lights and the bounce is wide: what their own copies of it are (raytracing/
// ray_emitters.h).
constexpr uint32_t kSmall = 128;

// A picture on the graphics card, let go with the last look that shows it, and what its reading keeps small for the pictures
// made of it. Only the renderer's worker touches `small`, and it reads the pictures in the order they were made
// (render/textures/pattern_textures.h), so one made of others comes after them.
template <typename Picture>
class SourceTexture {
 public:
  // `read` is called on the worker, and again whenever the largest size of the patterns changes.
  SourceTexture(render::Renderer& renderer, const std::string& name, std::function<std::optional<Picture>()> read) : small_(std::make_shared<Picture>()), id_(renderer.CreatePatternTexture(name, [small = small_, read = std::move(read)]() -> std::optional<render::PatternTextures::Picture> {
    std::optional<Picture> picture = read();
    if (!picture) {
      return std::nullopt;
    }
    *small = render::HeldTo(*picture, kSmall);
    return std::move(*picture);
  })) {}
  ~SourceTexture() {
    if (render::Renderer* const renderer = render::renderDeviceRenderer(); renderer != nullptr) {
      renderer->ReleasePatternTexture(id_);
    }
  }
  SourceTexture(const SourceTexture&) = delete;
  SourceTexture& operator=(const SourceTexture&) = delete;

  render::TextureId id() const { return id_; }
  // Read again, and drawn as it was until then.
  void Refresh() const {
    if (render::Renderer* const renderer = render::renderDeviceRenderer(); renderer != nullptr) {
      renderer->RefreshPatternTexture(id_);
    }
  }
  std::shared_ptr<const Picture> small() const { return small_; }

 private:
  std::shared_ptr<Picture> small_;
  render::TextureId id_;
};
using PartTexture = SourceTexture<render::PartPicture>;
using MapTexture = SourceTexture<render::MapPicture>;

// The texture of this name while a look still shows it, else a new one.
template <typename Texture, typename Read>
std::shared_ptr<const Texture> SharedTexture(render::Renderer& renderer, const std::string& name, Read&& read) {
  static std::mutex mutex;
  static std::map<std::string, std::weak_ptr<const Texture>> textures;
  std::lock_guard lock(mutex);
  std::weak_ptr<const Texture>& held = textures[name];
  std::shared_ptr<const Texture> texture = held.lock();
  if (!texture) {
    texture = std::make_shared<const Texture>(renderer, name, std::forward<Read>(read));
    held = texture;
  }
  return texture;
}

// A modifier's picture; a clear one, which shows nothing, when its file went since it was checked, so the rest of the look is
// still drawn.
render::MapPicture MapOf(const std::string& texture) {
  std::string why = texture + " is not there";
  const std::optional<fs::path> file = fabric::content::TexturePictureOf(texture);
  std::optional<render::MapPicture> map = file ? ReadMap(*file, &why) : std::nullopt;
  if (!map) {
    platform::LogWarn("variants: {}", why);
    return {.width = 1, .height = 1, .rgba = {0, 0, 0, 0}};
  }
  return std::move(*map);
}

render::models::PatternMode ModeOf(ModifierMode mode) {
  switch (mode) {
    case ModifierMode::kMask: return render::models::PatternMode::kMask;
    case ModifierMode::kColour: return render::models::PatternMode::kColour;
    case ModifierMode::kFull: return render::models::PatternMode::kFull;
  }
  return render::models::PatternMode::kNone;
}

// The modifiers of a pattern's slot; none when it has none.
SlotModifiers ModifiersOf(const Pattern& pattern, const std::string& slot) {
  const auto found = std::ranges::find_if(pattern.modifiers, [&](const auto& entry) { return Lowered(entry.first) == Lowered(slot); });
  SlotModifiers modifiers = found != pattern.modifiers.end() ? found->second : SlotModifiers{};
  if (modifiers.emissive && modifiers.emissive->amount <= 0.0f) {
    modifiers.emissive.reset();
  }
  if (modifiers.metallic && modifiers.metallic->amount <= 0.0f) {
    modifiers.metallic.reset();
  }
  return modifiers;
}

// The texture's id, kept with the look.
template <typename Texture>
render::TextureId Keep(MadeLook& made, std::shared_ptr<const Texture> texture) {
  const render::TextureId id = texture->id();
  made.textures.push_back(std::move(texture));
  return id;
}

// One slot of a pattern in the look's colours.
void AddPicture(render::Renderer& renderer, const Pattern& pattern, const std::string& palette, const std::string& slot, const std::string& texture, const fs::path& file, MadeLook& made) {
  using render::models::PatternMode;
  render::models::PatternPicture picture{.slot = slot};
  const auto parts = SharedTexture<PartTexture>(renderer, texture, [file] {
    std::string why;
    std::optional<render::PartPicture> read = ReadParts(file, &why);
    if (!read) {
      platform::LogWarn("variants: {}", why);
    }
    return read;
  });
  picture.parts = Keep(made, parts);
  SlotSources sources{.parts = parts->small()};

  const SlotModifiers modifiers = ModifiersOf(pattern, slot);
  if (modifiers.features) {
    picture.features_mode = ModeOf(modifiers.features->mode);
    picture.features = Keep(made, SharedTexture<MapTexture>(renderer, modifiers.features->texture + " (the face)", [from = modifiers.features->texture] { return std::optional(MapOf(from)); }));
  }
  const bool metal_mask = modifiers.metallic && modifiers.metallic->mode == ModifierMode::kMask;
  const bool glow_coloured = modifiers.emissive && modifiers.emissive->mode == ModifierMode::kColour;
  if (modifiers.metallic) {
    picture.metal_mode = ModeOf(modifiers.metallic->mode);
    picture.metal = modifiers.metallic->amount;
    made.look.chrome = ChromeCube(renderer);
  }
  const std::string of = pattern.path + " " + slot;
  const std::string in = palette + " on " + slot;
  if (modifiers.emissive || metal_mask) {
    const std::string glow = modifiers.emissive ? modifiers.emissive->texture : std::string();
    const std::string metal = metal_mask ? modifiers.metallic->texture : std::string();
    const auto maps = SharedTexture<MapTexture>(renderer, of + " (glow and metal)", [glow, glow_coloured, metal] {
      const std::optional<render::MapPicture> glow_map = glow.empty() ? std::nullopt : std::optional(MapOf(glow));
      const std::optional<render::MapPicture> metal_map = metal.empty() ? std::nullopt : std::optional(MapOf(metal));
      return std::optional(PackedMaps(glow_map ? &*glow_map : nullptr, glow_coloured, metal_map ? &*metal_map : nullptr));
    });
    picture.maps = Keep(made, maps);
    if (modifiers.emissive) {
      picture.glow_mode = ModeOf(modifiers.emissive->mode);
      picture.glow = modifiers.emissive->amount;
      sources.maps = maps->small();
      sources.glow_coloured = glow_coloured;
      picture.light = Keep(made, SharedTexture<MapTexture>(renderer, in + " (its light)", [parts = parts->small(), maps = maps->small(), colours = made.look.colours, glow_coloured] { return std::optional(GlowDrawn(*parts, colours, *maps, glow_coloured)); }));
    }
  }
  picture.surface = Keep(made, SharedTexture<MapTexture>(renderer, in + " (its surface)", [parts = parts->small(), colours = made.look.colours] { return std::optional(Coloured(*parts, colours)); }));
  made.look.pictures.push_back(std::move(picture));
  made.sources.push_back(std::move(sources));
}

std::array<float, 3> Channels(uint32_t rgb) {
  return {static_cast<float>(rgb >> 16 & 0xFF) / 255.0f, static_cast<float>(rgb >> 8 & 0xFF) / 255.0f, static_cast<float>(rgb & 0xFF) / 255.0f};
}

}  // namespace

render::TextureId ChromeCube(render::Renderer& renderer) { return renderer.FindTexture(kChromeAid); }

std::shared_ptr<const MadeLook> MakeLook(render::Renderer& renderer, const VariantAssets& assets, const Requirement& requirement) {
  const Pattern* const pattern = assets.FindPattern(requirement.pattern);
  const Palette* const palette = assets.FindPalette(requirement.palette);
  if (pattern == nullptr || palette == nullptr) {
    return nullptr;
  }
  // The parts of a pattern are the greys of all its pictures: a palette colours a grey alike in every slot.
  std::vector<uint8_t> greys;
  std::vector<std::pair<const std::pair<std::string, std::string>*, fs::path>> slots;
  for (const auto& slot : pattern->slots) {
    if (const std::optional<fs::path> file = fabric::content::TexturePictureOf(slot.second); file) {  // else it went since its check
      const PictureInfo info = PictureInfoOf(*file);
      greys.insert(greys.end(), info.greys.begin(), info.greys.end());
      slots.emplace_back(&slot, *file);
    }
  }
  if (slots.empty()) {
    return nullptr;
  }
  std::ranges::sort(greys);
  greys.erase(std::ranges::unique(greys).begin(), greys.end());
  auto made = std::make_shared<MadeLook>();
  made->look.colours = PaletteRow(greys, palette->colours);
  made->greys = std::move(greys);
  made->look.keep_game_glow = pattern->keep_game_glow;
  made->look.own_wild = requirement.replaces == Replaces::kWild;
  made->look.own_velvet = requirement.velvet.has_value();
  made->look.velvet = Channels(requirement.velvet.value_or(0xFFFFFF));
  for (const auto& [slot, file] : slots) {
    AddPicture(renderer, *pattern, palette->path, slot->first, slot->second, file, *made);
  }
  return made;
}

// The colours the small pictures are made in, which the worker takes as it makes them, and the textures: for each of the
// look's pictures its light, null without a glow, and its surface.
struct ChangingLook::Pictures {
  std::mutex mutex;
  std::array<uint32_t, 256> colours{};
  std::vector<std::shared_ptr<const MapTexture>> lights;
  std::vector<std::shared_ptr<const MapTexture>> surfaces;
};

ChangingLook::ChangingLook(render::Renderer& renderer, std::shared_ptr<const MadeLook> of, const std::string& name) : of_(std::move(of)), pictures_(std::make_shared<Pictures>()) {
  pictures_->colours = of_->look.colours;
  // The textures' readers know the pictures only while there are any, as the pictures hold the textures.
  const auto colours = [held = std::weak_ptr(pictures_)]() -> std::optional<std::array<uint32_t, 256>> {
    const std::shared_ptr<Pictures> pictures = held.lock();
    if (!pictures) {
      return std::nullopt;
    }
    std::lock_guard lock(pictures->mutex);
    return pictures->colours;
  };
  const auto made = [](const std::optional<std::array<uint32_t, 256>>& in, auto&& make) { return in ? std::optional<render::MapPicture>(make(*in)) : std::nullopt; };
  for (size_t i = 0; i < of_->sources.size(); ++i) {
    const SlotSources& sources = of_->sources[i];
    const std::string slot = name + " on " + of_->look.pictures[i].slot;
    pictures_->lights.push_back(sources.maps == nullptr ? nullptr : std::make_shared<const MapTexture>(renderer, slot + " (its changing light)", [sources, colours, made] { return made(colours(), [&](const auto& in) { return GlowDrawn(*sources.parts, in, *sources.maps, sources.glow_coloured); }); }));
    pictures_->surfaces.push_back(std::make_shared<const MapTexture>(renderer, slot + " (its changing surface)", [sources, colours, made] { return made(colours(), [&](const auto& in) { return Coloured(*sources.parts, in); }); }));
  }
}

std::shared_ptr<const render::models::PatternLook> ChangingLook::In(const std::map<uint8_t, uint32_t>& colours, std::optional<float> glow, std::optional<float> metal) {
  struct Kept {
    render::models::PatternLook look;
    std::shared_ptr<const MadeLook> of;
    std::shared_ptr<Pictures> pictures;
  };
  const auto kept = std::make_shared<Kept>(Kept{of_->look, of_, pictures_});
  kept->look.colours = PaletteRow(of_->greys, colours);
  for (size_t i = 0; i < kept->look.pictures.size(); ++i) {
    render::models::PatternPicture& picture = kept->look.pictures[i];
    if (picture.glow_mode != render::models::PatternMode::kNone) {
      picture.glow = std::max(glow.value_or(picture.glow), 0.0f);
    }
    if (picture.metal_mode != render::models::PatternMode::kNone) {
      picture.metal = std::clamp(metal.value_or(picture.metal), 0.0f, 1.0f);
    }
    if (pictures_->lights[i] != nullptr) {
      picture.light = pictures_->lights[i]->id();
    }
    picture.surface = pictures_->surfaces[i]->id();
  }
  std::lock_guard lock(pictures_->mutex);
  pictures_->colours = kept->look.colours;
  return {kept, &kept->look};
}

void ChangingLook::RefreshPictures() {
  for (const auto* const textures : {&pictures_->lights, &pictures_->surfaces}) {
    for (const std::shared_ptr<const MapTexture>& texture : *textures) {
      if (texture != nullptr) {
        texture->Refresh();
      }
    }
  }
}

}  // namespace detip::native::modding::variants
