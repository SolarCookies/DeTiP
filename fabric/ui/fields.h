#pragma once

// Editing values: a row of a table of names and fields (widgets.h, BeginFields) for a value of any type the fabric has
// (content/values.h), a value holding others opening to rows of its own below it. The value is the file's JSON, written
// only where the person changes it: one that doesn't fit its type is shown as it is with why, and stays until it is reset.

#include <functional>
#include <optional>
#include <string>
#include <string_view>

#include "fabric/content/values.h"
#include "fabric/ui/document.h"
#include "fabric/ui/pictures.h"
#include "fabric/ui/widgets.h"
#include "fabric/ui/workspace.h"

namespace detip::native::fabric::ui {

// What an editor's fields need beside the value.
struct FieldContext {
  Workspace& workspace;
  Pictures& pictures;
  std::string mod;                                   // the mod the asset is in, which says what it may name
  std::function<void(const std::string& path)> open;  // opens an asset's editor
  int depth = 0;                                     // how deep in values inside values the row is
  std::optional<bool> open_all;                      // for one frame: every row with rows inside it opens, or closes
};

// What can be dragged onto a field: an asset by its path, one of the game's own files by its name. Both are text.
inline constexpr const char* kAssetPayload = "fabric.asset";
inline constexpr const char* kLibraryPayload = "fabric.library";
// The text dropped on the last item, when it is a payload of the kind and `takes` says yes to it.
bool Dropped(const char* payload, const std::function<bool(const std::string& text)>& takes, std::string& dropped);

// A row before its field.
struct Row {
  std::string_view label;
  std::string_view help = {};
  bool set = false;  // the asset gives the value, rather than leaving the default: it can be reset
  // An element of a list.
  bool element = false;
  bool first = false;
  bool last = false;
  // An entry of a map: its key is edited in place of a label.
  Json* key = nullptr;
  const content::ValueType* key_type = nullptr;
};

struct RowEdit {
  bool changed = false;
  RowAction action = RowAction::kNone;
};

// A row for one value, and the rows inside it.
RowEdit EditRow(FieldContext& context, const Row& row, const content::ValueType& type, Json& value);

// A row for an object's member: its value there, or the property's default, which goes in the object once it's changed and
// out again when it's reset. True when the object changed.
bool EditMember(FieldContext& context, Json& object, const content::Property& property, std::string_view label = {});
// A row for each of the properties, and one for each value the object has of no property, which can only be removed.
bool EditMembers(FieldContext& context, Json& object, const std::vector<content::Property>& properties);

// A row for a value of no declared type: text, number, yes or no, a list or an object of such values.
RowEdit EditJsonRow(FieldContext& context, const Row& row, Json& value);

// Rows for an object's values of no declared type but the one named `hidden`, and one to add another.
bool EditFreeMembers(FieldContext& context, Json& object, std::string_view hidden = {});
// A row for a field of the caller's own, drawn as wide as ImGui's next item is by default.
RowEdit EditField(FieldContext& context, const Row& row, const std::function<bool()>& field);

// Rows for the elements of a list, a row with a button to add one after them. `edit` draws one's rows; `make` gives a new
// one. True when the list changed.
bool EditElements(FieldContext& context, Json& list, std::string_view add, const std::function<RowEdit(const Row& row, Json& element, size_t i)>& edit, const std::function<Json()>& make);
// A row that opens to rows of its own, with a line saying what's in it. While it's open its caller draws them and then
// calls EndGroup.
bool BeginGroup(FieldContext& context, const Row& row, std::string_view summary, RowAction* action = nullptr, bool open_at_first = true);
void EndGroup(FieldContext& context);

// Fields where the cursor is.
bool EditAsset(FieldContext& context, const char* id, std::string& path, std::string_view of);
bool EditEnum(FieldContext& context, const char* id, std::string& name, std::string_view of);
bool EditString(FieldContext& context, const char* id, std::string& text, std::string_view of);
// A type: what it is, what it names and its container, in rows of their own.
bool EditTypeRows(FieldContext& context, content::ValueType& type);

// A value in a few words, for a row that is closed.
std::string Summary(const Json& value);

}  // namespace detip::native::fabric::ui
