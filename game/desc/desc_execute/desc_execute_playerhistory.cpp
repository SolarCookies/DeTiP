// desc_execute_playerhistory, native: executing the player history component.

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_support.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kEvent = 68;
constexpr uint32_t kCount = 72;
constexpr uint32_t kTag = 76;

}  // namespace

// descExecutePlayerHistory(garden, desc): the component's event (its event, tag and count) added to the player's
// history, when there is a player.
uint32_t descExecutePlayerHistory([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  if (player::playerInst_s* player = DescPlayer(); player != nullptr) {
    player::playerHistoryAddEventEx(player->history, At<uint32_t>(desc, kEvent), At<int32_t>(desc, kTag), At<uint32_t>(desc, kCount));
  }
  return 0;
}
DETIP_NATIVE(sub_822EF688, descExecutePlayerHistory);

}  // namespace detip::native::desc
