// What the game makes for the mods' avatars, and the markers that place a level's.

#include <cstdint>
#include <format>
#include <numbers>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "fabric/content/content.h"
#include "fabric/game_api.h"
#include "game/avatar/avatar.h"
#include "game/marker/marker.h"
#include "game/marker/marker_pending.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/avatars/interact.h"
#include "game/modding/avatars/item_fall.h"
#include "game/modding/avatars/mod_avatar.h"
#include "game/modding/avatars/object_patches.h"
#include "game/modding/modding_world.h"
#include "game/modding/worlds/level_load.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_crate_pending.h"
#include "game/tags/tags.h"

namespace detip::native::modding::avatars {

namespace {

using fabric::content::BackingRequest;
using fabric::content::Transform;

// The scene whose level is being made, while one of its markers spawns an avatar; null otherwise, when an avatar goes to
// the scene the player is in.
app::appScene_s* gLevelScene = nullptr;

// gardenBudgetSetException's arguments for none (marker/marker_pinataplacetag.cpp).
constexpr int32_t kNoException = 1;
constexpr int32_t kNoExceptionClass = 46;

class LevelSpawn {
 public:
  explicit LevelSpawn(app::appScene_s* scene) { gLevelScene = scene; }
  ~LevelSpawn() { gLevelScene = nullptr; }
  LevelSpawn(const LevelSpawn&) = delete;
  LevelSpawn& operator=(const LevelSpawn&) = delete;
};

// An avatar's handle is its own id, which its object is kept by.
avatar::avatarInst_s* ObjectOf(uint64_t handle) {
  return Find(static_cast<uint32_t>(handle));
}

// Where what is made now goes.
app::appScene_s* SceneToMakeIn() {
  return gLevelScene != nullptr ? gLevelScene : CurrentScene();
}

fabric::Object AvatarObject(uint64_t handle) {
  static const fabric::TypeDef* const type = fabric::FindType("tip.Avatar");
  return {.handle = handle, .type = type};
}

struct GamePlace {
  ml::mlVec position;
  ml::mlRot_s rotation;
};

GamePlace GamePlaceOf(const Transform& at) {
  constexpr double kRadians = std::numbers::pi / 180.0;
  return {
      .position = {static_cast<float>(at.position[0]), static_cast<float>(at.position[1]), static_cast<float>(at.position[2])},
      .rotation = {static_cast<float>(at.rotation[0] * kRadians), static_cast<float>(at.rotation[1] * kRadians), static_cast<float>(at.rotation[2] * kRadians)},
  };
}

// The execute function of the ModAvatar markers: the avatar their map edit spawns, in the scene being made.
void SpawnMarker(marker::marker_Common_Structure_s* marker, app::appScene_s* scene) {
  std::string_view world;
  const fabric::content::WorldEdit* const edit = worlds::EditOfMarker(*marker::markerAs<marker::marker_ModAvatar_Structure_s>(marker), &world);
  if (edit == nullptr) {
    return;
  }
  const LevelSpawn level(scene);
  std::string why;
  std::vector<std::string> dropped;
  if (fabric::content::SpawnAvatar({.path = edit->spawn, .at = edit->at, .values = edit->spawn_values, .world = std::string(world), .of_level = true}, &why, &dropped) == 0) {
    fabric::content::WorldEditProblem(*edit, why);
  }
  for (const std::string& problem : dropped) {
    fabric::content::WorldEditProblem(*edit, problem);
  }
}

}  // namespace

uint64_t MakePlace(const BackingRequest& request) {
  std::string why;
  if (Make({.id = request.avatar, .at = request.at, .of_level = gLevelScene != nullptr}, SceneToMakeIn(), &why) == nullptr) {
    throw std::runtime_error(why);
  }
  ShowPlace(request.avatar, request.values);
  return request.avatar;
}

void ShowPlace(uint64_t handle, const fabric::content::AvatarValues& values) {
  if (const avatar::avatarInst_s* const object = ObjectOf(handle)) {
    SetInteraction(static_cast<uint32_t>(handle), HandleOf(*object), true, values);
  }
}

void MovePlace(uint64_t handle, const Transform& to) {
  if (avatar::avatarInst_s* const object = ObjectOf(handle)) {
    Place(object, to);
  }
}

void RemovePlace(uint64_t handle) {
  if (avatar::avatarInst_s* const object = ObjectOf(handle)) {
    Remove(object);
  }
}

fabric::Object ObjectOfPlace(uint64_t handle) {
  const avatar::avatarInst_s* const object = ObjectOf(handle);
  return object != nullptr ? AvatarObject(HandleOf(*object)) : fabric::Object{};
}

// A level's is made whatever the garden has already, as the game's own markers make theirs. It isn't saved, as it's made
// again with the level: it's flagged as the avatar markers flag theirs.
uint64_t MakeItem(const BackingRequest& request) {
  const int32_t tag = TagOfClass(request.path);
  if (tag == tags::kNoTag) {
    throw std::runtime_error(std::format("{} has no item of the game's, as the report said when its mod was loaded", request.path));
  }
  app::appScene_s* const scene = SceneToMakeIn();
  if (scene == nullptr) {
    throw std::runtime_error("the game is in no world");
  }
  const GamePlace place = GamePlaceOf(request.at);
  if (gLevelScene != nullptr) {
    garden::gardenBudgetSetException(tag, support::supportPinataTagClassify(tag));
  }
  avatar::avatarInst_s* const object = spawn::spawn_supportPinataCreateGeneral(scene, &place.position, &place.rotation, 1.0f, tag, 1.0f, 0u);
  if (gLevelScene != nullptr) {
    garden::gardenBudgetSetException(kNoException, kNoExceptionClass);
  }
  if (object == nullptr) {
    throw std::runtime_error("the game made no such item: the garden may be full");
  }
  if (gLevelScene != nullptr) {
    object->createdFromMarker = 1;
  }
  Expect(*object, request.avatar);
  ShowItem(HandleOf(*object), request.values);
  return HandleOf(*object);
}

void MoveItem(uint64_t handle, const Transform& to) {
  avatar::avatarInst_s* const object = ObjectOfHandle(handle);
  if (object == nullptr) {
    throw std::runtime_error("the item is gone");
  }
  const GamePlace place = GamePlaceOf(to);
  avatar::avatarPosSet(object, &place.position);
  avatar::avatarRotSetPYR(object, &place.rotation);
  FallAgain(handle);
}

void RemoveItem(uint64_t handle) {
  if (avatar::avatarInst_s* const object = ObjectOfHandle(handle)) {
    scene::sceneAvatarRemoveInstX(object);
  }
}

fabric::Object ObjectOfItem(uint64_t handle) {
  return AvatarObject(handle);
}

void ShowItem(uint64_t handle, const fabric::content::AvatarValues& values) {
  ShowObject(handle, !ValueOf<bool>(values, "hide_item"));
  SetInteraction(AvatarOfItem(handle), handle, false, values);
}

void Ready() {
  AddClass();
  FindItemClasses();
  TickPatched();
  marker::markerGetExecuteTable()[marker::kMarkerTypeModAvatar] = SpawnMarker;
}

void Tick([[maybe_unused]] float seconds) {
  TickObjects();
  TickPatched();
  FireInteractions();
}

}  // namespace detip::native::modding::avatars
