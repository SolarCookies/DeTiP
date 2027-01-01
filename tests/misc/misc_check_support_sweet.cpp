// misc_check's kind checks of SupportSweet (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/support/support_pinata_sweet_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckMeterSpeeds(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataHappyMeterSpeedTable_s*>(data);
  c.Count("entries", c.Size() / 12, r.entries.size());
  for (size_t i = 0; i < r.entries.size(); ++i) {
    c.I32(i * 12, r.entries[i].valid, "valid");
    c.I32(i * 12 + 4, r.entries[i].speed, "speed");
    c.I32(i * 12 + 8, r.entries[i].value, "value");
  }
}

void CheckWishingWell(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataWishingWellParams_s*>(data);
  for (uint32_t i = 0; i < support::kWishingWellTables; ++i) {
    c.U32(i * 132, r.tables[i].money, "money");
    c.T(i * 132 + 4, 128, r.tables[i].pattern, "pattern");
  }
  for (uint32_t i = 0; i < support::kWishingWellRows; ++i) {
    c.I32(0x420 + i * 40, r.rows[i].lowest, "lowest");
    c.I32(0x420 + i * 40 + 4, r.rows[i].highest, "highest");
    for (uint32_t w = 0; w < support::kWishingWellTables; ++w) c.U32(0x420 + i * 40 + 8 + w * 4, r.rows[i].weights[w], "weights");
  }
  c.U32(0x4EC, r.leastItems, "leastItems");
  c.U32(0x4F0, r.mostItems, "mostItems");
  c.F32(0x4F4, r.speechDelayMin, "speechDelayMin");
  c.F32(0x4F8, r.speechDelayMax, "speechDelayMax");
  c.T(0x7FC, 128, r.bonusCue, "bonusCue");
  for (uint32_t i = 0; i < support::kWishingWellOutputReactions; ++i) c.T(0x87C + i * 128, 128, r.outputReactionCues[i], "outputReactions.cue");
  for (uint32_t i = 0; i < support::kWishingWellRandomPhrases; ++i) c.T(0xA7C + i * 128, 128, r.randomPhraseCues[i], "randomPhrases.cue");
}

void CheckRomanceMaze(Check& c, const void* data) {
  const auto& r = *static_cast<const support::supportPinataMateMiniGameLayout_s*>(data);
  const support::supportPinataMateMiniGameLevel_s& l = r.level;
  for (uint32_t i = 0; i < 5; ++i) {
    c.F32(i * 12, l.starts[i].x, "starts.x");
    c.F32(i * 12 + 4, l.starts[i].z, "starts.z");
    c.F32(i * 12 + 8, l.starts[i].yaw, "starts.yaw");
  }
  const std::pair<size_t, float> floats[] = {{0x3C, l.mateX}, {0x40, l.mateZ}, {0x44, l.pointX}, {0x48, l.pointY}, {0x50, l.scale}, {0x54, l.pickupReach}, {0x58, l.chaseReach}, {0x5C, l.mateReach}, {0x60, l.totalTime},
                                             {0x64, l.minimumTime}, {0x6C, l.timePerLevel}, {0x80, l.hurryTime}, {0x84, l.nearMate}, {0x90, l.animSpeed}, {0xB8, l.fastTime}, {0xC8, l.maxSpeed}};
  for (const auto& [at, value] : floats) c.F32(at, value, "level");
  c.I32(0x68, l.baseLevel, "baseLevel");
  for (uint32_t i = 0; i < 4; ++i) c.I32(0x70 + i * 4, l.heartLevels[i], "heartLevels");
  c.U32(0x88, l.noCharge, "noCharge");
  c.U32(0x8C, l.canTurn, "canTurn");
  c.I32(0x94, l.objectCount, "objectCount");
  c.I32(0x98, l.brushCount, "brushCount");
  c.I32(0x9C, l.hasSurface, "hasSurface");
  c.U32(0xA0, l.levelOffset, "levelOffset");
  for (uint32_t i = 0; i < 5; ++i) c.U32(0xA4 + i * 4, l.levelValues[i], "levelValues");
  c.U32(0xBC, l.optionalBase, "optionalBase");
  c.U32(0xC0, l.optionalTotal, "optionalTotal");
  c.I32(0xC4, l.optionalPerLevel, "optionalPerLevel");
  c.U32(0xCC, l.requiredLevel, "requiredLevel");
  // supportPinataMateMiniGameLoadMiniGame: the objects one after another, each with its circles, then the surface.
  size_t at = 0xD0;
  c.Count("objects", static_cast<size_t>(static_cast<int32_t>(c.Word(0x94))), r.objects.size());
  for (const support::supportPinataMateMiniGameObject_s& object : r.objects) {
    c.U32(at, object.unit.flags, "flags");
    c.F32(at + 4, object.unit.homeX, "homeX");
    c.F32(at + 8, object.unit.homeZ, "homeZ");
    c.F32(at + 12, object.unit.speed, "speed");
    c.I32(at + 16, object.unit.circleCount, "circleCount");
    c.Count("circles", c.Word(at + 16), object.circles.size());
    at += 20;
    for (const support::supportPinataMateMiniGameCircle_s& circle : object.circles) {
      c.I32(at, circle.setsSpeed, "setsSpeed");
      c.F32(at + 4, circle.speed, "speed");
      c.F32(at + 12, circle.centreX, "centreX");
      c.F32(at + 16, circle.centreZ, "centreZ");
      c.I32(at + 20, circle.kind, "kind");
      at += 24;
    }
  }
  if (l.hasSurface != 0) {
    c.Count("surface bytes", c.Size() - at, r.surface.size());
    c.Bytes(at, r.surface.data(), r.surface.size(), "surface");
  }
}

constexpr KindCheck kChecks[] = {
    {"meter speeds", CheckMeterSpeeds},
    {"wishing well", CheckWishingWell},
    {"romance maze", CheckRomanceMaze},
};

}  // namespace

std::span<const KindCheck> ChecksSupportSweet() {
  return kChecks;
}

}  // namespace detip::tests::misc
