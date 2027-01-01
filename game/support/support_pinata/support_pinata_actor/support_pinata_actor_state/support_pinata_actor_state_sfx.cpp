// support_pinata_actor_state_sfx, native: the looping sounds the pinata states start.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_actor_pending.h"
#include "game/support/support_pinata_actor_support.h"

namespace detip::native::support {

using namespace pinata_actor;

namespace {

constexpr const char* kLoopFormat = "XACT_CUE_P%s_%s_loop";           // 0x82123BC0
constexpr const char* kGeneKitLoopFormat = "XACT_CUE_P%sGK_%s_loop";  // 0x82123BD8
constexpr uint32_t kSfxLoop = 4;

// The room the cue's name is printed into (the original's frame keeps 176 bytes for it).
constexpr uint32_t kCueNameSize = 176;

// The cue named by format from the species and the sound name, written to cue: what audioCueExists answered (its low
// byte nonzero when the cue exists).
uint32_t PrintCue(char* cue, const char* format, const char* species, const char* name) {
  audio::audioCueIdPrintf(cue, format, species, name);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  return audio::audioCueExists(token);
}

}  // namespace

// supportPinataActorStateSfxStartLoopingSound(actor, name, handle): the species' looping cue for name (or its gene kit
// variant when there is no plain one) started on the actor at full volume, its request in *handle; 0 there when
// neither cue exists. Returns the request, or audioCueExists's answer for none. The species is the name the actor's own
// stats build its model aids from.
int32_t supportPinataActorStateSfxStartLoopingSound(avatar::avatarInst_s* actor, const char* name, int32_t* handle) {
  char cue[kCueNameSize];
  const char* species = OwnStats(actor)->common.name;
  if (static_cast<uint8_t>(PrintCue(cue, kLoopFormat, species, name)) == 0) {
    const uint32_t exists = PrintCue(cue, kGeneKitLoopFormat, species, name);
    if (static_cast<uint8_t>(exists) == 0) {
      *handle = 0;
      return static_cast<int32_t>(exists);
    }
  }
  const int32_t request = avatar::avatarSfxRequestExecDefault(actor, kSfxLoop, cue, 0, 0, 0, 1.0f);
  *handle = request;
  return request;
}
DETIP_NATIVE(sub_82553980, supportPinataActorStateSfxStartLoopingSound);

}  // namespace detip::native::support
