#pragma once

// The mods' worlds as levels of the game (docs/native_fabric_worlds.md 14): each a trap area of its own, with a scene id, a
// level script, a second name for the markers of the world it is made from, and a signpost that leads there. What goes round
// it is the game's own: the sign, the question, the border, the way back.
//
// The worlds are taken in once, before the game starts, in the order of their paths, so the same mods give the same scene
// ids. An id is never saved.

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "game/modding/worlds/world_file.h"
#include "game/modding/worlds/world_script.h"
#include "game/tags/tags.h"

namespace detip::native::modding::worlds {

struct ModWorld {
  std::string path;  // "MyMod/Eldorado"
  std::string mod;
  std::string title;
  WorldFile file;
  const GameLevel* from = nullptr;     // the game's world it is made from
  const GameLevel* weather = nullptr;  // the one whose weather it has
  int32_t sceneId = 0;
  std::string script;    // the names of its made assets
  std::string markers;
  std::string signKey;   // its signpost's tag, empty when it could not have one
  std::string question;  // the pip that asks whether to follow the sign
  std::string commands;  // the texts of the sign's buttons
  std::string nobody;    // the pip that says nobody comes yet, empty for none
};

// The features' steps (modding_features.h).
void DeclareWorlds();
void AddTags(std::vector<tags::ModTag>& tags);
void MakeAssets();
void WorldEntered(std::string_view world);

std::span<const ModWorld> ModWorlds();
// The world of a path, of a scene id, and the one a signpost's tag leads to; null for none.
const ModWorld* ModWorldAt(std::string_view path);
const ModWorld* ModWorldOfScene(int32_t sceneId);
const ModWorld* ModWorldOfSign(int32_t tag);
// The tag of the signpost to a world, tags::kNoTag for one that can't be entered.
int32_t SignTo(const ModWorld& world);

}  // namespace detip::native::modding::worlds
