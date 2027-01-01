#pragma once

// The mods' edits of a level as the game makes it (docs/native_fabric_worlds.md 2): the one place every level's markers
// go through once they are read and before anything reads them.

#include <cstdint>
#include <string_view>

#include "core/native_ptr.h"
#include "fabric/content/content.h"
#include "game/marker/marker_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::worlds {

// Makes the mods' own models that edits of any level place, while assets can still be made (assets/asset_made.h).
void MakePlacedModels();

// The markers of the markers asset `aid`, as the enabled mods' edits of its world change them: the list is freed and
// another put in its place. Nothing without mods, or for a level no mod edits. On the game's thread.
void EditLevel(const uint8_t* aid, Ptr<marker::markerList_s>& list);

// The edit that placed the marker of a mod's avatar, and its world, as the level was last made; null for none.
const fabric::content::WorldEdit* EditOfMarker(const marker::marker_ModAvatar_Structure_s& marker, std::string_view* world);

// The avatar just made from a marker that a map edit gave a material wears it. What is wrong with the material is told.
void DressByEdit(const marker::marker_Avatar_Structure_s& marker, const avatar::avatarInst_s& made);
// The same for the object just made from a marker a map edit added.
void DressByEdit(const marker::marker_PinataPlaceTag_Structure_s& marker, const avatar::avatarInst_s& made);

}  // namespace detip::native::modding::worlds
