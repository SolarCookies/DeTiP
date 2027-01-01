// The xuipackage loader: an XUI package (aid_xuipackage_<name>), installed as content/xuipackage/<name>.json by the
// installer's xuipackage converter (install/converters/xuipackage.cpp, docs/native_install.md 10.4), given to
// the game as the native record ui::uiXuiPackageData_s (game/ui/ui_xui/ui_xui_managers_types.h): every .xur file of
// the package and its object tree. meCachePackage (game/ui/ui_xui/ui_xui_packagemanager.cpp) keeps it as the
// package's data; the UI runtime (ui) makes scenes and the skin's visuals from its trees.
//
// The json's "files", each {"file": <name>, "root": <node>}; a node {"class", "props", "children", "timeline"} with
// "class" and "props" required. A property's value by its json form (the converter's comment lists them): true or
// false, an integer, a float, a string, or an object of one field naming its kind ("colour", "vector", "quaternion",
// "object", "figure"); an array is an indexed property's values. Anything else is refused, naming the file, the path of
// ids to the node and the property.

#include <charconv>
#include <format>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/ui/ui_xui/ui_xui_managers_types.h"

namespace detip::native::assets {

namespace {

using ui::uiXuiPackageData_s;
using ui::uiXuiPackageNode_s;
using ui::uiXuiPackageProp_s;
using ui::uiXuiPackageTimeline_s;
using ui::uiXuiPackageValue_s;
using ui::uiXuiPackageValueType;

// Fills the record from the json, remembering the first problem and counting the bytes the asset system records.
class Builder {
 public:
  explicit Builder(std::string file) : file_(std::move(file)) {}

  std::string problem;
  uint32_t bytes = sizeof(uiXuiPackageData_s);

  bool Text(const nlohmann::json& value, std::u16string& out, std::string_view what) {
    if (!value.is_string() || !records::Utf16Of(value.get_ref<const std::string&>(), out)) return Fail(std::format("{} is not a string", what));
    bytes += static_cast<uint32_t>(out.size() * sizeof(char16_t));
    return true;
  }

  bool Floats(const nlohmann::json& value, float* out, size_t count, std::string_view what) {
    if (!value.is_array() || value.size() != count) return Fail(std::format("{} is not {} numbers", what, count));
    for (size_t i = 0; i < count; ++i) {
      if (!value[i].is_number()) return Fail(std::format("{} is not {} numbers", what, count));
      out[i] = value[i].get<float>();
    }
    return true;
  }

  bool Value(const nlohmann::json& json, uiXuiPackageValue_s& value, const std::string& what) {
    bytes += sizeof(uiXuiPackageValue_s);
    if (json.is_boolean()) {
      value.type = uiXuiPackageValueType::Bool;
      value.word = json.get<bool>() ? 1u : 0u;
    } else if (json.is_number_integer()) {
      value.type = uiXuiPackageValueType::Integer;
      value.word = static_cast<uint32_t>(json.get<int64_t>());
    } else if (json.is_number_float()) {
      value.type = uiXuiPackageValueType::Float;
      value.number = json.get<float>();
    } else if (json.is_string()) {
      value.type = uiXuiPackageValueType::String;
      return Text(json, value.text, what);
    } else if (json.is_object() && json.size() == 1) {
      // The one member's name and value, read through an iterator that lives as long as they are used (a structured
      // binding of *json.items().begin() reads them after that iterator's temporary is gone).
      const nlohmann::json::const_iterator member = json.begin();
      const std::string& kind = member.key();
      const nlohmann::json& inner = member.value();
      if (kind == "colour") {
        value.type = uiXuiPackageValueType::Colour;
        return Colour(inner, value.word) ? true : Fail(std::format("{} is not a colour \"#AARRGGBB\"", what));
      }
      if (kind == "vector") {
        value.type = uiXuiPackageValueType::Vector;
        return Floats(inner, value.vector.data(), 3, what);
      }
      if (kind == "quaternion") {
        value.type = uiXuiPackageValueType::Quaternion;
        return Floats(inner, value.vector.data(), 4, what);
      }
      if (kind == "object") {
        value.type = uiXuiPackageValueType::Object;
        return Props(inner, value.object, what);
      }
      if (kind == "figure") {
        value.type = uiXuiPackageValueType::Figure;
        if (!inner.is_object() || !inner.contains("width") || !inner.contains("height") || !inner.contains("points") || !inner["points"].is_array()) return Fail(std::format("{} lacks a figure's width, height or points", what));
        if (!inner["width"].is_number() || !inner["height"].is_number()) return Fail(std::format("{}: a figure's width or height is not a number", what));
        value.figure.width = inner["width"].get<float>();
        value.figure.height = inner["height"].get<float>();
        for (const nlohmann::json& point : inner["points"]) {
          if (!Floats(point, value.figure.points.emplace_back().data(), 6, what + " point")) return false;
        }
        bytes += records::BytesOf(value.figure.points);
        return true;
      }
      return Fail(std::format("{} is of the unknown kind \"{}\"", what, kind));
    } else {
      return Fail(std::format("{} is no value this loader knows", what));
    }
    return true;
  }

