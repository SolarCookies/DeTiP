// serialise_functionaddress, native: the game functions a save may point to (A* callbacks, eat handlers).
//
// A function pointer field is saved like any pointer, as the number of what it points to, and the number of a function
// is its guest address: every save starts with an address node for each of these functions holding that address, so a
// read can register it. A native save has to store the same addresses, so the module keeps a table between host
// functions and guest addresses. A module whose callbacks a save points to installs them when it goes native
// (serialiseFunctionAddressInstall).
//
// The original saves any function's address, also of one no address node registers (a flower head's eaten callback),
// which reads back as null. A function that is not installed is saved as null here, with a warning in the log, so a
// missing install costs one callback and never the player's game. Reading a listed function that is not installed
// stops the program.

#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <unordered_map>

#include "game/serialise/serialise.h"
#include "core/native.h"
#include "platform/platform_log.h"

namespace detip::native::serialise {

namespace {

struct FunctionAddress {
  uint32_t address;
  const char* name;
};

// In the order they are serialised. The first is no function: the pointer value -1.
constexpr FunctionAddress kFunctionAddresses[] = {
    {0xFFFFFFFF, "InvalidPointerFFFFFFFF"},
    {0x8253D108, "sceneMainPinataAStarPathObjectNodeListPreRelease"},
    {0x8253D130, "sceneMainPinataAStarPathObjectNodeListUpdated"},
    {0x8255FBD8, "supportPinataAStarFillIsNodeClear"},
    {0x82399DA8, "entityMindPinataAnimalTrappedCountNodesCB"},
    {0x824F5BB0, "imapPropagateAStarFillIsNodeIncludedCB"},
    {0x824F5C80, "imapPropagateAStarFillActionCB"},
    {0x82312078, "entityAvatarPinataBifPlantWeedSpecialAbilityWeedEaten"},  // entityAvatarPinataBifPlantWeedEaten
    {0x8235F050, "entityAvatarPinataSeedEaten"},
    {0x8236F1A8, "entityAvatarPinataSweetEaten"},
    {0x8234DAF0, "entityAvatarPinataLifeSweetEaten"},
};

// The installed functions, both ways.
struct FunctionTable {
  std::mutex mutex;
  std::unordered_map<serialiseAnyFunction, uint32_t> guestOf;
  std::unordered_map<uint32_t, serialiseAnyFunction> hostOf;
};

FunctionTable& TheFunctionTable() {
  static FunctionTable* const table = new FunctionTable;
  return *table;
}

bool IsSavedFunction(uint32_t guestAddress) {
  for (const FunctionAddress& function : kFunctionAddresses) {
    if (function.address == guestAddress) {
      return true;
    }
  }
  return false;
}

}  // namespace

// serialiseFunctionAddress_Serialise(stream): reads or writes the address of every function a save may point to.
void serialiseFunctionAddress_Serialise(serialiseStream_s* stream) {
  for (const FunctionAddress& function : kFunctionAddresses) {
    serialiseStreamRW_FunctionAddressX(stream, function.address, function.name);
  }
}
DETIP_NATIVE(sub_8227E238, serialiseFunctionAddress_Serialise);

// function is the native version of the guest function at guestAddress, one of those a save may point to (native only).
void serialiseFunctionAddressInstall(uint32_t guestAddress, serialiseAnyFunction function) {
  if (!IsSavedFunction(guestAddress) || guestAddress == 0xFFFFFFFF) {
    std::fprintf(stderr, "detip native: 0x%08X is not a function a save points to\n", guestAddress);
    std::abort();
  }
  FunctionTable& table = TheFunctionTable();
  std::lock_guard lock(table.mutex);
  table.guestOf[function] = guestAddress;
  table.hostOf[guestAddress] = function;
}

// The guest address a save stores for function, 0 for null and for one that is not installed (native only).
uint32_t serialiseFunctionAddressGetGuest(serialiseAnyFunction function) {
  if (function == nullptr) {
    return 0;
  }
  FunctionTable& table = TheFunctionTable();
  std::lock_guard lock(table.mutex);
  const auto found = table.guestOf.find(function);
  if (found == table.guestOf.end()) {
    platform::LogWarn("serialise: a function a save points to is not installed ({}); it is saved as none", reinterpret_cast<const void*>(function));
    return 0;
  }
  return found->second;
}

// The host function a save's function address stands for, null for 0 (native only).
serialiseAnyFunction serialiseFunctionAddressGetHost(uint32_t guestAddress) {
  if (guestAddress == 0) {
    return nullptr;
  }
  FunctionTable& table = TheFunctionTable();
  std::lock_guard lock(table.mutex);
  const auto found = table.hostOf.find(guestAddress);
  if (found == table.hostOf.end()) {
    std::fprintf(stderr, "detip native: the saved function 0x%08X has no native version installed\n", guestAddress);
    std::abort();
  }
  return found->second;
}

}  // namespace detip::native::serialise
