#pragma once

// entity mind pinata animal imap cellformat, native: the animal cell format (class 70), the influence map cell layout
// with the food and friend or foe influences: its parameters and its table.

#include <cstddef>

#include "game/imap/imap_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

// entityMindPinataAnimalIMapCellFormatParams_s: an imapCellFormatParams_s with the two falloff constants (200 bytes on
// the guest).
struct entityMindPinataAnimalIMapCellFormatParams_s {
  imap::imapCellFormatParams_s cellFormat;  // +0x00
  float falloffConstantFood;                // +0xC0
  float falloffConstantFriendFoe;           // +0xC4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityMindPinataAnimalIMapCellFormatParams_s) == 200 && offsetof(entityMindPinataAnimalIMapCellFormatParams_s, falloffConstantFood) == 0xC0);
#endif

obj::objFunc_s* entityMindPinataAnimalIMapCellFormatClassFuncGet();
void entityMindPinataAnimalIMapCellFormatParamsInit(entityMindPinataAnimalIMapCellFormatParams_s* params);

}  // namespace detip::native::entity
