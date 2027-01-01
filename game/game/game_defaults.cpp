// game_defaults, native: the player's profile settings the game reads its defaults from (stage 1
// game/game/game_defaults.cpp).

#include <cstdint>

#include "core/native.h"
#include "game/game/game.h"
#include "game/game/game_pending.h"

namespace detip::native::game {

namespace {

constexpr uint32_t kSettingTypeInt32 = 1;  // XUSER_DATA_TYPE_INT32, the top nibble of a setting id
constexpr uint32_t kSourceNoValue = 0;     // XSOURCE_NO_VALUE

}  // namespace

// meGetSetting(userIndex, setting, output): one 32 bit integer profile setting of the user read into *output. 0 when
// the read fails, the setting is not an integer, or the profile has no value for it.
int32_t meGetSetting(uint32_t userIndex, uint32_t setting, uint32_t* output) {
  platform::online::ProfileSetting_s read{};
  if (platform::online::ReadProfileSetting(userIndex, setting, &read) != 0) {
    return 0;
  }
  if ((setting >> 28) != kSettingTypeInt32) {
    return 0;
  }
  if (read.source == kSourceNoValue) {
    return 0;
  }
  *output = static_cast<uint32_t>(read.value);
  return 1;
}
DETIP_NATIVE(sub_822216F8, meGetSetting);

}  // namespace detip::native::game
