#pragma once

// What the mods' assets are in the game's own terms, for the live views (docs/native_fabric_ui.md, Live views): whose body one
// has and which look, and what each component is on a stage.

#include <cstdint>
#include <string>
#include <string_view>

#include "fabric/ui/document.h"
#include "fabric/ui/stage.h"
#include "game/tags/tags.h"

namespace detip::native::modding::ui {

struct SeenAsset {
  bool seen = false;
  bool alone = false;          // only what is on it, whatever it was made after
  int32_t tag = tags::kNoTag;  // the thing whose body it has
  std::string model;           // or only a model
  std::string look;            // the Variant Requirement whose look it has
  std::string note;
};
// An asset of a class, or for a mod's class one of it, `type` then being the nearest of the game's above it.
SeenAsset SeenAs(std::string_view path, std::string_view type, const fabric::ui::Json& values);

// A component of one of the game's types with all its properties, without its name and its place.
fabric::ui::StagePiece PieceOfComponent(std::string_view type, const fabric::ui::Json& values);

// What an avatar patch's key stands for: a tag, kNoTag for a key of another kind or of nothing; and whether it is the pattern of a look.
int32_t TagOfKey(std::string_view target, std::string_view key);
bool PatternOf(std::string_view look, std::string_view target, std::string_view key);

}  // namespace detip::native::modding::ui
