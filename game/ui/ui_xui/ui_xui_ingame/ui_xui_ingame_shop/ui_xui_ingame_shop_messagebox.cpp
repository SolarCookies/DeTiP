// ui_xui_ingame_shop_messagebox, native: the shop's message box (scene 37, a speech bubble the shop keeper talks in) and
// the store's confirm sale box (scene 73) built the same way.

#include <cstdint>

#include "core/native.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_store_types.h"
#include "game/garden/garden_types.h"
#include "game/scene/scene_access.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_messagebox.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 37;
constexpr int32_t kBubbleLines = 8;
constexpr uint32_t kMsgPinataUi = 295;   // a ui choice (its data's first word says which)
constexpr int32_t kChoiceNo = 81;
constexpr int32_t kChoiceYes = 83;
constexpr float kBubbleHeight = 280.0f;  // 0x82161CB4

// A ui choice message (295): the choice record, its id first.
struct ChoiceMsg_s {
  obj::objMsg_s head;
  Ptr<const int32_t> choice;  // +4
};

// The speech bubble of a box set up from the pip params asset, as both boxes start: the "textBox" child's bubble kept,
// the pip params opened and the bubble initialised with a cleared parameter block (8 lines shown); the caller closes
// the params once the bubble has its text. The params' data.
void* SetUpBubble(uiShopMessageBox_s* self) {
  uiXuiHandle child = 0;
  uint8_t aid[8] = {};
  uiXuiElementGetChildById(self->scene.scene.handle, u"textBox", &child);
  self->bubble = reinterpret_cast<uiXuiSpeechBubble_s*>(XuiClass_SpeechBubble__GetControlFromHandle(child));
  game::gameAssetRefGetAid("pipParams", aid);
  void* pipParams = asset::assetManOpen_821D1CD0(aid);
  uiXuiSpeechBubbleInit_s params = {};
  params.linesShown = kBubbleLines;
  XuiClass_SpeechBubble__OnInit(self->bubble, &params, static_cast<const uiXuiSpeechBubbleParams_s*>(pipParams));
  return pipParams;
}

// The pip params closed again.
void ClosePipParams(const void* pipParams) {
  asset::assetManCloseUnitX(asset::meFindUnitByData(pipParams));
}

}  // namespace

// vtbl_ShopMessageBox (0x82158520): the pinata scene's table with the box's init, tick, open and show.
const uiXuiSceneFuncs_s* ShopMessageBoxGetFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return ShopMessageBox__OnInit(SceneAs<uiShopMessageBox_s>(scene), init); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { ShopMessageBox__OnTick(SceneAs<uiShopMessageBox_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { ShopMessageBox__OnOpenShow(SceneAs<uiShopMessageBox_s>(scene)); };
    table.show = +[](uiXuiScene_s* scene) { return ShopMessageBox__Show(SceneAs<uiShopMessageBox_s>(scene)); };
  });
}

// The confirm sale box's table (0x82159BC0): the message box's with its own init and message handler.
const uiXuiSceneFuncs_s* StoreConfirmSaleGetFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *ShopMessageBoxGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return StoreConfirmSale__OnInit(SceneAs<uiStoreConfirmSale_s>(scene), static_cast<const uiStoreConfirmSaleInit_s*>(init)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { StoreConfirmSale__GameMessageHandler(SceneAs<uiStoreConfirmSale_s>(scene), msg); };
  });
}

// ShopMessageBox::CreateInstance(handle, out): a new message box, not wanted and not shown yet.
int32_t ShopMessageBox__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShopMessageBox_s>(object, out, kSceneId, ShopMessageBoxGetFuncs(), [](uiShopMessageBox_s* box) {
    box->bubble = nullptr;
    box->wanted = 0;
    box->open = 0;
  });
}
DETIP_NATIVE(sub_82632B28, ShopMessageBox__CreateInstance);

