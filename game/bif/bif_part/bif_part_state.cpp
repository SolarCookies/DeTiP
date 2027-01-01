// bif_part_state, native: a part's growth saved to a state block and restored from one.

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

// _bifPartInstStateRestore(part, state): whether the part is fully grown or stunted, and its progress.
void _bifPartInstStateRestore(bifPartInst_s* part, const bifPartState_s* state) {
  RestoreCommonState(part, state);
}
DETIP_NATIVE(sub_822BBEC8, _bifPartInstStateRestore);

// _bifPartInstStateDump(part): a new state block of the part's uid, growth flags, progress and tag.
bifPartState_s* _bifPartInstStateDump(bifPartInst_s* part) {
  bifPartState_s* state = NewStateBlock<bifPartState_s>(sizeof(bifPartState_s));
  DumpCommonState(part, state, sizeof(bifPartState_s));
  return state;
}
DETIP_NATIVE(sub_822BBEE8, _bifPartInstStateDump);

}  // namespace detip::native::bif
