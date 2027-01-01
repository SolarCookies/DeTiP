#pragma once

// modding game, native only: what the game itself tells the fabric before any mod is read (modding_features.cpp, the
// first feature): the languages its texts come in, so a mod's texts and translations show in the player's.

namespace detip::native::modding {

void DeclareGame();

}  // namespace detip::native::modding
