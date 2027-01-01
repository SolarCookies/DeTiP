// ui_xui_ingame_cheque, native: Cheque (scene 121), the cheque a visiting player's money comes on: it shows who it is
// from and for how much, pays the money to the garden's player when it closes, and closes by itself after 10 seconds.

#include <cstdint>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cheque.h"

namespace detip::native::live {

// liveUserGroupGetSessionKey(user, key) (sub_8223EA30). (As in ui_xui_ingame_competition_lobby_pending.h.)
uint32_t liveUserGroupGetSessionKey(uint32_t user, uint32_t key);

// A user of the live user group (g_meLiveUserGroup, 0x82C4AC70, 72 bytes a user): its signed in word (+16, as in
// entity_avatar_pinata_home_pending.h) and its gamertag (+28, as in cursor_cookiecutter_pending.h).
uint32_t liveUserGroupGetMember(uint32_t user);
const char16_t* liveUserGroupGetName(uint32_t user);

}  // namespace detip::native::live

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 121;
constexpr float kShowSeconds = 10.0f;  // 0x8210A9F4
constexpr uint32_t kMsgClose = 660;    // +4 nonzero: a close the cheque refuses

// A close message (660): whether it is refused, and the handled word (+12).
struct ChequeCloseMsg_s {
  obj::objMsg_s head;
  int32_t refused;    // +4
  uint32_t unknown_08;
  uint32_t handled;   // +12
};

// Cheque's table (vtbl_Cheque 0x82150970): the pinata scene's with the cheque's init, destroy, tick, closing and
// message handler.
const uiXuiSceneFuncs_s* ChequeFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return Cheque__OnInit(SceneAs<uiCheque_s>(scene), static_cast<const uiChequeInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { Cheque__OnDestroy(SceneAs<uiCheque_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { Cheque__OnTick(SceneAs<uiCheque_s>(scene), seconds); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { Cheque__OnClosing(SceneAs<uiCheque_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { Cheque__GameMessageHandler(SceneAs<uiCheque_s>(scene), msg); };
  });
}

}  // namespace

// The focus hold flag cleared (unnamed in IDA)(this): the cookie cutter size bar's OnInit. Returns 1.
uint32_t Cheque__ClearFocusHold(uiXuiScene_s* self) {
  self->takesFocus = 0;
  return 1;
}
DETIP_NATIVE(sub_825E8868, Cheque__ClearFocusHold);

// Cheque::CreateInstance(handle, out): a new cheque (scene 121).
int32_t Cheque__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCheque_s>(object, out, kSceneId, ChequeFuncs());
}
DETIP_NATIVE(sub_825E8880, Cheque__CreateInstance);

// Cheque::OnInit(this, initData): 10 seconds on the clock, the payer's gamertag and the garden player's (once signed in)
// shown with their labels, and the amount shown and kept to pay. Returns 1.
uint32_t Cheque__OnInit(uiCheque_s* self, const uiChequeInit_s* init) {
  uiXuiHandle fromGamertag = 0;
  uiXuiHandle payGamertag = 0;
  uiXuiHandle amountLabel = 0;
  self->timeLeft = kShowSeconds;
  const uiXuiHandle handle = self->scene.scene.handle;
  uiXuiElementGetChildById(handle, u"fromGamertag", &fromGamertag);
  uiXuiElementGetChildById(self->scene.scene.handle, u"payGamertag", &payGamertag);
  uiXuiElementGetChildById(self->scene.scene.handle, u"amountLabel", &amountLabel);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"fromLabel", nullptr);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"payLabel", nullptr);
  uiSetText(fromGamertag, init->gamertag);
  const uint32_t user = uiSystemInstGetUserIndex();
  uint32_t key = 0xFFFFFFFFu;
  if (live::liveUserGroupGetMember(user) != 0) {
    key = live::liveUserGroupGetSessionKey(user, 0);
  }
  uiSetText(payGamertag, u"");
  // Retail quirk: the session key indexes the live user group as a user.
  const int32_t member = static_cast<int8_t>(key);
  if (member > -1) {
    const char16_t* gamertag = live::liveUserGroupGetName(static_cast<uint32_t>(member));
    if (gamertag != nullptr) {
      uiSetText(payGamertag, gamertag);
    }
  }
  gl::glStringUnicodePrintf(uiTextBuffer(), kUiTextBufferSize, u"%u", init->amount);
  uiSetText(amountLabel, uiTextBuffer());
  self->amount = init->amount;
  return 1;
}
DETIP_NATIVE(sub_825E88F8, Cheque__OnInit);

// Cheque::OnDestroy(this): the money paid (the table's thunk to _MePayOut).
void Cheque__OnDestroy(uiCheque_s* self) {
  Cheque___MePayOut(self);
}
DETIP_NATIVE(sub_825E8A60, Cheque__OnDestroy);

// Cheque::OnClosing(this): the money paid and the scene's focus let go.
void Cheque__OnClosing(uiCheque_s* self) {
  Cheque___MePayOut(self);
  uiXuiScene_s& scene = self->scene.scene;
  if (scene.takesFocus == 0 || scene.focusGiven == 0) {
    return;
  }
  XuiFocusManager___MeRemoveHandle(scene.system->focusManager, scene.id);
  scene.focusGiven = 0;
}
DETIP_NATIVE(sub_825E8A68, Cheque__OnClosing);

// The money paid to the garden's player (name proposed: Cheque::_MePayOut)(this): once, when there is a player.
void Cheque___MePayOut(uiCheque_s* self) {
  const uint32_t amount = self->amount;
  if (amount == 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  // The original also passes 1, which the native playerCreditsCredit does not take.
  player::playerCreditsCredit(player, amount);
  self->amount = 0;
}
DETIP_NATIVE(sub_825E8AC8, Cheque___MePayOut);

// Cheque::OnTick(this, seconds): while open, the clock runs down by the tick's seconds and the cheque closes below 0.
void Cheque__OnTick(uiCheque_s* self, float seconds) {
  if (self->scene.scene.state != 0) {
    return;
  }
  self->timeLeft -= seconds;
  if (!(self->timeLeft < 0.0f)) {
    return;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_825E8B40, Cheque__OnTick);

// Cheque::GameMessageHandler(this, msg): a refused close (660 with +4 set) is left unhandled, any other close closes the
// cheque with no scene to go back to; then the pinata scene's handler.
void Cheque__GameMessageHandler(uiCheque_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgClose) {
    auto* close = reinterpret_cast<ChequeCloseMsg_s*>(msg);
    if (close->refused != 0) {
      close->handled = 0;
    } else {
      self->scene.scene.childScene = 0xFFFFFFFFu;
      XuiClass_Scene__Close(&self->scene.scene);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825E8B70, Cheque__GameMessageHandler);

}  // namespace detip::native::ui
