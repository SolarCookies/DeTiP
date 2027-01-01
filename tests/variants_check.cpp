// variants_check: the asset kinds of a mod's custom variant and what the game makes of them (docs/native_fabric_variants.md
// 2 and 4.2), through the fabric as the game loads mods, without a window:
//
// * a mod written here loads with every value its files hold and the default of every one they leave out;
// * each file broken in one way is refused with the reason, and the rest of its mod loads;
// * the levels of a part picture hold only the picture's own greys, each texel the commonest of the four below it;
// * a palette gives each of the 256 greys the colour of the nearest one the pattern uses;
// * the functions of the palettes' graphs are declared without a word from the fabric, and recolour a pinata;
// * a mod's material (section 16) reads with its textures, colours, grey and coats, and one that is not drawn says why;
// * a coat covers the texture slots it names and no other.
//
// Usage: variants_check [<folder of mods>]. With the old build's mods in the folder (BunnycombVariants, FireBunny, MyMod
// and BetterBat) theirs are read too and held against what their files say, BetterBat's rainbow runs, and the time and the memory of their pictures
// are printed. Exits 0 when everything holds, 1 when anything does not.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <stb_image_write.h>

#include "fabric/content/content.h"
#include "fabric/fabric.h"
#include "fabric/report.h"
#include "game/modding/materials/material_asset.h"
#include "game/modding/modding_handles.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_pictures.h"
#include "game/modding/variants/variant_palettes.h"
#include "render/models/model_coats.h"
#include "render/models/model_materials.h"
#include "render/textures/pattern_textures.h"
#include "tests/variants_stand_in.h"

