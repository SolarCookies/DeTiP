#pragma once

// ui_xui_ingame (journal, alerts, history, experience bar and speech bubble), native: what the scene classes of this
// group call that has no native version yet. Declared only, with the guest symbol each stands for; they get their
// definitions when their modules go native. The XUI calls themselves come from ui_xui_pending.h and the scene base
// (XuiClass_Scene, XuiClass_Scene_Pinata, the xui system) from ui_xui_types.h, the UI classes group's headers; the
// base class functions that group has not made native yet are declared here with its structures.
//
// A few declarations are not guest functions but fields the original reads inline from structures with no native
// layout yet (the ui state words, the players the ui talks to). They are accessors, with the address or offset the
// original reads.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/app/app_access.h"
#include "game/obj/obj_types.h"
#include "game/app/app_scene.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/garden/garden.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::cursor {
struct cursorInst_s;
struct cursorMain_s;
}  // namespace detip::native::cursor

namespace detip::native::player {
struct playerInst_s;
struct playerAlerts_s;
}  // namespace detip::native::player

namespace detip::native::ui {

struct uiLocTextArgList_s;     // the arguments a localised text is filled with
struct uiGameAlertSaved_s;     // a saved alert (stage 1 game/ui, uiGameAlertSavedInit), 584 guest bytes kept in saves

// XuiShared::XuiClassDestroyInstance(instance) (sub_825E8C68): the DestroyInstance of every class here, which deletes
// the instance through its deleting destructor. (As in ui_xui_ingame_avatar_xui_pending.h.)
int32_t XuiShared_XuiClassDestroyInstance(void* instance);

// The C++ instance of a handle as one of the classes (the X__GetObjectFromHandle getters: the class looked up by name
// once, then XuiObjectFromHandle). Null when the handle is not of the class.
// IngameAlert__GetObjectFromHandle (sub_82523C98, stage 1 game/ui/ui_game/ui_game_alert.cpp).
struct IngameAlert_s;
IngameAlert_s* IngameAlert__GetObjectFromHandle(uiXuiHandle handle);
// IngameAlertsBar__GetObjectFromHandle (sub_825B37D0, stage 1 ui_game).
struct IngameAlertsBar_s;
IngameAlertsBar_s* IngameAlertsBar__GetObjectFromHandle(uiXuiHandle handle);
// CreditsBorder::_MeEnsureCreditsBorder (sub_823BC298): the scene object of a handle (native in
// entity_scenecontrol_pinata_credits.cpp with a void* signature; the subject line's here).
struct IngameAlertSubjectLine_s;
IngameAlertSubjectLine_s* uiXuiGetSubjectLine(uiXuiHandle handle);

// ---------------------------------------------------------------------------------------------------------------------
// The XUI system (stage 1 ui_xui_system.cpp, the UI classes group's).

// XuiHandleManager_c_GetObj(manager, id) (sub_82297CC8): the element of a scene id, 0 for none. (As in
// ui_xui_ingame_avatar_xui_pending.h.)
uiXuiHandle uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t id);
// XuiSystem_c::GetInstance(manager, id) (sub_82297D28): the scene an id stands for.
uiXuiScene_s* uiXuiSystemGetInstance(uiXuiHandleManager_s* manager, uint32_t handle);

// XuiSystem_c::OpenScene(system, id, data, user, owner, a, b, c, d, e, f) (sub_82299FF8) and XuiSystem_c::CreateScene
// (system, id, created, init, a, b) (sub_82299D58). (As in entity_scenecontrol_misc_pending.h.)
uint32_t uiXuiSystemOpenScene(uiXuiSystem_s* system, uint32_t id, const void* data, uint32_t user, void* owner, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f);
uint32_t uiXuiSystemCreateScene(uiXuiSystem_s* system, uint32_t id, uint32_t* created, const uiXuiSceneCreateInit_s* init, uint32_t a, uint32_t b);
// XuiSystem_c::meGetSceneWorkspace(system, a) (sub_8229A530): the app scene the ui system plays its sounds in.
app::appScene_s* uiXuiSystemGetSceneWorkspace(uiXuiSystem_s* system, uint32_t a);

