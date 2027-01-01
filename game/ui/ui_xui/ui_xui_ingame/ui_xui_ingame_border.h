#pragma once

// ui_xui_ingame_border, native: Border, the base of the game's border scenes, BootBorder and BouncerBoard (stage 1
// ui_xui_ingame_border.cpp), each function marked with its guest symbol where it is defined. The borders built on
// Border copy Border_GetVtable() and set their own slots; the structs are in ui_xui_ingame_border_types.h.

#include <cstdint>

#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/cursor/cursor_types.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_types.h"

namespace detip::native::ui {

using app::appSceneGetSceneById;

inline app::appScene_s* BorderActiveScene() {
  return appSceneGetSceneById(1);
}

// The id of the first scene unit holding the scene, `missing` when none does.
inline int32_t BorderSceneUnitId(const app::appScene_s* scene, int32_t missing) {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene == scene) {
      return unit.id;
    }
  }
  return missing;
}

// A scene's cursor block (its pinata workspace's +2280), null without a scene or a pinata workspace.
inline scene::scenePinataCursorTargets_s* BorderSceneCursors(app::appScene_s* scene) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  return &scene->game->cursorTargets;
}

// The cursor of a scene's cursor block (+20 the box's main cursor, +24 the other), null along any null.
inline cursor::cursorInst_s* BorderSceneCursor(app::appScene_s* scene, uint32_t other) {
  scene::scenePinataCursorTargets_s* cursors = BorderSceneCursors(scene);
  if (cursors == nullptr) {
    return nullptr;
  }
  return other != 0 ? cursors->cursorOther.get() : cursors->cursorShown.get();
}

// Border.
const uiBorderVtable_s* Border_GetVtable();  // native only: vtbl_Border, built on first use
int32_t Border__CreateInstance(uiXuiHandle object, void** out);
uiBorder_s* Border__Construct(uiBorder_s* self, uint32_t scene);
uint32_t Border__OnInit(uiBorder_s* self, void* initData);
void Border__OnDestroy(uiBorder_s* self);
uint32_t Border__OnTimelineEnd(uiBorder_s* self, const char16_t* name);
void Border__OnTick(uiBorder_s* self);
void Border__ShowBorder(uiBorder_s* self, uint32_t show);
void Border___MePlayAppearSwoopIn(uiBorder_s* self);
void Border___MePlayDisappearSwoopIn(uiBorder_s* self);
void Border___MePlayDisappearSwoopOut(uiBorder_s* self);
void Border___MePlayBorderAppear(uiBorder_s* self);
void Border___MePlayBorderDisappear(uiBorder_s* self);
void Border___MePlayLoadingLoop(uiBorder_s* self);
void Border___MePlayAppearSwoopOut(uiBorder_s* self);

// BootBorder.
int32_t BootBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t BootBorder__OnInit(uiBootBorder_s* self, void* initData);
void BootBorder__OnDestroy(uiBootBorder_s* self);
void BootBorder___MePlayLoadingLoop(uiBorder_s* self);
void BootBorder___MePlayDisappearSwoopOut(uiBorder_s* self);
uint32_t BootBorder___MeLoadingDone(uiBootBorder_s* self);

// BouncerBoard. BouncerBoardActive is the board on show (0x83DC35E4), for the icons' load callback (native only).
uiBouncerBoard_s*& BouncerBoardActive();
int32_t BouncerBoard__CreateInstance(uiXuiHandle object, void** out);
uiBuilderGridCursor_s* BouncerBoard__ConstructButtons(uiBuilderGridCursor_s* self, uiBouncerBoard_s* board);
uiBouncerBoard_s* BouncerBoard__scalar_deleting_dtor(uiBouncerBoard_s* self, uint32_t flags);
void BouncerBoard__meSetSpeciesShown(int32_t tag, uint32_t shown);
uint32_t BouncerBoard__OnInit(uiBouncerBoard_s* self);
void BouncerBoard__OnDestroy(uiBouncerBoard_s* self);
void BouncerBoard__OnTick(uiBouncerBoard_s* self, float step);
uint32_t BouncerBoard__OnPressing(uiBouncerBoard_s* self, uiXuiHandle object, uint32_t button, uint32_t user);
void BouncerBoard__meSetEnabled(uiBouncerBoard_s* self, uint32_t enable);
void BouncerBoard__meRefreshGrid(uiBouncerBoardGrid_s* grid);
void BouncerBoard__meRequestIcon(uiBouncerBoardGrid_s* grid, uiBouncerBoardGridEntry_s* entry, uint32_t wanted);
void BouncerBoard__meSlideList(uiBouncerBoardList_s* list, float step);
void BouncerBoard__GameMessageHandler(uiBouncerBoard_s* self, obj::objMsg_s* msg);
void BouncerBoard_meOpen(uiBouncerBoard_s* self, uint32_t second);
void BouncerBoard_meClose(uiBouncerBoard_s* self);
void BouncerBoardGrid_meConstruct(uiBouncerBoardGrid_s* self, uiBouncerBoard_s* board);
void BouncerBoardList_meConstruct(uiBouncerBoardList_s* self, uiBouncerBoard_s* board);

// A border of a class built on Border (the CreateInstance every such class has): the instance allocated cleared,
// Border's constructor run for the scene, then the class's table and the handle set. kXuiOk, or kXuiOutOfMemory. The
// class's own fields stay cleared unless `fill` sets them. Native only.
template <typename T, typename Fill>
int32_t BorderCreateInstance(uiXuiHandle object, void** out, uint32_t sceneId, const uiBorderVtable_s* vtable, Fill fill) {
  T* instance = AllocInstance<T>(out);
  if (instance == nullptr) {
    return kXuiOutOfMemory;
  }
  uiBorder_s* border = reinterpret_cast<uiBorder_s*>(instance);
  Border__Construct(border, sceneId);
  border->scene.scene.vtable = &vtable->scene;
  fill(instance);
  border->scene.scene.handle = object;
  *out = instance;
  return kXuiOk;
}

template <typename T>
int32_t BorderCreateInstance(uiXuiHandle object, void** out, uint32_t sceneId, const uiBorderVtable_s* vtable) {
  return BorderCreateInstance<T>(object, out, sceneId, vtable, [](T*) {});
}

}  // namespace detip::native::ui
