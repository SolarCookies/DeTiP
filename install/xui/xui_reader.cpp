// The XUIZ and XUIB readers (xui_reader.h). They follow XUI's own loader as docs/re/ui_style.md 3.3 lists it
// (Xui___XuiLoadObjectsFromBinary_826D5E10 and the functions it calls) and tools/tip_ui/xui.py, which reads all 155
// files of the game to their last byte the same way.

#include "install/xui/xui_reader.h"

#include <bit>
#include <cstring>
#include <format>
#include <stdexcept>
#include <unordered_map>

namespace detip::install::xui {

namespace {

// XUIZ: "XUIZ", u32 version, u32 size, u32 0, u32 header size, u16 file count, then per file u32 size, u32 offset
// (from the end of the header, which starts at 0x16), u8 name length and the UTF-16 name.
constexpr uint32_t kXuizHeaderStart = 0x16;

// XUIB: "XUIB", u32 version 5, u32 flags, u16 tool version, u32 file size, u16 section count, ten u32 counts when flags
// bit 0 is set, then {4cc, u32 offset, u32 size} per section.
constexpr uint32_t kXurVersion = 5;
constexpr uint32_t kXurHeaderBytes = 20;
constexpr uint32_t kXurCountsBytes = 40;

// An object's flags.
constexpr uint8_t kObjectProps = 1, kObjectChildren = 2, kObjectTimeline = 4;

// Reading past the end of a block, or any other fault of the data: thrown and turned into a why by the callers.
struct Bad : std::runtime_error {
  using std::runtime_error::runtime_error;
};

// Big endian values from a block, checked against its end.
class Cursor {
 public:
  explicit Cursor(std::span<const uint8_t> data, size_t at = 0) : data_(data), at_(at) {}

  size_t At() const { return at_; }
  bool AtEnd() const { return at_ == data_.size(); }
  void Need(size_t bytes) const {
    if (data_.size() < at_ || data_.size() - at_ < bytes) throw Bad(std::format("read of {} bytes at +0x{:X} runs past the end (0x{:X})", bytes, at_, data_.size()));
  }
  uint8_t U8() {
    Need(1);
    return data_[at_++];
  }
  uint16_t U16() {
    Need(2);
    const uint16_t value = uint16_t(data_[at_] << 8 | data_[at_ + 1]);
    at_ += 2;
    return value;
  }
  uint32_t U32() {
    Need(4);
    const uint32_t value = uint32_t(data_[at_]) << 24 | uint32_t(data_[at_ + 1]) << 16 | uint32_t(data_[at_ + 2]) << 8 | data_[at_ + 3];
    at_ += 4;
    return value;
  }
  float F32() { return std::bit_cast<float>(U32()); }
  std::span<const uint8_t> Bytes(size_t count) {
    Need(count);
    const std::span<const uint8_t> bytes = data_.subspan(at_, count);
    at_ += count;
    return bytes;
  }

