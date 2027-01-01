// ui_xui_ingame_live_datatransfer, native: the data transfer scenes shown while a live session moves data, the long one
// cycling loading tips, and the co-op hud's message box (CoOpHud::_MeShowMessage), which stage 1 links here.

#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_coop/ui_xui_ingame_live_coop_hud_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_datatransfer.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_live/ui_xui_ingame_live_datatransfer_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_saving_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneDataTransfer = 143;
constexpr uint32_t kSceneDataTransferLong = 144;

constexpr uint32_t kNoInputOwner = 0xFFFFFFFFu;

uiXuiClassStatics_s g_dataTransferClass;      // 0x83D21538, 0x83D21534
uiXuiClassStatics_s g_dataTransferLongClass;  // 0x83D21530, 0x83D2152C

// The two tables: the pinata scene's with DataTransfer's OnInit and OnDestroy, and the long one's with its own OnInit
// and OnDraw (the render slot) and DataTransfer's OnDestroy.
const uiXuiSceneFuncs_s* DataTransferVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return DataTransfer__OnInit(SceneAs<uiXuiScenePinata_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { DataTransfer__OnDestroy(SceneAs<uiXuiScenePinata_s>(scene)); };
  });
}

const uiXuiSceneFuncs_s* DataTransferLongVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return DataTransferLong__OnInit(SceneAs<uiDataTransferLong_s>(scene)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { DataTransfer__OnDestroy(SceneAs<uiXuiScenePinata_s>(scene)); };
    table.onRender = +[](uiXuiScene_s* scene) { DataTransferLong__OnDraw(SceneAs<uiDataTransferLong_s>(scene)); };
  });
}

// The xui system's input owner (its +92, unknown_5C in ui_xui_types.h): the handle manager id of the scene holding its
// input, -1 for none.
void SetInputOwner(uiXuiScene_s* scene, uint32_t owner) {
  scene->system->unknown_5C = owner;
}

}  // namespace

// DataTransfer::CreateInstance(handle, out): a new data transfer scene (scene 143, a plain pinata scene). kXuiOk, or
// kXuiOutOfMemory.
int32_t DataTransfer__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiXuiScenePinata_s>(object, out, kSceneDataTransfer, DataTransferVtable());
}
DETIP_NATIVE(sub_8261D790, DataTransfer__CreateInstance);

// DataTransferLong::CreateInstance(handle, out): a new long data transfer scene (scene 144), no tip shown yet. kXuiOk,
// or kXuiOutOfMemory.
int32_t DataTransferLong__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiDataTransferLong_s>(object, out, kSceneDataTransferLong, DataTransferLongVtable(), [](uiDataTransferLong_s* scene) {
    scene->tipsText = 0;
    scene->tipIndex = 0xFFFFFFFFu;
  });
}
DETIP_NATIVE(sub_8261D808, DataTransferLong__CreateInstance);

// DataTransfer::OnInit(this): the scene takes the xui system's input. Returns 1.
uint32_t DataTransfer__OnInit(uiXuiScenePinata_s* self) {
  SetInputOwner(&self->scene, self->scene.id);
  return 1;
}
DETIP_NATIVE(sub_8261D888, DataTransfer__OnInit);

// DataTransfer::OnDestroy(this): the xui system's input given back.
void DataTransfer__OnDestroy(uiXuiScenePinata_s* self) {
  SetInputOwner(&self->scene, kNoInputOwner);
}
DETIP_NATIVE(sub_8261D8A0, DataTransfer__OnDestroy);

// DataTransferLong::OnInit(this): the scene takes the xui system's input, the tips go to the text element of the
// language's alignment (the other one hidden), six random tips are picked and the first shown, and one more loading
// screen is counted. Returns 1.
uint32_t DataTransferLong__OnInit(uiDataTransferLong_s* self) {
  uiXuiScene_s* scene = &self->scene.scene;
  uiXuiHandle hidden = 0;
  SetInputOwner(scene, scene->id);
  const int32_t language = loc::locGetLanguage();
  const char16_t* other = u"tips_text_left_aligned";
  if (language < 8 || language > 11) {
    uiXuiElementGetChildById(scene->handle, u"tips_text", &self->tipsText);
  } else {
    uiXuiElementGetChildById(scene->handle, u"tips_text_left_aligned", &self->tipsText);
    other = u"tips_text";
  }
  uiXuiElementGetChildById(scene->handle, other, &hidden);
  XuiElementSetShow(hidden, 0);
  for (char16_t* tip : self->tips) {
    LoadingBorder_MeGetRandomTipText(tip, kDataTransferTipChars);
  }
  self->tipIndex = 0;
  DataTransferLong__MeShowNextTip(self);
  uint32_t* screens = LoadingBorderGetScreenCount();
  ++*screens;
  return 1;
}
DETIP_NATIVE(sub_8261D8B0, DataTransferLong__OnInit);

