#include "game/modding/ui/stage/stage_textures.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <format>

#include "assets/asset_made_store.h"
#include "fabric/names.h"

namespace detip::native::modding::ui {

namespace {

// By the ends of the names of what may be there, the usual one first, and what comes after a coat's name when it has several.
struct SwapSlot {
  std::string_view slot;
  std::array<std::string_view, 4> looks;
  std::string_view part;
};
constexpr std::array<SwapSlot, 3> kSwapSlots = {{{"swap", {"_default", "_red", "_grass", "_green_body"}, "_body"}, {"swaphead", {"_green_face"}, "_face"}, {"swaptail", {"_green_tail"}, "_tail"}}};
constexpr std::string_view kModelPrefix = "aid_model_";
constexpr std::string_view kTexturePrefix = "aid_texture_";
constexpr std::string_view kStandardModel = "_default";

// What the names of a model's textures begin with, empty for what is no model.
std::string TexturesOf(std::string_view model) {
  if (!model.starts_with(kModelPrefix)) {
    return {};
  }
  model.remove_prefix(kModelPrefix.size());
  if (model.ends_with(kStandardModel)) {
    model.remove_suffix(kStandardModel.size());
  }
  return std::format("{}{}", kTexturePrefix, model);
}

// The first texture there is for a slot of a model's.
std::string FirstLook(std::string_view model, const SwapSlot& swap) {
  const std::string start = TexturesOf(model);
  for (const std::string_view look : swap.looks) {
    if (std::string name = std::format("{}{}", start, look); !start.empty() && !look.empty() && assets::ServiceIndex().FindName(name) >= 0) {
      return name;
    }
  }
  return {};
}

}  // namespace

std::string OwnTexture(const std::string& model, std::string_view slot) {
  const assets::Index& index = assets::ServiceIndex();
  const std::string file_end = "/" + fabric::Lower(slot) + ".dds";
  for (int number = 1;; ++number) {
    const int32_t row = index.FindName(model + "#" + std::to_string(number));
    if (row < 0) {
      return {};
    }
    if (const assets::IndexRow& found = index.Row(static_cast<uint32_t>(row)); fabric::Lower(found.file).ends_with(file_end)) {
      return found.name;
    }
  }
}

std::string SwappedIn(std::string_view model, std::string_view slot) {
  const auto swap = std::ranges::find_if(kSwapSlots, [slot](const SwapSlot& one) { return fabric::Same(one.slot, slot); });
  return swap != kSwapSlots.end() ? FirstLook(model, *swap) : std::string();
}

bool IsSwapSlot(std::string_view slot) {
  return std::ranges::any_of(kSwapSlots, [slot](const SwapSlot& one) { return fabric::Same(one.slot, slot); });
}

std::vector<Coat> CoatsOf(std::string_view model) {
  std::vector<Coat> coats;
  const std::vector<std::string> usual = SwapTextures(model);
  if (usual.empty()) {
    return coats;
  }
  const assets::Index& index = assets::ServiceIndex();
  const std::string start = TexturesOf(model) + "_";
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const std::string& name = index.Row(i).name;
    if (!name.starts_with(start) || name.find('#') != std::string::npos || std::ranges::find(usual, name) != usual.end()) {
      continue;
    }
    std::string coat = name.substr(start.size());
    const auto part = std::ranges::find_if(kSwapSlots, [&coat](const SwapSlot& swap) { return coat.ends_with(swap.part); });
    if (part != kSwapSlots.end()) {
      coat.resize(coat.size() - part->part.size());
    }
    const std::string_view slot = part != kSwapSlots.end() ? part->slot : kSwapSlots.front().slot;
    auto found = std::ranges::find(coats, coat, &Coat::name);
    if (found == coats.end()) {
      found = coats.insert(coats.end(), {.name = coat, .textures = {}});
    }
    found->textures.emplace_back(slot, name);
  }
  return coats;
}

std::vector<std::string> SwapTextures(std::string_view model) {
  std::vector<std::string> names;
  for (const SwapSlot& swap : kSwapSlots) {
    if (std::string name = FirstLook(model, swap); !name.empty()) {
      names.push_back(std::move(name));
    }
  }
  return names;
}

}  // namespace detip::native::modding::ui
