// bif_part_group_params, native: a part group's parameters.

#include <cstdint>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

// bifPartGroupParamsInit(params): the part's parameters, named "objDefId_bifPartGroup" and tagged as a group.
void bifPartGroupParamsInit(bifPartParams_s* params) {
  bifPartParamsInit(params);
  params->params.size = static_cast<uint16_t>(sizeof(bifPartParams_s));
  SetParamsNames(&params->params, kDefIdBifPartGroup, kTagBifPartGroup);
}
DETIP_NATIVE(sub_822B7728, bifPartGroupParamsInit);

}  // namespace detip::native::bif
