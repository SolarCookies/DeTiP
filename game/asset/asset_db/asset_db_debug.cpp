// asset_db_debug, native: the installed content database, the guest's debug database: every asset the install's index
// lists, loaded through the assets layer. On the guest it listed the pack's db_index.bin and read each asset's file out
// of debug_pack.bin (or as a loose file under the data root); natively the index is content/index.csv and the files are
// the installed ones (asset_pending.h).

#include <algorithm>
#include <cstring>

#include "assets/assets.h"
#include "core/native.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"

namespace detip::native::asset {

namespace {

constexpr uint32_t kFilenameSize = 2048;
constexpr uint32_t kIndexArraySize = 40000;
constexpr uint32_t kEmptyArraySize = 128;
constexpr uint32_t kLoctextType = 16;
constexpr int32_t kDebugSpeed = 2;

// The types meDebugGetTimeStamp leaves to other databases: the guest's sorted table of four names at 0x82BF74FC.
constexpr int32_t kExcludedTypeCount = 4;
constexpr const char* kExcludedTypes[kExcludedTypeCount] = {"font", "loctext", "movie", "xwavebank"};

// The buffers the guest kept in its statics: the debug databases' file name (0x83E9ECB0), the aid meDebugGetAid
// returns (0x83E9CCF0), meDebugFind's last name and aid (0x83E9CD00, 0x83E9CD08) and meDebugGetTimeStamp's type name
// (0x83EB0938).
struct assetDbDebugStatics_s {
  char filename[kFilenameSize];
  uint8_t foundAid[kAidSize];
  const char* cachedName;
  uint8_t cachedAid[kAidSize];
  char typeName[kMaxAidString];
};

assetDbDebugStatics_s& Statics() {
  static assetDbDebugStatics_s statics = {};
  return statics;
}

// The guest's flag at 0x82BF60DC: index lines of most types are only listed when the install has their file.
int32_t& PackedCheck() {
  static int32_t check = 1;
  return check;
}

assetDbDebug_s* DebugDb(uint32_t dbId) {
  return static_cast<assetDbDebug_s*>(static_cast<void*>(GetDb(dbId)->userData));
}

assetDbDebugEntry_s* Entry(const assetDbDebug_s* debug, uint32_t index) {
  return &debug->entries[index];
}

// The installed file of an aid into the shared file name buffer, or null when the index has no file for it.
const char* InstalledFile(const uint8_t* aid) {
  const int32_t index = assets::IndexFindAid(LoadAid(aid));
  if (index < 0 || assets::IndexHasFile(static_cast<uint32_t>(index)) == 0) {
    return nullptr;
  }
  char* filename = Statics().filename;
  libcmt::strncpy_s(filename, kFilenameSize, platform::ContentRootText(), kFilenameSize - 1);
  libcmt::strncat_s(filename, kFilenameSize, assets::IndexGetFile(static_cast<uint32_t>(index)), kFilenameSize - 1);
  return filename;
}

// The queued asynchronous read at the front, started.
void StartRead(assetDbDebugAsyncRead_s* read) {
  assetLoadUnit_s* unit = read->unit;
  assetDbAsyncContext_s* context = static_cast<assetDbAsyncContext_s*>(static_cast<void*>(unit->userContext));
  assetSectionASyncLoadFromDisk(read->aid, context->sectionAsset, meFinishedAsyncRead, unit, 0);
}

// A database over the index's rows from `first` up to `end`.
void AddDatabase(const char* directory, assetDbDebugGetFileNameFunc getFileNameFunc, uint32_t first, uint32_t end) {
  assetDbDebug_s* debug = static_cast<assetDbDebug_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(assetDbDebug_s))));
  gl::glMemClear1(debug, 0, static_cast<uint32_t>(sizeof(assetDbDebug_s)));
  assetDbInsertX(meDebugGetTimeStamp, meDebugLoad, meDebugLoadAsync, meDebugFree, nullptr, meDebugList, meDebugListByHash, meDebugFind, kDebugSpeed, debug);
  debug->getFileNameFunc = getFileNameFunc;

  if (first < end) {
    debug->aids = assetIdArrayAllocX(kIndexArraySize, 0);
    debug->directory = directory;
    for (uint32_t index = first; index < end; ++index) {
      meParseIndexLine(debug, assets::IndexGetName(index), assets::IndexGetTimeStamp(index));
    }
  } else {
    debug->aids = assetIdArrayAllocX(kEmptyArraySize, 0);
  }
  assetIdArraySort(debug->aids);
  ds::dsList2ConstructX(&debug->asyncReads, static_cast<int32_t>(sizeof(assetDbDebugAsyncRead_s)), 1, 0);
}

}  // namespace

