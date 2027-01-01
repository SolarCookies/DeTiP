// The interruptmethods converter (docs/native_install.md 2.4 and 10.4): the interrupt method tables, the one asset of
// type interruptmethods (aid_interruptmethods_pinata_default), to content/interruptmethods/<name>.json. For each table
// (the default animals' and the special characters' own), each strategy and each interrupt, it says what the strategy
// does when the interrupt comes (the handler method) and the strategy it leads to. The table module opens it as
// "interruptmethodtable" (tableInterruptMethodsInit) and unpacks it into the rows the animals' strategies look up.
//
// The asset is the only one of a plain caff, one .data section with no relocations, big endian (the beta PDB's
// tableInterruptMethodsDbHeader_s and what follows it):
//
//   +0   i16 numberOfTables, numberOfStrategies, numberOfInterrupts, numberOfHandlerMethods
//   +8   i16 stringTableSize
//   +10  the names, each ended by a zero byte: the tables', the strategies', the interrupts', the handler methods'
//        (stringTableSize bytes in all)
//   then, from the next even offset, a definition for each interrupt of each strategy of each table, in that order:
//        i16 defaultNextStrategy (an index of the strategies), i16 handlerMethod (an index of the handler methods)
//   and zero bytes to the asset's end (2 in the retail asset).
//
// The game reads it as its native record (table::tableInterruptMethodsDb_s, game/table/table_types.h), which the
// interruptmethods loader (assets/loaders/interruptmethods.cpp) fills by name. So the json gives the strategies
// and interrupts in order (their order makes the strategy ids and the interrupt indices), and each table by its name
// with its definitions by strategy and interrupt name, each naming the strategy it leads to and its handler method:
//
//   {"asset": "aid_interruptmethods_pinata_default", "aid": "...",
//    "strategies": ["AnimalHit", "ApproachGarden", ...],
//    "interrupts": ["Squashed", "Angered", ...],
//    "tables": [
//     {"table": "Main", "strategies": {
//       "AnimalHit": {
//        "Squashed": {"defaultNextStrategy": "AnimalHit", "handlerMethod": "DefaultImmediate"}, ...}, ...}}, ...]}
//
// The handler methods are the game's (the beta's entityStrategyPinataAnimalInterruptHandlerMethod_e, the record's
// kInterruptHandlerMethodNames): the asset must list exactly those, in their order, so the json does not repeat them.
// The converter refuses an asset whose names do not fill the name table exactly, whose names repeat in a list, whose
// definition names a strategy or a handler method past its list, or whose bytes after the definitions are not zero,
// so the json holds the whole asset. One definition a line keeps the file easy to read and to change.

#include <array>
#include <format>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/caff.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

using Json = nlohmann::ordered_json;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"interruptmethods"};
constexpr std::string_view kFolder = "interruptmethods/";

constexpr size_t kHeaderBytes = 10;

// The handler methods by name in their numbers' order, as the native record's kInterruptHandlerMethodNames.
constexpr std::string_view kHandlerMethodNames[] = {
    "NONE", "DefaultWhenGoalsEmpty", "DefaultAfterCurrent", "DefaultImmediate", "HandledByCurrent", "Ignored", "SelectorImmediate", "SelectorWhenGoalsEmpty", "UnderDevelopment", "NoInterrupts",
};
constexpr size_t kHandlerMethodCount = std::size(kHandlerMethodNames);

// The asset read: its name lists and its definitions (by table, strategy and interrupt), or why it was refused.
struct Tables {
  std::vector<std::string> tables, strategies, interrupts, handlers;
  std::vector<std::array<uint32_t, 2>> definitions;  // defaultNextStrategy, handlerMethod
  std::string problem;
};