  bool Props(const nlohmann::json& json, std::vector<uiXuiPackageProp_s>& props, const std::string& where) {
    if (!json.is_object()) return Fail(std::format("{}: \"props\" is not an object", where));
    for (const auto& [name, value] : json.items()) {
      uiXuiPackageProp_s& prop = props.emplace_back();
      bytes += sizeof(uiXuiPackageProp_s);
      const std::string what = std::format("{} property {}", where, name);
      if (!Text(nlohmann::json(name), prop.name, what)) return false;
      prop.indexed = value.is_array();
      if (prop.indexed) {
        for (const nlohmann::json& entry : value) {
          if (!Value(entry, prop.values.emplace_back(), what)) return false;
        }
      } else if (!Value(value, prop.values.emplace_back(), what)) {
        return false;
      }
    }
    return true;
  }

  bool Timeline(const nlohmann::json& json, uiXuiPackageTimeline_s& timeline, const std::string& where) {
    const std::string what = where + " timeline";
    if (!json.is_object() || !json.contains("namedFrames") || !json.contains("subTimelines")) return Fail(what + " lacks \"namedFrames\" or \"subTimelines\"");
    for (const nlohmann::json& frame : json["namedFrames"]) {
      ui::uiXuiPackageNamedFrame_s& named = timeline.namedFrames.emplace_back();
      if (!frame.is_object() || !frame.contains("name") || !frame.contains("frame") || !frame.contains("command") || !frame.contains("target")) return Fail(what + ": a named frame lacks its name, frame, command or target");
      if (!Text(frame["name"], named.name, what) || !Text(frame["target"], named.target, what) || !Word(frame["frame"], named.frame, what) || !Word(frame["command"], named.command, what)) return false;
    }
    for (const nlohmann::json& json_sub : json["subTimelines"]) {
      ui::uiXuiPackageSubTimeline_s& sub = timeline.subTimelines.emplace_back();
      if (!json_sub.is_object() || !json_sub.contains("target") || !json_sub.contains("props") || !json_sub.contains("keys")) return Fail(what + ": a sub timeline lacks its target, props or keys");
      if (!Text(json_sub["target"], sub.target, what)) return false;
      for (const nlohmann::json& path : json_sub["props"]) {
        if (!Text(path, sub.props.emplace_back(), what + " path")) return false;
      }
      for (const nlohmann::json& json_key : json_sub["keys"]) {
        ui::uiXuiPackageKeyFrame_s& key = sub.keys.emplace_back();
        if (!json_key.is_object() || !json_key.contains("frame") || !json_key.contains("interpolation") || !json_key.contains("ease") || !json_key.contains("values")) return Fail(what + ": a keyframe lacks its frame, interpolation, ease or values");
        if (!Word(json_key["frame"], key.frame, what) || !Word(json_key["interpolation"], key.interpolation, what)) return false;
        const nlohmann::json& ease = json_key["ease"];
        if (!ease.is_array() || ease.size() != key.ease.size()) return Fail(what + ": a keyframe's ease is not three bytes");
        for (size_t i = 0; i < key.ease.size(); ++i) {
          uint32_t byte = 0;
          if (!Word(ease[i], byte, what) || byte > 0xFF) return Fail(what + ": a keyframe's ease is not three bytes");
          key.ease[i] = static_cast<uint8_t>(byte);
        }
        for (const nlohmann::json& value : json_key["values"]) {
          if (!Value(value, key.values.emplace_back(), what + " keyframe value")) return false;
        }
      }
    }
    return true;
  }

