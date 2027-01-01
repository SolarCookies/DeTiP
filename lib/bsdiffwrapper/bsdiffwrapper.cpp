// bsdiffwrapper, native: applying a diff: a header of three numbers, then commands of a type byte and a length, then
// the bytes the commands insert.

#include <cstring>

#include "core/native.h"
#include "lib/bsdiffwrapper/bsdiffwrapper.h"

namespace detip::native::bsdiff {

namespace {

constexpr uint32_t kHeaderBytes = 12;  // three numbers, the command count first
constexpr uint32_t kCommandBytes = 5;  // a type byte and a number

constexpr uint8_t kCopyOld = 0;  // copy from the old file
constexpr uint8_t kReplace = 1;  // skip old bytes, insert as many from the data
constexpr uint8_t kInsert = 2;   // insert from the data
constexpr uint8_t kSkipOld = 3;  // skip old bytes

}  // namespace

// bsdiffApplyDiff(old, oldSize, out, outSize, diff): the new file written to out from old and the diff's commands (the
// sizes are not read). The guest decodes the header's three numbers in place and reads the count back from there each
// pass; natively the diff stays as it is and the decoded count is kept in a local.
void bsdiffApplyDiff(const uint8_t* old, uint32_t oldSize, uint8_t* out, uint32_t outSize, const uint8_t* diff) {
  (void)oldSize;
  (void)outSize;
  const int32_t count = offtin(diff);
  const uint8_t* data = diff + static_cast<uint32_t>(count) * kCommandBytes + kHeaderBytes;
  uint32_t oldPos = 0;
  uint32_t outPos = 0;
  uint32_t dataPos = 0;
  const uint8_t* command = diff + kHeaderBytes;
  if (count <= 0) {
    return;
  }
  int32_t i = 0;
  do {
    const uint8_t type = command[0];
    const uint32_t length = static_cast<uint32_t>(offtin(command + 1));
    if (type == kCopyOld) {
      std::memmove(out + outPos, old + oldPos, length);
      outPos += length;
      oldPos += length;
    } else if (type == kReplace || type == kInsert) {
      if (type == kReplace) {
        oldPos += length;
      }
      std::memcpy(out + outPos, data + dataPos, length);
      outPos += length;
      dataPos += length;
    } else if (type == kSkipOld) {
      oldPos += length;
    }
    ++i;
    command += kCommandBytes;
  } while (i < count);
}
DETIP_NATIVE(sub_82ADDF90, bsdiffApplyDiff);

}  // namespace detip::native::bsdiff
