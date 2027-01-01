#pragma once

// desc_tags, native only: the mod tags in the profile's description (docs/native_tags.md 3.9). The description's
// components keep their tags as ids in the guest's layout: a history event's, an alert's and a most valuable pinata's.
// Beside them the profile keeps each mod tag's key, and a load writes the ids the keys have now into the components
// before they are executed.
//
// A history event or an alert of a missing mod is not executed: it is kept as it was read, written back with every
// save of the profile and executed again once the mod is back. A most valuable pinata of a missing mod keeps its place
// on its list with the null tag, and its key is remembered by its global id.

#include <cstdint>
#include <vector>

namespace detip::native::desc {

// The keys of the mod tags in the components of a description about to be saved, with the kept components; empty when
// there are neither. A null list has no components.
std::vector<uint8_t> descTagsSave(const uint8_t* list);

// The components to execute for a loaded description and what descTagsSave kept of it.
std::vector<uint8_t> descTagsLoad(const uint8_t* list, const std::vector<uint8_t>& saved);

// Another player: nothing is kept.
void descTagsClear();

}  // namespace detip::native::desc
