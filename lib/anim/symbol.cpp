// symbol, native: an animation's symbol tables (blend shapes, custom channels and others), looked up by name or by
// index.

#include "core/native.h"
#include "lib/anim/anim.h"
#include "lib/symboltable/symboltable.h"

namespace detip::native::anim {

namespace {

const symboltable::symboltable* SymbolTable(const animState* anim, uint32_t type) {
  return anim->header->symbols[type];
}

}  // namespace

// animGetSymbolByType(anim, type, symbolShortName, value): 1 with *value the data of the symbol of that long name in
// the type's table, else 0.
uint32_t animGetSymbolByType(const animState* anim, uint32_t type, const char* symbolShortName, uint32_t* value) {
  symboltable::symbol* found = nullptr;
  symboltable::symboltableGetSymbolByLongName(SymbolTable(anim, type), symbolShortName, 0, &found);
  if (found == nullptr) {
    return 0;
  }
  symboltable::symboltableGetDataFromSymbol(found, value);
  return 1;
}
DETIP_NATIVE(sub_82927DD8, animGetSymbolByType);

// animGetSymbolByIndexByType(anim, type, idx, name, value): 1 with *name and *value the long name and the data of
// symbol idx of the type's table, else 0.
uint32_t animGetSymbolByIndexByType(const animState* anim, uint32_t type, uint32_t idx, const char** name, uint32_t* value) {
  const uint32_t count = symboltable::symboltableGetSymbolCount(SymbolTable(anim, type));
  if (count == 0 || !(idx < count)) {
    return 0;
  }
  symboltable::symbol* found = nullptr;
  const char* longName = nullptr;
  symboltable::symboltableGetSymbolByIndex(SymbolTable(anim, type), static_cast<int32_t>(idx), &found);
  symboltable::symboltableGetLongNamePtrFromSymbol(found, &longName);
  *name = longName;
  symboltable::symboltableGetDataFromSymbol(found, value);
  return 1;
}
DETIP_NATIVE(sub_82927E48, animGetSymbolByIndexByType);

}  // namespace detip::native::anim
