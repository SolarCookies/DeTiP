// desc_com, native: the common desc list: components one after another (the type at +0x00, 0 at the end; the size at
// +0x08), and a component added at its end.

#include <cstring>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::desc {

namespace {

// Each component type's size, header included, by type - 1 (0x8212BF28). Retail quirk: type 18 (the MVP list) reads
// past the table's 17 entries into the next word of constant data, 237256.
constexpr uint32_t kDescSizes[] = {72, 96, 7752, 80, 192, 80, 7092, 72, 108, 204, 80, 112, 108, 100, 92, 656, 96, 237256};

constexpr uint32_t kKindEnd = 7;

}  // namespace

// desc_meCountEntries(list, bytes): how many components the list holds; *bytes (when given) their total size. (The
// original yields the thread before each component; natively the walk does not.)
uint32_t desc_meCountEntries(const uint8_t* list, uint32_t* bytes) {
  uint32_t count = 0;
  if (bytes != nullptr) {
    *bytes = 0;
  }
  for (const uint8_t* entry = list; reinterpret_cast<const descHeader_s*>(entry)->type != 0; entry += reinterpret_cast<const descHeader_s*>(entry)->size) {
    if (bytes != nullptr) {
      *bytes += reinterpret_cast<const descHeader_s*>(entry)->size;
    }
    ++count;
  }
  return count;
}
DETIP_NATIVE(sub_822EEF38, desc_meCountEntries);

// descComAdd(list, type, version): a component of the type (its size from the type table, its header set up) added at
// the end of the list, whose block grows by realloc (or is made) to hold it and a new end component (type 0, size 68,
// kind 7). The new component. The original builds the component in a block of its own and copies it in, its data as
// glMemAlloc left it; natively it is built in place and its data starts clear. The end's words the original leaves as
// they were (+0x30, +0x34 and the bytes from +0x38) start clear too.
uint8_t* descComAdd(descList_s* list, uint32_t type, uint32_t version) {
  const uint32_t size = kDescSizes[type - 1];
  uint8_t* current = list->components.get();
  uint8_t* block = nullptr;
  uint8_t* added = nullptr;
  if (current != nullptr) {
    uint32_t used = 0;
    desc_meCountEntries(current, &used);
    block = static_cast<uint8_t*>(gl::glMemRealloc(current, used + size + kDescData));
    added = block + used;
  } else {
    block = static_cast<uint8_t*>(gl::glMemAlloc(size + kDescData));
    added = block;
  }
  descHeader_s* end = reinterpret_cast<descHeader_s*>(added + size);
  std::memset(end, 0, sizeof(*end));
  end->size = kDescData;
  end->one = 1;
  end->kind = kKindEnd;

  std::memset(added, 0, size);
  descHeader_s* header = reinterpret_cast<descHeader_s*>(added);
  header->size = size;
  header->type = type;
  header->version = static_cast<uint16_t>(version);
  header->one = 1;
  header->kind = 0;
  header->unknown_3A = 0xFF;
  list->components = block;
  return added;
}
DETIP_NATIVE(sub_822EEFB0, descComAdd);

}  // namespace detip::native::desc
