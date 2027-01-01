// budget_table, native only: the cost table's loader (docs/native_budget.md 6.1). data/budget_costs.json beside the
// program (data/budget in the repository) is read once at the start and checked like an installed asset: a
// field missing or a number out of range stops the program, naming the problem. Tags are named by their keys
// (docs/native_tags.md 3.1, "tip:Animal_whirlm"), classes by their names, never by number.

#include <cstdint>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "game/budget/budget.h"
#include "game/budget/budget_internal.h"
#include "game/garden/garden_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::budget {

namespace {

using nlohmann::json;

// Where the table is, beside the program; the format this loader reads; the base game's tag namespace.
constexpr std::string_view kTableFile = "data/budget_costs.json";
constexpr uint32_t kFormat = 1;

// The most a point figure may be: far above any garden, low enough that sums of every tag cannot overflow.
constexpr uint64_t kMostPoints = 1ull << 40;

constexpr std::string_view kLineKeys[kPointLines] = {"memory", "simulation", "drawing"};

Table& Loaded() {
  static Table table;
  return table;
}

uint64_t Fnv1a(std::string_view bytes) {
  uint64_t hash = 0xCBF29CE484222325ull;
  for (const char byte : bytes) {
    hash = (hash ^ static_cast<uint8_t>(byte)) * 0x100000001B3ull;
  }
  return hash;
}

// Reads the table's parts, keeping the first problem found (what is wrong and where); once there is one, the rest of
// the reading gives empty values and the table is refused.
class Reader {
 public:
  bool Ok() const { return problem_.empty(); }
  const std::string& Problem() const { return problem_; }

  void Fail(std::string text) {
    if (problem_.empty()) {
      problem_ = std::move(text);
    }
  }

  const json& Field(const json& object, std::string_view key, std::string_view where) {
    static const json kNone;
    if (!object.is_object()) {
      Fail(std::format("{} is not an object", where));
      return kNone;
    }
    const auto found = object.find(key);
    if (found == object.end()) {
      Fail(std::format("{} has no {}", where, key));
      return kNone;
    }
    return *found;
  }

  uint64_t Number(const json& value, std::string_view where) {
    if (!value.is_number_unsigned() && !(value.is_number_integer() && value.get<int64_t>() >= 0)) {
      Fail(std::format("{} is not a whole number of 0 or more", where));
      return 0;
    }
    const uint64_t number = value.get<uint64_t>();
    if (number > kMostPoints) {
      Fail(std::format("{} is {}, past the most a figure may be", where, number));
      return 0;
    }
    return number;
  }

  // The lines a costs object names ({"memory": 24, "drawing": 83}), each a whole number.
  Costs ReadCosts(const json& object, std::string_view where) {
    Costs costs;
    if (!object.is_object()) {
      Fail(std::format("{} is not an object of lines", where));
      return costs;
    }
    for (const auto& [key, value] : object.items()) {
      uint32_t line = kPointLines;
      for (uint32_t index = 0; index < kPointLines; ++index) {
        if (key == kLineKeys[index]) {
          line = index;
        }
      }
      if (line == kPointLines) {
        Fail(std::format("{} names no line {}", where, key));
        return costs;
      }
      costs.points.line[line] = Number(value, std::format("{}.{}", where, key));
      costs.named = static_cast<uint8_t>(costs.named | (1u << line));
    }
    return costs;
  }

  Entry ReadEntry(const json& object, std::string_view where) {
    Entry entry;
    if (!object.is_object()) {
      Fail(std::format("{} is not an object", where));
      return entry;
    }
    if (const auto species = object.find("species"); species != object.end()) {
      entry.species = ReadCosts(*species, std::format("{}.species", where));
    }
    if (const auto instance = object.find("instance"); instance != object.end()) {
      entry.instance = ReadCosts(*instance, std::format("{}.instance", where));
    }
    return entry;
  }

  GpuClass ReadGpuClass(const json& value, std::string_view where) {
    const std::string text = value.is_string() ? value.get<std::string>() : std::string();
    if (text == "high") {
      return GpuClass::kHigh;
    }
    if (text == "mid") {
      return GpuClass::kMid;
    }
    if (text == "low") {
      return GpuClass::kLow;
    }
    if (text != "unknown") {
      Fail(std::format("{} is not high, mid, low or unknown", where));
    }
    return GpuClass::kUnknown;
  }

  std::vector<DeviceRow> ReadDeviceRows(const json& rows, std::string_view where) {
    std::vector<DeviceRow> read;
    if (!rows.is_array() || rows.empty()) {
      Fail(std::format("{} is not a list of rows", where));
      return read;
    }
    for (size_t index = 0; index < rows.size(); ++index) {
      const json& row = rows[index];
      const std::string at = std::format("{}[{}]", where, index);
      DeviceRow device;
      const json& type = Field(row, "type", at);
      if (!type.is_string() || !TypeFromKey(type.get<std::string>(), &device.type)) {
        Fail(std::format("{}.type names no budget type", at));
        return read;
      }
      if (const auto memory = row.find("memoryGiB"); memory != row.end()) {
        device.memoryGiB = static_cast<uint32_t>(Number(*memory, at + ".memoryGiB"));
      }
      if (const auto threads = row.find("cpuThreads"); threads != row.end()) {
        device.threads = static_cast<uint32_t>(Number(*threads, at + ".cpuThreads"));
      }
      if (const auto gpu = row.find("gpuClass"); gpu != row.end()) {
        device.gpuClass = ReadGpuClass(*gpu, at + ".gpuClass");
      }
      read.push_back(device);
    }
    const DeviceRow& last = read.back();
    if (last.memoryGiB != 0 || last.threads != 0 || last.gpuClass != GpuClass::kUnknown) {
      Fail(std::format("{}'s last row has a minimum; it must take any device", where));
    }
    return read;
  }

