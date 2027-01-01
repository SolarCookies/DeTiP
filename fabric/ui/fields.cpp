#include "fabric/ui/fields.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <cstring>
#include <format>
#include <iterator>
#include <optional>

#include "fabric/names.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

using content::Container;
using content::PropertyType;
using content::ValueType;

// Values nested deeper than this aren't opened: a struct may hold itself.
constexpr int kMaxDepth = 12;
// A list longer than this starts closed.
constexpr size_t kOpenElements = 12;
constexpr size_t kSummaryLength = 60;
constexpr float kNumberSpeed = 0.02f;
constexpr const char* kNumberFormat = "%.6g";

struct TypeShown {
  PropertyType type;
  const char* label;
};
constexpr TypeShown kTypes[] = {
    {PropertyType::kBool, "Yes or no"}, {PropertyType::kInt, "Whole number"}, {PropertyType::kFloat, "Number"}, {PropertyType::kString, "String (as it is)"}, {PropertyType::kText, "Text (translated)"},
    {PropertyType::kAsset, "Asset"}, {PropertyType::kEnum, "Enum"}, {PropertyType::kStruct, "Struct"}, {PropertyType::kJson, "Anything"},
};
struct ContainerShown {
  Container container;
  const char* label;
};
constexpr ContainerShown kContainers[] = {{Container::kSingle, "One value"}, {Container::kArray, "A list"}, {Container::kMap, "Values by key"}};

const char* TypeLabel(PropertyType type) { return std::find_if(std::begin(kTypes), std::end(kTypes), [type](const TypeShown& shown) { return shown.type == type; })->label; }

// "#A0DDFF" or "#A0DDFF80" as a colour, or none.
std::optional<ImVec4> ColourOf(std::string_view text) {
  if ((text.size() != 7 && text.size() != 9) || text[0] != '#' || !std::all_of(text.begin() + 1, text.end(), [](unsigned char c) { return std::isxdigit(c); })) return std::nullopt;
  const auto part = [text](size_t i) { return i < text.size() ? static_cast<float>(std::stoi(std::string(text.substr(i, 2)), nullptr, 16)) / 255.0f : 1.0f; };
  return ImVec4(part(1), part(3), part(5), part(7));
}

std::string HexOf(const ImVec4& colour, bool alpha) {
  const auto part = [](float value) { return static_cast<int>(std::clamp(value, 0.0f, 1.0f) * 255.0f + 0.5f); };
  std::string text = std::format("#{:02X}{:02X}{:02X}", part(colour.x), part(colour.y), part(colour.z));
  return alpha ? text + std::format("{:02X}", part(colour.w)) : text;
}

// The button at a row's right end: what can be done with the row besides changing its value. Its room is kept on every
// row, so the fields line up.
float ActionButtonWidth() { return ImGui::CalcTextSize("...").x + ImGui::GetStyle().FramePadding.x * 2.0f; }
float ActionWidth() { return ActionButtonWidth() + ImGui::GetStyle().ItemInnerSpacing.x; }

RowAction DrawActions(const Row& row) {
  if (!row.set && !row.element) return RowAction::kNone;
  ImGui::SameLine(0.0f, 0.0f);
  const float width = row.element ? ActionButtonWidth() : ImGui::GetFrameHeight();
  ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(ImGui::GetContentRegionAvail().x - width, 0.0f));
  RowAction action = RowAction::kNone;
  if (!row.element) {
    if (ImGui::ArrowButton("##reset", ImGuiDir_Left)) action = RowAction::kReset;
    ImGui::SetItemTooltip("Back to its default");
    return action;
  }
  if (ImGui::Button("...##actions")) ImGui::OpenPopup("actions");
  if (ImGui::BeginPopup("actions")) {
    if (ImGui::MenuItem("Move up", nullptr, false, !row.first)) action = RowAction::kUp;
    if (ImGui::MenuItem("Move down", nullptr, false, !row.last)) action = RowAction::kDown;
    if (ImGui::MenuItem("Duplicate")) action = RowAction::kDuplicate;
    if (ImGui::MenuItem("Remove")) action = RowAction::kRemove;
    ImGui::EndPopup();
  }
  return action;
}

bool EditKey(FieldContext& context, const Row& row);

