// The xuipackage converter (docs/native_install.md 2.4, data): the 108 XUI packages, aid_xuipackage_<name>, each to one
// json file, content/xuipackage/<name>.json. A package is what the UI caches (meCachePackage,
// game/ui/ui_xui/ui_xui_packagemanager.cpp) before it makes a scene, loads the skin or registers a font from it.
//
// Each package is the only asset of a plain caff whose .data is an XUIZ archive of .xur files (155 in all: the
// scenes, aid_xuiscene_*.xur, and the skin, aid_xuiskin_pinata_generated.xur; no images). Each .xur is an XUIB file
// holding one object tree, read here with the install's XUIB reader (install/xui/xui_reader.h). The json keeps every
// file's tree as XUI's loader reads it:
//
//   {"asset": "aid_xuipackage_pinata_bootborder", "aid": "5b3c...", "files": [
//    {"file": "aid_xuiscene_pinata_ingame_bootborder.xur", "root":
//     {"class": "XuiCanvas", "props": {"Width": 1280.0, ...}, "children": [
//      {"class": "XuiScene", "props": {"Id": "Ingame_BootBorder", "ClassOverride": "BootBorder", ...}, "timeline": {...}}
//     ]}}
//   ]}
//
// A node is its class, the properties it sets ("props", by the class tables' names, every level of its class chain),
// its children and its timeline. A property's value is written by its XUI type:
//
//   bool             true or false
//   integer          a number without a fraction (an unsigned one too)
//   float            a number with a fraction or exponent, the shortest that reads back to the same float
//   string           a string
//   colour           {"colour": "#AARRGGBB"}
//   vector           {"vector": [x, y, z]}
//   quaternion       {"quaternion": [x, y, z, w]}
//   object           {"object": {<its properties>}} (a figure's Fill and Stroke, a fill's Gradient)
//   custom           {"figure": {"width": w, "height": h, "points": [[x, y, after x, after y, before x, before y], ...]}}
//
// and an indexed property (a gradient's stops) as an array of such values. A timeline is {"namedFrames": [{"name",
// "frame", "command", "target"}], "subTimelines": [{"target": <child id>, "props": [<property paths>], "keys":
// [{"frame", "interpolation", "ease": [3 bytes], "values": [<a value per path not an object or figure>]}]}]}.
//
// The loader (assets/loaders/xuipackage.cpp) fills the native record ui::uiXuiPackageData_s from it, which the
// UI runtime makes its scenes and the skin's visuals from.

#include <cmath>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "install/asset_reader.h"
#include "install/converters/converter.h"
#include "install/xui/xui_reader.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"xuipackage"};
constexpr std::string_view kFolder = "xuipackage/";

std::string PackageFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({PackageFile(owner), owner.name});
}

// The json text of a package, written by hand so every float is the shortest text that reads back to the same float
// (nlohmann would write the double of it) and the tree reads as a tree.
class Writer {
 public:
  std::string text;
  std::string problem;  // the first value json cannot hold (a float that is not a number)
  uint64_t nodes = 0;

  static std::string Quote(std::string_view value) { return nlohmann::json(std::string(value)).dump(); }

  std::string Float(float value) {
    if (!std::isfinite(value)) {
      if (problem.empty()) problem = std::format("a float that is not finite ({})", value);
      return "0.0";
    }
    std::string out = std::format("{}", value);
    if (out.find_first_of(".e") == std::string::npos) out += ".0";
    return out;
  }

  std::string Floats(std::span<const float> values) {
    std::string out = "[";
    for (size_t i = 0; i < values.size(); ++i) out += (i == 0 ? "" : ", ") + Float(values[i]);
    return out + "]";
  }

  std::string Value(const xui::Value& value) {
    switch (value.type) {
      case xui::kBool: return value.word != 0 ? "true" : "false";
      case xui::kInteger: return std::to_string(int32_t(value.word));
      case xui::kUnsigned: return std::to_string(value.word);
      case xui::kFloat: return Float(value.number);
      case xui::kString: return Quote(value.text);
      case xui::kColour: return std::format("{{\"colour\": \"#{:08X}\"}}", value.word);
      case xui::kVector: return std::format("{{\"vector\": {}}}", Floats(std::span(value.vector).first(3)));
      case xui::kQuaternion: return std::format("{{\"quaternion\": {}}}", Floats(value.vector));
      case xui::kObject: return std::format("{{\"object\": {}}}", Props(value.object));
      case xui::kCustom: {
        std::string points;
        for (size_t i = 0; i < value.figure.points.size(); ++i) points += (i == 0 ? "" : ", ") + Floats(value.figure.points[i]);
        return std::format("{{\"figure\": {{\"width\": {}, \"height\": {}, \"points\": [{}]}}}}", Float(value.figure.width), Float(value.figure.height), points);
      }
      default: return "null";
    }
  }

  std::string Props(const std::vector<xui::Prop>& props) {
    std::string out = "{";
    for (size_t i = 0; i < props.size(); ++i) {
      out += (i == 0 ? "" : ", ") + Quote(props[i].name) + ": ";
      if (props[i].indexed) {
        out += "[";
        for (size_t v = 0; v < props[i].values.size(); ++v) out += (v == 0 ? "" : ", ") + Value(props[i].values[v]);
        out += "]";
      } else {
        out += Value(props[i].values.front());
      }
    }
    return out + "}";
  }

