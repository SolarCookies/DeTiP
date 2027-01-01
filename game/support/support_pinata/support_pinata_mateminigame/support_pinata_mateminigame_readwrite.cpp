// support_pinata_mateminigame_readwrite, native: loading a mating mini game (the romance maze) from its layout asset.
//
// The layout asset's record (supportPinataMateMiniGameLayout_s, filled by the misc loader from the installed json:
// docs/native_install.md 10.4, Misc as native records) is copied and the copy stays there for the game: the maze keeps
// it as its data and its level header. A layout holds a header (supportPinataMateMiniGameLevel_s), its objects (each a
// supportPinataMateMiniGameUnit_s with its circles) and the run length coded surface
// (support_pinata_mateminigame_surface.cpp).

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/asset/asset.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_callout/avatar_callout_support.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/modding/mazes/mazes.h"
#include "game/scene/scene_access.h"
#include "game/support/support_pinata/support_pinata_mateminigame/support_pinata_mateminigame_pending.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "platform/platform_time.h"

namespace detip::native::support {

namespace {

// The diggable surface object's class (objDefId_e).
constexpr uint32_t kDiggableSurfaceControl = 23;

}  // namespace

// MateMiniGameGardenSurface(scene) (native only; stage 1 inlines it in both files): the garden's diggable surface the
// maze is dug into, null when the garden scene's diggable surface control is not one (class 23).
diggablesurface::diggablesurfaceInst_s* MateMiniGameGardenSurface(app::appScene_s* scene) {
  const avatar::avatarInst_s* control = scene::sceneMainGetDiggableSurfaceAvatar(garden::gardenMainGetScene(app::appSceneGetGarden(scene)));
  if (control == nullptr || control->objectInstance.defId != kDiggableSurfaceControl) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(control);
}

// supportPinataMateMiniGameCreateObject(record, runTime, avatar, loather): the callout step of a hidden object: for an
// attached emitter record, the emitter inserted on the avatar on the record's joint (or -1 when attachToJoint is clear)
// as a short, with its flags and scale; the emitter's handle is kept as the Loather's emitter.
void supportPinataMateMiniGameCreateObject(const db::dbCallout_CommonAndSize_s* record, avatar::dbOpCodeRunTime_s* model, avatar::avatarInst_s* avatar, avatar::avatarInst_s* loather) {
  if (record->calloutDb != db::kCalloutAttachedEmitter) {
    return;
  }
  const db::dbCalloutExtra_AttachedEmitter_s& attached = db::dbCalloutRecord(record)->extra.attachedEmitter;
  const int32_t joint = attached.attachToJoint != 0 ? static_cast<int16_t>(attached.jointRef) : -1;
  const uint32_t emitter = avatar::avatarEmitterInsertFromAidLocator(avatar, attached.emitterAid, joint, attached.flags, model, attached.scale);
  reinterpret_cast<supportPinataMateMiniGameLoather_s*>(loather)->emitterRef = emitter;
}
DETIP_NATIVE(sub_82585770, supportPinataMateMiniGameCreateObject);

// supportPinataMateMiniGame_meReadObject(scene, maze, object, game, strategyAid): the layout object (of the maze's copy
// of its layout) read into a new Loather of the maze: it points at the object, starts shown with a random spin, is set
// up by supportPinataMateMiniGameLoatherInitUnit, and lists the object's circles. An object with circles gets the
// moving flag and loses the colour flag; without, it loses the moving flag. Hearts are counted in the game's twin
// heart count. (On the console it read the object at a cursor into the layout's bytes and moved the cursor past it.)
void supportPinataMateMiniGame_meReadObject(app::appScene_s* scene, supportPinataMateMiniGame_s* maze, supportPinataMateMiniGameObject_s* object, MateMiniGamePlay* game, const uint8_t* strategyAid) {
  auto* loather = static_cast<supportPinataMateMiniGameLoather_s*>(ds::dsList2Insert(&maze->loathers));
  loather->travelled = 0.0f;
  loather->currentCircle = nullptr;
  loather->speedOverride = 0.0f;
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  const float random = ml::mlRndInstStepOneToTwo(seed);
  loather->visible = 1;
  loather->timer = 0.0f;
  loather->unit = &object->unit;
  loather->speedOverridden = 0;
  loather->state = 0;
  loather->spin = (random - 1.0f) * ml::kTwoPi;
  loather->unitOwned = 0;
  const int32_t circleCount = object->unit.circleCount;
  supportPinataMateMiniGameLoatherInitUnit(loather, scene, game, strategyAid, static_cast<uint32_t>(circleCount));
  if (circleCount > 0) {
    loather->unit->flags |= kMateMiniGameUnitMoving;
    loather->unit->flags &= ~kMateMiniGameUnitColour;
  } else {
    loather->unit->flags &= ~kMateMiniGameUnitMoving;
  }
  const uint32_t counted = (loather->unit->flags >> 7) & 1u;
  game->twinHearts = static_cast<int32_t>(static_cast<uint32_t>(game->twinHearts) + counted);
  for (supportPinataMateMiniGameCircle_s& circle : object->circles) {
    auto* block = static_cast<supportPinataMateMiniGameCircleBlock_s*>(ds::dsList2Insert(&loather->circles));
    block->circle = &circle;
    block->owned = 0;
  }
  loather->emitting = 0;
  loather->emitterRef = 0;
}
DETIP_NATIVE(sub_82585AE0, supportPinataMateMiniGame_meReadObject);

// supportPinataMateMiniGame_mePickRandomSlots(count, total): an array of total words, 1 for each of count different slots
// picked at random and 0 for the rest; all 1 when count is total. The thread's random seed is reset first from the
// milliseconds since the start (or, when that is 0, the time counter), so the pick differs from game to game. A pick
// lands on (rnd 0..1) * (total - 1), truncated, so the last slot is chosen only when the random value is 1; a pick on a
// slot already taken is drawn again.
uint32_t* supportPinataMateMiniGame_mePickRandomSlots(int32_t count, int32_t total) {
  auto* slots = static_cast<uint32_t*>(gl::glMemAlloc(static_cast<uint32_t>(total) * static_cast<uint32_t>(sizeof(uint32_t))));
  if (count == total) {
    for (int32_t i = 0; i < total; ++i) {
      slots[i] = 1;
    }
    return slots;
  }
  for (int32_t i = 0; i < total; ++i) {
    slots[i] = 0;
  }
  uint32_t seed = platform::TickCount();
  if (seed == 0) {
    // The original reads the performance counter less its value at boot; the platform's time counter stands in.
    seed = static_cast<uint32_t>(platform::GameNow());
  }
  *ml::mlRndGetGlobalPtr() = seed;
  if (count <= 0) {
    return slots;
  }
  const float last = static_cast<float>(total - 1);
  for (int32_t left = count; left != 0; --left) {
    uint32_t slot = 0;
    do {
      const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
      slot = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero((random - 1.0f) * last));
    } while (slots[slot] != 0);
    slots[slot] = 1;
  }
  return slots;
}
DETIP_NATIVE(sub_82585CD8, supportPinataMateMiniGame_mePickRandomSlots);