// Starts a row: its label, or its key's field, in the first column. For one with rows inside it, whether it's open.
bool StartRow(FieldContext& context, const Row& row, bool opens, bool open_at_first, bool* key_changed = nullptr) {
  ImGui::TableNextRow();
  ImGui::TableNextColumn();
  ImGui::AlignTextToFramePadding();
  bool open = false;
  const std::string label(row.label);
  if (row.set) ImGui::PushStyleColor(ImGuiCol_Text, look::kSet);
  if (opens) {
    if (context.open_all) ImGui::SetNextItemOpen(*context.open_all);
    const ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_FramePadding | (row.key ? 0 : ImGuiTreeNodeFlags_SpanAvailWidth) | (open_at_first ? ImGuiTreeNodeFlags_DefaultOpen : 0);
    open = ImGui::TreeNodeEx("##open", flags, "%s", row.key ? "" : label.c_str());
  } else {
    // In line with the names of the rows that open.
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + (row.key ? 0.0f : ImGui::GetTreeNodeToLabelSpacing()));
    if (!row.key) ImGui::TextUnformatted(label.c_str());
  }
  if (row.set) ImGui::PopStyleColor();
  if (!row.help.empty() && !row.key) ImGui::SetItemTooltip("%.*s", static_cast<int>(row.help.size()), row.help.data());
  if (row.key) {
    if (opens) ImGui::SameLine();
    ImGui::SetNextItemWidth(-FLT_MIN);
    const bool changed = EditKey(context, row);
    if (key_changed) *key_changed = changed;
  }
  ImGui::TableNextColumn();
  return open;
}

// One number, yes or no, text, asset or enum value. `value` is written when it changed.
bool EditSimple(FieldContext& context, const char* id, const ValueType& type, Json& value) {
  switch (type.type) {
    case PropertyType::kBool: {
      bool on = value.get<bool>();
      if (!ImGui::Checkbox(id, &on)) return false;
      value = on;
      return true;
    }
    case PropertyType::kInt: {
      int64_t number = value.get<int64_t>();
      constexpr int64_t kStep = 1;
      if (!ImGui::InputScalar(id, ImGuiDataType_S64, &number, &kStep)) return false;
      value = number;
      return true;
    }
    case PropertyType::kFloat: {
      double number = value.get<double>();
      if (!ImGui::DragScalar(id, ImGuiDataType_Double, &number, kNumberSpeed, nullptr, nullptr, kNumberFormat, ImGuiSliderFlags_NoRoundToFormat)) return false;
      value = number;
      return true;
    }
    default: break;
  }
  std::string text = value.is_string() ? value.get<std::string>() : std::string();
  bool changed = false;
  if (type.type == PropertyType::kAsset) changed = EditAsset(context, id, text, type.of);
  else if (type.type == PropertyType::kEnum) changed = EditEnum(context, id, text, type.of);
  else if (type.type == PropertyType::kText) changed = InputText(id, text);
  else changed = EditString(context, id, text, type.of);
  if (!changed) return false;
  if (type.type == PropertyType::kAsset && text.empty()) value = nullptr;
  else value = text;
  return true;
}

// Whether a value can be shown by its type's own field, whatever it names.
bool Fits(const ValueType& type, const Json& value) {
  if (type.container == Container::kArray) return value.is_array();
  if (type.container == Container::kMap) return value.is_array() && std::all_of(value.begin(), value.end(), [](const Json& pair) { return pair.is_array() && pair.size() == 2; });
  switch (type.type) {
    case PropertyType::kBool: return value.is_boolean();
    case PropertyType::kInt: return value.is_number_integer();
    case PropertyType::kFloat: return value.is_number();
    case PropertyType::kString:
    case PropertyType::kText:
    case PropertyType::kEnum: return value.is_string();
    case PropertyType::kAsset: return value.is_string() || value.is_null();
    case PropertyType::kStruct: return value.is_object() || value.is_null();
    case PropertyType::kJson: return true;
  }
  return false;
}

bool EditKey(FieldContext& context, const Row& row) {
  if (Fits(*row.key_type, *row.key)) return EditSimple(context, "##key", *row.key_type, *row.key);
  ColourText(look::kError, row.key->dump());
  return false;
}

Json EmptyOf(FieldContext& context, const ValueType& type) { return context.workspace.DefaultOf({.type = type}); }

// A value that doesn't fit its type, with a button to have an empty one instead.
RowEdit EditWrong(FieldContext& context, const Row& row, const ValueType& type, Json& value) {
  StartRow(context, row, false, false);
  ColourText(look::kError, "This isn't " + content::Describe(type) + ": " + Summary(value));
  RowEdit edit;
  if (ImGui::SmallButton("Replace it")) {
    value = EmptyOf(context, type);
    edit.changed = true;
  }
  edit.action = DrawActions(row);
  return edit;
}

