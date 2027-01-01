// ui_loctext, native: localised text for the ui (stage 1 game/ui/ui_loctext.cpp): a generic item's name and a text by
// its asset name or its 8 byte id, read into the shared ui text buffer, and the time formats ("2 days 3 hours").

#include "game/ui/ui_loctext.h"

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/ui/ui_loctext_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

// The loc tag of each generic item (the guest table at 0x82BE985C; the words after these thirteen belong to the next
// table, which stage 1 would read for a larger item).
constexpr const char* kGenericItemTags[] = {
    "currency", "time_year", "time_years", "time_month", "time_months", "time_day", "time_days", "time_hour", "time_hours", "time_minute", "time_minutes", "time_second", "time_seconds",
};
constexpr const char* kGenericTextAsset = "aid_loctext_common_text_ui_generic";
constexpr const char* kGenericLabel = "generic";
constexpr char kTagAid[4] = {'a', 'i', 'd', '_'};  // a tag that names an asset starts so

// The shared ui text buffer (0x83A55070).
char16_t g_locTextBuffer[kLocTextBufferSize];

constexpr const char16_t* kFormatWhole = u"%.0f %ls";
constexpr const char16_t* kFormatHundredths = u"%.2f %ls";
constexpr const char* kLongFormatTag = "time_longformat";
constexpr uint32_t kUnitChars = 2048;

// The unit names of uiLocTextGetGenericItemBuffered, the singular (the plural follows it).
constexpr uint32_t kUnitDay = 5;
constexpr uint32_t kUnitHour = 7;
constexpr uint32_t kUnitMinute = 9;
constexpr uint32_t kUnitSecond = 11;

constexpr double kDaysPerSecond = std::bit_cast<double>(0x3EE845C8A0CE5129ull);     // 0x82161438
constexpr double kSecondsPerDay = std::bit_cast<double>(0x40F5180000000000ull);     // 0x82161430: 86400
constexpr double kHoursPerSecond = std::bit_cast<double>(0x3F323456789ABCDFull);    // 0x82161428
constexpr double kSecondsPerHour = std::bit_cast<double>(0x40AC200000000000ull);    // 0x82161420: 3600
constexpr double kMinutesPerSecond = std::bit_cast<double>(0x3F91111111111111ull);  // 0x82161410
constexpr double kSecondsPerMinute = std::bit_cast<double>(0x404E000000000000ull);  // 0x82161408: 60
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);     // 0x821611A0: 0.49999999
constexpr float kDaysPerSecondF = std::bit_cast<float>(0x37422E45u);     // 0x82161198
constexpr float kHoursPerSecondF = std::bit_cast<float>(0x3991A2B4u);    // 0x82161418
constexpr float kMinutesPerSecondF = std::bit_cast<float>(0x3C888889u);  // 0x82161294

// The whole units of `scaled`: 0.49999999 off, rounded to the nearest integer (fctid), back to a single.
double WholeUnits(double scaled) {
  return static_cast<double>(static_cast<float>(ml::fpu::ConvertToInt64(scaled - kJustUnderHalf)));
}

// "<value> <unit>" into buffer (2048 characters).
void PrintValueAndUnit(char16_t* buffer, const char16_t* format, double value, const char16_t* unit) {
  gl::glStringUnicodePrintf(buffer, kUnitChars, format, value, unit);
}

// A unit's name into buffer, singular for exactly one.
void UnitName(float count, uint32_t singular, char16_t* buffer) {
  uiLocTextGetGenericItemBuffered(count == 1.0f ? singular : singular + 1, buffer);
}

}  // namespace

char16_t* uiLocTextBuffer() {
  return g_locTextBuffer;
}

// uiLocTextGetGenericItemBuffered(item, buffer): the generic item's name read into buffer (2048 characters); buffer.
char16_t* uiLocTextGetGenericItemBuffered(uint32_t item, char16_t* buffer) {
  loc::locMainGetStringFromTag(kGenericTextAsset, kGenericLabel, kGenericItemTags[item], buffer, kLocTextBufferSize);
  return buffer;
}
DETIP_NATIVE(sub_8228D960, uiLocTextGetGenericItemBuffered);

// uiLocTextGetText(aid, group, name): the text read into the shared ui text buffer; the buffer, or null when the asset
// name is missing or does not start with "aid_", or the text was not found.
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name) {
  if (aid == nullptr || aid[0] != kTagAid[0] || aid[1] != kTagAid[1] || aid[2] != kTagAid[2] || aid[3] != kTagAid[3]) {
    return nullptr;
  }
  if (loc::locMainGetStringFromTag(aid, group, name, g_locTextBuffer, kLocTextBufferSize) == 0) {
    return nullptr;
  }
  return g_locTextBuffer;
}
DETIP_NATIVE(sub_8228D9B8, uiLocTextGetText);

