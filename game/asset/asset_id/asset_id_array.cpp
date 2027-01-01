// asset_id_array, native: arrays of aid strings with a tree from each aid's 64 bit hash to its index, listing them, and
// the database lookups that share the file.

#include <cstring>

#include "core/native.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"
#include "game/ds/ds_binarytree.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "lib/crt/crt.h"

namespace detip::native::asset {

namespace {

constexpr uint32_t kPrefixSize = 128;

// The 64 bit hash of an aid string as a number.
uint64_t HashOf(const char* aidString) {
  uint8_t hash[kAidSize];
  statsCommonGetStatsAidFromTag(aidString, hash);
  return LoadAid(hash);
}

// Where assetIdArrayMakeList sends an aid that passes the masks: into another array, or into a 64 bit tree by hash.
struct ListToArray {
  assetIdArray_s* out;
  void Add(const char* aidString) const {
    if (assetIdArraySearchI(out, aidString) == -1) {
      assetIdArrayInsertNoSearch(out, aidString, out->aidList.listSize);
    }
    out->isSortedAlphabetically = 0;
  }
  void AddUnsorted(const char* aidString) const { assetIdArrayInsert(out, aidString); }
};

struct ListToTree {
  ds::dsBinaryTree64_s* tree;
  void Add(const char* aidString) const {
    uint8_t hash[kAidSize];
    statsCommonGetStatsAidFromTag(aidString, hash);
    if (assetIdArraySearchAidHash(tree, hash) == -1) {
      ds::dsBinaryTree64AddNode(tree, LoadAid(hash), tree->nodeCount);
    }
  }
  void AddUnsorted(const char* aidString) const { Add(aidString); }
};

// assetIdArrayMakeList and its hash twin. A sorted array is searched for the masks without a wildcard joined by '_'
// (a binary search with glStringCompare) and scanned from there until the entries stop starting with that prefix;
// entries before the first that does are still taken. An unsorted array is scanned whole.
template <typename Sink>
void MakeList(const assetIdArray_s* source, const Sink& sink, int32_t maskCount, char* const* masks) {
  const auto passes = [&](const char* aidString) { return aidString != nullptr && (maskCount == 0 || assetIdDebugMaskName(aidString, maskCount, masks) != 0); };

  if (source->isSortedAlphabetically == 0) {
    const uint32_t stride = source->keepUnsortedIndex == 0 ? kAidStringSize : kAidEntryWithIndexSize;
    const uint8_t* top = source->aidList.top;
    for (const uint8_t* entry = source->aidList.base; entry < top; entry += stride) {
      if (passes(reinterpret_cast<const char*>(entry))) {
        sink.AddUnsorted(reinterpret_cast<const char*>(entry));
      }
    }
    return;
  }

  char prefix[kPrefixSize];
  prefix[0] = 0;
  std::memset(prefix + 1, 0, kPrefixSize - 1);
  const uint32_t blockSize = source->aidList.blockSize;
  for (int32_t i = 0; i < maskCount; ++i) {
    const char* mask = masks[i];
    if (mask == nullptr || std::strstr(mask, "*") != nullptr) {
      continue;
    }
    // The size passed is the whole buffer's, not what is left of it after the prefix so far, as on the guest.
    const uint32_t length = StringLength(prefix);
    libcmt::sprintf_s(prefix + length, kPrefixSize, "%s%s", i == 0 ? "" : "_", mask);
  }
  const uint32_t prefixLength = StringLength(prefix);

  // The binary search: state 2 went up, 1 went down, 0 found; it leaves entry at the last middle it computed.
  const uint16_t count = source->aidList.listSize;
  uint8_t* const base = source->aidList.base;
  int32_t low = 0;
  int32_t high = static_cast<int32_t>(count) - 1;
  int32_t middle = high / 2;
  uint8_t* entry = count == 0 ? nullptr : base + static_cast<ptrdiff_t>(middle) * blockSize;
  if (count != 0) {
    while (low <= high) {
      const int32_t order = gl::glStringCompare(prefix, reinterpret_cast<const char*>(entry));
      int32_t state;
      if (order > 0) {
        state = 2;
        low = middle + 1;
      } else if (order < 0) {
        state = 1;
        high = middle - 1;
      } else {
        state = 0;
      }
      middle = (high + low) / 2;
      entry = base + static_cast<ptrdiff_t>(middle) * blockSize;
      if (state <= 0) {
        break;
      }
    }
  }
  int32_t matching;
  if (entry == nullptr) {
    entry = base;
    matching = 0;
  } else {
    matching = 1;
  }

  const uint8_t* top = source->aidList.top;
  for (; entry < top; entry += blockSize) {
    const char* aidString = reinterpret_cast<const char*>(entry);
    if (matching != 0) {
      const int32_t order = std::strncmp(aidString, prefix, prefixLength);
      if (matching == 1) {
        if (order == 0) {
          matching = 2;
        }
      } else if (matching == 2 && order != 0) {
        return;
      }
    }
    if (passes(aidString)) {
      sink.Add(aidString);
    }
  }
}

// The tree of an array emptied: its node memory and its path stack destructed.
void DestructTree(ds::dsBinaryTree64_s* tree) {
  ds::dsMemoryContainerDestruct(&tree->nodeMemory.memoryContainer);
  ds::dsList2Destruct(&tree->nodeStack);
}

}  // namespace

// assetDbFindByHash(name, aid) (name proposed): the aid string of aid into name from the first database that finds
// it; 1, or 0 with name emptied.
int32_t assetDbFindByHash(char* name, const uint8_t* aid) {
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    const assetDb_s* db = DbSlot(i);
    if (db->id == 0 || db->findFunc == nullptr) {
      continue;
    }
    if (db->findFunc(db->id, aid, name) != 0) {
      return 1;
    }
  }
  name[0] = 0;
  return 0;
}
DETIP_NATIVE(sub_821D09D8, assetDbFindByHash);

