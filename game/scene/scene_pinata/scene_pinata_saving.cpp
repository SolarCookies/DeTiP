// scene_pinata_saving, native: the pinata garden's saving: three save units with two save slots each, the drives the
// auto save holds on to, and their setup; the start (each support save slot's thumbnail opened), each unit's slot run
// through its modes (open and written, done, a short wait after a full device), the auto save and the profile save,
// whether the garden can be saved to memory, the auto save timers and the cursor idle test.
//
// The bytes a slot writes are the profile builder's or the save and load manager's save memory, handed to the save
// file layer as they are, behind the copy of the file header the unit was given; nothing here changes a save's format.

#include <cstdint>
#include <cstring>

#include "game/fs/fs.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_pending.h"
#include "game/scene/scene_types.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::scene {

namespace {

constexpr float kWaitDone = 0.001f;  // 0x8204A4A0 (0x3A83126F), the wait below which a timer is done

constexpr int32_t kNoIcon = -1;

// The auto save settings, constant on the guest (0x82BA6D30).
constexpr scenePinataSavingSettings_s kSettings = {4.0f, {300.0f, 480.0f, 720.0f, 600.0f, 900.0f}, {}, 0x441u, 5.0f, 5.0f, 0.0f};

// What a unit's package is made with: any user (the signed in one is taken), the creation flags and no cache.
constexpr uint32_t kAnyUser = 0xFFFFFFFFu;
constexpr uint32_t kFileUnitCreationFlags = 2068;
constexpr uint32_t kNoCache = 0;

// The modes a file unit and a sub unit report when the device is full.
constexpr int32_t kFileUnitModeDeviceFull = 29;
constexpr int32_t kSubUnitModeDeviceFull = 41;

// The save and load manager's serialise type and file type of a game save.
constexpr uint32_t kSerialiseTypeGame = 1;
constexpr uint32_t kFileTypeGame = 1;

// The app's scene units and the garden's scene type.
constexpr uint32_t kAppSceneUnitCount = 5;
constexpr int32_t kAppSceneIdGarden = 1;

// The live session liveSessionInstIsClient asks about (the current one).
constexpr uint32_t kLiveSessionCurrent = 101;

// The gift slots (the first nine player keys): free while 4 or -2.
constexpr uint32_t kGiftSlots = 9;
constexpr int8_t kGiftSlotFree = 4;
constexpr int8_t kGiftSlotNone = -2;

// A user active on Live, the game session's garden mode, and the online stats mode the profile save asks for.
constexpr int32_t kUserStateActiveLive = 2;
constexpr int32_t kGameSessionModeGarden = 2;
constexpr uint32_t kOnlineStatsRead = 1;

// The workspace's timers put back to the settings' values.
void ResetTimers(scenePinataSavingWorkspace_s* saving) {
  for (int i = 0; i < kSavingTimers; ++i) {
    saving->timers[i] = kSettings.timers[i];
  }
}

// A timer counted down by the frame's seconds while above 0, and held at 0 once it runs out. Whether it is done: it ran
// out this frame, or it is not above 0.001.
bool CountDownTimer(float& timer) {
  float left = timer;
  if (left > 0.0f) {
    left -= app::appGetDeltaTick();
    timer = left;
    if (!(left > 0.0f)) {
      timer = 0.0f;
      return true;
    }
  }
  return !(left > kWaitDone);
}

// The save the save and load manager is asked for (both requests of the post tick inline it): unless a stage runs, a
// game save (from idle the pads' rumble paused too), to memory only or not.
void AskGameSave(uint32_t toMemoryOnly) {
  if (serialise::serialiseManagerStage() != 0) {
    return;
  }
  const uint32_t type = serialise::serialiseManagerSerialiseType();
  if (type != kSerialiseTypeGame) {
    if (type == 0) {
      pad::padHardwareRumblePause() = 1;
    }
    serialise::serialiseManagerSerialiseType() = kSerialiseTypeGame;
  }
  serialise::serialiseManagerFileType() = kFileTypeGame;
  serialise::serialiseManagerSave() = 1;
  serialise::serialiseManagerStage() = 1;
  serialise::serialiseManagerSaveToMemoryOnly() = toMemoryOnly;
}

// The drive reservation a unit holds released.
void ReleaseReservation(scenePinataSavingUnit_s* unit) {
  app::appMainFileReservedDevice_s* const reserved = unit->reservedDevice;
  if (reserved != nullptr) {
    reserved->set = 0;
    reserved->deviceId = 0;
    unit->reservedDevice = nullptr;
  }
}

// The units of a save memory.
uint32_t CountSaveMemoryUnits(const ds::dsMemoryContainer_s* saveMemory) {
  uint32_t count = 0;
  for (const ds::dsLinkedListNode_s* node = &saveMemory->firstUnit.node; node != nullptr; node = node->nextPtr) {
    ++count;
  }
  return count;
}

// Whether a file unit has finished its files: with creation flags, the last node its sub units' sentinel leads to has
// nothing after it. The guest reads low memory without a file unit; natively there is nothing finished then.
bool FileUnitFinished(app::appMainFileUnit_s* file) {
  if (file == nullptr || app::appMainFileUnitGetCreationFlags(file) == 0) {
    return false;
  }
  ds::dsLinkedListNode_s* last = app::appMainFileUnitGetFileSentinel(file);
  for (ds::dsLinkedListNode_s* node = last->prevPtr; node != nullptr; node = node->prevPtr) {
    last = node;
  }
  return last->nextPtr == nullptr;
}

// Whether the unit's file unit or the file it writes reports a full device. The guest reads low memory without either;
// natively a missing one reports nothing.
bool DeviceFull(const scenePinataSavingUnit_s* unit) {
  const app::appMainFileUnit_s* const file = unit->fileUnit;
  if (file != nullptr && app::appMainFileUnitGetMode(file) == kFileUnitModeDeviceFull) {
    return true;
  }
  const app::appMainFileSubUnit_s* const subUnit = unit->subUnit;
  return subUnit != nullptr && app::appMainFileSubUnitGetMode(subUnit) == kSubUnitModeDeviceFull;
}

// The unit holding scene on the app's scene stack, -1 when none does.
int32_t AppSceneUnitOf(const app::appScene_s* scene) {
  for (uint32_t unit = 0; unit < kAppSceneUnitCount; ++unit) {
    if (app::appSceneWorkspaceGetUnitScene(unit) == scene) {
      return static_cast<int32_t>(unit);
    }
  }
  return -1;
}

// The scene of the first garden unit on the app's scene stack, null when there is none.
app::appScene_s* GardenScene() {
  for (uint32_t unit = 0; unit < kAppSceneUnitCount; ++unit) {
    if (app::appSceneWorkspaceGetUnitType(unit) == kAppSceneIdGarden) {
      return app::appSceneWorkspaceGetUnitScene(unit);
    }
  }
  return nullptr;
}

// Whether a cursor keeps the garden from being saved: its marker carries something, or it is busy.
bool CursorBlocksSave(cursor::cursorInst_s* inst) {
  if (inst == nullptr) {
    return false;
  }
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(inst);
  if (marker != nullptr && cursor::cursorMarkerIsCarrying(marker) != 0) {
    return true;
  }
  return cursor::cursorInstIsBusy(inst) != 0;
}

}  // namespace

