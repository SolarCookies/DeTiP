// pinataactor_body_flag, native: the pinata body's flag bytes, and the byte of a flag by its id.

#include <cstdint>

#include "game/pinataactor/pinataactor_body/pinataactor_body_support.h"
#include "game/serialise/serialise.h"
#include "core/native.h"

namespace detip::native::pinataactor {

namespace {

// The byte of each flag id among the flag bytes (g_actorBodyFlagOffsets, 0x82BF7DE8). The table proper holds the first
// six; the original reads on into the words after it (reqsizeArray) for higher ids, so they are kept as it reads them.
constexpr uint8_t kFlagOffsets[] = {
    38, 39, 40, 42, 41, 0,                                                   // g_actorBodyFlagOffsets
    8, 16, 8, 8, 8, 8, 8, 8, 32, 8, 40, 24, 24, 40, 80, 16, 16, 16, 16, 8,  // reqsizeArray
    16, 8, 56, 24, 16, 16, 8, 24, 16, 56, 136, 16, 16, 16, 8, 8, 16, 16, 8, 8,
    16, 16, 8, 8,
};

}  // namespace

// The byte of a flag: the flag bytes (+0x410) at the flag's offset from the table. Native only: the original inlines
// it.
uint8_t& pinataactorBodyFlag(pinataactorBodyInst_s* body, uint32_t flag) {
  return body->flags[kFlagOffsets[flag]];
}

// pinataactorBodyFlag_Serialise(stream, flag): the flag's 152 bytes, as a loop (the stream's isSerialisingLoop set
// around it). Returns 1.
int32_t pinataactorBodyFlag_Serialise(serialise::serialiseStream_s* stream, uint8_t* flag) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, kPinataBodyFlagBytes);
  stream->isSerialisingLoop = 1;
  for (uint32_t i = 0; i < kPinataBodyFlagBytes; ++i) {
    serialise::RWByte(stream, flag + i, "byteArrayData");
  }
  stream->isSerialisingLoop = 0;
  return 1;
}
DETIP_NATIVE(sub_82501090, pinataactorBodyFlag_Serialise);

}  // namespace detip::native::pinataactor
