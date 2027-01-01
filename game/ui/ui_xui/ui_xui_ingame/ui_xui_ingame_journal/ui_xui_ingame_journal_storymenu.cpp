// ui_xui_ingame_journal_storymenu, native: the XUI message helpers the journal's lists inline, the ui system's guide
// tune and guide text scene, and the hyper list's message map, all linked beside the journal's story menu.

#include <cstring>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kXmGetTopItem = 2010;
constexpr uint32_t kXmSetTopItem = 2011;
constexpr int32_t kSceneStateGarden = 2;
constexpr uint32_t kSceneGuideText = 7;
constexpr uint32_t kNoScene = 0xFFFFFFFFu;
constexpr uint32_t kCueSize = 128;
constexpr float kShortDownVolume = 1.0f;  // 0x8215C734

// The scene of an id of the xui system.
uiXuiHandle SceneObject(uint32_t id) {
  return uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, id);
}

// The scene id on top of the ui system's scene list (the list at +48 of its state block, which stage 1 reads as the
// focus list).
uint32_t TopSceneId() {
  const ds::dsList2_s* list = uiSystemPinataGetGuideAlerts();
  return *reinterpret_cast<const uint32_t*>(list->top.get() - list->blockSize);
}

}  // namespace

// XuiMessageSetCurSel(msg, data, item): a set current selection message whose data (a word) holds the item.
void XuiMessageSetCurSel(uiXuiMessage_s* msg, int32_t* data, int32_t selection) {
  uiXuiMessageInit(msg, kXmSetCurSel);
  uiXuiMessageExtra(msg, data, sizeof(*data));
  *data = selection;
}
DETIP_NATIVE(sub_8228EC48, XuiMessageSetCurSel);

// XuiMessageSetTopItem(msg, data, item): a set top item message whose data (a word) holds the item.
void XuiMessageSetTopItem(uiXuiMessage_s* msg, int32_t* data, int32_t item) {
  uiXuiMessageInit(msg, kXmSetTopItem);
  uiXuiMessageExtra(msg, data, sizeof(*data));
  *data = item;
}
DETIP_NATIVE(sub_825C77B0, XuiMessageSetTopItem);

// XuiMessageGetTopItem(msg, data): a get top item message answering into data (a word).
void XuiMessageGetTopItem(uiXuiMessage_s* msg, int32_t* data) {
  uiXuiMessageInit(msg, kXmGetTopItem);
  uiXuiMessageExtra(msg, data, sizeof(*data));
}
DETIP_NATIVE(sub_8260CBA8, XuiMessageGetTopItem);

// uiSystemPinataReleaseGuideSfx() (name proposed): the guide text's pending sound released when its scene still has it
// playing or pending, and forgotten.
void uiSystemPinataReleaseGuideSfx() {
  uiSystemPinataGuideSfx_s** slot = uiSystemPinataGetGuideSfx();
  uiSystemPinataGuideSfx_s* guide = *slot;
  if (guide == nullptr) {
    return;
  }
  app::appScene_s* scene = uiSystemPinataGuideSfxGetScene(guide);
  if (scene != nullptr && scene::sceneSfxUnitIsActiveOrPending(&scene->sfx, uiSystemPinataGuideSfxGetUnit(guide)) != 0) {
    uiSystemPinataGuideSfx_s* again = *slot;
    scene::sceneSfxUnitRelease(&uiSystemPinataGuideSfxGetScene(again)->sfx, uiSystemPinataGuideSfxGetUnit(again));
  }
  *slot = nullptr;
}
DETIP_NATIVE(sub_825B6B38, uiSystemPinataReleaseGuideSfx);

// uiSystemPinataStartGuideTune(on) (name proposed): unless the top scene already has it (and on is asked), the guide
// tune plays in the garden scene with its on or off cue and the top scene is told (its vtable's +144) and remembered;
// then the fade starts.
void uiSystemPinataStartGuideTune(int32_t on) {
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateGarden);
  if (scene == nullptr) {
    return;
  }
  const uint32_t top = TopSceneId();
  if (!(top == *uiSystemPinataGetTuneScene() && on != 0)) {
    scene::sceneSfxWorkspace_s* units = &scene->sfx;
    uiSystemPinataReleaseGuideSfx();
    const char* cue = uiSystemPinataGetTuneCue(on != 0 ? 1 : 0);
    scene::sceneSfxUnitRequestPlay(units, uiSystemPinataGetTuneUnit(), 0, nullptr, cue, 0, nullptr, uiSystemPinataGetTuneVolume());
    uiXuiScenePinata_s* object = static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(SceneObject(top)));
    object->scene.vtable->slot90(&object->scene);
    *uiSystemPinataGetTuneScene() = top;
  }
  *uiSystemPinataGetTuneFade() = uiSystemPinataGetTuneFadeStart();
}
DETIP_NATIVE(sub_825B6BB0, uiSystemPinataStartGuideTune);

