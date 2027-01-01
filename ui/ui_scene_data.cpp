// ui, scene data: the trees of an XUI package made into elements. A package is the native record the xuipackage
// loader gives (ui::uiXuiPackageData_s, game/ui/ui_xui/ui_xui_managers_types.h): every .xur file of the package and its
// object tree, from content/xuipackage/<package>.json. The game opens it (meCachePackage) and names it to the runtime
// as XUI's own url, memory://<address>,<size>#, the address the record's (XuiSystem_c::_MeGetURLAndFile); a scene or
// the skin is then a file of that record.
//
// A node's class is its ClassOverride property when that class is registered (XUI made the object of the override),
// else its class. The properties the runtime keeps as fields (Id, Width, Height, Position, Scale, Pivot, Rotation,
// Opacity, Show, Enabled, Text, ImagePath, Visual, and a slider's RangeMin, RangeMax, Value and Step) are read by name;
// any other scalar goes to a registered class's property of that name (uiXuiObjectSetProperty), or is kept by name for
// uiXuiObjectGetProperty. Objects (fills, strokes, gradients) and figures are copied into the element for the drawing
// (ui_drawing.cpp), the sub timelines into its timeline. A control gets the skin's visual its Visual property names as
// its first child as it is made, as XUI's controls made theirs, so the game's classes find it when they are
// initialised.

#include <algorithm>

#include "game/ui/ui_xui/ui_xui_managers_types.h"
#include "platform/platform_log.h"
#include "ui/ui_runtime.h"

