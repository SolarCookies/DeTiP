#pragma once

// Which textures a model of the game's has in its slots, found by name in the index alone. Any thread.

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace detip::native::modding::ui {

// A model's own textures are installed as assets inside it, one after another from 1, each by its slot's name. Empty when it has none for a slot.
std::string OwnTexture(const std::string& model, std::string_view slot);

// Some slots hold a black texture until the game puts one of several in its place: the sand, the snow and the usual coat of
// an animal, the three of a dinosaur, a bone's colour. This is the usual one; empty for any other slot.
std::string SwappedIn(std::string_view model, std::string_view slot);
// Whether a slot is one of those.
bool IsSwapSlot(std::string_view slot);
// All that SwappedIn may answer for a model, for reading them before its slots are known.
std::vector<std::string> SwapTextures(std::string_view model);


// A set of textures a model has for those slots together, and what the ends of their names call it ("sand").
struct Coat {
  std::string name;
  std::vector<std::pair<std::string, std::string>> textures;  // by slot
};
// All of a model's but the usual one.
std::vector<Coat> CoatsOf(std::string_view model);

}  // namespace detip::native::modding::ui
