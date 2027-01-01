#include "fabric/ui/shapes.h"

#include <algorithm>
#include <cfloat>
#include <map>
#include <utility>

#include "fabric/names.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

constexpr size_t kOpenElements = 12;  // a longer list starts closed
constexpr int kOpenDepth = 4;

std::map<std::string, ShapeRef, std::less<>>& Shapes() {
  static std::map<std::string, ShapeRef, std::less<>> shapes;
  return shapes;
}

std::string KeyOf(std::string_view asset_kind, std::string_view field) { return Lower(asset_kind) + "." + Lower(field); }

bool Fits(const Shape& shape, const Json& value) {
  switch (shape.kind) {
    case Shape::Kind::kValue: return true;  // EditRow says what is wrong with it
    case Shape::Kind::kText: return value.is_string();
    case Shape::Kind::kObject:
    case Shape::Kind::kMap: return value.is_object() || value.is_null();
    case Shape::Kind::kList: return value.is_array() || value.is_null();
    case Shape::Kind::kForms: return value.is_null() || std::any_of(shape.forms.begin(), shape.forms.end(), [&value](const ShapeForm& form) { return form.is(value); });
  }
  return false;
}

bool IsShown(const ShapeField& field, const Shape& shape, const Json& object) {
  if (field.when.empty()) return true;
  const std::string selected = TextMember(object, shape.selector);
  return std::any_of(field.when.begin(), field.when.end(), [&selected](const std::string& one) { return Same(one, selected); });
}

// The members of an object the shape has no field for, which can only be edited as they are and removed.
bool EditOthers(FieldContext& context, const Shape& shape, Json& object) {
  bool changed = false;
  std::string removed;
  for (auto& [name, value] : object.items()) {
    if (std::any_of(shape.fields.begin(), shape.fields.end(), [&](const ShapeField& field) { return Same(field.name, name) && IsShown(field, shape, object); })) continue;
    ImGui::PushID(name.c_str());
    const RowEdit edit = EditJsonRow(context, {.label = name, .help = "Nothing here has a value of this name. It is kept as it is", .set = true}, value);
    ImGui::PopID();
    changed |= edit.changed;
    if (edit.action == RowAction::kReset) removed = name;
  }
  if (removed.empty()) return changed;
  object.erase(removed);
  return true;
}

RowEdit EditObject(FieldContext& context, const Row& row, const Shape& shape, Json& value) {
  RowEdit edit;
  if (!BeginGroup(context, row, Summary(value), &edit.action, context.depth < kOpenDepth)) return edit;
  Json object = value.is_object() ? value : Json::object();
  for (const ShapeField& field : shape.fields) {
    if (IsShown(field, shape, object)) edit.changed |= EditShapedMember(context, object, field);
  }
  edit.changed |= EditOthers(context, shape, object);
  if (edit.changed) value = std::move(object);
  EndGroup(context);
  return edit;
}

RowEdit EditList(FieldContext& context, const Row& row, const Shape& shape, Json& value) {
  RowEdit edit;
  if (!BeginGroup(context, row, Summary(value.is_null() ? Json::array() : value), &edit.action, value.size() <= kOpenElements && context.depth < kOpenDepth)) return edit;
  Json list = value.is_array() ? value : Json::array();
  edit.changed = EditElements(context, list, "Add " + shape.noun, [&](const Row& one, Json& held, size_t) { return EditShape(context, one, *shape.inside, held); }, [&shape] { return shape.start; });
  if (edit.changed) value = std::move(list);
  EndGroup(context);
  return edit;
}

RowEdit EditMap(FieldContext& context, const Row& row, const Shape& shape, Json& value) {
  RowEdit edit;
  if (!BeginGroup(context, row, Summary(value.is_null() ? Json::object() : value), &edit.action, value.size() <= kOpenElements && context.depth < kOpenDepth)) return edit;
  Json map = value.is_object() ? value : Json::object();
  std::string removed;
  for (auto& [name, held] : map.items()) {
    ImGui::PushID(name.c_str());
    const RowEdit one = EditShape(context, {.label = name, .set = true}, *shape.inside, held);
    ImGui::PopID();
    edit.changed |= one.changed;
    if (one.action == RowAction::kReset) removed = name;
  }
  if (!removed.empty()) {
    map.erase(removed);
    edit.changed = true;
  }
  FieldRow("");
  std::string added;
  const std::string label = "Add " + shape.noun;
  ImGui::SetNextItemWidth(-FLT_MIN);
  const bool picked = Picker("##add", label, added, shape.choices ? shape.choices : ChoiceSource([] { return std::vector<content::StringChoice>(); }), {.free = true});
  if (picked && !added.empty() && !map.contains(added)) {
    map[added] = shape.start;
    edit.changed = true;
  }
  if (edit.changed) value = std::move(map);
  EndGroup(context);
  return edit;
}

