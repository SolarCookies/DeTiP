// xenontv_taskhandle, native: an XTS task's result turned into the console's own result codes.

#include "core/native.h"
#include "game/xenontv/xenontv.h"

namespace detip::native::xenontv {

namespace {

constexpr uint32_t kTaskPending = 0x8000000Au;
constexpr uint32_t kResultUnknown = 0x80149901u;

}  // namespace

// xenontvTaskHandleTick(result): 0 for a finished task, 0x8000000A while it is pending (2), and a console code for the
// XTS errors it knows (0x80141001 to 0x80141006); any other result is 0x80149901. The XTS codes are compared signed, as
// the original does.
uint32_t xenontvTaskHandleTick(uint32_t hr) {
  const int32_t value = static_cast<int32_t>(hr);
  if (value > static_cast<int32_t>(0x8050003Fu)) {
    if (hr == 0x805103E9u) {
      return 0x80141006u;
    }
    if (value == 0) {
      return 0;
    }
    if (value == 2) {
      return kTaskPending;
    }
    return kResultUnknown;
  }
  if (hr == 0x8050003Fu) {
    return 0x80141003u;
  }
  switch (hr - 0x80500003u) {
    case 0:
      return 0x80141002u;
    case 11:
      return 0x80141004u;
    case 13:
      return 0x80141001u;
    case 41:
      return 0x80141005u;
    default:
      return kResultUnknown;
  }
}
DETIP_NATIVE(sub_822A8750, xenontvTaskHandleTick);

}  // namespace detip::native::xenontv
