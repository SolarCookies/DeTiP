// support_pinata_audio_netsync, native: the live message that keeps the ambient tune in step between the boxes of a
// session.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"

namespace detip::native::support {

using namespace pinata_label;

namespace {

constexpr uint32_t kMsgAmbientTuneSet = 393;

}  // namespace

// supportPinataAudioNetSyncSendAmbientTuneSet(target, tune): the tune sent to the session's boxes (the target box, or
// every box when the target is negative, through mode 2 rather than 1).
void supportPinataAudioNetSyncSendAmbientTuneSet(uint32_t target, uint32_t tune) {
  const uint32_t value = tune;
  uint8_t* buffer = GetDataBuffer(1u);
  live::netPackInst_s* pack = net::netPackGetAmbientTunePack();
  net::netPackInstCompressTo(pack, buffer, &value, 0u, 0u);
  const uint32_t mode = (static_cast<int8_t>(target) < 0 ? 1u : 0u) + 1u;
  live::liveSessionGroupSendMessage(live::liveSessionsGetCurrent(), mode, target, 1u, kMsgAmbientTuneSet, kChannelGame, nullptr, buffer, net::netPackInstGetBits(pack), 0u);
  ReleaseDataBuffer(buffer);
}
DETIP_NATIVE(sub_825606E8, supportPinataAudioNetSyncSendAmbientTuneSet);

// meAudioNetSyncMsgHandler(unused, msg, offset): a received ambient tune message unpacked and its tune set. Returns 0.
uint32_t meAudioNetSyncMsgHandler([[maybe_unused]] uint32_t unused, live::liveMsg_s* msg, uint32_t offset) {
  uint32_t value = 0;
  net::netPackInstCompressFrom(live::liveMsgsInstGetHeaderPack(), msg, &value, 0u, offset);
  uint8_t* buffer = GetDataBuffer(0u);
  live::liveMsgsInstUnpackUsingStaticBufferForEx(msg, nullptr, buffer, 0u, offset);
  if ((value & 0xFFFFu) == kMsgAmbientTuneSet) {
    net::netPackInstCompressFrom(net::netPackGetAmbientTunePack(), buffer, &value, 0u, 0u);
    entity::scenecontrol::entitySceneControlPinataAmbientTuneSetEvent(value);
  }
  ReleaseDataBuffer(buffer);
  return 0;
}
DETIP_NATIVE(sub_825607C0, meAudioNetSyncMsgHandler);

}  // namespace detip::native::support
