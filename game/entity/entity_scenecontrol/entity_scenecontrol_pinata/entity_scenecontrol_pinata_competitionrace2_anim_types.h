#pragma once

// The race's anim speeds and the anim overrides asset they come from, apart from the race's other types so that the
// misc loader can fill the overrides without the race's headers.

#include <cstdint>

namespace detip::native::entity::scenecontrol {

// A racer's anim speeds (28 bytes): one for each of its seven move anims (the competitor's anim states, walk to block
// out), each anim's cycle divided by it (meInitMoveAnims). A racer's parameters point at its tag's row (+0x1F0).
inline constexpr uint32_t kRaceAnimSpeeds = 7;
struct competitionRace2AnimSpeeds_s {
  float speeds[kRaceAnimSpeeds];
};

// The anim overrides (aid_misc_pinata_competitions_animoverrides, 4648 bytes): a row of anim speeds for each tag from
// kRaceAnimOverrideFirstTag on, copied whole into the race (+0x6F0). The race finds a tag's row as the guest does
// (RaceAnimSpeeds): 28 bytes a tag from the tuning's kRaceAnimSpeedTable, so the table starts three rows before the
// tuning's end (over its AI tuning's last 84 bytes) and runs on into these rows.
inline constexpr uint32_t kRaceAnimSpeedTable = 0x3FC;
inline constexpr uint32_t kRaceAnimOverrideRows = 166;
inline constexpr int32_t kRaceAnimOverrideFirstTag = 3;
struct competitionRace2AnimOverrides_s {
  competitionRace2AnimSpeeds_s rows[kRaceAnimOverrideRows];
};

static_assert(sizeof(competitionRace2AnimOverrides_s) == 4648);

}  // namespace detip::native::entity::scenecontrol