RowEdit EditList(FieldContext& context, const Row& row, const ValueType& type, Json& value) {
  RowEdit edit;
  const ValueType element = content::ElementType(type);
  if (!BeginGroup(context, row, Summary(value), &edit.action, value.size() <= kOpenElements)) return edit;
  edit.changed = EditElements(context, value, "Add", [&](const Row& one, Json& held, size_t) { return EditRow(context, one, element, held); }, [&] { return EmptyOf(context, element); });
  EndGroup(context);
  return edit;
}

// A key no entry of the map has yet.
Json FreeKey(FieldContext& context, const ValueType& type, const Json& map) {
  const auto taken = [&map](const Json& key) { return std::any_of(map.begin(), map.end(), [&key](const Json& pair) { return pair[0] == key; }); };
  Json key = EmptyOf(context, type);
  if (type.type == PropertyType::kInt) {
    for (int64_t number = 0; taken(key); ++number) key = number;
  } else if (type.type == PropertyType::kBool) {
    if (taken(key)) key = !key.get<bool>();
  } else if (type.type == PropertyType::kEnum) {
    const content::Enum* values = context.workspace.FindEnum(type.of);
    for (size_t i = 0; values && taken(key) && i < values->values.size(); ++i) key = values->values[i].name;
  } else if (type.type == PropertyType::kString) {
    key = FreeName("Key", [&taken](const std::string& name) { return taken(Json(name)); });
  }
  return key;
}

RowEdit EditMap(FieldContext& context, const Row& row, const ValueType& type, Json& value) {
  RowEdit edit;
  const ValueType key_type = content::KeyType(type);
  const ValueType element = content::ElementType(type);
  if (!BeginGroup(context, row, Summary(value), &edit.action, value.size() <= kOpenElements)) return edit;
  const auto draw = [&](Row one, Json& pair, size_t i) {
    one.key = &pair[0];
    one.key_type = &key_type;
    RowEdit entry = EditRow(context, one, element, pair[1]);
    if (std::any_of(value.begin(), value.begin() + static_cast<ptrdiff_t>(i), [&pair](const Json& other) { return other[0] == pair[0]; })) ColourText(look::kError, "This key is there twice");
    return entry;
  };
  edit.changed = EditElements(context, value, "Add an entry", draw, [&] { return Json::array({FreeKey(context, key_type, value), EmptyOf(context, element)}); });
  EndGroup(context);
  return edit;
}

RowEdit EditStruct(FieldContext& context, const Row& row, const ValueType& type, Json& value) {
  RowEdit edit;
  const content::Struct* shape = context.workspace.FindStruct(type.of);
  if (!shape) {
    StartRow(context, row, false, false);
    ColourText(look::kError, "There is no struct " + type.of);
    edit.action = DrawActions(row);
    return edit;
  }
  Row shown = row;
  if (shown.help.empty()) shown.help = shape->help;
  if (!BeginGroup(context, shown, Summary(value), &edit.action, context.depth < 2)) return edit;
  Json held = value.is_object() ? Json() : Json::object();
  Json& object = value.is_object() ? value : held;
  if (EditMembers(context, object, shape->fields)) {
    if (!value.is_object()) value = std::move(held);
    edit.changed = true;
  }
  EndGroup(context);
  return edit;
}

// The types a free value can have.
struct FreeType {
  const char* label;
  Json empty;
};
const std::vector<FreeType>& FreeTypes() {
  static const std::vector<FreeType> types = {{"Text", ""}, {"Number", 0}, {"Yes or no", false}, {"List", Json::array()}, {"Object", Json::object()}, {"Nothing", nullptr}};
  return types;
}

// The menu that gives a free value another type.
bool PickFreeType(Json& value) {
  bool changed = false;
  if (!ImGui::BeginPopup("type")) return false;
  for (const FreeType& type : FreeTypes()) {
    if (!ImGui::MenuItem(type.label)) continue;
    value = type.empty;
    changed = true;
  }
  ImGui::EndPopup();
  return changed;
}

bool FreeTypeButton(Json& value) {
  if (ImGui::SmallButton("Type")) ImGui::OpenPopup("type");
  ImGui::SetItemTooltip("Make it another kind of value");
  return PickFreeType(value);
}

}  // namespace

