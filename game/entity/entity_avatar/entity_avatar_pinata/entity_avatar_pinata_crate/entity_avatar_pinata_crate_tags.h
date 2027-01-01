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

}  // namespace detip::native::entity
