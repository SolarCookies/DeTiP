#pragma once

// symboltable, native (stage 2): the structures of stage 1 lib/symboltable/symboltable_types.h on host data: tables
// of named values with an optional sorted hash index per kind of name.
//
// Same names, fields and order as the guest structures, little endian, with every guest address a Ptr
// (native_ptr.h), so in 32 bit pointer mode the sizes and offsets are the guest's (checked below).

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::symboltable {

// symbol: a named value.
struct symbol {
  Ptr<const char> longName;
  Ptr<const char> shortName;
  uint32_t data;
};

// hashTableEntry: one entry of a symbol table's sorted hash index, ordered by both words (HashComparisonFunc).
struct hashTableEntry {
  uint32_t hash;                    // hashElfHash of the name
  uint32_t index;                   // the key's second word, 0 in a lookup
  Ptr<::detip::native::symboltable::symbol> symbol;  // qualified: the field takes the type's name
};

// symboltable: symbols with an optional hash index per kind of name.
struct symboltable {
  uint32_t numSymbols;
  Ptr<symbol> symbols;                 // symbol[numSymbols]
  Ptr<hashTableEntry> shortHashTable;  // hashTableEntry[numSymbols], sorted
  Ptr<hashTableEntry> longHashTable;   // hashTableEntry[numSymbols], sorted
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 lib/symboltable/symboltable_types.h).
static_assert(sizeof(symbol) == 0xC && sizeof(hashTableEntry) == 0xC && sizeof(symboltable) == 0x10);
#endif

// Which name a lookup matches: GetSymbolByName and GetSymbolByComparator take it as their type.
inline constexpr uint32_t kShortName = 0;
inline constexpr uint32_t kLongName = 1;

}  // namespace detip::native::symboltable