bool Dropped(const char* payload, const std::function<bool(const std::string& text)>& takes, std::string& dropped) {
  if (!ImGui::BeginDragDropTarget()) return false;
  bool taken = false;
  // Asked as it hovers, so only a field that takes it lights up.
  const ImGuiPayload* held = ImGui::GetDragDropPayload();
  if (held && held->IsDataType(payload)) {
    const std::string text(static_cast<const char*>(held->Data), static_cast<size_t>(held->DataSize));
    if (takes(text) && ImGui::AcceptDragDropPayload(payload)) {
      dropped = text;
      taken = true;
    }
  }
  ImGui::EndDragDropTarget();
  return taken;
}

std::string Summary(const Json& value) {
  if (value.is_null()) return "None";
  if (value.is_array()) return value.empty() ? "Empty" : std::to_string(value.size()) + (value.size() == 1 ? " entry" : " entries");
  std::string text;
  if (value.is_object()) {
    for (const auto& [name, held] : value.items()) {
      if (held.is_structured() || held.is_null()) continue;
      text += (text.empty() ? "" : ", ") + name + " " + (held.is_string() ? held.get<std::string>() : held.dump());
      if (text.size() > kSummaryLength) break;
    }
    if (text.empty()) text = value.empty() ? "" : std::to_string(value.size()) + (value.size() == 1 ? " value" : " values");
  } else {
    text = value.is_string() ? value.get<std::string>() : value.dump();
  }
  if (text.size() > kSummaryLength) text = text.substr(0, kSummaryLength) + "...";
  return text;
}

bool BeginGroup(FieldContext& context, const Row& row, std::string_view summary, RowAction* action, bool open_at_first) {
  const bool open = StartRow(context, row, true, open_at_first);
  ImGui::TextDisabled("%.*s", static_cast<int>(summary.size()), summary.data());
  const RowAction asked = DrawActions(row);
  if (action) *action = asked;
  if (open) ++context.depth;
  return open;
}

void EndGroup(FieldContext& context) {
  --context.depth;
  ImGui::TreePop();
}

RowEdit EditRow(FieldContext& context, const Row& row, const ValueType& type, Json& value) {
  if (type.container == Container::kSingle && type.type == PropertyType::kJson) return EditJsonRow(context, row, value);
  if (!Fits(type, value)) return EditWrong(context, row, type, value);
  const bool holds_more = type.container != Container::kSingle || type.type == PropertyType::kStruct;
  if (holds_more && context.depth >= kMaxDepth) {
    StartRow(context, row, false, false);
    DimText("Nested too deep to show");
    return {};
  }
  if (type.container == Container::kArray) return EditList(context, row, type, value);
  if (type.container == Container::kMap) return EditMap(context, row, type, value);
  if (type.type == PropertyType::kStruct) return EditStruct(context, row, type, value);
  return EditField(context, row, [&] { return EditSimple(context, "##value", type, value); });
}

RowEdit EditField(FieldContext& context, const Row& row, const std::function<bool()>& field) {
  RowEdit edit;
  bool key_changed = false;
  StartRow(context, row, false, false, &key_changed);
  // The field, then the button at the end of the row.
  ImGui::BeginGroup();
  ImGui::PushItemWidth(-ActionWidth());
  edit.changed = field() || key_changed;
  ImGui::PopItemWidth();
  ImGui::EndGroup();
  edit.action = DrawActions(row);
  return edit;
}

RowEdit EditJsonRow(FieldContext& context, const Row& row, Json& value) {
  RowEdit edit;
  if (value.is_structured() && context.depth < kMaxDepth) {
    const bool open = StartRow(context, row, true, value.size() <= kOpenElements && context.depth < 3);
    ImGui::TextDisabled("%s", Summary(value).c_str());
    ImGui::SameLine();
    const bool replaced = FreeTypeButton(value);
    edit.action = DrawActions(row);
    if (open) {
      ++context.depth;
      if (!replaced && value.is_object()) edit.changed = EditFreeMembers(context, value);
      if (!replaced && value.is_array()) edit.changed = EditElements(context, value, "Add", [&](const Row& one, Json& held, size_t) { return EditJsonRow(context, one, held); }, [&value] { return value.empty() ? Json("") : value.back(); });
      EndGroup(context);
    }
    edit.changed |= replaced;
    return edit;
  }
  StartRow(context, row, false, false);
  ImGui::BeginGroup();
  const float type_width = ImGui::CalcTextSize("Type").x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x;
  ImGui::PushItemWidth(-ActionWidth() - type_width);
  ValueType type;
  if (value.is_boolean()) type.type = PropertyType::kBool;
  else if (value.is_number_integer()) type.type = PropertyType::kInt;
  else if (value.is_number()) type.type = PropertyType::kFloat;
  else type.type = PropertyType::kString;
  if (value.is_null()) DimText("Nothing");
  else edit.changed = EditSimple(context, "##value", type, value);
  ImGui::PopItemWidth();
  ImGui::SameLine();
  edit.changed |= FreeTypeButton(value);
  ImGui::EndGroup();
  edit.action = DrawActions(row);
  return edit;
}

