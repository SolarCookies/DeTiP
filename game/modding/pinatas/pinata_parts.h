#pragma once

// The parts of the two species that only ever hatch from an egg (docs/native_fabric_variants.md 17.4): the Choclodocus has a head, a
// body and a tail of three kinds each and a colour, the Dragonache its teeth, wings, head, back, tail and skin. The game picks
// them as the egg hatches, so one that comes any other way has none: a Choclodocus is black, without its head and its middle.
//
// Threads: the game's thread.

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::pinatas {

// Gives a pinata that was made without an egg the parts it lacks: for whatever a mod's world or a test brings, right after it was
// made. Nothing for every other species and for one that has its parts. The player's stats, which keep how the first one they
// hatched looked for the journal, stay as they are.
void GiveMissingParts(avatar::avatarInst_s* pinata);

}  // namespace detip::native::modding::pinatas
