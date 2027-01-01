#include "game/modding/mazes/maze_asset.h"

#include <algorithm>
#include <array>
#include <format>
#include <numbers>
#include <utility>

#include "game/modding/things/thing_asset.h"

namespace detip::native::modding::mazes {

namespace {

using json = nlohmann::json;
using things::FieldOf;
using things::Lines;
using things::TextOf;

constexpr size_t kStarts = 5;
constexpr size_t kLevels = 5;     // 2, 3, 4, 5 and 6 or more of the species in the garden
constexpr size_t kLifeSteps = 4;  // the levels at which the lives go from 5 to 4, 3, 2 and 1
constexpr size_t kSide = 64;      // the ground's cells each way
constexpr int64_t kMostHearts = 10;  // what the screen has room for

constexpr double kDegrees = 180.0 / std::numbers::pi;

// A thing's flags on disk.
constexpr uint32_t kSleeping = 0x1;
constexpr uint32_t kMoving = 0x2;
constexpr uint32_t kHidden = 0x4;
constexpr uint32_t kBlueBomb = 0x40;
constexpr uint32_t kHeart = 0x80;

constexpr std::array<std::string_view, 3> kTurns = {"Straight", "Circle", "CircleReversed"};

// The ground's kinds by the character a row has for each. The game's numbers for them start at 1.
constexpr std::string_view kCells = ".gGdhHsw-12345";

bool IsKind(const json& object, std::string_view kind) {
  return TextOf(object, "kind") == kind;
}

int64_t CountOf(const json& maze, std::string_view kind) {
  return std::ranges::count_if(FieldOf(maze, "objects"), [kind](const json& object) { return IsKind(object, kind); });
}

void CheckLength(const json& maze, const char* name, size_t length, std::string_view what, Lines& problems) {
  if (const json& list = FieldOf(maze, name); list.size() != length) {
    problems.push_back(std::format("{} has {} values and needs {}: {}", name, list.size(), length, what));
  }
}

// The random pick of the blue bombs would never end when it is asked for more than there are.
void CheckBlueBombs(const json& maze, Lines& problems) {
  const int64_t base = FieldOf(maze, "blue_base").get<int64_t>();
  const int64_t more = FieldOf(maze, "blue_per_level").get<int64_t>();
  const int64_t most = base + more * static_cast<int64_t>(kLevels - 1);
  if (base < 0 || more < 0) {
    problems.push_back("blue_base and blue_per_level can't be less than 0");
  } else if (const int64_t there = CountOf(maze, "BlueBomb"); most > there) {
    problems.push_back(std::format("blue_base and blue_per_level ask for up to {} blue bombs, and it has {}", most, there));
  }
}

void CheckHearts(const json& maze, Lines& problems) {
  const int64_t there = CountOf(maze, "Heart");
  if (there > kMostHearts) {
    problems.push_back(std::format("it has {} hearts, and the screen shows {}", there, kMostHearts));
  }
  for (const json& needed : FieldOf(maze, "hearts_needed")) {
    if (needed.get<int64_t>() > there) {
      problems.push_back(std::format("hearts_needed asks for {} hearts, and it has {}", needed.get<int64_t>(), there));
      return;
    }
  }
}

// The fields of a misc asset: a name, a type and a value each.
class Fields {
 public:
  void Add(std::string name, const char* type, json value) { fields_.push_back({{"name", std::move(name)}, {"type", type}, {"value", std::move(value)}}); }
  void Float(std::string name, double value) { Add(std::move(name), "f32", value); }
  void Whole(std::string name, int64_t value) { Add(std::move(name), "i32", value); }
  void Word(std::string name, uint32_t value) { Add(std::move(name), "u32", value); }

  json Take() { return std::move(fields_); }

