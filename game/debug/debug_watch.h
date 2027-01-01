#pragma once

// debug watch, native only: the --watch-pinata test option. The log tells where every animal of a species is and what it
// is doing, every so often: its position, how far it came since the line before and how far its clips moved it in that
// time (the same when its feet do not slide), the way it faces, its strategy and the strategy's sub state, its body's
// state (on a vertex path also the path state's mode and nodes), and the clip it plays with the clip's position and
// length. Every strategy one starts has a line of its own. For what a picture cannot show: why an animal stays where it is, and whether it covers the ground its clip
// does. Only the log changes, the game does not. Not part of the original game.
//
// Given in a route ("option --watch-pinata 33:0.5", docs/native_routes.md).

#include <cstdint>
#include <string_view>

#include "game/avatar/avatar_types.h"

namespace detip::native::debug {

// The species to watch, from a list such as "33:0.5,135:2": the tag and the seconds of the game's clock between two
// lines (0 for every frame), commas between. An empty list ends the watch. False when it does not read; then none is.
bool debugWatchConfigure(std::string_view list);

// Called each frame beside debugStrategyTick (meAppTickCallback).
void debugWatchTick();

// Called as an animal starts a strategy: one that is watched has it in the log, with the one before and the flags its body
// has set then, as an animal may go through several within one frame.
void debugWatchStrategy(const avatar::avatarInst_s* animal, int32_t strategy, int32_t previous);

}  // namespace detip::native::debug
