// loc_main, native: the localised text: the current language and its loctext folder, and looking strings up by tag.

#include "game/loc/loc.h"

#include <cstring>

#include "game/asset/asset_aid.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_memorycontainer.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc_pending.h"
#include "platform/platform_win32.h"
#include "core/native.h"

namespace detip::native::loc {

namespace {

constexpr uint32_t kPathSize = 128;
constexpr uint32_t kMangledSize = 256;
constexpr uint32_t kRootSize = 256;
constexpr uint32_t kAidSize = 8;

constexpr const char* kLoctextFolder = "loctext\\";
constexpr const char* kWildcard = "*";
constexpr const char* kGameRoot = "GAME:\\beta\\";
constexpr const char* kLanguageFileFormat = "%sloctext\\%s";
constexpr const char16_t* kEmptyFormat = u"";
constexpr const char* kMangleFormat = "%s__%s";

constexpr uint32_t kErrorDirectory = 267;  // ERROR_DIRECTORY
constexpr uint32_t kInvalidFileAttributes = 0xFFFFFFFFu;
constexpr uint32_t kFileAttributeDirectory = 0x10;

// A language and the prefix of its folder.
struct Language {
  uint32_t language;
  const char* prefix;
};

constexpr Language kEnglishUs{1, "englishus"};
constexpr Language kEnglish{0, "english"};
constexpr Language kDutch{14, "dutch"};
constexpr Language kJapanese{11, "japanese"};
constexpr Language kGerman{3, "german"};
constexpr Language kFrench{2, "french"};
constexpr Language kSpanish{4, "spanish"};
constexpr Language kLatamSpanish{5, "latamspanish"};
constexpr Language kItalian{6, "italian"};
constexpr Language kKorean{8, "korean"};
constexpr Language kTradChinese{9, "tradchinese"};

constexpr uint32_t kLocaleNetherlands = 23;
constexpr uint32_t kLocaleBritish = 35;

// The language for the dashboard's language, locale and region (the region tells British English and Spanish from the
// American ones).
Language PickLanguage(uint32_t language, uint32_t locale, uint32_t region) {
  const bool european = region == 2 || region == 3;
  if (locale == kLocaleNetherlands) {
    return kDutch;
  }
  switch (language) {
    case 1:
      return (european || locale == kLocaleBritish) ? kEnglish : kEnglishUs;
    case 2:
      return kJapanese;
    case 3:
      return kGerman;
    case 4:
      return kFrench;
    case 5:
      return european ? kSpanish : kLatamSpanish;
    case 6:
      return kItalian;
    case 7:
      return kKorean;
    case 8:
      return kTradChinese;
    default:
      return kEnglishUs;
  }
}

}  // namespace

// meGetStringFromTagInOpenAsset(loctext, tagName, localisedString, length, allowFailure): the tag's string copied out
// of the open loctext asset (locTextGetText finds it). A missing tag leaves an empty string, and returns 1 unless
// failure is allowed. On the console it first set up the asset's string blob for the search (its section 0 at the
// blob's word +12, the entries and strings after its count); the asset's lines are the record's now.
int32_t meGetStringFromTagInOpenAsset(const locText_s* loctext, const char* tagName, char16_t* localisedString, uint32_t length, int32_t allowFailure) {
  const char16_t* string = nullptr;
  const int32_t result = marker::locTextGetText(loctext, tagName, &string);
  if (result == -1) {
    localisedString[0] = 0;
    if (allowFailure != 0) {
      return 0;
    }
    gl::glStringUnicodePrintf(localisedString, length, kEmptyFormat);
    return 1;
  }
  libcmt::wcsncpy_s(localisedString, length, string, length - 1);
  return 1;
}
DETIP_NATIVE(sub_82240D50, meGetStringFromTagInOpenAsset);

namespace {

// The tail of locMainGetStringFromTag: tag looked up in the open loctext asset aid names.
int32_t GetStringFromAid(const uint8_t* aid, const char* callingStructureName, const char* tagName, char16_t* localisedString, uint32_t length) {
  char mangled[kMangledSize];
  meMangleTagName(callingStructureName, tagName, mangled, kMangledSize);
  void* const unit = asset::assetManOpen_821D1CD0(aid);
  const int32_t found = meGetStringFromTagInOpenAsset(static_cast<const locText_s*>(unit), mangled, localisedString, length, 0);
  asset::assetManCloseUnitX(asset::meFindUnitByData(unit));
  return found;
}

// meSetLanguage(language, languagePrefix): the language and its folder prefix set, and the loctext path remade.
void meSetLanguage(uint32_t language, const char* languagePrefix) {
  locMainWorkspace& workspace = locMainGetWorkspace();
  libcmt::strncpy_s(workspace.languagePrefix, kPathSize, languagePrefix, kPathSize - 1);
  workspace.language = language;
  locMainInit();
}
DETIP_NATIVE(sub_82240B20, meSetLanguage);

}  // namespace

locMainWorkspace& locMainGetWorkspace() {
  static locMainWorkspace workspace{"not set", "not set", 0, 0};
  return workspace;
}

// locMainInit(): the loctext path made: "loctext\", the language prefix and a backslash (when it fits).
void locMainInit() {
  locMainWorkspace& workspace = locMainGetWorkspace();
  char* const path = workspace.loctextPath;
  libcmt::strncpy_s(path, kPathSize, kLoctextFolder, kPathSize - 1);
  libcmt::strncat_s(path, kPathSize, workspace.languagePrefix, kPathSize - 1);
  uint32_t length = 0;
  while (path[length] != 0) {
    ++length;
  }
  if (length + 1 < kPathSize) {
    path[length] = '\\';
    path[length + 1] = 0;
  }
}
DETIP_NATIVE(sub_822408D0, locMainInit);

// locMainGetStringFromTag(stringAssetName, callingStructureName, tagName, localisedString, length): the localised
// string for the tag in the stats asset named stringAssetName, a wildcard name meaning the first matching asset with
// one. Returns whether it was found (meGetStringFromTagInOpenAsset's result). With a wildcard no asset matches, the
// original goes on with its aid local unset; here it is the null aid.
int32_t locMainGetStringFromTag(const char* stringAssetName, const char* callingStructureName, const char* tagName, char16_t* localisedString, uint32_t length) {
  uint8_t aid[kAidSize] = {};
  if (std::strstr(stringAssetName, kWildcard) != nullptr) {
    asset::assetIdArray_s* const array = asset::assetIdArrayAllocX(128, 0);
    asset::assetDbGetList(array, stringAssetName);
    for (uint32_t i = 0; i < array->aidList.listSize; ++i) {
      const char* const id = reinterpret_cast<const char*>(array->aidList.base + array->aidList.blockSize * i);
      asset::statsCommonGetStatsAidFromTag(id, aid);
      if (asset::AidIsSet(aid)) {
        break;
      }
    }
    // assetIdArrayFree, inlined.
    ds::dsMemoryContainer_s& memory = array->hashSortedTree.nodeMemory.memoryContainer;
    ds::dsMemoryContainerFreeAll(&memory, 1);
    uint8_t* const base = memory.firstUnit.base;
    memory.lastUnit = &memory.firstUnit;
    if (base != nullptr) {
      gl::glMemFree(base);
    }
    memory.firstUnit.base = nullptr;
    memory.firstUnit.top = nullptr;
    memory.firstUnit.sizeAllocated = 0;
    ds::dsList2Destruct(&array->hashSortedTree.nodeStack);
    ds::dsList2Destruct(&array->aidList);
    gl::glMemFree(array);
  } else {
    asset::statsCommonGetStatsAidFromTag(stringAssetName, aid);
  }
  return GetStringFromAid(aid, callingStructureName, tagName, localisedString, length);
}
DETIP_NATIVE(sub_82240970, locMainGetStringFromTag);

// locMainGetStringFromTagById(stringAssetId, callingStructureName, tagName, localisedString, length): as
// locMainGetStringFromTag, for an asset id (proposed name; IDA: rex_locMainGetStringFromTag, which also names the one
// above).
int32_t locMainGetStringFromTagById(const uint8_t* stringAssetId, const char* callingStructureName, const char* tagName, char16_t* localisedString, uint32_t length) {
  return GetStringFromAid(stringAssetId, callingStructureName, tagName, localisedString, length);
}
DETIP_NATIVE(sub_82240AB8, locMainGetStringFromTagById);

// locMainSetLanguage(language, locale, region): the language to match the dashboard. When its bundle path exists as a
// directory, or cannot be read, and its language file does not exist, it falls back to American English.
void locMainSetLanguage(uint32_t language, uint32_t locale, uint32_t region) {
  const Language picked = PickLanguage(language, locale, region);
  meSetLanguage(picked.language, picked.prefix);
  char root[kRootSize];
  libcmt::strncpy_s(root, kRootSize, kGameRoot, kRootSize - 1);
  const char* const bundles = locMainGetBundlesPath();
  const uint32_t attributes = platform::GetFileAttributes(bundles);
  uint32_t error = 0;
  if (attributes == kInvalidFileAttributes) {
    error = platform::GetLastError();
  } else {
    error = (attributes & kFileAttributeDirectory) != 0 ? kErrorDirectory : 0;
  }
  if (error == 0) {
    return;
  }
  char file[kRootSize];
  libcmt::sprintf_s(file, kRootSize, kLanguageFileFormat, root, locMainGetWorkspace().languagePrefix);
  if (fs::fsCheckFileExists(file) != kErrorDirectory) {
    meSetLanguage(kEnglishUs.language, kEnglishUs.prefix);
  }
}
DETIP_NATIVE(sub_82240B78, locMainSetLanguage);

// meMangleTagName(callingStructureName, tagName, mangledTagName, maxMangledTagNameLength): "structure__tag", the tag
// keeping only letters, digits and underscores. The retail code always formats into 256 bytes, whatever the maximum,
// and filters into a 256 byte local without a bound, as here.
void meMangleTagName(const char* callingStructureName, const char* tagName, char* mangledTagName, [[maybe_unused]] int32_t maxMangledTagNameLength) {
  char filtered[kMangledSize];
  const uint32_t length = static_cast<uint32_t>(std::strlen(tagName));
  char* out = filtered;
  for (int32_t i = 0; i < static_cast<int32_t>(length + 1); ++i) {
    const char raw = tagName[i];
    const int8_t c = static_cast<int8_t>(raw);  // compared as a signed byte, so bytes over 0x7F are dropped
    const bool keep = (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == 0;
    if (keep) {
      *out++ = raw;
    }
  }
  libcmt::sprintf_s(mangledTagName, kMangledSize, kMangleFormat, callingStructureName, filtered);
}
DETIP_NATIVE(sub_82240E18, meMangleTagName);

// locGetLanguage(): the language in use (0x82BF18D8 +256), read inline on the guest.
int32_t locGetLanguage() {
  return static_cast<int32_t>(locMainGetWorkspace().language);
}

}  // namespace detip::native::loc
