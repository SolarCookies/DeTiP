#pragma once

// The game's own index of its assets (docs/game_assets.md 1, docs/native_install.md 3.1): every name packed/db_index.bin
// lists, with its timestamp and version, and the caffs of packed/debug_pack.bin by aid and offset (debug_hash.bin).
// An aid is the asset type's number in its top 7 bits and a 64 bit CRC of the rest of the name in the low 57. The type
// numbers are not written anywhere in the data, so they are worked out from it: from the pack's aids for the types it
// holds, and from the loose files named by their aid (movies, sound banks, fonts) for those.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "install/source.h"

namespace detip::install {

inline constexpr std::string_view kDataFolder = "Beta";
inline constexpr std::string_view kPackFile = "Beta/packed/debug_pack.bin";

// One name of db_index.bin.
struct GameName {
  std::string name;   // "aid_model_pinata_actor_animal_rabbitnew_default"
  std::string type;   // "model"
  uint32_t timestamp = 0;
  std::string version;
};

// One caff of the pack.
struct PackEntry {
  uint64_t aid = 0;
  uint32_t offset = 0;
  int32_t name = -1;  // into GameIndex::names(), -1 when no name hashes to the aid
};

class GameIndex {
 public:
  // Reads db_index.bin and debug_hash.bin and works out the type numbers; false, with `why`, when it can't.
  bool Load(Source& source, std::string* why);

  const std::vector<GameName>& names() const { return names_; }
  // Every caff of the pack, by offset.
  const std::vector<PackEntry>& pack() const { return pack_; }
  uint64_t pack_bytes() const { return pack_bytes_; }

  // A name's aid; none for a type whose number the data doesn't show.
  std::optional<uint64_t> AidOf(const GameName& name) const;
  // Gives a type the data shows no number for its number in the game's Types table (a converter's TypeNumber). False
  // when the data showed the type another number, which is kept.
  bool SetTypeNumber(std::string_view type, uint32_t number);
  // XXH3 128 of db_index.bin and debug_hash.bin together, which says which build of the game this is.
  const std::string& fingerprint() const { return fingerprint_; }

  // The 57 bit CRC of a name's part after "aid_<type>_", as the game hashes it.
  static uint64_t NameHash(std::string_view rest);

 private:
  void LearnTypeNumbers(Source& source);

  std::vector<GameName> names_;
  std::vector<PackEntry> pack_;
  uint64_t pack_bytes_ = 0;
  std::unordered_map<std::string, uint32_t> type_numbers_;
  std::string fingerprint_;
};

// An aid as 16 hex digits, the way the game names its loose files.
std::string AidText(uint64_t aid);

}  // namespace detip::install
