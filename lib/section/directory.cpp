// directory, native: an asset file's assets: how many there are, their data sections, names and sizes, and the
// allocation block size of a section type.

#include "lib/section/section.h"
#include "core/native.h"

namespace detip::native::section {

namespace {

// The file's asset index for a caller's index, which does not count the pool asset.
uint32_t AssetIndex(const assetFile* file, uint32_t index) {
  const uint32_t pool = file->poolAssetIndex;
  if (pool != 0 && !(index < pool)) {
    return index + 1;
  }
  return index;
}

_section* DataSection(const assetFile* file, uint32_t index) {
  _section* section = nullptr;
  GetDataSectionFromAssetIndex(file, index, &section);
  return section;
}

}  // namespace

// sectionGetNumAssets(objectFile): the assets, not counting the pool asset; 0 until the file is loaded.
int32_t sectionGetNumAssets(const assetFile* objectFile) {
  if (sectionFileIsLoaded(objectFile) == 0) {
    return 0;
  }
  const uint32_t assets = objectFile->header->numAssets;
  if (objectFile->poolAssetIndex != 0) {
    return static_cast<int32_t>(assets - 1);
  }
  return static_cast<int32_t>(assets);
}
DETIP_NATIVE(sub_82930868, sectionGetNumAssets);

// GetDataSectionFromAssetIndex(objectFile, index, section): *section is the ".data" section of asset index, else null.
void GetDataSectionFromAssetIndex(const assetFile* objectFile, uint32_t index, _section** section) {
  const uint32_t asset = AssetIndex(objectFile, index);
  if (sectionFileIsLoaded(objectFile) != 0) {
    const uint32_t count = objectFile->header->numSections;
    _section* entry = objectFile->sectionTable;
    for (uint32_t i = 0; i < count; ++i, ++entry) {
      if (entry->asset == asset && entry->sectionType == objectFile->dataSectionType) {
        *section = entry;
        return;
      }
    }
  }
  *section = nullptr;
}
DETIP_NATIVE(sub_829308C8, GetDataSectionFromAssetIndex);

// sectionRetrieveAssetByIndex(objectFile, index, asset): *asset is the start of asset index's data section, else null.
void sectionRetrieveAssetByIndex(const assetFile* objectFile, uint32_t index, uint8_t** asset) {
  const _section* section = DataSection(objectFile, index);
  *asset = section != nullptr ? section->start.get() : nullptr;
}
DETIP_NATIVE(sub_82930960, sectionRetrieveAssetByIndex);

// sectionRetrieveAssetInformationByIndex(objectFile, index, information): the start, size and name of asset index
// (no name without a string buffer); all null for an asset without a data section.
void sectionRetrieveAssetInformationByIndex(const assetFile* objectFile, uint32_t index, assetInformation* information) {
  const _section* section = DataSection(objectFile, index);
  char* name = nullptr;
  if (section != nullptr) {
    information->asset = section->start;
    information->size = section->size;
    if (objectFile->stringBufferLength != 0) {
      const uint32_t asset = AssetIndex(objectFile, index);
      const uint32_t offset = objectFile->stringBufferOffsetTable[static_cast<int64_t>(asset) - 1];
      name = objectFile->stringBuffer + offset;
    }
  } else {
    information->asset = nullptr;
    information->size = 0;
  }
  information->name = name;
}
DETIP_NATIVE(sub_829309B0, sectionRetrieveAssetInformationByIndex);

// sectionResetAssetIterator(objectFile): the asset iterator back at the end, once the file is loaded.
void sectionResetAssetIterator(assetFile* objectFile) {
  if (sectionFileIsLoaded(objectFile) != 0) {
    objectFile->iteratorPosition = static_cast<int32_t>(objectFile->header->numSections);
  }
}
DETIP_NATIVE(sub_82930A50, sectionResetAssetIterator);

// sectionGetAllocationBlockSize(objectFile, name): the block size of the section type named name, 0 for none.
uint32_t sectionGetAllocationBlockSize(const assetFile* objectFile, const char* name) {
  const uint8_t type = GetSectionTypeFromName(objectFile, name);
  if (type == 0) {
    return 0;
  }
  return objectFile->allocationTable[type - 1].size;
}
DETIP_NATIVE(sub_82930A90, sectionGetAllocationBlockSize);

}  // namespace detip::native::section
