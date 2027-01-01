#pragma once

// entity_avatar_pinata_crate_tags, native only: the mod tags in the create params a crate's units hold
// (docs/native_tags.md 3.9). A crate saves its units' params as bytes, so the tags in them are recorded by key beside
// them and the ids the keys have now are written back at a load.

#include <cstddef>

#include "game/obj/obj_types.h"
#include "game/tags/tags_raw.h"

namespace detip::native::entity {

// The mod tags in a stored thing's version 2 create params: its own, what it was before a transmute, and what its class
// adds (a pinata's accessories and memories, an egg's baby, what a plant's produce points grow). Version 1 params are
// made from the console's messages, which name none.
tags::RawTags CrateParamsTags(const obj::objNetSyncCreateParams_s* params);

// Whether what a crate's version 2 create params hold can be made, for params from someone unknown (docs/native_photos.md).
// Each thing has to be one the game packs, of the class its tag is made as, and what it was like has to be something the
// game can show: an accessory and its colour, a label's pictures, how far a plant or a tree has grown, an egg's baby. Nothing
// may be on its way out, as what is being eaten.
bool CrateParamsCanBeMade(const obj::objNetSyncCreateParams_s* crate);

}  // namespace detip::native::entity
