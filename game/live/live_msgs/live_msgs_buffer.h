#pragma once

// live_msgs_buffer, native: the buffers messages are packed into and unpacked to, as every net sync module uses them.

#include <cstdint>

namespace detip::native::live {

// A message data buffer, its bytes zeroed when `clear` is 1. ReleaseDataBuffer lets it go.
uint8_t* GetDataBuffer(uint32_t clear);
void ReleaseDataBuffer(uint8_t* buffer);

// A received message (liveMsg_s, which the modules know by two names) unpacked from `offset` into a data buffer, which
// the caller lets go.
uint8_t* UnpackLiveMsg(const void* msg, uint32_t offset);

}  // namespace detip::native::live
