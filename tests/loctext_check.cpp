// loctext_check: the installed texts, as the loctext loader gives them to the game (the native record loc::locText_s,
// game/loc/loc_types.h), against what stage 1 reads from the game's own bundles (docs/native_install.md 10.4, Texts as
// native records; the loader is assets/loaders/loctext.cpp).
//
// For every language asked for, it reads Beta/bundles/<language>.bnl from the game folder the way stage 1's loc code
// reads an open loctext asset (stage 1 game/loc: meGetStringFromTagInOpenAsset's blob, section 0 at the blob plus its
// word +12, the count at its +4, the 6 byte entries at its +8, the UTF-16 strings after count + 1 entries;
// locTextGetText's collision table at +4 and its count at +8), big endian, through the installer's caff reader. Then
// it loads content/texts/<language>.csv through the loader's loadTexts and compares, asset by asset, the values:
//
// * the same assets in the same order, by name;
// * the collision table: the same keys, hashes and ids in the same order;
// * the lines: as many as the bundle's entries, each line's id and text the entry's at the same place;
// * the lookups, the game's native ones on the record (locTextGetTagId and locStringGetString, game/loc/loc_string.cpp,
//   linked in) against stage 1's on the bundle's values (locTextGetText's hash and collision table search and
//   locStringGetString's binary search, written here from stage 1's code): every key of the asset and of the next
//   asset of the bundle (so most of those miss) gives the same id, and every line's id, one less and one more gives
//   the same text or the same miss. Each key of the record finds its own line on the console too.
//
// Usage: loctext_check <game folder holding Beta> <install content folder> [languages...] (default: all eleven). Exits 0
// when everything matches, 1 when anything differs, 77 (skipped, for ctest) when the game folder or the install has no
// texts.

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "assets/loaders/loader.h"
#include "game/loc/loc.h"
#include "game/loc/loc_pending.h"
#include "install/asset_reader.h"
#include "install/caff.h"

namespace detip::native::assets {
extern const Loader kLoaderLoctext;
}

// loc_string.cpp's locMainGetBundlesPath, which this check never calls, needs these three; they are linked from the
// game elsewhere, so the check gives the minimum to link.
namespace detip::native {
namespace libcmt {
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count) {
  std::snprintf(dst, size, "%.*s", static_cast<int>(count), src);
  return 0;
}
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...) {
  if (size > 0) buffer[0] = 0;
  return 0;
}
}  // namespace libcmt
namespace loc {
locMainWorkspace& locMainGetWorkspace() {
  static locMainWorkspace workspace{"not set", "not set", 0, 0};
  return workspace;
}
}  // namespace loc
}  // namespace detip::native

