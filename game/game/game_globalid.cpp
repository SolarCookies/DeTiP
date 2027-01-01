// game_globalid, native: 16 byte ids that are unique across consoles (stage 1 game/game/game_globalid.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/game/game.h"
#include "game/serialise/serialise.h"

namespace detip::native::game {

namespace {

constexpr const char* kNameUniqueId = "uniqueId";  // 0x8211587C

}  // namespace

// gameGlobalIdAreEqual(a, b): whether the two ids' 16 bytes are the same, compared as two 64 bit words.
int32_t gameGlobalIdAreEqual(const uint8_t* a, const uint8_t* b) {
  for (uint32_t offset = 0; offset < kGlobalIdSize; offset += 8) {
    uint64_t left;
    uint64_t right;
    std::memcpy(&left, b + offset, sizeof(left));
    std::memcpy(&right, a + offset, sizeof(right));
    if (left != right) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_822217A8, gameGlobalIdAreEqual);

// gameGlobalId_Serialise(stream, id): the id's bytes as the block "uniqueId".
int32_t gameGlobalId_Serialise(serialise::serialiseStream_s* stream, uint8_t* id) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kGlobalIdSize);
  serialise::serialiseStreamRW_BlockX(stream, id, kNameUniqueId, kGlobalIdSize);
  return 1;
}
DETIP_NATIVE(sub_82221828, gameGlobalId_Serialise);

}  // namespace detip::native::game
