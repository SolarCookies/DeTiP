// scene_pinata_access, native: the pinata workspace's fields other native modules read through their pending headers
// (the original reads them inline, so these stand for no guest function and are not marked), and the pinata area's
// globals, made on first use: the game's settings the reset puts back and the generator's peek numbering.

#include <cstdint>

#include "game/scene/scene_pinata.h"
#include "game/app/app_access.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_fight_types.h"
#include "game/table/table_types.h"
#include "game/tags/tags.h"
#include "core/native_alloc.h"

namespace detip::native::scene {

namespace {

// The cursors of the ui game block by slot: 0 the one whose display is shown, 1 the other.
constexpr uint32_t kCursorSlotShown = 0;

}  // namespace

// The garden (+0x8E4, 2276).
garden::gardenMain_s* scenePinataGetGardenMain(const scenePinata_s* pinata) {
  return pinata->garden;
}

// The ticks the workspace's scene (+0x1C) has run (its timer.elapsedTicks, +3128).
uint32_t scenePinataGetSceneElapsedTicks(const scenePinata_s* pinata) {
  return app::appSceneGetElapsedTicks(pinata->flagsScene);
}

// The logical break grid (the tables' first field, +0x20): ten bytes a row, a breaker's logical size by an
// obstruction's break size.
const uint8_t* scenePinataGetBreakTable(const scenePinata_s* pinata) {
  const auto* grid = static_cast<const table::tableLogicalBreakAsset_s*>(pinata->tables.logicalBreak.get());
  return reinterpret_cast<const uint8_t*>(grid->rows.data());
}

// The visitor generator (+0x9B8, 2488).
generator2::generator2Generator_s* scenePinataGetGenerator(const scenePinata_s* pinata) {
  return pinata->generator;
}

// A cursor of the ui game block (+0x8E8, 2280): slot 0 the one at its +20, slot 1 the one at its +24.
cursor::cursorInst_s* scenePinataGetUiGameCursor(const scenePinata_s* pinata, uint32_t slot) {
  const scenePinataCursorTargets_s& targets = pinata->cursorTargets;
  return slot == kCursorSlotShown ? targets.cursorShown.get() : targets.cursorOther.get();
}

// The fightwatered table (a float per aggression level from 1), null before the tables are set up.
const float* scenePinataGetFightWateredTable(const scenePinata_s* pinata) {
  const asset::assetMiscFloats_s* table = pinata->tables.fightWateredTable.get();
  return table != nullptr ? table->values.data() : nullptr;
}

// The fight settings, the "fightglobal" asset kept open at +0x9D8 (its native record).
const support::supportPinataFightGlobal_s* scenePinataGetFightGlobal(const scenePinata_s* pinata) {
  return static_cast<const support::supportPinataFightGlobal_s*>(pinata->fightGlobal.get());
}

// The target groups (+0x7D4, 2004).
scenePinataTargetWorkspace_s* scenePinataGetTargetGroups(scenePinata_s* pinata) {
  return &pinata->targets;
}

// The passability map (+0x838, 2104).
scenePinataIMapWorkspace_s* scenePinataGetIMap(scenePinata_s* pinata) {
  return pinata->iMap;
}

// The food sources (+0x87C, 2172).
scenePinataFoodSourceWorkspace_s* scenePinataGetFoodSources(scenePinata_s* pinata) {
  return &pinata->foodSource;
}

// The game's settings (the guest's at 0x82BA6C98), made cleared on first use.
scenePinataGameSettings_s* scenePinataGetGameSettings() {
  static scenePinataGameSettings_s* const settings = New<scenePinataGameSettings_s>();
  return settings;
}

// The generator's peek numbering (the guest's table at 0x83D1DD18 and count at 0x83DC2358), made cleared on first use.
scenePinataPeek_s* scenePinataGetPeek() {
  static scenePinataPeek_s* const peek = New<scenePinataPeek_s>();
  return peek;
}

}  // namespace detip::native::scene

namespace detip::native::generator2 {

// The peek number of a species by its tag (the guest's table at 0x83D1DD18 from tag 3; natively by species index).
uint32_t PeekSpeciesIndex(int32_t tag) {
  return scene::scenePinataGetPeek()->speciesIndex[static_cast<size_t>(tags::SpeciesOf(tag))];
}

// How many species have a peek number (the word at 0x83DC2358).
uint32_t PeekEntryScale() {
  return scene::scenePinataGetPeek()->count;
}

}  // namespace detip::native::generator2
