#pragma once

// debug spawn, native only: the --spawn-pinata test option (app/main.cpp). At a second of the run a visitor of a
// species is put in the garden's visitor generator, the way the generator brings one of its own: queued on its create
// list (generator2CreateListAdd, its bundles loading), then spawned from an entry point by spawn_wildpinata once they
// are loaded. It only asks the generator for the visitor; whether one may come (the visitor limit, the garden budget)
// and everything after its spawn is the game's own. Asked for, the visitor is then made a resident as soon as one of
// its species is in the garden's scene and not a resident yet (the message the BecomeResident strategy's end sends, and
// the residence taken in as it then is: named and counted), without playing through its residency requirements. A
// species the game keeps out until the player has met its unblock requirements (Dragonfly, Parrot and nine more) waits
// outside at its obstacle, as it always does; brought as a resident its way is opened first. Not
// part of the original game: a hidden test run uses it to get pinatas into a new garden without playing up to the
// first visitor.
//
// A visitor given a mod's custom variant (docs/native_fabric_variants.md 17.4) becomes it as soon as it is in the garden's scene,
// resident or not.
//
// The seconds are the game clock's (platform_time.h, GameNow): in a recorded run, whose clock holds still during the
// boot, they count from the first frame, and a replay brings the visitors on the same frames.

#include <string_view>

namespace detip::native::garden {

struct gardenMain_s;

}  // namespace detip::native::garden

namespace detip::native::generator2 {

struct generator2Generator_s;

}  // namespace detip::native::generator2

namespace detip::native::debug {

// The visitors to bring, from a list such as "worm:120,135:150:resident": a species by its tag or its shortest name (the
// last part of its tag name, such as worm for animal_worm), a colon and the second of the run, ":resident" for one
// to become a resident, and ":MyMod/Orange" for one that is a mod's custom variant. False when the list does not read; then none come.
bool debugSpawnConfigure(std::string_view list);

// Called from the visitor generator's frame (generator2GeneratorTick) of the garden being played: each visitor whose
// second has come is queued on that generator's create list. One the generator refuses is tried again the next frame.
void debugSpawnTick(garden::gardenMain_s* gardenMain, generator2::generator2Generator_s* generator);

}  // namespace detip::native::debug
