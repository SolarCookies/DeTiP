#pragma once

// ui_xui_loadlist_types, native: the load list record (an xuiloadlist asset as its loader gives it), apart from the
// other xui manager structs so a reader can take it without the XUI system types.

#include <cstdint>
#include <string>
#include <vector>

namespace detip::native::ui {

// uiXuiLoadListEntry_e: the kinds of a load list's entries (the beta PDB's names). Skin has no layout in the PDB and no
// list of this build holds one.
enum class uiXuiLoadListEntry_e : int32_t {
  Null = 0,  // ended the console's chain
  Skin = 1,
  Scene = 2,
  CacheFile = 3,
};

// An entry of a load list: its kind and what it names, a package (uiXuiLoadListEntry_CacheFile_Structure_s::package,
// an XuiPackageDb_s, "XuiPackage_Pinata_Frontend") or a scene (uiXuiLoadListEntry_Scene_Structure_s::scene, an
// XuiSceneDb_s, "XuiScene_Pinata_Frontend_Titlescreen"), by the names of the XuiPackage_e and XuiScene_e values.
struct uiXuiLoadListEntry_s {
  uiXuiLoadListEntry_e type = uiXuiLoadListEntry_e::Null;
  std::string name;
};

// uiXuiLoadList_s: an open load list (aid_xuiloadlist_<name>, installed as content/xuiloadlist/<name>.json), the data
// assetManOpen gives for it: the packages and scenes loaded together for a part of the game, in order. On the console
// it was a chain of 264 byte entries ended by an 8 byte Null entry. The ui scene controller reads it (its uiAid,
// entity_scenecontrol_ui.cpp meLoadAssets); the xuiloadlist loader (assets/loaders/xuiloadlist.cpp) fills it.
struct uiXuiLoadList_s {
  std::vector<uiXuiLoadListEntry_s> entries;
};

}  // namespace detip::native::ui