 private:
  std::span<const uint8_t> data_;
  size_t at_;
};

std::string Utf16BigToUtf8(std::span<const uint8_t> bytes) {
  std::u16string text(bytes.size() / 2, u'\0');
  for (size_t i = 0; i < text.size(); ++i) text[i] = char16_t(bytes[2 * i] << 8 | bytes[2 * i + 1]);
  return Utf8(text);
}

// The class chain of a class, root (XuiElement) first.
std::vector<const ClassDef*> Chain(const std::string& name) {
  std::vector<const ClassDef*> chain;
  for (const char* at = name.c_str(); at != nullptr;) {
    const ClassDef* found = FindClass(at);
    if (found == nullptr) throw Bad(std::format("unknown XUI class {}", at));
    chain.insert(chain.begin(), found);
    at = found->base;
    if (chain.size() > 64) throw Bad(std::format("the class chain of {} loops", name));
  }
  return chain;
}

// One XUIB file's tables and the walk over its DATA section.
class XurReader {
 public:
  explicit XurReader(std::span<const uint8_t> file) {
    Cursor head(file);
    if (file.size() < 4 || std::memcmp(file.data(), "XUIB", 4) != 0) throw Bad("not an XUIB file");
    head.Bytes(4);
    const uint32_t version = head.U32();
    const uint32_t flags = head.U32();
    head.U16();
    head.U32();
    const uint16_t sectionCount = head.U16();
    if (version != kXurVersion) throw Bad(std::format("XUIB version {}, expected {}", version, kXurVersion));
    Cursor table(file, kXurHeaderBytes + ((flags & 1) != 0 ? kXurCountsBytes : 0));
    for (uint16_t i = 0; i < sectionCount; ++i) {
      const std::span<const uint8_t> tag = table.Bytes(4);
      const uint32_t offset = table.U32();
      const uint32_t size = table.U32();
      if (offset > file.size() || file.size() - offset < size) throw Bad(std::format("section {} runs past the file", i));
      sections_[std::string(tag.begin(), tag.end())] = file.subspan(offset, size);
    }
    // STRN: u16 length and UTF-16 characters, back to back, referenced 1 based.
    for (Cursor strings(Section("STRN")); !strings.AtEnd();) {
      const uint16_t length = strings.U16();
      strings_.push_back(Utf16BigToUtf8(strings.Bytes(2 * size_t(length))));
    }
    const std::span<const uint8_t> vectors = Section("VECT");
    for (Cursor at(vectors); vectors.size() - at.At() >= 12;) vectors_.push_back({at.F32(), at.F32(), at.F32(), 0.0f});
    const std::span<const uint8_t> quats = Section("QUAT");
    for (Cursor at(quats); quats.size() - at.At() >= 16;) quats_.push_back({at.F32(), at.F32(), at.F32(), at.F32()});
    cust_ = Section("CUST");
    if (!sections_.contains("DATA")) throw Bad("no DATA section");
  }

  Node Read() {
    Cursor data(Section("DATA"));
    Node root = Object(data);
    if (!data.AtEnd()) throw Bad(std::format("{} bytes follow the object tree", Section("DATA").size() - data.At()));
    return root;
  }

 private:
  std::span<const uint8_t> Section(const char* tag) const {
    const auto found = sections_.find(tag);
    return found != sections_.end() ? found->second : std::span<const uint8_t>();
  }

  std::string String(uint32_t index) const {
    if (index == 0) return {};
    if (index > strings_.size()) throw Bad(std::format("string {} of {}", index, strings_.size()));
    return strings_[index - 1];
  }

  // A count: one byte, or with bit 7 set the width (1, 2 or 4) of the count that follows.
  static uint32_t PackedCount(Cursor& at) {
    const uint8_t first = at.U8();
    if ((first & 0x80) == 0) return first;
    switch (first & 0x7F) {
      case 1: return at.U8();
      case 2: return at.U16();
      case 4: return at.U32();
      default: return 0;
    }
  }

  Figure ReadFigure(uint32_t offset) const {
    // u32 size of the rest, f32 width, f32 height, u32 point count, then 24 bytes a point.
    Cursor at(cust_, offset);
    Figure figure;
    at.U32();
    figure.width = at.F32();
    figure.height = at.F32();
    const uint32_t count = at.U32();
    for (uint32_t i = 0; i < count; ++i) {
      std::array<float, 6> point;
      for (float& value : point) value = at.F32();
      figure.points.push_back(point);
    }
    return figure;
  }

  Value ReadValue(Cursor& at, const PropDef& def) {
    Value value;
    value.type = def.type;
    switch (def.type) {
      case kBool: value.word = at.U8(); break;
      case kInteger:
      case kUnsigned:
      case kColour: value.word = at.U32(); break;
      case kFloat: value.number = at.F32(); break;
      case kString: value.text = String(at.U16()); break;
      case kVector:
      case kQuaternion: {
        const uint32_t index = at.U32();
        const auto& table = def.type == kVector ? vectors_ : quats_;
        if (index >= table.size()) throw Bad(std::format("{} {} of {}", def.type == kVector ? "vector" : "quaternion", index, table.size()));
        value.vector = table[index];
        break;
      }
      case kObject:
        at.U16();  // how many properties the object sets, for the loader's allocation
        if (def.sub == nullptr) throw Bad(std::format("object property {} without a table", def.name));
        value.object = Level(at, def.sub->props);
        break;
      case kCustom: value.figure = ReadFigure(at.U32()); break;
      default: throw Bad(std::format("property {} has the unknown type {}", def.name, def.type));
    }
    return value;
  }

