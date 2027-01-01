// tolower, native: the guest runtime's ASCII lowering of a character (stage 1 sdk/libcmt/tolower.cpp). It reads no
// locale, unlike the host's.

#include "lib/crt/crt.h"
#include "core/native.h"

namespace detip::native::crt {

// tolower(c): c with 'A' to 'Z' lowered; anything else, negative values and EOF included, is returned as it is.
int32_t tolower(int32_t c) {
  return static_cast<uint32_t>(c) - 'A' > 25 ? c : c + 32;
}
DETIP_NATIVE(sub_82AE2648, tolower);

}  // namespace detip::native::crt
