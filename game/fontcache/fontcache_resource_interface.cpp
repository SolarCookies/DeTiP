// fontcache_resource_interface, native: the small block allocator the font cache allocates from, the read completion
// routine, and the map of open font files by name (g_mapFileNameHandle): its static construction and destruction,
// clearing, erase, insert and the tree rotations.
// The font files are opened once, kept open and read a block at a time through the platform's files
// (fontcache_pending.h), and the font renderer started. Also the std::map<ushort, ConnectionData> node constructor the
// linker placed here (sub_82A90FF8), which belongs to the network code's map.

#include <atomic>
#include <cstring>

#include "game/asset/asset.h"
#include "game/fontcache/fontcache.h"
#include "game/fontcache/fontcache_files_types.h"
#include "game/fontcache/fontcache_tree.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/fontcache/fontcache_pending.h"
#include "game/loc/loc.h"
#include "game/video/video.h"

namespace detip::native::fontcache {

// fontcacheGetFileMap(): the file map, made empty on first use.
fontcacheFileMap_s* fontcacheGetFileMap() {
  static fontcacheFileMap_s* const map = [] {
    // Constructed empty as its static initialiser constructs it (FileMapStaticInit), but kept for the program's life:
    // nothing natively runs the initialiser, and its destructor at exit would free into an arena already gone.
    fontcacheFileMap_s* made = New<fontcacheFileMap_s>();
    tree::ConstructMapHead(made, static_cast<fontcacheFileNode_s*>(Allocate(sizeof(fontcacheFileNode_s))));
    return made;
  }();
  return map;
}

// fontcacheGetPools(): the pre cache pools, made cleared on first use.
fontcachePools_s* fontcacheGetPools() {
  static fontcachePools_s* const pools = New<fontcachePools_s>();
  return pools;
}

// fontcacheFontCache(): the font cache, null until fontRendererInit makes it.
CFontCache*& fontcacheFontCache() {
  static CFontCache* cache = nullptr;
  return cache;
}

// XGetDiskSectorSize(error, bytes, overlapped) (IDA's name; the font reads' completion routine): the read marked done.
void XGetDiskSectorSize([[maybe_unused]] uint32_t error, [[maybe_unused]] uint32_t bytes, fontcacheOverlapped_s* overlapped) {
  overlapped->event = 1;
}
DETIP_NATIVE(sub_8220F448, XGetDiskSectorSize);

// Game_Malloc(size, file, line): a 12 or 52 byte block from the pre cache pools while they are on and not used up,
// else glMemAlloc's.
void* Game_Malloc(uint32_t size, [[maybe_unused]] const char* file, [[maybe_unused]] uint32_t line) {
  fontcachePools_s* pools = fontcacheGetPools();
  if (pools->enabled != 0) {
    uint8_t* block = nullptr;
    if (size == kPoolSmallBlock) {
      if (pools->smallNext.get() < pools->smallEnd.get()) {
        block = pools->smallNext;
        pools->smallNext = block + size;
      }
    } else if (size == kPoolLargeBlock) {
      if (pools->largeNext.get() < pools->largeEnd.get()) {
        block = pools->largeNext;
        pools->largeNext = block + size;
      }
    } else {
      return gl::glMemAlloc(size);
    }
    if (block != nullptr) {
      return block;
    }
  }
  return gl::glMemAlloc(size);
}
DETIP_NATIVE(sub_8220F600, Game_Malloc);

bool fontcachePoolsContain(const void* p) {
  const fontcachePools_s* pools = fontcacheGetPools();
  if (pools->enabled == 0) {
    return false;
  }
  const auto* const at = static_cast<const uint8_t*>(p);
  const bool small = at >= pools->smallStart.get() && at < pools->smallEnd.get();
  const bool large = at >= pools->largeStart.get() && at < pools->largeEnd.get();
  return small || large;
}

// std::allocator<node>::deallocate(self, p, count): the node freed.
void TreeNodeDeallocate([[maybe_unused]] void* self, void* p, [[maybe_unused]] uint32_t count) {
  Free(p);
}
DETIP_NATIVE(sub_82AA7AB8, TreeNodeDeallocate);

// The subtree under node erased (self, node): each node's right subtree first, then the node, down its left side. One
// guest function for both maps.
template <typename Map>
void FileMapEraseSubtree(Map* self, typename Map::Node* node) {
  while (!node->isNil) {
    FileMapEraseSubtree(self, node->right.get());
    typename Map::Node* left = node->left;
    Free(node);
    node = left;
  }
}
template void FileMapEraseSubtree<fontcacheFileMap_s>(fontcacheFileMap_s* self, fontcacheFileNode_s* node);
template void FileMapEraseSubtree<fontcacheFontMap_s>(fontcacheFontMap_s* self, fontcacheFontNode_s* node);
DETIP_NATIVE(sub_8220FA68, FileMapEraseSubtree);

// The file map cleared: its tree erased, its head linked to itself, its size 0.
void FileMapClear(fontcacheFileMap_s* self) {
  tree::ClearMap(self);
}
DETIP_NATIVE(sub_8220FA08, FileMapClear);

// dynamic_atexit_destructor_for_g_mapFileNameHandle(): the file map destroyed.
void FileMapAtExit() {
  FileMapDestroy(fontcacheGetFileMap());
}
DETIP_NATIVE(sub_82B1C118, FileMapAtExit);

// The file map destroyed: every node erased, its head freed.
void FileMapDestroy(fontcacheFileMap_s* self) {
  tree::Destroy(self, FileMapEraseRange);
}
DETIP_NATIVE(sub_8220F858, FileMapDestroy);

// dynamic_initializer_for_g_mapFileNameHandle(): the file map constructed empty, its destructor registered. Returns
// what atexit returns.
int FileMapStaticInit() {
  fontcacheFileMap_s* map = fontcacheGetFileMap();
  tree::ConstructMapHead(map, static_cast<fontcacheFileNode_s*>(Allocate(sizeof(fontcacheFileNode_s))));
  return std::atexit(FileMapAtExit);
}
DETIP_NATIVE(sub_82B16238, FileMapStaticInit);

// The file map's erase(result, self, first, last): the nodes from first up to last erased (the whole tree at once, by
// FileMapClear, when the range is all of it); *result is last.
fontcacheFileIterator_s* FileMapEraseRange(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, fontcacheFileIterator_s first, fontcacheFileIterator_s last) {
  return tree::EraseRange(result, self, first, last, FileMapClear);
}
DETIP_NATIVE(sub_8220FD48, FileMapEraseRange);

// The file map's insert(result, self, value): value (a name and its handle) inserted unless its name is there; *result
// is the iterator to the name's node and whether it was inserted.
fontcacheMapInsertResult_s<fontcacheFileMap_s>* FileMapInsert(fontcacheMapInsertResult_s<fontcacheFileMap_s>* result, fontcacheFileMap_s* self, const fontcacheFileMap_s::Pair* value) {
  return tree::Insert(result, self, value);
}
DETIP_NATIVE(sub_8220F8C8, FileMapInsert);

// The file map's _Lrotate(self, where): where's right child put in its place, where as its left child.
void FileMapRotateLeft(fontcacheFileMap_s* self, fontcacheFileNode_s* where) {
  tree::RotateLeft(self, where);
}
DETIP_NATIVE(sub_8220FE38, FileMapRotateLeft);

// The file map's _Rrotate(self, where): where's left child put in its place, where as its right child.
void FileMapRotateRight(fontcacheFileMap_s* self, fontcacheFileNode_s* where) {
  tree::RotateRight(self, where);
}
DETIP_NATIVE(sub_8220FEB8, FileMapRotateRight);

// The file map's _Insert(result, self, addLeft, where, value): a node for value hung under where, the tree rebalanced;
// *result is the new node's iterator.
fontcacheFileIterator_s* FileMapInsertNode(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, bool addLeft, fontcacheFileNode_s* where, const fontcacheFileMap_s::Pair* value) {
  return tree::InsertNode(result, self, addLeft, where, value);
}
DETIP_NATIVE(sub_8220FAD0, FileMapInsertNode);

// The file map's erase(result, self, where): where's node unlinked, the tree rebalanced, the node freed; *result is the
// iterator after it.
fontcacheFileIterator_s* FileMapEraseAt(fontcacheFileIterator_s* result, fontcacheFileMap_s* self, fontcacheFileIterator_s where) {
  return tree::EraseAt(result, self, where);
}
DETIP_NATIVE(sub_8220FF38, FileMapEraseAt);

namespace {

// The font files: opened for overlapped unbuffered reads, read in blocks of whole disc sectors.
constexpr uint32_t kGenericRead = 0x80000000u;
constexpr uint32_t kFileShareRead = 1;
constexpr uint32_t kOpenExisting = 3;
constexpr uint32_t kOverlappedNoBuffering = 0x60000000u;  // FILE_FLAG_OVERLAPPED | FILE_FLAG_NO_BUFFERING
constexpr uint32_t kInvalidHandle = 0xFFFFFFFFu;
constexpr uint32_t kReadBlock = 0x20000;  // what Game_ResourceLoad reads at most, cut to whole sectors
constexpr uint32_t kProbeBytes = 2048;    // what OptimizeFileAccessByKeepingFileHandle reads of each file
constexpr uint32_t kSourceLine = 116;
constexpr uint32_t kSleepMilliseconds = 1000;
constexpr const char* kSourceFile = "..\\..\\Ghoulies\\game\\fontcache\\fontcache_resource_interface.cpp";

// The font cache's texture size and glyph limits.
constexpr uint32_t kFontCacheSize = 1920;
constexpr uint32_t kFontCacheGlyphLimit = 48;
constexpr uint32_t kEFail = 0x80004005u;

// The disc's sector size (0x82BF70EC) and the sector aligned offset of the last block Game_ResourceLoad read
// (0x82C321D8).
uint32_t& SectorSize() {
  static uint32_t size = 2048;
  return size;
}

uint32_t& LastReadOffset() {
  static uint32_t offset = 0;
  return offset;
}

// divwu after its zero check: a zero divisor traps on the guest (the trap only logs) and gives 0.
uint32_t Divide(uint32_t dividend, uint32_t divisor) {
  if (divisor == 0) {
    return 0;
  }
  return dividend / divisor;
}

// Game_Free, inlined where the font files are read: a block of the pools stays, any other is glMemFree'd.
void GameFree(void* block) {
  const fontcachePools_s* pools = fontcacheGetPools();
  if (pools->enabled != 0) {
    const uint8_t* const address = static_cast<const uint8_t*>(block);
    if (!(address < pools->smallStart.get()) && address < pools->smallEnd.get()) {
      return;
    }
    if (!(address < pools->largeStart.get()) && address < pools->largeEnd.get()) {
      return;
    }
  }
  gl::glMemFree(block);
}

// The open handle of the font file of that name (the map's lower bound by name address), 0 when the map has none.
uint32_t FindFileHandle(const char* name) {
  fontcacheFileNode_s* const head = fontcacheGetFileMap()->head;
  fontcacheFileNode_s* found = head;
  for (fontcacheFileNode_s* node = head->parent; node->isNil == 0;) {
    if (node->key.get() < name) {
      node = node->right;
    } else {
      found = node;
      node = node->left;
    }
  }
  if (found == head || name < found->key.get()) {
    return 0;
  }
  return found->value;
}

}  // namespace

// A std::map<ushort, ConnectionData> node's pair constructed from its key and its value (the linker placed it here):
// both copies are folded into helpers that only return their first argument, so nothing is written. The node.
void* TreeNodeConstruct(void* node, [[maybe_unused]] const uint8_t* key, [[maybe_unused]] const void* value) {
  return node;
}
DETIP_NATIVE(sub_82A90FF8, TreeNodeConstruct);

// OptimizeFileAccessByKeepingFileHandle(): every font file opened once and kept open in the file map by its name. Each
// is read once (its last 2048 byte block, waited for) so the disc has it ready.
void OptimizeFileAccessByKeepingFileHandle() {
  FileMapClear(fontcacheGetFileMap());
  uint8_t index = 0;
  for (FontInfo* info = MetaFontCollection__GetFontInfo(0); info != nullptr; info = MetaFontCollection__GetFontInfo(++index)) {
    const char* const fileName = info->fileName.c_str();
    const platform::Handle file = platform::FileCreate(fileName, kGenericRead, kFileShareRead, kOpenExisting, kOverlappedNoBuffering);
    if (file == kInvalidHandle) {
      continue;
    }
    const uint32_t size = platform::FileGetSize(file, nullptr);
    char prefix[4];
    std::memcpy(prefix, fileName, 3);  // strncpy of 3 characters: the name is always longer
    prefix[3] = 0;
    void* const buffer = Game_Malloc(kProbeBytes, kSourceFile, kSourceLine);
    fontcacheOverlapped_s overlapped{};
    overlapped.event = 0;
    overlapped.internal = 0;
    overlapped.internalHigh = 0;
    overlapped.offset = (size - 1) & ~(kProbeBytes - 1);
    overlapped.offsetHigh = 0;
    const auto completion = [](uint32_t error, uint32_t bytes, void* block) { XGetDiskSectorSize(error, bytes, static_cast<fontcacheOverlapped_s*>(block)); };
    if (platform::FileReadEx(file, buffer, kProbeBytes, &overlapped, completion) == 0) {
      platform::GetLastError();
    } else {
      while (std::atomic_ref<uint32_t>(overlapped.event).load() == 0) {
        platform::SleepEx(kSleepMilliseconds, 1);
      }
    }
    GameFree(buffer);
    fontcacheFileMap_s::Pair value;
    value.value = file;
    value.key = fileName;
    fontcacheMapInsertResult_s<fontcacheFileMap_s> result;
    FileMapInsert(&result, fontcacheGetFileMap(), &value);
  }
}
DETIP_NATIVE(sub_8220F458, OptimizeFileAccessByKeepingFileHandle);

// Game_ResourceLoad(name, buffer, size, offset, completion): an asynchronous read of the kept font file of that name
// into buffer, from offset rounded down to a sector, of 128 KB cut to whole sectors (one sector when they are bigger).
// The overlapped block is glMemAlloc'd here and left to the completion; size is not read.
void Game_ResourceLoad(const char* name, void* buffer, [[maybe_unused]] uint32_t size, uint32_t offset, void (*completion)(uint32_t error, uint32_t bytes, void* overlapped)) {
  const uint32_t sector = SectorSize();
  uint32_t bytes = kReadBlock;
  if (sector > kReadBlock) {
    bytes = sector;
  } else if (kReadBlock - Divide(kReadBlock, sector) * sector != 0) {
    bytes = Divide(kReadBlock, sector) * sector;
  }
  const platform::Handle file = FindFileHandle(name);
  fontcacheOverlapped_s* const overlapped = static_cast<fontcacheOverlapped_s*>(gl::glMemAlloc(sizeof(fontcacheOverlapped_s)));
  const uint32_t alignedSector = SectorSize();
  const uint32_t aligned = Divide(offset, alignedSector) * alignedSector;
  overlapped->event = 0;
  overlapped->offsetHigh = 0;
  overlapped->internal = 0;
  overlapped->internalHigh = 0;
  overlapped->offset = aligned;
  LastReadOffset() = aligned;
  platform::FileReadEx(file, buffer, bytes, overlapped, completion);
}
DETIP_NATIVE(sub_8220F6D8, Game_ResourceLoad);

namespace {

// An asset opened by its name ("aid_<type>_<name>"), null when it cannot be opened.
const void* OpenAssetByName(const char* name) {
  uint8_t aid[asset::kAidSize];
  asset::statsCommonGetStatsAidFromTag(name, aid);
  return asset::assetManOpen_821D1CD0(aid);
}

void CloseAsset(const void* data) {
  if (data != nullptr) {
    asset::assetManCloseData(data);
  }
}

}  // namespace

// fontRendererInit(): the font cache made on the device to draw with (1920 by 1920, glyphs up to 48), the meta fonts of
// the language's meta font list registered, the resource loader started, the font files kept open, and the language's
// pre cache list preloaded. E_FAIL without a device or a cache. On the console both lists were files of
// GAME:\Beta\vincedata\ read by path; natively they are vincedata assets, open while they are read.
uint32_t fontRendererInit() {
  gpu::D3DDevice* device = *video::videoMainGetDeviceOverride();
  if (device == nullptr) {
    device = render::renderGetDevice();
    if (device == nullptr) {
      return kEFail;
    }
  }
  CFontCache* const cache = CFontCache__CreateInstance(kFontCacheSize, kFontCacheSize, device, kFontCacheGlyphLimit, kFontCacheGlyphLimit);
  fontcacheFontCache() = cache;
  if (cache == nullptr) {
    return kEFail;
  }
  const auto* const metaFonts = static_cast<const fontcacheMetaFontList_s*>(OpenAssetByName(appGetFontcacheMetadataAsset(loc::locMainGetWorkspace().language)));
  MetaFontCollection__Init(metaFonts);
  CloseAsset(metaFonts);
  CResourceLoader__ResourceLoaderInit(device, fontcacheFontCache());
  OptimizeFileAccessByKeepingFileHandle();
  const char* precache = "aid_vincedata_pinata_precache_euro";
  switch (loc::locMainGetWorkspace().language) {
    case 8:
      precache = "aid_vincedata_pinata_precache_korean";
      break;
    case 9:
      precache = "aid_vincedata_pinata_precache_tradchinese";
      break;
    case 10:
      precache = "aid_vincedata_pinata_precache_simpchinese";
      break;
    case 11:
      precache = "aid_vincedata_pinata_precache_japanese";
      break;
    default:
      break;
  }
  const auto* const list = static_cast<const fontcachePreCacheList_s*>(OpenAssetByName(precache));
  const uint32_t result = appFontCachePreCache(list);
  CloseAsset(list);
  return result;
}
DETIP_NATIVE(sub_82210360, fontRendererInit);

}  // namespace detip::native::fontcache