  // One class level of properties: the mask width (low 3 bits of a byte), the mask (bit i: property i present), then
  // each present property's value, a counted list for an indexed one.
  std::vector<Prop> Level(Cursor& at, std::span<const PropDef> defs) {
    const uint8_t width = at.U8() & 7;
    uint32_t mask = 0;
    switch (width) {
      case 0: break;
      case 1: mask = at.U8(); break;
      case 2: mask = at.U16(); break;
      case 4: mask = at.U32(); break;
      default: throw Bad(std::format("property mask width {}", width));
    }
    std::vector<Prop> props;
    for (size_t i = 0; i < defs.size() && i < 32; ++i) {
      if ((mask & (1u << i)) == 0) continue;
      Prop& prop = props.emplace_back();
      prop.name = defs[i].name;
      prop.indexed = (defs[i].flags & kPropIndexed) != 0;
      const uint32_t count = prop.indexed ? PackedCount(at) : 1;
      for (uint32_t n = 0; n < count; ++n) prop.values.push_back(ReadValue(at, defs[i]));
    }
    if (defs.size() < 32 && (mask >> defs.size()) != 0) throw Bad(std::format("property mask 0x{:X} sets properties past the table's {}", mask, defs.size()));
    return props;
  }

  // An object: u16 class name, u8 flags, then the properties (u16 count, a level per class of the chain), the
  // children (u32 count) and the timeline.
  Node Object(Cursor& at) {
    Node node;
    node.className = String(at.U16());
    const uint8_t flags = at.U8();
    if ((flags & kObjectProps) != 0) {
      at.U16();
      for (const ClassDef* level : Chain(node.className)) {
        for (Prop& prop : Level(at, level->props)) node.props.push_back(std::move(prop));
      }
    }
    if ((flags & kObjectChildren) != 0) {
      const uint32_t count = at.U32();
      for (uint32_t i = 0; i < count; ++i) node.children.push_back(Object(at));
    }
    if ((flags & kObjectTimeline) != 0) node.timeline = ReadTimeline(at, node.children);
    return node;
  }

  // A property path of a sub timeline: u8 depth (bit 7: a u32 list index follows), then a class level byte counted up
  // from the child's class and a property index byte, then a sub property index byte per further level.
  std::pair<std::string, const PropDef*> Path(Cursor& at, const std::string& childClass) {
    const uint8_t head = at.U8();
    const uint8_t depth = head & 0x7F;
    std::string name;
    const PropDef* def = nullptr;
    if (depth != 0) {
      const uint8_t up = at.U8();
      const uint8_t index = at.U8();
      const std::vector<const ClassDef*> chain = Chain(childClass);
      if (up >= chain.size()) throw Bad(std::format("a timeline path climbs {} levels above {}", up, childClass));
      const std::span<const PropDef> props = chain[chain.size() - 1 - up]->props;
      if (index >= props.size()) throw Bad(std::format("a timeline path names property {} of {}", index, chain[chain.size() - 1 - up]->name));
      def = &props[index];
      name = def->name;
      for (uint8_t level = 1; level < depth; ++level) {
        const uint8_t sub = at.U8();
        if (def->sub == nullptr || sub >= def->sub->props.size()) throw Bad(std::format("a timeline path names sub property {} of {}", sub, name));
        def = &def->sub->props[sub];
        name += std::string(".") + def->name;
      }
    }
    if ((head & 0x80) != 0) name += std::format("[{}]", at.U32());
    return {name, def};
  }

