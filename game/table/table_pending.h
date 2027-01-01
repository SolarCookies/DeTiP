#pragma once

// table, native: what the native table code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when the asset manager, the asset database, the asset references,
// the pinata tags, the string compares and the C runtime go native. An aid is an assetId_s of kAidSize bytes, an aid
// string a block of an asset id array.

#include <cstdint>

#include "game/asset/asset.h"  // the asset manager, database and id functions
#include "lib/crt/crt.h"  // libcmt::qsort

namespace detip::native::game {

// gameAssetRefGetAidString(label, aidText) (sub_822214B0): the aid string label stands for, copied to aidText (128
// bytes); false with aidText empty when no table has it.
int32_t gameAssetRefGetAidString(const char* label, char* aidText);

// gameAssetRefGetAid(label, aid) (sub_822215D8): the assetId_s label stands for, or a cleared one and false.
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::support {

// supportPinataTagIsUsable(tag) (sub_825A2168): nonzero when the pinata of tag is in the game.
int32_t supportPinataTagIsUsable(int32_t tag);

}  // namespace detip::native::support

namespace detip::native::gl {

// glStringCompareI(str1, str2) (sub_822271E0): strcmp ignoring case.
int32_t glStringCompareI(const char* str1, const char* str2);

// glStringCompareIMaxLen(str1, str2, maxLen) (sub_82227250): glStringCompareI over at most maxLen bytes.
int32_t glStringCompareIMaxLen(const char* str1, const char* str2, uint32_t maxLen);

}  // namespace detip::native::gl

namespace detip::native::libcmt {

// strncpy_s(dst, size, src, count) (sub_82ADE340): at most count characters of src into dst of size bytes, terminated;
// an errno.
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);

}  // namespace detip::native::libcmt
