#pragma once

// Which pinatas of a garden are a mod's custom variant, as its save has them (docs/native_fabric_variants.md 7): the part
// "custom_variants" of the mods' part, a list with an entry for each. A pinata is known by its game id, which its save keeps.
// Nothing here asks the game: variant_wearers.h has the garden that plays.
//
//   [{"id": 412, "key": -1, "session": 0, "tag": 96, "variant": "MyMod/Golden"}, {"tag": 65, "variant": "MyMod/Golden", "gone": true}]

#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "game/modding/variants/variant_read.h"
#include "game/tags/tags.h"

namespace detip::native::modding::variants {

// A pinata by its game id, which is the same after a load: its number, the box that made it (-1 for this one) and its save.
struct WearerId {
  int32_t id = 0;
  int32_t key = 0;
  int32_t session = 0;
  auto operator<=>(const WearerId&) const = default;
};

struct Wearer {
  int32_t tag = tags::kNoTag;                // its species; kNoTag for one of a mod that is not loaded
  std::string species;                       // a mod's species by name, as its number is only good for one set of mods
  std::string variant;                       // the requirement's path, as the save has it
  const Requirement* requirement = nullptr;  // null while its mod is not loaded, and as it is read
  bool changing = false;                     // it has eaten and not turned yet
};

struct WearerNotes {
  std::map<WearerId, Wearer> wearers;
  std::vector<Wearer> gone;  // left while their mod was off, and another pinata has their number since

  // The pinata is the wearer from here on. One noted under its number whose mod is not loaded has left without anybody
  // hearing of it, as numbers are given again, and is kept among the gone.
  void Put(const WearerId& id, Wearer wearer);
  bool Empty() const { return wearers.empty() && gone.empty(); }
};

// The notes of a save's part, empty for none; what is no entry is dropped with a warning.
WearerNotes ReadNotes(std::string_view json);
// The part of these notes, empty text for none.
std::string WriteNotes(const WearerNotes& notes);

}  // namespace detip::native::modding::variants
