// misc_check's kind checks of EntityMate (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mateminigame_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckRomanceMazeSettings(Check& c, const void* data) {
  const auto& r = *static_cast<const entity::scenecontrol::entitySceneControlPinataMateMiniGameSettings_s*>(data);
  const std::pair<size_t, float> floats[] = {{0x4, r.chargePush}, {0x8, r.endingTime}, {0xC, r.endingClockRate}, {0x10, r.timePenalty}, {0x14, r.spinTime}, {0x18, r.areaDepth}, {0x1C, r.stateWait}, {0x40, r.sizeRatio}, {0x80, r.chainReach},
                                             {0x338, r.cameraY}, {0x33C, r.cameraZ}, {0x340, r.cameraPitch}, {0x344, r.commentaryWait}, {0x348, r.lineWait}, {0x34C, r.bubbleTime}, {0x368, r.turnLimit}, {0x36C, r.slowPush}, {0x378, r.wildCardChance},
                                             {0x380, r.followHeight}, {0x384, r.cameraDistance}, {0x388, r.heartTimeBonus}, {0x38C, r.coinRate}, {0x390, r.twinChance}, {0x398, r.distanceScalar}, {0x99C, r.bubbleX}, {0x9A0, r.bubbleY}};
  for (const auto& [at, value] : floats) c.F32(at, value, "settings");
  c.A(0xD0, r.mazeAid, "mazeAid");
  for (uint32_t i = 0; i < 3; ++i) {
    c.A(0xD8 + i * 8, r.mateUnitAids[i], "mateUnitAids");
    c.A(0x108 + i * 8, r.mateUnitAids2[i], "mateUnitAids2");
  }
  c.A(0x120, r.ringAidA, "ringAidA");
  c.A(0x128, r.ringAidB, "ringAidB");
  c.T(0x130, 128, r.reachedCue, "reachedCue");
  c.T(0x2B0, 128, r.lossCue, "lossCue");
  c.U32(0x370, r.extraHeartCredit, "extraHeartCredit");
  c.U32(0x374, r.twinHeartCredit, "twinHeartCredit");
  for (uint32_t i = 0; i < entity::scenecontrol::kMateMiniGameCueNames; ++i) c.T(0x39C + i * 128, 128, r.cueNames[i], "cueNames");
}

constexpr KindCheck kChecks[] = {
    {"romance maze settings", CheckRomanceMazeSettings},
};

}  // namespace

std::span<const KindCheck> ChecksEntityMate() {
  return kChecks;
}

}  // namespace detip::tests::misc
