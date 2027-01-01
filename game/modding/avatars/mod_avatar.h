#pragma once

// The class of a mod's avatar, modAvatar (docs/native_fabric_worlds.md 3): an avatar of the game's own with nothing to
// see of itself, below the class `avatar`. The game puts it in the scene, ticks it and takes it out as it does its own,
// and each of those is told to the fabric (fabric/content/content.h, AvatarEntered and the three after it), which runs
// its components, its scripts and its graphs. What a component shows is an object of the same class hung on it, which
// moves, turns and scales with it and goes with it.
//
// The class is added to the game's table only while mods are loaded, after every class of the game's, so no class of
// the game's has another id with mods than without. No save holds an object of it: the mods' part of the save has the
// saved ones (fabric/content/content.h, WorldSaveData).

#include <cstdint>
#include <memory>
#include <string>

#include "fabric/content/content.h"
#include "game/avatar/avatar_types.h"

namespace detip::native::modding::avatars {

// What a component's object does of its own while it's in its scene: an effect played, a light carried. It goes with the
// object.
class PartWork {
 public:
  virtual ~PartWork() = default;
  // The object is in its scene, on what it hangs on.
  virtual void Entered([[maybe_unused]] avatar::avatarInst_s& object) {}
  // It ticked, after what it hangs on. Its matrix is of the tick before until it's built (avatarMtxBuild).
  virtual void Tick([[maybe_unused]] avatar::avatarInst_s& object, [[maybe_unused]] float seconds) {}
  // It leaves its scene, still whole.
  virtual void Left([[maybe_unused]] avatar::avatarInst_s& object) {}
};

// What an object is made as.
struct ObjectRequest {
  uint32_t id = 0;                     // the fabric's: the avatar's, or the component's that shows it
  avatar::avatarInst_s* on = nullptr;  // for a component's, what it hangs on, any avatar of the game's; null for an avatar's own
  fabric::content::Transform at;       // in the world, or on what it hangs on
  uint8_t model[avatar::kAidSize] = {};
  uint8_t animation[avatar::kAidSize] = {};
  bool shadow = false;
  bool of_level = false;
  std::unique_ptr<PartWork> work;  // for a component's
};

// Adds the class to the game's table. Once, before the table is sorted by name (obj/obj.h, objDefInitGameExtensions).
void AddClass();

// Makes one in the scene. Null, with `why`, when it can't be. It enters the scene on the scene's next tick, or at once
// when made while others enter. One that hangs on an object of this class takes its scale; one on another of the game's
// objects doesn't, as the scale a species or an item is drawn at is no part of the avatar's.
avatar::avatarInst_s* Make(ObjectRequest request, app::appScene_s* scene, std::string* why);
// Makes the object that shows a component, on `on` and in its scene. Throws when it can't be, as a component's attach may.
avatar::avatarInst_s& MakePart(avatar::avatarInst_s& on, ObjectRequest request);
// Whether an object is of the class. The game never saves one: an avatar is saved in the mods' part of the save, and a
// component's object, which hangs on another, is made again with its avatar.
bool IsModAvatar(const avatar::avatarInst_s& object);
// The object made for an id, while it's there; null for none, or one on its way out.
avatar::avatarInst_s* Find(uint32_t id);
// What a component's object does (ObjectRequest::work); null for none.
PartWork* WorkOf(avatar::avatarInst_s* object);
// Puts one somewhere else, as ObjectRequest::at says where.
void Place(avatar::avatarInst_s* object, const fabric::content::Transform& at);
// Takes one out of its scene, with those hung on it.
void Remove(avatar::avatarInst_s* object);

// A scene is about to go: those made for it that never entered it go first, as the game only tells the ones that did.
void SceneGoes(app::appScene_s* scene);

}  // namespace detip::native::modding::avatars
