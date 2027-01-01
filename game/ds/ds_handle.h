#pragma once

// ds_handle, native: reference counted handles to objects, their units from a page list. A handle is a pointer to its
// unit. Its serialisers are in ds_serialise.h.

#include "game/ds/ds_types.h"

namespace detip::native::ds {

void dsHandleDelete(dsHandleWorkspace_s* workspace, dsHandleUnit_s** handlePtr);
void dsHandleCompare(dsHandleWorkspace_s* workspace, dsHandleUnit_s** handlePtr);

}  // namespace detip::native::ds
