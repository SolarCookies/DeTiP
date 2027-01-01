// The interruptmethods loader: the interrupt method tables (aid_interruptmethods_pinata_default: for each table, each
// pinata strategy and each interrupt, what the strategy does when the interrupt comes and the strategy it leads to),
// installed as content/interruptmethods/<name>.json by the installer's interruptmethods converter
// (install/converters/interruptmethods.cpp, docs/native_install.md 2.4 and 10.4), given to the game as its
// native record table::tableInterruptMethodsDb_s (game/table/table_types.h). tableInterruptMethodsInit unpacks it into
// the rows the animals' strategies look up.
//
// The json lists the strategies and the interrupts in order (the order makes the strategy ids and the interrupt
// indices) and gives each table by its name, with a definition for every strategy and interrupt by name:
//
//   {"asset": "aid_interruptmethods_pinata_default", "aid": "...",
//    "strategies": ["AnimalHit", ...], "interrupts": ["Squashed", ...],
//    "tables": [{"table": "Main", "strategies": {"AnimalHit": {"Squashed": {"defaultNextStrategy": "AnimalHit",
//                                                                            "handlerMethod": "DefaultImmediate"}}}}]}
//
// A definition's defaultNextStrategy is one of the strategies, its handlerMethod one of the game's handler methods
// (kInterruptHandlerMethodNames). Names in a list must be unique and not empty. There may be at most as many tables,
// strategies and interrupts as the unpacked tables hold room for (kInterruptTables, kInterruptStrategies,
// kInterruptIds). A json lacking definitions or their fields is refused naming them (the first 20, and how many more);
// a value that is not one of its list's names, or a list that breaks these rules, is refused naming it. Keys that are
// not strategies or interrupts of the lists are not read.

#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/table/table_types.h"

namespace detip::native::assets {

namespace {

namespace tb = table;

// How many missing names a refusal lists before it only counts the rest.
constexpr size_t kMissingListed = 20;

// A list of unique names from the json (the strategies, the interrupts), and each name's index. False with *error
// set when the list is not an array of unique, non empty texts of at most `most` names.
bool ReadNames(const nlohmann::json& json, std::string_view key, size_t most, std::vector<std::string>& names, std::unordered_map<std::string, uint32_t>& index, std::string& error) {
  const auto found = json.find(std::string(key));
  if (found == json.end() || !found->is_array() || found->empty()) {
    error = std::format("\"{}\" is not a list of names", key);
    return false;
  }
  if (found->size() > most) {
    error = std::format("\"{}\" lists {} names, more than the game's tables hold ({})", key, found->size(), most);
    return false;
  }
  for (const nlohmann::json& name : *found) {
    if (!name.is_string() || name.get_ref<const std::string&>().empty()) {
      error = std::format("\"{}\"[{}] is not a name", key, names.size());
      return false;
    }
    const std::string& text = name.get_ref<const std::string&>();
    if (!index.emplace(text, static_cast<uint32_t>(names.size())).second) {
      error = std::format("\"{}\" lists \"{}\" twice", key, text);
      return false;
    }
    names.push_back(text);
  }
  return true;
}

// The handler method of a name, kInterruptHandlerMethodCount for none.
uint32_t HandlerMethodOf(std::string_view name) {
  for (uint32_t method = 0; method < tb::kInterruptHandlerMethodCount; ++method) {
    if (name == tb::kInterruptHandlerMethodNames[method]) {
      return method;
    }
  }
  return tb::kInterruptHandlerMethodCount;
}

// The record's blocks for the digest check of a kept asset (Loaded::blocks): itself, its names' text and its
// definitions.
void Blocks(const void* data, std::vector<std::span<const uint8_t>>& out) {
  const auto* const record = static_cast<const tb::tableInterruptMethodsDb_s*>(data);
  out.emplace_back(static_cast<const uint8_t*>(data), sizeof(*record));
  for (const std::vector<std::string>* names : {&record->tableNames, &record->strategyNames, &record->interruptNames}) {
    for (const std::string& name : *names) {
      out.emplace_back(reinterpret_cast<const uint8_t*>(name.data()), name.size());
    }
  }
  out.emplace_back(reinterpret_cast<const uint8_t*>(record->definitions.data()), record->definitions.size() * sizeof(tb::tableInterruptMethodsDbDefinition_s));
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("tables") || !json["tables"].is_array()) {
    *problem = request.file.string() + " is not an interrupt methods json (tables)";
    return false;
  }
  const auto refuse = [&](std::string_view why) {
    *problem = std::format("{}: {}", request.file.string(), why);
    return false;
  };

