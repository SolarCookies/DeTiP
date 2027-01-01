#include "game/modding/modding_world.h"

#include <cstdint>
#include <string>
#include <utility>

#include "fabric/content/content.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/modding/modding.h"
#include "game/modding/modding_features.h"
#include "game/modding/worlds/mod_worlds.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"
#include "game/support/support_core.h"
#include "platform/platform_log.h"

namespace detip::native::modding {

namespace {

constexpr std::string_view kTitleScreen = "TiP/TitleScreen";
constexpr std::string_view kGarden = "TiP/Garden";
constexpr std::string_view kArctic = "TiP/Arctic";
constexpr std::string_view kDesert = "TiP/Desert";

// The structure at a garden save's root, beside the tag dictionary's (tags/tags_save.cpp).
constexpr const char* kSaveName = "mods";
constexpr uint32_t kSaveStructure = 6022;
constexpr const char* kSaveBytesName = "bytes";
constexpr const char* kSaveTextName = "text";

struct Visit {
  std::string_view world;
  const garden::gardenMain_s* garden = nullptr;
  app::appScene_s* scene = nullptr;
};

Visit gVisit;

// What the last garden loaded holds of the mods', until it is given back: as it was read, so it can be written again as
// it is while no mod is there to take it.
std::string gRead;
bool gReadWaits = false;

// The world of a trap area by its scene id, empty for another scene's.
std::string_view TrapAreaWorld(int32_t sceneId) {
  switch (sceneId) {
    case app::kAppSceneIdPinarctic: return kArctic;
    case app::kAppSceneIdDessertDesert: return kDesert;
    default: break;
  }
  const worlds::ModWorld* const world = worlds::ModWorldOfScene(sceneId);
  return world != nullptr ? std::string_view(world->path) : std::string_view();
}

// The sub garden drawn over the garden, once it has loaded and plays; none otherwise.
Visit SubGardenShown(const garden::gardenMain_s* garden) {
  const app::appSceneUnit_s* const unit = app::appSceneGetWorkspace()->reallyActiveScene;
  if (unit == nullptr || unit->scene == nullptr || unit->scene->mode != scene::kSceneModePlay) {
    return {};
  }
  const std::string_view world = TrapAreaWorld(unit->id);
  return world.empty() ? Visit{} : Visit{.world = world, .garden = garden, .scene = unit->scene};
}

Visit VisitNow() {
  const garden::gardenMain_s* const garden = garden::gardenMainGetGarden();
  if (garden == nullptr || garden->time == nullptr) {
    return {};
  }
  if (support::supportSceneIsThisTheFrontEndGardenScene(garden->scene) != 0) {
    return {.world = kTitleScreen, .garden = garden, .scene = garden->scene};
  }
  const Visit sub = SubGardenShown(garden);
  return sub.world.empty() ? Visit{.world = kGarden, .garden = garden, .scene = garden->scene} : sub;
}

void Leave() {
  if (gVisit.world.empty()) {
    return;
  }
  for (const feature_s& feature : Features()) {
    if (feature.worldLeft != nullptr) {
      feature.worldLeft(gVisit.world);
    }
  }
  fabric::content::SetWorld({});
  gVisit = {};
}

void Enter(const Visit& visit) {
  gVisit = visit;
  if (gReadWaits && visit.world != kTitleScreen) {
    gReadWaits = false;
    // Its trap areas are saved with it, so an old save's avatars, which don't say where they were, are the garden's.
    fabric::content::RestoreWorldSave(gRead, kGarden);
  }
  fabric::content::SetWorld(visit.world);
  fabric::content::SpawnSavedAvatars(visit.world);
  for (const feature_s& feature : Features()) {
    if (feature.worldEntered != nullptr) {
      feature.worldEntered(visit.world);
    }
  }
}

struct SavedText {
  std::string text;
};

int32_t SavedText_Serialise(serialise::serialiseStream_s* stream, SavedText* saved) {
  uint32_t bytes = static_cast<uint32_t>(saved->text.size());
  serialise::RWInt(stream, &bytes, kSaveBytesName);
  serialise::RWBlock(stream, saved->text.data(), bytes, kSaveTextName);
  return 1;
}

}  // namespace

std::string_view CurrentWorld() {
  return gVisit.world;
}

app::appScene_s* CurrentScene() {
  return gVisit.scene;
}

std::string_view WorldOfScene(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return {};
  }
  if (support::supportSceneIsThisTheFrontEndGardenScene(scene) != 0) {
    return kTitleScreen;
  }
  if (support::supportSceneIsThisTheMainGardenScene(scene) != 0) {
    return kGarden;
  }
  return TrapAreaWorld(app::appSceneGetThreadId(scene));
}

void WorldTick() {
  const Visit now = VisitNow();
  if (now.world == gVisit.world && now.garden == gVisit.garden) {
    return;
  }
  Leave();
  if (!now.world.empty()) {
    Enter(now);
  }
}

void WorldSaveRead(serialise::serialiseTreeNode_s* root) {
  // The garden may be made where the last one was, so nothing else tells the two visits apart.
  Leave();
  gRead.clear();
  gReadWaits = true;
  if (root == nullptr) {
    return;
  }
  serialise::serialiseTreeNode_s* const node = serialise::serialiseTreeNodeGetStructure(root->firstChild, static_cast<uint16_t>(kSaveStructure), kSaveName);
  uint32_t bytes = 0;
  if (node == nullptr || serialise::serialiseTreeNodeGetInt(node->firstChild, kSaveBytesName, &bytes, 0) == nullptr) {
    return;
  }
  std::string text(bytes, '\0');
  if (serialise::serialiseTreeNodeGetBlock(node->firstChild, kSaveTextName, text.data(), bytes, 0) == nullptr) {
    platform::LogWarn("mods: the garden's part of the mods is damaged and left out");
    return;
  }
  gRead = std::move(text);
  if (!Active()) {
    platform::LogInfo("mods: the garden holds {} bytes of its mods', kept for when they are back", gRead.size());
  }
}

void WorldSaveWrite(serialise::serialiseStream_s* stream) {
  SavedText saved{Active() && !gReadWaits ? fabric::content::WorldSaveData() : gRead};
  if (!saved.text.empty()) {
    serialise::RWStructure(stream, &saved, kSaveName, kSaveStructure, 0, SavedText_Serialise);
  }
}

void WorldSaveChangeKept(std::string_view part, const std::function<std::string(std::string_view json)>& change) {
  gRead = fabric::content::WithWorldSavePart(gRead, part, change);
}

}  // namespace detip::native::modding
