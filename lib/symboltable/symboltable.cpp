// symboltable, native: tables of named values, looked up by index, by name through a sorted hash index, or by name
// with a comparator when the table has no index.

#include "lib/symboltable/symboltable.h"

#include <cstring>

#include "lib/hash/elfhash.h"
#include "lib/symboltable/symboltable_pending.h"
#include "core/native.h"

namespace detip::native::symboltable {

namespace {

// The name a lookup of `type` matches in entry, or false for a type that matches no name.
bool SymbolName(const symbol* entry, uint32_t type, const char** name) {
  if (type < kLongName) {
    *name = entry->shortName;
    return true;
  }
  if (type == kLongName) {
    *name = entry->longName;
    return true;
  }
  return false;
}

// The comparator a table without a hash index is searched with: the guest's strcmp (0x82AE53E0). Only its zero is
// read, which the host strcmp gives for the same strings.
int32_t StringCompare(const char* a, const char* b) {
  return std::strcmp(a, b);
}

// HashComparisonFunc in the shape bsearch calls it.
int32_t CompareHashEntries(const void* a, const void* b) {
  return HashComparisonFunc(static_cast<const hashTableEntry*>(a), static_cast<const hashTableEntry*>(b));
}

}  // namespace

// HashComparisonFunc(a, b): the bsearch order of two hash entries: by hash, then by their second word.
int32_t HashComparisonFunc(const hashTableEntry* a, const hashTableEntry* b) {
  const int32_t difference = static_cast<int32_t>(a->hash - b->hash);
  if (difference != 0) {
    return difference;
  }
  return static_cast<int32_t>(a->index - b->index);
}
DETIP_NATIVE(sub_829366D8, HashComparisonFunc);

// symboltableGetSymbolCount(table): the symbols, 0 without a table.
uint32_t symboltableGetSymbolCount(const symboltable* table) {
  if (table == nullptr) {
    return 0;
  }
  return table->numSymbols;
}
DETIP_NATIVE(sub_82936700, symboltableGetSymbolCount);

// symboltableGetSymbolByIndex(table, idx, theSymbol): 1 with *theSymbol symbol idx, else 0 with *theSymbol null. The
// original stores that null even without theSymbol (to guest address 0); here a null theSymbol is left alone.
uint32_t symboltableGetSymbolByIndex(const symboltable* table, int32_t idx, symbol** theSymbol) {
  if (table != nullptr && theSymbol != nullptr && idx >= 0 && static_cast<uint32_t>(idx) < table->numSymbols) {
    *theSymbol = table->symbols + idx;
    return 1;
  }
  if (theSymbol != nullptr) {
    *theSymbol = nullptr;
  }
  return 0;
}
DETIP_NATIVE(sub_82936718, symboltableGetSymbolByIndex);

// symboltableGetLongNamePtrFromSymbol(theSymbol, name): *name is the symbol's long name. IDA calls this one
// symboltableGetDataFromSymbol; the beta's GetDataFromSymbol reads +8 and is 82936770.
void symboltableGetLongNamePtrFromSymbol(const symbol* theSymbol, const char** name) {
  *name = theSymbol->longName;
}
DETIP_NATIVE(sub_82936760, symboltableGetLongNamePtrFromSymbol);

// symboltableGetDataFromSymbol(theSymbol, data): *data is the symbol's value.
void symboltableGetDataFromSymbol(const symbol* theSymbol, uint32_t* data) {
  *data = theSymbol->data;
}
DETIP_NATIVE(sub_82936770, symboltableGetDataFromSymbol);

// GetSymbolByComparator(table, name, index, type, theSymbol, comparator): 1 with *theSymbol the index-th symbol (from
// 0) whose name of `type` the comparator finds equal to name, else 0 with *theSymbol null, which is stored first.
uint32_t GetSymbolByComparator(const symboltable* table, const char* name, int32_t index, uint32_t type, symbol** theSymbol, SymbolComparator comparator) {
  *theSymbol = nullptr;
  if (table == nullptr || name == nullptr || comparator == nullptr) {
    return 0;
  }
  int32_t found = 0;
  symbol* const end = table->symbols + table->numSymbols;
  for (symbol* entry = table->symbols; entry < end; ++entry) {
    const char* entryName;
    if (!SymbolName(entry, type, &entryName) || entryName == nullptr) {
      continue;
    }
    if (comparator(entryName, name) != 0) {
      continue;
    }
    if (index == found) {
      *theSymbol = entry;
      return 1;
    }
    ++found;
  }
  return 0;
}
DETIP_NATIVE(sub_82936780, GetSymbolByComparator);

// GetSymbolByName(table, name, index, type, theSymbol): 1 with *theSymbol the index-th symbol (from 0) whose name of
// `type` is name, found through the type's hash index (bsearch on hashElfHash, then forward over equal hashes), or by
// strcmp over every symbol without one. Otherwise 0 with *theSymbol null, except for an unknown type, which stores
// nothing. The original stores the null through a null theSymbol too; here that is skipped. Its stop when the entry
// address wraps to 0 has no host meaning and is left out.
uint32_t GetSymbolByName(const symboltable* table, const char* name, int32_t index, uint32_t type, symbol** theSymbol) {
  if (table == nullptr || name == nullptr || theSymbol == nullptr) {
    if (theSymbol != nullptr) {
      *theSymbol = nullptr;
    }
    return 0;
  }
  const hashTableEntry* hashTable;
  if (type < kLongName) {
    hashTable = table->shortHashTable;
  } else if (type == kLongName) {
    hashTable = table->longHashTable;
  } else {
    return 0;
  }
  if (hashTable == nullptr) {
    return GetSymbolByComparator(table, name, index, type, theSymbol, StringCompare);
  }
  hashTableEntry key{};
  key.hash = hash::hashElfHash(name);
  key.index = 0;
  const hashTableEntry* entry = static_cast<const hashTableEntry*>(libcmt::bsearch(&key, hashTable, table->numSymbols, sizeof(hashTableEntry), CompareHashEntries));
  if (entry != nullptr) {
    int32_t found = 0;
    const hashTableEntry* const end = hashTable + table->numSymbols;
    for (; entry < end && entry->hash == key.hash; ++entry) {
      const char* entryName;
      if (SymbolName(entry->symbol, type, &entryName) && std::strcmp(entryName, name) == 0) {
        if (found == index) {
          *theSymbol = entry->symbol;
          return 1;
        }
        ++found;
      }
    }
  }
  *theSymbol = nullptr;
  return 0;
}
DETIP_NATIVE(sub_82936858, GetSymbolByName);

// symboltableGetSymbolByLongName(table, name, index, theSymbol): GetSymbolByName on the long names.
uint32_t symboltableGetSymbolByLongName(const symboltable* table, const char* name, int32_t index, symbol** theSymbol) {
  return GetSymbolByName(table, name, index, kLongName, theSymbol);
}
DETIP_NATIVE(sub_829369B8, symboltableGetSymbolByLongName);

}  // namespace detip::native::symboltable
