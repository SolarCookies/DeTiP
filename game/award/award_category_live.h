#pragma once

// award_category_live, native: the Xbox Live systems' passes the linker placed in stage 1 game/award/award_category.cpp
// (award.h, the award module's own header, does not declare them).

#include <cstdint>

namespace detip::native::award {

int32_t meLiveSystemsTickCallback();
void meLiveSystemsCallLastSlot();

}  // namespace detip::native::award

namespace detip::native::live {

struct liveMainWorkspace_s;
struct liveMainSubProcessesTable_s;

// As game/live/live.h declares them (that header cannot be included beside award_pending.h yet:
// liveSessionObjSyncFindEntry clashes).
liveMainWorkspace_s* liveMainGetWorkspace();
const liveMainSubProcessesTable_s* liveMainGetSubProcesses();
int32_t liveMainTickPostScene(int32_t canTick);

}  // namespace detip::native::live
