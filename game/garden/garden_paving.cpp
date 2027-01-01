// garden_paving, native: the garden's paving and obstacles (stage 1 game/garden/garden_paving.cpp): the 32 by 32 grid
// of the paving pieces laid, counted by column and row, the ground flattened under a piece, and the obstacles (the
// ruffian guards and the sleeping hippo) that block the way until the player may pass, with their save.

#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving/entity_avatar_pinata_paving_types.h"
#include "game/ds/ds_list2.h"
#include "game/ds/ds_serialise.h"
#include "game/garden/garden.h"
#include "game/garden/garden_pending.h"
#include "game/garden/garden_support.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_support.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_msg.h"
#include "ml/ml_fpu.h"

namespace detip::native::garden {

using serialise::serialiseStream_s;
using namespace support;

namespace {

// The obstacles' tags (876 to 880) and the idle animation each plays (877 has none).
constexpr int32_t kFirstObstacleTag = 876;
constexpr const char* kObstacleIdleAnims[] = {"mediumruffianguard", nullptr, "highruffianguard", "lowruffianguard", "sleepinghippo"};
constexpr uint32_t kObstacleTagCount = 5;

// The paving grid's extent around the garden's centre and its cells' size (256.0 at 821611CC, 1/16 at 821611C8).
constexpr float kPavingHalfExtent = 256.0f;
constexpr float kPavingCellScale = 0.0625f;

// What a paved cell inside the garden gives (0.9 at 82048198), and anything else (0.0 at 8215C724).
constexpr float kPavedFactor = 0.9f;
constexpr float kNotPaved = 0.0f;

// The pieces that flatten the ground under them (tags 1428 to 1432), the square of the radius they flatten (132.25
// at 82161AB0) and how the grass brush is applied (mode 3, mask 1).
constexpr int32_t kFirstFlatteningTag = 1428;
constexpr int32_t kLastFlatteningTag = 1432;
constexpr float kFlattenRadiusSqr = 132.25f;
constexpr uint32_t kGrassBrushMode = 3;
constexpr uint32_t kGrassBrushMask = 1;

// The player's auto stat query (653) of whether it may pass an obstacle of a tag (stat 29).
constexpr uint32_t kMsgPlayerAutoStatQuery = 653;
constexpr uint32_t kStatMayPass = 29;

// The game event of a cleared way (17, 2) and the character's line for it (403, line 121).
constexpr uint32_t kGameEventWayCleared = 17;
constexpr uint32_t kGameEventWayClearedAlert = 2;
constexpr uint32_t kWayClearedCharacter = 403;
constexpr uint32_t kWayClearedLine = 121;

// A block of the obstacle list: the obstacle.
using ObstacleEntry = Ptr<avatar::avatarInst_s>;

// The grid cell of a column and row.
gardenMateRecord_s& GridCell(gardenMain_s* garden, int32_t column, int32_t row) {
  return garden->paving.grid[column * kPavingCells + row];
}

// An obstacle taken out of the scene (unless it is being deleted already) and off the garden's list.
void RemoveObstacle(ds::dsList2_s* list, uint8_t* entry) {
  avatar::avatarInst_s* const inst = reinterpret_cast<ObstacleEntry*>(entry)->get();
  if (inst->deleteListNode.prevPtr == nullptr) {
    scene::meRecursiveRemove(inst->tickTreeNode.childPtr, inst);
    scene::meRemoveInst(inst);
  }
  ds::dsList2RemoveBlock(list, entry);
}

}  // namespace

// gardenObstacle_meSetIdleAnim(avatar): an obstacle's idle animation by its tag.
void gardenObstacle_meSetIdleAnim(avatar::avatarInst_s* avatar) {
  const uint32_t slot = static_cast<uint32_t>(avatar->_pinata.tag - kFirstObstacleTag);
  if (slot >= kObstacleTagCount || kObstacleIdleAnims[slot] == nullptr) {
    return;
  }
  avatar::avatarAnimTableSetAnimSafe(avatar, kObstacleIdleAnims[slot], nullptr);
}
DETIP_NATIVE(sub_824E3778, gardenObstacle_meSetIdleAnim);

// gardenObstacleRemoveForAvatar(garden, avatar): the obstacle of the tag the avatar's stats name (the animal record's
// tagName, through its juice's stats unit) taken away; when the last one goes, the game event of a cleared way (17, 2)
// and the character's line for it.
//
// Retail quirks: the original builds the game event on its stack with only its type and first alert word set; natively
// the rest of the event is cleared. Without a stats unit it reads the name at guest address 0x940; natively the name is
// empty.
void gardenObstacleRemoveForAvatar(gardenMain_s* garden, avatar::avatarInst_s* avatar) {
  gardenObstacleWorkspace_s& obstacles = garden->obstacle;
  if (obstacles.initialised == 0) {
    return;
  }
  stats::statsManagerUnit_s* const unit = pinataactor::PinataActorOf(avatar)->juice.statsUnit;
  char noName[1] = {};
  char* const name = unit != nullptr ? reinterpret_cast<stats::statsActorAnimal_s*>(unit->common.get())->tagName : noName;
  const int32_t tag = ::detip::native::support::supportPinataTagGetFromName(name);
  ds::dsList2_s* const list = &obstacles.obstacleList;
  uint8_t* const end = list->top;
  for (uint8_t* entry = list->base; entry < end; entry += sizeof(ObstacleEntry)) {
    if (reinterpret_cast<ObstacleEntry*>(entry)->get()->_pinata.tag == tag) {
      RemoveObstacle(list, entry);
      break;
    }
  }
  if (list->top.get() != list->base.get()) {
    return;
  }
  ::detip::native::support::supportPinataGameEvent_s event{};
  event.type = kGameEventWayCleared;
  event.alert[0] = kGameEventWayClearedAlert;
  ::detip::native::support::supportPinataMsg_Send_GameEvent(&event);
  game::gameEventSendCharacterFromTableEx(kWayClearedCharacter, kWayClearedLine, 0xFFFFFFFFu, 0u, 0u, 0u, 0u, 0u, nullptr, 0u, 0u, 0u, 1u, 0xFFFFFFFFu, 0u, 0xFFFFFFFFu);
}
DETIP_NATIVE(sub_824E37F8, gardenObstacleRemoveForAvatar);

// gardenObstacle_meRemovePassable(garden): every obstacle the player may pass taken away: all of them in the just for
// fun mode, else those the active player answers yes for (none without one).
void gardenObstacle_meRemovePassable(gardenMain_s* garden) {
  gardenObstacleWorkspace_s& obstacles = garden->obstacle;
  if (obstacles.initialised == 0) {
    return;
  }
  ds::dsList2_s* const list = &obstacles.obstacleList;
  uint8_t* end = list->top;
  for (uint8_t* entry = list->base; entry < end; entry += sizeof(ObstacleEntry)) {
    const int32_t tag = reinterpret_cast<ObstacleEntry*>(entry)->get()->_pinata.tag;
    if (player::playerGetWorkspace()->justForFunFlag == 0) {
      player::playerInst_s* const player = player::playerInstGetCurrentPlayer();
      if (player == nullptr) {
        continue;
      }
      player::playerMsgAutoStat_s msg;
      obj::objMsgInit(&msg.header, kMsgPlayerAutoStatQuery);
      msg.tag = tag;
      msg.stat = kStatMayPass;
      msg.value = 0;
      player::playerInstSendMessage(player, &msg);
      if (msg.value == 0) {
        continue;
      }
    }
    RemoveObstacle(list, entry);
    entry -= sizeof(ObstacleEntry);
    end -= sizeof(ObstacleEntry);
  }
}
DETIP_NATIVE(sub_824E3918, gardenObstacle_meRemovePassable);

// gardenObstacleWorkspace_Serialise(stream, workspace): the initialised flag and the obstacle list's pointers.
// Returns 1.
int32_t gardenObstacleWorkspace_Serialise(serialiseStream_s* stream, gardenObstacleWorkspace_s* workspace) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(gardenObstacleWorkspace_s)));
  serialise::RWBool(stream, &workspace->initialised, "initialised");
  ds::dsList2_s* const list = &workspace->obstacleList;
  for (uint8_t* block = ds::dsList2SerialiseInitX(stream, list, static_cast<int32_t>(sizeof(ObstacleEntry)), "obstacleList"); block != nullptr; block = ds::dsList2SerialiseLoopX(stream, list, block)) {
    serialise::RWPointer(stream, reinterpret_cast<ObstacleEntry*>(block), "listItem");
  }
  return 1;
}
DETIP_NATIVE(sub_824E3A10, gardenObstacleWorkspace_Serialise);