bool EditElements(FieldContext&, Json& list, std::string_view add, const std::function<RowEdit(const Row& row, Json& element, size_t i)>& edit, const std::function<Json()>& make) {
  bool changed = false;
  RowAction action = RowAction::kNone;
  size_t at = 0;
  for (size_t i = 0; i < list.size(); ++i) {
    ImGui::PushID(static_cast<int>(i));
    const std::string label = std::to_string(i + 1);
    const RowEdit one = edit({.label = label, .element = true, .first = i == 0, .last = i + 1 == list.size()}, list[i], i);
    ImGui::PopID();
    changed |= one.changed;
    if (one.action == RowAction::kNone) continue;
    action = one.action;
    at = i;
  }
  changed |= ApplyRowAction(action, at, list);
  FieldRow("");
  if (ImGui::Button(std::string(add).c_str())) {
    list.push_back(make());
    changed = true;
  }
  return changed;
}

bool EditFreeMembers(FieldContext& context, Json& object, std::string_view hidden) {
  bool changed = false;
  std::string removed;
  for (auto& [name, value] : object.items()) {
    if (Same(name, hidden)) continue;
    ImGui::PushID(name.c_str());
    const std::string label = Readable(name);
    const RowEdit edit = EditJsonRow(context, {.label = label, .element = true, .first = true, .last = true}, value);
    if (edit.action == RowAction::kRemove) removed = name;
    changed |= edit.changed;
    ImGui::PopID();
  }
  if (!removed.empty()) {
    object.erase(removed);
    changed = true;
  }
  FieldRow("");
  // The name typed is kept by ImGui under this place's id until it's added.
  static std::string typed;
  static ImGuiID typing = 0;
  const ImGuiID here = ImGui::GetID("##name");
  std::string name = typing == here ? typed : std::string();
  ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.6f);
  const bool entered = InputString("##name", name, "Name of a value to add", ImGuiInputTextFlags_EnterReturnsTrue);
  if (ImGui::IsItemActive()) {
    typing = here;
    typed = name;
  }
  ImGui::SameLine();
  ImGui::BeginDisabled(name.empty() || object.contains(name));
  if (ImGui::Button("Add") || (entered && !name.empty() && !object.contains(name))) {
    object[name] = "";
    typed.clear();
    changed = true;
  }
  ImGui::EndDisabled();
  return changed;
}

bool EditMember(FieldContext& context, Json& object, const content::Property& property, std::string_view label) {
  ImGui::PushID(property.name.c_str());
  const std::string shown = label.empty() ? Readable(property.name) : std::string(label);
  Json* held = FindMember(object, property.name);
  Json standing = held ? Json() : context.workspace.DefaultOf(property);
  const RowEdit edit = EditRow(context, {.label = shown, .help = property.help, .set = held != nullptr}, property.type, held ? *held : standing);
  ImGui::PopID();
  if (edit.action == RowAction::kReset) {
    for (auto member = object.begin(); member != object.end(); ++member) {
      if (!Same(member.key(), property.name)) continue;
      object.erase(member);
      break;
    }
    return true;
  }
  if (edit.changed && !held) object[property.name] = std::move(standing);
  return edit.changed;
}

bool EditMembers(FieldContext& context, Json& object, const std::vector<content::Property>& properties) {
  bool changed = false;
  for (const content::Property& property : properties) changed |= EditMember(context, object, property);
  std::string removed;
  for (const auto& [name, value] : object.items()) {
    if (std::any_of(properties.begin(), properties.end(), [&name](const content::Property& known) { return Same(known.name, name); })) continue;
    ImGui::PushID(name.c_str());
    FieldRow(Readable(name));
    ColourText(look::kWarning, "Nothing has this value any more: " + Summary(value));
    if (ImGui::SmallButton("Remove it")) removed = name;
    ImGui::PopID();
  }
  if (removed.empty()) return changed;
  object.erase(removed);
  return true;
}

