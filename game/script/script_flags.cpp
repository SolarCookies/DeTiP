// script flags, native: see script_flags.h. The guest reads the block inline, so nothing here is marked.

#include "game/script/script_flags.h"

namespace detip::native::script {

int32_t scriptFlagsGetLoaded() {
  return 0;
}

ds::dsBitArray_s* scriptFlagsGetClearedBits() {
  return nullptr;
}

int32_t scriptFlagsGetNameCount() {
  return 0;
}

const char* const* scriptFlagsGetNameTable() {
  return nullptr;
}

uint8_t* scriptFlagsGetBits() {
  return nullptr;
}

}  // namespace detip::native::script
