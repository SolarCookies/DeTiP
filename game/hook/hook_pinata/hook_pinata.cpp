// hook_pinata, native: the project's start up hooks: the sundry tables set up between loading screen updates, and the
// debug hook table the engine calls the pinata game through.

#include <cstdint>

#include "core/native.h"
#include "game/debug/debug.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/hook/hook_pinata/hook_pinata.h"
#include "game/hook/hook_pinata/hook_pinata_pending.h"
#include "game/app/app_ticker.h"
#include "game/imap/imap.h"
#include "game/light/light.h"
#include "game/marker/marker.h"
#include "game/obj/obj.h"
#include "game/scene/scene_pinata.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/video/video_main_ida.h"
#include "game/vision/vision_thread.h"
#include "game/app/app_scene.h"
#include "game/diggablesurface/diggablesurface_last.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"

namespace detip::native::hook {

namespace {

constexpr uint32_t kJobDualShadow = 0;  // the render manager's job of the sun's shadow buffers
constexpr int32_t kTagClassLast = 44;  // the class data meQuickSortTagClassData sorts: entries 0 to 44

// The marker types whose execute handlers the pinata game clears, and the one it sets (markerPinataPlaceTagExecute).
constexpr uint32_t kMarkerTypesCleared[] = {21, 25, 26, 28};
constexpr uint32_t kMarkerTypePinataPlaceTag = 27;

void UpdateLoadingScreen() {
  video::videoMainUpdateUILoadingScreen();
}

// A name lowered in place (A to Z only; the bytes compare as signed chars, so none above 0x7F is touched).
void LowerName(char* name) {
  for (char* c = name; *c != 0; ++c) {
    const int32_t ch = static_cast<int8_t>(*c);
    if (ch >= 'A' && ch <= 'Z') {
      *c = static_cast<char>(ch + 32);
    }
  }
}

// markerPinataPlaceTagExecute as the execute table's handler (it answers the avatar it made, which the table drops).
void PinataPlaceTagExecute(marker::marker_Common_Structure_s* marker, app::appScene_s* scene) {
  marker::markerPinataPlaceTagExecute(reinterpret_cast<const marker::marker_PinataPlaceTag_Structure_s*>(marker), scene);
}

}  // namespace

// meInitSundry(): the tag class sort data sorted and the tag class names lowered, and the pinata marker executes set,
// with the loading screen updated between the steps.
void meInitSundry() {
  UpdateLoadingScreen();
  UpdateLoadingScreen();
  support::supportPinataTagClassTables_s* tables = support::supportPinataTagClassGetTables();
  support::meQuickSortTagClassData(tables->data, 0, kTagClassLast);
  for (char* name : tables->inlineNames) {
    LowerName(name);
  }
  UpdateLoadingScreen();
  UpdateLoadingScreen();
  marker::markerExecuteFunc* executes = marker::markerGetExecuteTable();
  executes[kMarkerTypesCleared[0]] = nullptr;
  UpdateLoadingScreen();
  executes[kMarkerTypesCleared[1]] = nullptr;
  UpdateLoadingScreen();
  executes[kMarkerTypesCleared[2]] = nullptr;
  UpdateLoadingScreen();
  executes[kMarkerTypePinataPlaceTag] = PinataPlaceTagExecute;
  UpdateLoadingScreen();
  executes[kMarkerTypesCleared[3]] = nullptr;
  UpdateLoadingScreen();
}
DETIP_NATIVE(sub_824F0AF8, meInitSundry);

// mePreTilingDraw() (debug hook 13, run by appMainDraw before the frame's tiling begins): in a garden scene, the sun
// shadow cascades and the screen mask. With the sun's light set the cascades' transforms are built for the tick, then
// the shadow job (job 0) of the tick before is waited for and run and this tick's spawned; with the render thread
// stopped the console drew them at once, which natively has no pass to draw into. The screen mask job is waited for, run
// and spawned again (rendermanagerSystemPinataExecuteAndSpawn); with the render thread stopped the ground is drawn into
// the mask at once, without a captured state, which natively draws nothing. Scenes without a garden draw the main point light's cube shadow on the console; that pass is
// not native either.
void mePreTilingDraw() {
  app::appScene_s* const scene = app::appSceneGetActiveScene();
  diggablesurface::diggablesurfaceInst_s* const surface = diggablesurface::diggableSurfaceOfScene(scene);
  if (surface == nullptr) {
    return;
  }
  if (scene->light.valid == 1) {
    light::lightShadowShadowBufferDualBuildTransformMatrices(app::appGetTickCount() & 1);
    rendermanager::rendermanagerSystemCommonExecuteAndSpawn(scene, kJobDualShadow, 0, 0, nullptr);
  }
  if (rendermanager::rendermanagerSystemPinataExecuteAndSpawn(scene) == 0) {
    diggablesurface::diggableSurfaceDrawScreenMask(surface, scene, render::renderGetDevice(), nullptr);
  }
}

}  // namespace detip::native::hook

