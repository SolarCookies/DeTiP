#pragma once

// The Rig asset (docs/native_fabric_models.md, 6): what a model's own bones and clips are to the game. Several models made on
// one skeleton share one.

#include <map>
#include <optional>
#include <string>
#include <string_view>

#include <nlohmann/json.hpp>

#include "assets/authored/authored_clip.h"
#include "game/modding/models/model_gaze.h"

namespace detip::native::modding::models {

// One of the game's clips as the author has it. What is not said is as the game's own clip of that name is (model_clips.h).
struct RigClip {
  std::string clip;  // the file's name for it
  std::optional<assets::authored::ClipWay> way;
  std::optional<assets::authored::ClipHeight> height;
  std::optional<double> turn;
  bool backwards = false;
  std::optional<double> speed;
};

struct RigProfile {
  double facing = 0.0;                         // degrees
  std::string root;                            // the bone the clips' movement is on
  std::string lift;                            // the one that lifts the model
  std::map<std::string, std::string> joints;  // by role (assets::authored::JointRoles), the file's bones
  std::map<std::string, RigClip> clips;       // by the game's names
  std::map<std::string, std::optional<Gaze>> gaze;  // by role, how far it turns to what it looks at; none for one that is not to
  bool pacedLike = false;                      // its clips that travel without a speed of their own go as fast as those of what it is like
  std::string like;                            // the game's thing it is like in what no file of the mod's says
};

void DeclareRig();

// Reads an asset that passed its checks.
RigProfile ReadRig(const nlohmann::json& asset);

}  // namespace detip::native::modding::models
