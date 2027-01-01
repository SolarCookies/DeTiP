// What the game does for the mods' avatars (game/modding/avatars), for a test that declares the game's names without the
// game: an avatar is only its id, and nothing is shown. No Romance Maze asset is looked at either (game/modding/mazes).

#include "game/modding/avatars/avatars.h"
#include "game/modding/mazes/maze_asset.h"

namespace detip::native::modding::avatars {

uint64_t MakePlace(const fabric::content::BackingRequest& request) {
  return request.avatar;
}

void MovePlace(uint64_t, const fabric::content::Transform&) {}

void RemovePlace(uint64_t) {}

fabric::Object ObjectOfPlace(uint64_t) {
  return {};
}

uint64_t MakeItem(const fabric::content::BackingRequest& request) {
  return request.avatar;
}

void MoveItem(uint64_t, const fabric::content::Transform&) {}

void RemoveItem(uint64_t) {}

fabric::Object ObjectOfItem(uint64_t) {
  return {};
}

void ShowItem(uint64_t, const fabric::content::AvatarValues&) {}

void ShowPlace(uint64_t, const fabric::content::AvatarValues&) {}

std::vector<std::string> TagNames() {
  return {};
}

std::vector<std::string> PatternPaths() {
  return {};
}

bool PlaceOfPatched(const fabric::Object&, fabric::content::Transform&) {
  return false;
}

void ShowPatched(const fabric::Object&, const fabric::content::AvatarValues&) {}

void RemovePart(fabric::content::ComponentContext&) {}

void ShowModel(fabric::content::ComponentContext&) {}

void AttachEmitter(fabric::content::ComponentContext&) {}

void ApplyEmitter(fabric::content::ComponentContext&) {}

void AttachBone(fabric::content::ComponentContext&) {}

void ApplyBone(fabric::content::ComponentContext&) {}

std::optional<fabric::content::Transform> PlaceOfBone(uint32_t) {
  return std::nullopt;
}

void AttachLight(fabric::content::ComponentContext&) {}

void ApplyLight(fabric::content::ComponentContext&) {}

void AttachPhysics(fabric::content::ComponentContext&) {}

void TickPhysics(fabric::content::ComponentContext&) {}

void ApplyPhysics(fabric::content::ComponentContext&) {}

void DetachPhysics(fabric::content::ComponentContext&) {}

void ShowCursorColour(fabric::content::ComponentContext&) {}

void HideCursorColour(fabric::content::ComponentContext&) {}

}  // namespace detip::native::modding::avatars

namespace detip::native::modding::mazes {

std::vector<std::string> CheckMaze(const std::string&) {
  return {};
}

}  // namespace detip::native::modding::mazes
