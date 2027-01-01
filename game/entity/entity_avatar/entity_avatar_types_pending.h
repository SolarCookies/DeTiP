#pragma once

// entity_avatar, native: the pinata avatar class that every pinata entity avatar is built on (stage 1
// game/pinataavatar), laid out here while that module has no native version. Only its layout and its function table
// type are here; its functions are declared in entity_avatar_pending.h. Moves to its own module when that goes native.
//
// A pinata avatar is an avatar (guest +0x000 to +0x960) followed by the pinata avatar's own part (pinataavatarInst_s,
// guest +0x960 to +0xEC0; pinataavatar_meGetSize, 82511DA0, reports 3776 bytes and 616 of parameters). Each entity
// class adds its own part after that (guest +0xEC0 on), found through entity_avatar_support.h. Same conventions as
// game/avatar/avatar_types.h: guest field order, Ptr and Fn for addresses, guest offsets in the comments, unknown_NN
// padding for what is not pinned yet, so in 32 bit pointer mode every offset is the guest's (checked at the end).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/entity/entity_load_unit_types.h"
#include "game/avatar/avatar_types.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "ml/ml_types.h"

namespace detip::native::ds {

struct dsHandleUnit_s;

}  // namespace detip::native::ds

namespace detip::native::scene {

struct scenePinataTrigger_s;  // a garden trigger (scenePinataTriggerInit, 82549708; scenePinataTrigger_Serialise, 82549B98)

}  // namespace detip::native::scene

namespace detip::native::pinataavatar {

// pinataavatarImpact_s: how much the avatar can take before it breaks (pinataavatarImpact_Serialise 82512CD0 saves 8
// bytes; pinataavatarImpactInit, inlined in the constructor, sets 60 and 0).
struct pinataavatarImpact_s {
  uint32_t hitPoints;      // +0x00 what is left; 60 to start with
  float successionTimer;   // +0x04 every hit sets it; the tick shows the hit points while it runs
};

// The bundles' load unit the pinata avatar holds in place in the guest's 472 bytes
// (game/entity/entity_load_unit_types.h).
using pinataavatarLoadUnit_u = entity::entityLoadUnit_u;
using entity::kGuestLoadUnitSize;

// pinataavatarInst_s: the pinata avatar's own fields, guest +0x960 to +0xEC0, after its avatar part (offsets from
// pinataavatarInst_Serialise 82513618, _pinataavatarInstConstruct 82512DC0 and the pinata avatar's tick).
struct pinataavatarInst_s {
  Ptr<ds::dsHandleUnit_s> targetGroup;                // +0x960 a handle on its group of targets, null for none
  uint32_t canHaveAStarOccupancy;                     // +0x964 from the stats
  uint32_t isOccupyingVirtualSpace;                   // +0x968
  Ptr<scene::scenePinataTrigger_s> trigger;           // +0x96C made when the stats ask for a trigger
  Ptr<scene::scenePinataTrigger_s> triggerActivator;  // +0x970 an avatar trigger, the same
  pinatajuice::pinatajuiceInst_s juice;               // +0x974 the avatar's _teamData points here
  pinataavatarImpact_s impact;                        // +0xCBC
  uint8_t hitPoints;                                  // +0xCC4 saved as a byte
  uint8_t unknown_CC5[3];                             // +0xCC5
  ml::mlVec velocity;                                 // +0xCC8 a thrown or launched avatar's
  float yOffset;                                      // +0xCD4 pinataavatarSetYOffset
  uint32_t visible;                                   // +0xCD8 1 from the constructor; the tick keeps the extent animated while set
  uint32_t lastCallout;                               // +0xCDC -1 from the constructor
  uint8_t unknown_CE0[8];                             // +0xCE0
  pinataavatarLoadUnit_u loadUnit;                    // +0xCE8 the stats' bundles
};

// pinataavatarParams_s: the pinata avatar's own parameters, guest +0x1C8 to +0x268, after its avatar parameters.
struct pinataavatarParams_s {
  pinatajuice::pinatajuiceCreateParams_s juice;  // +0x1C8 what the juice is made from
  uint8_t unknown_1E8[0x80];                     // +0x1E8
};

// pinataavatarFunc_s: the pinata avatar's function table (0x83EE1180 on the guest, 0xC4 bytes, its ready byte after
// it): the avatar's, then one slot of its own at +0xC0 (825CE718 there).
using pinataavatarExtraFunc = void (*)(avatar::avatarInst_s* avatar);

struct pinataavatarFunc_s {
  avatar::avatarFunc_s avatar;   // +0x00 the object functions, then tick +0xA4, draw +0xA8 and the rest
  Fn<pinataavatarExtraFunc> extra;  // +0xC0
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(pinataavatarImpact_s) == 8);
static_assert(sizeof(pinataavatarInst_s) == 0xEC0 - 0x960 && offsetof(pinataavatarInst_s, juice) == 0x974 - 0x960);
static_assert(offsetof(pinataavatarInst_s, impact) == 0xCBC - 0x960 && offsetof(pinataavatarInst_s, velocity) == 0xCC8 - 0x960);
static_assert(offsetof(pinataavatarInst_s, lastCallout) == 0xCDC - 0x960 && offsetof(pinataavatarInst_s, loadUnit) == 0xCE8 - 0x960);
static_assert(sizeof(pinataavatarParams_s) == 0x268 - 0x1C8);
static_assert(sizeof(pinataavatarFunc_s) == 0xC4 && offsetof(pinataavatarFunc_s, extra) == 0xC0);
#endif

}  // namespace detip::native::pinataavatar
