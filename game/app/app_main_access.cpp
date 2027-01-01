// app_main_access, native: the app's globals as native allocations, and the fields of its structures other native
// modules read and write inline in the original (native only and unmarked: the original reads these in place).
//
// Not defined here (see the report of the app conversion): the accessors over globals that are not the app's (the
// crate's clear of the guide keyboard's callback is app_main_guide.cpp's appMainGuideClearKeyboardDone): the frame clock
// (appGetDeltaTick, appGetTimeScale, appGetAudioTimeScale), the ticker (appGetTickCount, appGetGameTicks,
// appGetGameSeconds, appMainGetTicksSceneChange), the cutscenes (appGetAllocatedCutscenes, appGetCutsceneFlags), the
// device workspace (appGetTitleId), 0x83A561F0 (appGetWideScreen, appGetCursorsFrozen), main's demo flag
// (appMainGetDemoMode) and the font cache's
// appGetFontcacheMetadataAsset.

#include "core/native_alloc.h"
#include "game/app/app.h"
#include "game/debug/debug.h"

namespace detip::native::app {

appMainWorkspace_s* appMainGetWorkspace() {
  static appMainWorkspace_s* const workspace = NewArray<appMainWorkspace_s>(1);
  return workspace;
}

appMainDigitalObjectsWorkspace_s* appMainDigitalObjectsGetWorkspace() {
  static appMainDigitalObjectsWorkspace_s* const workspace = NewArray<appMainDigitalObjectsWorkspace_s>(1);
  return workspace;
}

appMainPauseWorkspace_s* appMainPauseGetWorkspace() {
  static appMainPauseWorkspace_s* const workspace = NewArray<appMainPauseWorkspace_s>(1);
  return workspace;
}

appMainGuideInst_s* appMainGuideGetInst() {
  static appMainGuideInst_s* const guide = NewArray<appMainGuideInst_s>(1);
  return guide;
}

appMainNoControllerInst_s* appMainNoControllerGetInst() {
  static appMainNoControllerInst_s* const inst = NewArray<appMainNoControllerInst_s>(1);
  return inst;
}

// The save file system's workspace. Saving starts enabled: the guest's .data holds 1 in enableSaving (0x82BF6130) and no
// code writes it, so the native workspace is made with it set and everything else cleared.
appMainFileWorkspace_s* appMainFileGetWorkspace() {
  static appMainFileWorkspace_s* const workspace = [] {
    appMainFileWorkspace_s* made = NewArray<appMainFileWorkspace_s>(1);
    made->enableSaving = 1;
    return made;
  }();
  return workspace;
}

appMainStatics_s* appMainGetStatics() {
  static appMainStatics_s* const statics = NewArray<appMainStatics_s>(1);
  return statics;
}

const char* appMainGetAssetPrefix() {
  return appMainGetWorkspace()->titleShortName;
}

int32_t appMainGetPauseMode() {
  return appMainPauseGetWorkspace()->mode;
}

int32_t appMainGetMode() {
  return appMainPauseGetWorkspace()->mode;
}

int32_t* appMainGetPauseDisable() {
  return &appMainPauseGetWorkspace()->canBeUsed;
}

uint32_t* appMainPauseGetHappyMeterHold() {
  return reinterpret_cast<uint32_t*>(&appMainPauseGetWorkspace()->canBeUsed);
}

// The word the pause tests is debugHook[32] (0x83D28CF0 + 0x80): set to scenePinataPauseBegin by debugHookProjectInit.
uint32_t appMainGetPauseEnabled() {
  constexpr uint32_t kDebugHookPauseBegin = 32;
  return debug::debugHookGetHooks()[kDebugHookPauseBegin] ? 1u : 0u;
}

uint32_t appMainGetGuideActive() {
  return static_cast<uint32_t>(appMainGuideGetInst()->mode);
}

uint32_t appMainGuideGetActiveBlades() {
  return appMainGuideGetInst()->activeBlades;
}

uint32_t appMainGetSystemFlags() {
  return appMainGuideGetInst()->activeBlades;
}

appMainGuideDeviceSelector_s* appMainGetGuideDeviceSelector() {
  return &appMainGuideGetInst()->device;
}

uint32_t appMainGetNoControllerState() {
  return appMainNoControllerGetInst()->mode;
}

uint32_t* appMainGetNoControllerHaltDisable() {
  return reinterpret_cast<uint32_t*>(&appMainNoControllerGetInst()->haltDisabled);
}

int32_t* appMainGetNoControllerTestDisable() {
  return &appMainNoControllerGetInst()->haltDisabled;
}

int32_t* appMainDigitalObjectsGetState() {
  return &appMainDigitalObjectsGetWorkspace()->mode;
}

appMainDigitalObjectsCallbacks_s* appMainDigitalObjectsGetCallbacks() {
  return &appMainDigitalObjectsGetWorkspace()->callbacks;
}

int32_t appMainFileGetEnableSaving() {
  return appMainFileGetWorkspace()->enableSaving;
}

appMainFileReservedDevice_s* appMainFileGetReservedDevices() {
  return appMainFileGetWorkspace()->reservedDevices;
}

uint32_t* appMainFileWorkspaceGetDeviceEntry(uint32_t index) {
  return &appMainFileGetWorkspace()->reservedDevices[index].deviceId;
}

void appMainFileReservedDeviceClear(appMainFileReservedDevice_s* device) {
  device->deviceId = 0;
  device->set = 0;
}

uint32_t appMainFileUnitGetCreationFlags(const appMainFileUnit_s* unit) {
  return unit->creationFlags;
}

int32_t appMainFileUnitGetMode(const appMainFileUnit_s* unit) {
  return unit->mode;
}

ds::dsLinkedListNode_s* appMainFileUnitGetFileSentinel(appMainFileUnit_s* unit) {
  return &unit->fileSentinel;
}

int32_t& appMainFileUnitFlagForClose(appMainFileUnit_s* unit) {
  return unit->flagForClose;
}

int32_t& appMainFileUnitDeviceRemoved(appMainFileUnit_s* unit) {
  return unit->deviceRemoved;
}

uint32_t& appMainFileUnitCounter(appMainFileUnit_s* unit) {
  return unit->counter;
}

int32_t appMainFileUnitGetResult(const appMainFileUnit_s* unit) {
  return static_cast<int32_t>(unit->content.lastResult);
}

uint32_t appMainFileUnitGetDevice(const appMainFileUnit_s* unit) {
  return unit->content.contentData.deviceId;
}

int32_t appMainFileUnitGetPending(const appMainFileUnit_s* unit) {
  return unit->content.pending;
}

// The callers type the callback's first parameter as a word where the unit calls it with itself (appMainFileUnitRelease):
// the same register on every host ABI, so the callback is kept as the unit's own type.
void appMainFileUnitSetDoneCallback(appMainFileUnit_s* unit, appMainFileUnitDoneFunc callback, void* context) {
  unit->releaseCallback = reinterpret_cast<appMainFileUnitReleaseFunc>(reinterpret_cast<void (*)()>(callback));
  unit->releaseCallbackData = context;
}

int32_t appMainFileSubUnitGetMode(const appMainFileSubUnit_s* subUnit) {
  return subUnit->mode;
}

int32_t& appMainFileSubUnitFlagForClose(appMainFileSubUnit_s* subUnit) {
  return subUnit->flagForClose;
}

const void* appMainFileSubUnitGetData(const appMainFileSubUnit_s* subUnit) {
  return subUnit->data;
}

}  // namespace detip::native::app

namespace detip::native::ui {

// The journal's reservation is the reserved device's layout (the device, then its in use word).
uiJournalDeviceReservation_s* appMainFileGetReservations() {
  return reinterpret_cast<uiJournalDeviceReservation_s*>(app::appMainFileGetWorkspace()->reservedDevices);
}

}  // namespace detip::native::ui