// gardenPavingRegisterPavingtAtPos(garden, inst, pos, remove): the paving piece inst laid in (or taken from) the cell
// at pos, counted in its column and row when it counts; a piece laid also flattens the ground under it.
void gardenPavingRegisterPavingtAtPos(gardenMain_s* garden, avatar::avatarInst_s* inst, const ml::mlVec* pos, uint32_t remove) {
  int32_t column = 0;
  int32_t row = 0;
  gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, &column, &row);
  gardenMateRecord_s& cell = GridCell(garden, column, row);
  uint32_t& columnCount = garden->paving.columnCounts[column];
  uint32_t& rowCount = garden->paving.rowCounts[row];
  if (remove != 0) {
    cell.avatar = nullptr;
    if (entity::PavingOf(inst)->isDiscoPaving != 0) {
      --columnCount;
      --rowCount;
    }
    return;
  }
  cell.avatar = inst;
  if (entity::PavingOf(inst)->isDiscoPaving != 0) {
    ++columnCount;
    ++rowCount;
  }
  gardenPaving_meFlattenGroundUnder(inst, pos);
}
DETIP_NATIVE(sub_824E3AF8, gardenPavingRegisterPavingtAtPos);

// gardenPavingGetPavingFactorAtPos(garden, pos): 0.9 on a paved cell inside the garden, else 0.
float gardenPavingGetPavingFactorAtPos(gardenMain_s* garden, const ml::mlVec* pos) {
  const float halfWidth = static_cast<float>(garden->gardenHalfWidth);
  if (!(std::fabs(pos->x) < halfWidth) || !(std::fabs(pos->z) < halfWidth)) {
    return kNotPaved;
  }
  return gardenPavingIsPavingPresentAtPos(garden, pos) != nullptr ? kPavedFactor : kNotPaved;
}
DETIP_NATIVE(sub_824E3BF0, gardenPavingGetPavingFactorAtPos);

