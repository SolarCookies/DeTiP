// support_pinata_mateminigame_surface, native: the mating mini game's playing field dug into the garden's diggable
// surface, either read whole from the layout's run length coded surface or shaped by its dig brushes.
//
// The surface is the garden's own diggable surface (MateMiniGameGardenSurface, support_pinata_mateminigame_readwrite.cpp).
// Its fields are 129 by 129 vertices, x * 129 + z; the maze covers the 64 by 64 vertices from 32 to 95 on both axes.

#include <cstdint>

#include "core/native.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/diggablesurface/diggablesurface_types.h"
#include "game/modding/packets/ground_layer.h"
#include "game/support/support_pinata/support_pinata_mateminigame/support_pinata_mateminigame_pending.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_sweet_types.h"

namespace detip::native::support {

namespace {

constexpr float kRaiseHeight = 18.0f;  // 0x8212B3E0: the height and depth of the raising brush of type 6

// The field's rows of vertices.
constexpr int32_t kFieldRow = 129;

// The maze's square of the field, as the surface run reads it.
constexpr int32_t kMazeLow = 32;
constexpr int32_t kMazeHigh = 96;

// diggablesurfaceDigApplyLocalBrush modes.
constexpr uint32_t kDigRaise = 0;
constexpr uint32_t kDigFlatten = 3;

// meApplyGrassBrush modes and masks.
constexpr uint32_t kGrassFill = 1;
constexpr uint32_t kGrassClear = 3;
constexpr uint32_t kGrassShort = 1;
constexpr uint32_t kGrassLong = 2;
constexpr uint32_t kGrassAll = 11;

// diggablesurfaceSandAndSnowApplyLocalBrush modes and which.
constexpr uint32_t kCoverAdd = 1;
constexpr uint32_t kCoverRemove = 3;
constexpr uint32_t kWhichSand = 0;
constexpr uint32_t kWhichSnow = 1;

}  // namespace

// meSetSurfaceSegmentTypeAtFieldPos(field, x, z, type): the field vertex (x, z) made the given segment type. Its height,
// mud and plant count are cleared first; then by type: 1 bare ground, 2 short grass, 3 short and long grass, 4 dried
// ground, 5 grass on dried ground, 6 short and long grass on dried ground, 7 sand, 8 snow, 9 bare without touching the
// height again, 10 to 14 bare ground sunk to a height of -1 to -5. Other types leave only the clearing.
void meSetSurfaceSegmentTypeAtFieldPos(diggablesurface::diggableSurfaceField_s* field, int32_t x, int32_t z, uint32_t type) {
  const uint32_t cell = static_cast<uint32_t>(x) * static_cast<uint32_t>(kFieldRow) + static_cast<uint32_t>(z);
  field->heightField[cell] = 0.0f;
  field->mudField[cell] = 0.0f;
  field->plantField[cell] = 0;
  // Each type sets the six grids it owns: the height and the five covers (short grass, long grass, dried ground, sand,
  // snow), 0 or 1.
  auto covers = [&](float height, float grass, float longGrass, float dried, float sand, float snow) {
    field->heightField[cell] = height;
    field->grassLengthField[cell] = grass;
    field->longGrassLengthField[cell] = longGrass;
    field->driedGroundField[cell] = dried;
    field->sandField[cell] = sand;
    field->snowField[cell] = snow;
  };
  switch (type) {
    case 1:
      covers(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 2:
      covers(0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 3:
      covers(0.0f, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 4:
      covers(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f);
      return;
    case 5:
      covers(0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 0.0f);
      return;
    case 6:
      covers(0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f);
      return;
    case 7:
      covers(0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f);
      return;
    case 8:
      covers(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
      return;
    case 9:
      field->grassLengthField[cell] = 0.0f;
      field->longGrassLengthField[cell] = 0.0f;
      field->driedGroundField[cell] = 0.0f;
      field->sandField[cell] = 0.0f;
      field->snowField[cell] = 0.0f;
      return;
    case 10:
      covers(-1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 11:
      covers(-2.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 12:
      covers(-3.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 13:
      covers(-4.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    case 14:
      covers(-5.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_82585E78, meSetSurfaceSegmentTypeAtFieldPos);

// supportPinataMateMiniGameSurfaceRead(surface, data, flip): the layout's run length coded surface laid over the maze's
// square of the surface field, row by row from (32, 32): x runs 32 to 95 and then z moves on (x from 96 down when flip
// is set). Each run is a byte: its low nibble the segment type (0 ends the surface), its high nibble the length; a
// length of 0 is followed by a byte of length, and when that is 0 too by a big endian 16 bit length. The fin buffers are
// rebuilt at the end.
void supportPinataMateMiniGameSurfaceRead(diggablesurface::diggablesurfaceInst_s* surface, const uint8_t* data, int32_t flip) {
  modding::packets::ForgetLayer(surface);  // native only: a maze is laid in the game's own ground
  const int32_t start = flip != 0 ? kMazeHigh : kMazeLow;
  const int32_t end = flip != 0 ? kMazeLow : kMazeHigh;
  int32_t x = start;
  int32_t z = kMazeLow;
  for (const uint8_t* at = data;; ++at) {
    const uint32_t header = at[0];
    const uint32_t type = header & 0xFu;
    int32_t length = static_cast<int32_t>(header >> 4);
    if (type == 0) {
      break;
    }
    if (length == 0) {
      ++at;
      length = at[0];
      if (length == 0) {
        length = static_cast<int32_t>((static_cast<uint32_t>(at[1]) << 8) + at[2]);
        at += 2;
      }
    }
    while (length > 0) {
      meSetSurfaceSegmentTypeAtFieldPos(&surface->field, x, z, type);
      --length;
      if (flip != 0) {
        --x;
      } else {
        ++x;
      }
      // Retail quirk: the row ends when x is no longer below the end, which flipped (x counting down from 96 against an
      // end of 32) is at once, so a flipped surface lays every cell at x 96 and moves z on each time.
      if (!(x < end)) {
        x = start;
        ++z;
      }
    }
  }
  diggablesurface::diggableSurfaceBuildFinBuffers(surface);
}
DETIP_NATIVE(sub_82586600, supportPinataMateMiniGameSurfaceRead);

// supportPinataMateMiniGameApplyAllDigBrushes(scene, block): the layout dig brush the block points at, applied to the
// garden's surface at its (x, z) with its radius. By type: 1 flatten, 2 fill short grass, 3 fill long grass, 4 add sand,
// 5 add snow, 6 flatten then raise to 18, 9 flatten leaving dried ground, 10 clear all grass, 11 remove sand, 12 remove
// snow, 13 flatten twice then once more leaving dried ground. Types 7, 8 and others do nothing. The grass brushes are
// also sent to the other boxes and mark the surface's tag counts for recounting.
void supportPinataMateMiniGameApplyAllDigBrushes(app::appScene_s* scene, const supportPinataMateMiniGameBrushBlock_s* block) {
  diggablesurface::diggablesurfaceInst_s* surface = MateMiniGameGardenSurface(scene);
  const supportPinataMateMiniGameBrush_s* brush = block->brush;
  const uint32_t kind = static_cast<uint32_t>(brush->type) - 1;
  const float x = brush->x;
  const float z = brush->z;
  ml::mlVec sphere{x, 0.0f, z};

  // The flatten brush: down to 0 and smoothed, as dried ground when asked.
  auto flatten = [&](uint32_t makeDryGround) {
    diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &sphere, block->brush->radius, 0.0f, 0.0f, kDigFlatten, 1, 0, makeDryGround, 1, 1);
  };
  // A grass brush here and on the other boxes.
  auto grass = [&](uint32_t mode, uint32_t mask, uint32_t remoteFlag) {
    const float radius = brush->radius;
    diggablesurface::meApplyGrassBrush(surface, x, z, radius, mode, mask, 1, 0);
    diggablesurface::meApplyGrassRemoteBrush(x, z, radius, mode, mask, remoteFlag);
    surface->tagCountCacheInvalid = 1;
  };
  // A sand or snow brush.
  auto cover = [&](uint32_t mode, uint32_t which) {
    diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(surface, &sphere, brush->radius, mode, which, 1);
  };

  switch (kind) {
    case 0:
      flatten(0);
      break;
    case 1:
      grass(kGrassFill, kGrassShort, 0);
      break;
    case 2:
      grass(kGrassFill, kGrassLong, 1);
      break;
    case 3:
      cover(kCoverAdd, kWhichSand);
      break;
    case 4:
      cover(kCoverAdd, kWhichSnow);
      break;
    case 5:
      flatten(0);
      diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, &sphere, block->brush->radius, kRaiseHeight, kRaiseHeight, kDigRaise, 1, 1, 0, 1, 1);
      break;
    case 8:
      flatten(1);
      break;
    case 9:
      grass(kGrassClear, kGrassAll, 0);
      break;
    case 10:
      cover(kCoverRemove, kWhichSand);
      break;
    case 11:
      cover(kCoverRemove, kWhichSnow);
      break;
    case 12:
      flatten(0);
      flatten(0);
      flatten(1);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825866E8, supportPinataMateMiniGameApplyAllDigBrushes);

}  // namespace detip::native::support
