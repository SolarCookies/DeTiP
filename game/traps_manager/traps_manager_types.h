#pragma once

// traps_manager, native: the traps manager's structures (stage 1 game/traps_manager.cpp and its tables) on host data:
// the traps the player sets in the garden and its sub gardens, the trap allowance, the escape and auto trap tables.

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "ml/ml_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::traps {

// trapData_s: a trap (84 bytes on the guest), by the names trapData_Serialise gives its fields.
struct trapData_s {
  int32_t trapTag;                    // +0x00
  Ptr<avatar::avatarInst_s> avatar;   // +0x04 the trap avatar, null while its scene is not open
  uint32_t trapTriggered;             // +0x08
  Ptr<avatar::avatarInst_s> crate;    // +0x0C the crate it makes
  int32_t sceneId;                    // +0x10
  ml::mlVec pos;                      // +0x14
  ml::mlRot_s rot;                    // +0x20
  int32_t baitTag;                    // +0x2C 1 for none
  Ptr<avatar::avatarInst_s> bait;     // +0x30
  float baitLife;                     // +0x34
  int32_t animalTag;                  // +0x38 1 for none
  Ptr<avatar::avatarInst_s> animal;   // +0x3C the animal walking in
  uint32_t animalTrapped;             // +0x40
  uint32_t animalEscape;              // +0x44
  float expiryTimer;                  // +0x48
  uint32_t autoTick;                  // +0x4C an automatic trap, left by its garden
  uint32_t expiryProcessed;           // +0x50
};

// An entry of the trap allowance table: the level from which it applies and the traps allowed.
struct trapsManagerAllowance_s {
  int32_t level;
  uint32_t traps;
};

// The trap kinds (their pinata tags) the escape and auto trap tables give a value for, in the order of their entries'
// arrays. The tables' assets name a column after each ("chance 2189", "weight 2190").
inline constexpr uint32_t kTrapKindCount = 3;
inline constexpr int32_t kTrapKinds[kTrapKindCount] = {2189, 2190, 2191};

// An entry of the escape table (16 bytes): a pinata tag and its escape chance in percent for each trap kind.
struct trapsManagerEscapeEntry_s {
  int32_t tag;
  int32_t chance[kTrapKindCount];
};

// An entry of the auto trap table (20 bytes): a pinata tag, the scene it is caught in and its weight for each trap
// kind.
struct trapsManagerAutoTrapEntry_s {
  int32_t tag;
  int32_t sceneId;
  uint32_t weight[kTrapKindCount];
};

// The escape and auto trap tables' assets (aid_xlsdata_pinata_traps_escape and _autotrap, named by the traps params;
// installed as content/xlsdata/<name>.csv, the columns tag, sceneId and a chance or weight per trap kind), the data
// assetManOpen gives for them: their entries in order, which the tables' inits copy into their lists.
struct trapsManagerEscapeTable_s {
  std::vector<trapsManagerEscapeEntry_s> rows;
};
struct trapsManagerAutoTrapTable_s {
  std::vector<trapsManagerAutoTrapEntry_s> rows;
};

// A choice of an automatic trap's catch (12 bytes): its weight, its tag and whether it likes the trap's bait.
struct trapsManagerChoice_s {
  uint32_t weight;
  int32_t tag;
  uint32_t likesBait;
};

// trapsManagerWorkspace_s: the traps manager (0x83D1DFB0 on the guest, 116 bytes). The traps in use are the trap
// list's block count.
struct trapsManagerWorkspace_s {
  uint32_t initialised;            // +0x00
  int32_t mode;                    // +0x04 1 while the traps tick; the scene end clears it
  ds::dsList2_s allowance;         // +0x08 trapsManagerAllowance_s
  float tutorialScarabTimeOut;     // +0x1C
  float tutorialScarabTimer;       // +0x20
  int32_t trapChance;              // +0x24 the chance in percent that an animal walking in is trapped
  ds::dsList2_s escapeTable;       // +0x28 trapsManagerEscapeEntry_s
  float expiryTimeMin;             // +0x3C an automatic trap's expiry range
  float expiryTimeMax;             // +0x40
  int32_t expiryCatchChance;       // +0x44 its chance of a catch
  int32_t baitBonus;               // +0x48 the weight a liked bait adds
  ds::dsList2_s autoTrapTable;     // +0x4C trapsManagerAutoTrapEntry_s
  ds::dsList2_s trapList;          // +0x60 trapData_s
};

// trapsManagerParams_s: the trapsmanagerparams asset (aid_misc_pinata_traps_generalsettings), the data assetManOpen
// gives for it (docs/native_install.md 10.4, Misc as native records), filled from the json's fields of the same names
// (allowance[i].level and .traps): five allowance entries, the scarab time out in minutes, the trap chance, the escape
// table's aid, the expiry range, catch chance and bait bonus, and the auto trap table's aid. The offsets are the
// console's.
inline constexpr uint32_t kTrapsAllowanceCount = 5;
struct trapsManagerParams_s {
  trapsManagerAllowance_s allowance[kTrapsAllowanceCount];  // +0x00
  float scarabTimeOut;                                     // +0x28
  int32_t trapChance;                                      // +0x2C
  std::string escapeTableAid;                              // +0x30 128 bytes on the console
  float expiryTimeMin;                                     // +0xB0
  float expiryTimeMax;                                     // +0xB4
  int32_t expiryCatchChance;                               // +0xB8
  int32_t baitBonus;                                       // +0xBC
  std::string autoTrapTableAid;                            // +0xC0 128 bytes on the console
};

static_assert(sizeof(trapsManagerEscapeEntry_s) == 16 && sizeof(trapsManagerAutoTrapEntry_s) == 20 && sizeof(trapsManagerChoice_s) == 12);

#if DETIP_NATIVE_POINTER_BITS == 32
// The guest's sizes (stage 1 game/traps_manager.cpp).
static_assert(sizeof(trapData_s) == 84 && offsetof(trapData_s, baitTag) == 44 && offsetof(trapData_s, expiryProcessed) == 80);
static_assert(sizeof(trapsManagerWorkspace_s) == 116 && offsetof(trapsManagerWorkspace_s, escapeTable) == 40 && offsetof(trapsManagerWorkspace_s, trapList) == 96);
#endif

}  // namespace detip::native::traps
