#pragma once

// symboltable, native: tables of named values, looked up by index, by name through a sorted hash index, or by name
// with a comparator when the table has no index.

#include <cstdint>

#include "lib/symboltable/symboltable_types.h"

namespace detip::native::symboltable {

// The comparator GetSymbolByComparator matches names with: 0 when they are equal, as strcmp answers.
using SymbolComparator = int32_t (*)(const char* a, const char* b);

int32_t HashComparisonFunc(const hashTableEntry* a, const hashTableEntry* b);
uint32_t symboltableGetSymbolCount(const symboltable* table);
uint32_t symboltableGetSymbolByIndex(const symboltable* table, int32_t idx, symbol** theSymbol);
void symboltableGetLongNamePtrFromSymbol(const symbol* theSymbol, const char** name);
void symboltableGetDataFromSymbol(const symbol* theSymbol, uint32_t* data);
uint32_t GetSymbolByComparator(const symboltable* table, const char* name, int32_t index, uint32_t type, symbol** theSymbol, SymbolComparator comparator);
uint32_t GetSymbolByName(const symboltable* table, const char* name, int32_t index, uint32_t type, symbol** theSymbol);
uint32_t symboltableGetSymbolByLongName(const symboltable* table, const char* name, int32_t index, symbol** theSymbol);

}  // namespace detip::native::symboltable
