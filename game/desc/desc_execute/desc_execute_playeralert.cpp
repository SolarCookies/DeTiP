// desc_execute_playeralert, native: executing the player time and the player alert components.

#include <cstring>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/desc/desc_support.h"

namespace detip::native::desc {

namespace {

constexpr uint32_t kFirstSighting = 72;  // the first sighting component's alert, after a word

}  // namespace

// descExecuteTime(garden, desc) (name proposed): the component's data copied into the player's time block.
uint32_t descExecuteTime([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerInst_s* player = DescPlayer();
  if (static_cast<void*>(&player->time) != static_cast<void*>(desc + kDescData)) {
    std::memcpy(&player->time, desc + kDescData, sizeof(player->time));
  }
  return 0;
}
DETIP_NATIVE(sub_822EF4A8, descExecuteTime);

// descExecutePlayerAlertFirstSighting(garden, desc): the first sighting alert added to the player's alerts.
uint32_t descExecutePlayerAlertFirstSighting([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerAlertsAddAlert(DescPlayer()->profile->alerts, reinterpret_cast<const ui::uiGameAlertSaved_s*>(desc + kFirstSighting));
  return 0;
}
DETIP_NATIVE(sub_822EF540, descExecutePlayerAlertFirstSighting);

// descExecutePlayerAlert(garden, desc) (name proposed): the award, factory, fight and mail alerts added to the player's
// alerts.
uint32_t descExecutePlayerAlert([[maybe_unused]] void* garden, uint8_t* desc, [[maybe_unused]] uint32_t flags) {
  player::playerAlertsAddAlert(DescPlayer()->profile->alerts, reinterpret_cast<const ui::uiGameAlertSaved_s*>(desc + kDescData));
  return 0;
}
DETIP_NATIVE(sub_822EF5A8, descExecutePlayerAlert);

}  // namespace detip::native::desc