// The pip scene's init data (scene 114, stage 1 ui_xui_ingame_pip.cpp, the ingame group's; 212 bytes on the guest), as
// IngameAlert::_MeShowPip fills it: the two callbacks told when the pip is done (each with its context, the pip's
// result and its value) and what the pip shows. The same layout as the pip's own uiGamePipInit_s (ui_game_types.h).
using uiPipFinishedFunc3 = void (*)(void* context, uint32_t result, uint32_t value);
struct uiPipInit_s {
  Fn<uiPipFinishedFunc3> finished;        // +0x00
  Ptr<void> id;                           // +0x04 the alert's id, the first callback's context
  Fn<uiPipFinishedFunc3> returnCallback;  // +0x08 the return to the main garden's callback
  Ptr<void> returnAlert;                  // +0x0C its context
  Ptr<const uint8_t> pipAid;              // +0x10 the pip asset's aid
  Ptr<uiLocTextArgList_s> args;           // +0x14
  char cue[128];                          // +0x18 the speech cue's name
  uint32_t cancelOpen;                    // +0x98
  uint32_t keepOpen;                      // +0x9C
  uint32_t slot;                          // +0xA0
  uint32_t character;                     // +0xA4
  uint32_t unknown_A8;
  uint32_t unknown_AC;
  uint32_t c;                             // +0xB0
  uint32_t e;                             // +0xB4
  uint32_t lines;                         // +0xB8
  uint32_t f;                             // +0xBC
  Ptr<void> owner;                        // +0xC0 the alert leaves it unset (stack garbage on the guest, null here)
  uint32_t unknown_C4;
  uint32_t d;                             // +0xC8
  uint32_t g;                             // +0xCC
  uint32_t cutscene;                      // +0xD0 0: not a cutscene pip
};

// The remote camera scene's init data (scene 32, stage 1 ui_xui_ingame_remotecamera.cpp, the ingame group's), as an
// alert fills it: the callback told when the camera is done (the alert and the reason), whether it may leave early,
// whether it closes on its own, the object it looks at and two words the classes set.
using uiRemoteCameraFinishedFunc = void (*)(IngameAlert_s* alert, uint32_t reason);
struct uiRemoteCameraInit_s {
  Fn<uiRemoteCameraFinishedFunc> finished;  // +0x00
  Ptr<IngameAlert_s> alert;                 // +0x04
  uint32_t unknown_08;
  uint32_t unknown_0C;
  uint32_t canLeave;                        // +0x10
  uint32_t closes;                          // +0x14
  Ptr<void> target;                         // +0x18
  uint32_t unknown_1C;
};

// ---------------------------------------------------------------------------------------------------------------------
// The ui system and the ui game (stage 1 ui_system, ui_game).

// The XUI system (MeUiSystemInst +40) and the signed in user every opener passes (+44). (As in asset_pending.h and
// entity_avatar_pinata_bag_pending.h.)
uiXuiSystem_s* uiSystemInstGetXuiSystem();
uint32_t uiSystemInstGetUserIndex();

// uiGameIsAlertBlocked() (sub_825B0528), uiGameCanShowAlerts() (sub_825B03C8).
int32_t uiGameIsAlertBlocked();
uint32_t uiGameCanShowAlerts();
// uiGameCanDoTakeForScene0(scene) (sub_825AEEB8) and uiGameCanDoReleaseForScene0(scene) (sub_825AEF18).
void uiGameCanDoTakeForScene0(app::appScene_s* scene);
void uiGameCanDoReleaseForScene0(app::appScene_s* scene);
// uiGameAlertSavedInit(kind) (sub_825AD4B0): a saved alert of the kind, glMemAlloc'd. (As in
// support_pinata_crate_pending.h.)
uiGameAlertSaved_s* uiGameAlertSavedInit(uint32_t kind);

// The localised text calls (stage 1 game/ui/ui_loctext): uiLocTextArgListInit() (sub_825B4F30),
// uiLocTextArgListRelease(list) (sub_825B4F78), uiLocTextArgListAddTextArg(list, text, size) (sub_825B5128),
// uiLocTextArgListCopy(list, source) (sub_825B5050), uiLocTextGetText(aid, group, name) (sub_8228D9B8) and
// uiLocTextPinataGetParsedText(aid, label, tag, args) (sub_825B5310). (The first three as in bif_pending.h, the last
// two as in entity_scenecontrol_pinata_frontend_pending.h.)
uiLocTextArgList_s* uiLocTextArgListInit();
void uiLocTextArgListRelease(uiLocTextArgList_s* list);
uint32_t uiLocTextArgListAddTextArg(uiLocTextArgList_s* list, const char16_t* text, uint32_t length);
void uiLocTextArgListCopy(uiLocTextArgList_s* list, const uiLocTextArgList_s* source);
const char16_t* uiLocTextGetText(const char* aid, const char* group, const char* name);
const char16_t* uiLocTextPinataGetParsedText(const char* aid, const char* label, const char* tag, uiLocTextArgList_s* args);

