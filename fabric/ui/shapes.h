#pragma once

// Fields for the values a type of asset declares only as JSON (content/values.h, kJson): a strategy's steps, a pinata's
// diet. What such a value looks like is said here, on the windows' side alone, by whoever knows the type, and it is then
// edited with names, lists to pick from and rows to add rather than as bare JSON:
//
//   SetShape("pinata", "diet", ObjectShape({{.name = "eats", .shape = ListShape(TextShape(tags_and_groups), "food")}}));
//
// A shape only draws: what it doesn't know is shown as plain JSON beside it and kept, and the type's own checks say what
// is wrong.

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/values.h"
#include "fabric/ui/fields.h"

namespace detip::native::fabric::ui {

struct Shape;
using ShapeRef = std::shared_ptr<const Shape>;

// A member of an object.
struct ShapeField {
  std::string name;
  std::string label = {};  // the name made readable when empty
  std::string help = {};
  ShapeRef shape;
  Json start = {};  // shown, dimmed, while the object doesn't have it
  // Shown only while the object's selector (ObjectShape) is one of these; always when empty.
  std::vector<std::string> when = {};
};

// One of several forms a value can have.
struct ShapeForm {
  std::string label;
  std::function<bool(const Json& value)> is;
  ShapeRef shape;
  Json start;  // what it is once the form is picked
};

struct Shape {
  enum class Kind { kValue, kText, kObject, kList, kMap, kForms };
  Kind kind = Kind::kValue;
  content::ValueType type = {};          // kValue
  ChoiceSource choices = {};             // kText: what is offered, and a map's keys
  std::vector<ShapeField> fields = {};   // kObject
  std::string selector = {};             // kObject: the field that says which of the others there are
  ShapeRef inside = {};                  // kList, kMap: what each holds
  std::string noun = {};                 // kList, kMap: what one is called ("step")
  Json start = {};                       // kList, kMap: a new one
  std::vector<ShapeForm> forms = {};     // kForms
};

// A value of a type the fabric has fields for.
ShapeRef ValueShape(content::ValueType type);
// A text picked from what is there or typed.
ShapeRef TextShape(ChoiceSource choices);
ShapeRef ObjectShape(std::vector<ShapeField> fields, std::string selector = {});
ShapeRef ListShape(ShapeRef inside, std::string noun, Json start);
// An object whose members are the author's own names, or picked from `keys`.
ShapeRef MapShape(ChoiceSource keys, ShapeRef inside, std::string noun, Json start);
// `forms` can be given later (SetForms), for a shape that has itself inside.
std::shared_ptr<Shape> FormsShape(std::vector<ShapeForm> forms = {});

// The shape of a field of a type of asset, by the "asset" of its files. Before the windows first open.
void SetShape(std::string_view asset_kind, std::string_view field, ShapeRef shape);
ShapeRef ShapeOf(std::string_view asset_kind, std::string_view field);

// A row for a value of the shape, and the rows inside it.
RowEdit EditShape(FieldContext& context, const Row& row, const Shape& shape, Json& value);
// A row for a member of an object, as EditMember's (fields.h).
bool EditShapedMember(FieldContext& context, Json& object, const ShapeField& field);

}  // namespace detip::native::fabric::ui
