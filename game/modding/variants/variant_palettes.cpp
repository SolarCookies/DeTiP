#include "game/modding/variants/variant_palettes.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <format>
#include <map>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "fabric/game_api.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/avatar/avatar.h"
#include "game/modding/modding_handles.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_look_maker.h"
#include "game/modding/variants/variant_looks.h"
#include "game/modding/variants/variant_standins.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/render/render_device.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

namespace {

constexpr float kLongestTick = 0.25f;    // so a stall (a garden loading) does not jump a fade to its end
constexpr float kPictureSeconds = 0.1f;  // between two makings of the small pictures the lights and the bounce read

// tip.PatternModifier.
constexpr int64_t kEmissive = 0;
constexpr int64_t kMetallic = 1;

// What was changed of one pinata's look, for as long as it wears the requirement.
struct Changed {
  const Requirement* requirement = nullptr;
  std::map<uint8_t, uint32_t> colours;  // over its palette's
  std::optional<float> glow;            // in place of its pattern's
  std::optional<float> metal;
  bool look_is_old = false;      // since the look was made
  bool pictures_are_old = false;  // since the small pictures were
  float pictures_age = kPictureSeconds;
  std::unique_ptr<ChangingLook> changing;
  std::shared_ptr<const render::models::PatternLook> look;