// uiSystemPinataStopGuideTune() (name proposed): a playing guide tune released in the garden scene, the scene it played
// for told (its vtable's +148) and forgotten.
void uiSystemPinataStopGuideTune() {
  if (*uiSystemPinataGetTuneScene() == kNoScene) {
    return;
  }
  app::appScene_s* scene = app::appSceneGetSceneInState(kSceneStateGarden);
  if (scene == nullptr) {
    return;
  }
  scene::sceneSfxWorkspace_s* units = &scene->sfx;
  if (scene::sceneSfxUnitIsActiveOrPending(units, uiSystemPinataGetTuneUnit()) != 0) {
    scene::sceneSfxUnitRelease(units, uiSystemPinataGetTuneUnit());
  }
  const uiXuiHandle handleObject = SceneObject(*uiSystemPinataGetTuneScene());
  if (handleObject != 0) {
    uiXuiScenePinata_s* object = static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(handleObject));
    object->scene.vtable->slot94(&object->scene);
  }
  *uiSystemPinataGetTuneScene() = kNoScene;
}
DETIP_NATIVE(sub_825B6CA8, uiSystemPinataStopGuideTune);

// uiSystemPinataOpenGuideTextScene() (name proposed): the guide text scene (scene 7) opened over the ingame alls object.
void uiSystemPinataOpenGuideTextScene() {
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  const uint32_t user = uiSystemInstGetUserIndex();
  void* alls = uiGameGetIngameAllsObj();
  const uint32_t scene = uiXuiSystemOpenScene(system, kSceneGuideText, nullptr, user, alls, 0, 0xFFFFFFFFu, 0, 0, 0, 0);
  uiSystemPinataGuideText_s* guideText = uiSystemPinataGetGuideText();
  guideText->scene = scene;
  guideText->b = 0xFFFFFFFFu;
  guideText->a = nullptr;
}
DETIP_NATIVE(sub_825B6D80, uiSystemPinataOpenGuideTextScene);

// uiSystemPinataPlayShortDownSfx(scene) (name proposed): the short down menu sound played once in the scene, when there
// is one. The cue's name is built in a 128 byte buffer first.
void uiSystemPinataPlayShortDownSfx(app::appScene_s* scene) {
  constexpr char kCueShortDown[] = "XACT_CUE_MENUTOOLS_SHORTDOWN";  // 0x8214A310
  char cue[kCueSize];
  std::memcpy(cue, kCueShortDown, sizeof(kCueShortDown));
  std::memset(cue + sizeof(kCueShortDown), 0, kCueSize - sizeof(kCueShortDown));
  if (scene == nullptr) {
    return;
  }
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kShortDownVolume);
}
DETIP_NATIVE(sub_825B6DF8, uiSystemPinataPlayShortDownSfx);

// uiSystemPinataGetGuideTextScene(): the GuideText object of the open guide text scene, null when none is open.
void* uiSystemPinataGetGuideTextScene() {
  const uint32_t id = uiSystemPinataGetGuideText()->scene;
  if (id == kNoScene) {
    return nullptr;
  }
  const uiXuiHandle object = SceneObject(id);
  if (object == 0) {
    return nullptr;
  }
  return JournalObjectOf<void>(object);
}
DETIP_NATIVE(sub_825B6E78, uiSystemPinataGetGuideTextScene);

// XuiClassPinataHyperList_c::DispatchMessageMap(this, msg): a get item count for all items answers with the list's
// item count and is handled; everything else goes to XuiClassList_c.
int32_t XuiClassPinataHyperList_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmGetItemCountAll) {
    int32_t* data = static_cast<int32_t*>(msg->data.get());
    if (data[0] == 0) {
      data[1] = static_cast<int32_t>(static_cast<uiXuiList_s*>(self)->items->listSize);
      msg->handled = 1;
      return 0;
    }
  }
  return XuiClassList_c__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825B6F28, XuiClassPinataHyperList_c__DispatchMessageMap);

}  // namespace detip::native::ui
