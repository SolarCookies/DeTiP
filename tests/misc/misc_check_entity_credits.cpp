// misc_check's kind checks of EntityCredits (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_credits_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckCreditsSequence(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::scenecontrol::entitySceneControlPinataCreditsAnimals_s*>(data);
  // FindAnimalRecord: records linked by their size (+4) up to a zero first word.
  size_t n = 0;
  for (size_t at = 0; at + 0x4C <= c.Size() && c.Word(at) != 0 && n < r.records.size(); ++n) {
    c.U32(at, r.records[n].kind, "kind");
    c.I32(at + 8, r.records[n].tag, "tag");
    c.T(at + 0xC, 32, r.records[n].name, "name");
    c.T(at + 0x2C, 32, r.records[n].text, "text");
    if (c.Word(at + 4) == 0) { ++n; break; }
    at += c.Word(at + 4);
  }
  c.Count("records", n, r.records.size());
}

constexpr KindCheck kChecks[] = {
    {"credits sequence", CheckCreditsSequence},
};

}  // namespace

std::span<const KindCheck> ChecksEntityCredits() {
  return kChecks;
}

}  // namespace detip::tests::misc
