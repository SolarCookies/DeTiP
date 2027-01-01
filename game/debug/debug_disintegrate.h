#pragma once

// debug disintegrate, native only: the --disintegrate test option (app/main.cpp). From a second of the run the avatar of
// a tag nearest the shown cursor breaks up into pieces and flies to another avatar of the scene, as a pinata packed into
// a crate does (supportPinataAvatarHideRemoveToParty with its effect, the call the crate's storage and the hide message
// make), so a hidden test run reaches the disintegrate effect without driving the Post Office and the packing mode. The
// --reconstruct option, on the same schedule, has the animal of a tag nearest the cursor try its reconstructing strategy
// (1187: it falls to pieces and puts itself back together through the reform effect's shafts), as a smashed animal
// does. An entry of --disintegrate that ends in ":gone", such as "130:2261:gone", takes every avatar of the tag out of the
// garden for good instead, as the content of a crate sent away is, so a test can go on without them.
// With ":gone=<tag>" it waits until an avatar of that tag is there, such as Storkos (385) for an egg's parents.
// Not part of the original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --romance's.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::debug {

// The disintegrations to make, from a list such as "130.5:135": the second of the run (fractions allowed), a colon and
// the avatar's tag. False
// when the list does not read; then none are made.
bool debugDisintegrateConfigure(std::string_view list);

// The reconstructions to make, from a list read as the disintegrations' ("<second>:<tag>", commas between). False when
// the list does not read; then none of it is made.
bool debugReconstructConfigure(std::string_view list);

// Called each frame of the garden being played (beside debugRomanceTick): each disintegration and reconstruction whose
// second has come is made once an avatar of its tag is in the garden.
void debugDisintegrateTick(garden::gardenMain_s* gardenMain);

}  // namespace detip::native::debug
