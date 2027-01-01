#include "install/game_index.h"

#include <algorithm>
#include <cstdio>
#include <format>
#include <map>
#include <sstream>

#include <miniz.h>
#include <xxhash.h>

namespace detip::install {

namespace {

constexpr uint64_t kLow57 = (uint64_t(1) << 57) - 1;

// The folders whose files are named by their asset's aid, and the type whose names they are.
constexpr std::pair<std::string_view, std::string_view> kAidNamedFolders[] = {
    {"Beta/movie/", "movie"},
    {"Beta/xwavebank/", "xwavebank"},
    {"Beta/xwavebankloc/english/", "xwavebankloc"},
    {"Beta/font/", "font"},
};

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint64_t BigU64(const uint8_t* p) { return (uint64_t(BigU32(p)) << 32) | BigU32(p + 4); }

// The standard CRC32 table (polynomial 0xEDB88320), which the game's CRC64 shifts up by 32 bits.
const std::array<uint64_t, 256>& CrcTable() {
  static const std::array<uint64_t, 256> table = [] {
    std::array<uint64_t, 256> t{};
    for (uint32_t n = 0; n < 256; ++n) {
      uint32_t c = n;
      for (int k = 0; k < 8; ++k) c = c & 1 ? (c >> 1) ^ 0xEDB88320u : c >> 1;
      t[n] = c;
    }
    return t;
  }();
  return table;
}

// "aid_<type>_<rest>": the type and the rest; empty for a name that is not an aid name.
std::pair<std::string_view, std::string_view> SplitName(std::string_view name) {
  if (!name.starts_with("aid_")) return {};
  const size_t end = name.find('_', 4);
  if (end == std::string_view::npos) return {};
  return {name.substr(4, end - 4), name.substr(end + 1)};
}

}  // namespace

std::string AidText(uint64_t aid) { return std::format("{:016x}", aid); }

uint64_t GameIndex::NameHash(std::string_view rest) {
  // A rest starting with "pinata" or "common" loses its first five letters (docs/re/fx_assets.md 2.1).
  if (rest.starts_with("pinata") || rest.starts_with("common")) rest.remove_prefix(5);
  const std::array<uint64_t, 256>& table = CrcTable();
  uint64_t hash = ~uint64_t(0);
  for (const char c : rest) {
    hash = (table[(uint8_t(c) & 0xDF) ^ (hash & 0xFF)] << 32) ^ (hash >> 8);
  }
  return hash & kLow57;
}

bool GameIndex::Load(Source& source, std::string* why) {
  const std::optional<std::vector<uint8_t>> index = source.ReadAll("Beta/packed/db_index.bin");
  const std::optional<std::vector<uint8_t>> hashes = source.ReadAll("Beta/packed/debug_hash.bin");
  const std::optional<uint64_t> pack_bytes = source.Size(kPackFile);
  if (!index || !hashes || !pack_bytes) {
    *why = "the game's Beta/packed folder is missing or incomplete";
    return false;
  }
  pack_bytes_ = *pack_bytes;

  XXH3_state_t* state = XXH3_createState();
  XXH3_128bits_reset(state);
  XXH3_128bits_update(state, index->data(), index->size());
  XXH3_128bits_update(state, hashes->data(), hashes->size());
  const XXH128_hash_t digest = XXH3_128bits_digest(state);
  XXH3_freeState(state);
  fingerprint_ = std::format("{:016x}{:016x}", digest.high64, digest.low64);

  // db_index.bin: the inflated size, then a zlib stream of "name timestamp version" lines.
  if (index->size() < 4) {
    *why = "db_index.bin is too short";
    return false;
  }
  std::string text(BigU32(index->data()), '\0');
  mz_ulong length = mz_ulong(text.size());
  if (mz_uncompress(reinterpret_cast<unsigned char*>(text.data()), &length, index->data() + 4, mz_ulong(index->size() - 4)) != MZ_OK) {
    *why = "db_index.bin does not inflate";
    return false;
  }
  text.resize(length);
  std::istringstream lines(text);
  std::string line;
  while (std::getline(lines, line)) {
    std::istringstream fields(line);
    GameName name;
    fields >> name.name >> name.timestamp >> name.version;
    if (name.name.empty()) continue;
    name.type = std::string(SplitName(name.name).first);
    names_.push_back(std::move(name));
  }

  // debug_hash.bin: a count, that many aids, that many offsets into the pack.
  if (hashes->size() < 4) {
    *why = "debug_hash.bin is too short";
    return false;
  }
  const uint32_t count = BigU32(hashes->data());
  if (hashes->size() < 4 + size_t(count) * 12) {
    *why = "debug_hash.bin is shorter than its count";
    return false;
  }
  pack_.resize(count);
  for (uint32_t i = 0; i < count; ++i) {
    pack_[i].aid = BigU64(hashes->data() + 4 + size_t(i) * 8);
    pack_[i].offset = BigU32(hashes->data() + 4 + size_t(count) * 8 + size_t(i) * 4);
  }
  std::sort(pack_.begin(), pack_.end(), [](const PackEntry& a, const PackEntry& b) { return a.offset < b.offset; });

  LearnTypeNumbers(source);

  // Each caff's name: the name whose hash and type number make its aid.
  std::unordered_map<uint64_t, std::vector<int32_t>> by_hash;
  for (size_t i = 0; i < names_.size(); ++i) {
    const auto [type, rest] = SplitName(names_[i].name);
    if (!type.empty()) by_hash[NameHash(rest)].push_back(int32_t(i));
  }
  for (PackEntry& entry : pack_) {
    const auto found = by_hash.find(entry.aid & kLow57);
    if (found == by_hash.end()) continue;
    for (const int32_t candidate : found->second) {
      const auto number = type_numbers_.find(names_[candidate].type);
      if (number != type_numbers_.end() && number->second == entry.aid >> 57) {
        entry.name = candidate;
        break;
      }
    }
  }
  return true;
}

void GameIndex::LearnTypeNumbers(Source& source) {
  std::unordered_map<uint64_t, std::vector<std::string>> types_by_hash;
  for (const GameName& name : names_) {
    const auto [type, rest] = SplitName(name.name);
    if (!type.empty()) types_by_hash[NameHash(rest)].push_back(name.type);
  }
  // The pack's aids: a hash only one type's names have tells that type's number.
  std::map<std::string, std::map<uint32_t, uint32_t>> votes;
  for (const PackEntry& entry : pack_) {
    const auto found = types_by_hash.find(entry.aid & kLow57);
    if (found == types_by_hash.end()) continue;
    const std::vector<std::string>& types = found->second;
    if (std::all_of(types.begin(), types.end(), [&](const std::string& t) { return t == types.front(); })) {
      ++votes[types.front()][uint32_t(entry.aid >> 57)];
    }
  }
  for (const auto& [type, numbers] : votes) {
    const auto best = std::max_element(numbers.begin(), numbers.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    type_numbers_[type] = best->first;
  }
  // A hash several types share settles each type that has no number yet once the others have theirs.
  for (const PackEntry& entry : pack_) {
    const auto found = types_by_hash.find(entry.aid & kLow57);
    if (found == types_by_hash.end()) continue;
    const uint32_t number = uint32_t(entry.aid >> 57);
    std::vector<std::string> unknown;
    bool taken = false;
    for (const std::string& type : found->second) {
      const auto known = type_numbers_.find(type);
      if (known == type_numbers_.end()) unknown.push_back(type);
      else if (known->second == number) taken = true;
    }
    std::sort(unknown.begin(), unknown.end());
    unknown.erase(std::unique(unknown.begin(), unknown.end()), unknown.end());
    if (!taken && unknown.size() == 1) type_numbers_[unknown.front()] = number;
  }
  // The loose files named by their aid.
  for (const auto& [folder, type] : kAidNamedFolders) {
    if (type_numbers_.contains(std::string(type))) continue;
    for (const GameName& name : names_) {
      if (name.type != type) continue;
      const uint64_t hash = NameHash(SplitName(name.name).second);
      // A file's name is its aid; try each type number against the files there.
      for (uint32_t number = 0; number < 128; ++number) {
        const std::string file = std::string(folder) + AidText((uint64_t(number) << 57) | hash);
        if (source.Size(file)) {
          type_numbers_[std::string(type)] = number;
          break;
        }
      }
      if (type_numbers_.contains(std::string(type))) break;
    }
  }
}

bool GameIndex::SetTypeNumber(std::string_view type, uint32_t number) {
  const auto [found, added] = type_numbers_.try_emplace(std::string(type), number);
  return added || found->second == number;
}

std::optional<uint64_t> GameIndex::AidOf(const GameName& name) const {
  const auto number = type_numbers_.find(name.type);
  if (number == type_numbers_.end()) return std::nullopt;
  return (uint64_t(number->second) << 57) | NameHash(SplitName(name.name).second);
}

}  // namespace detip::install