// The workspace (the guest's 0x83DBEDA0), made cleared on first use.
scenePinataSavingWorkspace_s* scenePinataSavingGetWorkspace() {
  static scenePinataSavingWorkspace_s* const workspace = New<scenePinataSavingWorkspace_s>();
  return workspace;
}

void scenePinataSavingForceSecondAutoSave() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  if (saving->autoSaveADone != 0) {
    saving->forceAutoSaveB = 1;
  }
}

// The auto save settings (the guest's constant 0x82BA6D30).
const scenePinataSavingSettings_s& scenePinataSavingGetSettings() {
  return kSettings;
}

// scenePinataSavingIsActive(): whether any unit has a slot with data or save memory to write.
int32_t scenePinataSavingIsActive() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  int32_t active = 0;
  for (scenePinataSavingUnit_s& unit : saving->units) {
    for (int i = 0; i < kSavingSlots && active == 0; ++i) {
      const scenePinataSavingSlot_s& slot = unit.slots[i];
      active = slot.data != nullptr || slot.saveMemory != nullptr ? 1 : 0;
    }
    if (active != 0) {
      return active;
    }
  }
  return active;
}
DETIP_NATIVE(sub_82543F40, scenePinataSavingIsActive);

// scenePinataSavingHasError(): whether any unit has a slot waiting after a full device.
int32_t scenePinataSavingHasError() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  int32_t error = 0;
  for (scenePinataSavingUnit_s& unit : saving->units) {
    for (int i = 0; i < kSavingSlots && error == 0; ++i) {
      error = unit.slots[i].mode == kSavingSlotWait ? 1 : 0;
    }
    if (error != 0) {
      return error;
    }
  }
  return error;
}
DETIP_NATIVE(sub_82543FB8, scenePinataSavingHasError);