// gardenPavingIsPavingPresentAtPos(garden, pos): the piece in the cell at pos, null outside the grid.
avatar::avatarInst_s* gardenPavingIsPavingPresentAtPos(gardenMain_s* garden, const ml::mlVec* pos) {
  if (!(std::fabs(pos->x) < kPavingHalfExtent) || !(std::fabs(pos->z) < kPavingHalfExtent)) {
    return nullptr;
  }
  int32_t column = 0;
  int32_t row = 0;
  gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, &column, &row);
  return GridCell(garden, column, row).avatar;
}
DETIP_NATIVE(sub_824E3C70, gardenPavingIsPavingPresentAtPos);

// gardenPaving_meFindFirstUsedLine(garden, axis, direction): the first column (or row, for axis 0) holding a counted
// piece, from 0 or, with direction, from 31; -1 when none does.
int32_t gardenPaving_meFindFirstUsedLine(gardenMain_s* garden, uint32_t axis, uint32_t direction) {
  const int32_t step = direction != 0 ? -1 : 1;
  int32_t line = direction != 0 ? kPavingCells - 1 : 0;
  const uint32_t* const counts = axis == 0 ? garden->paving.rowCounts : garden->paving.columnCounts;
  while (line >= 0 && line < kPavingCells) {
    if (counts[line] != 0) {
      return line;
    }
    line += step;
  }
  return -1;
}
DETIP_NATIVE(sub_824E3CF0, gardenPaving_meFindFirstUsedLine);

// gardenPaving_meGetPavingArrayIndicesForPos(garden, pos, column, row): the grid cell of pos (the far edge folded onto
// the last cell).
void gardenPaving_meGetPavingArrayIndicesForPos([[maybe_unused]] gardenMain_s* garden, const ml::mlVec* pos, int32_t* column, int32_t* row) {
  const int32_t x = ml::fpu::ConvertToInt32TowardZero((pos->x + kPavingHalfExtent) * kPavingCellScale);
  *column = x;
  if (x == kPavingCells) {
    *column = kPavingCells - 1;
  }
  const int32_t z = ml::fpu::ConvertToInt32TowardZero((pos->z + kPavingHalfExtent) * kPavingCellScale);
  *row = z;
  if (z == kPavingCells) {
    *row = kPavingCells - 1;
  }
}
DETIP_NATIVE(sub_824E3D58, gardenPaving_meGetPavingArrayIndicesForPos);

// gardenPaving_meFlattenGroundUnder(inst, pos): a paving piece of tags 1428 to 1432 flattens the diggable surface of
// its garden's scene and its grass in a radius of 11.5 around pos (the remote boxes told too), and has the surface
// count its tags again.
void gardenPaving_meFlattenGroundUnder(avatar::avatarInst_s* inst, const ml::mlVec* pos) {
  const int32_t tag = inst->_pinata.tag;
  if (tag < kFirstFlatteningTag || tag > kLastFlatteningTag) {
    return;
  }
  diggablesurface::diggablesurfaceInst_s* const surface = SceneSurface(GardenOfScene(inst->scene)->scene);
  if (surface == nullptr) {
    return;
  }
  const float radius = std::sqrt(kFlattenRadiusSqr);
  diggablesurface::meApplyGrassBrush(surface, pos->x, pos->z, radius, kGrassBrushMode, kGrassBrushMask, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(pos->x, pos->z, radius, kGrassBrushMode, kGrassBrushMask, 0u);
  surface->tagCountCacheInvalid = 1;
}
DETIP_NATIVE(sub_824E3DC0, gardenPaving_meFlattenGroundUnder);

}  // namespace detip::native::garden
