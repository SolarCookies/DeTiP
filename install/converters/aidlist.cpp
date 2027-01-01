// The aidlist converter (docs/native_install.md 2.4, data): the game's lists of assets, the 14 assets of type aidlist,
// each to one csv file, content/aidlist/<name>.csv. A list names other assets the game picks from or looks up in: the
// pips the UI keeps as known (aid_aidlist_pinata_pip_cutscenepips and cannoncutscenepips, uiSystemPinata_meOnInit),
// the photo upload pips (supportPinataPhoto_meGetPipsAsset), the character lines' lists of pips (PickFromList in
// game/game_event/game_event_send.cpp), and a few test and UI lists.
//
// Each list is the only asset of a plain caff: one .data section, no relocations, no pools. It is a run of 8 byte
// aids, big endian, ended by a zero aid; the empty list is that zero aid alone. The readers walk it in place
// (assetListGetNextAid, game/asset/asset_list.cpp, and their own loops), comparing each aid's eight bytes and stopping
// at the zero one. The csv is the block a row per aid, in order:
//
//   asset,aid,entry,item
//   aid_aidlist_pinata_pip_misc_newvisitor,1c430c6f60b49152,0,aid_pip_pinata_misc_newvisitor
//   aid_aidlist_pinata_pip_misc_newvisitor,1c430c6f60b49152,1,
//
// Every row starts with the list's own name and aid (2.4); the entry numbers the rows for people, the loader does not
// need it; the item is the listed asset's name, 16 hex digits when no asset of the index has its aid (the test list of
// all markers names markers this build does not ship), or empty for the zero aid that ends the list. The end is a row
// of its own because one list has none: aid_aidlist_pinata_pip_animalill_reason is 13 aids and nothing after them in
// the pack (no asset's data and no code of stage 1 or the native program names it, so no reader is known to walk off
// its end). A list may name an asset twice; it keeps both. The loader (assets/loaders/aidlist.cpp) gives the
// rows to the game as its native record, the items up to the end; tests/aidlist_check.cpp checks them for every asset.

#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/csv.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"aidlist"};
constexpr std::string_view kFolder = "aidlist/";
constexpr uint32_t kAidBytes = 8;

std::string ListFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".csv"; }

// One csv line, its fields quoted where they need it.
void Line(std::string& text, const std::vector<std::string>& fields) {
  for (size_t i = 0; i < fields.size(); ++i) {
    if (i) text += ',';
    text += CsvField(fields[i]);
  }
  text += "\r\n";
}

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ListFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ListFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an aidlist caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  if (data.size() % kAidBytes != 0) return fail(std::format("the list is {} bytes, not a whole number of 8 byte aids", data.size()));

  // A row per aid, the zero one as an empty item. The items are the aids before the first zero one, as the readers see
  // them; a list whose last aid is not zero has no end.
  const auto aidAt = [&](size_t at) { return (uint64_t(LoadBigU32(data.data() + at)) << 32) | LoadBigU32(data.data() + at + 4); };
  std::string text = "\xEF\xBB\xBF";
  Line(text, {"asset", "aid", "entry", "item"});
  uint32_t items = 0, unnamed = 0;
  bool ended = false;
  for (size_t entry = 0; entry < data.size() / kAidBytes; ++entry) {
    const uint64_t aid = aidAt(entry * kAidBytes);
    std::string item;
    if (aid == 0) {
      ended = true;
    } else {
      const auto name = work.aid_names.find(aid);
      if (name == work.aid_names.end()) ++unnamed;
      item = name != work.aid_names.end() ? name->second : AidText(aid);
      if (!ended) ++items;
    }
    Line(text, {work.owner.name, work.owner.aid, std::to_string(entry), item});
  }
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"items", items}, {"unnamed", unnamed}, {"ended", ended}};
  files.push_back(std::move(file));
}

// The lists' items, how many name an aid no asset of the index has, and the lists with no end.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t items = 0, unnamed = 0, unended = 0;
  for (const OutputRecord* record : outputs) {
    items += record->facts.value("items", 0u);
    unnamed += record->facts.value("unnamed", 0u);
    unended += record->facts.value("ended", true) ? 0 : 1;
  }
  summary.lines.push_back(std::format("Aid lists: {} lists naming {} assets ({} by an aid no asset of the index has), {} without a zero aid at their end", outputs.size(), items, unnamed, unended));
}

}  // namespace

extern const Converter kAidListConverter;
const Converter kAidListConverter{
    .name = "aidlist",
    .option = "aidlists",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .summarise = Summarise,
};

}  // namespace detip::install
