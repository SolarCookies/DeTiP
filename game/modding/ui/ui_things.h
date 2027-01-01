#pragma once

// The things the game is made of (docs/native_fabric_ui.md, Game things): one for each stats file, as that is what says
// which tag, model, picture, animations and requirements belong together.

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "fabric/ui/program.h"

namespace detip::native::modding::ui {

// What a stats file says of how its thing looks (ui_bodies.h). A name that ends in * stands for every asset whose name
// begins so.
struct ThingFacts {
  std::string kind;          // "actor_animal"
  std::string word;          // the game's own for it, lower case, which its assets are named with
  std::string model;
  std::string clips;
  std::string requirements;
  float scale = 1.0f;
  std::array<int, 3> variant_colours{};  // an animal's, by their places among its model's; 0 for a variant it doesn't have
  int worn_at = -1;                      // an accessory's place on the body
};

struct TaggedThing {
  int32_t tag = 0;
  fabric::ui::Thing thing;
  ThingFacts facts;
};

// What a thing made for a mod is called: the text asset its name stands in, and the one that is like when it has none of its
// own.
struct MadeName {
  std::string texts;
  std::string name;
  std::string like;
};
using MadeNames = std::vector<MadeName>;

// In a language of the game's. The game's thread, as the mods' texts are.
MadeNames ReadMadeNames(std::string_view language);

// The mods' assets things were made of as the game started, by the things' tags. The game's thread.
using MadeThings = std::unordered_map<int32_t, std::string>;
MadeThings FindMadeThings();

// All of them, sorted by their paths, named in a language of the game's ("englishus"; that one too when it's empty). Reads
// over a thousand files: not for the game's thread.
std::vector<TaggedThing> ReadThings(std::string_view language, const MadeNames& made, const MadeThings& made_of, const std::atomic<bool>& stopping);

}  // namespace detip::native::modding::ui
