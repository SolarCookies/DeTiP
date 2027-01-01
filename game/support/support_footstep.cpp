// support_footstep, native: the footstep sound cue for a surface, and before it in the retail link order a date and
// time formatted for the console's locale (it belongs to another system; the source file map puts it here).

#include <cstdint>
#include <cstdio>

#include "core/native.h"
#include "game/loc/loc.h"
#include "game/support/support_core.h"
#include "game/support/support_core_pending.h"
#include "game/surface/surface_type.h"

namespace detip::native::support {

namespace {

// The surface whose footsteps each surface type uses, 0 for its own (0x821241A8, a byte per type).
constexpr uint8_t kSurfaceFootstepRemap[] = {
    0x00, 0x01, 0x02, 0x03, 0x00, 0x05, 0x02, 0x07, 0x00, 0x0A, 0x0A, 0x03, 0x00, 0x0D,
    0x0D, 0x0F, 0x10, 0x0D, 0x12, 0x02, 0x14, 0x12, 0x02, 0x17, 0x18, 0x02, 0x02, 0x00,
};

constexpr const char* kFormatCue = "XACT_CUE_FOOTSTEP%s_%s%s";        // 0x821241C4
constexpr const char* kFormatDefault = "XACT_CUE_FOOTSTEP%s_default";  // 0x821241E0
constexpr const char* kEmpty = "";                                     // 0x820A0E08

// The date and time formats by locale.
constexpr const char* kFormatTimeDayMonth = "%d:%02d %02d/%02d/%d";     // 0x8212411C
constexpr const char* kFormatSlashedDateTime = "%d/%02d/%02d %d:%02d";  // 0x82124134
constexpr const char* kFormatDashedDateTime = "%d-%02d-%02d %d:%02d";   // 0x8212414C
constexpr const char* kFormatTimeDotted = "%d:%02d %02d.%02d.%d";       // 0x82124164
constexpr const char* kFormatDottedTime = "%d.%02d %02d/%02d/%d";       // 0x8212417C
constexpr const char* kFormatTimeDashed = "%d:%02d %d-%d-%d";           // 0x82124194
constexpr size_t kDateTimeChars = 32;

}  // namespace

// supportFootStepGetBestMatch(cue, step, unused, surface): cue set to the footstep cue of the surface (after its remap)
// for the step kind, or to the surface's default footstep when that cue does not exist.
void supportFootStepGetBestMatch(char* cue, const char* step, const char* unused, uint32_t surface) {
  static_cast<void>(unused);
  const uint8_t remapped = kSurfaceFootstepRemap[surface & 0xFF];
  if (remapped != 0) {
    surface = remapped;
  }
  const char* name = surface::SurfaceType_EnumToString(surface & 0xFF);
  audio::audioCueIdPrintf(cue, kFormatCue, name, step, kEmpty);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  if ((audio::audioCueExists(token) & 0xFF) == 0) {
    audio::audioCueIdPrintf(cue, kFormatDefault, name);
  }
}
DETIP_NATIVE(sub_8228B8B8, supportFootStepGetBestMatch);

// supportFormatDateTime(buffer, unused, hour, minute, day, month, year): the date and time written to the 32 character
// buffer in the order and separators of the console's locale (the word at 0x82BF19D8): the time first with the day
// before the month for most, the month first for locale 1, the date first as year, month, day for 8 to 12, 15 and 18.
// Returns the characters written, or the buffer's address (as the original leaves r3) for a locale past 18.
int32_t supportFormatDateTime(char* buffer, uint32_t unused, int32_t hour, int32_t minute, int32_t day, int32_t month, int32_t year) {
  static_cast<void>(unused);
  const auto timeFirst = [&](const char* format, int32_t first, int32_t second) { return std::snprintf(buffer, kDateTimeChars, format, hour, minute, first, second, year); };
  const auto dateFirst = [&](const char* format) { return std::snprintf(buffer, kDateTimeChars, format, year, month, day, hour, minute); };
  switch (loc::locGetLanguage()) {
    case 1:
      return timeFirst(kFormatTimeDayMonth, month, day);
    case 3:
      return timeFirst(kFormatTimeDotted, day, month);
    case 6:
      return timeFirst(kFormatDottedTime, day, month);
    case 14:
      return timeFirst(kFormatTimeDashed, day, month);
    case 8:
    case 9:
    case 10:
    case 11:
      return dateFirst(kFormatDashedDateTime);
    case 12:
    case 15:
    case 18:
      return dateFirst(kFormatSlashedDateTime);
    case 0:
    case 2:
    case 4:
    case 5:
    case 7:
    case 13:
    case 16:
    case 17:
      return timeFirst(kFormatTimeDayMonth, day, month);
    default:
      return -1;
  }
}
DETIP_NATIVE(sub_8228B778, supportFormatDateTime);

}  // namespace detip::native::support
