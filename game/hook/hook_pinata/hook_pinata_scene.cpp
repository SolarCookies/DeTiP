// hook_pinata_scene, native: the project's scene hooks: what runs after the scene's objects are made.

#include <cstdint>

#include "core/native.h"
#include "game/garden/garden.h"
#include "game/hook/hook_pinata/hook_pinata.h"
#include "game/hook/hook_pinata/hook_pinata_pending.h"
#include "game/player/player.h"
#include "game/player/player_access.h"
#include "game/scene/scene_types.h"
#include "game/serialise/serialise.h"

namespace detip::native::hook {

namespace {

constexpr int32_t kStageLoadingSave = 2;  // the serialise manager's stage from which a save is being loaded

}  // namespace

// mePostObjMake(scene): once a garden's objects are made, its totem pole is built and its props mapped (its obstacles
// spawned from the markers), unless a save is being loaded or there is no player for the garden.
void mePostObjMake(app::appScene_s* scene) {
  garden::gardenMain_s* garden = scene->game->garden;
  if (garden == nullptr || serialise::serialiseManagerGetStage() >= kStageLoadingSave || player::playerInstGetCurrentPlayer() == nullptr) {
    return;
  }
  garden::gardenTotemPoleConstruct(garden);
  garden::gardenObstacleSpawnFromMarkers(garden);
}
DETIP_NATIVE(sub_824F0A68, mePostObjMake);

}  // namespace detip::native::hook