// scenePinataSavingAutoSaveReserveDrive(index, deviceId): the unit's reservation released, then (for a device) a free
// reservation taken for it; with none free the last one is taken over.
void scenePinataSavingAutoSaveReserveDrive(uint32_t index, uint32_t deviceId) {
  scenePinataSavingUnit_s* const unit = &scenePinataSavingGetWorkspace()->units[index];
  ReleaseReservation(unit);
  if (deviceId == 0) {
    return;
  }
  app::appMainFileReservedDevice_s* const devices = app::appMainFileGetReservedDevices();
  app::appMainFileReservedDevice_s* reservation = &devices[0];
  for (int i = 0; i < app::kAppMainFileReservedDevices; ++i) {
    reservation = &devices[i];
    if (reservation->set == 0) {
      break;
    }
  }
  reservation->deviceId = deviceId;
  unit->reservedDevice = reservation;
  reservation->set = 1;
}
DETIP_NATIVE(sub_82544018, scenePinataSavingAutoSaveReserveDrive);

// meScenePinataSavingClearData(slot): the slot's data freed and its save memory released. The guest frees the save and
// load manager's save memory (its word at 0x82C54CAC), which is the one the slot was given.
void meScenePinataSavingClearData(scenePinataSavingSlot_s* slot) {
  if (slot->data != nullptr) {
    gl::glMemFree(slot->data);
    slot->data = nullptr;
  }
  if (slot->saveMemory != nullptr) {
    serialise::meFreeSaveMemory(&serialise::serialiseManagerSaveGame());
    slot->saveMemory = nullptr;
  }
}
DETIP_NATIVE(sub_825447A8, meScenePinataSavingClearData);

// scenePinataSavingInit(): once, the workspace set up: no saving icon, nothing asked, the timers reset, and each unit
// numbered with both slot pointers on its first slot, its file flags from its support save slot and everything else
// cleared.
void scenePinataSavingInit() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  if (saving->ready != 0) {
    return;
  }
  saving->savingIcon = kNoIcon;
  saving->unknown_00C = 0;
  saving->profileRequest = 0;
  saving->ready = 1;
  saving->state = kSavingStateOpenFiles;
  saving->timers[kSavingTimerAutoSaveA] = kSettings.timers[kSavingTimerAutoSaveA];
  saving->timers[kSavingTimerAutoSaveB] = kSettings.timers[kSavingTimerAutoSaveB];
  saving->gardenRequest = 0;
  saving->timers[kSavingTimerNearDelay] = kSettings.timers[kSavingTimerNearDelay];
  saving->autoSaveADone = 0;
  saving->timers[kSavingTimerStillDelay] = kSettings.timers[kSavingTimerStillDelay];
  saving->autoSaveBDone = 0;
  saving->timers[kSavingTimerAutoSave] = kSettings.timers[kSavingTimerAutoSave];
  saving->nearStarted = 0;
  saving->stillStarted = 0;
  saving->forceAutoSaveA = 0;
  saving->forceAutoSaveB = 0;
  const support::supportPinataSaveGameSlot_s* const slots = support::supportPinataSaveGameGetSlots();
  for (uint32_t index = 0; index < kSavingUnits; ++index) {
    scenePinataSavingUnit_s* const unit = &saving->units[index];
    unit->index = index;
    unit->slot = &unit->slots[0];
    unit->nextSlotIndex = 0;
    unit->hasContent = 0;
    unit->nextSlot = &unit->slots[0];
    unit->enumeration = nullptr;
    unit->buffer = nullptr;
    unit->saveBlocked = 0;
    unit->fileUnit = nullptr;
    unit->subUnit = nullptr;
    unit->autoSave = 0;
    unit->autoSaveFlags = 0;
    unit->autoSaveForce = 0;
    unit->reservedDevice = nullptr;
    unit->fileFlags = slots[index].fileFlags;
    for (scenePinataSavingSlot_s& slot : unit->slots) {
      slot.mode = kSavingSlotIdle;
      slot.data = nullptr;
      slot.waiting = 0;
      slot.saveMemory = nullptr;
    }
  }
}
DETIP_NATIVE(sub_82543830, scenePinataSavingInit);