// DataTransferLong::OnDraw(this): the tip's timer runs on by the frame's seconds (the xui system's +112); once it
// reaches the loading border's tip time the next tip shows (a NaN shows it too).
void DataTransferLong__OnDraw(uiDataTransferLong_s* self) {
  self->tipTimer += self->scene.scene.system->frameSeconds;
  if (LoadingBorderGetTipSeconds() > self->tipTimer) {
    return;
  }
  DataTransferLong__MeShowNextTip(self);
}
DETIP_NATIVE(sub_8261D990, DataTransferLong__OnDraw);

// DataTransferLong::_MeShowNextTip(this) (name proposed): the current tip shown, the next one chosen, its timer reset.
// Returns the next tip's index.
uint32_t DataTransferLong__MeShowNextTip(uiDataTransferLong_s* self) {
  uiSetText(self->scene.scene.handle, self->tips[self->tipIndex]);
  const uint32_t next = (self->tipIndex + 1u) % kDataTransferTips;
  self->tipTimer = 0.0f;
  self->tipIndex = next;
  return next;
}
DETIP_NATIVE(sub_8261D9C0, DataTransferLong__MeShowNextTip);

// uiXuiIngameDataTransferRegisterClasses(): DataTransfer and DataTransferLong registered as XuiScene classes.
void uiXuiIngameDataTransferRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"DataTransfer", u"XuiScene", DataTransfer__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_dataTransferClass},
      {u"DataTransferLong", u"XuiScene", DataTransferLong__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_dataTransferLongClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_8261DA38, uiXuiIngameDataTransferRegisterClasses);

namespace {

constexpr uint32_t kCharacterTable = 1831;
constexpr uint32_t kLineKick = 133;
constexpr uint32_t kLinePermissions = 123;
constexpr uint32_t kLinePurchase = 88;
constexpr uint32_t kNone = 0xFFFFFFFFu;

// The answers the pip gives the player module: (context, result, value). The kick and permission handlers read the
// value (their third word), the purchase handler the result (its second); their first word is the context, null here.
void OnKickAnswered(void*, uint32_t result, uint32_t value) {
  player::playerInstHandleKickPipResult(0, result, value);
}

void OnPermissionAnswered(void*, uint32_t result, uint32_t value) {
  player::playerInstHandlePermissionPipResult(0, result, value);
}

void OnPurchaseAnswered(void*, uint32_t result, uint32_t) {
  player::playerInstHandlePurchasePipResult(0, result);
}

}  // namespace

// CoOpHud::_MeShowMessage(this, kind): for an enabled hud, the character message about the selected gamer tag's player
// (its gamer tag as the text argument, its key kept for the pip's answer): kind 0 asks to kick the player (line 133),
// 1 asks for its permissions (line 123), 2 a purchase (line 88, the price and the pending gift cleared); any other kind
// sends line 0 without an answer callback. The message is kept at +576. (Stage 1 answers what it leaves in r3, which
// no caller reads.)
void CoOpHud__MeShowMessage(uiCoOpHud_s* self, uint32_t kind) {
  if (self->disabled != 0) {
    return;
  }
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  const int8_t key = self->tagKeys[self->cursor.index];
  // The current session's members (g_liveSessions +20, its members from +176, 68 bytes each). Retail quirk: without a
  // session or a connection the original reads the gamer tag near guest address 0; natively it is empty.
  const char16_t* gamerTag = u"";
  live::liveSessionInst_s* session = live::liveSessionsGetByKey(0);
  if (session != nullptr) {
    const live::liveConnection_s* connection = live::liveSessionGroupGetConnection(live::liveSessionInstGetMembers(session), key);
    if (connection != nullptr) {
      gamerTag = live::liveConnectionGetGamerTag(connection);
    }
  }
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%s", gamerTag);
  const int32_t length = xapi::lstrlenW(text);
  uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(length + 1));
  *player::playerGetPromptPlayerKey() = static_cast<uint8_t>(key);
  uint32_t line = 0;
  game::gameEventPipResultFunc onAnswer = nullptr;
  if (kind < 1) {
    line = kLineKick;
    onAnswer = OnKickAnswered;
  } else if (kind == 1) {
    line = kLinePermissions;
    onAnswer = OnPermissionAnswered;
  } else if (kind < 3) {
    line = kLinePurchase;
    onAnswer = OnPurchaseAnswered;
    support::supportPinataHelperGiveMoneyAmount() = 0;
    support::supportPinataHelperGiveMoneyPending() = 0;
  }
  self->message = static_cast<int32_t>(game::gameEventSendCharacterFromTableEx(kCharacterTable, line, kNone, 0, self->scene.scene.owner, 0, onAnswer, nullptr, args, 0, 0, 0, 1, kNone, 0, kNone));
  uiLocTextArgListRelease(args);
}
DETIP_NATIVE(sub_8261D260, CoOpHud__MeShowMessage);

}  // namespace detip::native::ui
