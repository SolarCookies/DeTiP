#pragma once

// scene, native: the functions of the pinata game's saving (scene_pinata/scene_pinata_saving.cpp) that have native
// versions. Each is marked with its guest symbol where it is defined.
//
// scenePinataSavingInit, scenePinataSavingTick and scenePinataSavingVitalStorageRemoved are the pinata game's debug hooks
// 37, 40 and 42 (the app's file system calls them); scenePinataSavingPostTick runs first in serialiseManagerTick. The
// save and load manager's save stage hands its save memory to the garden unit's next slot, and the other modules ask
// for saves through the workspace's requests and the auto save functions.

#include <cstdint>

#include "game/scene/scene_pinata_saving_types.h"

namespace detip::native::scene {

// scene_pinata/scene_pinata_saving.cpp
scenePinataSavingWorkspace_s* scenePinataSavingGetWorkspace();      // native only: the workspace at 0x83DBEDA0
const scenePinataSavingSettings_s& scenePinataSavingGetSettings();  // native only: the auto save settings at 0x82BA6D30
void scenePinataSavingInit();                                        // once: the workspace and its units set up
void scenePinataSavingTick();                                        // the files opened, then the units' slots run
uint32_t scenePinataSavingPostTick();                                // a garden or profile save asked of the manager
void scenePinataSavingVitalStorageRemoved(app::appMainFileUnit_s* fileUnit);  // every unit dropped when one's package went
void scenePinataSavingSaveProfileToDefaultSpot();                    // the profile's data given to its next slot
void scenePinataSavingAutoSaveSet(uint32_t index, const platform::ContentData_s* content, const void* header);  // a unit's content set again
int32_t meScenePinataSavingTickCurrentUnit(scenePinataSavingUnit_s* unit);       // the unit's slot moved on; whether it is done
void meScenePiantaSavingSetCurrentUnitMode(scenePinataSavingUnit_s* unit, int32_t mode);  // the slot's new mode
void meScenePinataSavingTickAutoSave();                              // the auto save asked for and passed on
int32_t scenePinataSavingIsActive();                                 // whether any slot has something to write
int32_t scenePinataSavingHasError();                                 // whether any slot waits after a full device
void scenePinataSavingAutoSaveReserveDrive(uint32_t index, uint32_t deviceId);  // the drive a unit holds on to
void meScenePinataSavingClearData(scenePinataSavingSlot_s* slot);    // a slot's data and save memory freed
uint32_t meScenePinataSavingShouldAutoSaveByTimer();                 // the auto save timers and the cursor idle tests
uint32_t meCanSaveGardenToMemory();                                  // whether the garden can be saved now
void meScenePinataSavingCheckCursorIdle(int32_t* ready);             // *ready set once the cursor stayed near its spot

// Native only: once the first auto save is done, the second one forced. The journal, the competition border and the mate
// camera do it inline as they close.
void scenePinataSavingForceSecondAutoSave();

}  // namespace detip::native::scene
