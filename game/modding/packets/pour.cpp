#include "game/modding/packets/pour.h"

#include <span>

#include "game/diggablesurface/diggablesurface.h"

namespace detip::native::modding::packets {

namespace {

// The brushes' modes, masks and covers a packet pours with (diggablesurface_grass.cpp, diggablesurface_sandandsnow.cpp).
constexpr uint32_t kCoverAdd = 1;
constexpr uint32_t kSand = 0;
constexpr uint32_t kSnow = 1;
constexpr uint32_t kGrassGrow = 1;
constexpr uint32_t kGrassClear = 3;
constexpr uint32_t kShortGrass = 1;
constexpr uint32_t kLongGrass = 2;
constexpr uint32_t kLock = 1;
constexpr uint32_t kInstant = 1;  // as much in one stroke as a packet pours in many, whatever the frame's length

// One grass brush of a pour: applied here, then sent to the session with `flag`.
struct GrassStep {
  uint32_t mode;
  uint32_t mask;
  uint32_t flag;
};

// What entityAvatarPinataPacketCreateContentsHere runs: short grass clears the long grass and grows; long grass grows over
// short grass of its own.
constexpr GrassStep kShortGrassPour[] = {{kGrassClear, kLongGrass, 0}, {kGrassGrow, kShortGrass, 0}};
constexpr GrassStep kLongGrassPour[] = {{kGrassGrow, kShortGrass, 0}, {kGrassGrow, kLongGrass, 1}};

void PourCover(Ground* ground, uint32_t which, float x, float z, float radius) {
  const ml::mlVec position{x, 0.0f, z};
  diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(ground, &position, radius, kCoverAdd, which, kLock);
}

void PourGrass(Ground* ground, std::span<const GrassStep> steps, float x, float z, float radius) {
  for (const GrassStep& step : steps) {
    diggablesurface::meApplyGrassBrush(ground, x, z, radius, step.mode, step.mask, kLock, kInstant);
    diggablesurface::meApplyGrassRemoteBrush(x, z, radius, step.mode, step.mask, step.flag);
    ground->tagCountCacheInvalid = 1;
  }
}

}  // namespace

void Pour(Ground* ground, const Packet& packet, float x, float z, float radius) {
  const PourScope pouring(packet);
  switch (packet.base) {
    case Base::kGrass:
      PourGrass(ground, kShortGrassPour, x, z, radius);
      break;
    case Base::kLongGrass:
      PourGrass(ground, kLongGrassPour, x, z, radius);
      break;
    case Base::kSand:
      PourCover(ground, kSand, x, z, radius);
      break;
    case Base::kSnow:
      PourCover(ground, kSnow, x, z, radius);
      break;
  }
}

}  // namespace detip::native::modding::packets
