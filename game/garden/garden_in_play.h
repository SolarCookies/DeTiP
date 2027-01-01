#pragma once

// garden_in_play, native only: the player's garden once things can be made and packed in it.

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::garden {

// The main garden's scene while it is in play and made after its background; null otherwise. The title's garden is a main
// garden scene too, but only a preview without its labels, which packing a crate reads.
app::appScene_s* gardenMainGetSceneInPlay();

}  // namespace detip::native::garden
