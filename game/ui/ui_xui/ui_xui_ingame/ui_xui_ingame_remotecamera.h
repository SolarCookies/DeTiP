#pragma once

// ui_xui_ingame_remotecamera, native: the functions of the remote camera scenes (stage 1 ui_xui_ingame_remotecamera.cpp
// and ui_xui_ingame_remotecamera/), by the file they mirror, each marked with its guest symbol where it is defined. The
// structs are in ui_xui_ingame_remotecamera_types.h.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_game_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_remotecamera_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::cursor {
struct cursorInst_s;
struct cursorLocks_s;
}  // namespace detip::native::cursor

namespace detip::native::ui {

// The views' table (the base's, with its seven extra slots), from the scene's vtable.
inline const uiIngameRemoteCameraFuncs_s* IngameRemoteCameraFuncsOf(const uiIngameRemoteCamera_s* self) {
  return reinterpret_cast<const uiIngameRemoteCameraFuncs_s*>(self->scene.scene.vtable.get());
}

// What the views inline about the garden they watch (native only, defined in ui_xui_ingame_remotecamera.cpp):
// The main cursor of a scene's cursor block, null without a scene, a game workspace or a cursor.
cursor::cursorInst_s* IngameRemoteCameraGardenCursor(app::appScene_s* scene);
// The cursor whose camera a cursor shows: itself, or for a couch cursor its partner.
cursor::cursorInst_s* IngameRemoteCameraCameraCursor(cursor::cursorInst_s* cursor);
// A view's hold on a cursor's camera (one of the cursor's lock words): taken once and counted in the cursor's holds, or
// given back.
void IngameRemoteCameraHoldCursorView(cursor::cursorInst_s* cursor, int32_t cursor::cursorLocks_s::*lock);
void IngameRemoteCameraReleaseCursorView(cursor::cursorInst_s* cursor, int32_t cursor::cursorLocks_s::*lock);
// The garden's largest half width (the view's scene's garden), as a float.
float IngameRemoteCameraGardenBound(const uiIngameRemoteCamera_s* self);
// The pincam told to follow `avatar` inside the garden's bounds, (-n, -n) to (n, n).
void IngameRemoteCameraBoundCamera(const uiIngameRemoteCamera_s* self, avatar::avatarInst_s* pincam, avatar::avatarInst_s* avatar);

// ui_xui_ingame_remotecamera.cpp: IngameRemoteCamera and the registration of every remote camera class.
const uiIngameRemoteCameraFuncs_s* IngameRemoteCameraGetFuncs();  // native only: vtbl_IngameRemoteCamera, built on first use
int32_t IngameRemoteCamera__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameRemoteCamera__OnInit(uiIngameRemoteCamera_s* self, const uiGameRemoteCameraInit_s* initData);
void IngameRemoteCamera__OnDestroy(uiIngameRemoteCamera_s* self);
void IngameRemoteCamera__OnCloseHide(uiIngameRemoteCamera_s* self);
void IngameRemoteCamera___MeCleanUp(uiIngameRemoteCamera_s* self);
void IngameRemoteCamera__OnClosing(uiIngameRemoteCamera_s* self);
void IngameRemoteCamera__GameMessageHandler(uiIngameRemoteCamera_s* self, obj::objMsg_s* msg);
void IngameRemoteCamera__OnTick(uiIngameRemoteCamera_s* self, float seconds);
void IngameRemoteCamera__SetMoveAbilities(uiIngameRemoteCamera_s* self, uint32_t canLeave);
void uiXuiIngameRemoteCameraRegisterClasses();

// ui_xui_ingame_remotecamera/ui_xui_ingame_remotecamera_animal.cpp: IngameRemoteCameraAnimal.
int32_t IngameRemoteCameraAnimal__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameRemoteCameraAnimal__OnInit(uiIngameRemoteCameraAnimal_s* self, const uiIngameRemoteCameraAnimalInit_s* initData);
void IngameRemoteCameraAnimal__GameMessageHandler(uiIngameRemoteCameraAnimal_s* self, obj::objMsg_s* msg);
void IngameRemoteCameraAnimal__InitAutoCameraView(uiIngameRemoteCameraAnimal_s* self);
void IngameRemoteCameraAnimal__DestroyAutoCameraView(uiIngameRemoteCameraAnimal_s* self);
void IngameRemoteCameraAnimal__UpdateAutoCameraView(uiIngameRemoteCameraAnimal_s* self, float seconds);

// ui_xui_ingame_remotecamera/ui_xui_ingame_remotecamera_cutscene.cpp: IngameRemoteCameraCutscene.
int32_t IngameRemoteCameraCutscene__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameRemoteCameraCutscene__OnInit(uiIngameRemoteCameraCutscene_s* self, const uiGameCutsceneCameraInit_s* initData);
void IngameRemoteCameraCutscene__InitAutoCameraView(uiIngameRemoteCameraCutscene_s* self);
void IngameRemoteCameraCutscene__DestroyAutoCameraView(uiIngameRemoteCameraCutscene_s* self);
void IngameRemoteCameraCutscene__UpdateAutoCameraView(uiIngameRemoteCameraCutscene_s* self, float seconds);
void IngameRemoteCameraCutscene__OnDraw(uiIngameRemoteCameraCutscene_s* self);
void IngameRemoteCameraCutscene__GameMessageHandler(uiIngameRemoteCameraCutscene_s* self, obj::objMsg_s* msg);

// ui_xui_ingame_remotecamera/ui_xui_ingame_remotecamera_fight.cpp: IngameRemoteCameraFight and its registration.
int32_t IngameRemoteCameraFight__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameRemoteCameraFight__OnInit(uiIngameRemoteCameraFight_s* self, const uiGameFightCameraInit_s* initData);
void IngameRemoteCameraFight__GameMessageHandler(uiIngameRemoteCameraFight_s* self, obj::objMsg_s* msg);
void IngameRemoteCameraFight__InitAutoCameraView(uiIngameRemoteCameraFight_s* self);
void IngameRemoteCameraFight__DestroyAutoCameraView(uiIngameRemoteCameraFight_s* self);
void IngameRemoteCameraFight___MeLockCameraToFight(uiIngameRemoteCameraFight_s* self);
void uiXuiIngameRemoteCameraFightRegisterClasses();

// ui_xui_ingame_remotecamera/ui_xui_ingame_remotecamera_mate.cpp: IngameRemoteCameraMate. The thunk is the callback the
// house's mating workspace is given (supportPinataHouseMatingCallback).
int32_t IngameRemoteCameraMate__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameRemoteCameraMate__OnInit(uiIngameRemoteCameraMate_s* self, const uiGameMateCameraInit_s* initData);
void IngameRemoteCameraMate__InitAutoCameraView(uiIngameRemoteCameraMate_s* self);
uint32_t IngameRemoteCameraMate___MeHandleBackPress(uiIngameRemoteCameraMate_s* self);
uint32_t IngameRemoteCameraMate__OnTimelineEnd(uiIngameRemoteCameraMate_s* self, const char16_t* name);
void IngameRemoteCameraMate__UpdateAutoCameraView(uiIngameRemoteCameraMate_s* self);
void IngameRemoteCameraMate___MeDanceLoaded(uiIngameRemoteCameraMate_s* self);
void IngameRemoteCameraMate__DestroyAutoCameraView(uiIngameRemoteCameraMate_s* self);
void IngameRemoteCameraMate__NotifyMateFinished(uiIngameRemoteCameraMate_s* self);
void IngameRemoteCameraMate__GameMessageHandler(uiIngameRemoteCameraMate_s* self, obj::objMsg_s* msg);
void j_IngameRemoteCameraMate__NotifyMateFinished(void* self);

}  // namespace detip::native::ui
