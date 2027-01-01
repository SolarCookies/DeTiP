// award_id, native: an award's identity (its category, its name and its stats aid), built from the requirement aid that
// describes it.
//
// Not here: awardId_Serialise, which walks a guest serialise stream.

#include <cstring>

#include "game/audio/audio.h"
#include "game/award/award.h"
#include "game/award/award_pending.h"
#include "game/serialise/serialise.h"
#include "game/serialise/serialise_pending.h"
#include "core/native.h"

namespace detip::native::award {

namespace {

constexpr char kTwoStrings[] = "%s%s";  // 0x82111144
constexpr uint32_t kAidTextSize = 128;
constexpr uint32_t kCategorySize = 16;
constexpr uint32_t kSubcategorySize = 24;

}  // namespace

// awardIdSetFromReqAid(id, reqAid): id from "aid_reqspinata_pinata_awards_<category>_<subcategory>_<name>": the name is
// everything past the prefix, the category the text up to the first '_' (15 characters at most) and the subcategory
// the text from there to the last '_' (23 at most), joined as "<category>_<subcategory>". With no further '_' the
// subcategory's length is -1: strncpy_s copies what fits and the terminator lands one byte before its buffer, on the
// category's last byte (the original's quirk, kept: the two buffers sit together as in its frame).
void awardIdSetFromReqAid(awardId_s* id, const char* reqAid) {
  char names[kCategorySize + kSubcategorySize];
  char* category = names;
  char* subcategory = names + kCategorySize;
  const char* name = reqAid + kReqsAidPrefixLength;
  libcmt::strncpy_s(id->string, kAwardNameSize, name, kAwardNameSize - 1);
  id->string[kAwardNameSize - 1] = 0;
  const char* cursor = name;
  while (*cursor != 0 && *cursor != '_') {
    ++cursor;
  }
  int32_t categoryLength = static_cast<int32_t>(cursor - name);
  if (categoryLength >= 16) {
    categoryLength = 15;
  }
  libcmt::strncpy_s(category, kCategorySize, name, static_cast<uint32_t>(categoryLength));
  category[categoryLength] = 0;
  const char* rest = cursor + 1;
  for (const char* scan = rest; *scan != 0; ++scan) {
    if (*scan == '_') {
      cursor = scan;
    }
  }
  int32_t subcategoryLength = static_cast<int32_t>(cursor - rest);
  if (subcategoryLength >= 24) {
    subcategoryLength = 23;
  }
  libcmt::strncpy_s(subcategory, kSubcategorySize, rest, static_cast<uint32_t>(subcategoryLength));
  names[kCategorySize + subcategoryLength] = 0;
  libcmt::sprintf_s(id->catId.string, kCategoryIdSize, kCategoryNameFormat, category, subcategory);
  asset::statsCommonGetStatsAidFromTag(reqAid, id->aid);
}
DETIP_NATIVE(sub_822B0568, awardIdSetFromReqAid);

// awardIdCopy(dst, src): the category, the name (each cut to its buffer) and the stats aid.
void awardIdCopy(awardId_s* dst, const awardId_s* src) {
  libcmt::strncpy_s(dst->catId.string, kCategoryIdSize, src->catId.string, kCategoryIdSize - 1);
  libcmt::strncpy_s(dst->string, kAwardNameSize, src->string, kAwardNameSize - 1);
  std::memcpy(dst->aid, src->aid, sizeof(dst->aid));
}
DETIP_NATIVE(sub_822B0688, awardIdCopy);

// awardIdStripValueDivisionFromReqsAid(out, reqsAid): the requirement aid without its third '_' part past the prefix
// ("..._awards_<a>_<b>_<value>_<rest>" becomes "..._awards_<a>_<b><_rest>"); an aid with fewer parts is copied as it
// is. Retail quirk: an aid with no '_' past the prefix searches on from address 1, as the original does.
void awardIdStripValueDivisionFromReqsAid(char* out, const char* reqsAid) {
  char copy[kAidTextSize];
  libcmt::strncpy_s(copy, kAidTextSize, reqsAid, kAidTextSize - 1);
  char* first = libcmt::strchr(copy + kReqsAidPrefixLength, '_');
  char* second = libcmt::strchr(first + 1, '_');
  const char* third = libcmt::strchr(second + 1, '_');
  if (third != nullptr) {
    *second = 0;
    asset::assetIdPrintf(out, kTwoStrings, copy, third);
  } else {
    libcmt::strncpy_s(out, kAidTextSize, reqsAid, kAidTextSize - 1);
  }
}
DETIP_NATIVE(sub_822B06E8, awardIdStripValueDivisionFromReqsAid);

// awardId_Serialise(stream, id): the category as a registered sub structure, the name as a 68 byte string, the stats
// aid.
int32_t awardId_Serialise(serialise::serialiseStream_s* stream, awardId_s* id) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(awardId_s));
  RWStructure(stream, &id->catId, "catId", kAwardCategoryIdTypeId, 1, awardCategoryId_Serialise);
  RWString(stream, id->string, kAwardNameSize, "string");
  audio::assetId_Serialise(stream, id->aid);
  return 1;
}
DETIP_NATIVE(sub_822B07B0, awardId_Serialise);

}  // namespace detip::native::award
