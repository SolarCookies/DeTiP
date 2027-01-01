#pragma once

// support_pinata_service, native: the structures of the service, permissions, xui, challenges and contract files that
// support A's support_pinata_shop_types.h does not have: the data the photo upload's pips scene opens with, and the
// competition lobby's details message. Same field order as the guest's; the guest sizes are checked in 32 bit pointer
// mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/support/support_pinata_shop_types.h"

namespace detip::native::support {

// What the pips scene calls when the upload's pips are done: the uploaded name (null when nothing was uploaded), the
// uploaded id and whether the pips succeeded (supportPinataPhoto_meOnPipsDone, the guest's 0x8258E5D0).
using supportPinataPhotoPipsDoneFunc = void (*)(void* unused, const char16_t* name, uint64_t id, uint32_t succeeded);

// supportPinataPhotoPipsSceneData_s (name proposed): the 12 bytes the upload's pips scene (113) is opened with: its
// done callback, the upload and the score the entry earns.
struct supportPinataPhotoPipsSceneData_s {
  Fn<supportPinataPhotoPipsDoneFunc> done;    // +0x00
  Ptr<supportPinataPhotoUpload_s> upload;     // +0x04
  uint32_t score;                             // +0x08 the entry's score times ten to its power
};

// The bytes of the competition lobby's details a member is sent.
inline constexpr uint32_t kLobbyDetailsSize = 60;

// supportPinataLobbyDetailsMsg_s (name proposed): the fixed data of the lobby details message (428), 88 bytes: a zero
// word, the member's and this box's xuids (each a 64 bit word the guest keeps 4 byte aligned, the high word first),
// the title id as a tag, the lobby details and the details' first word.
struct supportPinataLobbyDetailsMsg_s {
  uint32_t zero;                              // +0x00
  uint32_t memberXuid[2];                     // +0x04
  uint32_t ownXuid[2];                        // +0x0C
  uint32_t tag;                               // +0x14
  uint8_t details[kLobbyDetailsSize];         // +0x18
  uint32_t detailsWord;                       // +0x54
};

static_assert(sizeof(supportPinataLobbyDetailsMsg_s) == 88 && offsetof(supportPinataLobbyDetailsMsg_s, details) == 24 && offsetof(supportPinataLobbyDetailsMsg_s, detailsWord) == 84);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(supportPinataPhotoPipsSceneData_s) == 12);
#endif

}  // namespace detip::native::support
