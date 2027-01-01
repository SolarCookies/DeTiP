// desc_execute_gardensize, native: executing the garden size and the label components.

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_support.h"
#include "game/garden/garden.h"
#include "game/support/support_pinata_label.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kSkipGardenSize = 0x80;

}  // namespace

// descExecuteGardenSize(garden, desc, flags): the garden's width set from the component, unless the flags skip it.
uint32_t descExecuteGardenSize(void* garden, uint8_t* desc, uint32_t flags) {
  if ((flags & kSkipGardenSize) == 0) {
    garden::gardenMainUpdateGardenWidth(static_cast<garden::gardenMain_s*>(garden), At<int32_t>(desc, kDescData));
  }
  return 0;
}
DETIP_NATIVE(sub_822EF408, descExecuteGardenSize);

// descExecuteLabel(garden, desc) (name proposed, after the beta): the player profile's label set from the component.
uint32_t descExecuteLabel([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::profileInst_s* profile = DescPlayer()->profile;
  support::supportPinataLabelSet(&profile->label, reinterpret_cast<const support::supportPinataLabelRawData_s*>(desc + kDescData));
  return 0;
}
DETIP_NATIVE(sub_822EF440, descExecuteLabel);

}  // namespace detip::native::desc
