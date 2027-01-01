// serialise_file_header, native: the header every save starts with, and the optional strings that follow it.

#include "game/serialise/serialise.h"
#include "game/serialise/serialise_savedata.h"
#include "core/native.h"

namespace detip::native::serialise {

namespace {

// The position after the string at `at`, past its terminator.
const uint8_t* SkipString(const uint8_t* at) {
  while (*at != 0) {
    ++at;
  }
  return at + 1;
}

}  // namespace

// serialiseFileHeaderProcess(header, currentChar): currentChar moved past the strings the header's save flags say
// follow it. The header is a save's, big endian.
const uint8_t* serialiseFileHeaderProcess(const uint8_t* header, const uint8_t* currentChar) {
  const uint32_t flags = LoadBig32(header + savedata::kHeaderSaveFlags);
  if ((flags & savedata::kSaveFlagFirstString) != 0) {
    currentChar = SkipString(currentChar);
  }
  if ((flags & savedata::kSaveFlagSecondString) != 0) {
    currentChar = SkipString(currentChar);
  }
  return currentChar;
}
DETIP_NATIVE(sub_8227C2E8, serialiseFileHeaderProcess);

}  // namespace detip::native::serialise
