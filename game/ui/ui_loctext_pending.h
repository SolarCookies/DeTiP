#pragma once

// ui_loctext, native: what the ui's localised texts call that has no native version yet: the guest runtime's wide
// string functions. Each with its stage 1 symbol; the signatures as other pending headers have them.

#include <cstdint>

namespace detip::native::libcmt {

// wcsncpy_s(dst, size, src, count) (sub_82ADE758): at most count characters of src into dst of size characters, ended
// with a 0. (As in app_pending.h.)
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);

// wcschr(text, character) (sub_82AE13C0): the first place of the character in the wide string, null when it has none.
// (As in ui_xui_class_pinata_lists_pending.h.)
char16_t* wcschr(char16_t* text, char16_t character);

// wcscoll(a, b) (sub_82AE0770): the guest CRT's. (As in pinatajuice_pending.h.)
int32_t wcscoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::xapi {

// lstrlenW(text) (sub_82B0A598): the characters of a wide string before its terminator, 0 for null. (As in
// bif_pending.h.)
int32_t lstrlenW(const char16_t* text);

}  // namespace detip::native::xapi