// supportPinataMateMiniGameLoadMiniGame(scene, aid, game, strategyAid, level): the maze of the layout asset aid. The
// layout is copied (the maze owns the copy; its Loathers point into it and change their objects' flags), then each
// object becomes a Loather (meReadObject), the optional ones only when the random pick chose them: the pick takes
// optionalBase + level * optionalPerLevel of the optionalTotal optional objects. The layout's surface is read into the
// garden's diggable surface (flipped in a mirrored game). The console could also apply dig brushes listed after the
// objects; no shipped layout has any (the loader refuses one that would), so the brush list stays empty.
supportPinataMateMiniGame_s* supportPinataMateMiniGameLoadMiniGame(app::appScene_s* scene, const uint8_t* aid, MateMiniGamePlay* game, const uint8_t* strategyAid, int32_t level) {
  aid = modding::mazes::MazeInPlaceOf(aid);  // native only
  const auto* data = static_cast<const supportPinataMateMiniGameLayout_s*>(asset::assetManOpen_821D1CD0(aid));
  supportPinataMateMiniGameLayout_s* layout = data != nullptr ? New<supportPinataMateMiniGameLayout_s>(*data) : nullptr;
  asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  if (layout == nullptr) {
    return nullptr;
  }

  auto* maze = static_cast<supportPinataMateMiniGame_s*>(gl::glMemAlloc(sizeof(supportPinataMateMiniGame_s)));
  maze->data = layout;
  maze->level = &layout->level;
  const supportPinataMateMiniGameLevel_s* header = maze->level;
  const int32_t brushCount = header->brushCount;
  const uint32_t optionalBase = header->optionalBase;
  const int32_t optionalPerLevel = header->optionalPerLevel;
  const uint32_t optionalTotal = header->optionalTotal;
  const int32_t objectCount = header->objectCount;
  ds::dsList2ConstructX(&maze->brushes, static_cast<int32_t>(sizeof(supportPinataMateMiniGameBrushBlock_s)), brushCount, 0);
  ds::dsList2ConstructX(&maze->loathers, static_cast<int32_t>(sizeof(supportPinataMateMiniGameLoather_s)), objectCount, 0);
  const uint32_t optionalCount = static_cast<uint32_t>(optionalPerLevel * level) + optionalBase;
  uint32_t* chosen = supportPinataMateMiniGame_mePickRandomSlots(static_cast<int32_t>(optionalCount), static_cast<int32_t>(optionalTotal));

  const uint32_t* next = chosen;
  for (supportPinataMateMiniGameObject_s& object : layout->objects) {
    if ((object.unit.flags & kMateMiniGameUnitOptional) != 0) {
      const uint32_t picked = *next;
      ++next;
      if (picked == 0) {
        continue;
      }
    }
    supportPinataMateMiniGame_meReadObject(scene, maze, &object, game, strategyAid);
  }
  if (chosen != nullptr) {
    gl::glMemFree(chosen);
  }

  if (maze->level->hasSurface != 0) {
    supportPinataMateMiniGameSurfaceRead(MateMiniGameGardenSurface(scene), layout->surface.data(), static_cast<int32_t>(game->mirrored));
  }
  return maze;
}
DETIP_NATIVE(sub_825857E0, supportPinataMateMiniGameLoadMiniGame);

}  // namespace detip::native::support