Tables ReadTables(std::span<const uint8_t> data) {
  Tables read;
  if (data.size() < kHeaderBytes) {
    read.problem = std::format("the asset is {} bytes, shorter than its header", data.size());
    return read;
  }
  const auto count = [&](size_t at) { return static_cast<int16_t>(LoadBigU16(data.data() + at)); };
  const int32_t tableCount = count(0), strategyCount = count(2), interruptCount = count(4), handlerCount = count(6), namesSize = count(8);
  if (tableCount <= 0 || strategyCount <= 0 || interruptCount <= 0 || handlerCount <= 0 || namesSize < 0) {
    read.problem = std::format("the header's counts are {} tables, {} strategies, {} interrupts, {} handler methods and {} bytes of names", tableCount, strategyCount, interruptCount, handlerCount, namesSize);
    return read;
  }
  if (kHeaderBytes + namesSize > data.size()) {
    read.problem = std::format("the names ({} bytes) run past the asset's end", namesSize);
    return read;
  }

  // The names, one after the other, each ended by a zero byte, filling the name table exactly.
  const std::pair<std::vector<std::string>*, int32_t> lists[] = {{&read.tables, tableCount}, {&read.strategies, strategyCount}, {&read.interrupts, interruptCount}, {&read.handlers, handlerCount}};
  const char* const names = reinterpret_cast<const char*>(data.data() + kHeaderBytes);
  size_t at = 0;
  for (const auto& [list, wanted] : lists) {
    std::set<std::string_view> seen;
    for (int32_t i = 0; i < wanted; ++i) {
      const std::string_view rest(names + at, namesSize - at);
      const size_t end = rest.find('\0');
      if (end == std::string_view::npos) {
        read.problem = std::format("the name table ends inside its names (at +{} of {} bytes)", at, namesSize);
        return read;
      }
      const std::string_view name = rest.substr(0, end);
      if (name.empty() || !seen.insert(name).second) {
        read.problem = std::format("the name at +{} of the name table is {}", at, name.empty() ? "empty" : std::format("\"{}\" again", name));
        return read;
      }
      list->emplace_back(name);
      at += end + 1;
    }
  }
  if (at != static_cast<size_t>(namesSize)) {
    read.problem = std::format("the names end at +{} of the name table, which is {} bytes", at, namesSize);
    return read;
  }
  if (read.handlers.size() != kHandlerMethodCount) {
    read.problem = std::format("the asset lists {} handler methods, the game {}", read.handlers.size(), kHandlerMethodCount);
    return read;
  }
  for (size_t m = 0; m < kHandlerMethodCount; ++m) {
    if (read.handlers[m] != kHandlerMethodNames[m]) {
      read.problem = std::format("handler method {} is \"{}\", the game's \"{}\"", m, read.handlers[m], kHandlerMethodNames[m]);
      return read;
    }
  }

  // The definitions, from the next even offset.
  size_t from = kHeaderBytes + namesSize;
  from += from & 1;
  const size_t definitionCount = size_t(tableCount) * strategyCount * interruptCount;
  if (from + 4 * definitionCount > data.size()) {
    read.problem = std::format("the {} definitions run past the asset's end", definitionCount);
    return read;
  }
  read.definitions.reserve(definitionCount);
  for (size_t d = 0; d < definitionCount; ++d) {
    const uint8_t* const p = data.data() + from + 4 * d;
    const int16_t next = static_cast<int16_t>(LoadBigU16(p)), method = static_cast<int16_t>(LoadBigU16(p + 2));
    if (next < 0 || next >= strategyCount || method < 0 || method >= handlerCount) {
      const size_t perTable = size_t(strategyCount) * interruptCount;
      read.problem = std::format("the definition of table {}, strategy {}, interrupt {} leads to strategy {} with handler method {}", read.tables[d / perTable], read.strategies[d % perTable / interruptCount], read.interrupts[d % interruptCount], next, method);
      return read;
    }
    read.definitions.push_back({static_cast<uint32_t>(next), static_cast<uint32_t>(method)});
  }
  for (size_t i = from + 4 * definitionCount; i < data.size(); ++i) {
    if (data[i] != 0) {
      read.problem = std::format("the byte at +0x{:X}, after the definitions, is not zero", i);
      return read;
    }
  }
  return read;
}

