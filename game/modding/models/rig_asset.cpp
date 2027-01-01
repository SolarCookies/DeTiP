#include "game/modding/models/rig_asset.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <utility>
#include <vector>

#include "assets/authored/authored_model.h"
#include "fabric/content/content.h"
#include "game/modding/models/model_clips.h"
#include "game/modding/models/models.h"
#include "game/modding/things/thing_asset.h"
#include "game/modding/things/thing_names.h"

namespace detip::native::modding::models {

namespace {

using json = nlohmann::json;
using fabric::content::AssetFieldDecl;
using fabric::content::PropertyType;
using things::FieldOf;
using things::Lines;
using things::TextOf;

constexpr double kSlowest = 0.05;
constexpr double kFastest = 20.0;
constexpr double kMostTurn = 360.0;
constexpr std::string_view kPaceOwn = "own";
constexpr std::string_view kPaceLike = "like";

template <typename T>
struct Named {
  std::string_view name;
  T value;
};
constexpr std::array kWays = {Named<ClipWay>{"acts", ClipWay::kActs}, Named<ClipWay>{"travels", ClipWay::kTravels}, Named<ClipWay>{"stays", ClipWay::kStays}};
constexpr std::array kHeights = {Named<ClipHeight>{"keep", ClipHeight::kKeep}, Named<ClipHeight>{"level", ClipHeight::kLevel}, Named<ClipHeight>{"moves", ClipHeight::kMove}};

template <typename T, size_t N>
std::optional<T> ValueNamed(const std::array<Named<T>, N>& all, std::string_view name) {
  const auto found = std::ranges::find(all, name, &Named<T>::name);
  return found != all.end() ? std::optional(found->value) : std::nullopt;
}

std::vector<std::string> RoleNames() {
  std::vector<std::string> names;
  for (const assets::authored::JointRole& role : assets::authored::JointRoles()) {
    names.emplace_back(role.name);
  }
  return names;
}

bool IsBetween(const json& value, double least, double most) {
  return value.is_number() && value.get<double>() >= least && value.get<double>() <= most;
}

// What is wrong with a part of a clip's entry; empty for nothing.
std::string PartProblem(const std::string& part, const json& value) {
  const std::string text = value.is_string() ? value.get<std::string>() : std::string();
  if (part == "clip") {
    return text.empty() ? "is not the name of a clip of the model's file" : std::string();
  }
  if (part == "way") {
    return ValueNamed(kWays, text) ? std::string() : "is not acts, travels or stays";
  }
  if (part == "height") {
    return ValueNamed(kHeights, text) ? std::string() : "is not keep, level or moves";
  }
  if (part == "turn") {
    return IsBetween(value, -kMostTurn, kMostTurn) ? std::string() : std::format("is not degrees from {} to {}", -kMostTurn, kMostTurn);
  }
  if (part == "speed") {
    return IsBetween(value, kSlowest, kFastest) ? std::string() : std::format("is not a number from {} to {}", kSlowest, kFastest);
  }
  if (part == "backwards") {
    return value.is_boolean() ? std::string() : "is not true or false";
  }
  return "is nothing: clip, way, height, turn, speed or backwards";
}

// How far a part turns to what it looks at, by the names of a rig's "gaze".
struct GazePart {
  std::string_view name;
  double Gaze::*value;
  double most;
};
constexpr std::array kGazeParts = {GazePart{"side", &Gaze::side, kMostGaze}, GazePart{"up", &Gaze::up, kMostGaze}, GazePart{"down", &Gaze::down, kMostGaze}, GazePart{"speed", &Gaze::speed, kFastestGaze}};

void CheckGaze(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, "gaze", problems)) {
    return;
  }
  for (const auto& [role, given] : FieldOf(asset, "gaze").items()) {
    if (!CanGaze(role)) {
      problems.push_back(std::format("gaze \"{}\" is not back, chest, neck, head, right_eye or left_eye", role));
    } else if (!given.is_boolean() && !given.is_object()) {
      problems.push_back(std::format("gaze \"{}\" is not true, false or an object with side, up, down and speed", role));
    } else if (given.is_object()) {
      for (const auto& [name, value] : given.items()) {
        const auto part = std::ranges::find(kGazeParts, name, &GazePart::name);
        if (part == kGazeParts.end() || !IsBetween(value, 0.0, part->most)) {
          problems.push_back(std::format("gaze \"{}\": \"{}\" is not side, up or down with degrees from 0 to {}, or speed with a number from 0 to {}", role, name, kMostGaze, kFastestGaze));
        }
      }
    }
  }
}

std::optional<Gaze> ReadGaze(const std::string& role, const json& given) {
  if (given.is_boolean() && !given.get<bool>()) {
    return std::nullopt;
  }
  Gaze gaze = GazeOf(role);
  for (const GazePart& part : kGazeParts) {
    if (given.is_object() && given.contains(part.name)) {
      gaze.*part.value = given[part.name].get<double>();
    }
  }
  return gaze;
}

