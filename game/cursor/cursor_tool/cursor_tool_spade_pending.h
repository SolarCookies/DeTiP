#pragma once

// cursor_tool_spade, cursor_tool_fertiliser, cursor_tool_packet, cursor_tool_trickstick and cursor_tool_wateringcan,
// native: what these five tools call that has no native version yet. Declared only, with the guest symbol each stands
// for; they get their definitions when their modules go native. Signatures repeat the ones other pending headers
// already have where those exist.
//
// Fields the original reads or writes inline in structures that are not laid out natively yet (the surface monitor,
// the tutorial's word, the packet module's pour tick) are declared as accessors with the offset or address they stand
// for.

#include <cstdint>

#include "game/cursor/cursor_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {

struct appScene_s;

}  // namespace detip::native::app

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::cursor {

// The surface monitor's kind covered most changed callback (+252) and its data (+256), told the new kind's surface tag
// and the data; written inline. The kind the monitor's reach covers most (+208, its kinds block +32 then +176), read
// inline; a surface tag is it plus 664.
using cursorSurfaceMonitorChangedFunc = void (*)(int32_t surface, void* data);
void cursorSurfaceMonitorSetChangedCallback(cursorSurfaceMonitor_s* monitor, cursorSurfaceMonitorChangedFunc callback, void* data);
int32_t cursorSurfaceMonitorGetKindMost(const cursorSurfaceMonitor_s* monitor);

// cursorMarkerBuySquibsOfFertiliserFromShop(marker, owner, player, price) (sub_822DE970): on this box, the marker
// keeps the player, the shop that sells and the price (its placed counts cleared), then goes to its mode 11.
void cursorMarkerBuySquibsOfFertiliserFromShop(cursorMarker_s* marker, void* owner, player::playerInst_s* player, int32_t price);

// cursorNetSyncSendCycleTool(cursor, forward) (sub_822E1398): the cursor and the direction it cycles its tools sent to
// every member, when the cursor is in the active scene.
void cursorNetSyncSendCycleTool(cursorInst_s* cursor, uint32_t forward);

}  // namespace detip::native::cursor

namespace detip::native::ml {

// mlNetVecIsNear(a, b, scene) (mlNetVecIsNear_822481E0): nonzero when the two positions pack to the same net sync
// position in the scene. (As in avatar_pending.h.)
int32_t mlNetVecIsNear(const mlVec* a, const mlVec* b, const app::appScene_s* scene);

}  // namespace detip::native::ml

namespace detip::native::ui {

// Whether the tutorial has released the game it froze (the guest word at 0x83DC25F0). (As in
// entity_avatar_pinata_spade_pending.h.)
uint32_t uiTutorialGetReleased();

}  // namespace detip::native::ui

namespace detip::native::entity {

// GetTickCount when the last pour of a packet started, -1 when none is running (the guest word at 0x82BA04EC, which
// starts at -1). The native packet keeps it in a file local PourStartTick() in entity_avatar_pinata_packet.cpp; this
// accessor is to be defined over that word, so the packet tool and the packet share it.
uint32_t& entityAvatarPinataPacketPourStartTick();

}  // namespace detip::native::entity
