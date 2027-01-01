// desc_execute_credits, native: executing the audio volume check, the awards and the credits components, and the
// software version the credits component reports.

#include "core/native.h"
#include "game/award/award_types.h"
#include "game/desc/desc.h"
#include "game/desc/desc_support.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kSkipValidation = 0x10000;
constexpr uint32_t kSfx = 68;
constexpr uint32_t kSpeech = 72;
constexpr uint32_t kMusic = 76;
constexpr uint32_t kAward = 72;     // the award component's award (award::awardId_s)
constexpr uint32_t kBalance = 68;   // the credits component's balance

}  // namespace

// descExecuteValidAudioCategoryVolumes(garden, desc, flags) (name proposed, after the beta): 1 when the flags skip the
// check or the three volumes lie in [0, 1]; a NaN passes every test, as the compares let it.
int32_t descExecuteValidAudioCategoryVolumes([[maybe_unused]] void* garden, const uint8_t* desc, uint32_t flags) {
  if ((flags & kSkipValidation) != 0) {
    return 1;
  }
  const float first = At<float>(desc, kSfx);
  if (first < 0.0f || first > 1.0f) {
    return 0;
  }
  const float third = At<float>(desc, kMusic);
  if (third < 0.0f || third > 1.0f) {
    return 0;
  }
  const float second = At<float>(desc, kSpeech);
  if (second < 0.0f) {
    return 0;
  }
  return second > 1.0f ? 0 : 1;
}
DETIP_NATIVE(sub_822EF2D0, descExecuteValidAudioCategoryVolumes);

// descCreditsExecuteGetSoftwareVersion() (name proposed, after the beta): 9.
uint32_t descCreditsExecuteGetSoftwareVersion() {
  return 9;
}
DETIP_NATIVE(sub_822EF340, descCreditsExecuteGetSoftwareVersion);

// descExecuteAwards(garden, desc) (name proposed): the component's award given to its player, when there is one.
uint32_t descExecuteAwards([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  if (player::playerInst_s* player = DescPlayer(); player != nullptr) {
    player::playerAwardsRememberAndDequeue(player, reinterpret_cast<const award::awardId_s*>(desc + kAward));
  }
  return 0;
}
DETIP_NATIVE(sub_822EF348, descExecuteAwards);

// descExecuteCredits(garden, desc): the player's credits set to the component's balance.
uint32_t descExecuteCredits([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerCreditsSetBalance(DescPlayer(), At<uint32_t>(desc, kBalance));
  return 0;
}
DETIP_NATIVE(sub_822EF3A8, descExecuteCredits);

}  // namespace detip::native::desc