  void Touch() { look_is_old = pictures_are_old = true; }
};

struct Table {
  std::shared_mutex mutex;            // the draws read `look` while the game's thread changes the rest
  std::map<uint64_t, Changed> looks;  // by the pinata's handle
  std::atomic<bool> any = false;
};

Table& ChangedLooks() {
  static Table table;
  return table;
}

// Text and numbers as the graphs have them -----------------------------------------------------------------------------

uint32_t ColourIn(const std::string& text) {
  const std::optional<uint32_t> colour = ColourOf(text);
  if (!colour) {
    throw std::runtime_error("\"" + text + "\" isn't a colour, \"#RRGGBB\"");
  }
  return *colour;
}

std::string TextOf(uint32_t colour) {
  return std::format("#{:06X}", colour & 0xFFFFFF);
}

uint8_t GreyIn(int64_t grey) {
  if (grey < 0 || grey > 255) {
    throw std::runtime_error("a grey is 0 to 255");
  }
  return static_cast<uint8_t>(grey);
}

uint32_t Byte(double value) {
  return static_cast<uint32_t>(std::clamp(value, 0.0, 1.0) * 255.0 + 0.5);
}

std::string Hsv(double hue, double saturation, double value) {
  const double sixth = std::fmod(std::fmod(hue, 360.0) + 360.0, 360.0) / 60.0;
  const double top = std::clamp(value, 0.0, 1.0);
  const double range = top * std::clamp(saturation, 0.0, 1.0);
  const double middle = range * (1.0 - std::abs(std::fmod(sixth, 2.0) - 1.0));
  const double table[6][3] = {{range, middle, 0}, {middle, range, 0}, {0, range, middle}, {0, middle, range}, {middle, 0, range}, {range, 0, middle}};
  const auto& rgb = table[std::min(static_cast<int>(sixth), 5)];
  const double least = top - range;
  return TextOf(Byte(rgb[0] + least) << 16 | Byte(rgb[1] + least) << 8 | Byte(rgb[2] + least));
}

std::string Mix(const std::string& from, const std::string& to, double amount) {
  const uint32_t first = ColourIn(from);
  const uint32_t second = ColourIn(to);
  const double share = std::clamp(amount, 0.0, 1.0);
  uint32_t mixed = 0;
  for (int shift = 16; shift >= 0; shift -= 8) {
    mixed |= Byte((first >> shift & 0xFF) / 255.0 * (1.0 - share) + (second >> shift & 0xFF) / 255.0 * share) << shift;
  }
  return TextOf(mixed);
}

// The pinatas ----------------------------------------------------------------------------------------------------------

// What a pinata wears; null for none, and for no pinata, which is the palette editor's.
const Requirement* WornBy(const fabric::Object& pinata) {
  const avatar::avatarInst_s* const inst = AvatarOfHandle(pinata.handle);
  return inst != nullptr ? RequirementShownBy(inst) : nullptr;
}

// Changes a pinata's look; `change` gets what was changed of it so far.
template <typename Change>
void ChangeLook(const fabric::Object& pinata, Change&& change) {
  if (!pinata) {
    return;
  }
  const Requirement* const requirement = WornBy(pinata);
  if (requirement == nullptr) {
    throw std::runtime_error("the pinata wears no palette");
  }
  Table& table = ChangedLooks();
  std::unique_lock lock(table.mutex);
  Changed& changed = table.looks[pinata.handle];
  if (changed.requirement != requirement) {
    changed = {.requirement = requirement};
  }
  change(changed);
  table.any = true;
}

std::string PaletteOf(const fabric::Object& pinata) {
  const Requirement* const requirement = WornBy(pinata);
  const Palette* const palette = requirement != nullptr ? LoadedVariantAssets().FindPalette(requirement->palette) : nullptr;
  return palette != nullptr ? palette->path : std::string();
}

// A grey's colour on the pinata now; empty for none.
std::string ColourOn(const fabric::Object& pinata, int64_t grey) {
  const uint8_t which = GreyIn(grey);
  const Requirement* const requirement = WornBy(pinata);
  if (requirement == nullptr) {
    return {};
  }
  Table& table = ChangedLooks();
  std::shared_lock lock(table.mutex);
  if (const auto changed = table.looks.find(pinata.handle); changed != table.looks.end() && changed->second.requirement == requirement) {
    if (const auto colour = changed->second.colours.find(which); colour != changed->second.colours.end()) {
      return TextOf(colour->second);
    }
  }
  const Palette* const palette = LoadedVariantAssets().FindPalette(requirement->palette);
  const auto colour = palette != nullptr ? palette->colours.find(which) : std::map<uint8_t, uint32_t>::const_iterator();
  return palette != nullptr && colour != palette->colours.end() ? TextOf(colour->second) : std::string();
}

void SetColourOn(const fabric::Object& pinata, int64_t grey, const std::string& colour) {
  const uint8_t which = GreyIn(grey);
  const uint32_t rgb = ColourIn(colour);
  ChangeLook(pinata, [&](Changed& changed) {
    if (const auto [at, fresh] = changed.colours.try_emplace(which, rgb); fresh || std::exchange(at->second, rgb) != rgb) {
      changed.Touch();
    }
  });
}

void SetModifierOn(const fabric::Object& pinata, int64_t modifier, double amount) {
  if (modifier != kEmissive && modifier != kMetallic) {
    throw std::runtime_error("a pattern modifier is tip.PatternModifier.Emissive or Metallic");
  }
  ChangeLook(pinata, [&](Changed& changed) {
    std::optional<float>& strength = modifier == kEmissive ? changed.glow : changed.metal;
    const float now = static_cast<float>(amount);
    changed.look_is_old |= std::exchange(strength, now) != now;
  });
}

// Components on the game's own pinatas are not there yet, so there is nothing whose exposed value could change.
void SetExposed(const fabric::Object&, const std::string& key, const std::string&) {
  static bool said = false;
  if (!std::exchange(said, true)) {
    platform::LogInfo("variants: a graph sets \"{}\" of a pattern's components, which are not drawn yet", key);
  }
}

fabric::Namespace& Tip() {
  static fabric::Namespace tip("tip");
  return tip;
}

const fabric::Event& PaletteTick() {
  static const fabric::Event event = Tip().Event("palette_tick");
  return event;
}

// The pinatas that wear a palette, in the same order in every run: the custom variants wherever they are, by their ids, then
// what else wears a mod's look in the scene shown (a look in the place of the game's, a competitor), in the scene's order. A
// menu's or a bedroom's stand in shows its pinata's colours and is not told on its own.
std::vector<uint64_t> PaletteWearers() {
  std::vector<uint64_t> wearers;
  for (const avatar::avatarInst_s* const pinata : VariantWearers()) {
    wearers.push_back(HandleOf(pinata));
  }
  const app::appScene_s* const scene = app::appSceneGetActiveScene();
  for (ds::dsLinkedListNode_s* node = scene != nullptr ? app::appSceneGetFirstAvatarNode(scene) : nullptr; node != nullptr; node = node->nextPtr) {
    const avatar::avatarInst_s* const inst = avatar::avatarInstFromListNode(node);
    const std::optional<StandIn> stands = StandInOf(inst);
    if ((!stands || stands->pinata == nullptr) && VariantWornBy(inst) == nullptr && RequirementShownBy(inst) != nullptr) {
      wearers.push_back(HandleOf(inst));
    }
  }
  return wearers;
}

void TellGraphs(float seconds) {
  if (!PaletteTick().HasListeners()) {
    return;
  }
  for (const uint64_t handle : PaletteWearers()) {
    if (const avatar::avatarInst_s* const pinata = AvatarOfHandle(handle); pinata != nullptr) {  // a graph may have removed it
      const fabric::Object object = ObjectOf(pinata);
      PaletteTick().Fire(PaletteOf(object), object, seconds);
    }
  }
}

// The pinata's look as it was changed, made again when that is not the look it has.
void MakeChangedLook(uint64_t handle, Changed& changed, float seconds) {
  if (changed.changing == nullptr) {
    render::Renderer* const renderer = render::renderDeviceRenderer();
    std::shared_ptr<const MadeLook> made = LookOf(*changed.requirement);
    if (renderer == nullptr || made == nullptr) {
      return;
    }
    changed.changing = std::make_unique<ChangingLook>(*renderer, std::move(made), std::format("{} of {:x}", changed.requirement->palette, handle & 0xFFFF));
  }
  if (std::exchange(changed.look_is_old, false)) {
    std::map<uint8_t, uint32_t> colours = changed.colours;
    if (const Palette* const palette = LoadedVariantAssets().FindPalette(changed.requirement->palette); palette != nullptr) {
      colours.insert(palette->colours.begin(), palette->colours.end());  // the changed ones stay
    }
    changed.look = changed.changing->In(colours, changed.glow, changed.metal);
  }
  changed.pictures_age += seconds;
  if (changed.pictures_are_old && changed.pictures_age >= kPictureSeconds) {
    changed.changing->RefreshPictures();
    changed.pictures_are_old = false;
    changed.pictures_age = 0.0f;
  }
}

}  // namespace

