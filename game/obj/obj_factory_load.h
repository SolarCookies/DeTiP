#pragma once

// obj factory load, native: objFactoryLoadFromStream (wave 4; stage 1 obj_factory.cpp), the save reader that makes the
// object a save section holds and links it into its scene, and what it reads that has no native version yet.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::obj {

// objFactoryLoadFromStream(stream, objInstPtr, scene, name, objParameters) (signature as serialise_pending.h has it).
void objFactoryLoadFromStream(serialise::serialiseStream_s* stream, objInst_s** objInstPtr, void* scene, const char* name, const objParams_s* objParameters);

// The objects loaded from streams so far (the word at 0x83E9CD14, counted up on every call). Read and written inline.
uint32_t* objFactoryGetLoadCount();

}  // namespace detip::native::obj
