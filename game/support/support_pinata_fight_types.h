#pragma once

// support_pinata_fight_types, native: the fight settings record ("fightglobal"), apart from the garden's other types so
// the fight's scene controllers can read it without the rest (their pending headers keep copies of some of those).

#include <cstdint>

namespace detip::native::support {

// The win chances by ability difference, and the fight skill levels.
inline constexpr uint32_t kFightWinChances = 41;
inline constexpr uint32_t kFightSkillLevels = 3;

// A fight skill level: the wins it takes, the ability it gives and the accessory that marks it (1 for none).
struct supportPinataFightLevel_s {
  int32_t wins;
  int32_t ability;
  uint32_t accessory;
};

// supportPinataFightGlobal_s (name proposed): the "fightglobal" asset (aid_misc_pinata_fight_fightglobal) the scene
// keeps open (the pinata workspace's fightGlobal), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc
// as native records), the json's fields of the same names, as far as the fights read it. The offsets are the console's.
struct supportPinataFightGlobal_s {
  float winChances[kFightWinChances];             // +0x00 the chance by ability difference, from -10
  float audienceRange;                            // +0xA4 how far round the stage the audience is gathered
  float loserDisappointChance;                    // +0xA8 a loser's supporter is disappointed
  float winnerFightChance;                        // +0xB0 a winner's supporter picks a fight of its own
  float giveUpShare;                              // +0xB4 the share of the attacks the first fighter makes once one gives up
  float swapRange;                                // +0xB8 how near a protecting parent swaps in for its baby
  float standApartScale;                          // +0xBC
  float standApartBase;                           // +0xC0
  supportPinataFightLevel_s levels[kFightSkillLevels];  // +0xC8
};

}  // namespace detip::native::support
