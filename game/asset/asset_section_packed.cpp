// asset_section_packed, native: whether the installed content holds an asset. On the guest this was the packed debug
// file: debug_pack.bin holding every asset, found by the hash of its path in debug_hash.bin's sorted table, read in
// place of the loose files. The install converted every asset of the pack into a file of its own and listed it in
// content/index.csv, so the questions the asset system asked of the pack go to the index (asset_pending.h).
//
// assetPackedDebug points a section load unit (asset_section_memfile.h) at the installed file of an asset.

#include <cstdarg>

#include "core/native.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_section_memfile.h"
#include "game/asset/asset_support.h"
#include "game/fs/fs.h"

namespace detip::native::asset {

namespace {

constexpr uint32_t kPrintSize = 256;

// The guest's flag at 0x82BF60DC: 1 while the packed file may be used, cleared when it could not be opened.
int32_t& PackedEnabled() {
  static int32_t enabled = 1;
  return enabled;
}

}  // namespace

// debugPackInitialized(): 1 once the installed index is in. A failure turns the packed lookups off, as a missing
// debug_hash.bin or debug_pack.bin did.
int32_t debugPackInitialized() {
  if (assets::IndexIsLoaded() != 0) {
    return 1;
  }
  if (PackedEnabled() != 1) {
    return 0;
  }
  PackedEnabled() = 0;
  return 0;
}
DETIP_NATIVE(sub_821D3480, debugPackInitialized);

// meIsInPackedList(aid) (name proposed): 1 when the installed index lists aid, which is every asset the pack held. The
// guest took a loose file's path, turned the part under "beta\packed\" back into an aid name ('\' to '_') and looked
// its hash up in the pack. Whether the install has converted the asset's file yet is not asked here: an asset the game
// ships is listed either way, so opening it reaches the assets layer, which says exactly what is missing (assets.h).
int32_t meIsInPackedList(const uint8_t* aid) {
  if (assets::IndexIsLoaded() == 0) {
    return 0;
  }
  return assets::IndexFindAid(LoadAid(aid)) >= 0 ? 1 : 0;
}
DETIP_NATIVE(sub_821D3720, meIsInPackedList);

// assetPackedPrintf(format, ...) (name proposed): formats into a buffer nothing reads, a debug print with its output
// stripped.
void assetPackedPrintf(const char* format, ...) {
  static char buffer[kPrintSize];
  va_list arguments;
  va_start(arguments, format);
  libcmt::_vsnprintf_s(buffer, kPrintSize, kPrintSize - 1, format, arguments);
  va_end(arguments);
}
DETIP_NATIVE(sub_821D3878, assetPackedPrintf);

// assetPackedDebug(unit, aid, openOwnFile): points a section load unit at the asset aid when the install has a file for
// it (the guest: at its offset in the pack, through the pack's shared handle or a handle of its own). Natively each
// asset is a file of its own, so the unit always gets a handle to that file at offset 0; doNotCloseFile is set as the
// guest sets it. 1 when it did, else 0.
int32_t assetPackedDebug(assetSectionFileLoadUnit_s* unit, const uint64_t* aid, int32_t openOwnFile) {
  constexpr uint32_t kGenericRead = 0x80000000u;
  constexpr uint32_t kOpenExisting = 3;
  if (assets::IndexIsLoaded() == 0) {
    return 0;
  }
  const int32_t found = assets::IndexFindAid(*aid);
  if (found < 0 || assets::IndexHasFile(static_cast<uint32_t>(found)) == 0) {
    return 0;
  }
  fs::FSObject_s* file = nullptr;
  if (fs::fsOpenFile(&file, assets::IndexGetFile(static_cast<uint32_t>(found)), kGenericRead, kOpenExisting) != 0) {
    return 0;
  }
  unit->memoryPointer = nullptr;
  unit->physAlloc = nullptr;
  unit->file = file;
  unit->offset = 0;
  unit->doNotCloseFile = openOwnFile == 0 ? 1 : 0;
  return 1;
}
DETIP_NATIVE(sub_821D35D8, assetPackedDebug);

}  // namespace detip::native::asset
