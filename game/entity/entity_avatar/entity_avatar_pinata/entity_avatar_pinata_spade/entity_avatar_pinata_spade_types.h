#pragma once

// entity_avatar_pinata_spade, native (stage 2): the player's spade (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade.cpp, which reaches it by offset). A spade is
// 4088 bytes on the guest (entityAvatarPinataSpade_meGetSize, 823687B8), its parameters 616: a pinata avatar, then the
// spade's own fields (entityAvatarPinataSpadeInst_s, guest +0xEC0 on), found with SpadeOf.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments,
// the names entityAvatarPinataSpadeInst_Serialise saves the fields under where it saves them. Sizes and offsets are
// checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spade/entity_avatar_pinata_spade_types_pending.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart/entity_avatar_pinata_spadepart_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "ml/ml_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor)

}  // namespace detip::native::cursor

namespace detip::native::entity {

// The spade's modes (entityAvatarPinataSpade_meSetMode): 1 stands, 2 taps, 3 whacks, 4 to 7 the held whack (into, loop,
// hit, out of), 8 and 18 dig a pond, 9 and 29 dig a seed hole, 10, 11 and 19 fill, 12 scythes, 13 to 15 the multi hit
// (into, loop, out of), 16 the area, 17 a mode only its checks name, 20 and 21 glide to the area's centre, 22 to 24 and
// 25 to 27 prepare a pond dig and a fill (lock, grow, release), 28 is erect.
inline constexpr int32_t kSpadeModeIdle = 1;
inline constexpr int32_t kSpadeModeTap = 2;
inline constexpr int32_t kSpadeModeWhack = 3;
inline constexpr int32_t kSpadeModeWhackInto = 4;
inline constexpr int32_t kSpadeModeWhackLoop = 5;
inline constexpr int32_t kSpadeModeWhackHit = 6;
inline constexpr int32_t kSpadeModeWhackOut = 7;
inline constexpr int32_t kSpadeModePondDig = 8;
inline constexpr int32_t kSpadeModeSeedDig = 9;
inline constexpr int32_t kSpadeModeFill = 10;
inline constexpr int32_t kSpadeModeSeedFill = 11;
inline constexpr int32_t kSpadeModeScythe = 12;
inline constexpr int32_t kSpadeModeMultiInto = 13;
inline constexpr int32_t kSpadeModeMulti = 14;
inline constexpr int32_t kSpadeModeMultiOut = 15;
inline constexpr int32_t kSpadeModeArea = 16;
inline constexpr int32_t kSpadeModeAreaLocked = 17;
inline constexpr int32_t kSpadeModeAreaDig = 18;
inline constexpr int32_t kSpadeModeAreaFill = 19;
inline constexpr int32_t kSpadeModeAreaGlideDig = 20;
inline constexpr int32_t kSpadeModeAreaGlideFill = 21;
inline constexpr int32_t kSpadeModePondPrep = 22;
inline constexpr int32_t kSpadeModePondPrepGrow = 23;
inline constexpr int32_t kSpadeModePondPrepEnd = 24;
inline constexpr int32_t kSpadeModeFillPrep = 25;
inline constexpr int32_t kSpadeModeFillPrepGrow = 26;
inline constexpr int32_t kSpadeModeFillPrepEnd = 27;
inline constexpr int32_t kSpadeModeErect = 28;
inline constexpr int32_t kSpadeModeAreaSeedDig = 29;

// The pond hole (12 bytes, saved as "pondHole" with its depth and radius): the stats' depth and radius, and how much
// the player grew it while preparing.
struct entityAvatarPinataSpadePondHole_s {
  float depth;   // "depth"
  float radius;  // "radius"
  float growth;
};

// The seed hole (8 bytes, "seedHole").
struct entityAvatarPinataSpadeSeedHole_s {
  float depth;   // "depth"
  float radius;  // "radius"
};

// The spade's parts (48 bytes, "parts"): the head (tags 1112 to 1131), the handle (1134 to 1153) and the extra (1156
// to 1175).
struct entityAvatarPinataSpadeParts_s {
  entityAvatarPinataSpadePartUnit_s head;    // "head"
  entityAvatarPinataSpadePartUnit_s handle;  // "handle"
  entityAvatarPinataSpadePartUnit_s extra;   // "extra"
};

// The hit's preparation (4 bytes, "hitPrep"): the target it was prepared on.
struct entityAvatarPinataSpadeHitPrep_s {
  Ptr<avatar::avatarInst_s> target;  // "target"
};

// The nearest of the garden's hidden items (16 bytes): how near it is (1 on it, 0 for none within reach) and where.
struct entityAvatarPinataSpadeHiddenItem_s {
  float nearness;
  ml::mlVec pos;
};

// entityAvatarPinataSpadeInst_s: the spade's own fields, guest +0xEC0 to +0xFF8.
struct entityAvatarPinataSpadeInst_s {
  int32_t mode;                                  // +0xEC0 kSpadeMode*, "mode"
  uint32_t abilitiesOn;                          // +0xEC4 whether its abilities were last enabled; 1 from the constructor
  int32_t nearbyAvatar;                          // +0xEC8 an avatar was found near the target position
  Ptr<avatar::avatarInst_s> target;              // +0xECC "target"
  ml::mlVec targetPos;                           // +0xED0 "targetPos"
  int32_t preppingForAction;                     // +0xEDC "preppingForAction"
  int32_t quitOutOfMultiSpank;                   // +0xEE0 "quitOutOfMultiSpank"
  int32_t targetLocked;                          // +0xEE4 the cursor's target was locked by the spade
  float cursorMoveDelta;                         // +0xEE8 "cursorMoveDelta": the cursor's value while the multi hit runs
  float moveDelta;                               // +0xEEC "moveDelta"
  float hitHoldDuration;                         // +0xEF0 "hitHoldDuration"
  int32_t hitHoldDoHit;                          // +0xEF4 "hitHoldDoHit"
  float timer;                                   // +0xEF8 "timer"
  int32_t interfaceId;                           // +0xEFC "interfaceId": a row of kSpadeInterfaces
  int32_t animInterfaceId;                       // +0xF00 "animInterfaceId"
  entityAvatarPinataSpadePondHole_s pondHole;    // +0xF04 "pondHole"
  entityAvatarPinataSpadeSeedHole_s seedHole;    // +0xF10 "seedHole"
  int32_t hasDugSeedHole;                        // +0xF18
  entityAvatarPinataSpadeParts_s parts;          // +0xF1C "parts"
  int32_t surface;                               // +0xF4C "surface": the surface tag under the spade
  Ptr<cursor::cursorInst_s> parentCursor;        // +0xF50 "parentCursor"
  entityAvatarPinataSpadeHitPrep_s hitPrep;      // +0xF54 "hitPrep"
  entityAvatarPinataSpadeHiddenItem_s hiddenItem;  // +0xF58
  int32_t partIndices[3];                        // +0xF68 the head, handle and extra a scene insert without a cursor sets
  ml::mlVec areaCentre;                          // +0xF74 where the area glides start from
  Ptr<ds::dsList2_s> digList;                    // +0xF80 the queued dig actions (support::supportPinataSpadeAction_s)
  cursor::cursorAppearance_s blade;              // +0xF84 the blade's look in the area modes
  int32_t bladeReady;                            // +0xFE0
  uint8_t colourLit[4];                          // +0xFE4 the blade's lit cells' colour
  uint8_t colourFirst[4];                        // +0xFE8 the colour of the cells the area's points take
  uint8_t colourRest[4];                         // +0xFEC the rest's
  int32_t bladeLit;                              // +0xFF0 the cells last drawn lit
  int32_t bladeCount;                            // +0xFF4 the area's point count then
};

// An action of an interface row: the ability and the state it is shown with.
struct entityAvatarPinataSpadeInterfaceAction_s {
  uint32_t ability;
  uint32_t state;
};

// A row of the spade's interfaces (constant data at 0x820E75F0, 32 bytes a row): the hit, the tap, and the actions of
// the interface's slots 3 and 1 (the hit goes in slot 0, the tap in slot 2).
struct entityAvatarPinataSpadeInterface_s {
  entityAvatarPinataSpadeInterfaceAction_s hit;
  entityAvatarPinataSpadeInterfaceAction_s tap;
  entityAvatarPinataSpadeInterfaceAction_s slot3;
  entityAvatarPinataSpadeInterfaceAction_s slot1;
};

inline constexpr uint32_t kSpadeInterfaceCount = 24;

// The interfaces (0x820E75F0), by interface id: 17 the seed hole's, 19 the dig's, 23 the area's.
inline constexpr entityAvatarPinataSpadeInterface_s kSpadeInterfaces[kSpadeInterfaceCount] = {
    {{0, 0}, {0, 0}, {0, 0}, {16, 0}},     // 0
    {{39, 3}, {41, 0}, {0, 0}, {16, 0}},   // 1
    {{40, 3}, {42, 0}, {0, 0}, {16, 0}},   // 2
    {{43, 3}, {0, 0}, {0, 0}, {16, 0}},    // 3
    {{44, 3}, {0, 0}, {0, 0}, {16, 0}},    // 4
    {{45, 3}, {47, 0}, {0, 0}, {16, 0}},   // 5
    {{49, 3}, {51, 0}, {0, 0}, {16, 0}},   // 6
    {{53, 3}, {54, 0}, {0, 0}, {16, 0}},   // 7
    {{50, 3}, {52, 0}, {0, 0}, {16, 0}},   // 8
    {{46, 3}, {48, 0}, {0, 0}, {16, 0}},   // 9
    {{55, 3}, {56, 0}, {0, 0}, {16, 0}},   // 10
    {{64, 3}, {57, 0}, {0, 0}, {16, 0}},   // 11
    {{58, 3}, {0, 0}, {0, 0}, {16, 0}},    // 12
    {{59, 3}, {0, 0}, {0, 0}, {16, 0}},    // 13
    {{60, 3}, {0, 0}, {0, 0}, {16, 0}},    // 14
    {{63, 3}, {0, 0}, {0, 0}, {16, 0}},    // 15
    {{64, 3}, {65, 0}, {0, 0}, {16, 0}},   // 16
    {{33, 0}, {34, 3}, {72, 0}, {16, 0}},  // 17 the seed hole
    {{35, 0}, {0, 0}, {0, 0}, {16, 0}},    // 18
    {{70, 3}, {0, 0}, {72, 0}, {16, 0}},   // 19 the dig
    {{64, 3}, {0, 0}, {0, 0}, {16, 0}},    // 20
    {{64, 3}, {0, 0}, {0, 0}, {16, 0}},    // 21
    {{31, 3}, {0, 0}, {0, 0}, {16, 0}},    // 22
    {{75, 0}, {76, 0}, {72, 0}, {73, 0}},  // 23 the area
};

// The colour of the blade's cells the area's points take (0x820E8FEC).
inline constexpr uint8_t kSpadeBladeFirstColour[4] = {0x00, 0x00, 0xFF, 0xFF};

// The spade's update data (16 bytes, _entityAvatarPinataSpadeNetSyncGetUpdateDataSize): the mode at +12.
struct entityAvatarPinataSpadeUpdateData_s {
  uint8_t unknown_00[12];
  int32_t mode;
};

static_assert(sizeof(entityAvatarPinataSpadeUpdateData_s) == 16);

// A spade's own fields in an avatar.
inline entityAvatarPinataSpadeInst_s* SpadeOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSpadeInst_s>(avatar);
}

inline const entityAvatarPinataSpadeInst_s* SpadeOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSpadeInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSpadeInst_s) == 4088 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, targetPos) == 3792 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSpadeInst_s, timer) == 3832 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, pondHole) == 3844 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSpadeInst_s, parts) == 3868 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, surface) == 3916 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSpadeInst_s, hiddenItem) == 3928 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, partIndices) == 3944 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSpadeInst_s, digList) == 3968 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, blade) == 3972 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSpadeInst_s, bladeReady) == 4064 - 0xEC0 && offsetof(entityAvatarPinataSpadeInst_s, bladeLit) == 4080 - 0xEC0);
#endif

}  // namespace detip::native::entity
