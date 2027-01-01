#pragma once

// elfhash, native: the ELF hash of strings and memory, the key of the symbol tables' hash indices.

#include <cstdint>

namespace detip::native::hash {

uint32_t hashElfHash(const char* name);
uint32_t hashElfHashMemory(const void* data, uint32_t size);
uint32_t hashElfHashCaseInsensitive(const char* name);

}  // namespace detip::native::hash
