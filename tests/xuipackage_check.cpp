// xuipackage_check: the installed XUI packages, as the xuipackage loader gives them to the game (the native record
// ui::uiXuiPackageData_s, game/ui/ui_xui/ui_xui_managers_types.h), against what stage 1 reads from the game's own pack
// (docs/native_install.md 10, Adding an asset type; the converter is install/converters/xuipackage.cpp, the
// loader assets/loaders/xuipackage.cpp).
//
// Stage 1's meCachePackage read a package's .data whole (an XUIZ archive of .xur files), and XUI's binary loader
// decoded a file's object tree each time a scene or the skin was made from it. So for every xuipackage asset of the
// install's index.csv this reads the asset's caff from Beta/packed/debug_pack.bin (found through debug_hash.bin) with
// the installer's caff reader, lists the archive and decodes every file with the install's XUIB reader
// (install/xui/xui_reader.h, which follows XUI's loader to the last byte), loads content/xuipackage/<name>.json through
// the loader, and compares:
//
// * the files, in order, by name;
// * every node of every tree: its class, its children in order, and every property it sets by name, whether it is
//   indexed, and each value by its type (an integer or unsigned as the record's Integer) and value: words, the bits of
//   every float, the text, the vectors, nested objects, figures point by point;
// * every timeline: the named frames (name, frame, command, target) and the sub timelines (target, paths, and each
//   keyframe's frame, interpolation, ease and values).
//
// Usage: xuipackage_check <game folder holding Beta> <install content folder>. Exits 0 when everything matches, 1 when
// anything differs, 77 (skipped, for ctest) when the game folder or the install has no xuipackage assets.

#include <bit>
#include <cstdio>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "install/xui/xui_reader.h"
#include "tests/pack_reader.h"

namespace detip::native::assets {
extern const Loader kLoaderXuipackage;
}

namespace {

namespace fs = std::filesystem;
namespace native = detip::native;
namespace tests = detip::tests;
namespace xui = detip::install::xui;

using native::ui::uiXuiPackageNode_s;
using native::ui::uiXuiPackageProp_s;
using native::ui::uiXuiPackageValue_s;
using native::ui::uiXuiPackageValueType;

constexpr int kSkipped = 77;

// The record's value type of a pack value's XUI type.
uiXuiPackageValueType RecordType(uint8_t type) {
  switch (type) {
    case xui::kBool: return uiXuiPackageValueType::Bool;
    case xui::kInteger:
    case xui::kUnsigned: return uiXuiPackageValueType::Integer;
    case xui::kFloat: return uiXuiPackageValueType::Float;
    case xui::kString: return uiXuiPackageValueType::String;
    case xui::kColour: return uiXuiPackageValueType::Colour;
    case xui::kVector: return uiXuiPackageValueType::Vector;
    case xui::kQuaternion: return uiXuiPackageValueType::Quaternion;
    case xui::kObject: return uiXuiPackageValueType::Object;
    default: return uiXuiPackageValueType::Figure;
  }
}

std::string Narrow(const std::u16string& text) { return xui::Utf8(text); }

bool SameFloat(float a, float b) { return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b); }

// Compares a tree read from the pack with the record's, counting what it compared.
class Compare {
 public:
  Compare(tests::Failures& failures, const std::string& package) : failures_(failures), package_(package) {}

  uint64_t nodes = 0, values = 0, keys = 0;

  void Node(const xui::Node& pack, const uiXuiPackageNode_s& record, const std::string& parent) {
    ++nodes;
    std::string id = pack.className;
    for (const xui::Prop& prop : pack.props) {
      if (prop.name == "Id" && !prop.values.empty()) id = prop.values[0].text;
    }
    const std::string where = parent + "/" + id;
    if (Narrow(record.className) != pack.className) Fail(where, "class " + Narrow(record.className) + ", the pack's " + pack.className);
    Props(pack.props, record.props, where);
    if (pack.timeline.has_value() != record.hasTimeline) Fail(where, std::string("a timeline ") + (record.hasTimeline ? "the pack lacks" : "the record lacks"));
    if (pack.timeline && record.hasTimeline) Timeline(*pack.timeline, record.timeline, where);
    if (pack.children.size() != record.children.size()) {
      Fail(where, std::format("{} children, the pack's {}", record.children.size(), pack.children.size()));
      return;
    }
    for (size_t i = 0; i < pack.children.size(); ++i) Node(pack.children[i], record.children[i], where);
  }

