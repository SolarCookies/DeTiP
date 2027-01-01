#pragma once

// entity mind pinata animal class, native: the animal mind class (69), a basic pinata mind with the animal's goals,
// senses and influence map: its size and its table.

#include "game/obj/obj_types.h"

namespace detip::native::entity {

void entityMindPinataAnimal_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityMindPinataAnimalClassFuncGet();

}  // namespace detip::native::entity
