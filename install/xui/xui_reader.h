#pragma once

// The XUI package reader of the install (docs/re/ui_style.md 3.2 to 3.4): an aid_xuipackage_* asset's .data is an XUIZ
// archive of .xur files, each an XUIB (XUR version 5) file holding one object tree. ReadXuiz lists an archive's files,
// ReadXur decodes one file's tree with the property tables of the classes the game registers (Classes(), written from
// tools/tip_ui/xui_classes.json by tools/tip_ui/xui_classes_cpp.py). The xuipackage converter writes the trees as json
// (converters/xuipackage.cpp); the xuipackage check reads the pack through the same functions and compares the
// loader's record with them.
//
// Everything here is big endian on the console and host order once read. Strings are kept as UTF-8.

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace detip::install::xui {

// XUI's property types (XUI_EPT_*), as a property definition stores them.
enum PropType : uint8_t {
  kBool = 1,
  kInteger = 2,
  kUnsigned = 3,
  kFloat = 4,
  kString = 5,
  kColour = 6,
  kVector = 7,
  kQuaternion = 8,
  kObject = 9,  // a nested property object (Fill, Stroke, Gradient)
  kCustom = 10,  // a figure's path, in the file's CUST section
};

// A property definition's flag: the property holds a counted list of values.
inline constexpr uint32_t kPropIndexed = 1;

struct PropTable;

// One property of a class or of a nested object: its name, type, flags and, for an object, its own table.
struct PropDef {
  const char* name;
  uint8_t type;
  uint32_t flags;
  const PropTable* sub;
};

// A nested object's property table (Fill, Gradient, Stroke).
struct PropTable {
  const char* name;
  std::span<const PropDef> props;
};

// A class the game registers: its name, its base (null for XuiElement) and its own properties, in order.
struct ClassDef {
  const char* name;
  const char* base;
  std::span<const PropDef> props;
};

std::span<const ClassDef> Classes();
const ClassDef* FindClass(std::string_view name);

// A figure's path (a custom property): closed cubic beziers in a width x height box, each point its position, the
// control point after it and the control point before the next point (x, y each).
struct Figure {
  float width = 0;
  float height = 0;
  std::vector<std::array<float, 6>> points;
};

struct Prop;

// One property value, by its type: bool, integer and unsigned in `word` (an integer's bits), a colour as ARGB in
// `word`, a float in `number`, a string in `text`, a vector (x, y, z) or a quaternion (x, y, z, w) in `vector`, an
// object's properties in `object`, a figure in `figure`.
struct Value {
  uint8_t type = 0;
  uint32_t word = 0;
  float number = 0;
  std::string text;
  std::array<float, 4> vector = {};
  std::vector<Prop> object;
  Figure figure;
};

// A property set on an object: its name and its value (its values, in order, for an indexed property).
struct Prop {
  std::string name;
  bool indexed = false;
  std::vector<Value> values;
};

// A named frame of a timeline: its name, frame, command (what reaching it does) and the frame a goto names.
struct NamedFrame {
  std::string name;
  uint32_t frame = 0;
  uint8_t command = 0;
  std::string target;
};

// A keyframe of a sub timeline: its frame, interpolation, the three ease bytes and a value per animated property (an
// object or figure property has none; XUI's loader stores none for them).
struct KeyFrame {
  uint32_t frame = 0;
  uint8_t interpolation = 0;
  std::array<uint8_t, 3> ease = {};
  std::vector<Value> values;
};

// A child's animation: the child by its Id, the property paths it animates ("Position", "Fill.FillColor", a list
// entry as "StopColor[1]") and the keyframes.
struct SubTimeline {
  std::string target;
  std::vector<std::string> props;
  std::vector<uint8_t> types;  // each path's value type (0 for an object or figure, which keyframes hold no value of)
  std::vector<KeyFrame> keys;
};

struct Timeline {
  std::vector<NamedFrame> namedFrames;
  std::vector<SubTimeline> subTimelines;
};

// An object of the tree: its class, the properties it sets (every level of its class chain, root first), its
// children and its timeline.
struct Node {
  std::string className;
  std::vector<Prop> props;
  std::vector<Node> children;
  std::optional<Timeline> timeline;
};

// A file of an XUIZ archive: its name and bytes.
struct ArchiveFile {
  std::string name;
  std::span<const uint8_t> bytes;
};

// The files of an XUIZ archive, in order; none (with *why) when it is not one.
std::optional<std::vector<ArchiveFile>> ReadXuiz(std::span<const uint8_t> data, std::string* why);

// The object tree of an XUIB file, read to its last byte; none (with *why) when it cannot be read.
std::optional<Node> ReadXur(std::span<const uint8_t> data, std::string* why);

// A UTF-16 string as UTF-8.
std::string Utf8(std::u16string_view text);

}  // namespace detip::install::xui
