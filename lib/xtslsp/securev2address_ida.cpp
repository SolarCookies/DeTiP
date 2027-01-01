// securev2address_ida, native: SecureV2Address::Initialize, an address set with the transaction log entry it came
// from. Retail 0x82ACBB48 (Xbox Live middleware, built unoptimised in retail), with no stage 1 version, so converted
// straight from the IDB.

#include "lib/xtslsp/securev2address_ida.h"

#include "core/native.h"

namespace detip::native::xtslsp {

// SecureV2Address__Initialize(self, address, source): the address kept, the address marked set and the source entry
// referenced.
void SecureV2Address__Initialize(SecureV2Address_s* self, uint32_t address, TransactionLogEntry_s* source) {
  self->address = address;
  self->initialized = 1;
  Ref_TransactionLogEntry__operator_assign(&self->source, source);
}
DETIP_NATIVE(sub_82ACBB48, SecureV2Address__Initialize);

}  // namespace detip::native::xtslsp
