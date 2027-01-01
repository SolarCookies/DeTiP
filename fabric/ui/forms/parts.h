#pragma once

// What several forms share: rows for a text or a path of the asset, the declarations of a class's properties and a
// struct's fields, a tree of components, and the entries of a map edit or a world.

#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/ui/fields.h"

namespace detip::native::fabric::ui {

// A row for the text under a key, which leaves the file when it's empty; and the "help" every kind has.
bool TextRow(Json& object, const char* key, std::string_view label, std::string_view help = {});
bool HelpRow(Json& object);
// A row picking one of `choices` for the text under a key.
bool PickRow(Json& object, const char* key, std::string_view label, std::string_view help, const ChoiceSource& choices, const PickerOptions& options = {});

// The list or the object under a key, given to `edit` as an empty one when the file has none; put in the file once `edit`
// says it changed, and taken out again when nothing is left in it and the file had none.
bool EditUnder(Json& object, const char* key, const Json& empty, const std::function<bool(Json& held)>& edit);

// Declared properties, or a struct's fields: name, type, default and help. `noun` is what one is called ("property").
bool EditDeclarations(FieldContext& context, Json& list, const std::string& noun);
// Components, with those on them. `exposable`: whether something else may set a property (an avatar patch's).
bool EditComponents(FieldContext& context, Json& list, bool exposable);
// The entries of a map edit or a world.
bool EditEntries(FieldContext& context, Json& list);
// A list of names, each picked from `choices` or typed.
bool EditNames(FieldContext& context, Json& list, std::string_view add, const ChoiceSource& choices);
// Where something is. True when the object's "transform" changed.
bool EditTransform(FieldContext& context, Json& object);

// What's wrong with the "name" of each entry of a list: not valid, or there twice.
void CheckNames(const Json& json, const char* key, const std::string& noun, std::vector<std::string>& problems);
// What a reader of the fabric (content/assets.h) finds wrong with the file.
void CheckReads(const Json& json, const std::function<void(const nlohmann::json& json)>& read, std::vector<std::string>& problems);
// The paths in a value of the type that name nothing there is, or what the mod may not use.
void CheckPaths(FieldContext& context, const content::Property& property, const Json& value, std::vector<std::string>& problems);

}  // namespace detip::native::fabric::ui
