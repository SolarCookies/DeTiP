#pragma once

// ds_pagelist, native: fixed size blocks from a memory container, freed blocks queued for reuse.

#include <cstdint>

#include "game/ds/ds_types.h"

namespace detip::native::ds {

void* dsPageListInsert(dsPageList_s* list);
uint8_t* dsPageListGetFirst(const dsPageList_s* list, dsPageListIter_s* iter);

}  // namespace detip::native::ds