 private:
  std::string problem_;
};

// The table from the file's text; false with the problem in *problem when it does not read.
bool Read(std::string_view text, Table* out, std::string* problem) {
  const json document = json::parse(text.begin(), text.end(), nullptr, false);
  if (document.is_discarded() || !document.is_object()) {
    *problem = "it is not a JSON object";
    return false;
  }
  Reader reader;
  Table table;
  table.format = static_cast<uint32_t>(reader.Number(reader.Field(document, "format", "the table"), "format"));
  if (reader.Ok() && table.format != kFormat) {
    reader.Fail(std::format("its format is {}, this program reads {}", table.format, kFormat));
  }
  table.version = static_cast<uint32_t>(reader.Number(reader.Field(document, "version", "the table"), "version"));
  table.rules = static_cast<uint32_t>(reader.Number(reader.Field(document, "rules", "the table"), "rules"));
  table.hash = Fnv1a(text);
  const json& types = reader.Field(document, "types", "the table");
  for (uint32_t index = 0; index < kBudgetTypes && reader.Ok(); ++index) {
    const BudgetType type = static_cast<BudgetType>(index);
    const std::string where = std::format("types.{}", TypeKey(type));
    const json& entry = reader.Field(types, TypeKey(type), "types");
    TypeFigures& figures = table.types[index];
    figures.countFactor = static_cast<uint32_t>(reader.Number(reader.Field(entry, "countFactor", where), where + ".countFactor"));
    figures.capacity = reader.ReadCosts(reader.Field(entry, "capacity", where), where + ".capacity").points;
  }
  table.newGardenDefault = reader.ReadDeviceRows(reader.Field(document, "newGardenDefault", "the table"), "newGardenDefault");
  table.comfortable = reader.ReadDeviceRows(reader.Field(document, "comfortable", "the table"), "comfortable");
  const json& gpuClasses = reader.Field(document, "gpuClasses", "the table");
  for (size_t index = 0; reader.Ok() && gpuClasses.is_array() && index < gpuClasses.size(); ++index) {
    const std::string at = std::format("gpuClasses[{}]", index);
    const json& vendor = reader.Field(gpuClasses[index], "vendor", at);
    const json& name = reader.Field(gpuClasses[index], "name", at);
    const GpuClass gpuClass = reader.ReadGpuClass(reader.Field(gpuClasses[index], "class", at), at + ".class");
    if (!vendor.is_string() || !name.is_string()) {
      reader.Fail(std::format("{} needs a vendor and a name", at));
      break;
    }
    table.gpuClasses.push_back(GpuClassRow{vendor.get<std::string>(), name.get<std::string>(), gpuClass});
  }
  // Classes by their names, tags by their keys.
  std::map<std::string, int32_t, std::less<>> classes;
  for (uint32_t tagClass = 0; tagClass < garden::kBudgetClasses; ++tagClass) {
    classes.emplace(support::supportPinataTagClassName(static_cast<int32_t>(tagClass)), static_cast<int32_t>(tagClass));
  }
  table.classes.resize(garden::kBudgetClasses);
  const json& classEntries = reader.Field(document, "classes", "the table");
  for (auto entry = classEntries.begin(); reader.Ok() && classEntries.is_object() && entry != classEntries.end(); ++entry) {
    const auto found = classes.find(entry.key());
    if (found == classes.end()) {
      reader.Fail(std::format("classes.{} names no tag class", entry.key()));
      break;
    }
    table.classes[static_cast<uint32_t>(found->second)] = reader.ReadEntry(entry.value(), "classes." + entry.key());
  }
  table.tags.resize(static_cast<size_t>(tags::End()));
  const json& tagEntries = reader.Field(document, "tags", "the table");
  for (auto entry = tagEntries.begin(); reader.Ok() && tagEntries.is_object() && entry != tagEntries.end(); ++entry) {
    const int32_t tag = tags::Find(entry.key());
    if (tag == tags::kNoTag) {
      reader.Fail(std::format("tags.{} names no tag", entry.key()));
      break;
    }
    table.tags[static_cast<size_t>(tag)] = reader.ReadEntry(entry.value(), "tags." + entry.key());
  }
  if (!reader.Ok()) {
    *problem = reader.Problem();
    return false;
  }
  *out = std::move(table);
  return true;
}

}  // namespace

const Table& CurrentTable() {
  return Loaded();
}

void TakeModTags() {
  if (tags::End() > tags::kBaseEnd && !Loaded().tags.empty()) {
    AddModEntries(Loaded());
    Touch();
  }
}

bool budgetTableLoad(const std::filesystem::path& programFolder) {
  const std::filesystem::path path = programFolder / kTableFile;
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(path, bytes)) {
    platform::LogError("budget: {} cannot be read; the garden budget has no cost table", path.string());
    return false;
  }
  const std::string_view text(reinterpret_cast<const char*>(bytes.data()), bytes.size());
  std::string problem;
  if (!Read(text, &Loaded(), &problem)) {
    platform::LogError("budget: {}: {}; the program stops", path.string(), problem);
    return false;
  }
  const Table& table = Loaded();
  platform::LogInfo("budget: cost table version {} (rules {}, hash {:016X}) read from {}", table.version, table.rules, table.hash, path.string());
  Touch();
  return true;
}

uint32_t TableVersion() {
  return Loaded().version;
}

uint32_t TableRules() {
  return Loaded().rules;
}

}  // namespace detip::native::budget