  std::string Timeline(const xui::Timeline& timeline) {
    std::string named;
    for (const xui::NamedFrame& frame : timeline.namedFrames) {
      named += std::format("{}{{\"name\": {}, \"frame\": {}, \"command\": {}, \"target\": {}}}", named.empty() ? "" : ", ", Quote(frame.name), frame.frame, frame.command, Quote(frame.target));
    }
    std::string subs;
    for (const xui::SubTimeline& sub : timeline.subTimelines) {
      std::string paths, keys;
      for (const std::string& path : sub.props) paths += (paths.empty() ? "" : ", ") + Quote(path);
      for (const xui::KeyFrame& key : sub.keys) {
        std::string values;
        for (const xui::Value& value : key.values) values += (values.empty() ? "" : ", ") + Value(value);
        keys += std::format("{}{{\"frame\": {}, \"interpolation\": {}, \"ease\": [{}, {}, {}], \"values\": [{}]}}", keys.empty() ? "" : ", ", key.frame, key.interpolation, key.ease[0], key.ease[1], key.ease[2], values);
      }
      subs += std::format("{}{{\"target\": {}, \"props\": [{}], \"keys\": [{}]}}", subs.empty() ? "" : ", ", Quote(sub.target), paths, keys);
    }
    return std::format("{{\"namedFrames\": [{}], \"subTimelines\": [{}]}}", named, subs);
  }

  // A node on a line of its own, its children on the lines after it, one deeper.
  void Node(const xui::Node& node, int depth) {
    ++nodes;
    const std::string indent(size_t(depth), ' ');
    text += std::format("{}{{\"class\": {}, \"props\": {}", indent, Quote(node.className), Props(node.props));
    if (node.timeline) text += ", \"timeline\": " + Timeline(*node.timeline);
    if (!node.children.empty()) {
      text += ", \"children\": [\n";
      for (size_t i = 0; i < node.children.size(); ++i) {
        Node(node.children[i], depth + 1);
        text += i + 1 < node.children.size() ? ",\n" : "\n";
      }
      text += indent + "]";
    }
    text += "}";
  }
};

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = PackageFile(work.owner);
  file.asset = work.owner.name;
  const auto fail = [&](std::string why) {
    file.problem = std::move(why);
    files.push_back(std::move(file));
  };
  if (work.caff.assets.size() != 1) return fail(std::format("an xuipackage caff holds {} assets, not one", work.caff.assets.size()));
  const std::span<const uint8_t> data = AssetReader(work.caff, 0).data();
  std::string why;
  const std::optional<std::vector<xui::ArchiveFile>> archive = xui::ReadXuiz(data, &why);
  if (!archive) return fail("its XUIZ archive could not be read: " + why);

  Writer writer;
  writer.text = std::format("{{\n \"asset\": {},\n \"aid\": {},\n \"files\": [", Writer::Quote(work.owner.name), Writer::Quote(work.owner.aid));
  uint32_t scenes = 0, skins = 0;
  for (size_t i = 0; i < archive->size(); ++i) {
    const xui::ArchiveFile& entry = (*archive)[i];
    const std::optional<xui::Node> root = xui::ReadXur(entry.bytes, &why);
    if (!root) return fail(std::format("{}: {}", entry.name, why));
    (entry.name.starts_with("aid_xuiskin_") ? skins : scenes) += 1;
    writer.text += std::format("{}\n  {{\"file\": {}, \"root\":\n", i == 0 ? "" : ",", Writer::Quote(entry.name));
    writer.Node(*root, 3);
    writer.text += "}";
  }
  writer.text += archive->empty() ? "]\n}\n" : "\n ]\n}\n";
  if (!writer.problem.empty()) return fail(writer.problem);
  file.bytes.assign(writer.text.begin(), writer.text.end());
  file.facts = {{"asset", work.owner.name}, {"aid", work.owner.aid}, {"size", data.size()}, {"files", archive->size()}, {"scenes", scenes}, {"skins", skins}, {"nodes", writer.nodes}};
  files.push_back(std::move(file));
}

std::vector<std::string> Columns() { return {"asset", "aid", "size", "files", "scenes", "skins", "nodes"}; }

std::vector<std::string> Row(const nlohmann::json& facts) {
  return {facts.value("asset", ""), facts.value("aid", ""), std::to_string(facts.value("size", 0)), std::to_string(facts.value("files", 0)), std::to_string(facts.value("scenes", 0)), std::to_string(facts.value("skins", 0)), std::to_string(facts.value("nodes", 0))};
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  if (outputs.empty()) return;
  uint64_t files = 0, scenes = 0, skins = 0, nodes = 0;
  for (const OutputRecord* record : outputs) {
    files += record->facts.value("files", 0u);
    scenes += record->facts.value("scenes", 0u);
    skins += record->facts.value("skins", 0u);
    nodes += record->facts.value("nodes", 0u);
  }
  summary.lines.push_back(std::format("XUI packages: {} packages, {} files ({} scenes, {} skins), {} objects", outputs.size(), files, scenes, skins, nodes));
}

}  // namespace

extern const Converter kXuiPackageConverter;
const Converter kXuiPackageConverter{
    .name = "xuipackage",
    .option = "xuipackages",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"xuipackage.csv", Columns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
