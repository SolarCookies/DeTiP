#include "game/modding/variants/variant_feature.h"

#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_discoveries.h"
#include "game/modding/variants/variant_looks.h"
#include "game/modding/variants/variant_meals.h"
#include "game/modding/variants/variant_palettes.h"
#include "game/modding/variants/variant_traits.h"
#include "game/modding/variants/variant_visitors.h"
#include "game/modding/variants/variant_wearers.h"

namespace detip::native::modding::variants {

void DeclareVariants() {
  VariantAssetsDeclare();
  VariantWearersDeclare();
  VariantVisitorsDeclare();
  DeclarePalettes();
  VariantDiscoveriesDeclare();  // after the wearers, which an old save's discoveries are counted from
}

void ReadVariants() {
  VariantAssetsRead();
  VariantMealsRead();
}

void TickVariants(float seconds) {
  VariantAfterLoad();
  OpenLookMaterials();
  TickPalettes(seconds);
  TickVariantTraits();
}

}  // namespace detip::native::modding::variants
