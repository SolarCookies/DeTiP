// managers, native: an asset file's section types by name, its sections by index, and whether it is loaded.

#include "lib/section/section.h"
#include "core/native.h"

namespace detip::native::section {

// GetSectionTypeFromName(objectFile, name): the 1 based section type named name, 0 for none (a type without a name
// never matches).
uint8_t GetSectionTypeFromName(const assetFile* objectFile, const char* name) {
  const uint8_t count = objectFile->header->numSectionTypes;
  for (uint32_t index = 0; index < count; index = (index + 1) & 0xFF) {
    const char* typeName = objectFile->sectionTypeNames + objectFile->allocationTable[index].nameOffset;
    if (*typeName != 0 && !sectionStringsDiffer(typeName, name)) {
      return static_cast<uint8_t>(index + 1);
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82932660, GetSectionTypeFromName);

// FindOffset(objectFile, sectionIndex): the start of the 1 based section sectionIndex, null past the last section. As
// in the original, index 0 is not refused: it reads the start of the entry before the table.
uint8_t* FindOffset(const assetFile* objectFile, uint32_t sectionIndex) {
  if (sectionIndex > objectFile->header->numSections) {
    return nullptr;
  }
  const _section* section = objectFile->sectionTable + (static_cast<int64_t>(sectionIndex) - 1);
  return section->start;
}
DETIP_NATIVE(sub_82932700, FindOffset);

// sectionFileIsLoaded(objectFile): 1 once the file is loaded.
uint32_t sectionFileIsLoaded(const assetFile* objectFile) {
  return objectFile->loadHeader.loadFlags & kLoaded;
}
DETIP_NATIVE(sub_82932730, sectionFileIsLoaded);

}  // namespace detip::native::section
