#include "game/live/live_msgs/live_msgs_buffer.h"

#include "game/live/live.h"

namespace detip::native::live {

uint8_t* GetDataBuffer(uint32_t clear) {
  return static_cast<uint8_t*>(meLiveMsgsInstGetDataBuffer(clear));
}

void ReleaseDataBuffer(uint8_t* buffer) {
  meLiveMsgsInstReleaseDataBuffer(buffer);
}

uint8_t* UnpackLiveMsg(const void* msg, uint32_t offset) {
  uint8_t* const buffer = GetDataBuffer(0);
  liveMsgsInstUnpackUsingStaticBufferForEx(static_cast<const uint8_t*>(msg), nullptr, buffer, nullptr, offset);
  return buffer;
}

}  // namespace detip::native::live
