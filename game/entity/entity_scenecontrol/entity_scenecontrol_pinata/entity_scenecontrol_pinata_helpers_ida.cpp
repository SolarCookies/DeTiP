// entity_scenecontrol_pinata_helpers_ida, native: the room the garden's helpers controller has left, in all and for
// one hired help tag's type. Retail 0x823DA2C0 and 0x823DA328, never decompiled in stage 1
// game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers.cpp, so converted
// straight from the IDB.

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helpers_ida.h"

#include "core/native.h"

namespace detip::native::entity {

namespace {

using scenecontrol::entitySceneControlPinataHelpersHelperTypeData_s;
using scenecontrol::entitySceneControlPinataHelpersHelperTypeList_s;
using scenecontrol::entitySceneControlPinataHelpersInst_s;

// The garden's helpers controller, null before it is made.
entitySceneControlPinataHelpersInst_s* HelpersOf(garden::gardenMain_s* garden) {
  return reinterpret_cast<entitySceneControlPinataHelpersInst_s*>(garden->helpers.get());
}

// The helpers a type holds: those hired and those under contract.
uint32_t TypeInUse(const entitySceneControlPinataHelpersHelperTypeData_s& type) {
  return static_cast<uint32_t>(type.numberOfContracts) + static_cast<uint32_t>(type.numberHired);
}

}  // namespace

// Space_823DA2C0(garden): the helpers the controller may still send, its most allowed less every type's hired and
// contracted helpers (0 once they reach it). 1 without a controller.
uint32_t Space_823DA2C0(garden::gardenMain_s* garden) {
  entitySceneControlPinataHelpersInst_s* helpers = HelpersOf(garden);
  if (helpers == nullptr) {
    return 1;
  }
  uint32_t used = 0;
  const entitySceneControlPinataHelpersHelperTypeList_s* lists = helpers->helperTypeList;
  uint32_t count = static_cast<uint32_t>(lists->numberOfTypes);
  const entitySceneControlPinataHelpersHelperTypeData_s* type = lists->type;
  for (; count != 0; --count) {
    used += TypeInUse(*type);
    ++type;
  }
  const uint32_t most = static_cast<uint32_t>(helpers->maxAllowed);
  return used <= most ? most - used : 0u;
}
DETIP_NATIVE(sub_823DA2C0, Space_823DA2C0);

// Space_823DA328(garden, tag): the helpers of the tag's type it may still send, the type's most allowed less its hired
// and contracted helpers (0 once they pass it, or for a tag with no type). 1 without a controller.
uint32_t Space_823DA328(garden::gardenMain_s* garden, int32_t tag) {
  entitySceneControlPinataHelpersInst_s* helpers = HelpersOf(garden);
  if (helpers == nullptr) {
    return 1;
  }
  entitySceneControlPinataHelpersHelperTypeList_s* lists = helpers->helperTypeList;
  const int32_t index = scenecontrol::meGetIndexFromHelperTag(lists, tag);
  if (index < 0) {
    return 0;
  }
  const entitySceneControlPinataHelpersHelperTypeData_s& type = lists->type[index];
  const uint32_t used = TypeInUse(type);
  const uint32_t most = static_cast<uint32_t>(type.maxAllowed);
  if (used > most) {
    return 0;
  }
  return most - used;
}
DETIP_NATIVE(sub_823DA328, Space_823DA328);

}  // namespace detip::native::entity