namespace detip::native::debug {

namespace {

constexpr char kProjectPathPinata[] = "\\Pinata\\Game\\Xenon_ReleaseOptimised";  // 0x82138334
constexpr uint32_t kDebugListAllocSize = 16;  // the debug list's +14

// The hooks by their slot (the guest table's byte offset over 4), each the pinata function the engine calls through
// it, adapted to the table's one argument call.
template <void (*F)(app::appScene_s*)>
void SceneHook(void* data) {
  F(static_cast<app::appScene_s*>(data));
}

template <void (*F)()>
void PlainHook([[maybe_unused]] void* data) {
  F();
}

void NullHook([[maybe_unused]] void* data) {}  // nullsub_1

// The saving's vital storage hook, given the file unit whose package went.
void VitalStorageRemovedHook(void* data) {
  scene::scenePinataSavingVitalStorageRemoved(static_cast<app::appMainFileUnit_s*>(data));
}

// The debug list the project init makes (the dsList2_s at 0x83DC235C, 4 byte blocks): the class data handler's produce
// tags (support_pinata_tag_names.cpp owns it).
ds::dsList2_s* DebugList() {
  return support::supportPinataTagClassifyGetClassDataTags();
}

}  // namespace

// debugHookProjectInit(): the project path set to the pinata build's (its change flag cleared) when it differs, the
// game's object definition extensions made, the debug list made, and the debug hook table filled with the pinata
// game's scene, pause, saving and thread functions.
void debugHookProjectInit() {
  const char** path = debugGetProjectPath();
  if (gl::glStringCompareI(*path, kProjectPathPinata) != 0) {
    *path = kProjectPathPinata;
    *debugGetProjectPathChanged() = 0;
  }
  obj::objDefInitGameExtensions();
  ds::dsList2ConstructX(DebugList(), 4, 0, 0);
  DebugList()->allocSize = kDebugListAllocSize;
  Fn<debugHookFunc>* hooks = debugHookGetHooks();
  hooks[0] = SceneHook<scene::sceneMainPinataSceneMake>;
  hooks[3] = SceneHook<hook::mePostObjMake>;
  hooks[1] = SceneHook<scene::sceneMainPinataMakeAfterBackgroundImmediate>;
  hooks[2] = SceneHook<scene::sceneMainPinataMakeAfterBackground>;
  hooks[11] = SceneHook<scene::sceneMainPinataPostSceneTick>;
  hooks[8] = SceneHook<scene::sceneMainPinataReset>;
  hooks[10] = NullHook;
  hooks[12] = SceneHook<scene::sceneMainPinataPostPackageLoad>;
  hooks[31] = PlainHook<scene::scenePinataPauseInit>;
  hooks[34] = NullHook;
  hooks[32] = PlainHook<scene::scenePinataPauseBegin>;
  hooks[33] = PlainHook<scene::scenePinataPauseEnd>;
  hooks[35] = PlainHook<scene::scenePinataPauseTick>;
  hooks[36] = NullHook;
  hooks[37] = PlainHook<scene::scenePinataSavingInit>;
  hooks[40] = PlainHook<scene::scenePinataSavingTick>;
  hooks[42] = VitalStorageRemovedHook;
  hooks[43] = NullHook;
  hooks[20] = PlainHook<game::gameThreadMsgPinataCheckPostbox>;
  hooks[25] = SceneHook<imap::imapThreadCheckPostbox>;
  hooks[13] = PlainHook<hook::mePreTilingDraw>;
  hooks[19] = NullHook;
  hooks[22] = PlainHook<rendermanager::rendermanagerThreadPinataCheckPostbox>;
  hooks[16] = rendermanager::rendermanagerThreadPinataMultithreadInit;
  hooks[23] = PlainHook<vision::visionThreadCheckPostbox>;
  hooks[17] = NullHook;
}
DETIP_NATIVE(sub_824F0BF0, debugHookProjectInit);

}  // namespace detip::native::debug