  tb::tableInterruptMethodsDb_s record;
  std::unordered_map<std::string, uint32_t> strategyIndex, interruptIndex, tableIndex;
  std::string error;
  if (!ReadNames(json, "strategies", tb::kInterruptStrategies, record.strategyNames, strategyIndex, error) || !ReadNames(json, "interrupts", tb::kInterruptIds, record.interruptNames, interruptIndex, error)) {
    return refuse(error);
  }
  const nlohmann::json& tables = json["tables"];
  if (tables.empty() || tables.size() > static_cast<size_t>(tb::kInterruptTables)) {
    return refuse(std::format("\"tables\" holds {} tables; the game's tables hold 1 to {}", tables.size(), tb::kInterruptTables));
  }

  // Every table's definitions in the record's order (table, strategy, interrupt), each found by its names.
  const size_t strategies = record.strategyNames.size(), interrupts = record.interruptNames.size();
  record.definitions.resize(tables.size() * strategies * interrupts);
  std::vector<std::string> missing;
  size_t missingCount = 0;
  const auto lacks = [&](std::string what) {
    if (missing.size() < kMissingListed) {
      missing.push_back(std::move(what));
    }
    ++missingCount;
  };
  for (size_t t = 0; t < tables.size(); ++t) {
    const nlohmann::json& table = tables[t];
    const auto name = table.is_object() ? table.find("table") : table.end();
    if (!table.is_object() || name == table.end() || !name->is_string() || name->get_ref<const std::string&>().empty()) {
      return refuse(std::format("tables[{}] has no \"table\" name", t));
    }
    const std::string& tableName = name->get_ref<const std::string&>();
    if (!tableIndex.emplace(tableName, static_cast<uint32_t>(t)).second) {
      return refuse(std::format("the table \"{}\" is given twice", tableName));
    }
    record.tableNames.push_back(tableName);
    const auto rows = table.find("strategies");
    if (rows == table.end() || !rows->is_object()) {
      return refuse(std::format("the table \"{}\" has no \"strategies\"", tableName));
    }
    for (size_t s = 0; s < strategies; ++s) {
      const std::string& strategyName = record.strategyNames[s];
      const auto row = rows->find(strategyName);
      if (row == rows->end() || !row->is_object()) {
        lacks(std::format("{} {}", tableName, strategyName));
        continue;
      }
      for (size_t i = 0; i < interrupts; ++i) {
        const std::string& interruptName = record.interruptNames[i];
        const std::string where = std::format("{} {} {}", tableName, strategyName, interruptName);
        const auto definition = row->find(interruptName);
        if (definition == row->end() || !definition->is_object()) {
          lacks(where);
          continue;
        }
        tb::tableInterruptMethodsDbDefinition_s& made = record.definitions[(t * strategies + s) * interrupts + i];
        const auto next = definition->find("defaultNextStrategy");
        const auto method = definition->find("handlerMethod");
        if (next == definition->end()) {
          lacks(where + " defaultNextStrategy");
        } else if (const auto found = next->is_string() ? strategyIndex.find(next->get_ref<const std::string&>()) : strategyIndex.end(); found != strategyIndex.end()) {
          made.defaultNextStrategy = found->second;
        } else if (error.empty()) {
          error = std::format("{} \"defaultNextStrategy\" is not one of the strategies", where);
        }
        if (method == definition->end()) {
          lacks(where + " handlerMethod");
        } else if (const uint32_t number = method->is_string() ? HandlerMethodOf(method->get_ref<const std::string&>()) : tb::kInterruptHandlerMethodCount; number < tb::kInterruptHandlerMethodCount) {
          made.handlerMethod = number;
        } else if (error.empty()) {
          error = std::format("{} \"handlerMethod\" is not a handler method", where);
        }
      }
    }
  }
  if (missingCount > 0) {
    std::string names;
    for (const std::string& item : missing) {
      names += std::format("{}{}", names.empty() ? "" : ", ", item);
    }
    if (missingCount > missing.size()) {
      names += std::format(" and {} more", missingCount - missing.size());
    }
    return refuse(std::format("lacks {}", names));
  }
  if (!error.empty()) {
    return refuse(error);
  }
  const uint32_t bytes = static_cast<uint32_t>(sizeof(record)) + records::BytesOf(record.definitions);
  if (!records::Give(std::move(record), bytes, out, problem)) {
    return false;
  }
  out.blocks = Blocks;
  return true;
}

}  // namespace

extern const Loader kLoaderInterruptmethods;
const Loader kLoaderInterruptmethods{
    .type = "interruptmethods",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