// uiLocTextGetTextById(locText, group, name): as uiLocTextGetText for a text by its 8 byte id (null or all zero for
// none). Stage 1 hands the lookup a leftover register as a sixth argument; the native lookup takes five.
const char16_t* uiLocTextGetTextById(const uint8_t* locText, const char* group, const char* name) {
  if (locText == nullptr) {
    return nullptr;
  }
  uint64_t id = 0;
  for (uint32_t i = 0; i < 8; ++i) {
    id |= locText[i];
  }
  if (id == 0) {
    return nullptr;
  }
  if (loc::locMainGetStringFromTagById(locText, group, name, g_locTextBuffer, kLocTextBufferSize) == 0) {
    return nullptr;
  }
  return g_locTextBuffer;
}
DETIP_NATIVE(sub_8228DA40, uiLocTextGetTextById);

// uiLocTextGetLongFormatTime(firstUnit, first, second, secondUnit): "<first> <unit> <second> <unit>" in the long time
// format of the generic loc text, into the shared ui text buffer. Stage 1's first argument is unused and dropped.
void uiLocTextGetLongFormatTime(const char16_t* firstUnit, float first, float second, const char16_t* secondUnit) {
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  char16_t firstText[kUnitChars];
  PrintValueAndUnit(firstText, kFormatWhole, first, firstUnit);
  uiLocTextArgListAddTextArg(list, firstText, kUnitChars);
  char16_t secondText[kUnitChars];
  PrintValueAndUnit(secondText, kFormatWhole, second, secondUnit);
  uiLocTextArgListAddTagArg(list, secondText, kUnitChars);
  const char16_t* text = uiLocTextPinataGetParsedText(kGenericTextAsset, kGenericLabel, kLongFormatTag, list);
  libcmt::wcsncpy_s(g_locTextBuffer, kLocTextBufferSize, text, kLocTextBufferSize - 1);
  uiLocTextArgListRelease(list);
}
DETIP_NATIVE(sub_8228DAB0, uiLocTextGetLongFormatTime);

// uiLocTextGetFormattedTime(seconds): a time as its two largest units ("2 days 3 hours"), or the seconds alone to two
// decimals, in the shared ui text buffer. Returns the buffer. Stage 1 works in double from the single it is given.
const char16_t* uiLocTextGetFormattedTime(float seconds) {
  const double total = seconds;
  const double scaledDays = total * kDaysPerSecond;
  const float wholeDays = static_cast<float>(WholeUnits(scaledDays));
  const float dayRest = static_cast<float>((scaledDays - wholeDays) * kSecondsPerDay);
  const double scaledHours = static_cast<double>(dayRest) * kHoursPerSecond;
  const float days = static_cast<float>(total - static_cast<double>(dayRest)) * kDaysPerSecondF;
  const float wholeHours = static_cast<float>(WholeUnits(scaledHours));
  const float hourRest = static_cast<float>((scaledHours - wholeHours) * kSecondsPerHour);
  const double scaledMinutes = static_cast<double>(hourRest) * kMinutesPerSecond;
  const float hours = (dayRest - hourRest) * kHoursPerSecondF;
  const float wholeMinutes = static_cast<float>(WholeUnits(scaledMinutes));
  const float secs = static_cast<float>((scaledMinutes - wholeMinutes) * kSecondsPerMinute);
  const float minutes = (hourRest - secs) * kMinutesPerSecondF;
  char16_t small[kUnitChars];
  char16_t large[kUnitChars];
  if (days > 0.0f) {
    UnitName(days, kUnitDay, large);
    UnitName(hours, kUnitHour, small);
    uiLocTextGetLongFormatTime(large, days, hours, small);
    return g_locTextBuffer;
  }
  if (hours > 0.0f) {
    UnitName(hours, kUnitHour, small);
    UnitName(minutes, kUnitMinute, large);
    uiLocTextGetLongFormatTime(small, hours, minutes, large);
    return g_locTextBuffer;
  }
  if (minutes > 0.0f) {
    UnitName(minutes, kUnitMinute, small);
    UnitName(secs, kUnitSecond, large);
    uiLocTextGetLongFormatTime(small, minutes, secs, large);
    return g_locTextBuffer;
  }
  UnitName(secs, kUnitSecond, large);
  PrintValueAndUnit(g_locTextBuffer, kFormatHundredths, secs, large);
  return g_locTextBuffer;
}
DETIP_NATIVE(sub_8228DBB8, uiLocTextGetFormattedTime);

}  // namespace detip::native::ui
