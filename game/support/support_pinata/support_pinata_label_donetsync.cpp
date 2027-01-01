// support_pinata_label_donetsync, native: the pinata label's net packing for the DOV1 dynamic object messages.

#include <cstdint>

#include "core/native.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_pending.h"
#include "game/support/support_pinata_label_support.h"

namespace detip::native::support {

using namespace pinata_label;

// supportPinataLabelDOV1NetSyncPack(label, buffer, offset): the label's raw data packed at the bit offset *offset with
// the DOV1 label packs.
void supportPinataLabelDOV1NetSyncPack(const supportPinataLabelRawData_s* label, uint8_t* buffer, uint32_t* offset) {
  PackLabel(net::netPackGetLabelDov1Pack(), net::netPackGetLabelDov1ElementPack(), label, buffer, offset);
}
DETIP_NATIVE(sub_8257F040, supportPinataLabelDOV1NetSyncPack);

// supportPinataLabelDOV1NetSyncUnpack(label, buffer, offset): a packed label read back into its received form.
void supportPinataLabelDOV1NetSyncUnpack(supportPinataLabelReceived_s* label, const uint8_t* buffer, uint32_t* offset) {
  UnpackLabel(net::netPackGetLabelDov1Pack(), net::netPackGetLabelDov1ElementPack(), label, buffer, offset);
}
DETIP_NATIVE(sub_8257F158, supportPinataLabelDOV1NetSyncUnpack);

}  // namespace detip::native::support