// scenePinataSavingTick(): starting, each support save slot's thumbnail opened (asynchronously); then, once every one
// reports, running: the auto save ticked, each unit's slot ticked (a finished slot reset and the next slot taken), and
// the saving icon shown while any slot has something to write and closed when none has.
void scenePinataSavingTick() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  support::supportPinataSaveGameSlot_s* const slots = support::supportPinataSaveGameGetSlots();
  const uint32_t state = saving->state;
  if (state == kSavingStateOpenFiles) {
    saving->state = kSavingStateWaitFiles;
    for (int index = 0; index < support::kSupportPinataSaveGameSlots; ++index) {
      support::supportPinataSaveGameLoadThumbnail(&slots[index]);
    }
    return;
  }
  if (state == kSavingStateWaitFiles) {
    for (int index = 0; index < support::kSupportPinataSaveGameSlots; ++index) {
      if (slots[index].thumbnailRead == 0 && slots[index].thumbnailError == 0) {
        return;
      }
    }
    saving->state = kSavingStateRunning;
    return;
  }
  if (state > kSavingStateRunning) {
    return;
  }
  meScenePinataSavingTickAutoSave();
  uint32_t busy = 0;
  for (scenePinataSavingUnit_s& unit : saving->units) {
    const scenePinataSavingSlot_s* const slot = unit.slot;
    if (slot->data != nullptr || slot->saveMemory != nullptr) {
      busy |= 1;
    }
    if (meScenePinataSavingTickCurrentUnit(&unit) != 0) {
      unit.slot->wait = kSettings.slotWait;
      unit.slot->waiting = 0;
      unit.slot->mode = kSavingSlotIdle;
      unit.slot = unit.nextSlot;
    }
  }
  if (busy != 0) {
    if (saving->savingIcon == kNoIcon) {
      saving->savingIcon = static_cast<int32_t>(ui::uiGameShowSaving(nullptr));
    }
    return;
  }
  const int32_t icon = saving->savingIcon;
  if (icon != kNoIcon) {
    ui::uiGameCloseSaving(static_cast<uint32_t>(icon));
    saving->savingIcon = kNoIcon;
  }
}
DETIP_NATIVE(sub_82543968, scenePinataSavingTick);

// scenePinataSavingPostTick(): a garden save asked for goes to the save and load manager, to memory only, when the
// garden can be saved to memory (1, the request dropped); else a profile save asked for goes to it when support says
// the data can be saved safely (the first of its two flags; the request dropped). 0 otherwise.
uint32_t scenePinataSavingPostTick() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  if (saving->gardenRequest != 0) {
    if (meCanSaveGardenToMemory() == 0) {
      return 0;
    }
    AskGameSave(1);
    saving->gardenRequest = 0;
    return 1;
  }
  if (saving->profileRequest == 0) {
    return 0;
  }
  uint32_t gardenOk = 0;
  uint32_t profileOk = 0;
  support::supportPinataSaveGameCanSaveDataSafely(&gardenOk, &profileOk, nullptr, nullptr);
  if (gardenOk == 0) {
    return 0;
  }
  AskGameSave(0);
  saving->profileRequest = 0;
  return 0;
}
DETIP_NATIVE(sub_82543B10, scenePinataSavingPostTick);

// scenePinataSavingVitalStorageRemoved(fileUnit): when a unit's package is the one whose device went (the app's
// storage change hands it over), every unit drops its auto save, its package (one user less, flagged for close at
// none), the file it writes (flagged for close), its drive reservation and both its slots' data and save memory.
void scenePinataSavingVitalStorageRemoved(app::appMainFileUnit_s* fileUnit) {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  if (saving->ready == 0) {
    return;
  }
  bool found = false;
  for (const scenePinataSavingUnit_s& unit : saving->units) {
    if (unit.fileUnit == fileUnit) {
      found = true;
      break;
    }
  }
  if (!found) {
    return;
  }
  for (scenePinataSavingUnit_s& unit : saving->units) {
    app::appMainFileUnit_s* const file = unit.fileUnit;
    unit.autoSave = 0;
    unit.autoSaveFlags = 0;
    unit.autoSaveForce = 0;
    if (file != nullptr) {
      const uint32_t users = app::appMainFileUnitCounter(file) - 1;
      app::appMainFileUnitCounter(file) = users;
      if (users == 0) {
        app::appMainFileUnitFlagForClose(file) = 1;
      }
      unit.fileUnit = nullptr;
    }
    app::appMainFileSubUnit_s* const subUnit = unit.subUnit;
    if (subUnit != nullptr) {
      app::appMainFileSubUnitFlagForClose(subUnit) = 1;
      unit.subUnit = nullptr;
    }
    ReleaseReservation(&unit);
    for (scenePinataSavingSlot_s& slot : unit.slots) {
      if (slot.data != nullptr) {
        gl::glMemFree(slot.data);
        slot.data = nullptr;
      }
      if (slot.saveMemory != nullptr) {
        serialise::meFreeSaveMemory(&serialise::serialiseManagerSaveGame());
        slot.saveMemory = nullptr;
      }
      slot.mode = kSavingSlotIdle;
    }
  }
}
DETIP_NATIVE(sub_82543C70, scenePinataSavingVitalStorageRemoved);