// j_strchr(string, character): strchr.
char* j_strchr(char* string, int32_t character) {
  return std::strchr(string, character);
}
DETIP_NATIVE(sub_821CC3E0, j_strchr);

// meGetDebugFilename(dbId, aid): the file of aid in the database dbId (in a shared buffer), or null when the index
// does not list it. The guest made the loose file's path under the data root (assetDbDebugGetFileNameForAsset);
// natively it is the installed file the index names.
const char* meGetDebugFilename(uint32_t dbId, const uint8_t* aid) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  if (assetIdArraySearchHashI(debug->aids, aid) == -1) {
    return nullptr;
  }
  return InstalledFile(aid);
}
DETIP_NATIVE(sub_821CC3E8, meGetDebugFilename);

// meDebugGetAid(dbId, aid) (name proposed): aid copied to a shared buffer when the database lists it, else null.
const uint8_t* meDebugGetAid(uint32_t dbId, const uint8_t* aid) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  if (assetIdArraySearchHashI(debug->aids, aid) == -1) {
    return nullptr;
  }
  CopyAid(Statics().foundAid, aid);
  return Statics().foundAid;
}
DETIP_NATIVE(sub_821CC470, meDebugGetAid);

// meParseIndexLine(debug, name, timeStamp) (name proposed): one asset of the index becomes an entry. The guest parsed
// a db_index line ("<aid> <timestamp> <float>"); natively the name and timestamp come from the installed index. With
// the packed check on, an aid of most types is only listed when the install has its file (on the guest: when its
// path hashed to an aid of the packed file).
void meParseIndexLine(assetDbDebug_s* debug, const char* name, uint32_t timeStamp) {
  if (PackedCheck() != 0) {
    uint8_t aid[kAidSize];
    statsCommonGetStatsAidFromTag(name, aid);
    switch (AidType(LoadAid(aid))) {
      case 9:
      case 16:
      case 17:
      case 21:
      case 23:
      case 55:
      case 56:
      case 71:
      case 72:
        break;
      default:
        if (meIsInPackedList(aid) == 0) {
          return;
        }
        break;
    }
  }
  const uint32_t index = static_cast<uint32_t>(assetIdArrayInsert(debug->aids, name));
  if (index >= debug->numEntries) {
    assetDbDebugEntry_s* entries = debug->entries;
    debug->numEntries = index + 1;
    // The guest grew the block by one entry a line. Natively a block that grows is moved and copied whole, which for the
    // index's tens of thousands of lines took seconds of the boot, so the block grows to twice its size when full: the
    // same entries, a few moves.
    const uint32_t bytes = debug->numEntries * static_cast<uint32_t>(sizeof(assetDbDebugEntry_s));
    const uint32_t room = entries != nullptr ? gl::glMemGetAllocSize(entries) : 0;
    if (bytes > room) {
      const uint32_t grown = std::max(bytes, room * 2);
      debug->entries = static_cast<assetDbDebugEntry_s*>(entries != nullptr ? gl::glMemRealloc(entries, grown) : gl::glMemAlloc(grown));
    }
  }
  Entry(debug, index)->timeStamp = timeStamp;
  assetDbDebugEntry_s* entry = Entry(debug, index);
  entry->virtualData = nullptr;
  entry->virtualSize = 0;
  entry->physicalSize = 0;
}
DETIP_NATIVE(sub_821CC530, meParseIndexLine);

// assetDbDebugAdd(directory, unused, getFileNameFunc, unused, unused, unused, binaryIndex): registers the database
// over the installed content, which must have its index. Every asset of the index becomes an entry, then the aids are
// sorted. The guest read "<root><directory>db_index.bin" (zlib) or db_index.txt and checked the file the binaryIndex
// flag named; natively the directory is only kept and the flag has nothing left to choose. The assets made for mods
// (assets/asset_made.h) get a database of their own after it, so a list of assets has them after all the installed ones.
void assetDbDebugAdd(const char* directory, uint32_t unused1, assetDbDebugGetFileNameFunc getFileNameFunc, uint32_t unused3, uint32_t unused4, uint32_t unused5, int32_t binaryIndex) {
  if (assets::IndexIsLoaded() == 0) {
    return;
  }
  const uint32_t installed = assets::IndexGetInstalledCount();
  AddDatabase(directory, getFileNameFunc, 0, installed);
  if (const uint32_t count = assets::IndexGetCount(); count > installed) {
    AddDatabase(directory, getFileNameFunc, installed, count);
  }
}
DETIP_NATIVE(sub_821CC780, assetDbDebugAdd);

