#pragma once

// XtsLsp SecureV2Address (from the IDB), native (stage 2): SecureV2Address::Initialize (retail 0x82ACBB48, Xbox Live
// middleware with no stage 1 version, converted straight from the IDB). Only the fields Initialize writes are laid
// out; the class's other members come with the rest of the middleware, which has no native version yet.

#include <cstdint>

#include "core/native_ptr.h"

namespace detip::native::xtslsp {

struct TransactionLogEntry_s;  // a reference counted transaction log entry (its table: add a reference, drop one)

// Ref<TransactionLogEntry>: a counted reference, the entry at +4 and the link the entry's add and drop are given at
// +8.
struct RefTransactionLogEntry_s {
  uint8_t unknown_00[4];             // +0x00
  Ptr<TransactionLogEntry_s> entry;  // +0x04
  uint8_t link[4];                   // +0x08 what the entry's reference calls are handed
};

// SecureV2Address: a secure address of the Live service, its value (+0x10), whether it is set (+0x14) and the
// transaction log entry it came from (+0x18).
struct SecureV2Address_s {
  uint8_t unknown_00[16];           // +0x00
  uint32_t address;                 // +0x10
  uint8_t initialized;              // +0x14
  uint8_t unknown_15[3];            // +0x15
  RefTransactionLogEntry_s source;  // +0x18
};

void SecureV2Address__Initialize(SecureV2Address_s* self, uint32_t address, TransactionLogEntry_s* source);

// Pending: Ref<TransactionLogEntry>::operator=(ref, entry) (sub_82A7B7F0): the new entry referenced (its add given the
// link) and the old one dropped.
void Ref_TransactionLogEntry__operator_assign(RefTransactionLogEntry_s* ref, TransactionLogEntry_s* entry);

}  // namespace detip::native::xtslsp