namespace {

namespace fs = std::filesystem;
namespace fabric = detip::native::fabric;
namespace variants = detip::native::modding::variants;
namespace render = detip::native::render;
namespace models = detip::native::render::models;

int gFailures = 0;

void Check(bool holds, std::string_view what) {
  if (!holds) {
    ++gFailures;
    std::printf("FAILED: %.*s\n", int(what.size()), what.data());
  }
}

void Write(const fs::path& file, std::string_view text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// A picture of 8 by 8 texels in two greys, or in a colour when `red` differs.
void WritePicture(const fs::path& file, uint8_t red, uint8_t other) {
  constexpr int kSide = 8;
  std::vector<uint8_t> rgb;
  for (int texel = 0; texel < kSide * kSide; ++texel) {
    const uint8_t grey = texel % kSide < kSide / 2 ? 10 : other;
    rgb.insert(rgb.end(), {texel == 0 ? red : grey, grey, grey});
  }
  fs::create_directories(file.parent_path());
  std::ofstream stream(file, std::ios::binary);
  const auto write = [](void* to, void* bytes, int size) { static_cast<std::ofstream*>(to)->write(static_cast<const char*>(bytes), size); };
  stbi_write_png_to_func(write, &stream, kSide, kSide, 3, rgb.data(), kSide * 3);
}

// A file of the test mod that must not load, and a part of the reason.
struct Broken {
  const char* name;
  const char* json;
  const char* reason;
};

constexpr Broken kBroken[] = {
    {"NoPinata", R"({"asset": "pinata_pattern", "model": "m", "slots": [["swap", "Test/Parts"]]})", "does not say which pinata it is for"},
    {"NoModel", R"({"asset": "pinata_pattern", "pinata": "rabbit", "slots": [["swap", "Test/Parts"]]})", "does not name the pinata's model"},
    {"NoSlots", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m"})", "has no slot"},
    {"NoPicture", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m", "slots": [["swap", null]]})", "the slot swap has no picture"},
    {"MissingPicture", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m", "slots": [["swap", "Test/Nowhere"]]})", "picture cannot be read"},
    {"ColourPicture", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m", "slots": [["swap", "Test/Coloured"]]})", "is not grey"},
    {"NoMask", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m", "slots": [["swap", "Test/Parts"]], "modifiers": [["swap", {"emissive": true}]]})", "Emissive modifier has no texture"},
    {"NoPattern", R"({"asset": "pinata_palette", "colours": [["10", "#FF0000"]]})", "does not say which pattern it colours"},
    {"BadGrey", R"({"asset": "pinata_palette", "pattern": "Test/Pattern", "colours": [["256", "#FF0000"]]})", "\"256\" is not a grey"},
    {"BadColour", R"({"asset": "pinata_palette", "pattern": "Test/Pattern", "colours": [["10", "red"]]})", "colour of the grey 10 is not"},
    {"NoItem", R"({"asset": "variant_requirement", "pinata": "rabbit", "pattern": "Test/Pattern", "palette": "Test/Palette"})", "does not say what the pinata eats"},
    {"NothingToWear", R"({"asset": "variant_requirement", "pinata": "rabbit", "item": "poppy", "palette": "Test/Palette"})", "has no pattern to wear"},
    {"NoPalette", R"({"asset": "variant_requirement", "pinata": "rabbit", "item": "poppy", "pattern": "Test/Pattern"})", "has no palette"},
    {"ReplacedByNothing", R"({"asset": "variant_requirement", "pinata": "rabbit", "replaces": "Variant1", "replace_item": true, "pattern": "Test/Pattern", "palette": "Test/Palette"})", "without saying what the pinata eats"},
    {"BadVelvet", R"({"asset": "variant_requirement", "pinata": "rabbit", "item": "poppy", "pattern": "Test/Pattern", "palette": "Test/Palette", "own_velvet": true, "velvet": "pink"})", "velvet colour"},
    {"ForNobody", R"({"asset": "variant_requirement", "given": true, "material": "Test/Coat"})", "does not say which pinata"},
};

// The mod every value and default is read from, beside the broken files.
void WriteTestMod(const fs::path& mods) {
  const fs::path content = mods / "Test" / "content";
  Write(mods / "Test" / "mod.toml", "name = \"Test\"\nversion = \"1.0.0\"\n");
  Write(content / "Parts.json", R"({"asset": "texture"})");
  WritePicture(content / "Parts.png", 10, 200);
  Write(content / "Coloured.json", R"({"asset": "texture"})");
  WritePicture(content / "Coloured.png", 90, 200);
  Write(content / "Pattern.json", R"({"asset": "pinata_pattern", "pinata": "rabbit", "model": "m", "slots": [["swap", "Test/Parts"]], "modifiers": [["swap", {"emissive": true, "emissive_texture": "Test/Parts", "emissive_amount": 2.5, "metallic": true, "metallic_type": "Full", "metallic_amount": 3.0, "features": false}]], "keep_game_glow": true})");
  Write(content / "Palette.json", R"({"asset": "pinata_palette", "pattern": "Test/Pattern", "colours": [["10", "#112233"], ["200", "#FF8000"]]})");
  Write(content / "Sub" / "New.json", R"({"asset": "variant_requirement", "pinata": "rabbit", "item": "poppy", "pattern": "Test/Pattern", "palette": "Test/Palette"})");
  Write(content / "Given.json", R"({"asset": "variant_requirement", "pinatas": ["all"], "given": true, "material": "Test/Coat", "name": "Big {species}", "names": [["german", "Gro\u00dfer {species}"]], "scale": 9, "price": 2, "immune": ["Fights", "Ruffians"], "wildcard": "Traded", "famous": true, "resident": true, "for_each_garden": 1})");
  Write(content / "Wild.json", R"({"asset": "variant_requirement", "pinata": "rabbit", "replaces": "Wild", "pattern": "Test/Pattern", "palette": "Test/Palette", "own_velvet": true, "velvet": "#0000FF"})");
  Write(content / "Unknown.json", R"({"asset": "variant_requirement", "pinata": "rabbit", "replaces": "Variant9", "item": "Sweet_bad", "add_to_diet": true, "fed_only": true, "pattern": "test/pattern", "palette": "Test/Palette"})");
  Write(content / "OddTraits.json", R"({"asset": "variant_requirement", "pinata": "rabbit", "given": true, "material": "Test/Coat", "immune": ["Rain", "Sickness"], "wildcard": "Bought"})");
  for (const Broken& broken : kBroken) {
    Write(content / "Broken" / (std::string(broken.name) + ".json"), broken.json);
  }
}

bool Said(std::string_view asset, std::string_view text) {
  return std::ranges::any_of(fabric::Problems(), [&](const fabric::Problem& problem) { return problem.asset == asset && problem.text.contains(text); });
}

void CheckTestMod() {
  const variants::VariantAssets& assets = variants::LoadedVariantAssets();
  const variants::Pattern* const pattern = assets.FindPattern("Test/Pattern");
  Check(pattern != nullptr, "Test/Pattern loads");
  if (pattern != nullptr) {
    Check(pattern->pinata == "rabbit" && pattern->model == "m" && pattern->keep_game_glow, "the pattern's species, model and glow");
    Check(pattern->slots == std::vector<std::pair<std::string, std::string>>{{"swap", "Test/Parts"}}, "the pattern's slot");
    const auto swap = pattern->modifiers.find("swap");
    Check(swap != pattern->modifiers.end(), "the pattern's modifiers");
    if (swap != pattern->modifiers.end()) {
      const variants::SlotModifiers& held = swap->second;
      Check(held.emissive && held.emissive->mode == variants::ModifierMode::kMask && held.emissive->amount == 2.5f && held.emissive->texture == "Test/Parts", "an emissive modifier without a type is a mask, its amount without a limit");
      Check(held.metallic && held.metallic->mode == variants::ModifierMode::kFull && held.metallic->amount == 1.0f, "a metallic modifier's amount is held at 1");
      Check(!held.features, "a modifier that is off is none");
    }
  }
  const variants::Palette* const palette = assets.FindPalette("test/palette");
  Check(palette != nullptr && palette->colours == std::map<uint8_t, uint32_t>{{10, 0x112233}, {200, 0xFF8000}}, "the palette's colours, found without case");
  const variants::Requirement* const fresh = assets.FindRequirement("Test/Sub/New");
  Check(fresh != nullptr && fresh->replaces == variants::Replaces::kNew && fresh->item == "poppy" && !fresh->add_to_diet && !fresh->velvet, "a requirement without a look is a new variant, its velvet the game's");
  if (fresh != nullptr) {
    const variants::VariantTraits& plain = fresh->traits;
    Check(plain.scale == 1.0f && plain.price == 1.0f && plain.immune == 0 && plain.wildcard == variants::WildcardKind::kNone && !plain.famous && !plain.resident && plain.for_each_garden == 0 && plain.name.empty(), "a variant that says nothing of it is no more than its colours");
  }
  const variants::Requirement* const given = assets.FindRequirement("Test/Given");
  Check(given != nullptr && given->given && given->pinatas == std::vector<std::string>{"all"} && given->pattern.empty(), "a given variant of every species needs no meal and no pattern");
  if (given != nullptr) {
    const variants::VariantTraits& traits = given->traits;
    Check(traits.material == "Test/Coat" && traits.name == "Big {species}" && traits.names.size() == 1 && traits.names[0].first == "german", "its material and its names");
    Check(traits.scale == variants::kMostScale && traits.price == 2.0f && traits.for_each_garden == 1, "its size held at the most, its price and how many there may be");
    Check(traits.immune == 5 && traits.wildcard == variants::WildcardKind::kTraded && traits.famous && traits.resident, "what leaves it alone, its wildcard and its marks");
  }
  const variants::Requirement* const odd = assets.FindRequirement("Test/OddTraits");
  Check(odd != nullptr && odd->traits.immune == 2 && odd->traits.wildcard == variants::WildcardKind::kNone, "an immunity and a wildcard that are not known count as none");
  const variants::Requirement* const wild = assets.FindRequirement("Test/Wild");
  Check(wild != nullptr && wild->replaces == variants::Replaces::kWild && wild->velvet == 0x0000FFu, "a requirement in the wild look's place, in its own velvet");
  const variants::Requirement* const unknown = assets.FindRequirement("Test/Unknown");
  Check(unknown != nullptr && unknown->replaces == variants::Replaces::kNew && unknown->add_to_diet && unknown->fed_only, "a look that is not known reads as a new variant");
  for (const Broken& broken : kBroken) {
    const std::string path = std::string("Test/Broken/") + broken.name;
    Check(assets.FindPattern(path) == nullptr && assets.FindPalette(path) == nullptr && assets.FindRequirement(path) == nullptr, path + " is refused");
    Check(Said(path, broken.reason), std::format("{} says \"{}\"", path, broken.reason));
  }
}

// Every texel of every level against its four below, the slow way.
void CheckLevels(const std::string& name, const std::vector<render::PartPicture>& levels) {
  Check(levels.size() == render::PatternLevels(levels[0].width, levels[0].height), name + ": the levels go down to one texel");
  for (size_t level = 1; level < levels.size(); ++level) {
    const render::PartPicture& to = levels[level];
    const render::PartPicture& from = levels[level - 1];
    size_t wrong = 0;
    for (uint32_t y = 0; y < to.height; ++y) {
      for (uint32_t x = 0; x < to.width; ++x) {
        uint8_t four[4];
        for (uint32_t k = 0; k < 4; ++k) {
          four[k] = from.parts[size_t{std::min(y * 2 + k / 2, from.height - 1)} * from.width + std::min(x * 2 + k % 2, from.width - 1)];
        }
        const uint8_t commonest = *std::ranges::max_element(four, {}, [&](uint8_t grey) { return std::ranges::count(four, grey); });
        wrong += to.parts[size_t{y} * to.width + x] != commonest ? 1 : 0;
      }
    }
    Check(wrong == 0, std::format("{}: level {} takes the commonest of each four ({} texels do not)", name, level, wrong));
  }
}

void CheckPalettes() {
  const std::array<uint32_t, 256> row = variants::PaletteRow({10, 100, 200}, {{10, 0x112233}, {200, 0xFF8000}});
  Check(row[0] == 0xFF332211u && row[10] == 0xFF332211u && row[54] == 0xFF332211u, "a grey takes the nearest part's colour");
  Check(row[56] == 0xFF000000u && row[100] == 0xFF000000u, "a part without a colour is black");
  Check(row[255] == 0xFF0080FFu, "red is in the low byte");
}

// The small pictures the renderer reads beside the parts, by hand.
void CheckMaps() {
  const render::MapPicture mask{.width = 2, .height = 1, .rgba = {255, 0, 0, 0, 51, 9, 9, 9}};
  const render::MapPicture metal{.width = 1, .height = 1, .rgba = {100, 0, 0, 0}};
  Check(variants::PackedMaps(&mask, false, &metal).rgba == std::vector<uint8_t>{255, 255, 255, 100, 51, 51, 51, 100}, "a glow's mask in red, green and blue, the metal's stretched into alpha");
  const render::MapPicture coloured{.width = 1, .height = 1, .rgba = {200, 100, 0, 51}};
  Check(variants::PackedMaps(&coloured, true, nullptr).rgba == std::vector<uint8_t>{40, 20, 0, 0}, "a coloured glow's colour under its alpha");
  std::array<uint32_t, 256> colours{};
  colours[7] = 0xFF0080FFu;
  colours[9] = 0xFF640000u;
  const render::PartPicture parts{.width = 2, .height = 1, .parts = {7, 9}};
  Check(variants::Coloured(parts, colours).rgba == std::vector<uint8_t>{255, 128, 0, 255, 0, 0, 100, 255}, "the parts in the palette's colours");
  Check(variants::GlowDrawn(parts, colours, variants::PackedMaps(&mask, false, nullptr), false).rgba == std::vector<uint8_t>{255, 128, 0, 255, 0, 0, 20, 255}, "a masked glow in the parts' colours");
  const std::array<float, 3> shed = render::ShedColour({.width = 2, .height = 1, .rgba = {200, 100, 0, 255, 0, 0, 0, 255}});
  Check(std::abs(shed[0] - 200.0f / 255.0f) < 1e-5f && std::abs(shed[1] - 100.0f / 255.0f) < 1e-5f && shed[2] == 0.0f, "the dark round a glow does not dilute what it sheds");
}

// The old build's mods.

struct RealVariant {
  const char* path;
  const char* pinata;
  variants::Replaces replaces;
  const char* item;
  bool diet;
  std::optional<uint32_t> velvet;
};

constexpr RealVariant kReal[] = {
    {"BunnycombVariants/BunnycombOrange", "rabbit", variants::Replaces::kNew, "sunflower", false, std::nullopt},
    {"BunnycombVariants/BunnycombPink", "rabbit", variants::Replaces::kNew, "poppy", false, std::nullopt},
    {"BunnycombVariants/BunnycombSour", "rabbit", variants::Replaces::kNew, "Sweet_bad", true, std::nullopt},
    {"FireBunny/FireReq", "rabbit", variants::Replaces::kNew, "FlowerHead_zz1fireweed", false, 0xFF8D00u},
    {"BetterBat/BetterBat_Wild_Requirement", "bat", variants::Replaces::kWild, "", false, 0x787878u},
};

void CheckRealMods() {
  const variants::VariantAssets& assets = variants::LoadedVariantAssets();
  std::printf("%zu patterns, %zu palettes, %zu requirements\n", assets.patterns.size(), assets.palettes.size(), assets.requirements.size());
  for (const RealVariant& real : kReal) {
    const variants::Requirement* const held = assets.FindRequirement(real.path);
    Check(held != nullptr && held->pinata == real.pinata && held->replaces == real.replaces && held->item == real.item && held->add_to_diet == real.diet && held->velvet == real.velvet, std::format("{} reads as its file says", real.path));
  }
  for (const variants::Requirement& requirement : assets.requirements) {
    const bool dressed = !requirement.traits.material.empty() && requirement.pattern.empty();
    Check(dressed || (assets.FindPattern(requirement.pattern) != nullptr && assets.FindPalette(requirement.palette) != nullptr), requirement.path + ": its pattern and palette are loaded");
  }
  const variants::Pattern* const fire = assets.FindPattern("FireBunny/FireBunny");
  Check(fire != nullptr && fire->modifiers.contains("swap") && fire->modifiers.at("swap").emissive && std::abs(fire->modifiers.at("swap").emissive->amount - 1.04f) < 1e-4f, "FireBunny's emissive mask at 1.04");
  const variants::Palette* const orange = assets.FindPalette("BunnycombVariants/BunnycombOrangePalette");
  Check(orange != nullptr && orange->colours == std::map<uint8_t, uint32_t>{{0, 0xFF9926}, {36, 0xB32003}, {73, 0x8B1604}, {109, 0xDB5F15}, {146, 0xB32003}, {182, 0xFFEC85}, {219, 0xFFEC85}, {255, 0xFFFFFF}}, "BunnycombOrange's eight colours");
  for (const auto& [key, pattern] : assets.patterns) {
    for (const auto& [slot, texture] : pattern.slots) {
      const std::optional<fs::path> file = fabric::content::TexturePictureOf(texture);
      std::string why;
      const auto start = std::chrono::steady_clock::now();
      std::optional<render::PartPicture> picture = file ? variants::ReadParts(*file, &why) : std::nullopt;
      Check(picture.has_value(), texture + " is read: " + why);
      if (!picture) {
        continue;
      }
      const uint32_t width = picture->width;
      const std::vector<render::PartPicture> levels = render::LevelsOf(render::HeldTo(std::move(*picture), render::quality::kUsualPatternSize));
      const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - start;
      size_t bytes = 0;
      for (const render::PartPicture& level : levels) {
        bytes += level.parts.size();
      }
      std::printf("%s: %u drawn at %u, %.0f ms, %.1f MiB\n", texture.c_str(), width, levels[0].width, took.count(), double(bytes) / (1024.0 * 1024.0));
      CheckLevels(texture, levels);
      const std::vector<uint8_t> greys = variants::PictureInfoOf(*file).greys;
      const bool only_its_own = std::ranges::all_of(levels, [&](const render::PartPicture& level) { return std::ranges::all_of(level.parts, [&](uint8_t part) { return std::ranges::binary_search(greys, part); }); });
      Check(only_its_own, texture + ": the levels hold only the picture's greys");
    }
  }
}

// A grey's colour on the pinata, as a script asks for it.
std::string ColourNow(int64_t grey) {
  const fabric::FunctionDef* const function = fabric::FindFunction("tip.palette_colour");
  const fabric::Value arguments[] = {variants::StandInPinata(), grey};
  return function != nullptr ? std::get<std::string>(function->invoke(arguments)) : std::string();
}

// The rainbow of BetterBat, a graph the old build's editor wrote: its hue goes round at 50 degrees a second.
void CheckRainbow() {
  const variants::Requirement* const rainbow = variants::LoadedVariantAssets().FindRequirement("BetterBat/BetterBat_Rainbow_Requirement");
  Check(rainbow != nullptr, "BetterBat's rainbow is there");
  variants::StandInWears(rainbow);
  const std::string own = ColourNow(146);
  const auto wait = [](int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
      variants::TickPalettes(0.1f);
    }
    return ColourNow(146);
  };
  const std::string first = wait(12);   // 60 degrees
  const std::string second = wait(24);  // 180
  std::printf("the rainbow: %s, then %s and %s\n", own.c_str(), first.c_str(), second.c_str());
  Check(!own.empty() && first != own && second != first, "the rainbow's graph recolours the pinata as time goes by");
  Check(ColourNow(109) == second && ColourNow(182) == second, "all three of its parts have the one colour");
  variants::StandInWears(nullptr);
  variants::TickPalettes(0.1f);
  Check(ColourNow(146).empty(), "a pinata that wears no palette has no colours");
}

// The old build's materials as their files have them.
void CheckMaterials() {
  using namespace detip::native::modding::materials;
  std::vector<std::string> problems;
  const auto read = [&](std::string_view type, const char* values) { return ReadMaterial("Test/Paint", type, nlohmann::json::parse(values), problems); };
  const std::optional<Material> paint = read("TiP/ModelMaterial", R"({"multiply": true, "multiply_colour": "#60FF60", "tint": false, "tint_colour": "#FF3030", "grayscale": 3, "textures": [["wood", "Test/Wood"], ["iron", ""]], "game_textures": [["lid", "common_effect_rainbow"]]})");
  Check(paint && problems.empty(), "a model material is read without a word");
  Check(paint && paint->multiply == 0x60FF60u && !paint->tint && paint->grayscale == 1.0f, "a colour counts when it is switched on, and the grey is held to 1");
  Check(paint && paint->textures.size() == 1 && paint->textures[0].second == "Test/Wood" && paint->game_textures.size() == 1, "a slot without a texture is left out");
  Check(!read("TiP/ModelMaterial", R"({"tint": true, "tint_colour": "red"})")->tint && problems.size() == 1, "a colour that is none is told");
  Check(!read("TiP/Material", "{}") && problems.size() == 2, "a graph material is refused with the reason");
  problems.clear();
  const std::optional<Material> gold = read("TiP/ModelMaterial", R"({"coats": [{"slots": ["*ner*", "Mine*"], "except": ["MineWood01"], "parts": "hide", "colour": "#FF8000", "picture": 0.25, "metal": 3, "shine": 0.5, "glow": 2, "hold": 0.5, "relief": 0.25}, {"colour": "#0000FF"}]})");
  Check(gold && problems.empty() && gold->coats.size() == 2, "a material's coats are read without a word");
  if (gold && gold->coats.size() == 2) {
    const models::Coat& coat = gold->coats[0];
    Check(coat.colour == std::array{1.0f, 128.0f / 255.0f, 0.0f} && coat.picture == 0.25f && coat.metal == 1.0f && coat.shine == 0.5f, "a coat's colour and amounts, the metal held at 1");
    Check(coat.hold == 0.5f && coat.relief == 0.25f && gold->coats[1].hold == 0.8f && gold->coats[1].relief == 1.0f, "how far a coat keeps its colour and shows the picture's light and dark");
    Check(coat.glows() && coat.glow[0] == 2.0f && !gold->coats[1].glows(), "a coat glows in its own colour, and only when it says so");
    const models::CoatLook look{gold->coats, {}};
    Check(models::CoatOver(look, "minerock02", true) == look.coats.data(), "a coat covers the slots its names start, without case");
    Check(models::CoatOver(look, "MineWood01", true) == &look.coats[1] && models::CoatOver(look, nullptr, true) == &look.coats[1], "the next coat takes what one leaves alone, and a coat without slots everything");
    Check(models::CoatOver(look, "minerock02", false) == &look.coats[1], "a coat of the hide leaves the eyes and the mouth to the next one");
    const auto hide = [](uint32_t features, bool greys) { return models::IsHide(models::PixelMaterial{.features = models::kFeatureAlbedo | features}, greys); };
    Check(hide(models::kFeatureFurShell, true) && hide(models::kFeatureGrayscale, true) && !hide(models::kFeatureEnvCube, true) && !hide(models::kFeatureRamp, true), "the hide is the fur and what turns grey");
    Check(hide(models::kFeatureRamp, false) && hide(models::kFeatureColourDisplacement, false) && !hide(models::kFeatureColourDisplacement | models::kFeatureNormalMap, false) && !hide(0, false), "where nothing turns grey it is the velvet and what takes a sick one's colours, but for a mouth");
  }
  problems.clear();
  const std::optional<Material> odd = read("TiP/ModelMaterial", R"({"coats": [{"colour": "gold", "metal": "much", "parts": "eyes", "slots": [7]}, "no table"]})");
  Check(odd && problems.size() == 5, "what is wrong in a coat is told, each on its own");
  Check(GameTextureNameOf("common_effect_rainbow").asset == "aid_texture_common_effect_rainbow", "a texture asset by its short name");
  const GameTextureName inside = GameTextureNameOf("pinata_avatar_zzsignpost_main_default/#2");
  Check(inside.asset == "aid_model_pinata_avatar_zzsignpost_main_default" && SlotNumberOf(inside.slot) == 1, "a slot of a model by its number");
  Check(!SlotNumberOf("#0") && !SlotNumberOf("#2x") && !SlotNumberOf("BasicPaper.0"), "what is no slot number");
}

// What the fabric said about the game's own declarations: a function described that is not there, a type that has no such
// method.
void CheckDeclarations() {
  for (const fabric::Problem& problem : fabric::ProblemsOf("")) {
    Check(problem.severity != fabric::Severity::kError, problem.text);
  }
}

}  // namespace

int main(int argc, char** argv) {
  // The mods read: the one written here, beside copies of the given ones.
  const fs::path mods = fs::temp_directory_path() / "detip_variants_check";
  fs::remove_all(mods);
  WriteTestMod(mods);
  const bool real = argc > 1 && fs::is_directory(argv[1]);
  if (real) {
    for (const char* const name : {"BunnycombVariants", "FireBunny", "MyMod", "BetterBat"}) {
      fs::copy(fs::path(argv[1]) / name, mods / name, fs::copy_options::recursive);
    }
  }
  fabric::SetReportSink([](const fabric::Problem& problem) { std::printf("%s\n", fabric::Describe(problem).c_str()); });
  variants::VariantAssetsDeclare();
  detip::native::modding::DeclareHandles();
  variants::DeclarePalettes();
  CheckDeclarations();
  Check(fabric::Start({.mods_dir = mods, .game_version = {}}), "the mods load");
  variants::VariantAssetsRead();
  CheckTestMod();
  CheckPalettes();
  CheckMaps();
  CheckMaterials();
  CheckLevels("a picture of an odd size", render::LevelsOf(render::PartPicture{.width = 7, .height = 3, .parts = {1, 2, 2, 3, 3, 3, 9, 1, 2, 5, 3, 4, 4, 9, 7, 7, 7, 8, 8, 8, 8}}));
  if (real) {
    CheckRealMods();
    CheckRainbow();
  }
  CheckDeclarations();
  fabric::Stop();
  std::error_code ignored;
  fs::remove_all(mods, ignored);
  std::printf(gFailures == 0 ? "variants: everything holds\n" : "variants: %d checks failed\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