// meDebugGetTimeStamp(dbId, aid, userIndex): the index timestamp of aid (and its index in *userIndex), or 0 when the
// index does not list it or its type is one the database leaves to others.
uint32_t meDebugGetTimeStamp(uint32_t dbId, const uint8_t* aid, uint32_t* userIndex) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  const int32_t index = assetIdArraySearchHashI(debug->aids, aid);
  if (index == -1) {
    return 0;
  }
  // The type name: what follows "aid_" up to the next '_'.
  const char* type = assetIdArrayGetString(debug->aids, static_cast<uint32_t>(index)) + 4;
  char* typeName = Statics().typeName;
  uint32_t length = 0;
  for (char c = *type; c != 0 && c != '_'; c = type[length]) {
    typeName[length] = c;
    ++length;
  }
  typeName[length] = 0;
  if (typeName[0] != 0) {
    int32_t low = 0;
    int32_t high = kExcludedTypeCount - 1;
    while (low <= high) {
      const int32_t middle = (low + high) >> 1;
      const int32_t order = gl::glStringCompare(kExcludedTypes[middle], typeName);
      if (order < 0) {
        low = middle + 1;
      } else if (order > 0) {
        high = middle - 1;
      } else {
        return 0;
      }
    }
  }
  *userIndex = static_cast<uint32_t>(index);
  return Entry(debug, static_cast<uint32_t>(index))->timeStamp;
}
DETIP_NATIVE(sub_821CCA50, meDebugGetTimeStamp);

// meDebugLoadAsync(dbId, userIndex, aid, unit, extra): queues the asset for a background load; the first queued load
// starts at once, the others when the one before finishes. Returns 1. The guest queued the file's name (at least 9
// bytes copied, whatever followed a short name); natively the queue keeps the aid, and one queued behind others is
// offered to the asset workers to build ahead of its turn (assets::OpenAhead, which changes nothing the game sees).
int32_t meDebugLoadAsync(uint32_t dbId, uint32_t userIndex, const uint8_t* aid, assetLoadUnit_s* unit, uint32_t* extra) {
  assetDbDebug_s* debug = DebugDb(dbId);
  unit->dbId = dbId;
  assetDbDebugAsyncRead_s* read = static_cast<assetDbDebugAsyncRead_s*>(ds::dsList2Insert(&debug->asyncReads));
  CopyAid(read->aid, aid);
  read->unit = unit;
  if (debug->asyncReads.listSize == 1) {
    StartRead(read);
  } else {
    assets::OpenAhead(LoadAid(aid));
  }
  *extra = 0;
  return 1;
}
DETIP_NATIVE(sub_821CCB60, meDebugLoadAsync);

// meFinishedAsyncRead(section, unit, error): the finished load leaves the queue, assetMan takes the asset, and the
// next queued load starts.
void meFinishedAsyncRead(void* section, assetLoadUnit_s* unit, int32_t error) {
  assetDbDebug_s* debug = DebugDb(unit->dbId);
  ds::dsList2RemoveBlock(&debug->asyncReads, debug->asyncReads.base);
  assetManCompletedAsyncLoad(section, unit, error);
  if (debug->asyncReads.listSize == 0) {
    return;
  }
  StartRead(reinterpret_cast<assetDbDebugAsyncRead_s*>(static_cast<uint8_t*>(debug->asyncReads.base)));
}
DETIP_NATIVE(sub_821CCC50, meFinishedAsyncRead);

// meDebugLoad(dbId, aid, userIndex, virtualData, virtualSize, physicalSize, section, extra): the asset, from the
// entry when it is loaded already, else opened through the assets layer. Returns 1, or 0 when the load failed.
int32_t meDebugLoad(uint32_t dbId, const uint8_t* aid, uint32_t userIndex, Ptr<void>* virtualData, uint32_t* virtualSize, uint32_t* physicalSize, Ptr<assets::Asset_s>* section, uint32_t* extra) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  if (Entry(debug, userIndex)->virtualData != nullptr) {
    *virtualData = Entry(debug, userIndex)->virtualData;
    *virtualSize = Entry(debug, userIndex)->virtualSize;
    *physicalSize = Entry(debug, userIndex)->physicalSize;
    return 1;
  }
  *extra = 0;
  int32_t error = 0;
  uint32_t size = 0;
  Ptr<void> data = nullptr;
  uint32_t physical = 0;
  assets::Asset_s* loaded = assetSectionLoadFromDisk(aid, &data, &size, &physical, &error, 0);
  video::videoMainUpdateUILoadingScreen();
  if (error != 0) {
    return 0;
  }
  *virtualData = data;
  *virtualSize = size;
  *physicalSize = physical;
  *section = loaded;
  return 1;
}
DETIP_NATIVE(sub_821CCCD0, meDebugLoad);