namespace {

namespace fs = std::filesystem;
namespace install = detip::install;
namespace native = detip::native;
using native::loc::locText_s;
using native::loc::locTextLine_s;
using native::loc::locTextTag_s;

constexpr int kSkipped = 77;
constexpr const char* kLanguages[] = {"dutch", "english", "englishus", "french", "german", "italian", "japanese", "korean", "latamspanish", "spanish", "tradchinese"};
constexpr size_t kFailuresShown = 20;

int g_failures = 0;

template <typename... Args>
void Fail(const char* format, Args... args) {
  if (++g_failures <= int(kFailuresShown)) {
    std::printf("  FAIL ");
    std::printf(format, args...);
    std::printf("\n");
  }
}

// What stage 1 reads of one loctext asset: its entries in the bundle's order (each id and the string at its offset)
// and its collision table.
struct GuestEntry {
  uint16_t id = 0;
  std::u16string text;
};
struct GuestCollision {
  std::string key;
  uint16_t hash = 0;
  uint16_t id = 0;
};
struct GuestAsset {
  std::string name;
  std::vector<GuestCollision> collisions;
  std::vector<GuestEntry> entries;
};

// One asset as stage 1 reads it once relocated: its first word the blob, the blob's section 0 at its word +12.
std::optional<GuestAsset> ReadGuestAsset(const install::Caff& caff, uint32_t index) {
  const install::AssetReader reader(caff, index);
  GuestAsset asset;
  asset.name = caff.assets[index].tag.name;
  const std::optional<uint32_t> data = reader.DataPointer(0);
  if (!data) return std::nullopt;
  const uint32_t header = *data + reader.U32(*data + 12);
  const uint32_t entries = header + 8;
  const uint32_t count = reader.U32(header + 4);
  const uint32_t strings = (count + 1) * 6 + entries;
  for (uint32_t i = 0; i < count; ++i) {
    GuestEntry entry;
    entry.id = reader.U16(entries + 6 * i);
    for (uint32_t at = strings + 2 * reader.U32(entries + 6 * i + 2);; at += 2) {
      if (!reader.Has(at, 2)) return std::nullopt;
      const uint16_t unit = reader.U16(at);
      if (unit == 0) break;
      entry.text += char16_t(unit);
    }
    asset.entries.push_back(std::move(entry));
  }
  const std::optional<uint32_t> tags = reader.DataPointer(4);
  const uint16_t tagCount = reader.U16(8);
  for (uint32_t i = 0; tags && i < tagCount; ++i) asset.collisions.push_back({reader.StringAt(*tags + 8 * i), reader.U16(*tags + 8 * i + 4), reader.U16(*tags + 8 * i + 6)});
  return asset;
}

// Stage 1's locTextGetText, its first half: the key's hash (each character a sign extended byte, the sum kept to 16
// bits), the id of the collision table's entry with that hash and key, else the hash.
uint32_t GuestTagId(const GuestAsset& asset, const std::string& key) {
  uint32_t hash = 0;
  for (const char c : key) hash = hash * 33 + (static_cast<uint32_t>(static_cast<int32_t>(static_cast<signed char>(c))) & 0xFFFF);
  hash &= 0xFFFF;
  for (const GuestCollision& entry : asset.collisions) {
    if (entry.hash == hash && entry.key == key) return entry.id;
  }
  return hash;
}

// Stage 1's locStringGetString on the entries as the bundle holds them: its binary search, entries counted by index
// rather than byte address. The entry found, or -1.
int64_t GuestSearch(const GuestAsset& asset, uint32_t uId) {
  uint32_t count = static_cast<uint32_t>(asset.entries.size());
  int64_t low = 0;
  int64_t high = int64_t(count) - 1;
  while (low <= high) {
    const uint32_t half = count >> 1;
    if (half == 0) {
      return count != 0 && static_cast<int32_t>(uId - asset.entries[size_t(low)].id) == 0 ? low : -1;
    }
    const bool odd = (count & 1) != 0;
    const int64_t entry = low + (odd ? half : half - 1);
    const int32_t difference = static_cast<int32_t>(uId - asset.entries[size_t(entry)].id);
    if (difference == 0) return entry;
    if (difference < 0) {
      high = entry - 1;
      count = odd ? half : half - 1;
    } else {
      low = entry + 1;
      count = half;
    }
  }
  return -1;
}

// One lookup by id, the game's on the record against stage 1's on the bundle: the same text, or both missing.
bool SameById(const char* language, const char* name, const locText_s& text, const GuestAsset& guest, uint32_t id) {
  const char16_t* found = nullptr;
  const bool native = native::loc::locStringGetString(&text, id, &found) != 0;
  const int64_t entry = GuestSearch(guest, id);
  if (native != (entry >= 0)) {
    Fail("%s %s: the id %04x is %s natively, %s on the console", language, name, id, native ? "found" : "missing", entry >= 0 ? "found" : "missing");
    return false;
  }
  if (native && std::u16string_view(found) != guest.entries[size_t(entry)].text) {
    Fail("%s %s: the text of %04x differs", language, name, id);
    return false;
  }
  return true;
}

std::optional<std::vector<uint8_t>> ReadFile(const fs::path& file) {
  std::ifstream stream(file, std::ios::binary);
  if (!stream) return std::nullopt;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(stream)), {});
}