  // A node and its children; `where` the path of ids (or classes) to it.
  bool Node(const nlohmann::json& json, uiXuiPackageNode_s& node, const std::string& parent) {
    bytes += sizeof(uiXuiPackageNode_s);
    if (!json.is_object() || !json.contains("class") || !json.contains("props")) return Fail(std::format("{}: a node lacks \"class\" or \"props\"", parent));
    const nlohmann::json& props = json["props"];
    const std::string id = props.is_object() && props.contains("Id") && props["Id"].is_string() ? props["Id"].get<std::string>() : json["class"].is_string() ? json["class"].get<std::string>() : "?";
    const std::string where = parent + "/" + id;
    if (!Text(json["class"], node.className, where + " class") || !Props(props, node.props, where)) return false;
    if (json.contains("timeline")) {
      node.hasTimeline = true;
      if (!Timeline(json["timeline"], node.timeline, where)) return false;
    }
    if (json.contains("children")) {
      if (!json["children"].is_array()) return Fail(where + ": \"children\" is not an array");
      for (const nlohmann::json& child : json["children"]) {
        if (!Node(child, node.children.emplace_back(), where)) return false;
      }
    }
    return true;
  }

 private:
  // "#AARRGGBB".
  static bool Colour(const nlohmann::json& value, uint32_t& word) {
    if (!value.is_string()) return false;
    const std::string& text = value.get_ref<const std::string&>();
    if (text.size() != 9 || text[0] != '#') return false;
    const auto result = std::from_chars(text.data() + 1, text.data() + text.size(), word, 16);
    return result.ec == std::errc() && result.ptr == text.data() + text.size();
  }

  bool Word(const nlohmann::json& value, uint32_t& out, std::string_view what) {
    if (!value.is_number_integer() || value.get<int64_t>() < 0 || value.get<int64_t>() > 0xFFFFFFFFll) return Fail(std::format("{}: {} is not a whole number", what, value.dump()));
    out = static_cast<uint32_t>(value.get<int64_t>());
    return true;
  }

  bool Fail(std::string why) {
    if (problem.empty()) problem = file_ + ": " + std::move(why);
    return false;
  }

  std::string file_;
};

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const nlohmann::json json = nlohmann::json::parse(content.Text(), nullptr, false);
  if (json.is_discarded() || !json.is_object() || !json.contains("files") || !json["files"].is_array()) {
    *problem = request.file.string() + " lacks the field \"files\" a package needs";
    return false;
  }

  uiXuiPackageData_s package;
  Builder builder(request.file.string());
  for (const nlohmann::json& file : json["files"]) {
    ui::uiXuiPackageXur_s& xur = package.files.emplace_back();
    if (!file.is_object() || !file.contains("file") || !file.contains("root")) {
      *problem = std::format("{}: file {} lacks \"file\" or \"root\"", request.file.string(), package.files.size() - 1);
      return false;
    }
    if (!builder.Text(file["file"], xur.file, "a file's name") || !builder.Node(file["root"], xur.root, file["file"].get<std::string>())) {
      *problem = builder.problem;
      return false;
    }
  }
  return records::Give(std::move(package), builder.bytes, out, problem);
}

}  // namespace

extern const Loader kLoaderXuipackage;
const Loader kLoaderXuipackage{
    .type = "xuipackage",
    .load = Load,
};

}  // namespace detip::native::assets
