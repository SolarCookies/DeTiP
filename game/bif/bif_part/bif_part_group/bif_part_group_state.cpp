// bif_part_group_state, native: a part group's state block, the part's (which the original writes twice over, as it
// inlines it).

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

// _bifPartGroupInstStateDump(group): a new state block of the group's uid, growth flags, progress and tag.
bifPartState_s* _bifPartGroupInstStateDump(bifPartInst_s* group) {
  bifPartState_s* state = NewStateBlock<bifPartState_s>(sizeof(bifPartState_s));
  DumpCommonState(group, state, sizeof(bifPartState_s));
  return state;
}
DETIP_NATIVE(sub_822B77B0, _bifPartGroupInstStateDump);

}  // namespace detip::native::bif
