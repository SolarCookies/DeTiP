// elfhash, native: the ELF hash of strings and memory, the key of the symbol tables' hash indices.

#include "lib/hash/elfhash.h"

#include "lib/hash/hash_pending.h"
#include "core/native.h"

namespace detip::native::hash {

namespace {

// One step of the ELF hash: shift in a character (sign extended, as a char), then fold the top nibble back in.
uint32_t ElfHashStep(uint32_t hash, int32_t c) {
  hash = (hash << 4) + static_cast<uint32_t>(c);
  const uint32_t high = hash & 0xF0000000u;
  if (high != 0) {
    hash ^= (high >> 24) | high;
  }
  return hash;
}

}  // namespace

// hashElfHash(name): the ELF hash of a zero terminated string.
uint32_t hashElfHash(const char* name) {
  uint32_t hash = 0;
  for (; static_cast<int8_t>(*name) != 0; ++name) {
    hash = ElfHashStep(hash, static_cast<int8_t>(*name));
  }
  return hash;
}
DETIP_NATIVE(sub_829369C8, hashElfHash);

// hashElfHashMemory(data, size): the ELF hash of size bytes.
uint32_t hashElfHashMemory(const void* data, uint32_t size) {
  const uint8_t* const bytes = static_cast<const uint8_t*>(data);
  uint32_t hash = 0;
  for (uint32_t i = 0; i < size; ++i) {
    hash = ElfHashStep(hash, static_cast<int8_t>(bytes[i]));
  }
  return hash;
}
DETIP_NATIVE(sub_82936A08, hashElfHashMemory);

// hashElfHashCaseInsensitive(name): the ELF hash of a zero terminated string with its ASCII letters lowered (tolower
// for bytes under 0x80; the others hash as negative chars).
uint32_t hashElfHashCaseInsensitive(const char* name) {
  uint32_t hash = 0;
  for (;;) {
    const uint8_t byte = static_cast<uint8_t>(*name++);
    int32_t c = static_cast<int8_t>(byte);
    if (byte < 0x80) {
      c = libcmt::tolower(c);
    }
    if (c == 0) {
      return hash;
    }
    hash = ElfHashStep(hash, c);
  }
}
DETIP_NATIVE(sub_82936A50, hashElfHashCaseInsensitive);

}  // namespace detip::native::hash
