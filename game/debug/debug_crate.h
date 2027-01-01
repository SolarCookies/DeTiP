#pragma once

// debug crate, native only: the --give-crate test option (app/main.cpp). Crates are put into the crate table the post
// office's Received Crates list shows, as the digital objects bring them in (game_digitalobjects.h), so a hidden test
// run can show the list without Xbox Live. Each crate is made as the game makes one it sends at once
// (supportPinataCrateSendInstantly): a crate (tag 171) made in the garden, the items made and packed into it, its data
// written as the game writes a crate it sends (xenontvDigitalObjectsWriteDataRetrieveBufferFromObj), and the crate and
// the items deleted again. The data is then added to the table as the digital objects controller adds a received gift
// (gameDigtialObjectsAdd, counted as added since the last mail). The kinds:
//
// - `returned`: the player's own crate that could not be delivered and came back, its header flagged 0x2 as
//   meEntitySceneControlPinataDigitalObjectsGiftOnRollback flags a gift the service rolled back.
// - `self`: the player's own crate sent to themselves (every crate sent while not signed in to Live), its header
//   flagged 0x10 as entityAvatarPinataCrateInstSend flags a crate it sends to its sender.
// - `mystery`: a crate from someone else, neither flag set and another sender's id in its header.
//
// Three more kinds put the things away in the garden itself, to save it with them, two get them out again and one hatches an
// egg taken out:
//
// - `packed`: the crate stays in the garden with the made things packed in it, as a player packs one.
// - `placed`: the crate is put in the garden from its sent data, as the post office places a received one: it holds
//   create params, no avatars.
// - `store`: the things go into the store, as one a player puts in it.
// - `open`: every crate in the garden is opened, and what it held is in the garden (the tag and count are not used).
// - `take`: that many of the tag are taken out of the store.
// - `hatch`: that many eggs of the tag in the garden hatch, for the Choclodocus' (208), which never does by itself.
//
// Only the arrival is the test's: what the post office does with the crates is the game's own. Not part of the
// original game.
//
// The seconds are the game clock's (platform_time.h, GameNow), as --plant-seed's.

#include <string_view>

namespace detip::native::debug {

// The crates to give, from a list such as "100:returned:65:1,100:mystery:444:3": the second of the run (optional;
// without one the crate is given in the first frame of the main garden), the kind (one of the above), the tag
// of the item packed and how many, and for pinatas a mod's custom variant they are, such as "100:self:96:1:MyMod/Orange".
// False when the list does not read; then none are given.
bool debugCrateConfigure(std::string_view list);

// Called each frame beside the digital objects' tick (meAppTickCallback): each crate whose second has come is made in
// the main garden and added to the crate table. One that cannot be made yet (the main garden is not up) is tried again
// the next frame.
void debugCrateTick();

}  // namespace detip::native::debug
