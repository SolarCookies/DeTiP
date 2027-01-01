#pragma once

// cheats, native only: the garden cheats' calls from the game's own functions (cheats_garden.cpp,
// docs/native_cheats.md). Full Sized Garden and Unlock the Ban Board work from the garden's frame alone
// (cheatsGardenGardenTick).

#include <cstdint>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::cheats {

// All Totems, from supportPinataMsg_Send_QueryPlayerStatForPlayer: true, with *answer set, when the cheat answers the
// player stat query itself (a totem head's stat reads as had while on); false leaves the query to the player.
bool cheatsPlayerStatAnswer(uint32_t stat, uint32_t* answer);

// All Totems, from gardenTotemPoleTryAddHeads: whether a head the pole is given is awarded (its stat set, the player's
// line said). Not for a head the player has not earned, which only the cheat's stat answer put up.
bool cheatsTotemPoleAwardsHead(int32_t tag);

// All Totems, from gardenTotemPoleTryAddHead: a head awarded that is on the pole already, which the game then leaves
// alone. When the cheat put it up, the award still sets its stat, as it would have without the cheat.
void cheatsTotemPoleHeadAlreadyUp(int32_t tag, int32_t setStat);

// All Totems, from entityAvatarPinataProp_meAttachToBase: a prop put on its base. A head put on a pole while the cheat
// is off may be one a garden was saved with while it was on, so the garden's frame looks the pole over.
void cheatsTotemPolePropAttached(const avatar::avatarInst_s* prop);

// No Garden Limits, read by the garden budget's rules alone (game/budget, its one override): true while on, when every
// check lets the tag in, the garden never reads as nearly full and the visitor limit of six holds nothing back. For
// stress tests (docs/native_threading.md 10.3, docs/native_profiling.md); the counts the budget keeps go on as ever.
bool cheatsNoGardenLimits();

// Skip the Romance Maze, from entitySceneControlPinataMate_meSetMode: the mode a romance's mate controller is set to,
// the maze (14) turned into the maze won (8) while on, as the just for fun game does it.
uint32_t cheatsRomanceMateMode(uint32_t mode);

}  // namespace detip::native::cheats
