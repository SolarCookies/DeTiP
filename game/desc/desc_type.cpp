// desc_type, native: the desc types' three function tables, by type - 1, which a desc list's execution
// (descComExecuteList) calls through: the software version a component of the type is saved at (0x820E8548), whether
// one can be executed (0x82BF7AD8) and its execute (0x82BF7B20). The original calls each through its table's entry;
// natively each type is one row of a table here.

#include <cstdint>

#include "core/native.h"
#include "game/desc/desc.h"
#include "game/diggablesurface/diggablesurface.h"

namespace detip::native::desc {

namespace {

// An execute as the list calls it: the component, the last nonzero result of the executes before it and the list's
// keep going word, which an execute may clear to end the walk.
using TypeExecute = uint32_t (*)(uint8_t* desc, uint32_t previous, uint32_t* keepGoing);

// The original calls every execute with (0, desc, 0, previous, keepGoing): no garden and no flags. Most take only the
// first three.
template <descExecuteFunc Execute>
uint32_t Plain(uint8_t* desc, [[maybe_unused]] uint32_t previous, [[maybe_unused]] uint32_t* keepGoing) {
  return Execute(nullptr, desc, 0);
}

// The shop unlockable (type 9) writes what loading the unlockable answers into the keep going word.
uint32_t ShopUnlockable(uint8_t* desc, uint32_t previous, uint32_t* keepGoing) {
  return diggablesurface::diggablesurfaceAStar_meLoadUnlockable(0, desc, 0, previous, keepGoing);
}

// The audio volumes' check (type 17) with no garden and no flags; every other type can always be executed
// (ReturnOne, 0x8237ACF8).
int32_t ValidVolumes(const uint8_t* desc) {
  return descExecuteValidAudioCategoryVolumes(nullptr, desc, 0);
}

struct DescType_s {
  uint32_t version;
  int32_t (*canExecute)(const uint8_t* desc);  // null: always
  TypeExecute execute;
};

// The versions are what the getters answer. Most getters are small functions the linker shared with unrelated code
// (0x8225DC20, 0x825BA6A0, 0x82528298, 0x82618158, 0x8237ACF8); the others are descExecuteGetSoftwareVersion8 (4),
// descCreditsExecuteGetSoftwareVersion (5, 6), descExecuteGetSoftwareVersion15 (7) and diggablesurfaceAStar_meGetDataSize
// (9).
const DescType_s& Type(uint32_t type) {
  static constexpr DescType_s kTypes[kDescTypeCount] = {
      {12, nullptr, Plain<descExecuteCredits>},                    // 1 the credits
      {7, nullptr, Plain<descExecuteTime>},                        // 2 the times
      {7, nullptr, Plain<descExecutePlayerProfile>},               // 3 the vision block
      {8, nullptr, Plain<descExecutePoints>},                      // 4 the points
      {9, nullptr, Plain<descExecuteAwards>},                      // 5 an award
      {9, nullptr, Plain<descExecutePlayerHistory>},               // 6 a history event
      {15, nullptr, Plain<descExecutePinatascriptAvatar>},         // 7 the profile's words, script stats and id
      {3, nullptr, Plain<descExecuteGardenSize>},                  // 8 the garden width
      {20, nullptr, ShopUnlockable},                               // 9 a shop unlockable
      {2, nullptr, Plain<descExecutePlayerConversation>},          // 10 a conversation
      {1, nullptr, Plain<descExecuteLabel>},                       // 11 the label
      {3, nullptr, Plain<descExecutePlayerAlertFirstSighting>},    // 12 a first sighting alert
      {3, nullptr, Plain<descExecutePlayerAlert>},                 // 13 to 16 the other alerts
      {3, nullptr, Plain<descExecutePlayerAlert>},
      {3, nullptr, Plain<descExecutePlayerAlert>},
      {3, nullptr, Plain<descExecutePlayerAlert>},
      {1, ValidVolumes, Plain<descExecuteAudioCategoryVolumes>},  // 17 the audio volumes and gamma
      {3, nullptr, Plain<descExecutePlayerMVPEntry>},              // 18 a most valuable pinatas list
  };
  return kTypes[type - 1];
}

}  // namespace

uint32_t descTypeGetVersion(uint32_t type) {
  return Type(type).version;
}

uint32_t descTypeCanExecute(uint32_t type, const void* desc) {
  const DescType_s& entry = Type(type);
  return entry.canExecute == nullptr ? 1u : static_cast<uint32_t>(entry.canExecute(static_cast<const uint8_t*>(desc)));
}

uint32_t descTypeExecute(uint32_t type, const void* desc, uint32_t previous, uint32_t* keepGoing) {
  // The list is the loaded save's own block; an execute reads it through a writable pointer, as the original's do.
  return Type(type).execute(static_cast<uint8_t*>(const_cast<void*>(desc)), previous, keepGoing);
}

}  // namespace detip::native::desc