void CheckClips(const json& asset, Lines& problems) {
  if (!things::HasObject(asset, "clips", problems)) {
    return;
  }
  for (const auto& [name, clip] : FieldOf(asset, "clips").items()) {
    if (clip.is_string() && !clip.get_ref<const std::string&>().empty()) {
      continue;
    }
    if (!clip.is_object() || !clip.contains("clip")) {
      problems.push_back(std::format("clips \"{}\" is neither the name of a clip nor an object with one in \"clip\"", name));
      continue;
    }
    for (const auto& [part, value] : clip.items()) {
      if (const std::string problem = PartProblem(part, value); !problem.empty()) {
        problems.push_back(std::format("clips \"{}\": \"{}\" {}", name, part, problem));
      }
    }
  }
}

Lines CheckRig(const std::string& text) {
  const json asset = json::parse(text, nullptr, false);
  Lines problems;
  if (const json& facing = FieldOf(asset, "facing"); facing.is_number() && !IsBetween(facing, -kMostTurn, kMostTurn)) {
    problems.push_back(std::format("facing {} is not degrees from {} to {}", facing.dump(), -kMostTurn, kMostTurn));
  }
  if (things::HasObject(asset, "joints", problems)) {
    for (const auto& [role, bone] : FieldOf(asset, "joints").items()) {
      if (assets::authored::FindJointRole(role) == nullptr) {
        const std::vector<std::string> names = RoleNames();
        problems.push_back(std::format("joints \"{}\" is no part of a body the game knows{}", role, things::DidYouMean(role, names)));
      } else if (!bone.is_string() || bone.get_ref<const std::string&>().empty()) {
        problems.push_back(std::format("joints \"{}\" is not the name of a bone", role));
      }
    }
  }
  if (const std::string pace = TextOf(asset, "pace"); !pace.empty() && pace != kPaceOwn && pace != kPaceLike) {
    problems.push_back(std::format("pace \"{}\" is not own or like", pace));
  }
  CheckGaze(asset, problems);
  CheckClips(asset, problems);
  return problems;
}

RigClip ReadClip(const json& given) {
  if (given.is_string()) {
    return {.clip = given.get<std::string>()};
  }
  RigClip clip{.clip = TextOf(given, "clip"), .way = ValueNamed(kWays, TextOf(given, "way")), .height = ValueNamed(kHeights, TextOf(given, "height"))};
  if (given.contains("turn")) {
    clip.turn = given["turn"].get<double>();
  }
  clip.backwards = given.value("backwards", false);
  if (given.contains("speed")) {
    clip.speed = given["speed"].get<double>();
  }
  return clip;
}

}  // namespace

RigProfile ReadRig(const json& asset) {
  RigProfile rig{.root = TextOf(asset, "root"), .lift = TextOf(asset, "lift"), .pacedLike = TextOf(asset, "pace") == kPaceLike, .like = TextOf(asset, "like")};
  if (const json& facing = FieldOf(asset, "facing"); facing.is_number()) {
    rig.facing = facing.get<double>();
  }
  for (const auto& [role, bone] : FieldOf(asset, "joints").items()) {
    rig.joints[role] = bone.get<std::string>();
  }
  for (const auto& [role, given] : FieldOf(asset, "gaze").items()) {
    rig.gaze[role] = ReadGaze(role, given);
  }
  for (const auto& [name, clip] : FieldOf(asset, "clips").items()) {
    rig.clips[name] = ReadClip(clip);
  }
  return rig;
}

void DeclareRig() {
  fabric::content::DeclareAssetType({
      .path = std::string(kRigType),
      .kind = "rig",
      .label = "Rig",
      .help = "What the bones and clips of a mod's own model are to the game. Models made on one skeleton can share one",
      .fields = {
          {.name = "facing", .type = {.type = PropertyType::kFloat}, .value = 0.0, .label = "Facing", .help = "Degrees to turn the model by, counter clockwise from above, for it to face the game's way: 0 for one that faces the viewer in Blender's front view"},
          things::TextField("root", {}, "Root", "The bone that carries the whole model over the ground in its clips. The topmost when empty"),
          things::TextField("lift", {}, "Lift", "The bone that lifts the model off the ground in the clips it flies in. The root when empty"),
          things::FreeField("joints", "Joints", "The bones the game looks for, by what they are (head, jaw, neck, tail and the like)"),
          things::FreeField("gaze", "Gaze", "How far its parts turn to what it looks at: head, right_eye and left_eye, which do so by themselves, and neck, chest and back, each false, true or an object with side, up and down in degrees and speed"),
          things::FreeField("clips", "Clips", "The file's clips by the game's names for them: a name, or an object with clip, way, height, turn, speed and backwards"),
          things::TextField("pace", {}, "Pace", "How fast its walk, run and other clips over the ground are played: own for as fast as they were made, like for as fast over the ground as those of what it is like. A clip with a speed of its own has that"),
          things::TextField("like", "TiP/Pinatas", "Like", "The game's pinata it is like, such as dragonfly: how it comes into a garden, turns, sleeps and fights, and the sounds and actions of its clips"),
      },
      .check = CheckRig,
  });
}

}  // namespace detip::native::modding::models