bool EditAsset(FieldContext& context, const char* id, std::string& path, std::string_view of) {
  Workspace& workspace = context.workspace;
  ImGui::PushID(id);
  const auto offered = [&] { return AsChoices(workspace.AssetsOfClass(context.mod, of)); };
  const bool there = path.empty() || workspace.Exists(path);
  const auto asset = path.empty() ? nullptr : workspace.Find(path);
  const float gap = ImGui::GetStyle().ItemInnerSpacing.x;
  const float whole = ImGui::CalcItemWidth();
  // A texture shows its picture, small.
  if (asset && asset->built_in == content::AssetKind::kTexture) {
    if (const std::optional<Shown> picture = context.pictures.OfTexture(asset->file)) {
      const float side = ImGui::GetFrameHeight();
      DrawPicture(*ImGui::GetWindowDrawList(), *picture, ImGui::GetCursorScreenPos(), side);
      ImGui::Dummy(ImVec2(side, side));
      ImGui::SameLine(0.0f, gap);
    }
  }
  const float open_width = asset ? ImGui::CalcTextSize("Open").x + ImGui::GetStyle().FramePadding.x * 2.0f + gap : 0.0f;
  const float used = asset && asset->built_in == content::AssetKind::kTexture ? ImGui::GetFrameHeight() + gap : 0.0f;
  ImGui::SetNextItemWidth(std::max(whole - open_width - used, ImGui::GetFrameHeight() * 3.0f));
  bool changed = Picker("##pick", path.empty() ? std::string_view("None") : std::string_view(path), path, offered, {.none = "None", .wrong = !there || !workspace.MayUse(context.mod, path)});
  if (!there) ImGui::SetItemTooltip("Nothing is at %s", path.c_str());
  else if (!workspace.MayUse(context.mod, path)) ImGui::SetItemTooltip("%s doesn't depend on %s, so it can't use it", context.mod.c_str(), std::string(ModOf(path)).c_str());
  const auto takes = [&](const std::string& dropped) {
    const std::vector<std::string> paths = workspace.AssetsOfClass(context.mod, of);
    return std::any_of(paths.begin(), paths.end(), [&dropped](const std::string& known) { return Same(known, dropped); });
  };
  changed |= Dropped(kAssetPayload, takes, path);
  if (asset && context.open) {
    ImGui::SameLine(0.0f, gap);
    if (ImGui::Button("Open")) context.open(asset->path);
  }
  ImGui::PopID();
  return changed;
}

bool EditEnum(FieldContext& context, const char* id, std::string& name, std::string_view of) {
  const content::Enum* values = context.workspace.FindEnum(of);
  if (!values) {
    ColourText(look::kError, "There is no enum " + std::string(of));
    return false;
  }
  const auto shown = [](const content::EnumValue& value) { return value.display.empty() ? value.name : value.display; };
  const auto held = std::find_if(values->values.begin(), values->values.end(), [&name](const content::EnumValue& value) { return Same(value.name, name); });
  const bool known = held != values->values.end();
  const auto choices = [&] {
    std::vector<content::StringChoice> list;
    for (const content::EnumValue& value : values->values) list.push_back({.value = value.name, .label = value.display});
    return list;
  };
  const bool changed = Picker(id, known ? shown(*held) : name, name, choices, {.wrong = !known});
  if (!known) ImGui::SetItemTooltip("%s has no value %s", std::string(of).c_str(), name.c_str());
  else if (!held->help.empty()) ImGui::SetItemTooltip("%s", held->help.c_str());
  return changed;
}