// meDebugFree(dbId, aid, data): every entry holding data closes what it came in and forgets it.
void meDebugFree(uint32_t dbId, const uint8_t* aid, void* data) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  for (int32_t i = 0; i < static_cast<int32_t>(debug->numEntries); ++i) {
    assetDbDebugEntry_s* entry = Entry(debug, static_cast<uint32_t>(i));
    if (entry->virtualData != data) {
      continue;
    }
    assets::Close(entry->section);
    entry->section = nullptr;
    entry->virtualData = nullptr;
  }
}
DETIP_NATIVE(sub_821CCDD8, meDebugFree);

// meDebugList(dbId, out, maskCount, masks): the index's aids that match the masks, into out.
void meDebugList(uint32_t dbId, assetIdArray_s* out, int32_t maskCount, char** masks) {
  assetIdArrayMakeList(DebugDb(dbId)->aids, out, maskCount, masks);
}
DETIP_NATIVE(sub_821CCE58, meDebugList);

// meDebugListByHash(dbId, out, maskCount, masks) (name proposed): as meDebugList, into a hash tree.
void meDebugListByHash(uint32_t dbId, ds::dsBinaryTree64_s* out, int32_t maskCount, char** masks) {
  assetIdArrayMakeHashTree(DebugDb(dbId)->aids, out, maskCount, masks);
}
DETIP_NATIVE(sub_821CCE88, meDebugListByHash);

// meDebugFind(dbId, aid, name): the aid string of aid into name (128 bytes). The last one found is cached. Returns 1,
// or 0 when the index does not list it.
int32_t meDebugFind(uint32_t dbId, const uint8_t* aid, char* name) {
  const assetDbDebug_s* debug = DebugDb(dbId);
  assetDbDebugStatics_s& statics = Statics();
  if (statics.cachedName != nullptr && LoadAid(statics.cachedAid) == LoadAid(aid)) {
    libcmt::strncpy_s(name, kMaxAidString, statics.cachedName, kMaxAidString - 1);
    return 1;
  }
  const int32_t index = assetIdArraySearchHashI(debug->aids, aid);
  if (index == -1) {
    return 0;
  }
  CopyAid(statics.cachedAid, aid);
  const char* found = assetIdArrayGetString(debug->aids, static_cast<uint32_t>(index));
  statics.cachedName = found;
  libcmt::strncpy_s(name, kMaxAidString, found, kMaxAidString - 1);
  return 1;
}
DETIP_NATIVE(sub_821CCEB8, meDebugFind);

// assetDbDebugGetFileNameForAsset(out, size, aidString, directory): "<root><directory>" and then the aid's parts,
// split at '_': every second part starts a subdirectory, its trailing '_' dropped from the third part on. The root is
// the installed content's (the guest's data root); the installed files are not laid out this way, so nothing native
// opens the path, but the function stays for whoever asks for it.
void assetDbDebugGetFileNameForAsset(char* out, uint32_t size, const char* aidString, const char* directory) {
  libcmt::strncpy_s(out, size, platform::ContentRootText(), size - 1);
  libcmt::strncat_s(out, size, directory, size - 1);
  const char* part = aidString;
  for (int32_t index = 0;; ++index) {
    if ((index & 1) == 0 && index != 0) {
      const uint32_t last = StringLength(out) - 1;
      if (last < size && out[last] == '_' && index > 2) {
        out[last] = 0;
      }
      const uint32_t length = StringLength(out);
      if (length + 1 < size) {
        out[length] = '\\';
        out[length + 1] = 0;
      }
    }
    const char* start = part;
    while (*part != 0 && *part != '_') {
      ++part;
    }
    libcmt::strncat_s(out, 256, start, static_cast<uint32_t>(part - start + 1));
    if (*part == 0) {
      return;
    }
    ++part;
  }
}
DETIP_NATIVE(sub_821CCFB0, assetDbDebugGetFileNameForAsset);

// meGetLoctextFilename(dbId, aid): the file of a type 16 (loctext) aid when the install has it, else null. The guest
// named "<root><loctext dir><hash in hex>" and checked it existed; natively the index names the installed file.
const char* meGetLoctextFilename(uint32_t dbId, const uint8_t* aid) {
  if (AidType(LoadAid(aid)) != kLoctextType) {
    return nullptr;
  }
  return InstalledFile(aid);
}
DETIP_NATIVE(sub_821CD0F8, meGetLoctextFilename);

}  // namespace detip::native::asset
