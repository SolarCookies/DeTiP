// misc_check's kind checks of Audio (misc_check.h): each kind's record against the pack's block, read at the offsets and
// widths stage 1's reader reads it.

#include <cstdint>
#include <string>
#include <utility>

#include "game/audio/audio_types.h"
#include "game/db/db_types.h"
#include "tests/misc/misc_check.h"

namespace detip::tests::misc {

namespace {

namespace native = detip::native;
using namespace native;

void CheckAudioSettings(Check& c, const void* data) {
  const auto& r = *static_cast<const audio::audioMainSettings_s*>(data);
  for (uint32_t i = 0; i < 4; ++i) c.F32(i * 4, r.threeD[i], "threeD");
  for (uint32_t i = 0; i < 3; ++i) c.U8(0x10 + i, r.streams[i], "streams");
  c.F32(0x14, r.releaseTime, "releaseTime");
  c.T(0x44, 128, r.cueListAsset, "cueListAsset");
  c.T(0xC4, 128, r.muteTextureAsset, "muteTextureAsset");
  c.T(0x144, 128, r.missingSoundCue, "missingSoundCue");
  c.T(0x1C4, 128, r.weatherCues[0], "rainCue");
  c.T(0x244, 128, r.weatherCues[1], "thunderCue");
  c.T(0x2C4, 128, r.speechCueListAsset, "speechCueListAsset");
  for (uint32_t i = 0; i < 4; ++i) c.F32(0x344 + i * 4, r.voxSoundCone[i], "voxSoundCone");
  for (uint32_t i = 0; i < 3; ++i) c.T(0x354 + i * 128, 128, r.testCues[i], "testCues");
}

void CheckAudioCueList(Check& c, const void* data) {
  const auto& r = *static_cast<const db::dbAudioCueList_s*>(data);
  // dbAudioCueListGetNumEntries: the cues before the 0 that ends the list.
  size_t n = 0;
  while (n * 4 + 4 <= c.Size() && c.Word(n * 4) != 0) ++n;
  c.Count("cues", n, r.cues.size());
  for (size_t i = 0; i < r.cues.size() && i < n; ++i) c.U32(i * 4, r.cues[i], "cues");
}

constexpr KindCheck kChecks[] = {
    {"audio settings", CheckAudioSettings},
    {"audio cue list", CheckAudioCueList},
};

}  // namespace

std::span<const KindCheck> ChecksAudio() {
  return kChecks;
}

}  // namespace detip::tests::misc