// One language: the guest's bundle against the loader's records. Returns false when either is missing.
bool CheckLanguage(const fs::path& game, const fs::path& content, const std::string& language) {
  const std::optional<std::vector<uint8_t>> bundle = ReadFile(game / "Beta" / "bundles" / (language + ".bnl"));
  const fs::path csv = content / "texts" / (language + ".csv");
  if (!bundle || !fs::exists(csv)) {
    std::printf("%s: no bundle in the game folder or no texts in the install\n", language.c_str());
    return false;
  }
  std::string why;
  const std::optional<install::Caff> caff = install::ReadCaff(*bundle, &why);
  if (!caff) {
    Fail("%s: the bundle does not read: %s", language.c_str(), why.c_str());
    return true;
  }
  std::vector<native::assets::LoadedText> loaded;
  if (!native::assets::kLoaderLoctext.loadTexts({language, csv}, loaded, &why)) {
    Fail("%s: the loader refused the texts: %s", language.c_str(), why.c_str());
    for (native::assets::LoadedText& text : loaded) text.loaded.release(text.loaded.data);
    return true;
  }

  std::vector<GuestAsset> guests;
  for (uint32_t i = 0; i < caff->assets.size(); ++i) {
    std::optional<GuestAsset> guest = ReadGuestAsset(*caff, i);
    if (!guest) Fail("%s: asset %u does not read as stage 1 reads it", language.c_str(), i);
    guests.push_back(guest ? std::move(*guest) : GuestAsset{});
  }

  const int before = g_failures;
  size_t lines = 0, collisions = 0, lookups = 0;
  if (loaded.size() != guests.size()) Fail("%s: %zu assets loaded, the bundle has %zu", language.c_str(), loaded.size(), guests.size());
  for (size_t i = 0; i < guests.size() && i < loaded.size(); ++i) {
    const GuestAsset& guest = guests[i];
    const char* name = guest.name.c_str();
    if (loaded[i].name != guest.name) Fail("%s: asset %zu is %s, the bundle's is %s", language.c_str(), i, loaded[i].name.c_str(), name);
    const locText_s& text = *static_cast<const locText_s*>(loaded[i].loaded.data);

    // The collision table.
    if (text.tags.size() != guest.collisions.size()) Fail("%s %s: %zu collision keys, the bundle has %zu", language.c_str(), name, text.tags.size(), guest.collisions.size());
    for (size_t t = 0; t < guest.collisions.size() && t < text.tags.size(); ++t) {
      const locTextTag_s& tag = text.tags[t];
      const GuestCollision& want = guest.collisions[t];
      if (want.key != tag.name || want.hash != tag.hash || want.id != tag.id) Fail("%s %s: collision key %zu is %s %04x %04x, the bundle's %s %04x %04x", language.c_str(), name, t, tag.name.c_str(), tag.hash, tag.id, want.key.c_str(), want.hash, want.id);
    }
    collisions += guest.collisions.size();

    // The lines, place by place.
    if (text.lines.size() != guest.entries.size()) Fail("%s %s: %zu lines, the bundle has %zu entries", language.c_str(), name, text.lines.size(), guest.entries.size());
    for (size_t e = 0; e < guest.entries.size() && e < text.lines.size(); ++e) {
      const locTextLine_s& line = text.lines[e];
      if (line.id != guest.entries[e].id) Fail("%s %s: line %zu has the id %04x, the bundle's %04x", language.c_str(), name, e, line.id, guest.entries[e].id);
      if (line.text != guest.entries[e].text) Fail("%s %s: the text of line %zu (%04x) differs", language.c_str(), name, e, line.id);
      // The line's key finds it on the console: its hash, or the collision table, is its id.
      if (GuestTagId(guest, line.key) != line.id) Fail("%s %s: the key %s of line %04x finds %04x on the console", language.c_str(), name, line.key.c_str(), line.id, GuestTagId(guest, line.key));
    }
    lines += guest.entries.size();

    // The lookups by key: this asset's keys, and the next asset's (mostly misses here).
    const locText_s* next = i + 1 < loaded.size() ? static_cast<const locText_s*>(loaded[i + 1].loaded.data) : nullptr;
    for (const locText_s* source : {&text, next}) {
      for (size_t k = 0; source != nullptr && k < source->lines.size(); ++k) {
        const std::string& key = source->lines[k].key;
        const uint32_t id = native::loc::locTextGetTagId(&text, key.c_str());
        if (id != GuestTagId(guest, key)) Fail("%s %s: the key %s gives the id %04x natively, %04x on the console", language.c_str(), name, key.c_str(), id, GuestTagId(guest, key));
        SameById(language.c_str(), name, text, guest, id);
        ++lookups;
      }
    }
    // The lookups by id: every line's id, and the ids either side of it.
    for (const GuestEntry& entry : guest.entries) {
      for (const int32_t step : {-1, 0, 1}) {
        SameById(language.c_str(), name, text, guest, static_cast<uint32_t>(int32_t(entry.id) + step) & 0xFFFF);
        ++lookups;
      }
    }
  }
  for (native::assets::LoadedText& text : loaded) text.loaded.release(text.loaded.data);
  std::printf("%s: %zu assets, %zu lines, %zu collision keys, %zu lookups: %s\n", language.c_str(), guests.size(), lines, collisions, lookups, g_failures == before ? "the same" : "DIFFERENT");
  return true;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: loctext_check <game folder holding Beta> <install content folder> [languages...]\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  std::vector<std::string> languages;
  for (int i = 3; i < argc; ++i) languages.emplace_back(argv[i]);
  if (languages.empty()) languages.assign(std::begin(kLanguages), std::end(kLanguages));
  size_t checked = 0;
  for (const std::string& language : languages) checked += CheckLanguage(game, content, language) ? 1 : 0;
  if (checked == 0) return kSkipped;
  std::printf("%zu languages checked, %d differences\n", checked, g_failures);
  return g_failures == 0 && checked == languages.size() ? 0 : 1;
}