namespace detip::native::ui::runtime {

namespace {

using Value = uiXuiPackageValue_s;
using ValueType = uiXuiPackageValueType;

constexpr uint32_t kXuiPropTypeFloat = 4;   // XUI_EPT_FLOAT
constexpr uint32_t kXuiPropTypeColour = 6;  // XUI_EPT_COLOR

const Value* Single(const uiXuiPackageProp_s& prop) {
  return !prop.indexed && !prop.values.empty() ? &prop.values.front() : nullptr;
}

ml::mlVec VectorOf(const Value& value) {
  return ml::mlVec{value.vector[0], value.vector[1], value.vector[2]};
}

// A property the runtime keeps as a field of the element; false for one it keeps as a named value.
bool ApplyKnownProp(Element* element, std::u16string_view name, const Value& value) {
  switch (value.type) {
    case ValueType::String:
      if (name == u"Id") {
        element->id = value.text;
      } else if (name == u"Text") {
        element->text = value.text;
      } else if (name == u"ImagePath") {
        element->imagePath = value.text;
      } else if (name == u"Visual") {
        element->visualName = value.text;
      } else {
        return false;
      }
      return true;
    case ValueType::Float:
      if (name == u"Width") {
        element->width = value.number;
      } else if (name == u"Height") {
        element->height = value.number;
      } else if (name == u"Opacity") {
        element->opacity = value.number;
      } else {
        return false;
      }
      return true;
    case ValueType::Vector:
      if (name == u"Position") {
        element->position = VectorOf(value);
      } else if (name == u"Scale") {
        element->scale = VectorOf(value);
      } else if (name == u"Pivot") {
        element->pivot = VectorOf(value);
      } else {
        return false;
      }
      return true;
    case ValueType::Quaternion:
      if (name != u"Rotation") {
        return false;
      }
      element->rotation = ml::mlQuat{value.vector[0], value.vector[1], value.vector[2], value.vector[3]};
      return true;
    case ValueType::Integer:
      return ElementIsA(element, BuiltIn(BuiltInKind::kSlider)) && SliderSetProp(element, name, static_cast<int32_t>(value.word));
    case ValueType::Bool:
      if (name == u"Show") {
        element->shown = value.word != 0;
      } else if (name == u"Enabled") {
        element->enabled = value.word != 0;
      } else {
        return false;
      }
      return true;
    default:
      return false;
  }
}

// Every other scalar property: a registered class's property of that name through XuiObjectSetProperty, else kept by
// name.
void ApplyOtherProp(Element* element, const std::u16string& name, const Value& value) {
  uiXuiPropValue_s prop{};
  switch (value.type) {
    case ValueType::Bool:
      prop.type = kXuiPropTypeBool;
      prop.value = value.word;
      break;
    case ValueType::Integer:
      prop.type = kXuiPropTypeInteger;
      prop.value = value.word;
      break;
    case ValueType::Colour:
      prop.type = kXuiPropTypeColour;
      prop.value = value.word;
      break;
    case ValueType::Float:
      prop.type = kXuiPropTypeFloat;
      prop.floatValue = value.number;
      break;
    case ValueType::String:
      prop.type = kXuiPropTypeString;
      prop.text = value.text.c_str();
      break;
    default:
      return;
  }
  uint32_t id = 0;
  if (uiXuiObjectGetPropertyId(element->Outer(), name.c_str(), &id) >= 0 && id < 0x10000u) {
    uiXuiObjectSetProperty(element->Outer(), id, 0, &prop);
    return;
  }
  SetValue(element, name, prop);
}

// The element's timeline: its named frames, a goto's target given as the frame of the named frame it names (0 when
// none has that name), the length the last named frame or keyframe.
void ApplyTimeline(Element* element, const uiXuiPackageTimeline_s& source) {
  auto timeline = std::make_unique<uiXuiTimeline_s>();
  timeline->element = element;
  for (const uiXuiPackageSubTimeline_s& sub : source.subTimelines) {
    for (const uiXuiPackageKeyFrame_s& key : sub.keys) {
      timeline->length = std::max(timeline->length, key.frame);
    }
  }
  timeline->names.reserve(source.namedFrames.size());
  for (const uiXuiPackageNamedFrame_s& frame : source.namedFrames) {
    timeline->names.push_back(frame.name);
    uiXuiNamedFrame_s named{};
    named.time = frame.frame;
    named.command = frame.command;
    for (const uiXuiPackageNamedFrame_s& other : source.namedFrames) {
      if (!frame.target.empty() && other.name == frame.target) {
        named.target = other.frame;
        break;
      }
    }
    timeline->namedFrames.push_back(named);
    timeline->length = std::max(timeline->length, named.time);
  }
  for (size_t index = 0; index < timeline->names.size(); ++index) {
    timeline->namedFrames[index].name = timeline->names[index].c_str();
  }
  timeline->subTimelines = source.subTimelines;
  element->timeline = std::move(timeline);
}

// The value a path names inside an object or indexed property ("Fill.Gradient.StopColor[1]"); null when the element
// sets nothing there.
Value* FindObjectValue(std::vector<uiXuiPackageProp_s>& props, std::u16string_view path) {
  const size_t dot = path.find(u'.');
  std::u16string_view name = path.substr(0, dot);
  size_t index = 0;
  if (const size_t bracket = name.find(u'['); bracket != std::u16string_view::npos) {
    for (const char16_t digit : name.substr(bracket + 1)) {
      if (digit >= u'0' && digit <= u'9') {
        index = index * 10 + static_cast<size_t>(digit - u'0');
      }
    }
    name = name.substr(0, bracket);
  }
  for (uiXuiPackageProp_s& prop : props) {
    if (prop.name == name && index < prop.values.size()) {
      return dot == std::u16string_view::npos ? &prop.values[index] : FindObjectValue(prop.values[index].object, path.substr(dot + 1));
    }
  }
  return nullptr;
}

}  // namespace

void SetPackageValue(Element* element, std::u16string_view path, const Value& value) {
  if (path.find_first_of(u".[") != std::u16string_view::npos) {
    if (Value* at = FindObjectValue(element->objects, path)) {
      *at = value;
    }
  } else if (!ApplyKnownProp(element, path, value)) {
    ApplyOtherProp(element, std::u16string(path), value);
  }
}

Element* MakeTree(const uiXuiPackageNode_s& node, std::string_view file) {
  uiXuiClass_s* xuiClass = nullptr;
  if (const uiXuiPackageProp_s* override = node.Find(u"ClassOverride")) {
    if (const Value* value = Single(*override); value != nullptr && value->type == ValueType::String) {
      xuiClass = uiXuiFindClass(value->text.c_str());
    }
  }
  if (xuiClass == nullptr) {
    xuiClass = uiXuiFindClass(node.className.c_str());
  }
  if (xuiClass == nullptr) {
    platform::LogWarn("ui: scene {}: no class {}; the element is made as an XuiElement", file, ToNarrow(node.className));
    xuiClass = BuiltIn(BuiltInKind::kElement);
  }
  Element* element = CreateElement(xuiClass);
  if (element == nullptr) {
    return nullptr;
  }
  for (const uiXuiPackageProp_s& prop : node.props) {
    const Value* value = Single(prop);
    if (value == nullptr || prop.name == u"ClassOverride") {
      continue;
    }
    if (value->type == ValueType::Object || value->type == ValueType::Figure) {
      element->objects.push_back(prop);
      continue;
    }
    if (!ApplyKnownProp(element, prop.name, *value)) {
      ApplyOtherProp(element, prop.name, *value);
    }
  }
  if (node.hasTimeline) {
    ApplyTimeline(element, node.timeline);
    // An element made from a scene file or a skin's visual starts playing its whole timeline at once, looping, as
    // Xui::_XuiCreateObjectFromData (826B1080) played every timeline it made for XuiLoadFromBinary and for a control's
    // visual (XUITimeline::Play with 0, 0, -1, loop). Its named frames' commands then hold it where they stop, and the
    // ranges the game or a transition plays later replace it; what nobody plays, such as the pip border's tabs, loops.
    Play(element->timeline.get(), 0, 0, -1, true);
  }
  for (const uiXuiPackageNode_s& child : node.children) {
    if (Element* made = MakeTree(child, file)) {
      AddChild(element, made);
    }
  }
  if (ElementIsA(element, BuiltIn(BuiltInKind::kControl))) {
    AttachVisual(element);
  }
  return element;
}

const uiXuiPackageXur_s* FindPackageFile(std::u16string_view url, std::u16string_view file) {
  const size_t scheme = url.find(u"://");
  if (scheme == std::u16string_view::npos || !SameNameIgnoringCase(url.substr(0, scheme), u"memory")) {
    return nullptr;
  }
  uint64_t address = 0;
  uint32_t size = 0;
  std::u16string_view inUrl;
  if (!ParseMemory(url.substr(scheme + 3), &address, &size, &inUrl) || address == 0) {
    return nullptr;
  }
  const auto* package = reinterpret_cast<const uiXuiPackageData_s*>(static_cast<uintptr_t>(address));
  return package->Find(file.empty() ? inUrl : file);
}

Element* LoadSceneTree(std::u16string_view basePath, std::u16string_view scenePath) {
  const uiXuiPackageXur_s* xur = FindPackageFile(basePath, scenePath);
  return xur != nullptr ? MakeTree(xur->root, ToNarrow(xur->file)) : nullptr;
}

}  // namespace detip::native::ui::runtime