// assetDbGetUserData(dbId): the database with that id (callers read its userData), or null.
assetDb_s* assetDbGetUserData(uint32_t dbId) {
  for (int32_t i = 0; i < kAssetDbCount; ++i) {
    if (DbSlot(i)->id == dbId) {
      return DbSlot(i);
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_821D0A58, assetDbGetUserData);

// assetIdArrayAllocX(allocSize, unused): a new empty array of 87 byte aid strings.
assetIdArray_s* assetIdArrayAllocX(uint32_t allocSize, uint32_t unused) {
  assetIdArray_s* array = static_cast<assetIdArray_s*>(gl::glMemAlloc(static_cast<uint32_t>(sizeof(assetIdArray_s))));
  ds::dsList2ConstructX(&array->aidList, kAidStringSize, static_cast<int32_t>(allocSize), 0);
  ds::dsBinaryTree64Construct(&array->hashSortedTree, allocSize);
  array->isSortedAlphabetically = 0;
  array->keepUnsortedIndex = 0;
  return array;
}
DETIP_NATIVE(sub_821D0AA8, assetIdArrayAllocX);

// assetIdArraySort(array): the strings sorted alphabetically (glStringCompare) and the hash tree rebuilt over the new
// indices.
void assetIdArraySort(assetIdArray_s* array) {
  const uint32_t count = array->aidList.listSize;
  if (count == 0) {
    return;
  }
  if (array->aidList.top > array->aidList.base) {
    libcmt::qsort(array->aidList.base, count, array->aidList.blockSize, j_glStringCompare);
  }
  ds::dsBinaryTree64_s* tree = &array->hashSortedTree;
  DestructTree(tree);
  ds::dsBinaryTree64Construct(tree, count);
  const uint32_t stride = array->keepUnsortedIndex == 0 ? kAidStringSize : kAidEntryWithIndexSize;
  const uint8_t* top = array->aidList.top;
  uint32_t index = 0;
  for (const uint8_t* entry = array->aidList.base; entry < top; entry += stride) {
    ds::dsBinaryTree64AddNode(tree, HashOf(reinterpret_cast<const char*>(entry)), index);
    ++index;
  }
  array->isSortedAlphabetically = 1;
}
DETIP_NATIVE(sub_821D0B18, assetIdArraySort);

// assetIdArraySearchI(array, aidString): the index of the string's aid, or -1.
int32_t assetIdArraySearchI(const assetIdArray_s* array, const char* aidString) {
  return SearchTree64(&array->hashSortedTree, HashOf(aidString));
}
DETIP_NATIVE(sub_821D0C18, assetIdArraySearchI);

// assetIdArraySearchHashI(array, aid) (IDA names it assetIdArraySearchI as well): the index of an aid, or -1.
int32_t assetIdArraySearchHashI(const assetIdArray_s* array, const uint8_t* aid) {
  return SearchTree64(&array->hashSortedTree, LoadAid(aid));
}
DETIP_NATIVE(sub_821D0CB0, assetIdArraySearchHashI);

// assetIdArrayInsert(array, aidString): the string's index, added at the end when the array lacks it. The array is
// no longer sorted.
int32_t assetIdArrayInsert(assetIdArray_s* array, const char* aidString) {
  int32_t index = assetIdArraySearchI(array, aidString);
  if (index == -1) {
    index = static_cast<int32_t>(assetIdArrayInsertNoSearch(array, aidString, array->aidList.listSize));
  }
  array->isSortedAlphabetically = 0;
  return index;
}
DETIP_NATIVE(sub_821D0D08, assetIdArrayInsert);

// assetIdArrayInsertNoSearch(array, aidString, index): the string added at the end and its hash to the tree. Without
// keepUnsortedIndex the index is the string's position, whatever was passed; with it, it is stored after the string.
uint32_t assetIdArrayInsertNoSearch(assetIdArray_s* array, const char* aidString, uint32_t index) {
  const uint64_t hash = HashOf(aidString);
  if (array->keepUnsortedIndex == 0) {
    index = array->aidList.listSize;
    char* entry = static_cast<char*>(ds::dsList2Insert(&array->aidList));
    libcmt::strncpy_s(entry, kAidStringSize, aidString, kAidStringSize - 1);
  } else {
    char* entry = static_cast<char*>(ds::dsList2Insert(&array->aidList));
    libcmt::strncpy_s(entry, kAidStringSize, aidString, kAidStringSize - 1);
    std::memcpy(entry + kAidUnsortedIndexOffset, &index, sizeof(index));
  }
  ds::dsBinaryTree64AddNode(&array->hashSortedTree, hash, index);
  array->isSortedAlphabetically = 0;
  return index;
}
DETIP_NATIVE(sub_821D0D60, assetIdArrayInsertNoSearch);

// assetIdArrayMakeList(array, out, maskCount, masks): the strings of array that match the masks, added to out.
void assetIdArrayMakeList(const assetIdArray_s* array, assetIdArray_s* out, int32_t maskCount, char* const* masks) {
  MakeList(array, ListToArray{out}, maskCount, masks);
}
DETIP_NATIVE(sub_821D0DF0, assetIdArrayMakeList);

// assetIdArrayMakeHashTree(array, tree, maskCount, masks) (name proposed): the hashes of the strings of array that
// match the masks, added to a 64 bit tree, each with the tree's node count as its data.
void assetIdArrayMakeHashTree(const assetIdArray_s* array, ds::dsBinaryTree64_s* tree, int32_t maskCount, char* const* masks) {
  MakeList(array, ListToTree{tree}, maskCount, masks);
}
DETIP_NATIVE(sub_821D1120, assetIdArrayMakeHashTree);

// assetIdArrayFree(array): the tree, the strings and the array freed.
void assetIdArrayFree(assetIdArray_s* array) {
  DestructTree(&array->hashSortedTree);
  ds::dsList2Destruct(&array->aidList);
  gl::glMemFree(array);
}
DETIP_NATIVE(sub_821D14A0, assetIdArrayFree);

const char* assetIdArrayGetString(const assetIdArray_s* array, uint32_t index) {
  return reinterpret_cast<const char*>(array->aidList.base + static_cast<ptrdiff_t>(array->aidList.blockSize) * index);
}

}  // namespace detip::native::asset
