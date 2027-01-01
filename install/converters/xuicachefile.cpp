// The xuicachefile converter (docs/native_install.md 2.4, data): each XUI package's dependency list, the 103 assets
// aid_xuicachefile_<package>depends (and aid_xuicachefile_common_shared, an empty one), to one json file,
// content/xuicachefile/<name>.json. When the UI caches a package, meCacheFiles (game/ui/ui_xui/ui_xui_packagemanager.cpp)
// opens its list and caches every file it names beside it: the textures its scenes draw and the other assets they read
// (the texts of their strings).
//
// Each list is the only asset of a plain caff: one .data section, no relocations, big endian. It is a chain of 16 byte
// entries:
//
//   +0x00 i32   the file's type: 1 a texture (kXuiPackageFileTexture), 2 any other asset (kXuiPackageFileAsset)
//   +0x04 u32   the bytes from this entry to the next, 16 in every list
//   +0x08 aid   the file's asset id, eight bytes
//
// and an 8 byte end record, type 0 and 8 bytes. That shape is all the json keeps (the converter refuses a list that is
// not exactly it): the files in order, which the loader (assets/loaders/xuicachefile.cpp) gives the game as its
// native record, uiXuiCacheFileList_s (game/ui/ui_xui/ui_xui_managers_types.h):
//
//   {"asset": "aid_xuicachefile_pinata_skinsdepends", "aid": "5dfb63cea1f1c8a4",
//    "files": [{"type": "texture", "file": "aid_texture_pinata_..."}, {"type": "asset", "file": "aid_loctext_pinata_..."}]}
//
// A file is written as its asset's name (the texts' names too, which index.csv knows from the texts converter's type
// number), or as 16 hex digits when no asset of the index has its aid; a type other than 1 and 2 as its number.

#include <format>
#include <string>
#include <utility>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"xuicachefile"};
constexpr std::string_view kFolder = "xuicachefile/";

// The records (uiXuiCacheFileEntry_s and the end record).
constexpr uint32_t kEntryBytes = 16;
constexpr uint32_t kEndBytes = 8;
constexpr uint32_t kEntryType = 0, kEntryNext = 4, kEntryAid = 8;
constexpr int32_t kTypeEnd = 0, kTypeTexture = 1, kTypeAsset = 2;

// The type names of the json, by the type's number.
constexpr std::pair<int32_t, std::string_view> kTypeNames[] = {{kTypeTexture, "texture"}, {kTypeAsset, "asset"}};

nlohmann::json TypeValue(int32_t type) {
  for (const auto& [number, name] : kTypeNames) {
    if (number == type) return std::string(name);
  }
  return type;
}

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
  if (work.caff.assets.size() != 1) return fail(std::format("an xuicachefile caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();

  // The entries up to the end record, which must close the asset.
  nlohmann::json list = nlohmann::json::array();
  uint32_t textures = 0, others = 0, unnamed = 0;
  size_t at = 0;
  while (true) {
    if (data.size() - at < kEndBytes) return fail(std::format("the list ends at +0x{:X} without its end record", at));
    const int32_t type = int32_t(LoadBigU32(data.data() + at + kEntryType));
    const uint32_t next = LoadBigU32(data.data() + at + kEntryNext);
    if (type == kTypeEnd) {
      if (next != kEndBytes || at + kEndBytes != data.size()) return fail(std::format("its end record at +0x{:X} says {} bytes and {} follow it; a list ends in an 8 byte end record", at, next, data.size() - at - kEndBytes));
      break;
    }
    if (next != kEntryBytes || data.size() - at < kEntryBytes) return fail(std::format("its entry at +0x{:X} is {} bytes long, not {}", at, next, kEntryBytes));
    const uint64_t aid = (uint64_t(LoadBigU32(data.data() + at + kEntryAid)) << 32) | LoadBigU32(data.data() + at + kEntryAid + 4);
    const auto name = work.aid_names.find(aid);
    if (name == work.aid_names.end()) ++unnamed;
    (type == kTypeTexture ? textures : others) += 1;
    list.push_back({{"type", TypeValue(type)}, {"file", name != work.aid_names.end() ? name->second : AidText(aid)}});
    at += kEntryBytes;
  }

  // The head, then a file a line.
  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"files\": [", nlohmann::json(work.owner.name).dump(), nlohmann::json(work.owner.aid).dump());
  for (size_t i = 0; i < list.size(); ++i) text += std::format("{}\n  {}", i == 0 ? "" : ",", list[i].dump());
  text += list.empty() ? "]\n}\n" : "\n ]\n}\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"textures", textures}, {"assets", others}, {"unnamed", unnamed}};
  files.push_back(std::move(file));
}

// The lists' files by type, and how many name an aid no asset of the index has.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t textures = 0, others = 0, unnamed = 0;
  for (const OutputRecord* record : outputs) {
    textures += record->facts.value("textures", 0u);
    others += record->facts.value("assets", 0u);
    unnamed += record->facts.value("unnamed", 0u);
  }
  summary.lines.push_back(std::format("XUI cache files: {} lists naming {} textures and {} other assets ({} by an aid no asset of the index has)", outputs.size(), textures, others, unnamed));
}

}  // namespace

extern const Converter kXuiCacheFileConverter;
const Converter kXuiCacheFileConverter{
    .name = "xuicachefile",
    .option = "xuicachefiles",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .summarise = Summarise,
};

}  // namespace detip::install
