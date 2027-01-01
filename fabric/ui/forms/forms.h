#pragma once

// The forms of the fabric's own kinds of asset (asset_editor.h), and the two that any other asset has.

#include <functional>
#include <map>
#include <memory>
#include <string>

#include "fabric/content/game_assets.h"
#include "fabric/ui/asset_editor.h"

namespace detip::native::fabric::ui {

// By kind, lower case.
std::map<std::string, MakeForm, std::less<>> BuiltInForms();

// For an asset of a type the game declared: the fields of its type.
std::unique_ptr<Form> MakeGameAssetForm();
// For a kind nobody knows: whatever the file holds.
std::unique_ptr<Form> MakeAnythingForm();

// types.cpp
std::unique_ptr<Form> MakeClassForm();
std::unique_ptr<Form> MakeEnumForm();
std::unique_ptr<Form> MakeStructForm();
std::unique_ptr<Form> MakeTableForm();
// files.cpp
std::unique_ptr<Form> MakeTextureForm();
std::unique_ptr<Form> MakeMeshForm();
std::unique_ptr<Form> MakeMaterialForm();
std::unique_ptr<Form> MakeLanguageForm();
// worlds.cpp
std::unique_ptr<Form> MakeMapEditForm();
std::unique_ptr<Form> MakeWorldForm();
std::unique_ptr<Form> MakeAvatarPatchForm();

}  // namespace detip::native::fabric::ui
