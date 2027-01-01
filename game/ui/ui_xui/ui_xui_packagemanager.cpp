// ui_xui_packagemanager, native: the 127 xui packages: each one's asset opened (its native record, the files' trees),
// the files of its dependency list cached beside it, and the owners and scenes using it counted so it is purged when
// the last one goes.

#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_aid.h"
#include "game/ds/ds_list.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ui/ui_xui/ui_xui_managers.h"
#include "game/ui/ui_xui/ui_xui_managers_pending.h"
#include "game/ui/ui_xui/ui_xui_tables.h"
#include "lib/crt/crt.h"

namespace detip::native::ui {

namespace {

constexpr const char* kPrefixPackage = "aid_xuipackage_";      // 0x82129818
constexpr const char* kPrefixCacheFile = "aid_xuicachefile_";  // 0x82129844
constexpr const char* kScenePrefix = "XuiPackage_";             // the scene names of 0x82BE9890
constexpr uint32_t kAidSize = 128;
constexpr int32_t kUserBlocks = 5;    // the user list grows 5 users at a time
constexpr uint32_t kSpareFiles = 5;   // the file list is made with room for 5 more
constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// A copy of a constant name in the arena, so a Ptr can point at it in 32 bit mode.
const char* ArenaString(const char* text) {
  const size_t size = std::strlen(text) + 1;
  char* copy = static_cast<char*>(Allocate(size));
  std::memcpy(copy, text, size);
  return copy;
}

// The guest's package table (0x82BDB0C0): every package empty with its two names.
uiXuiPackage_s* Packages() {
  static uiXuiPackage_s* const table = [] {
    uiXuiPackage_s* packages = NewArray<uiXuiPackage_s>(kXuiPackageCount);
    for (uint32_t index = 0; index < kXuiPackageCount; ++index) {
      packages[index].title = ArenaString(kXuiPackageNames[index].title);
      packages[index].name = ArenaString(kXuiPackageNames[index].name);
    }
    return packages;
  }();
  return table;
}

// A file entry with nothing in it.
void ClearFileEntry(uiXuiPackageFile_s* file) {
  file->type = kXuiPackageFileNone;
  file->data = nullptr;
  asset::StoreAid(file->aid, 0);
}

}  // namespace

// The guest's scene name table (0x82BE9890): "XuiPackage_" and each package's title, in package order, built on
// first use. Read inline by the original, so native only.
const char* uiXuiPackageManagerGetSceneName(int32_t index) {
  static const char* const* const names = [] {
    const char** table = NewArray<const char*>(kXuiPackageCount);
    for (uint32_t package = 0; package < kXuiPackageCount; ++package) {
      const size_t prefix = std::strlen(kScenePrefix), title = std::strlen(kXuiPackageNames[package].title);
      char* name = static_cast<char*>(Allocate(prefix + title + 1));
      std::memcpy(name, kScenePrefix, prefix);
      std::memcpy(name + prefix, kXuiPackageNames[package].title, title + 1);
      table[package] = name;
    }
    return table;
  }();
  return names[index];
}

uiXuiPackage_s* uiXuiPackageGet(uint32_t index) {
  return &Packages()[index];
}

// uiXuiPackageManagerCache(index, owner): the package cached; a user added for the owner (with no handle yet), or
// without an owner the package marked wanted. Returns whether its data is there.
uint32_t uiXuiPackageManagerCache(uint32_t index, void* owner) {
  uiXuiPackage_s* package = uiXuiPackageGet(index);
  if (meCachePackage(package) != 0) {
    if (owner != nullptr) {
      meEnsureUserList(package);
      auto* user = static_cast<uiXuiPackageUser_s*>(ds::dsList2Insert(package->users));
      user->owner = owner;
      user->handle = kNoHandle;
    } else {
      package->wanted = 1;
    }
  }
  return package->data != nullptr ? 1u : 0u;
}
DETIP_NATIVE(sub_822962B8, uiXuiPackageManagerCache);

// meEnsureUserList(package) (name proposed): the package's user list made on first use (5 users at a time).
void meEnsureUserList(uiXuiPackage_s* package) {
  if (package->users != nullptr) {
    return;
  }
  auto* list = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(list, static_cast<int32_t>(sizeof(uiXuiPackageUser_s)), kUserBlocks, 0);
  package->users = list;
}
DETIP_NATIVE(sub_82296338, meEnsureUserList);

// meCachePackage(package): an uncached package opened (aid_xuipackage_<name>), then its files cached. Returns 1 when
// cached or opened, 0 when it did not open. Stage 1 read the package's XUIZ archive whole through the assetMan://
// transport (XuiResourceOpen and XuiResourceReadAll over assetManOpen of the same name) into a block of its own;
// natively the asset is the package's native record (uiXuiPackageData_s, its files' trees), kept open as the package's
// data until it is purged. A package the game's database does not have (21 of the 127 names: the 19 font packages,
// pinata_avatarinfo_display, pinata_journal_story_menu and common_skins) is not opened: stage 1's reader read nothing
// for it, and asking the asset service would stop the program.
uint32_t meCachePackage(uiXuiPackage_s* package) {
  if (package->data != nullptr) {
    return 1;
  }
  char tag[kAidSize];
  uint8_t aid[8];
  asset::assetIdPrintf(tag, "%s%s", kPrefixPackage, static_cast<const char*>(package->name));
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  if (asset::assetDbExists(aid) == 0) {
    return 0;
  }
  const auto* data = static_cast<const uiXuiPackageData_s*>(asset::assetManOpen(tag));
  if (data == nullptr) {
    return 0;
  }
  package->data = data;
  package->dataSize = asset::assetManGetSize(data);
  meCacheFiles(package);
  return 1;
}
DETIP_NATIVE(sub_82296398, meCachePackage);

// uiXuiPackageManagerPurge(package, all): a cached package's data closed (stage 1 freed its block); with all its user list too (and the wanted
// mark); then its cached files closed (the texture and asset ones) and the file list freed.
void uiXuiPackageManagerPurge(uiXuiPackage_s* package, uint32_t all) {
  const uiXuiPackageData_s* data = package->data;
  if (data == nullptr) {
    return;
  }
  asset::assetManCloseData(data);
  package->data = nullptr;
  package->dataSize = 0;
  if (all != 0) {
    ds::dsList2_s* users = package->users;
    // Stage 1 destructs a package without users too (wanted only), clearing guest address 0; natively nothing.
    if (users != nullptr) {
      ds::dsList2Destruct(users);
      gl::glMemFree(users);
    }
    package->users = nullptr;
    package->wanted = 0;
  }
  if (package->files == nullptr) {
    return;
  }
  for (uint32_t index = 0; index < package->fileCount; ++index) {
    ds::dsList_s* files = package->files;
    auto* file = reinterpret_cast<uiXuiPackageFile_s*>(files->base + static_cast<uint32_t>(files->blockSize) * index);
    if (file->type == kXuiPackageFileTexture || file->type == kXuiPackageFileAsset) {
      asset::assetManCloseData(file->data);
    }
  }
  gl::glMemFree(package->files);
  package->files = nullptr;
  package->fileCount = 0;
}
DETIP_NATIVE(sub_82296470, uiXuiPackageManagerPurge);

// meAddDbFilesToList(package, files, count): the first count files of a dependency list added to the package's file
// list (each block cleared): textures through meInitTextureFileCacheEntry, other assets opened by id (a file of no
// known type, or an asset that does not open, stays empty). Returns the files of a known type.
uint32_t meAddDbFilesToList(uiXuiPackage_s* package, const uiXuiCacheFile_s* files, uint32_t count) {
  uint32_t added = 0;
  for (uint32_t index = 0; index < count; ++index) {
    const uiXuiCacheFile_s& entry = files[index];
    // The inlined dsListInsert, growing the list by its allocSize when full.
    auto* file = static_cast<uiXuiPackageFile_s*>(ds::dsListInsert(&package->files));
    gl::glMemClear1(file, 0, sizeof(uiXuiPackageFile_s));
    ++package->fileCount;
    if (entry.type == kXuiPackageFileTexture) {
      meInitTextureFileCacheEntry(file, entry.aid);
      ++added;
    } else if (entry.type == kXuiPackageFileAsset) {
      void* data = asset::assetManOpen_821D1CD0(entry.aid);
      if (data != nullptr) {
        file->data = data;
        file->type = kXuiPackageFileAsset;
        asset::CopyAid(file->aid, entry.aid);
      } else {
        ClearFileEntry(file);
      }
      ++added;
    } else {
      ClearFileEntry(file);
    }
  }
  return added;
}
DETIP_NATIVE(sub_82296548, meAddDbFilesToList);

// meCacheFiles(package): the package's dependency list (aid_xuicachefile_<name>depends, a uiXuiCacheFileList_s) read
// when it exists: a file list made for its files (five spare) and filled, the list asset closed and the file list
// sorted. A list with no files is closed at once.
void meCacheFiles(uiXuiPackage_s* package) {
  char tag[kAidSize];
  uint8_t aid[8];
  asset::assetIdPrintf(tag, "%s%sdepends", kPrefixCacheFile, static_cast<const char*>(package->name));
  asset::statsCommonGetStatsAidFromTag(tag, aid);
  if (asset::assetDbExists(aid) == 0) {
    return;
  }
  const auto* list = static_cast<const uiXuiCacheFileList_s*>(asset::assetManOpen(tag));
  if (list == nullptr) {
    return;
  }
  if (list->files.empty()) {
    asset::assetManCloseData(list);
    return;
  }
  const uint32_t count = static_cast<uint32_t>(list->files.size());
  package->files = ds::dsListAllocX(static_cast<int32_t>(sizeof(uiXuiPackageFile_s)), static_cast<int32_t>(count + kSpareFiles));
  meAddDbFilesToList(package, list->files.data(), count);
  asset::assetManCloseData(list);
  ds::dsList_s* files = package->files;
  if (!(files->top > files->base)) {
    return;
  }
  crt::qsort(files->base, files->listSize, files->blockSize, meCompareKeys);
}
DETIP_NATIVE(sub_82296700, meCacheFiles);

// meInitTextureFileCacheEntry(file, aid): a texture's file entry: the asset opened by id when the id is set and in the
// database (its data and id kept). Returns 1, or 0 with the entry left empty.
uint32_t meInitTextureFileCacheEntry(uiXuiPackageFile_s* file, const uint8_t* aid) {
  if (asset::LoadAid(aid) != 0 && asset::assetDbExists(aid) != 0) {
    void* data = asset::assetManOpen_821D1CD0(aid);
    if (data != nullptr) {
      file->data = data;
      file->type = kXuiPackageFileTexture;
      asset::CopyAid(file->aid, aid);
      return 1;
    }
  }
  asset::StoreAid(file->aid, 0);
  file->type = kXuiPackageFileNone;
  file->data = nullptr;
  return 0;
}
DETIP_NATIVE(sub_82296808, meInitTextureFileCacheEntry);

// uiXuiPackageManagerGetResource(index, aid): the cached file entry of a cached package that has the aid (a binary
// search of the sorted file list), null when there is none.
const uiXuiPackageFile_s* uiXuiPackageManagerGetResource(uint32_t index, const uint8_t* aid) {
  uiXuiPackage_s* package = uiXuiPackageGet(index);
  if (package->data == nullptr) {
    return nullptr;
  }
  const ds::dsList_s* files = package->files;
  if (files == nullptr) {
    return nullptr;
  }
  uint8_t* top = files->top;
  uint8_t* first = files->base;
  if (!(top > first)) {
    return nullptr;
  }
  return static_cast<const uiXuiPackageFile_s*>(ds::meBinarySearch(files, first, top - files->blockSize, meCompareKeyWith, const_cast<uint8_t*>(aid)));
}
DETIP_NATIVE(sub_822968E8, uiXuiPackageManagerGetResource);

// uiXuiPackageManagerHandleSceneRemoved(index, owner, handle): the users of a cached package that match the owner (or
// the handle without an owner) removed; an unwanted package left without users is purged whole.
void uiXuiPackageManagerHandleSceneRemoved(uint32_t index, void* owner, uint32_t handle) {
  uiXuiPackage_s* package = uiXuiPackageGet(index);
  if (package->data == nullptr) {
    return;
  }
  ds::dsList2_s* users = package->users;
  if (users == nullptr) {
    return;
  }
  // The walk over the users as they were at its start, a removed user's place looked at again.
  int32_t end = static_cast<int32_t>((users->top - users->base) / sizeof(uiXuiPackageUser_s));
  for (int32_t at = 0; at < end; ++at) {
    auto* user = reinterpret_cast<uiXuiPackageUser_s*>(users->base + sizeof(uiXuiPackageUser_s) * static_cast<uint32_t>(at));
    const bool match = owner != nullptr ? static_cast<void*>(user->owner) == owner : user->handle == handle;
    if (match) {
      ds::dsList2RemoveBlock(package->users, user);
      --at;
      --end;
    }
  }
  if (package->data == nullptr || package->wanted != 0) {
    return;
  }
  const ds::dsList2_s* usersNow = package->users;
  if (usersNow->top != usersNow->base) {
    return;
  }
  uiXuiPackageManagerPurge(package, 1);
}
DETIP_NATIVE(sub_82296A20, uiXuiPackageManagerHandleSceneRemoved);

}  // namespace detip::native::ui
