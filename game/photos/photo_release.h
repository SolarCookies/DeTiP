#pragma once

// photo_release, native only: what a picture holds put straight into the player's hand to be placed (docs/native_photos.md).
// It is the game's own unpacking of a crate, without a crate in the garden. Once everything is placed it ends by itself, and the
// picture is deleted unless the cheat Keep Packed Pictures is on. What the player does not place stays in the picture. The
// game's thread only.

#include <string>
#include <vector>

#include "game/photos/photo_crates.h"

namespace detip::native::photos {

// The crates of a picture, to be placed one after another as soon as the garden and the cursor are free. `content` is the photo's
// in My Photos, empty for a dropped picture; `file` its name in the pictures folder, empty for a photo without a picture.
void photoRelease(std::string content, std::string file, std::vector<PhotoCrate> crates);

// Whether the player is in a garden things can be placed in: their own, in play, and as its host.
bool photoReleaseIsPossible();

void photoReleaseTick();

}  // namespace detip::native::photos