void DeclarePalettes() {
  using fabric::Object;
  fabric::Namespace& tip = Tip();
  // Every frame, for each pinata that wears the palette: the seconds since the last one. A palette's On Tick.
  PaletteTick();
  tip.Args("palette_tick", {"palette:string", "pinata:Avatar", "seconds:float"});

  fabric::TypeDef& avatar = tip.Type("Avatar");
  avatar.Method("palette", PaletteOf);
  avatar.Pure("palette").Describe("palette", "The Pinata Palette the pinata wears (a custom variant's, or one in place of the game's looks), empty for none.");

  tip.Function("palette_colour", ColourOn);
  tip.Args("palette_colour", {"pinata:Avatar?", "grey"});
  tip.Pure("palette_colour").Describe("palette_colour", "A grey's colour on the pinata now, \"#RRGGBB\": what its palette's graph set, else its palette's; empty for none.");
  tip.Function("set_palette_colour", SetColourOn);
  tip.Args("set_palette_colour", {"pinata:Avatar?", "grey", "colour"});
  tip.Describe("set_palette_colour", "Sets a grey's colour (\"#RRGGBB\") on the pinata alone, over its palette's, while it wears it.");
  tip.Function("reset_palette_colours", [](Object pinata) {
    ChangeLook(pinata, [](Changed& changed) {
      if (!std::exchange(changed.colours, {}).empty()) {
        changed.Touch();
      }
    });
  });
  tip.Args("reset_palette_colours", {"pinata:Avatar?"});
  tip.Describe("reset_palette_colours", "Gives the pinata its palette's own colours again.");
  tip.Function("set_exposed", SetExposed);
  tip.Args("set_exposed", {"pinata:Avatar?", "key", "value"});
  tip.Describe("set_exposed", "Sets an exposed property of the pinata's pattern's patches on it alone, now: its component and name (\"Fire/colour\"), or with its patch first; the value as JSON, or plain text for a string (\"#FF4020\").");

  tip.Enum("PatternModifier", {{"Emissive", kEmissive}, {"Metallic", kMetallic}});
  tip.Function("set_pattern_modifier", SetModifierOn);
  tip.Args("set_pattern_modifier", {"pinata:Avatar?", "modifier:PatternModifier", "amount:float"});
  tip.Describe("set_pattern_modifier", "Sets how strong the pinata's pattern's Emissive (its brightness) or Metallic (0 to 1) modifiers are, on every slot that has one, on that pinata alone, in place of the pattern's.");
  tip.Function("reset_pattern_modifiers", [](Object pinata) {
    ChangeLook(pinata, [](Changed& changed) {
      changed.look_is_old |= changed.glow.has_value() || changed.metal.has_value();
      changed.glow.reset();
      changed.metal.reset();
    });
  });
  tip.Args("reset_pattern_modifiers", {"pinata:Avatar?"});
  tip.Describe("reset_pattern_modifiers", "Gives the pinata its pattern's own modifier strengths again.");

  tip.Function("colour_hsv", Hsv);
  tip.Args("colour_hsv", {"hue", "saturation", "value"});
  tip.Pure("colour_hsv").Describe("colour_hsv", "A colour, \"#RRGGBB\", from its hue in degrees (0 red, 120 green, 240 blue, going round), its saturation and its value, each 0 to 1.");
  tip.Function("mix_colours", Mix);
  tip.Args("mix_colours", {"from", "to", "amount"});
  tip.Pure("mix_colours").Describe("mix_colours", "The colour `amount` (0 to 1) of the way from one colour to the other, each \"#RRGGBB\".");
}

void TickPalettes(float seconds) {
  if (LoadedVariantAssets().requirements.empty()) {
    return;
  }
  const float step = std::clamp(seconds, 0.0f, kLongestTick);
  TellGraphs(step);
  Table& table = ChangedLooks();
  if (!table.any) {
    return;
  }
  std::unique_lock lock(table.mutex);
  std::erase_if(table.looks, [](const auto& entry) {
    const avatar::avatarInst_s* const pinata = AvatarOfHandle(entry.first);
    return pinata == nullptr || RequirementShownBy(pinata) != entry.second.requirement;
  });
  for (auto& [handle, changed] : table.looks) {
    MakeChangedLook(handle, changed, step);
  }
  table.any = !table.looks.empty();
}

std::shared_ptr<const render::models::PatternLook> ChangedLookOf(const avatar::avatarInst_s* inst, const Requirement& requirement) {
  Table& table = ChangedLooks();
  if (!table.any) {
    return nullptr;
  }
  std::shared_lock lock(table.mutex);
  const auto found = table.looks.find(HandleOf(inst));
  return found != table.looks.end() && found->second.requirement == &requirement ? found->second.look : nullptr;
}

}  // namespace detip::native::modding::variants
