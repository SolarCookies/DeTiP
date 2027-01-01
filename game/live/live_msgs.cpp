// live_msgs, native: the message module's start up, and the comparison of sequence numbers that wrap at 1023 (stage
// 1 game/live/live_msgs.cpp).

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/live/live_support.h"
#include "game/net/net_pack.h"

namespace detip::native::live {

namespace {

// The message header's pack (the guest's entries at 0x82BF1B40): id, sequence, properties, size and sender.
constexpr net::netPackEntry_s kMsgsInstPackEntries[] = {
    net::U32Entry(0, 488),
    net::U32Entry(0, 1023),
    net::U32Entry(0, 15),
    net::U32Entry(0, kStorageDataBits),
    net::U32Entry(0, 1),
};

// The results of liveMsgsCompareSequence.
constexpr uint32_t kSequenceNewer = 0x00140A02u;
constexpr uint32_t kSequenceOlder = 0x00140A03u;
constexpr uint32_t kSequenceTooFar = 0x80140A04u;
constexpr int32_t kSequenceWindow = 255;
constexpr int32_t kSequenceWrap = 1023;

}  // namespace

// liveMsgsInit(params) (name proposed: the message sub process's init): the size callbacks from the params, the
// message header's pack set up, and the list of data buffers. Returns 0.
int32_t liveMsgsInit(const liveMainParams_s* params) {
  liveMsgsWorkspace_s* workspace = liveMsgsGetWorkspace();
  workspace->getSizeInBitsFn = params->getSizeFromData;
  workspace->getSizeInBitsFromIdFn = params->getSize;
  net::netPackInstInit(liveMsgsGetPack(), kMsgsInstPackEntries);
  ds::dsList2ConstructX(liveMsgsGetDataBuffers(), sizeof(liveMsgsDataBuffer_s), 4, 0);
  return 0;
}
DETIP_NATIVE(sub_82232298, liveMsgsInit);

// liveMsgsCompareSequence(last, sequence): whether sequence is newer or older than last, within a window of 255 and
// across the wrap at 1023; anything further off is an error.
uint32_t liveMsgsCompareSequence(uint32_t last, uint32_t sequence) {
  const int32_t a = static_cast<int32_t>(last & 0xFFFF);
  const int32_t b = static_cast<int32_t>(sequence & 0xFFFF);
  if (b > a) {
    if (b - a < kSequenceWindow) {
      return kSequenceNewer;
    }
    return a - b + kSequenceWrap < kSequenceWindow ? kSequenceOlder : kSequenceTooFar;
  }
  if (a - b < kSequenceWindow) {
    return kSequenceOlder;
  }
  return b - a + kSequenceWrap < kSequenceWindow ? kSequenceNewer : kSequenceTooFar;
}
DETIP_NATIVE(sub_82232330, liveMsgsCompareSequence);

}  // namespace detip::native::live
