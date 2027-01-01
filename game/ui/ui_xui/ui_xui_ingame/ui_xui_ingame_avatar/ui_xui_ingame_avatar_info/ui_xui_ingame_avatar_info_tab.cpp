// ui_xui_ingame_avatar_info_tab, native: AvatarInfoTab, one page of an avatar's info card: an avatar's age in years,
// months and days, and the loc strings the pages fill with a text, a number or two, or a one decimal value.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr const char* kLocFile = "avatarinfo";
constexpr uint32_t kNumberChars = 16;   // the number buffer's size in characters
constexpr uint32_t kAgePartChars = 50;

// The game's calendar: a year of 360 days of 30 day months, in seconds.
constexpr uint32_t kSecondsPerYear = 31104000;
constexpr uint32_t kSecondsPerMonth = 2592000;
constexpr float kYearsPerSecond = std::bit_cast<float>(0x330A1586u);    // 1 / 31104000
constexpr float kMonthsPerSecond = std::bit_cast<float>(0x34CF204Au);   // 1 / 2592000
constexpr float kDaysPerSecond = std::bit_cast<float>(0x37422E45u);     // 1 / 86400
constexpr double kJustUnderHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);  // 0.49999999

// The whole units in `units`: 0.49999999 taken off, rounded to an integer (fctid), back to a float and cut toward zero
// (fctidz), the low word kept.
uint32_t WholeUnits(float units) {
  const double rounded = static_cast<double>(ml::fpu::ConvertToInt64(static_cast<double>(units) - kJustUnderHalf));
  return static_cast<uint32_t>(ml::fpu::ConvertToInt64TowardZero(static_cast<float>(rounded)));
}

// The seconds of `count` whole units of `unitSeconds` as a float.
float UnitsAsSeconds(uint32_t count, uint32_t unitSeconds) {
  return static_cast<float>(count * unitSeconds);
}

// A text added to an argument list with its length plus the terminator, the length counted on `measured`.
void AddTextArg(uiLocTextArgList_s* list, const char16_t* text, const char16_t* measured) {
  const int32_t length = libcmt::lstrlenW(measured);
  uiLocTextArgListAddTextArg(list, text, static_cast<uint32_t>(length + 1));
}

// The page's loc string `name` parsed with the argument list, the list released. Returns the text.
const char16_t* ParseAndRelease(uiAvatarInfoTab_s* self, const char* name, uiLocTextArgList_s* list) {
  const char16_t* text = uiLocTextPinataGetParsedTextFromOpenAsset(self->locText, kLocFile, name, list);
  uiLocTextArgListRelease(list);
  return text;
}

// One part of the age ("3 years") printed into `buffer`.
void PrintAgePart(uiAvatarInfoTab_s* self, char16_t* buffer, const char* name, uint32_t count) {
  const char16_t* text = AvatarInfoTab__GetFormattedLocString_Unsigned(self, name, count);
  gl::glStringUnicodePrintf(buffer, kAgePartChars, u"%s", text);
}

// The loc string `name` with one number printed in `format`.
const char16_t* FormattedWithNumber(uiAvatarInfoTab_s* self, const char* name, uint32_t value, const char16_t* format) {
  char16_t number[kNumberChars] = {};
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  gl::glStringUnicodePrintf(number, kNumberChars, format, value);
  AddTextArg(list, number, number);
  return ParseAndRelease(self, name, list);
}

// AvatarInfoTab::CanBeSelected(this) (sub_825DAB60, not in stage 1's function list): whether the page has something to
// focus.
uint32_t CanBeSelected(uiAvatarInfoTab_s* self) {
  return self->scene.scene.takesFocus;
}

// The page's ShowInfo of the base page (nullsub_1): nothing.
void NoShowInfo(uiAvatarInfoTab_s*, avatar::avatarInst_s*) {}

}  // namespace

// vtbl_AvatarInfoTab: the pinata scene's table with the page's ShowInfo (nothing) and CanBeSelected.
const uiAvatarInfoTabVtable_s* AvatarInfoTab_GetVtable() {
  return ClassTable<uiAvatarInfoTabVtable_s>([](uiAvatarInfoTabVtable_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.showInfo = NoShowInfo;
    table.canBeSelected = CanBeSelected;
  });
}

// AvatarInfoTab::CreateInstance(hObj, out): a page with no callback, screen or loc text (no scene constructor runs).
// kXuiOk, or kXuiOutOfMemory.
int32_t AvatarInfoTab__CreateInstance(uiXuiHandle object, void** out) {
  uiAvatarInfoTab_s* tab = AllocInstance<uiAvatarInfoTab_s>(out);
  if (tab == nullptr) {
    return kXuiOutOfMemory;
  }
  tab->scene.scene.handle = 0;
  tab->setCursor = nullptr;
  tab->owner = nullptr;
  tab->locText = nullptr;
  tab->scene.scene.vtable = &AvatarInfoTab_GetVtable()->scene;
  tab->scene.scene.handle = object;
  *out = tab;
  return kXuiOk;
}
DETIP_NATIVE(sub_825DD1E0, AvatarInfoTab__CreateInstance);