// scenePinataSavingSaveProfileToDefaultSpot(): the profile saved: the timers and the six flags reset, the profile
// unit's next slot (the other one when it is busy) given fresh data from the profile's support save slot (its builder
// and size getter), its auto save cleared, and for a signed in user active on Live in the garden's game session with a
// player, the profile's online stats read.
void scenePinataSavingSaveProfileToDefaultSpot() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  scenePinataSavingUnit_s* const profile = &saving->units[kSavingUnitProfile];
  scenePinataSavingSlot_s* slot = profile->nextSlot;
  saving->autoSaveADone = 0;
  saving->autoSaveBDone = 0;
  saving->nearStarted = 0;
  saving->stillStarted = 0;
  saving->forceAutoSaveA = 0;
  saving->forceAutoSaveB = 0;
  ResetTimers(saving);
  if (slot->mode != kSavingSlotIdle) {
    int32_t index = profile->nextSlotIndex + 1;
    profile->nextSlotIndex = index;
    if (index >= kSavingSlots) {
      index = 0;
      profile->nextSlotIndex = 0;
    }
    slot = &profile->slots[index];
    profile->nextSlot = slot;
  }
  meScenePinataSavingClearData(slot);
  const support::supportPinataSaveGameSlot_s& source = support::supportPinataSaveGameGetSlots()[kSavingUnitProfile];
  profile->nextSlot->data = source.buildData();
  const uint32_t size = source.dataSize(profile->nextSlot->data);
  profile->nextSlot->dataSize = size;
  const uint32_t user = ui::uiSystemInstGetUserIndex();
  profile->autoSave = 0;
  profile->autoSaveFlags = 0;
  profile->autoSaveForce = 0;
  if (live::liveUserGroupGetUserState(user) != kUserStateActiveLive || game::gameSessionGetMode() != kGameSessionModeGarden) {
    return;
  }
  if (player::playerInstGetCurrentPlayer() != nullptr) {
    game::meGameProfileSetOnlineStatsMode(kOnlineStatsRead);
  }
}
DETIP_NATIVE(sub_82543DA0, scenePinataSavingSaveProfileToDefaultSpot);

// scenePinataSavingAutoSaveSet(index, content, header): the unit's auto save set up again: an open package closed first
// (its slots' data freed, content and header cleared, the file it writes and its reservation released, one user less,
// its slot reset); then with content and a header, both kept and the package made for them (with the thumbnail of the
// unit's support save slot, or of the just for fun slot for the garden unit in the just for fun mode), else the auto
// save cleared.
void scenePinataSavingAutoSaveSet(uint32_t index, const platform::ContentData_s* content, const void* header) {
  scenePinataSavingUnit_s* const unit = &scenePinataSavingGetWorkspace()->units[index];
  if (unit->fileUnit != nullptr) {
    app::appMainFileUnitDeviceRemoved(unit->fileUnit) = 1;
    for (scenePinataSavingSlot_s& slot : unit->slots) {
      meScenePinataSavingClearData(&slot);
    }
    gl::glMemClear1(&unit->content, 0, sizeof(unit->content));
    gl::glMemClear1(unit->header, 0, sizeof(unit->header));
    if (unit->subUnit != nullptr) {
      app::appMainFileSubUnitFlagForClose(unit->subUnit) = 1;
      app::appMainFileSubUnitRelease(unit->subUnit);
      unit->subUnit = nullptr;
    }
    ReleaseReservation(unit);
    app::appMainFileUnit_s* const file = unit->fileUnit;
    const uint32_t users = app::appMainFileUnitCounter(file) - 1;
    app::appMainFileUnitCounter(file) = users;
    if (users == 0) {
      app::appMainFileUnitFlagForClose(file) = 1;
    }
    app::appMainFileUnitRelease(unit->fileUnit);
    unit->fileUnit = nullptr;
    unit->slot->wait = kSettings.slotWait;
    unit->slot->waiting = 0;
    unit->slot->mode = kSavingSlotIdle;
  }
  if (content == nullptr || header == nullptr) {
    unit->hasContent = 0;
    unit->autoSave = 0;
    unit->autoSaveFlags = 0;
    unit->autoSaveForce = 0;
    ReleaseReservation(unit);
    return;
  }
  unit->hasContent = 1;
  unit->content = *content;
  if (unit->header != header) {
    std::memcpy(unit->header, header, sizeof(unit->header));
  }
  const uint32_t own = unit->index;
  const uint32_t thumbnailSlot = (own == kSavingUnitGarden && player::playerInstGetJustForFunFlag() != 0) ? kSavingUnitJustForFun : own;
  const support::supportPinataSaveGameSlot_s* const slots = support::supportPinataSaveGameGetSlots();
  const bool thumbnail = slots[thumbnailSlot].thumbnailRead != 0;
  const void* const thumbnailData = thumbnail ? slots[thumbnailSlot].thumbnailData.get() : nullptr;
  const uint32_t thumbnailSize = thumbnail ? slots[thumbnailSlot].thumbnailSize : 0u;
  unit->fileUnit = app::appMainFileUnitInit(kAnyUser, slots[own].device, &unit->content, kFileUnitCreationFlags, kNoCache, slots[own].maxFileSize, thumbnailData, thumbnailSize);
}
DETIP_NATIVE(sub_82544098, scenePinataSavingAutoSaveSet);

