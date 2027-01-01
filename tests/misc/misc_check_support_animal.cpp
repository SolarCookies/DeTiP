// misc_check's kind checks of SupportAnimal (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_animal_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckSpecialAbility(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataSpecialAbilityParams_s*>(data);
  c.U32(0, r.id, "id");
  c.F32(4, r.duration, "duration");
  if (c.Kind() == "special ability strength") c.F32(8, r.strength, "strength");
  if (c.Kind().starts_with("special ability fx")) c.T(8, 128, r.firstFx, "firstFx");
  if (c.Kind() == "special ability fx pair") c.T(0x88, 128, r.secondFx, "secondFx");
  if (c.Kind() == "special ability fx locator") c.U16(0x88, r.locator, "locator");
}

constexpr KindCheck kChecks[] = {
    {"special ability", CheckSpecialAbility},
    {"special ability strength", CheckSpecialAbility},
    {"special ability fx", CheckSpecialAbility},
    {"special ability fx pair", CheckSpecialAbility},
    {"special ability fx locator", CheckSpecialAbility},
};

}  // namespace

std::span<const KindCheck> ChecksSupportAnimal() {
  return kChecks;
}

}  // namespace detip::tests::misc
