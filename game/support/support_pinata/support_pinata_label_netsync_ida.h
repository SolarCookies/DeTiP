#pragma once

// support pinata label netsync (from the IDB), native (stage 2): the vision card reader's step and state machine and
// its column readers' callback (retail 0x82654388, 0x82653A60 and 0x8264F6F0, never decompiled in stage 1
// game/support/support_pinata/support_pinata_label_netsync.cpp, converted straight from the IDB).

#include <cstdint>

#include "game/support/support_pinata_label_types.h"

namespace detip::native::support {

uint32_t visionCardReaderStep(visionWorkspace_s* vision);
uint32_t visionCardReaderUpdateState(visionWorkspace_s* vision, visionCardReader_s* reader);
uint32_t visionReadCardRecord(void* reader, visionCardReader_s* cardReader, visionColumnReader_s* column);

}  // namespace detip::native::support