// meScenePinataSavingTickCurrentUnit(unit): the unit's current slot moved on while it has data or save memory: idle
// opens it; open finishes once its package has finished its files, or waits when the package or the file reports a
// full device; waiting counts its wait down and finishes below 0.001. Whether the slot is done.
int32_t meScenePinataSavingTickCurrentUnit(scenePinataSavingUnit_s* unit) {
  scenePinataSavingSlot_s* const slot = unit->slot;
  if (slot->data == nullptr && slot->saveMemory == nullptr) {
    return 0;
  }
  const int32_t mode = slot->mode;
  if (mode == kSavingSlotIdle) {
    meScenePiantaSavingSetCurrentUnitMode(unit, kSavingSlotOpen);
  } else if (mode == kSavingSlotOpen) {
    if (FileUnitFinished(unit->fileUnit)) {
      meScenePiantaSavingSetCurrentUnitMode(unit, kSavingSlotDone);
    } else if (DeviceFull(unit)) {
      meScenePiantaSavingSetCurrentUnitMode(unit, kSavingSlotWait);
    }
  } else if (mode == kSavingSlotWait) {
    float wait = slot->wait;
    if (wait > 0.0f) {
      wait -= app::appGetDeltaTick();
      slot->wait = wait;
      if (!(wait > 0.0f)) {
        slot->wait = 0.0f;
      }
    }
    if (slot->wait < kWaitDone) {
      meScenePiantaSavingSetCurrentUnitMode(unit, kSavingSlotDone);
    }
  }
  return unit->slot->mode == kSavingSlotDone ? 1 : 0;
}
DETIP_NATIVE(sub_825442F0, meScenePinataSavingTickCurrentUnit);

// meScenePiantaSavingSetCurrentUnitMode(unit, mode): the current slot's new mode. Waiting raises its flag with the wait
// reset; done drops the file (not released here), the enumeration, the buffer and the slot's data; open opens the file
// of the unit's support save slot: written from the slot's data, from its save memory's one unit, or from its save
// memory's units, and flagged for close.
void meScenePiantaSavingSetCurrentUnitMode(scenePinataSavingUnit_s* unit, int32_t mode) {
  scenePinataSavingSlot_s* slot = unit->slot;
  if (slot->mode == mode) {
    return;
  }
  slot->mode = mode;
  slot = unit->slot;
  const int32_t current = slot->mode;
  if (current == kSavingSlotWait) {
    slot->waiting = 1;
    unit->slot->wait = kSettings.slotWait;
    return;
  }
  if (current == kSavingSlotDone) {
    unit->subUnit = nullptr;
    fs::fsGameEnumInst_s* const enumeration = unit->enumeration;
    if (enumeration != nullptr) {
      fs::fsGameEnumInstRelease(enumeration);
      unit->enumeration = nullptr;
    }
    void* const buffer = unit->buffer;
    if (buffer != nullptr) {
      gl::glMemFree(buffer);
      unit->buffer = nullptr;
    }
    meScenePinataSavingClearData(unit->slot);
    return;
  }
  if (current != kSavingSlotOpen) {
    return;
  }
  const char* const name = support::supportPinataSaveGameGetSlots()[unit->index].fileName;
  const void* const data = slot->data;
  ds::dsMemoryContainer_s* const saveMemory = slot->saveMemory;
  app::appMainFileSubUnit_s* subUnit = nullptr;
  if (data != nullptr) {
    subUnit = app::appMainFileVerifyAndSaveOpenFile(unit->fileUnit, name, unit->header, data, slot->dataSize, unit->fileFlags, 0);
  } else if (saveMemory != nullptr && CountSaveMemoryUnits(saveMemory) == 1) {
    const ds::dsMemoryContainerUnit_s& block = saveMemory->firstUnit;
    const uint8_t* const start = block.base;
    const uint32_t size = static_cast<uint32_t>(block.top.get() - start);
    subUnit = app::appMainFileVerifyAndSaveOpenFile(unit->fileUnit, name, unit->header, start, size, unit->fileFlags, 1);
  } else {
    subUnit = app::appMainFileVerifyAndSaveContainerOpenFile(unit->fileUnit, name, unit->header, saveMemory, 0, unit->fileFlags);
  }
  unit->subUnit = subUnit;
  // The guest flags whatever came back; natively a file that was not opened is left alone.
  if (subUnit != nullptr) {
    app::appMainFileSubUnitFlagForClose(subUnit) = 1;
  }
}
DETIP_NATIVE(sub_82544450, meScenePiantaSavingSetCurrentUnitMode);

