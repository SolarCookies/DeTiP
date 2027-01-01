// The uimenuitems converter (docs/native_install.md 2.4, data): the 11 UI menu items assets, aid_uimenuitems_<name>,
// each to one json file, content/uimenuitems/<name>.json. Eight are the shops' lists of what they sell
// (shop_generalstore, shop_hunter, ...; read by uiGameShopUnlockablesManagerInstCreateUnlockedList), three the avatar
// info screen's tabs (avatarinfo_animal, _helper, _plant; read by AvatarInfo::_MeUpdateInterfaceWithItems).
//
// Each is the only asset of a plain caff: one .data section, no relocations, big endian. It is a script of items, each
// the head every dbUIMenuItem_<kind>_Structure_s of the beta PDB starts with (sizeOf, then common.itemEnum, a
// dbUIMenuItem_* value) and its kind's members, the next item at sizeOf rounded up to 8, ended by a Null item of 8
// bytes. The retail kinds and their members (the beta PDB's names; the retail data keeps tags as numbers and textures
// as aids where the beta kept names):
//
//   PinataShopItem (2), PinataShopIgnoreItem (3)   12 bytes   +8 tagDb, the tag
//   PinataShopClass (4)                            12 bytes   +8 tagClass
//   PinataTinkerTicket (8), PinataHunterService (9) 12 bytes  +8 type
//   PinataHunterCollect (10)                       8 bytes
//   PinataAvatarInfoTab (11)                       56 bytes   +8 type, +12 four zero bytes, +16 texture (an aid),
//                                                             +24 loctextEntry (32 bytes, NUL ended)
//   12 (retail only, no beta name)                 12 bytes   +8 the obstacle removal: PinataShopObstacle, obstacle
//   13 (retail only, no beta name)                 16 bytes   +8 a tag group's aid: PinataShopTagGroup, tagGroup
//
// The two retail kinds take the names of what the shops do with them (game/ui/ui_game/ui_game_shop_types.h). The json
// keeps the items in order, each its kind's name and its members:
//
//   {"asset": "aid_uimenuitems_pinata_game_shop_inn", "aid": "5110d33e252f2ed0", "items": [
//    {"itemEnum": "PinataShopClass", "tagClass": 2},
//    {"itemEnum": "PinataShopObstacle", "obstacle": 3}
//   ]}
//
// An aid is written as its asset's name, or as 16 hex digits when no asset of the index has it. The converter refuses
// any other shape: a kind or size not listed, padding or unused bytes that are not zero, a Null item that is not the
// asset's last 8 bytes. The loader (assets/loaders/uimenuitems.cpp) fills db::dbUIMenuItems_s from it.

#include <cstring>
#include <format>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"uimenuitems"};
constexpr std::string_view kFolder = "uimenuitems/";

// The kinds the retail data holds: their dbUIMenuItem_e value, name, size and member.
enum class Member { None, TagDb, TagClass, Type, AvatarInfoTab, Obstacle, TagGroup };
struct Kind {
  int32_t value;
  std::string_view name;
  uint32_t size;
  Member member;
};
constexpr Kind kKinds[] = {
    {2, "PinataShopItem", 12, Member::TagDb},
    {3, "PinataShopIgnoreItem", 12, Member::TagDb},
    {4, "PinataShopClass", 12, Member::TagClass},
    {8, "PinataTinkerTicket", 12, Member::Type},
    {9, "PinataHunterService", 12, Member::Type},
    {10, "PinataHunterCollect", 8, Member::None},
    {11, "PinataAvatarInfoTab", 56, Member::AvatarInfoTab},
    {12, "PinataShopObstacle", 12, Member::Obstacle},
    {13, "PinataShopTagGroup", 16, Member::TagGroup},
};
constexpr int32_t kNull = 0;
constexpr uint32_t kHeadBytes = 8;
constexpr uint32_t kLocTextBytes = 32;

std::string ItemsFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ItemsFile(owner), owner.name});
}

