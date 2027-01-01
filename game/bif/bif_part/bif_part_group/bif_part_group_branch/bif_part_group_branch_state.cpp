// bif_part_group_branch_state, native: a branch's state block: the part's growth, its anim's state, its mode, progress
// stage, catch up progress, extremity timer and fully grown flag.

#include <cstdint>
#include <cstring>

#include "game/bif/bif.h"
#include "game/bif/bif_support.h"
#include "core/native.h"

namespace detip::native::bif {

// _bifPartGroupBranchInstStateRestore(part, state): the anim's state (its aids set again), the mode, stage, progress,
// timer, the dumped fully grown flag (into shouldExposePerchPath, as the original has it) and the part's growth.
void _bifPartGroupBranchInstStateRestore(bifPartInst_s* part, const bifPartState_s* common) {
  bifPartGroupBranchInst_s* branch = AsPart<bifPartGroupBranchInst_s>(part);
  const bifPartGroupBranchState_s* state = reinterpret_cast<const bifPartGroupBranchState_s*>(common);
  bifAnimState_s anim;
  std::memcpy(&anim, &state->anim, sizeof(bifAnimState_s));
  bifAnimStateRestore(&branch->anim, &anim, part->owner, branch->stopWhenGrown, 1);
  branch->mode = state->mode;
  branch->progressStage = static_cast<int32_t>(state->progressStage & 0xFFu);
  branch->progressToCatchUpTo = state->progressToCatchUpTo;
  branch->extremityTimer = state->extremityTimer;
  branch->shouldExposePerchPath = state->isFullyGrown;
  RestoreCommonState(part, common);
}
DETIP_NATIVE(sub_822B4308, _bifPartGroupBranchInstStateRestore);

// _bifPartGroupBranchInstStateDump(part): a new state block of the branch; the anim's state is forced when the branch
// is fully grown and its anim is not complete. The original dumps the anim into a frame local and copies its 48 bytes,
// so the last word (which the dump leaves) is the frame's; natively the local is cleared.
bifPartState_s* _bifPartGroupBranchInstStateDump(bifPartInst_s* part) {
  bifPartGroupBranchInst_s* branch = AsPart<bifPartGroupBranchInst_s>(part);
  bifPartGroupBranchState_s* state = NewStateBlock<bifPartGroupBranchState_s>(sizeof(bifPartGroupBranchState_s));
  uint32_t force = 0;
  if (part->isFullyGrown != 0 && bifAnimIsComplete(&branch->anim) == 0) {
    force = 1;
  }
  bifAnimState_s anim{};
  bifAnimStateDump(&branch->anim, &anim, force);
  std::memcpy(&state->anim, &anim, sizeof(bifAnimState_s));
  state->mode = branch->mode;
  state->progressStage = static_cast<uint32_t>(branch->progressStage) & 0xFFu;
  state->progressToCatchUpTo = branch->progressToCatchUpTo;
  state->extremityTimer = branch->extremityTimer;
  state->isFullyGrown = part->isFullyGrown;
  DumpCommonState(part, &state->common, sizeof(bifPartGroupBranchState_s));
  return &state->common;
}
DETIP_NATIVE(sub_822B43C0, _bifPartGroupBranchInstStateDump);

}  // namespace detip::native::bif
