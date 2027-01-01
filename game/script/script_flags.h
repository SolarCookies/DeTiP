#pragma once

// script flags, native: the named script flags (the block at 0x82C3BF10). The block has a loaded word (+0x08), a name
// count (+0x0C), a sorted name table (+0x10), the flags' bit array (+0x14) and a second bit array that appSceneInit
// clears (+0x2C). The retail game never sets the block up: nothing writes it, its .data is zero, so the loaded word
// stays 0 and appSceneInit's clear never runs. The flag op (sceneScript2MiscExecute's 0x9E) would read through the null
// bit array, so retail scripts do not use it.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::script {

// Whether the named script flags are set up: never, in the retail game.
int32_t scriptFlagsGetLoaded();

// The bit array appSceneInit clears while the flags are set up: none.
ds::dsBitArray_s* scriptFlagsGetClearedBits();

// How many names there are (+0x0C), the sorted table of names (+0x10, flag i's name at entry i; entry 0 names nothing)
// and the flags' bits (the bit array at +0x14, its bits at +8): none, as the block is never set up.
int32_t scriptFlagsGetNameCount();
const char* const* scriptFlagsGetNameTable();
uint8_t* scriptFlagsGetBits();

}  // namespace detip::native::script
