// live_session_inst_both, native: what online and system link sessions share (stage 1
// game/live/live_session/live_session_inst/live_session_inst_both.cpp): the shut down of an instance being deleted.

#include "core/native.h"
#include "game/live/live_support.h"

namespace detip::native::live {

namespace {

constexpr uint32_t kReasonDeleting = 0x8014060Cu;

}  // namespace

// liveSessionInstBothSetModeBothShutdownDeleting(inst): one instance less counted in (the voice manager stopped with
// the last), every user removed from its group, and its slot counts and flags cleared.
void liveSessionInstBothSetModeBothShutdownDeleting(liveSessionInst_s* inst) {
  liveVoiceWorkspace_s* voice = liveVoiceGetWorkspace();
  liveVoiceManagerWorkspace_s* manager = liveVoiceManagerGetWorkspace();
  --voice->sessions;
  if (voice->sessions == 0 && manager->running != 0) {
    manager->running = 0;
  }
  liveSessionGroupRemoveAll(&inst->group, kReasonDeleting);
  inst->flags = 0;
  inst->createdFlags = 0;
  inst->publicSlots = 0;
  inst->privateSlots = 0;
  inst->publicFilled = 0;
  inst->privateFilled = 0;
}
DETIP_NATIVE(sub_822367C0, liveSessionInstBothSetModeBothShutdownDeleting);

}  // namespace detip::native::live
