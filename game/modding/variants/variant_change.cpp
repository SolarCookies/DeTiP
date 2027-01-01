#include "game/modding/variants/variant_change.h"

#include "game/avatar/avatar_types.h"
#include "game/modding/variants/variant_discoveries.h"
#include "game/modding/variants/variant_meals.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/support/support_pinata_msg.h"
#include "platform/platform_log.h"

namespace detip::native::modding::variants {

int32_t VariantTypeOfMeal(avatar::avatarInst_s* actor, const avatar::avatarInst_s* food) {
  if (const Requirement* const requirement = VariantOfMeal(actor, food); requirement != nullptr) {
    platform::LogInfo("variants: a {} ate {} and becomes {}", support::supportPinataTagName(actor->_pinata.tag), support::supportPinataTagName(food->_pinata.tag), requirement->path);
    VariantBegin(actor, *requirement);
  }
  return VariantIsChanging(actor) ? kEvolveTypeCustomVariant : 0;
}

void VariantChangeEnded(const avatar::avatarInst_s* actor) {
  if (const Requirement* const requirement = VariantWornBy(actor); requirement != nullptr) {
    VariantDiscover(requirement->path);
  }
}

}  // namespace detip::native::modding::variants