// AvatarInfoTab::GetAvatarAgeFormattedYearsMonthsDays(this, avatar): the avatar's age (the garden clock less its juice's
// creation time) split into years, months and days, each rounded down, and formatted. Returns the text.
const char16_t* AvatarInfoTab__GetAvatarAgeFormattedYearsMonthsDays(uiAvatarInfoTab_s* self, const avatar::avatarInst_s* avatar) {
  const float clock = app::appSceneGetGardenClock(avatar->scene);
  const float age = clock - static_cast<const pinatajuice::pinatajuiceInst_s*>(avatar->_teamData.get())->creationPlayedTime;
  const uint32_t years = WholeUnits(age * kYearsPerSecond);
  const float afterYears = age - UnitsAsSeconds(years, kSecondsPerYear);
  const uint32_t months = WholeUnits(afterYears * kMonthsPerSecond);
  const float afterMonths = afterYears - UnitsAsSeconds(months, kSecondsPerMonth);
  const uint32_t days = WholeUnits(afterMonths * kDaysPerSecond);
  return AvatarInfoTab__FormatYearsMonthsDays(self, years, months, days);
}
DETIP_NATIVE(sub_825DD258, AvatarInfoTab__GetAvatarAgeFormattedYearsMonthsDays);

// AvatarInfoTab::FormatYearsMonthsDays(this, years, months, days): "N year(s)", "N month(s)" and "N day(s)" joined in
// the ui text buffer; no years or no months leave their part empty, the days always show. Returns the buffer.
const char16_t* AvatarInfoTab__FormatYearsMonthsDays(uiAvatarInfoTab_s* self, uint32_t years, uint32_t months, uint32_t days) {
  char16_t yearText[56];
  char16_t monthText[56];
  char16_t dayText[56];
  const char* dayName = days == 1 ? "day" : "days";
  const char* monthName = months == 1 ? "month" : "months";
  if (years == 0) {
    yearText[0] = 0;
  } else {
    PrintAgePart(self, yearText, years == 1 ? "year" : "years", years);
  }
  if (months == 0) {
    monthText[0] = 0;
  } else {
    PrintAgePart(self, monthText, monthName, months);
  }
  PrintAgePart(self, dayText, dayName, days);
  char16_t* buffer = uiTextBuffer();
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%s%s%s", yearText, monthText, dayText);
  return buffer;
}
DETIP_NATIVE(sub_825DD360, AvatarInfoTab__FormatYearsMonthsDays);

// AvatarInfoTab::GetFormattedLocString(this, name, text): loc string `name` with a text argument.
const char16_t* AvatarInfoTab__GetFormattedLocString_Text(uiAvatarInfoTab_s* self, const char* name, const char16_t* text) {
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  AddTextArg(list, text, text);
  return ParseAndRelease(self, name, list);
}
DETIP_NATIVE(sub_825DD498, AvatarInfoTab__GetFormattedLocString_Text);

// AvatarInfoTab::GetFormattedLocString(this, name, text, value, extra): loc string `name` with a text, a number and,
// when it is not empty, a second text.
const char16_t* AvatarInfoTab__GetFormattedLocString_TextNumberText(uiAvatarInfoTab_s* self, const char* name, const char16_t* text, int32_t value, const char16_t* extra) {
  char16_t number[kNumberChars];
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  AddTextArg(list, text, text);
  gl::glStringUnicodePrintf(number, kNumberChars, u"%i", value);
  AddTextArg(list, number, number);
  if (extra != nullptr && libcmt::lstrlenW(extra) > 0) {
    // Retail quirk: the second text's length is the first text's.
    AddTextArg(list, extra, text);
  }
  return ParseAndRelease(self, name, list);
}
DETIP_NATIVE(sub_825DD520, AvatarInfoTab__GetFormattedLocString_TextNumberText);

// AvatarInfoTab::GetFormattedLocString(this, name, value): loc string `name` with a signed number.
const char16_t* AvatarInfoTab__GetFormattedLocString_Int(uiAvatarInfoTab_s* self, const char* name, int32_t value) {
  return FormattedWithNumber(self, name, static_cast<uint32_t>(value), u"%i");
}
DETIP_NATIVE(sub_825DD610, AvatarInfoTab__GetFormattedLocString_Int);

// AvatarInfoTab::GetFormattedLocString(this, name, value): loc string `name` with an unsigned number.
const char16_t* AvatarInfoTab__GetFormattedLocString_Unsigned(uiAvatarInfoTab_s* self, const char* name, uint32_t value) {
  return FormattedWithNumber(self, name, value, u"%u");
}
DETIP_NATIVE(sub_825DD6C8, AvatarInfoTab__GetFormattedLocString_Unsigned);

// AvatarInfoTab::GetFormattedLocString(this, name, first, second): loc string `name` with two unsigned numbers, printed
// in turn into the same buffer.
const char16_t* AvatarInfoTab__GetFormattedLocString_TwoUnsigned(uiAvatarInfoTab_s* self, const char* name, uint32_t first, uint32_t second) {
  char16_t number[kNumberChars] = {};
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  gl::glStringUnicodePrintf(number, kNumberChars, u"%u", first);
  AddTextArg(list, number, number);
  gl::glStringUnicodePrintf(number, kNumberChars, u"%u", second);
  AddTextArg(list, number, number);
  return ParseAndRelease(self, name, list);
}
DETIP_NATIVE(sub_825DD780, AvatarInfoTab__GetFormattedLocString_TwoUnsigned);

// AvatarInfoTab::GetFormattedLocString(this, name, value): loc string `name` with a value to one decimal.
const char16_t* AvatarInfoTab__GetFormattedLocString_Tenths(uiAvatarInfoTab_s* self, const char* name, double value) {
  char16_t number[kNumberChars] = {};
  uiLocTextArgList_s* list = uiLocTextArgListInit();
  gl::glStringUnicodePrintf(number, kNumberChars, u"%0.1f", value);
  AddTextArg(list, number, number);
  return ParseAndRelease(self, name, list);
}
DETIP_NATIVE(sub_825DD868, AvatarInfoTab__GetFormattedLocString_Tenths);

}  // namespace detip::native::ui
