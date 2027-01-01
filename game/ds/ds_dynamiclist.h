#pragma once

// ds_dynamiclist, native: a dsList_s of blocks whose removed blocks are reused, through a list of their offsets.

#include "game/ds/ds_types.h"

namespace detip::native::ds {

void* dsDynamicListInsert(dsDynamicList_s* list);

}  // namespace detip::native::ds
