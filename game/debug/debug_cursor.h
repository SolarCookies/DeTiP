#pragma once

// debug cursor, native only: the --cursor-to test option (app/main.cpp). At a second of the run the garden's cursor is
// put on the avatar of a tag closest to it (a poppy, 1073; a seed hole, 499; the crate, 173), as if the player had
// steered it there with the left stick, so that a hidden test run can aim at objects the shoulder buttons do not snap
// to. Only the cursor's position changes: what it then targets and what the buttons do there is the game's own. Not
// part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --spawn-pinata's.

#include <string_view>

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The moves to make, from a list such as "300:1073,340-350:65:resident,360:1073@-39/53": the second of the run (or a
// first and a last second, to keep the cursor on the avatar in between, for one that walks), a colon and the tag of the
// avatar to move the cursor onto: the one closest to the cursor, or with "@<x>/<z>" the one closest to that point of
// the garden; ":resident" or ":visitor" after the tag passes over the tag's visitors or its residents, ":other" after
// those passes over the one closest to the cursor when the move starts (a pinata's partner, once the pinata is picked),
// and ":outdoors" after those passes over any inside something (an animal in its home).
// "<second>:@<x>/<z>" with no tag puts the cursor on that point of the garden itself (to place what it carries there).
// False when the list does not read; then none are made.
bool debugCursorConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugSpawnTick): each move whose second has come puts the
// cursor on the closest avatar of its tag. One with no such avatar in the scene yet is tried again the next frame.
void debugCursorTick(garden::gardenMain_s* gardenMain);

// Whether an animal is in its home or inside something else (its pinata body says so); false for an avatar that is not
// an actor. Shared with --romance.
bool debugAvatarIsIndoors(avatar::avatarInst_s* avatar);

}  // namespace detip::native::debug
