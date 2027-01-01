#pragma once

// photo_crates, native only: the packed crates in a photo's PNG (docs/native_photos.md). Each crate is kept as the game
// sends one to a friend, a digital object's header and its version 2 create message, with the keys of the mod tags in it
// (docs/native_tags.md 3.9), since a mod's tag has another number on another player's game.
//
// A picture can come from anyone, so nothing in it is believed: a crate is read under a guard and checked before the game
// gets to see it (obj_netsync_guard.h).

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "game/tags/tags_raw.h"
#include "ml/ml_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::photos {

// The PNG chunk the crates are in: small first letters (not needed to show the picture, and private) and a small last one
// (an editor that does not know it may keep it).
inline constexpr std::array<char, 4> kCratesChunk = {'d', 'p', 'C', 'r'};

struct PhotoCrate {
  std::vector<uint8_t> data;
  tags::RawTags tags;
};

// Whether a crate can go into a photo: one the player packs or one received, closed and with something in it.
bool IsSharedCrate(const avatar::avatarInst_s* avatar);

// The crates as they are sent, without their coins and without the player's account id. Each stays as it was in the garden.
// On the game's thread.
std::vector<PhotoCrate> PackCrates(std::span<avatar::avatarInst_s* const> crates);

// The chunk's data and back; none for data that is damaged or of a later version.
std::vector<uint8_t> WriteCrates(const std::vector<PhotoCrate>& crates);
std::optional<std::vector<PhotoCrate>> ReadCrates(std::span<const uint8_t> chunk);

// The key of a thing in the crate whose mod is missing; empty when it can be made.
std::string MissingMod(const PhotoCrate& crate);

// A pinata of the scene as a crate it alone is packed in. It is not to be used after this but to be removed. On the game's
// thread.
PhotoCrate PackAlone(app::appScene_s* scene, avatar::avatarInst_s* avatar);

// The crate read, checked and made, closed and received, in no scene: nothing of it is seen, saved or sent to other players.
// Null (logged) when it is refused. Its owner frees it with FreeCrate. On the game's thread, with the player's garden in play.
avatar::avatarInst_s* MakeCrate(const PhotoCrate& crate, app::appScene_s* scene, const ml::mlVec& at);
// What is still in a crate, packed again. None when nothing is.
std::optional<PhotoCrate> PackRest(avatar::avatarInst_s* crate);
void FreeCrate(avatar::avatarInst_s* crate);

// The crate read, checked and put with the received crates at the post office. False (logged) when it is refused.
bool DeliverCrate(const PhotoCrate& crate);

}  // namespace detip::native::photos
