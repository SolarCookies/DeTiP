// game_event, native: the popup scene and button bar the game events open around a character's lines.
// (stage 1 game/game_event.cpp; natively in the game_event folder, as a file directly in game would find
// game/ml before ml in its includes.)

#include "game/game_event/game_event.h"

#include "core/native.h"

// ui_xui_ingame_pip_types.h names render::renderBuffer_s without declaring it.
namespace detip::native::render {
struct renderBuffer_s;
}  // namespace detip::native::render

#include "game/game_event/game_event_send.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_pending.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::game {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;
constexpr uint32_t kPopupSceneId = 125;
constexpr uint32_t kAnyUser = 255;
constexpr uint32_t kCharacterPopup = 1;  // the character line table's character of the button bars

// Where the popup scene sits (82161CD0, 82161400, 8215C724).
constexpr float kPopupX = 958.5f;
constexpr float kPopupY = 19.0f;
constexpr float kPopupZ = 0.0f;

}  // namespace

// gameEventCreateButtonsAndPopup(scene, buttons, owner, textId, callback, context): opens what is not open yet (a
// handle of -1): the popup scene at its place on screen, and the button bar of textId's line of character 1 (a pip
// kept open that keeps its actions). The guest returns nothing; 0 here.
uint32_t gameEventCreateButtonsAndPopup(uint32_t* scene, uint32_t* buttons, void* owner, uint32_t textId, gameEventPopupFunc callback, void* context) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (scene != nullptr && *scene == kNoHandle) {
    *scene = ui::uiXuiSystemOpenScene(system, kPopupSceneId, nullptr, kAnyUser, owner, 0u, kNoHandle, 0u, 0u, 0u, 0u);
    ui::uiXuiScene_s* instance = ui::XuiSystem_c__GetInstance(system->handleManager, *scene);
    const ml::mlVec position = {kPopupX, kPopupY, kPopupZ};
    ui::uiXuiElementSetPosition(instance->handle, &position);
  }
  if (buttons != nullptr && *buttons == kNoHandle) {
    // The pip calls its callback with the result and its value too; a popup callback reads only the context.
    const auto finished = reinterpret_cast<gameEventPipFunc>(reinterpret_cast<void (*)()>(callback));
    *buttons = gameEventSendCharacterFromTableEx(kCharacterPopup, textId, kNoHandle, nullptr, owner, nullptr, finished, context, nullptr, 0, 0, 1, 1, kNoHandle, 0, kNoHandle);
  }
  return 0;
}
DETIP_NATIVE(sub_824CC290, gameEventCreateButtonsAndPopup);

// gameEventDestroyButtonsAndPopup(scene, buttons, a): closes and destroys the popup scene and lets the button bar go
// (its finished callbacks cleared first, so nothing is told), each handle left at -1. The third word is not read.
void gameEventDestroyButtonsAndPopup(uint32_t* scene, uint32_t* buttons, [[maybe_unused]] uint32_t unused) {
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  if (scene != nullptr && *scene != kNoHandle) {
    ui::uiXuiScene_s* instance = ui::XuiSystem_c__GetInstance(system->handleManager, *scene);
    if (instance != nullptr) {
      ui::XuiClass_Scene___MeCloseFromHandle(instance);
      const ui::uiXuiHandle object = ui::uiXuiHandleManagerGetObj(instance->system->handleManager, instance->id);
      if (object != 0) {
        ui::uiXuiSceneInterruptTransitions(object);
        ui::uiXuiDestroyObject(object);
      }
    }
    *scene = kNoHandle;
  }
  if (buttons != nullptr && *buttons != kNoHandle) {
    const ui::uiXuiHandle handle = ui::uiXuiHandleManagerGetObj(system->handleManager, *buttons);
    if (ui::uiXuiHandleIsValid(handle) != 0) {
      ui::uiXuiPip_s* pip = ui::Pip__GetObjectFromHandle(handle);
      pip->finished = nullptr;
      pip->finishedContext = nullptr;
      pip->finished2 = nullptr;
      pip->finished2Context = nullptr;
      ui::uiXuiScene_s* pipScene = &pip->scene.scene;
      pipScene->vtable->closeImmediately(pipScene, 0u);
    }
    *buttons = kNoHandle;
  }
}
DETIP_NATIVE(sub_824CC3B8, gameEventDestroyButtonsAndPopup);

}  // namespace detip::native::game