 private:
  void Fail(const std::string& where, const std::string& what) { failures_.Fail("%s %s: %s", package_.c_str(), where.c_str(), what.c_str()); }

  void Value(const xui::Value& pack, const uiXuiPackageValue_s& record, const std::string& what) {
    ++values;
    if (record.type != RecordType(pack.type)) {
      Fail(what, std::format("of type {}, the pack's XUI type {}", int(record.type), pack.type));
      return;
    }
    bool same = true;
    switch (pack.type) {
      case xui::kBool:
      case xui::kInteger:
      case xui::kUnsigned:
      case xui::kColour: same = record.word == pack.word; break;
      case xui::kFloat: same = SameFloat(record.number, pack.number); break;
      case xui::kString: same = Narrow(record.text) == pack.text; break;
      case xui::kVector:
      case xui::kQuaternion:
        for (size_t i = 0; i < (pack.type == xui::kVector ? 3u : 4u); ++i) same = same && SameFloat(record.vector[i], pack.vector[i]);
        break;
      case xui::kObject: Props(pack.object, record.object, what); break;
      case xui::kCustom:
        same = SameFloat(record.figure.width, pack.figure.width) && SameFloat(record.figure.height, pack.figure.height) && record.figure.points.size() == pack.figure.points.size();
        for (size_t p = 0; same && p < pack.figure.points.size(); ++p) {
          for (size_t i = 0; i < 6; ++i) same = same && SameFloat(record.figure.points[p][i], pack.figure.points[p][i]);
        }
        break;
      default: break;
    }
    if (!same) Fail(what, "differs from the pack");
  }

  void Props(const std::vector<xui::Prop>& pack, const std::vector<uiXuiPackageProp_s>& record, const std::string& where) {
    if (pack.size() != record.size()) Fail(where, std::format("{} properties, the pack's {}", record.size(), pack.size()));
    for (const xui::Prop& prop : pack) {
      const uiXuiPackageProp_s* found = nullptr;
      for (const uiXuiPackageProp_s& candidate : record) {
        if (Narrow(candidate.name) == prop.name) found = &candidate;
      }
      const std::string what = where + " " + prop.name;
      if (found == nullptr) {
        Fail(what, "missing");
        continue;
      }
      if (found->indexed != prop.indexed || found->values.size() != prop.values.size()) {
        Fail(what, std::format("{} values ({}), the pack's {} ({})", found->values.size(), found->indexed ? "indexed" : "single", prop.values.size(), prop.indexed ? "indexed" : "single"));
        continue;
      }
      for (size_t i = 0; i < prop.values.size(); ++i) Value(prop.values[i], found->values[i], prop.indexed ? std::format("{}[{}]", what, i) : what);
    }
  }

  void Timeline(const xui::Timeline& pack, const native::ui::uiXuiPackageTimeline_s& record, const std::string& where) {
    if (pack.namedFrames.size() != record.namedFrames.size() || pack.subTimelines.size() != record.subTimelines.size()) {
      Fail(where, std::format("timeline of {} named frames and {} sub timelines, the pack's {} and {}", record.namedFrames.size(), record.subTimelines.size(), pack.namedFrames.size(), pack.subTimelines.size()));
      return;
    }
    for (size_t i = 0; i < pack.namedFrames.size(); ++i) {
      const xui::NamedFrame& a = pack.namedFrames[i];
      const native::ui::uiXuiPackageNamedFrame_s& b = record.namedFrames[i];
      if (Narrow(b.name) != a.name || b.frame != a.frame || b.command != a.command || Narrow(b.target) != a.target) Fail(where, std::format("named frame {} differs from the pack's ({} {} {} {})", i, a.name, a.frame, a.command, a.target));
    }
    for (size_t s = 0; s < pack.subTimelines.size(); ++s) {
      const xui::SubTimeline& a = pack.subTimelines[s];
      const native::ui::uiXuiPackageSubTimeline_s& b = record.subTimelines[s];
      const std::string what = std::format("{} sub timeline {} ({})", where, s, a.target);
      bool paths = Narrow(b.target) == a.target && b.props.size() == a.props.size();
      for (size_t p = 0; paths && p < a.props.size(); ++p) paths = Narrow(b.props[p]) == a.props[p];
      if (!paths || b.keys.size() != a.keys.size()) {
        Fail(what, "its target, paths or keyframe count differ from the pack's");
        continue;
      }
      for (size_t k = 0; k < a.keys.size(); ++k) {
        ++keys;
        const xui::KeyFrame& x = a.keys[k];
        const native::ui::uiXuiPackageKeyFrame_s& y = b.keys[k];
        if (y.frame != x.frame || y.interpolation != x.interpolation || y.ease != x.ease || y.values.size() != x.values.size()) {
          Fail(what, std::format("keyframe {} differs from the pack's (frame {}, interpolation {}, {} values)", k, x.frame, x.interpolation, x.values.size()));
          continue;
        }
        for (size_t v = 0; v < x.values.size(); ++v) Value(x.values[v], y.values[v], std::format("{} keyframe {} value {}", what, k, v));
      }
    }
  }

