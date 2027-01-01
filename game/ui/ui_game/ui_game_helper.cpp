// ui_game_helper, native: the helper intros and the can do holds the helpers take (stage 1
// game/ui/ui_game/ui_game_helper.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_cando.h"
#include "game/ui/ui_game/ui_game_pending.h"

namespace detip::native::ui {

// uiGameIsHeldOnlyByHelper (name proposed): whether counters +0x88, +0x2C and +0x30 all hold and nothing else does (the
// total is their sum).
int32_t uiGameIsHeldOnlyByHelper() {
  const int32_t a = cando::CanDo(136);
  if (a <= 0) {
    return 0;
  }
  const int32_t b = cando::CanDo(44);
  if (b <= 0) {
    return 0;
  }
  const int32_t c = cando::CanDo(48);
  if (c <= 0) {
    return 0;
  }
  return static_cast<uint32_t>(cando::CanDo(kCanDoTotal)) - static_cast<uint32_t>(c) - static_cast<uint32_t>(b) - static_cast<uint32_t>(a) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825B0A90, uiGameIsHeldOnlyByHelper);

// uiGameCanDoTake(set, counter) (name proposed): a hold taken: the counter (a counter of the set, given by address) and
// the set's total up by one, for the second set only while it is current.
void uiGameCanDoTake(uint32_t set, int32_t* counter) {
  uiGameCanDoSets_s* sets = uiGameCanDoGetSets();
  if (set != 0 && sets->currentSet != 1) {
    return;
  }
  *counter += 1;
  sets->sets[set].holdCount += 1;
}
DETIP_NATIVE(sub_825B0B00, uiGameCanDoTake);

namespace {

constexpr int32_t kTagIntrosOn = 140;       // the helper intros run once this tag is usable
constexpr int32_t kTagNoIntroLine = 399;    // a helper unlocked without its own intro line
constexpr uint32_t kCharacterIntro = 1833;  // the character whose table line 83 follows every intro
constexpr uint32_t kLineIntro = 83;
constexpr uint32_t kStatIntroSeen = 4635;
constexpr int32_t kNoValue = -1;

}  // namespace

// uiGameHelperTriggerIntro(tag): a helper unlocked: its journal entry unlocked and, on the host, its intro line (its
// first movement animation, at the default alert parameters) and the follow up table line; the intro stat set. Without
// stats the original drops a use count at guest address 8; natively no count is dropped.
void uiGameHelperTriggerIntro(int32_t tag) {
  if (support::supportPinataTagIsUsable(kTagIntrosOn) == 0) {
    return;
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  if (live::liveSessionInstIsClient(0) == 0) {
    if (tag != kTagNoIntroLine) {
      stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
      uint8_t aid[asset::kAidSize];
      game::gameEventCharacterParams_s params = {};
      stats::statsActorMovementGetAnimAid0(unit != nullptr ? unit->common.get() : nullptr, aid);
      params.keepOpen = 0;
      params.automatic = 1;
      params.timed = 1;
      params.dismissable = 1;
      game::gameEventSendCharacter(static_cast<uint32_t>(tag), aid, nullptr, &params, 0, 0, 0, kNoValue, 0, kNoValue, 0);
      if (unit != nullptr) {
        unit->refCount -= 1;
      }
    }
    game::gameEventSendCharacterFromTable(kCharacterIntro, kLineIntro, nullptr, nullptr, nullptr, 0);
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatIntroSeen, 1);
}
DETIP_NATIVE(sub_825B0B40, uiGameHelperTriggerIntro);

}  // namespace detip::native::ui
