#pragma once

// entity_avatar_pinata_paving, native: what the paving slab's files call that has no native version yet, beyond what
// the fence's pending header (included) already declares for both. Declared only, with the guest symbol each stands
// for. Declarations other pending headers already have are repeated word for word; like the fence's, this header has
// to agree with game/avatar/avatar_pending.h, which the paving's net sync file includes.
//
// Fields the original reads inline from structures with no native layout (the garden's paving grid, a drawn model's
// light colour, the juice's place check in its unknown bytes) are declared as accessors with the offset they stand for.

#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fence/entity_avatar_pinata_fence_pending.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_types.h"

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8): the token of a cue name. (As in actor_body_pending.h.)
uint32_t audioCueIdGetToken(const char* name);

}  // namespace detip::native::audio

namespace detip::native::diggablesurface {

struct diggablesurfaceInst_s;  // the garden's diggable ground (game/diggablesurface)

}  // namespace detip::native::diggablesurface

namespace detip::native::garden {

// The garden object its link at +1644 holds (an avatar of kind 23 whose +3712 is the diggable surface): the garden's
// diggable surface, null when the link is not the garden. Read inline. (As in entity_avatar_pinata_bifplant_pending.h.)
diggablesurface::diggablesurfaceInst_s* gardenMainGetLinkedDiggableSurface(const gardenMain_s* garden);

// gardenPavingRegisterPavingtAtPos(garden, inst, pos, remove) (sub_824E3AF8): a slab laid in (or taken from) the grid
// square at pos. gardenPavingIsPavingPresentAtPos(garden, pos) (sub_824E3C70; as in
// entity_scenecontrol_pinata_gardenparts_pending.h). gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, column,
// row) (sub_824E3D58): the grid square of pos.
void gardenPavingRegisterPavingtAtPos(gardenMain_s* garden, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t remove);
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos);
void gardenPaving_meGetPavingArrayIndicesForPos(gardenMain_s* garden, const ml::mlVec* pos, int32_t* column, int32_t* row);

// The garden's paving grid (+2472: 32 squares a column, 16 bytes a square, the slab at its +0) and its counts of disco
// slabs per column (+18856, a word each) and per row (+18984). Read and written inline.
Ptr<avatar::avatarInst_s>* gardenMainGetPavingSquare(gardenMain_s* garden, int32_t column, int32_t row);
uint32_t* gardenMainGetPavingColumnCount(gardenMain_s* garden, int32_t column);
uint32_t* gardenMainGetPavingRowCount(gardenMain_s* garden, int32_t row);

}  // namespace detip::native::garden

namespace detip::native::model {

// The two words at +588 and +592 of a drawn model a lit paving slab sets, cleared when it goes out. Written inline. (As
// in entity_body_pinata_pending.h.) A slab lit sets them (+592 first) and the colour at +584 after them.
void modelInstClearPavingLight(modelInst_s* model);
void modelInstSetPavingLight(modelInst_s* model, uint32_t colour);

}  // namespace detip::native::model

namespace detip::native::pinatajuice {

// The juice's place check of a placed slab (+0x1A4, in unknown bytes): whether the avatar can be put down at pos.
// Written inline.
using pinatajuiceCanPlaceHereFunc = uint32_t (*)(avatar::avatarInst_s* avatar, const ml::mlVec* pos);
void pinatajuiceInstSetCanPlaceHere(pinatajuiceInst_s* juice, pinatajuiceCanPlaceHereFunc func);

// The juice's second impact call (+0x1B0, in unknown bytes), typed as its onImpact (+0x1AC). Written inline.
void pinatajuiceInstSetOnImpactSecond(pinatajuiceInst_s* juice, pinatajuiceOnImpactFunc func);

}  // namespace detip::native::pinatajuice

namespace detip::native::platform::online {

// The live sessions (g_liveSessions, 0x82C4A4D8): the session of each key from +20 (key 0 holds the box's own). Read
// inline. A session's state at +12 (0 idle) and its word at +484 (set on the box that hosts it). Read inline. (As in
// avatar_pending.h.)
liveSessionInst_s* liveSessionsGetByKey(uint32_t key);
int32_t liveSessionInstGetState(const liveSessionInst_s* session);
int32_t liveSessionInstGetIsHost(const liveSessionInst_s* session);

}  // namespace detip::native::platform::online