  tests::Failures& failures_;
  const std::string& package_;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3) {
    std::printf("usage: xuipackage_check <game folder holding Beta> <install content folder>\n");
    return 1;
  }
  const fs::path game = argv[1];
  const fs::path content = argv[2];
  tests::Pack pack;
  native::assets::Index index;
  std::string why;
  if (!pack.Open(game) || !index.Load(content, &why) || index.CountOfType("xuipackage") == 0) {
    std::printf("xuipackage_check: skipped (no pack under %s or no xuipackage assets in %s)\n", game.string().c_str(), content.string().c_str());
    return kSkipped;
  }

  tests::Failures failures;
  uint32_t packages = 0, same = 0, files = 0;
  uint64_t nodes = 0, values = 0, keys = 0;
  for (uint32_t i = 0; i < index.Count(); ++i) {
    const native::assets::IndexRow& row = index.Row(i);
    if (row.type != "xuipackage") continue;
    ++packages;
    if (row.file.empty()) {
      failures.Fail("%s: not installed", row.name.c_str());
      continue;
    }
    const std::optional<std::vector<uint8_t>> block = pack.Asset(row.aid);
    const std::optional<std::vector<xui::ArchiveFile>> archive = block ? xui::ReadXuiz(*block, &why) : std::nullopt;
    if (!archive) {
      failures.Fail("%s: its archive was not read from the pack: %s", row.name.c_str(), why.c_str());
      continue;
    }
    const fs::path file = content / fs::path(std::u8string(row.file.begin(), row.file.end()));
    native::assets::Loaded loaded;
    std::string problem;
    if (!native::assets::kLoaderXuipackage.load(native::assets::LoadRequest{row, file, index}, loaded, &problem)) {
      failures.Fail("%s: the loader refused it: %s", row.name.c_str(), problem.c_str());
      continue;
    }
    const auto& record = *static_cast<const native::ui::uiXuiPackageData_s*>(loaded.data);

    const int before = failures.Count();
    Compare compare(failures, row.name);
    if (record.files.size() != archive->size()) failures.Fail("%s: the loader gives %zu files, the archive %zu", row.name.c_str(), record.files.size(), archive->size());
    for (size_t f = 0; f < archive->size() && f < record.files.size(); ++f) {
      const xui::ArchiveFile& entry = (*archive)[f];
      ++files;
      if (Narrow(record.files[f].file) != entry.name) failures.Fail("%s: file %zu is %s, the archive's %s", row.name.c_str(), f, Narrow(record.files[f].file).c_str(), entry.name.c_str());
      if (record.Find(record.files[f].file) != &record.files[f]) failures.Fail("%s: file %s is not found by its name", row.name.c_str(), entry.name.c_str());
      const std::optional<xui::Node> tree = xui::ReadXur(entry.bytes, &why);
      if (!tree) {
        failures.Fail("%s: %s was not read from the pack: %s", row.name.c_str(), entry.name.c_str(), why.c_str());
        continue;
      }
      compare.Node(*tree, record.files[f].root, entry.name);
    }
    nodes += compare.nodes;
    values += compare.values;
    keys += compare.keys;
    if (failures.Count() == before) ++same;
    loaded.release(loaded.data);
  }

  std::printf("xuipackage: %u packages, %u the same as the pack, %u files, %llu objects, %llu values, %llu keyframes compared\n", packages, same, files, static_cast<unsigned long long>(nodes), static_cast<unsigned long long>(values), static_cast<unsigned long long>(keys));
  if (failures.Count() > 0) {
    std::printf("xuipackage_check: %d failed\n", failures.Count());
    return 1;
  }
  std::printf("xuipackage_check: all match\n");
  return 0;
}