// meScenePinataSavingTickAutoSave(): when the auto save timers say so, the garden unit (else the profile unit) with
// content is marked for an auto save and the timers and flags reset; then a marked garden auto save, else a marked
// profile auto save, is passed to support and cleared once it went (the garden's clearing the profile's mark too).
// Retail quirk: the profile's auto save passes the garden unit's force word.
void meScenePinataSavingTickAutoSave() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  scenePinataSavingUnit_s* const garden = &saving->units[kSavingUnitGarden];
  scenePinataSavingUnit_s* const profile = &saving->units[kSavingUnitProfile];
  if (meScenePinataSavingShouldAutoSaveByTimer() != 0) {
    if (garden->hasContent != 0) {
      garden->autoSave = 1;
      garden->autoSaveFlags |= 1;
    } else if (profile->hasContent != 0) {
      profile->autoSave = 1;
      profile->autoSaveFlags |= 1;
    }
    saving->autoSaveADone = 0;
    saving->nearStarted = 0;
    saving->autoSaveBDone = 0;
    saving->stillStarted = 0;
    saving->forceAutoSaveA = 0;
    saving->forceAutoSaveB = 0;
    ResetTimers(saving);
  }
  if (garden->autoSave != 0) {
    if (support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 0, garden->autoSaveFlags, garden->autoSaveForce) == 0) {
      return;
    }
    garden->autoSave = 0;
    garden->autoSaveFlags = 0;
    garden->autoSaveForce = 0;
  } else {
    if (profile->autoSave == 0) {
      return;
    }
    if (support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, profile->autoSaveFlags, garden->autoSaveForce) == 0) {
      return;
    }
    profile->autoSaveForce = 0;
  }
  profile->autoSaveFlags = 0;
  profile->autoSave = 0;
}
DETIP_NATIVE(sub_82544818, meScenePinataSavingTickAutoSave);

// meScenePinataSavingShouldAutoSaveByTimer(): in the garden's game session with content to save (not both units already
// marked), the garden active for save and the active scene playing, the two auto save timers count down (each marks
// its flag once done) and both cursor idle tests run. Whether to auto save now: the auto save timer is done or the
// cursor idled, unless a slot has something to write; forced by either force flag.
uint32_t meScenePinataSavingShouldAutoSaveByTimer() {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  int32_t idle = 0;
  if (game::gameSessionGetMode() != kGameSessionModeGarden) {
    return 0;
  }
  const scenePinataSavingUnit_s& gardenUnit = saving->units[kSavingUnitGarden];
  const scenePinataSavingUnit_s& profileUnit = saving->units[kSavingUnitProfile];
  if (gardenUnit.hasContent == 0 && profileUnit.hasContent == 0) {
    return 0;
  }
  if (gardenUnit.autoSave != 0 && profileUnit.autoSave != 0) {
    return 0;
  }
  garden::gardenMain_s* const gardenMain = garden::gardenMainGetGarden();
  if (gardenMain == nullptr || garden::gardenMainActiveForSave(gardenMain) == 0) {
    return 0;
  }
  const app::appScene_s* const scene = app::appSceneGetActiveScene();
  if (scene == nullptr || scene->mode != kSceneModePlay) {
    return 0;
  }
  if (CountDownTimer(saving->timers[kSavingTimerAutoSaveA])) {
    saving->autoSaveADone = 1;
  }
  if (CountDownTimer(saving->timers[kSavingTimerAutoSaveB])) {
    saving->autoSaveBDone = 1;
  }
  meScenePinataSavingCheckCursorIdle(&idle);
  meScenePinataSavingCursorIdle(&idle);
  uint32_t save = CountDownTimer(saving->timers[kSavingTimerAutoSave]) ? 1u : static_cast<uint32_t>(idle);
  if (scenePinataSavingIsActive() != 0) {
    save = 0;
  }
  if (saving->forceAutoSaveA != 0) {
    save = 1;
  }
  if (saving->forceAutoSaveB != 0) {
    save = 1;
  }
  return save;
}
DETIP_NATIVE(sub_825445C8, meScenePinataSavingShouldAutoSaveByTimer);

