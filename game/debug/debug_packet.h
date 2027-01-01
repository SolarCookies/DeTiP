#pragma once

// debug packet, native only: the --pour-packet test option (a route's option step or the command line, debug_options.h).
// At a second of the run a packet, one of the game's or a mod's, is poured on the played garden's ground around a point, by
// the brushes its tool uses (modding/packets/pour.h), so a hidden run can show a mod's ground without a menu to pick it
// from. Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --place-prop's.

#include <string_view>

namespace detip::native::debug {

// The pours, from a list such as "30:ModelProbe/RedSand:0:0:20,30:TiP/Sand:40:0:20": the second of the run, the packet's
// path, and the point (x and z) and radius in world units. False when the list does not read; then nothing is poured.
bool debugPacketConfigure(std::string_view list);

// Called each frame beside debugCrateTick (meAppTickCallback): each pour whose second has come is made.
void debugPacketTick();

}  // namespace detip::native::debug
