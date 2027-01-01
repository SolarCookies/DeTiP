// net_pack_dopinata, native: the version 1 dynamic object pinata packs: flags, and the cursor carrying an avatar.

#include "core/native.h"
#include "game/cursor/cursor.h"
#include "game/net/net_pack.h"

namespace detip::native::net {

namespace {

netPackDOV1PinataWorkspace_s g_netPackDOV1Pinata;

}  // namespace

netPackDOV1PinataWorkspace_s* netPackDOV1PinataGetWorkspace() {
  return &g_netPackDOV1Pinata;
}

// netPackDOV1PinataCompressBoolTo(buffer, flag, extraOffset): a flag as one bit. Returns its bits.
uint32_t netPackDOV1PinataCompressBoolTo(uint8_t* buffer, int32_t flag, uint32_t extraOffset) {
  const netPackInst_s* pack = &g_netPackDOV1Pinata.packs[0];
  const uint32_t value = flag != 0 ? 1u : 0u;
  netPackInstCompressTo(pack, buffer, &value, 0u, extraOffset);
  return pack->firstEntry[0].sizeInBits;
}
DETIP_NATIVE(sub_824F9308, netPackDOV1PinataCompressBoolTo);

// netPackDOV1PinataCompressBoolFrom(buffer, flag, extraOffset): a flag read, 1 or 0. Returns its bits. (The original
// reads into a local it leaves uninitialised; it is cleared here.)
uint32_t netPackDOV1PinataCompressBoolFrom(const uint8_t* buffer, uint32_t* flag, uint32_t extraOffset) {
  const netPackInst_s* pack = &g_netPackDOV1Pinata.packs[0];
  uint32_t value = 0u;
  netPackInstCompressFrom(pack, buffer, &value, 0u, extraOffset);
  *flag = value != 0 ? 1u : 0u;
  return pack->firstEntry[0].sizeInBits;
}
DETIP_NATIVE(sub_824F9368, netPackDOV1PinataCompressBoolFrom);

// netPackDOV1PinataCompressCarryingCursor(avatar, buffer, offset): when a cursor carries avatar, the cursor's session
// key written at *offset, which moves past it.
void netPackDOV1PinataCompressCarryingCursor(avatar::avatarInst_s* avatar, uint8_t* buffer, uint32_t* offset) {
  const cursor::cursorInst_s* cursor = cursor::cursorMainGetCursorCarryingAvatar(avatar);
  if (cursor == nullptr) {
    return;
  }
  const uint32_t bits = netPackCommonCompressSessionKeyTo(buffer, static_cast<uint8_t>(cursor->sessionKey), *offset);
  *offset += bits;
}
DETIP_NATIVE(sub_824F93D8, netPackDOV1PinataCompressCarryingCursor);

}  // namespace detip::native::net