// uiSystemPinataTrackGuideAlert(id, show, a) (sub_825B66B8) and uiSystemPinataRefreshGuideText() (sub_825B6758).
void uiSystemPinataTrackGuideAlert(uint32_t id, uint32_t show, uint32_t a);
void uiSystemPinataRefreshGuideText();
// The guide's alert ids (a dsList2_s of words at 0x82BA1648). Read inline.
ds::dsList2_s* uiSystemPinataGetGuideAlerts();

// The ui states (MeUiSystemInst + 20264 at 0x83DC23E8, 248 bytes each, the current one's index at +496): a word of
// the current state at `offset`. Read inline.
int32_t uiStateGetWord(uint32_t offset);

// The player the ui talks to: the couch player (0x83DBED4C +24) when either of +48 and +52 is set and there is one,
// else the local player (+4). Read inline.
player::playerInst_s* uiGetUiPlayer();

// The subject line's delays (0x83D1F944, +4 its delay). Read inline.
const float* uiGetSubjectLineDelays();

}  // namespace detip::native::ui

namespace detip::native::player {

// playerInstGetAlerts(player) and playerAlertsAddAlert(alerts, alert) (sub_8252AAB8), native in player_access.h and
// player.h; declared again here with their exact signatures because player_types.h clashes with the journal's
// headers (both define playerConversations_s and playerConversationsItem_s).
playerAlerts_s* playerInstGetAlerts(playerInst_s* player);
void playerAlertsAddAlert(playerAlerts_s* alerts, const ui::uiGameAlertSaved_s* alert);

}  // namespace detip::native::player

namespace detip::native::cursor {

// The end of a hijack once the last one goes (stage 1 ui_xui_support_cursorhold.h GiveBack, the cursor's own code
// inlined). (As in entity_scenecontrol_pinata_mate_pending.h.)
void cursorInstUnhijackInlined(cursorInst_s* cursor);
// cursorMainGetWorkspace(scene) (sub_821F6840).
cursorMain_s* cursorMainGetWorkspace(app::appScene_s* scene);
// The avatar the cursor's target (+220) talks to (its +12) and the target mode word (+136 of the cursor's +212 block).
// Read and written inline.
avatar::avatarInst_s* cursorInstGetTalker(const cursorInst_s* cursor);
void cursorInstSetControlMode(cursorInst_s* cursor, uint32_t mode);

}  // namespace detip::native::cursor

namespace detip::native::app {

// DeltaTick: the frame's step in seconds, the float at +20 of the block at 0x83D30240. (As in actor_pending.h.)
float appGetDeltaTick();

}  // namespace detip::native::app

namespace detip::native::audio {

// audioCueIdGetToken(name) (sub_821D9CD8), native in audio.h, which can not be included beside the fwaudio headers the
// group's other includes bring in. Its exact signature.
uint32_t audioCueIdGetToken(const char* cueId);

}  // namespace detip::native::audio

namespace detip::native::game {

// gameAssetRefGetAid(label, aid) (sub_822215D8). (As in asset_pending.h.)
int32_t gameAssetRefGetAid(const char* label, uint8_t* aid);

}  // namespace detip::native::game

namespace detip::native::libcmt {

// The guest CRT's own string calls. (As in asset_pending.h and entity_avatar_pinata_crate_pending.h.)
int32_t strncpy_s(char* dst, uint32_t size, const char* src, uint32_t count);
int32_t wcsncpy_s(char16_t* dst, uint32_t size, const char16_t* src, uint32_t count);
int32_t sprintf_s(char* buffer, uint32_t size, const char* format, ...);
// wcsicoll(a, b) (sub_82AE5800). (As in entity_scenecontrol_pinata_frontend_pending.h.)
int32_t wcsicoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt
