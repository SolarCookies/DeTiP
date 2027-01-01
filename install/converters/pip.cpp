// The pip converter (docs/native_install.md 10.4, Pip): the 464 pip assets, aid_pip_<name>, each to one json file,
// content/pip/<name>.json. A pip is what a pinata character says in the pip scene (Pip, scene 114): a queue of items
// the scene shows one after another, text, a choice, a money reel, a cutscene or a movie
// (game/ui/ui_xui/ui_xui_ds/ui_xui_ds_pip_types.h, uiPipAsset_s; the readers are the pip scene and the alerts that take
// a pip's first text).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a run of items, each a
// type word (+0) and its size (+4), the next item starting at the size rounded up to 8 bytes, ended by an item of type
// 0. By type, the members the readers read (offsets from the item's start, text a 128 byte char array):
//
//   Movie (1), 136 bytes      movie (+8, the movie scene's name)
//   Text (2), 276 bytes       loc (+8), wildcard (+136), journalPage (+140), cue (+144), speaker (+272)
//   Choice (3), 412 bytes     loc (+8), buttonLoc (+136), kind (+264), focus (+268), stats (+272, three words), cue (+284)
//   Cutscene (4), 280 bytes   cutscene (+8, an aid), cue (+16), volume (+144, a float), overlay (+148), binoculars (+276)
//   Money (5), 404 bytes      loc (+8), labelLoc (+136), showFunds (+264), showTotal (+268), amount (+272), cue (+276)
//   End (0), 8 bytes          nothing
//
// The json keeps the items in order, one a line, each its type by name and its members by name (the end item is not
// written: the list ends where the items do):
//
//   {"asset": "aid_pip_pinata_confirmation_player_createnewprofile", "aid": "...", "items": [
//    {"type": "Choice", "loc": "aid_loctext_...", "buttonLoc": "aid_loctext_...", "kind": 0, "focus": 0, "stats": [0, 0, 0], "cue": ""}
//   ]}
//
// Refused: a type past Money, an item whose size is not its type's, an item past the asset's end, a byte no member
// holds that is not zero (the padding to the next item included), an asset whose items do not end in an end item at its
// last byte.

#include <format>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/converters/record_fields.h"

namespace detip::install {

namespace {

using fields::Field;
using fields::Json;
using fields::Scalar;

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"pip"};
constexpr std::string_view kFolder = "pip/";

constexpr uint32_t kHeadBytes = 8;  // the type and the size every item starts with
constexpr uint32_t kTextBytes = 128;

constexpr Field kMovie[] = {{"movie", Scalar::kText, 8, kTextBytes}};
constexpr Field kText[] = {{"loc", Scalar::kText, 8, kTextBytes}, {"wildcard", Scalar::kU32, 136}, {"journalPage", Scalar::kI32, 140}, {"cue", Scalar::kText, 144, kTextBytes}, {"speaker", Scalar::kU32, 272}};
constexpr Field kChoice[] = {{"loc", Scalar::kText, 8, kTextBytes}, {"buttonLoc", Scalar::kText, 136, kTextBytes}, {"kind", Scalar::kU32, 264}, {"focus", Scalar::kU32, 268}, {"stats", Scalar::kI32, 272}, {"stats", Scalar::kI32, 276}, {"stats", Scalar::kI32, 280}, {"cue", Scalar::kText, 284, kTextBytes}};
constexpr Field kCutscene[] = {{"cutscene", Scalar::kAid, 8}, {"cue", Scalar::kText, 16, kTextBytes}, {"volume", Scalar::kF32, 144}, {"overlay", Scalar::kText, 148, kTextBytes}, {"binoculars", Scalar::kU32, 276}};
constexpr Field kMoney[] = {{"loc", Scalar::kText, 8, kTextBytes}, {"labelLoc", Scalar::kText, 136, kTextBytes}, {"showFunds", Scalar::kU32, 264}, {"showTotal", Scalar::kU32, 268}, {"amount", Scalar::kI32, 272}, {"cue", Scalar::kText, 276, kTextBytes}};

// An item type: its name in the json, its size and its members. Indexed by the type word.
struct ItemType {
  std::string_view name;
  uint32_t bytes;
  std::span<const Field> fields;
};
constexpr ItemType kItemTypes[] = {
    {"End", kHeadBytes, {}},
    {"Movie", 136, kMovie},
    {"Text", 276, kText},
    {"Choice", 412, kChoice},
    {"Cutscene", 280, kCutscene},
    {"Money", 404, kMoney},
};
constexpr uint32_t kEndType = 0;

constexpr uint32_t Aligned(uint32_t bytes) { return (bytes + 7) & ~7u; }

// One item's members into object, by name in the order of its fields; fields of the same name (the choice's three
// stats) become one list.
bool WriteItem(const ItemType& type, std::span<const uint8_t> item, const AidNames& aids, Json& object, std::string* why) {
  object["type"] = type.name;
  for (const Field& field : type.fields) {
    Json value;
    if (!fields::FieldJson(field, item, aids, value, why)) return false;
    const std::string name(field.name);
    if (field.name == "stats") {
      object[name].push_back(std::move(value));
    } else {
      object[name] = std::move(value);
    }
  }
  return true;
}

std::string PipFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({PipFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = PipFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a pip caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<Json> items;
  nlohmann::json counts = nlohmann::json::object();
  size_t at = 0;
  for (;;) {
    if (at + kHeadBytes > data.size()) return fail(std::format("its item at +{} runs past its {} bytes", at, data.size()));
    const uint32_t typeWord = LoadBigU32(data.data() + at);
    const uint32_t size = LoadBigU32(data.data() + at + 4);
    if (typeWord >= std::size(kItemTypes)) return fail(std::format("its item at +{} is of type {}, past Money", at, typeWord));
    const ItemType& type = kItemTypes[typeWord];
    if (size != type.bytes) return fail(std::format("its {} item at +{} is {} bytes, not {}", type.name, at, size, type.bytes));
    const size_t room = typeWord == kEndType ? size : Aligned(size);
    if (at + room > data.size()) return fail(std::format("its {} item at +{} runs past its {} bytes", type.name, at, data.size()));
    const std::span<const uint8_t> item = data.subspan(at, room);
    std::string why;
    if (!fields::RestZero(type.fields, item, kHeadBytes, &why)) return fail(std::format("its {} item at +{}: {}", type.name, at, why));
    if (typeWord == kEndType) {
      if (at + room != data.size()) return fail(std::format("its end item at +{} is not at its end ({} bytes)", at, data.size()));
      break;
    }
    Json object = Json::object();
    if (!WriteItem(type, item, work.aid_names, object, &why)) return fail(std::format("its {} item at +{}: {}", type.name, at, why));
    items.push_back(std::move(object));
    const std::string name(type.name);
    counts[name] = counts.value(name, uint64_t(0)) + 1;
    at += room;
  }

  file.bytes = fields::Document(work.owner, Json::object(), {{"items", items}});
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"items", items.size()}, {"types", counts}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "items"}; }

std::vector<std::string> Row(const nlohmann::json& facts) { return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("items", 0))}; }

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t items = 0;
  std::string byType;
  for (const ItemType& type : kItemTypes) {
    if (type.fields.empty()) continue;
    const std::string name(type.name);
    uint64_t count = 0;
    for (const OutputRecord* record : outputs) {
      const auto types = record->facts.find("types");
      if (types != record->facts.end()) count += types->value(name, uint64_t(0));
    }
    items += count;
    byType += std::format("{}{} {}", byType.empty() ? "" : ", ", type.name, count);
  }
  summary.lines.push_back(std::format("Pips: {} assets, {} items ({})", outputs.size(), items, byType));
}

}  // namespace

extern const Converter kPipConverter;
const Converter kPipConverter{
    .name = "pip",
    .option = "pips",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"pip.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
