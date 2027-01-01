// db_gardensetup, native: garden setup assets.

#include "game/db/db.h"

#include "core/native.h"

namespace detip::native::db {

// dbGardenSetupInit(setup): the vertex and index buffers of the garden setup's meshes made usable where they were
// loaded, on the console. Natively the meshes are the loader's host arrays and the renderer makes its buffers from them
// when the ground first draws (diggablesurface_render.cpp), so nothing is left to set up.
// (IDA places it after dbFloatStream by link order; the beta files it under db_gardensetup.)
void dbGardenSetupInit([[maybe_unused]] dbGardenSetup_s* setup) {}
DETIP_NATIVE(sub_821FAD78, dbGardenSetupInit);

// _netSyncBifPartGetCreateParamsSize(): 40, the bytes of a net message's create parameters (guest bytes, as the
// message carries them). The linker folded the identical constant getters of several files into this one; the PDB
// files it under db_gardensetup.
int32_t _netSyncBifPartGetCreateParamsSize() {
  return 40;
}
DETIP_NATIVE(sub_824FE4A0, _netSyncBifPartGetCreateParamsSize);

}  // namespace detip::native::db