// ShopMessageBox::OnInit(this): never focused; its speech bubble set up from the pip params with an empty text. The init
// block is not read. Returns 1.
uint32_t ShopMessageBox__OnInit(uiShopMessageBox_s* self, [[maybe_unused]] void* init) {
  self->scene.scene.takesFocus = 0;
  void* pipParams = SetUpBubble(self);
  XuiClass_SpeechBubble__SetSpeechText(self->bubble, u"");
  ClosePipParams(pipParams);
  return 1;
}
DETIP_NATIVE(sub_82632BA8, ShopMessageBox__OnInit);

// ShopMessageBox::Show(this): a wanted box shows (the scene's own Show once it has been open, else the root navigates to
// it first). 0 for a box not wanted, else what showing answered (1 for the navigation).
uint32_t ShopMessageBox__Show(uiShopMessageBox_s* self) {
  if (self->wanted == 0) {
    return 0;
  }
  if (self->open != 0) {
    return XuiClass_Scene__Show(&self->scene.scene);
  }
  uiXuiSystem_s* system = self->scene.scene.system;
  const uint32_t player = self->scene.scene.user;
  const uiXuiHandle scene = uiXuiHandleManagerGetObj(system->handleManager, self->scene.scene.id);
  uiXuiSceneNavigateFirst(system->root, scene, player);
  return 1;
}
DETIP_NATIVE(sub_82632C68, ShopMessageBox__Show);

// ShopMessageBox::OnTick(this, seconds): an open box's speech bubble ticks.
void ShopMessageBox__OnTick(uiShopMessageBox_s* self, float seconds) {
  if (self->open == 0) {
    return;
  }
  XuiClass_SpeechBubble__OnTick(self->bubble, seconds);
}
DETIP_NATIVE(sub_82632CE8, ShopMessageBox__OnTick);

// StoreConfirmSale::OnInit(this, initData): the speech bubble set up from the pip params, given the text of the init
// data, and sized to its own width and 280 high. Returns 1.
uint32_t StoreConfirmSale__OnInit(uiStoreConfirmSale_s* self, const uiStoreConfirmSaleInit_s* init) {
  void* pipParams = SetUpBubble(self);
  XuiClass_SpeechBubble__SetSpeechText(self->bubble, init->text);
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBounds(self->bubble->impl.handle, &width, &height);
  // The game's CXuiElement::SetBounds reads the handle at +0 of what it is given: the bubble's handle field.
  support::CXuiElement_SetBounds(reinterpret_cast<uiXuiObject_s*>(&self->bubble->impl.handle), width, kBubbleHeight);
  ClosePipParams(pipParams);
  return 1;
}
DETIP_NATIVE(sub_8263F700, StoreConfirmSale__OnInit);

// ShopMessageBox::OnOpenShow(this): the scene shows, and the box counts as open from now on.
void ShopMessageBox__OnOpenShow(uiShopMessageBox_s* self) {
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
  self->open = 1;
}
DETIP_NATIVE(sub_8263F7D0, ShopMessageBox__OnOpenShow);

// StoreConfirmSale::GameMessageHandler(this, msg): after the scene's own handling, a yes (83) or no (81) choice goes to
// the active garden's store (its sale confirmation word, +168) and the box closes. Retail quirk: without an active unit
// or scene the store is read through guest address 0; natively nothing is written then.
void StoreConfirmSale__GameMessageHandler(uiStoreConfirmSale_s* self, obj::objMsg_s* msg) {
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
  if (msg->id != kMsgPinataUi) {
    return;
  }
  const int32_t* choice = reinterpret_cast<const ChoiceMsg_s*>(msg)->choice;
  if (choice == nullptr) {
    return;
  }
  uint32_t confirmed;
  if (*choice == kChoiceNo) {
    confirmed = 0;
  } else if (*choice == kChoiceYes) {
    confirmed = 1;
  } else {
    return;
  }
  const app::appSceneUnit_s* unit = app::appSceneGetWorkspace()->activeScene;
  const app::appScene_s* garden = unit != nullptr ? unit->scene.get() : nullptr;
  if (garden != nullptr) {
    auto* store = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataStoreInst_s*>(app::appSceneGetGarden(garden)->store.get());
    store->okToSell = confirmed;
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_8263F808, StoreConfirmSale__GameMessageHandler);

}  // namespace detip::native::ui