uint64_t BigU64(const uint8_t* p) { return uint64_t(LoadBigU32(p)) << 32 | LoadBigU32(p + 4); }

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ItemsFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("a uimenuitems caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  const auto aidName = [&](uint64_t aid) {
    const auto found = work.aid_names.find(aid);
    return found != work.aid_names.end() ? found->second : AidText(aid);
  };
  const auto zero = [&](size_t from, size_t to) {
    for (size_t i = from; i < to; ++i) {
      if (data[i] != 0) return false;
    }
    return true;
  };

  std::vector<std::string> items;
  std::map<std::string, uint32_t> kinds;
  for (size_t at = 0;;) {
    if (data.size() < at || data.size() - at < kHeadBytes) return fail(std::format("the script ends at +0x{:X} without its Null item", at));
    const uint32_t size = LoadBigU32(data.data() + at);
    const int32_t value = int32_t(LoadBigU32(data.data() + at + 4));
    if (value == kNull) {
      if (size != kHeadBytes || at + kHeadBytes != data.size()) return fail(std::format("its Null item at +0x{:X} says {} bytes and {} follow it; a script ends in an 8 byte Null item", at, size, data.size() - at - kHeadBytes));
      break;
    }
    const Kind* kind = nullptr;
    for (const Kind& candidate : kKinds) {
      if (candidate.value == value) kind = &candidate;
    }
    if (kind == nullptr) return fail(std::format("its item at +0x{:X} is of the kind {}, which no retail item has", at, value));
    const size_t next = at + ((size + 7u) & ~size_t(7));
    if (size != kind->size || data.size() < next) return fail(std::format("its {} item at +0x{:X} is {} bytes, not {}", kind->name, at, size, kind->size));
    if (!zero(at + size, next)) return fail(std::format("the padding after its item at +0x{:X} is not zero", at));
    const uint8_t* body = data.data() + at + kHeadBytes;
    nlohmann::ordered_json item = {{"itemEnum", kind->name}};
    switch (kind->member) {
      case Member::None: break;
      case Member::TagDb: item["tagDb"] = int32_t(LoadBigU32(body)); break;
      case Member::TagClass: item["tagClass"] = int32_t(LoadBigU32(body)); break;
      case Member::Type: item["type"] = int32_t(LoadBigU32(body)); break;
      case Member::Obstacle: item["obstacle"] = int32_t(LoadBigU32(body)); break;
      case Member::TagGroup: item["tagGroup"] = aidName(BigU64(body)); break;
      case Member::AvatarInfoTab: {
        if (!zero(at + 12, at + 16)) return fail(std::format("its PinataAvatarInfoTab item at +0x{:X} has bytes at +12 that are not zero", at));
        const char* text = reinterpret_cast<const char*>(body + 16);
        const size_t length = strnlen(text, kLocTextBytes);
        if (length == kLocTextBytes || !zero(at + 24 + length, at + 24 + kLocTextBytes)) return fail(std::format("its PinataAvatarInfoTab item at +0x{:X} has a loctextEntry without its end or bytes after it", at));
        item["type"] = int32_t(LoadBigU32(body));
        item["texture"] = aidName(BigU64(body + 8));
        item["loctextEntry"] = std::string(text, length);
        break;
      }
    }
    ++kinds[std::string(kind->name)];
    items.push_back(item.dump());
    at = next;
  }

  std::string text = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"items\": [", nlohmann::json(work.owner.name).dump(), nlohmann::json(work.owner.aid).dump());
  for (size_t i = 0; i < items.size(); ++i) text += std::format("{}\n  {}", i == 0 ? "" : ",", items[i]);
  text += items.empty() ? "]\n}\n" : "\n ]\n}\n";
  file.bytes.assign(text.begin(), text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"items", items.size()}, {"kinds", kinds}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "items"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("items", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  std::map<std::string, uint64_t> kinds;
  uint64_t items = 0;
  for (const OutputRecord* record : outputs) {
    items += record->facts.value("items", 0u);
    if (record->facts.contains("kinds")) {
      for (const auto& [name, count] : record->facts["kinds"].items()) kinds[name] += count.get<uint64_t>();
    }
  }
  std::string byKind;
  for (const auto& [name, count] : kinds) byKind += std::format("{}{} {}", byKind.empty() ? "" : ", ", count, name);
  summary.lines.push_back(std::format("UI menu items: {} assets, {} items ({})", outputs.size(), items, byKind));
}

}  // namespace

extern const Converter kUIMenuItemsConverter;
const Converter kUIMenuItemsConverter{
    .name = "uimenuitems",
    .option = "uimenuitems",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"uimenuitems.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
