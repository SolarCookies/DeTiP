// The xuiloadlist converter (docs/native_install.md 2.4, data): the 7 XUI load lists, aid_xuiloadlist_<name>, each to
// one json file, content/xuiloadlist/<name>.json. A load list names the XUI packages and scenes loaded together for a
// part of the game (the front end, the garden, the credits, mating); the retail game's code reads none of them (no
// reader of the type in stage 1), so they are installed for the record and for tools.
//
// Each list is the only asset of a plain caff: one .data section, no relocations, big endian. It is a chain of
// entries, each the beta PDB's uiXuiLoadListEntry_Common_Structure_s head (entry.type, a uiXuiLoadListEntry_e, and
// sizeOf, the bytes to the next entry) and its type's name, a 256 byte NUL ended string:
//
//   uiXuiLoadListEntry_CacheFile (3)   uiXuiLoadListEntry_CacheFile_Structure_s, package (XuiPackageDb_s), 264 bytes
//   uiXuiLoadListEntry_Scene (2)       uiXuiLoadListEntry_Scene_Structure_s, scene (XuiSceneDb_s), 264 bytes
//
// and an 8 byte end entry, uiXuiLoadListEntry_Null (0). The json keeps the entries in order by the PDB's names:
//
//   {"asset": "aid_xuiloadlist_pinata_frontend", "aid": "65f34c35a82379d4", "entries": [
//    {"type": "CacheFile", "package": "XuiPackage_Pinata_Frontend"},
//    {"type": "Scene", "scene": "XuiScene_Pinata_Frontend_Titlescreen"}
//   ]}
//
// The converter refuses a list of any other shape: an entry of another type (uiXuiLoadListEntry_Skin, 1, has no layout
// in the PDB and no list holds one), another size, a name that fills its 256 bytes or bytes after a name's end that
// are not zero, an end entry that is not the asset's last 8 bytes.

#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"xuiloadlist"};
constexpr std::string_view kFolder = "xuiloadlist/";

// uiXuiLoadListEntry_e and the entries' layout.
constexpr int32_t kEntryNull = 0, kEntryScene = 2, kEntryCacheFile = 3;
constexpr uint32_t kEntryBytes = 264;  // the head and a 256 byte name
constexpr uint32_t kEndBytes = 8;
constexpr uint32_t kNameAt = 8, kNameBytes = 256;

std::string ListFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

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
  if (work.caff.assets.size() != 1) return fail(std::format("an xuiloadlist caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  std::vector<std::string> entries;
  uint32_t packages = 0, scenes = 0;
  for (size_t at = 0;;) {
    if (data.size() - at < kEndBytes) return fail(std::format("the list ends at +0x{:X} without its end entry", at));
    const int32_t type = int32_t(LoadBigU32(data.data() + at));
    const uint32_t size = LoadBigU32(data.data() + at + 4);
    if (type == kEntryNull) {
      if (size != kEndBytes || at + kEndBytes != data.size()) return fail(std::format("its end entry at +0x{:X} says {} bytes and {} follow it; a list ends in an 8 byte end entry", at, size, data.size() - at - kEndBytes));
      break;
    }
    if (type != kEntryScene && type != kEntryCacheFile) return fail(std::format("its entry at +0x{:X} is of type {}, not a Scene (2) or CacheFile (3)", at, type));
    if (size != kEntryBytes || data.size() - at < kEntryBytes) return fail(std::format("its entry at +0x{:X} is {} bytes long, not {}", at, size, kEntryBytes));
    const std::span<const uint8_t> name = data.subspan(at + kNameAt, kNameBytes);
    size_t length = 0;
    while (length < kNameBytes && name[length] != 0) ++length;
    if (length == 0 || length == kNameBytes) return fail(std::format("its entry at +0x{:X} has an empty name or one without its end", at));
    for (size_t i = length; i < kNameBytes; ++i) {
      if (name[i] != 0) return fail(std::format("its entry at +0x{:X} has bytes after its name's end", at));
    }
    const std::string text(name.begin(), name.begin() + length);
    const bool package = type == kEntryCacheFile;
    (package ? packages : scenes) += 1;
    entries.push_back(nlohmann::ordered_json({{"type", package ? "CacheFile" : "Scene"}, {package ? "package" : "scene", text}}).dump());
    at += kEntryBytes;
  }

  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"entries\": [", nlohmann::json(work.owner.name).dump(), nlohmann::json(work.owner.aid).dump());
  for (size_t i = 0; i < entries.size(); ++i) text += std::format("{}\n  {}", i == 0 ? "" : ",", entries[i]);
  text += entries.empty() ? "]\n}\n" : "\n ]\n}\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"packages", packages}, {"scenes", scenes}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "packages", "scenes"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("packages", 0)), std::to_string(facts.value("scenes", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t packages = 0, scenes = 0;
  for (const OutputRecord* record : outputs) {
    packages += record->facts.value("packages", 0u);
    scenes += record->facts.value("scenes", 0u);
  }
  summary.lines.push_back(std::format("XUI load lists: {} lists naming {} packages and {} scenes", outputs.size(), packages, scenes));
}

}  // namespace

extern const Converter kXuiLoadListConverter;
const Converter kXuiLoadListConverter{
    .name = "xuiloadlist",
    .option = "xuiloadlists",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"xuiloadlist.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
