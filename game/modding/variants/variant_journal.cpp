#include "game/modding/variants/variant_journal.h"

#include <vector>

#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_discoveries.h"
#include "game/modding/variants/variant_meals.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::modding::variants {

namespace {

constexpr size_t kMostStripes = 5;                 // a cell shows at most this many of its palette's colours
constexpr uint32_t kOpaque = 0xFF000000;
constexpr uint32_t kNoPaletteColour = 0xFFFFD040;  // of a variant whose palette is not loaded

// The colours a found variant's cell shows: its palette's in the order of the greys, spread over them when there are many.
std::vector<uint32_t> StripesOf(const Requirement& requirement) {
  const Palette* const palette = LoadedVariantAssets().FindPalette(requirement.palette);
  if (palette == nullptr || palette->colours.empty()) {
    return {kNoPaletteColour};
  }
  std::vector<uint32_t> colours;
  for (const auto& [grey, colour] : palette->colours) {
    colours.push_back(kOpaque | colour);
  }
  if (colours.size() <= kMostStripes) {
    return colours;
  }
  std::vector<uint32_t> stripes(kMostStripes);
  for (size_t i = 0; i < kMostStripes; ++i) {
    stripes[i] = colours[i * colours.size() / kMostStripes];
  }
  return stripes;
}

}  // namespace

const ui::uiXuiSourceCells_s* JournalCellsOf(int32_t species) {
  static ui::uiXuiSourceCells_s cells;
  cells.stripes.clear();
  for (const Requirement* const requirement : VariantsOfSpecies(species)) {
    cells.stripes.push_back(VariantDiscovered(requirement->path) ? StripesOf(*requirement) : std::vector<uint32_t>());
  }
  return cells.stripes.empty() ? nullptr : &cells;
}

uint32_t JournalPagesOf(int32_t species) {
  return static_cast<uint32_t>(VariantsOfSpecies(species).size());
}

const Requirement* JournalPageVariant(int32_t species, uint32_t page) {
  const std::vector<const Requirement*> variants = VariantsOfSpecies(species);
  return page < variants.size() ? variants[page] : nullptr;
}

bool JournalPageKnown(const Requirement& variant) {
  return VariantDiscovered(variant.path);
}

}  // namespace detip::native::modding::variants
