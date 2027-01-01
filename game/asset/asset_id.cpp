// asset_id, native: asset ids: the 64 bit hash of an aid string, comparing aid strings and taking them apart.

#include <array>
#include <cstdarg>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset_aid.h"
#include "game/asset/asset_pending.h"
#include "game/asset/asset_support.h"

namespace detip::native::asset {

namespace {

constexpr uint32_t kPrintfSize = 128;
constexpr uint32_t kMaxTypeName = 31;

// The guest's CRC64 table at 0x8210A238 keeps only the high halves of its entries, and those are the standard CRC32
// table (polynomial 0xEDB88320): its words, made here.
constexpr std::array<uint32_t, 256> kCrc64High = [] {
  std::array<uint32_t, 256> table{};
  for (uint32_t n = 0; n < 256; ++n) {
    uint32_t c = n;
    for (int32_t k = 0; k < 8; ++k) {
      c = (c & 1) != 0 ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    }
    table[n] = c;
  }
  return table;
}();

// A byte folded the way aids compare: bit 5 cleared.
uint32_t Fold(uint8_t c) {
  return c & 0xFFFFFFDFu;
}

}  // namespace

// assetIdArraySearchAidHash(tree, aid): the index the 64 bit tree holds for aid's hash, or -1.
int32_t assetIdArraySearchAidHash(const ds::dsBinaryTree64_s* tree, const uint8_t* aid) {
  return SearchTree64(tree, LoadAid(aid));
}
DETIP_NATIVE(sub_821D16E8, assetIdArraySearchAidHash);

// assetIdIsEqual(a, b): 1 when both are aid strings that match ignoring case (bit 5) after "aid_", or neither is an
// aid string; 0 otherwise.
int32_t assetIdIsEqual(const char* a, const char* b) {
  const bool aIsAid = IsAid(a);
  const bool bIsAid = IsAid(b);
  if (!aIsAid) {
    return bIsAid ? 0 : 1;
  }
  if (!bIsAid) {
    return 0;
  }
  for (uint32_t i = 4;; ++i) {
    const uint32_t ca = Fold(static_cast<uint8_t>(a[i]));
    const uint32_t cb = Fold(static_cast<uint8_t>(b[i]));
    if (ca != cb) {
      return 0;
    }
    if (ca == 0) {
      return 1;
    }
  }
}
DETIP_NATIVE(sub_821D1740, assetIdIsEqual);

// assetIdPrintf(out, format, ...): format into out (128 bytes), then in lower case.
void assetIdPrintf(char* out, const char* format, ...) {
  va_list arguments;
  va_start(arguments, format);
  libcmt::_vsnprintf_s(out, kPrintfSize, kPrintfSize - 1, format, arguments);
  va_end(arguments);
  for (char* p = out; *p != 0; ++p) {
    const int8_t c = static_cast<int8_t>(*p);
    if (c >= 'A' && c <= 'Z') {
      *p = static_cast<char>(c + 32);
    }
  }
}
DETIP_NATIVE(sub_821D17F0, assetIdPrintf);

// statsCommonGetStatsAidFromTag(tag, aid): the 64 bit aid of an aid string, 0 for anything else. The type after
// "aid_" gives the top 7 bits; the rest is a CRC64 of the name after the type (and after "pinata" or "common", whose
// first 5 characters are skipped), case folded by bit 5.
// A type the table does not know is -1: the guest then read the name length 20 bytes before the table; natively it
// counts as 0, and the type bits are all set as on the guest.
void statsCommonGetStatsAidFromTag(const char* tag, uint8_t* aid) {
  if (!IsAid(tag)) {
    StoreAid(aid, 0);
    return;
  }
  char name[32];
  char* out = name;
  for (const char* in = tag + 4; *in != 0 && *in != '_' && out < name + kMaxTypeName; ++in) {
    *out = *in;
    ++out;
  }
  *out = 0;
  const uint32_t type = static_cast<uint32_t>(meGetTypeFromName(name));
  const assetType_s* entry = Type(type);
  const char* rest = tag + (entry != nullptr ? entry->nameLength : 0u) + 4;
  if (std::strncmp(rest, "pinata", 6) == 0 || std::strncmp(rest, "common", 6) == 0) {
    rest += 5;
  }
  uint64_t hash = 0xFFFFFFFFFFFFFFFFull;
  for (const char* p = rest; *p != 0; ++p) {
    const uint32_t index = Fold(static_cast<uint8_t>(*p)) ^ static_cast<uint32_t>(hash & 0xFF);
    const uint64_t high = static_cast<uint64_t>(kCrc64High[index & 0xFF]) << 32;
    hash = high ^ (hash >> 8);
  }
  StoreAid(aid, (hash & 0x01FFFFFFFFFFFFFFull) | (static_cast<uint64_t>(type) << 57));
}
DETIP_NATIVE(rex_statsCommonGetStatsAidFromTag_821D1890, statsCommonGetStatsAidFromTag);

// assetIdGetTailString(aid): what follows the last '_', or the whole string without one.
const char* assetIdGetTailString(const char* aid) {
  const char* last = gl::glStringSearchForLastString(aid, "_");
  return last != nullptr ? last + 1 : aid;
}
DETIP_NATIVE(sub_821D1A00, assetIdGetTailString);

// assetIdGetStringMinusDomainAndProject(aid): what follows the third '_' (after the first character), or the whole
// string when it has fewer.
const char* assetIdGetStringMinusDomainAndProject(const char* aid) {
  const char* found = aid;
  for (int32_t count = 0; count < 3; ++count) {
    found = std::strchr(found + 1, '_');
    if (found == nullptr) {
      return aid;
    }
  }
  return found + 1;
}
DETIP_NATIVE(sub_821D1A58, assetIdGetStringMinusDomainAndProject);

}  // namespace detip::native::asset
