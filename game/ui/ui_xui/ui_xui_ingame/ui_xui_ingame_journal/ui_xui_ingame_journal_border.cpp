// ui_xui_ingame_journal_border, native: the journal's border scene, which pushes the journal scene and holds the scene's
// time still while it is open.

#include "core/native.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneBorder = 124;
constexpr int32_t kSceneStateJournal = 18;
constexpr uint32_t kActivityJournal = 8;
constexpr uint32_t kAbilityClose = 82;
constexpr uint32_t kAbilityOpen = 80;
constexpr float kNormalTime = 1.0f;  // 0x8215C734
constexpr const char* kAidJournalScene = "aid_script_pinata_game_journal";  // 0x8214A290

JournalBorder_s* BorderOf(uiBorder_s* border) {
  return reinterpret_cast<JournalBorder_s*>(border);
}

// The journal border's vtable (vtbl_JournalBorder, 0x821539E0): Border's (vtbl_Border, 0x8214FEE8) with its own init,
// destroy, appear swept in, loading finished and finished; every other slot is Border's, the timeline end (+112) among
// them, which is what plays the loading loop and so pushes the journal scene. The journal pages' own slots are not set
// here: the border is not a page.
const uiBorderVtable_s* JournalBorderGetFuncs() {
  static const uiBorderVtable_s* const table = [] {
    uiBorderVtable_s* funcs = New<uiBorderVtable_s>();
    *funcs = *Border_GetVtable();
    funcs->scene.onInit = +[](uiXuiScene_s* scene, void* init) { return JournalBorder__OnInit(reinterpret_cast<JournalBorder_s*>(scene), init); };
    funcs->scene.onDestroy = +[](uiXuiScene_s* scene) { JournalBorder__OnDestroy(reinterpret_cast<JournalBorder_s*>(scene)); };
    funcs->appearSweptIn = +[](uiBorder_s* border) { JournalBorder___MeAppearSweptIn(BorderOf(border)); };
    funcs->loadingFinished = Border___MePlayDisappearSwoopOut;
    funcs->finished = +[](uiBorder_s* border) { JournalBorder___MeFinished(BorderOf(border)); };
    return funcs;
  }();
  return table;
}

}  // namespace

// The open journal border (g_uiJournalBorderInst, 0x83DC360C): set by its init, cleared by its destroy, null when none
// is open.
JournalBorder_s** uiGetOpenJournalBorder() {
  static JournalBorder_s* open = nullptr;
  return &open;
}

// JournalBorder::CreateInstance(handle, out): a new journal border (scene 124), not exiting. S_OK, or E_OUTOFMEMORY.
int32_t JournalBorder__CreateInstance(uiXuiHandle object, void** out) {
  JournalBorder_s* border = NewSceneInstance<JournalBorder_s>(out);
  if (border == nullptr) {
    return kXuiOutOfMemory;
  }
  Border__Construct(&border->border, kSceneBorder);
  border->exiting = 0;
  border->border.scene.scene.vtable = &JournalBorderGetFuncs()->scene;
  return BindSceneInstance(&border->border.scene, object, out);
}
DETIP_NATIVE(sub_82605F10, JournalBorder__CreateInstance);

// JournalBorder::OnInit(this, initData): the border set up, the time scale to give back at 1, itself the open journal
// border, the close and open abilities taken away and the player's activity set to the journal. Returns 1.
uint32_t JournalBorder__OnInit(JournalBorder_s* self, void* initData) {
  Border__OnInit(&self->border, initData);
  self->oldTimeScale = kNormalTime;
  *uiGetOpenJournalBorder() = self;
  XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, kAbilityClose, 0);
  XuiClass_Scene_Pinata__ModifyAbility(&self->border.scene, kAbilityOpen, 0);
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityJournal, 1);
  return 1;
}
DETIP_NATIVE(sub_82605F88, JournalBorder__OnInit);

// JournalBorder::OnDestroy(this): the journal activity ended, the border torn down, no journal border open any more.
void JournalBorder__OnDestroy(JournalBorder_s* self) {
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityJournal, 0);
  Border__OnDestroy(&self->border);
  *uiGetOpenJournalBorder() = nullptr;
}
DETIP_NATIVE(sub_82605FF8, JournalBorder__OnDestroy);

// JournalBorder::_MeAppearSweptIn(this): coming in, the scene's time scale is kept and set to 1 and the journal scene
// pushed with the loading loop playing; going out, the time scale given back, the journal killed and the swoop out
// played, and the second auto save forced once the first is done.
void JournalBorder___MeAppearSweptIn(JournalBorder_s* self) {
  app::appScene_s* scene = self->border.scene.scene.system->scene;
  if (self->exiting != 0) {
    scene->timer.scale = self->oldTimeScale;
    _uiSystemPinataKillJournal(self->border.scene.scene.system->scene);
    Border___MePlayDisappearSwoopOut(&self->border);
    scene::scenePinataSavingForceSecondAutoSave();
    return;
  }
  scene::sceneTimerWorkspace_s* timer = &scene->timer;
  self->oldTimeScale = timer->scale;
  timer->scale = kNormalTime;
  app::appScenePush(self->border.scene.scene.system->scene, kAidJournalScene, kSceneStateJournal, 1, 0, 1, 0);
  Border___MePlayLoadingLoop(&self->border);
}
DETIP_NATIVE(sub_82606040, JournalBorder___MeAppearSweptIn);

// JournalBorder::_MeFinished(this): an exiting border closes.
void JournalBorder___MeFinished(JournalBorder_s* self) {
  if (self->exiting == 0) {
    return;
  }
  XuiClass_Scene__Close(&self->border.scene.scene);
}
DETIP_NATIVE(sub_82606118, JournalBorder___MeFinished);

// JournalBorder::CloseOpenJournal() (name proposed): with a journal border open, the journal scene's journal closed and
// killed, the app scene workspace told, and the border closed at once (its vtable's +136, from no handle).
void JournalBorder__CloseOpenJournal() {
  if (*uiGetOpenJournalBorder() == nullptr) {
    return;
  }
  app::appScene_s* journalScene = app::appSceneGetSceneInState(kSceneStateJournal);
  uiSystemPinataCloseJournal(journalScene, 1, 0);
  _uiSystemPinataKillJournal(journalScene);
  JournalBorder_s* border = *uiGetOpenJournalBorder();
  app::appSceneWorkspaceStopGardenTick();
  uiXuiScene_s* scene = &border->border.scene.scene;
  scene->vtable->closeImmediately(scene, 0);
}
DETIP_NATIVE(sub_82606130, JournalBorder__CloseOpenJournal);

}  // namespace detip::native::ui