  // Named frames (u32 count; u16 name, u32 frame, u8 command, u16 target) and, when the object has children, sub
  // timelines (u32 count; u16 child id, u32 path count and the paths, u32 keyframe count and the keyframes: u32 frame,
  // u8 interpolation, three ease bytes, a value per path that is not an object or figure).
  Timeline ReadTimeline(Cursor& at, const std::vector<Node>& children) {
    Timeline timeline;
    for (uint32_t count = at.U32(), i = 0; i < count; ++i) {
      NamedFrame& frame = timeline.namedFrames.emplace_back();
      frame.name = String(at.U16());
      frame.frame = at.U32();
      frame.command = at.U8();
      frame.target = String(at.U16());
    }
    if (children.empty()) return timeline;
    for (uint32_t count = at.U32(), i = 0; i < count; ++i) {
      SubTimeline& sub = timeline.subTimelines.emplace_back();
      sub.target = String(at.U16());
      const Node* child = nullptr;
      for (const Node& candidate : children) {
        for (const Prop& prop : candidate.props) {
          if (prop.name == "Id" && !prop.values.empty() && prop.values[0].text == sub.target) child = &candidate;
        }
        if (child != nullptr) break;
      }
      if (child == nullptr) throw Bad(std::format("a timeline names a child {} the object does not have", sub.target));
      std::vector<const PropDef*> defs;
      for (uint32_t paths = at.U32(), p = 0; p < paths; ++p) {
        auto [name, def] = Path(at, child->className);
        if (def == nullptr) throw Bad(std::format("a timeline of {} has an empty path", sub.target));
        sub.props.push_back(std::move(name));
        sub.types.push_back(def->type == kObject || def->type == kCustom ? 0 : def->type);
        defs.push_back(def);
      }
      for (uint32_t keys = at.U32(), k = 0; k < keys; ++k) {
        KeyFrame& key = sub.keys.emplace_back();
        key.frame = at.U32();
        key.interpolation = at.U8();
        for (uint8_t& ease : key.ease) ease = at.U8();
        for (const PropDef* def : defs) {
          if (def->type != kObject && def->type != kCustom) key.values.push_back(ReadValue(at, *def));
        }
      }
    }
    return timeline;
  }

  std::unordered_map<std::string, std::span<const uint8_t>> sections_;
  std::vector<std::string> strings_;
  std::vector<std::array<float, 4>> vectors_;
  std::vector<std::array<float, 4>> quats_;
  std::span<const uint8_t> cust_;
};

}  // namespace

const ClassDef* FindClass(std::string_view name) {
  static const std::unordered_map<std::string_view, const ClassDef*> byName = [] {
    std::unordered_map<std::string_view, const ClassDef*> map;
    for (const ClassDef& def : Classes()) map[def.name] = &def;
    return map;
  }();
  const auto found = byName.find(name);
  return found != byName.end() ? found->second : nullptr;
}

std::string Utf8(std::u16string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    uint32_t c = text[i];
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000) {
      c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00);
    }
    if (c < 0x80) {
      out += char(c);
    } else if (c < 0x800) {
      out += char(0xC0 | c >> 6);
      out += char(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
      out += char(0xE0 | c >> 12);
      out += char(0x80 | (c >> 6 & 0x3F));
      out += char(0x80 | (c & 0x3F));
    } else {
      out += char(0xF0 | c >> 18);
      out += char(0x80 | (c >> 12 & 0x3F));
      out += char(0x80 | (c >> 6 & 0x3F));
      out += char(0x80 | (c & 0x3F));
    }
  }
  return out;
}

std::optional<std::vector<ArchiveFile>> ReadXuiz(std::span<const uint8_t> data, std::string* why) {
  try {
    if (data.size() < kXuizHeaderStart || std::memcmp(data.data(), "XUIZ", 4) != 0) throw Bad("not an XUIZ archive");
    Cursor at(data, 4);
    at.U32();
    at.U32();
    at.U32();
    const uint32_t headerSize = at.U32();
    const uint16_t count = at.U16();
    std::vector<ArchiveFile> files;
    for (uint16_t i = 0; i < count; ++i) {
      const uint32_t size = at.U32();
      const uint32_t offset = at.U32();
      const uint8_t nameLength = at.U8();
      ArchiveFile& file = files.emplace_back();
      file.name = Utf16BigToUtf8(at.Bytes(2 * size_t(nameLength)));
      const size_t start = size_t(kXuizHeaderStart) + headerSize + offset;
      if (start > data.size() || data.size() - start < size) throw Bad(std::format("file {} ({}) runs past the archive", i, file.name));
      file.bytes = data.subspan(start, size);
    }
    return files;
  } catch (const Bad& bad) {
    *why = bad.what();
    return std::nullopt;
  }
}

std::optional<Node> ReadXur(std::span<const uint8_t> data, std::string* why) {
  try {
    return XurReader(data).Read();
  } catch (const Bad& bad) {
    *why = bad.what();
    return std::nullopt;
  }
}

}  // namespace detip::install::xui