// meCanSaveGardenToMemory(): whether the garden can be saved now: saving enabled, the XUI focus manager not busy,
// neither cursor of the garden scene carrying something or busy, the garden unit's save not blocked, the garden active
// for save, the viewed scene the garden, no cutscene, not a client of the session, the active scene's time running,
// every gift slot free, no award being shown and no automatic alert in the alerts bar.
uint32_t meCanSaveGardenToMemory() {
  if (app::appMainFileGetEnableSaving() == 0) {
    return 0;
  }
  const ui::uiXuiSystem_s* const xui = ui::uiSystemInstGetXuiSystem();
  if (xui != nullptr) {
    const ui::uiXuiFocusManager_s* const focus = ui::uiXuiSystemGetFocusManager(xui);
    if (focus != nullptr && ui::uiXuiFocusManagerGetBusy(focus) != 0) {
      return 0;
    }
  }
  // The guest reads the cursors of a garden scene without a pinata workspace from low memory; natively it has none.
  const app::appScene_s* const gardenScene = GardenScene();
  if (gardenScene != nullptr && gardenScene->game != nullptr) {
    const scenePinataCursorTargets_s& cursors = gardenScene->game->cursorTargets;
    if (CursorBlocksSave(cursors.cursorShown) || CursorBlocksSave(cursors.cursorOther)) {
      return 0;
    }
  }
  if (scenePinataSavingGetWorkspace()->units[kSavingUnitGarden].saveBlocked != 0) {
    return 0;
  }
  garden::gardenMain_s* const gardenMain = garden::gardenMainGetGarden();
  if (gardenMain == nullptr || garden::gardenMainActiveForSave(gardenMain) == 0) {
    return 0;
  }
  const app::appScene_s* const viewed = app::appSceneGetViewedScene();
  if (viewed == nullptr || !app::appSceneIsThreadId(viewed, kAppSceneIdGarden)) {
    return 0;
  }
  if (app::appGetAllocatedCutscenes() != 0) {
    return 0;
  }
  if (live::liveSessionInstIsClient(kLiveSessionCurrent) != 0) {
    return 0;
  }
  // Retail quirk: without an active scene the guest reads its time scale at address 0xC24; natively that is no time.
  const app::appScene_s* const active = app::appSceneGetActiveScene();
  if (active == nullptr || active->timer.scale == 0.0f) {
    return 0;
  }
  const uint8_t* const keys = garden::gardenMainGetPlayerKeys();
  for (uint32_t i = 0; i < kGiftSlots; ++i) {
    const int8_t key = static_cast<int8_t>(keys[i]);
    if (key != kGiftSlotFree && key != kGiftSlotNone) {
      return 0;
    }
  }
  if (player::playerAwardsGetPendingAward() != nullptr) {
    return 0;
  }
  return ui::uiXuiIngameAlertsBarAreAnyAutomaticAlerts() == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82544970, meCanSaveGardenToMemory);

// meScenePinataSavingCheckCursorIdle(ready): while the viewed scene is the garden and the near delay is over, the time
// the player's cursor stays near its position is counted down (from the settings the first time, and again whenever
// the cursor's camera avatar wanders off); when it runs out *ready is set. A cursor driven remotely is followed through
// its partner's camera.
void meScenePinataSavingCheckCursorIdle(int32_t* ready) {
  scenePinataSavingWorkspace_s* const saving = scenePinataSavingGetWorkspace();
  const app::appScene_s* const scene = app::appSceneGetViewedScene();
  if (scene == nullptr) {
    return;
  }
  const int32_t unit = AppSceneUnitOf(scene);
  if (unit < 0) {
    return;
  }
  if (app::appSceneWorkspaceGetUnitType(static_cast<uint32_t>(unit)) != kAppSceneIdGarden) {
    return;
  }
  if (!CountDownTimer(saving->timers[kSavingTimerNearDelay])) {
    return;
  }
  const float nearTime = kSettings.nearTime;
  if (saving->nearStarted == 0) {
    saving->nearTime = nearTime;
    saving->nearStarted = 1;
  }
  // The guest reads a missing cursor, or a missing partner, from low memory; natively the test ends there.
  cursor::cursorInst_s* const playerCursor = scene->game != nullptr ? scene->game->cursorTargets.cursorShown.get() : nullptr;
  if (playerCursor == nullptr) {
    return;
  }
  const cursor::cursorInst_s* const driver = cursor::cursorInstGetRemote(playerCursor) != 0 ? cursor::cursorInstGetPartnerCursor(playerCursor) : playerCursor;
  if (driver == nullptr) {
    return;
  }
  const avatar::avatarInst_s* const cameraAvatar = cursor::cursorInstGetCameraAvatar(driver);
  const ml::mlVec spot = *cursor::cursorInstGetPosition(playerCursor);
  ml::mlVec pos;
  avatar::avatarPosGet(cameraAvatar, &pos);
  const float distanceSq = DistanceSq(pos, spot);
  if (distanceSq > kSettings.nearDistanceSq) {
    saving->nearTime = nearTime;
    return;
  }
  if (CountDownTimer(saving->nearTime)) {
    *ready = 1;
  }
}
DETIP_NATIVE(sub_82544B48, meScenePinataSavingCheckCursorIdle);

}  // namespace detip::native::scene
