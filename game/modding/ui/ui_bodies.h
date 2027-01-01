#pragma once

// What there is to see of a thing (docs/native_fabric_ui.md, Game things): its models, the animations it has, the ways it
// looks and what it can wear, from what its stats file says and the names of the game's assets.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "fabric/ui/program.h"
#include "game/modding/ui/ui_clips.h"
#include "game/modding/ui/ui_things.h"

namespace detip::native::modding::ui {

class BodyIndex {
 public:
  // From every thing there is, sorted by their paths.
  void Build(std::span<const TaggedThing> things);

  // Of the thing at a path. The game's thread.
  fabric::ui::ThingBody BodyOf(std::string_view path, const ClipIndex& clips) const;

 private:
  struct Known {
    int32_t tag = 0;
    ThingFacts facts;
  };
  struct Accessory {
    std::string name;
    std::string path;
    std::string word;
    int worn_at = 0;
  };

  std::vector<fabric::ui::Wearable> WearablesOf(const Known& thing) const;

  std::unordered_map<std::string, Known> things_;
  std::vector<Accessory> accessories_;  // by where they are worn, then by name
};

}  // namespace detip::native::modding::ui
