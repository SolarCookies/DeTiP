#include "game/modding/models/model_gaze.h"

#include <algorithm>
#include <array>
#include <cstdint>

#include <nlohmann/json.hpp>

#include "assets/authored/authored_model.h"

namespace detip::native::modding::models {

namespace {

using json = nlohmann::json;

// Which of the game's turnings a part has a share in.
constexpr uint32_t kLooks = 1;       // at the thing itself
constexpr uint32_t kTurnsBody = 16;  // the back bends along the curve the pinata goes round

constexpr double kSeenToSide = 95.0;  // degrees from ahead, where it no longer turns to a thing: nearly every pinata's
constexpr double kSeenFrom = 150.0;   // and how far away

struct Part {
  std::string_view role;
  Gaze gaze;
  double quickens;  // how fast its turning gets under way
  uint32_t turning = kLooks;
  bool itself = false;
};
constexpr std::array kParts = {
    Part{"back", {.side = 25.0, .up = 0.0, .down = 0.0, .speed = 2.0}, 2.0, kTurnsBody},
    Part{"chest", {.side = 20.0, .up = 0.0, .down = 0.0, .speed = 2.0}, 2.0, kTurnsBody},
    Part{"neck", {.side = 45.0, .up = 30.0, .down = 30.0, .speed = 3.0}, 3.0},
    Part{"head", {.side = 40.0, .up = 30.0, .down = 25.0, .speed = 3.0}, 2.0, kLooks, true},
    Part{"right_eye", {.side = 20.0, .up = 10.0, .down = 10.0, .speed = 4.5}, 5.0, kLooks, true},
    Part{"left_eye", {.side = 20.0, .up = 10.0, .down = 10.0, .speed = 4.5}, 5.0, kLooks, true},
};

const Part* PartOf(std::string_view role) {
  const auto found = std::ranges::find(kParts, role, &Part::role);
  return found != kParts.end() ? &*found : nullptr;
}

}  // namespace

bool CanGaze(std::string_view role) {
  return PartOf(role) != nullptr;
}

bool GazesByItself(std::string_view role) {
  const Part* const part = PartOf(role);
  return part != nullptr && part->itself;
}

Gaze GazeOf(std::string_view role) {
  const Part* const part = PartOf(role);
  return part != nullptr ? part->gaze : Gaze{};
}

std::string GazeFile(std::string_view asset, const std::map<std::string, Gaze>& parts) {
  json entries = json::array();
  // From the back to the eyes: each turns by what those before it have left over.
  for (const Part& part : kParts) {
    const auto found = parts.find(std::string(part.role));
    if (found == parts.end()) {
      continue;
    }
    const Gaze& gaze = found->second;
    entries.push_back({
        {"type", "JointLimits"}, {"jointRef", assets::authored::FindJointRole(part.role)->place},
        {"enableYaw", gaze.side > 0.0 ? 1 : 0}, {"yawLimitMin", gaze.side}, {"yawLimitMax", gaze.side},
        {"enablePitch", gaze.up > 0.0 || gaze.down > 0.0 ? 1 : 0}, {"pitchLimitMin", gaze.up}, {"pitchLimitMax", gaze.down},
        {"rotAcceleration", part.quickens}, {"rotMaxSpeed", gaze.speed}, {"effectsMask", part.turning},
    });
  }
  if (entries.empty()) {
    return {};
  }
  entries.push_back({{"type", "LookAtRange"}, {"head", 0}, {"invertLookAt", 0}, {"yawLimitMin", -kSeenToSide}, {"yawLimitMax", kSeenToSide}, {"maxDistance", kSeenFrom}});
  return json{{"asset", asset}, {"entries", std::move(entries)}}.dump();
}

}  // namespace detip::native::modding::models
