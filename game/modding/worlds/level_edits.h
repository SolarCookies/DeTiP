#pragma once

// The mods' edits made on a level's markers, before anything is made of them (docs/native_fabric_worlds.md 2): a marker
// added, one of the level's own changed, or one left out. No state of the game is read here: what a name stands for is
// asked of the Names given, so a test makes its own.

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/content.h"
#include "game/marker/marker_types.h"

namespace detip::native::modding::worlds {

// The first unique id a mod's marker gets when it has none of its own. The levels' own are far below.
inline constexpr uint16_t kFirstModMarker = 40000;

// What an edit's names stand for in the game.
struct Names {
  // The aid of an asset that is there, by its whole name ("aid_model_pinata_avatar_prop_barrel_default").
  std::function<bool(std::string_view name, uint8_t* aid)> asset;
  // The whole name of the asset a Model asset of a mod's ("MyMod/BarrelModel") was made into; empty, with the reason in *why,
  // when there is none.
  std::function<std::string(std::string_view path, std::string* why)> ownModel;
  // A pinata tag by its name or number, 0 for none.
  std::function<int32_t(std::string_view name)> tag;
  // A sound cue's hash, 0 for a name that can't be one.
  std::function<uint32_t(std::string_view name)> cue;
  // Whether the game has a class of the name, and whether what the marker makes is of it or of one derived from it.
  std::function<bool(std::string_view name)> isClass;
  std::function<bool(const marker::marker_s& marker, std::string_view name)> makesOne;
  // Whether a tag is a mod's signpost to a world of its own.
  std::function<bool(int32_t tag)> isWaySign;
  // What a marker makes, for the log ("Prop_howtolink", "aid_model_...").
  std::function<std::string(const marker::marker_s& marker)> describe;
  // The tag of the signpost to a mod's world by its path; 0, with the reason in *why, for none.
  std::function<int32_t(std::string_view world, std::string* why)> signTo;
};

enum class Change : uint8_t { kNone, kAdded, kChanged, kRemoved };

struct EditResult {
  Change change = Change::kNone;
  std::string done;                   // what it did to one of the level's own, for the log; empty for one it added
  std::vector<std::string> problems;  // what its author has to know, whether or not it was made
};

// Which of the mods' edits one is, which the marker of an avatar it spawns keeps (marker_ModAvatar_Structure_s).
struct EditId {
  uint32_t level = 0;
  uint32_t edit = 0;
};

// The level of a mod's world before its edits, from the markers of the world it is made from: without the kinds of object the
// mod's own stand in for, and of the garden's only its scenery, as the rest is the player's garden (docs/native_fabric_worlds.md
// 14.5).
void StartWorld(std::span<const std::string> ownedKinds, bool fromGarden, std::vector<marker::marker_s>& markers);
// The way back put into a mod's world whose edits left it without one: where the world it is made from has it, given the
// markers of that.
void KeepWayBack(std::span<const marker::marker_s> from, std::vector<marker::marker_s>& markers);

// The path of the material an edit dresses its object in; empty for one that names none.
std::string MaterialOf(const fabric::content::WorldEdit& edit);

// Makes one edit on a level's markers.
EditResult MakeEdit(const fabric::content::WorldEdit& edit, EditId id, const Names& names, std::vector<marker::marker_s>& markers);

}  // namespace detip::native::modding::worlds