bool EditString(FieldContext& context, const char* id, std::string& text, std::string_view of) {
  if (!of.empty()) {
    const std::string label = content::StringChoiceLabel(of, text);
    const bool changed = Picker(id, text.empty() ? std::string_view("None") : label.empty() ? std::string_view(text) : std::string_view(label), text, [of] { return content::LabelledStringChoices(of); }, {.none = "None", .free = true});
    if (!label.empty() && label != text) ImGui::SetItemTooltip("%s", text.c_str());
    std::string dropped;
    if (!Dropped(kAssetPayload, [of](const std::string& path) { const std::vector<std::string> all = content::StringChoices(of); return std::find(all.begin(), all.end(), path) != all.end(); }, dropped)) return changed;
    text = dropped;
    return true;
  }
  bool changed = false;
  const float whole = ImGui::CalcItemWidth();
  float used = 0.0f;
  if (std::optional<ImVec4> colour = ColourOf(text)) {
    ImGui::PushID(id);
    const bool alpha = text.size() == 9;
    if (ImGui::ColorEdit4("##colour", &colour->x, ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | (alpha ? ImGuiColorEditFlags_AlphaBar : ImGuiColorEditFlags_NoAlpha))) {
      text = HexOf(*colour, alpha);
      changed = true;
    }
    ImGui::PopID();
    used = ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x;
    ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
  }
  ImGui::SetNextItemWidth(std::max(whole - used, ImGui::GetFrameHeight()));
  changed |= InputString(id, text);
  const auto anything = [](const std::string&) { return true; };
  changed |= Dropped(kLibraryPayload, anything, text);
  changed |= Dropped(kAssetPayload, anything, text);
  return changed;
}

namespace {

// What a type or a map's key names: an enum, a struct, a class, or a table a string is a row of.
bool EditNamed(FieldContext& context, PropertyType type, std::string& of) {
  Workspace& workspace = context.workspace;
  switch (type) {
    case PropertyType::kEnum: return Picker("##of", of.empty() ? "Pick an enum" : of, of, [&] { return AsChoices(workspace.Enums(context.mod)); }, {.wrong = !workspace.FindEnum(of)});
    case PropertyType::kStruct: return Picker("##of", of.empty() ? "Pick a struct" : of, of, [&] { return AsChoices(workspace.Structs(context.mod)); }, {.wrong = !workspace.FindStruct(of)});
    case PropertyType::kAsset: return Picker("##of", of.empty() ? "Any asset" : of, of, [&] { return AsChoices(workspace.Classes(context.mod)); }, {.none = "Any asset", .wrong = !of.empty() && !workspace.Exists(of)});
    case PropertyType::kString: return Picker("##of", of.empty() ? "Any string" : of, of, [&] { return AsChoices(workspace.StringSources(context.mod)); }, {.none = "Any string", .free = true});
    default: return false;
  }
}

bool NamesSomething(PropertyType type) { return type == PropertyType::kEnum || type == PropertyType::kStruct || type == PropertyType::kAsset || type == PropertyType::kString; }

bool EditPropertyType(const char* id, PropertyType& type, const std::function<bool(PropertyType)>& offered) {
  bool changed = false;
  ImGui::SetNextItemWidth(-FLT_MIN);
  if (!ImGui::BeginCombo(id, TypeLabel(type))) return false;
  for (const TypeShown& shown : kTypes) {
    if (!offered(shown.type) || !ImGui::Selectable(shown.label, shown.type == type)) continue;
    changed = shown.type != type;
    type = shown.type;
  }
  ImGui::EndCombo();
  return changed;
}

}  // namespace

bool EditTypeRows(FieldContext& context, ValueType& type) {
  bool changed = false;
  FieldRow("Type");
  if (EditPropertyType("##type", type.type, [](PropertyType) { return true; })) {
    type.of.clear();
    changed = true;
  }
  if (NamesSomething(type.type)) {
    FieldRow("Of", "Which enum, struct or class it is; for a string, the list or table it is picked from");
    changed |= EditNamed(context, type.type, type.of);
  }
  FieldRow("Holds");
  const auto container = std::find_if(std::begin(kContainers), std::end(kContainers), [&type](const ContainerShown& shown) { return shown.container == type.container; });
  if (ImGui::BeginCombo("##container", container->label)) {
    for (const ContainerShown& shown : kContainers) {
      if (!ImGui::Selectable(shown.label, shown.container == type.container)) continue;
      changed |= shown.container != type.container;
      type.container = shown.container;
    }
    ImGui::EndCombo();
  }
  if (type.container != Container::kMap) return changed;
  FieldRow("Key");
  if (EditPropertyType("##key", type.key, content::CanBeKey)) {
    type.key_of.clear();
    changed = true;
  }
  if (!NamesSomething(type.key)) return changed;
  FieldRow("Key of");
  ImGui::PushID("key");
  changed |= EditNamed(context, type.key, type.key_of);
  ImGui::PopID();
  return changed;
}

}  // namespace detip::native::fabric::ui