 private:
  json fields_ = json::array();
};

uint32_t FlagsOf(const json& object) {
  uint32_t flags = 0;
  flags |= IsKind(object, "BlueBomb") ? kBlueBomb : 0;
  flags |= IsKind(object, "Heart") ? kHeart : 0;
  flags |= FieldOf(object, "sleeping").get<bool>() ? kSleeping : 0;
  flags |= FieldOf(object, "hidden").get<bool>() ? kHidden : 0;
  flags |= FieldOf(object, "path").empty() ? 0 : kMoving;
  return flags;
}

void AddObject(const json& object, size_t index, Fields& fields) {
  const std::string name = std::format("objects[{}]", index);
  const json& path = FieldOf(object, "path");
  fields.Word(name + ".flags", FlagsOf(object));
  fields.Float(name + ".homeX", FieldOf(object, "x"));
  fields.Float(name + ".homeZ", FieldOf(object, "z"));
  fields.Float(name + ".speed", FieldOf(object, "speed"));
  fields.Whole(name + ".circleCount", static_cast<int64_t>(path.size()));
  for (size_t i = 0; i < path.size(); ++i) {
    const std::string point = std::format("{}.circles[{}]", name, i);
    const double speed = FieldOf(path[i], "speed");
    const auto turn = std::ranges::find(kTurns, TextOf(path[i], "turn"));
    fields.Whole(point + ".setsSpeed", speed > 0.0 ? 1 : 0);
    fields.Float(point + ".speed", speed);
    fields.Float(point + ".centreX", FieldOf(path[i], "x"));
    fields.Float(point + ".centreZ", FieldOf(path[i], "z"));
    fields.Whole(point + ".kind", turn != kTurns.end() ? turn - kTurns.begin() : 0);
  }
}

// The game's number for a cell of the ground. One that a short file does not have, or that is none, is bare.
size_t CellAt(const json& rows, size_t row, size_t column) {
  if (row >= rows.size()) {
    return 1;
  }
  const std::string& text = rows[row].get_ref<const std::string&>();
  const size_t cell = column < text.size() ? kCells.find(text[column]) : std::string_view::npos;
  return cell != std::string_view::npos ? cell + 1 : 1;
}

// The ground as the game reads it (support_pinata_mateminigame_surface.cpp), in hex: runs of a cell, each a byte with the cell
// in its lower half and how many in its upper one, 0 at the end.
std::string GroundOf(const json& rows) {
  constexpr size_t kLongestRun = 15;
  std::string ground;
  size_t run = 0;
  size_t cell = 0;
  const auto end = [&] {
    if (run != 0) {
      ground += std::format("{:02x}", run << 4 | cell);
    }
    run = 0;
  };
  for (size_t at = 0; at < kSide * kSide; ++at) {
    const size_t next = CellAt(rows, at / kSide, at % kSide);
    if (next != cell || run == kLongestRun) {
      end();
      cell = next;
    }
    ++run;
  }
  end();
  return ground + "00";
}

}  // namespace

std::vector<std::string> CheckMaze(const std::string& text) {
  const json maze = json::parse(text, nullptr, false);
  Lines problems;
  CheckLength(maze, "starts", kStarts, "a place to start for each", problems);
  CheckLength(maze, "hearts_needed", kLevels, "for 2, 3, 4, 5 and 6 or more of the species in the garden", problems);
  CheckLength(maze, "lives_up_to", kLifeSteps, "the levels at which the lives go from 5 to 4, 3, 2 and 1", problems);
  if (const size_t rows = FieldOf(maze, "terrain").size(); rows != 0 && rows != kSide) {
    problems.push_back(std::format("terrain has {} rows and needs {}", rows, kSide));
  }
  CheckBlueBombs(maze, problems);
  CheckHearts(maze, problems);
  return problems;
}

std::vector<uint8_t> MazeFile(std::string_view name, const json& maze) {
  Fields fields;
  const json& starts = FieldOf(maze, "starts");
  for (size_t i = 0; i < starts.size(); ++i) {
    fields.Float(std::format("starts[{}].x", i), FieldOf(starts[i], "x"));
    fields.Float(std::format("starts[{}].z", i), FieldOf(starts[i], "z"));
    fields.Float(std::format("starts[{}].yaw", i), FieldOf(starts[i], "yaw").get<double>() / kDegrees);
  }
  fields.Float("mateX", FieldOf(maze, "mate_x"));
  fields.Float("mateZ", FieldOf(maze, "mate_z"));
  fields.Float("pointX", FieldOf(maze, "bubble_x"));
  fields.Float("pointY", FieldOf(maze, "bubble_y"));
  fields.Float("scale", FieldOf(maze, "mate_scale"));
  fields.Float("pickupReach", FieldOf(maze, "touch_reach"));
  fields.Float("chaseReach", FieldOf(maze, "chase_reach"));
  fields.Float("mateReach", FieldOf(maze, "mate_reach"));
  fields.Float("totalTime", FieldOf(maze, "time_limit"));
  fields.Float("minimumTime", FieldOf(maze, "time_minimum"));
  fields.Whole("baseLevel", FieldOf(maze, "time_shrink_from"));
  fields.Float("timePerLevel", FieldOf(maze, "time_shrink_per_level"));
  fields.Add("heartLevels", "i32[4]", FieldOf(maze, "lives_up_to"));
  fields.Float("hurryTime", FieldOf(maze, "hurry_time"));
  fields.Float("nearMate", FieldOf(maze, "near_mate"));
  fields.Word("noCharge", FieldOf(maze, "no_charge").get<bool>() ? 1 : 0);
  fields.Word("canTurn", FieldOf(maze, "turn_on_spot").get<bool>() ? 1 : 0);
  fields.Float("animSpeed", FieldOf(maze, "body_2512"));
  fields.Whole("objectCount", static_cast<int64_t>(FieldOf(maze, "objects").size()));
  fields.Whole("brushCount", 0);
  fields.Whole("hasSurface", 1);
  fields.Word("levelOffset", 1);  // the hearts needed are this and a level's value less 1
  fields.Add("levelValues", "u32[5]", FieldOf(maze, "hearts_needed"));
  fields.Float("fastTime", FieldOf(maze, "fast_time"));
  fields.Word("optionalBase", FieldOf(maze, "blue_base"));
  fields.Word("optionalTotal", static_cast<uint32_t>(CountOf(maze, "BlueBomb")));
  fields.Whole("optionalPerLevel", FieldOf(maze, "blue_per_level"));
  fields.Float("maxSpeed", FieldOf(maze, "max_speed"));
  fields.Word("requiredLevel", FieldOf(maze, "unknown_204"));
  const json& objects = FieldOf(maze, "objects");
  for (size_t i = 0; i < objects.size(); ++i) {
    AddObject(objects[i], i, fields);
  }
  const std::string ground = GroundOf(FieldOf(maze, "terrain"));
  fields.Add("surface", std::format("bytes[{}]", ground.size() / 2).c_str(), ground);
  const std::string text = json{{"asset", name}, {"kind", "romance maze"}, {"fields", fields.Take()}}.dump();
  return {text.begin(), text.end()};
}

}  // namespace detip::native::modding::mazes
