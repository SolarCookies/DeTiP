#include "game/modding/avatars/object_patches.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "fabric/report.h"
#include "game/avatar/avatar.h"
#include "game/modding/avatars/avatars.h"
#include "game/modding/avatars/component_values.h"
#include "game/modding/avatars/game_objects.h"
#include "game/modding/items/item_register.h"
#include "game/modding/materials/materials.h"
#include "game/modding/modding_handles.h"
#include "game/modding/modding_species.h"
#include "game/modding/modding_world.h"
#include "game/modding/things/thing_names.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/variants/variant_looks.h"
#include "game/modding/variants/variant_wearers.h"
#include "game/scene/scene_types.h"
#include "game/tags/tags.h"

namespace detip::native::modding::avatars {

namespace {

using avatar::avatarInst_s;
using fabric::content::PatchedKey;

constexpr std::string_view kByTag = "tag";
constexpr std::string_view kByPattern = "pattern";
constexpr int32_t kAnimalClass = 0;  // supportPinataTagClass_e

// What the loaded patches name.
struct Named {
  uint64_t loads = 0;  // PatchesLoaded as it was read
  std::unordered_map<int32_t, std::vector<std::string>> tags;  // the keys that stand for each tag
  std::set<std::string> patterns;                              // lower case paths
};

Named& NamedByPatches() {
  static auto* const named = new Named();
  return *named;
}

// The objects the fabric was told, by their handles (game_objects.h).
struct Told {
  std::set<uint64_t> tagged;
  std::map<uint64_t, std::string> patterned;  // with the pattern each was told by
  std::set<uint64_t> hidden;                  // the ones a patch hides
  std::set<uint64_t> dressed;                 // the ones that wear a patch's material
};

Told& Objects() {
  static auto* const told = new Told();
  return *told;
}

// The tag a patch's key names: the game's or a mod's by its name, a mod's item by its asset, a species as an asset names one.
int32_t TagOfKey(const std::string& key) {
  if (const int32_t tag = things::TagNamed(key); tag != tags::kNoTag) {
    return tag;
  }
  const int32_t item = items::TagOf(key);
  return item != tags::kNoTag ? item : SpeciesTagOf(key);
}

// True when the patches were loaded since the last time.
bool ReadNamed() {
  Named& named = NamedByPatches();
  const uint64_t loads = fabric::content::PatchesLoaded();
  if (named.loads == loads) {
    return false;
  }
  named = {.loads = loads, .tags = {}, .patterns = {}};
  for (const PatchedKey& patched : fabric::content::PatchedKeys(kByTag)) {
    const int32_t tag = TagOfKey(patched.key);
    if (tag == tags::kNoTag) {
      fabric::GameWarn("{} is put on \"{}\", and the game has no tag of that name", patched.patch, patched.key);
      continue;
    }
    std::vector<std::string>& keys = named.tags[tag];
    if (std::ranges::find(keys, patched.key) == keys.end()) {
      keys.push_back(patched.key);
    }
  }
  for (const PatchedKey& patched : fabric::content::PatchedKeys(kByPattern)) {
    if (variants::LoadedVariantAssets().FindPattern(patched.key) == nullptr) {
      fabric::GameWarn("{} is put on the pattern \"{}\", which no mod that is on has", patched.patch, patched.key);
      continue;
    }
    named.patterns.insert(variants::Lowered(patched.key));
  }
  return true;
}

void TellPattern(const avatarInst_s& pinata) {
  const variants::Requirement* const look = variants::LookShownBy(&pinata).requirement;
  const std::string pattern = look != nullptr ? variants::Lowered(look->pattern) : std::string();
  const bool patched = NamedByPatches().patterns.contains(pattern);
  std::map<uint64_t, std::string>& patterned = Objects().patterned;
  const uint64_t handle = HandleOf(pinata);
  const auto told = patterned.find(handle);
  if (told == patterned.end() ? !patched : patched && told->second == look->palette + pattern) {
    return;
  }
  if (!patched) {
    patterned.erase(told);
    fabric::content::ObjectEntered(kByPattern, modding::ObjectOf(&pinata), {});
    return;
  }
  // A palette gives the exposed values of its pattern's patches its own, so another palette is told too.
  patterned[handle] = look->palette + pattern;
  const variants::Palette* const palette = variants::LoadedVariantAssets().FindPalette(look->palette);
  fabric::content::ObjectEntered(kByPattern, modding::ObjectOf(&pinata), {pattern}, palette != nullptr ? palette->exposed_values : std::map<std::string, std::string>());
}

// Every pinata of the scene the player is in; one elsewhere keeps what it was told by.
void TellPatterns() {
  if (NamedByPatches().patterns.empty() && Objects().patterned.empty()) {
    return;
  }
  const app::appScene_s* const scene = CurrentScene();
  for (const ds::dsLinkedListNode_s* node = scene != nullptr ? scene->obj.avatarListSentinel.nextPtr.get() : nullptr; node != nullptr; node = node->nextPtr) {
    const avatarInst_s& object = *avatar::avatarInstFromAvatarListNode(const_cast<ds::dsLinkedListNode_s*>(node));
    if (tags::Info(object._pinata.tag).tagClass == kAnimalClass && object._pinata.tag != tags::kNoTag && ObjectOfHandle(HandleOf(object)) != nullptr) {
      TellPattern(object);
    }
  }
}

void KeepHidden() {
  for (const uint64_t handle : Objects().hidden) {
    if (avatarInst_s* const object = ObjectOfHandle(handle)) {
      TakeFromDrawLists(object);
    }
  }
}

void Forget(uint64_t handle) {
  Told& told = Objects();
  const bool known = told.tagged.erase(handle) + told.patterned.erase(handle) != 0;
  told.hidden.erase(handle);
  told.dressed.erase(handle);
  if (known) {
    fabric::content::ObjectLeft({.handle = handle, .type = nullptr});
  }
}

}  // namespace

void PatchedEntered(const avatarInst_s& object) {
  const Named& named = NamedByPatches();
  if (named.tags.empty()) {
    return;
  }
  const auto found = named.tags.find(object._pinata.tag);
  if (found == named.tags.end() || WorldOfScene(object.scene).empty()) {
    return;
  }
  Objects().tagged.insert(HandleOf(object));
  fabric::content::ObjectEntered(kByTag, modding::ObjectOf(&object), found->second);
}

void PatchedLeaves(const avatarInst_s& object) {
  if (!Objects().tagged.empty() || !Objects().patterned.empty()) {
    Forget(HandleOf(object));
  }
}

void PatchedOfWorld() {
  const app::appScene_s* const scene = CurrentScene();
  if (NamedByPatches().tags.empty() || scene == nullptr) {
    return;
  }
  for (ds::dsLinkedListNode_s* node = scene->obj.avatarListSentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    if (const avatarInst_s& object = *avatar::avatarInstFromAvatarListNode(node); ObjectOfHandle(HandleOf(object)) != nullptr) {
      PatchedEntered(object);
    }
  }
}

void PatchedGoWith(const app::appScene_s* scene) {
  std::set<uint64_t> told = Objects().tagged;
  for (const auto& [handle, pattern] : Objects().patterned) {
    told.insert(handle);
  }
  for (const uint64_t handle : told) {
    if (const avatarInst_s* const object = ObjectOfHandle(handle); object == nullptr || object->scene == nullptr || object->scene == scene) {
      Forget(handle);
    }
  }
}

void TickPatched() {
  if (ReadNamed()) {
    PatchedOfWorld();
  }
  TellPatterns();
  KeepHidden();
}

std::vector<std::string> TagNames() {
  std::vector<std::string> names;
  for (int32_t tag = tags::kNullTag + 1; tag < tags::End(); ++tag) {
    if (tags::IsTag(tag)) {
      names.emplace_back(things::WithoutPrefix(tags::Info(tag).key, "tip:"));
    }
  }
  return names;
}

std::vector<std::string> PatternPaths() {
  std::vector<std::string> paths;
  for (const auto& [lowered, pattern] : variants::LoadedVariantAssets().patterns) {
    paths.push_back(pattern.path);
  }
  return paths;
}

bool PlaceOfPatched(const fabric::Object& object, fabric::content::Transform& at) {
  const avatarInst_s* const inst = ObjectOfHandle(object.handle);
  if (inst == nullptr) {
    return false;
  }
  at = PlaceOf(*inst);
  return true;
}

void ShowPatched(const fabric::Object& object, const fabric::content::AvatarValues& values) {
  avatarInst_s* const inst = ObjectOfHandle(object.handle);
  if (inst == nullptr) {
    return;
  }
  const std::string material = ValueOf<std::string>(values, "material");
  if (std::string why; !material.empty() && !materials::MaterialPutOn(inst, material, &why)) {
    fabric::GameWarn("a patch's material isn't shown on a {}: {}", tags::Name(inst->_pinata.tag), why);
  } else if (!material.empty()) {
    Objects().dressed.insert(object.handle);
  } else if (Objects().dressed.erase(object.handle) != 0) {
    materials::MaterialTakeOff(inst);
  }
  if (ValueOf<bool>(values, "hide_object")) {
    Objects().hidden.insert(object.handle);
    TakeFromDrawLists(inst);
  } else if (Objects().hidden.erase(object.handle) != 0 && inst->scene != nullptr) {
    avatar::avatarDrawAddToLists(inst, inst->scene);
  }
}

ComesInWithLook::ComesInWithLook(const fabric::content::ComponentContext& context) : object_(context.patched_by == kByPattern && ValueOf<bool>(context.properties, "ramp") ? context.object.handle : 0) {}

float ComesInWithLook::Share() const {
  const avatarInst_s* const pinata = object_ != 0 ? ObjectOfHandle(object_) : nullptr;
  return pinata != nullptr ? std::clamp(variants::LookShownBy(pinata).share, 0.0f, 1.0f) : 1.0f;
}

}  // namespace detip::native::modding::avatars