// The json text: the lists one name a line, each definition on a line of its own.
std::string JsonText(const CaffOwner& owner, const Tables& read) {
  const auto quote = [](std::string_view text) { return Json(std::string(text)).dump(); };
  const auto list = [&](std::string_view key, const std::vector<std::string>& names) {
    std::string text = std::format(" {}: [\n", quote(key));
    for (size_t i = 0; i < names.size(); ++i) text += std::format("  {}{}\n", quote(names[i]), i + 1 < names.size() ? "," : "");
    return text + " ],\n";
  };
  std::string text = "{\n";
  text += std::format(" \"asset\": {},\n \"aid\": {},\n", quote(owner.name), quote(owner.aid));
  text += list("strategies", read.strategies);
  text += list("interrupts", read.interrupts);
  text += " \"tables\": [\n";
  const size_t strategies = read.strategies.size(), interrupts = read.interrupts.size();
  for (size_t t = 0; t < read.tables.size(); ++t) {
    text += std::format("  {{\n   \"table\": {},\n   \"strategies\": {{\n", quote(read.tables[t]));
    for (size_t s = 0; s < strategies; ++s) {
      text += std::format("    {}: {{\n", quote(read.strategies[s]));
      for (size_t i = 0; i < interrupts; ++i) {
        const auto& [next, method] = read.definitions[(t * strategies + s) * interrupts + i];
        text += std::format("     {}: {{\"defaultNextStrategy\": {}, \"handlerMethod\": {}}}{}\n", quote(read.interrupts[i]), quote(read.strategies[next]), quote(kHandlerMethodNames[method]), i + 1 < interrupts ? "," : "");
      }
      text += std::format("    }}{}\n", s + 1 < strategies ? "," : "");
    }
    text += std::format("   }}\n  }}{}\n", t + 1 < read.tables.size() ? "," : "");
  }
  return text + " ]\n}\n";
}

std::string TablesFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({TablesFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = TablesFile(work.owner);
  file.asset = work.owner.name;
  if (work.caff.assets.size() != 1) {
    file.problem = std::format("an interrupt methods caff holds {} assets, not one", work.caff.assets.size());
    files.push_back(std::move(file));
    return;
  }
  const AssetReader reader(work.caff, 0);
  const std::span<const uint8_t> data = reader.data();
  Tables read = ReadTables(data);
  if (!read.problem.empty()) {
    file.problem = std::move(read.problem);
    files.push_back(std::move(file));
    return;
  }
  const std::string text = JsonText(work.owner, read);
  file.bytes.assign(text.begin(), text.end());
  Json methods = Json::object();
  std::map<uint32_t, uint64_t> byMethod;
  for (const auto& definition : read.definitions) ++byMethod[definition[1]];
  for (const auto& [method, n] : byMethod) methods[std::string(kHandlerMethodNames[method])] = n;
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"tables", read.tables.size()}, {"strategies", read.strategies.size()}, {"interrupts", read.interrupts.size()}, {"definitions", read.definitions.size()}, {"methods", std::move(methods)}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "tables", "strategies", "interrupts", "definitions"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  const auto number = [&](const char* key) { return std::to_string(facts.value(key, 0)); };
  return {facts.value("asset", ""), facts.value("aid", ""), number("size"), number("tables"), number("strategies"), number("interrupts"), number("definitions")};
}

// The tables, their definitions and how many of each handler method.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> methods;
  uint64_t tables = 0, definitions = 0;
  for (const OutputRecord* record : outputs) {
    tables += record->facts.value("tables", 0);
    definitions += record->facts.value("definitions", 0);
    if (const auto found = record->facts.find("methods"); found != record->facts.end() && found->is_object()) {
      for (const auto& [name, count] : found->items()) methods[name] += count.get<uint64_t>();
    }
  }
  summary.lines.push_back(std::format("Interrupt methods: {} assets, {} tables, {} definitions", outputs.size(), tables, definitions));
  summary.notes_title = "handler methods (definitions)";
  for (const auto& [name, count] : methods) summary.notes.push_back(std::format("{}: {}", name, count));
}

}  // namespace

extern const Converter kInterruptMethodsConverter;
const Converter kInterruptMethodsConverter{
    .name = "interruptmethods",
    .option = "interruptmethods",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"interruptmethods.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
