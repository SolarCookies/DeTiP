#pragma once

// net_sync_bif classes, native: the bif part classes' create net sync sets, which each part class's init fills on the
// guest (sets 0, 4 and 5: the live, version 1 slave and version 2 creates) with the net module's packers, unpackers,
// sizes and executes. Light on purpose, so the bif part class files can include it.

#include <cstdint>

#include "game/obj/obj_types.h"

namespace detip::native::net {

// A part class's create functions for one version.
struct netSyncBifCreateFunctions_s {
  obj::objNetSyncPackFunc pack;
  obj::objNetSyncUnpackFunc unpack;
  obj::objNetSyncGetSizeFunc size;
  obj::objNetSyncExecuteFunc execute;
};

// The part class of the tag (90 on) given its three create sets. Each version's params size is its class table's (the
// guest shares constant size getters between classes; natively each takes its own create params' size).
void netSyncBifSetClassCreateNetSync(obj::objFunc_s* funcs, int32_t tag, const netSyncBifCreateFunctions_s& live, const netSyncBifCreateFunctions_s& dov1, const netSyncBifCreateFunctions_s& dov2);

}  // namespace detip::native::net