// The form it has, to be changed, with the form's own row under it.
RowEdit EditForms(FieldContext& context, const Row& row, const Shape& shape, Json& value) {
  RowEdit edit;
  const auto now = std::find_if(shape.forms.begin(), shape.forms.end(), [&value](const ShapeForm& form) { return form.is(value); });
  const ShapeForm* form = now != shape.forms.end() ? &*now : nullptr;
  const ShapeForm* picked = nullptr;
  if (!BeginGroup(context, row, form ? form->label + (Summary(value).empty() ? "" : ": " + Summary(value)) : "None", &edit.action, form && context.depth < kOpenDepth)) return edit;
  FieldRow("Kind", {}, true);
  ImGui::SetNextItemWidth(-FLT_MIN);
  if (ImGui::BeginCombo("##form", form ? form->label.c_str() : "None")) {
    for (const ShapeForm& one : shape.forms) {
      if (ImGui::Selectable(one.label.c_str(), &one == form) && &one != form) picked = &one;
    }
    ImGui::EndCombo();
  }
  if (picked) {
    value = picked->start;
    edit.changed = true;
  } else if (form) {
    const RowEdit inside = EditShape(context, {.label = form->label}, *form->shape, value);
    edit.changed = inside.changed;
  }
  EndGroup(context);
  return edit;
}

}  // namespace

ShapeRef ValueShape(content::ValueType type) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kValue, .type = std::move(type)}); }

ShapeRef TextShape(ChoiceSource choices) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kText, .choices = std::move(choices)}); }

ShapeRef ObjectShape(std::vector<ShapeField> fields, std::string selector) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kObject, .fields = std::move(fields), .selector = std::move(selector)}); }

ShapeRef ListShape(ShapeRef inside, std::string noun, Json start) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kList, .inside = std::move(inside), .noun = std::move(noun), .start = std::move(start)}); }

ShapeRef MapShape(ChoiceSource keys, ShapeRef inside, std::string noun, Json start) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kMap, .choices = std::move(keys), .inside = std::move(inside), .noun = std::move(noun), .start = std::move(start)}); }

std::shared_ptr<Shape> FormsShape(std::vector<ShapeForm> forms) { return std::make_shared<Shape>(Shape{.kind = Shape::Kind::kForms, .forms = std::move(forms)}); }

void SetShape(std::string_view asset_kind, std::string_view field, ShapeRef shape) { Shapes()[KeyOf(asset_kind, field)] = std::move(shape); }

ShapeRef ShapeOf(std::string_view asset_kind, std::string_view field) {
  const auto found = Shapes().find(KeyOf(asset_kind, field));
  return found != Shapes().end() ? found->second : nullptr;
}

RowEdit EditShape(FieldContext& context, const Row& row, const Shape& shape, Json& value) {
  if (!Fits(shape, value)) return EditJsonRow(context, row, value);
  switch (shape.kind) {
    case Shape::Kind::kValue: return EditRow(context, row, shape.type, value);
    case Shape::Kind::kText:
      return EditField(context, row, [&] {
        std::string text = value.get<std::string>();
        if (!Picker("##text", text, text, shape.choices, {.free = true})) return false;
        value = std::move(text);
        return true;
      });
    case Shape::Kind::kObject: return EditObject(context, row, shape, value);
    case Shape::Kind::kList: return EditList(context, row, shape, value);
    case Shape::Kind::kMap: return EditMap(context, row, shape, value);
    case Shape::Kind::kForms: return EditForms(context, row, shape, value);
  }
  return {};
}

bool EditShapedMember(FieldContext& context, Json& object, const ShapeField& field) {
  ImGui::PushID(field.name.c_str());
  const std::string label = field.label.empty() ? Readable(field.name) : field.label;
  Json* const held = FindMember(object, field.name);
  Json standing = held ? Json() : field.start;
  const RowEdit edit = EditShape(context, {.label = label, .help = field.help, .set = held != nullptr}, *field.shape, held ? *held : standing);
  ImGui::PopID();
  if (edit.action == RowAction::kReset) {
    for (auto member = object.begin(); member != object.end(); ++member) {
      if (!Same(member.key(), field.name)) continue;
      object.erase(member);
      return true;
    }
    return false;
  }
  if (edit.changed && !held) object[field.name] = std::move(standing);
  return edit.changed;
}

}  // namespace detip::native::fabric::ui
