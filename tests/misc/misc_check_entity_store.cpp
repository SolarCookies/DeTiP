// misc_check's kind checks of EntityStore (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckStoreGlobals(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::scenecontrol::entitySceneControlPinataStoreGlobals_s*>(data);
  // meInstConstruct: records linked by their size (+4) up to one of type 0.
  size_t n = 0;
  for (size_t at = 0; at + 12 <= c.Size() && c.Word(at) != 0 && n < r.records.size(); ++n) {
    c.U32(at, r.records[n].type, "type");
    c.U32(at + 8, r.records[n].value0, "value0");
    if (c.Word(at + 4) >= 16) c.U32(at + 12, r.records[n].value1, "value1");
    if (c.Word(at + 4) == 0) { ++n; break; }
    at += c.Word(at + 4);
  }
  c.Count("records", n, r.records.size());
}

constexpr KindCheck kChecks[] = {
    {"store globals", CheckStoreGlobals},
};

}  // namespace

std::span<const KindCheck> ChecksEntityStore() {
  return kChecks;
}

}  // namespace detip::tests::misc
