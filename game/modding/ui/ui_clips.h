#pragma once

// Which animations play on which of the game's models (docs/game_assets.md, Animations). Nothing in the content says so,
// but the names do: a clip belongs to the model whose name is the longest beginning of its own, a model's last word (its
// "default") left out.

#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "fabric/ui/program.h"

namespace detip::native::modding::ui {

class ClipIndex {
 public:
  void Build(std::span<const fabric::ui::LibraryItem> items);

  // By the names of the game's assets: "aid_model_pinata_actor_animal_rabbitnew_default".
  std::vector<std::string> ClipsOf(std::string_view model) const;
  std::string ModelOf(std::string_view clip) const;

 private:
  // The longest beginning of a clip's name some model has, empty for none.
  std::string StemOf(std::string_view clip) const;

  std::unordered_map<std::string, std::string> models_;              // the model of each stem
  std::unordered_map<std::string, std::vector<std::string>> clips_;  // the clips of each stem
};

}  // namespace detip::native::modding::ui
