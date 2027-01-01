// ui_xui_ingame_endcredits, native: EndCredits (scene 76), the end credits: an html text that scrolls once to its end
// over a blurred screen while the scene grows from a locator's place on screen to its full size at the screen's centre.
// A button (82 or 83) closes it, telling its caller first.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/db/db.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/obj/obj_types.h"
#include "game/support/support_core.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_endcredits.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_endcredits_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneEndCredits = 76;

constexpr float kScrollDelay = 4.0f;  // 0x8216118C
constexpr float kBlurAmount = 0.3f;   // 0x8210AA10
constexpr float kCanvasCentreX = 640.0f;  // the centre of the UI's 1280 by 720 canvas, the console's back buffer
constexpr float kCanvasCentreY = 360.0f;

// The can do counters the end credits hold in the current set besides every hold (kCanDoTotal): their own (+96),
// and those of a scene for another player than the ui's (+100) or for the ui's own (+104); +152 hides the scene.
constexpr uint32_t kCanDoEndCredits = 96;
constexpr uint32_t kCanDoOtherPlayer = 100;
constexpr uint32_t kCanDoOwnPlayer = 104;
constexpr uint32_t kCanDoHidden = 152;

constexpr uint8_t kAnyUser = 255;

// The locators the scene grows out of, the first the avatar has: 5, else 26, else 283.
constexpr uint32_t kLocators[] = {5, 26, 283};

constexpr uint32_t kMsgAvatarRemoved = 160;
constexpr uint32_t kMsgButton = 295;
constexpr int32_t kButtonFirst = 82;
constexpr int32_t kButtonLast = 83;

// Message 2035 (an XUIMessage with a 24 byte block).
constexpr uint32_t kMessage2035 = 2035;
constexpr uint32_t kMessage2035DataSize = 24;

// A removed avatar's message (160): the avatar after the id.
struct uiAvatarRemovedMsg_s {
  obj::objMsg_s head;
  Ptr<avatar::avatarInst_s> avatar;  // +4
};

// vtbl_EndCredits (0x82152C08): the pinata scene's table with the end credits' OnInit, OnDestroy, OnTick and
// GameMessageHandler.
const uiXuiSceneFuncs_s* EndCreditsTable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return EndCredits__OnInit(SceneAs<uiEndCredits_s>(scene), static_cast<const uiEndCreditsInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { EndCredits__OnDestroy(SceneAs<uiEndCredits_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { EndCredits__OnTick(SceneAs<uiEndCredits_s>(scene), seconds); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { EndCredits__GameMessageHandler(SceneAs<uiEndCredits_s>(scene), msg); };
  });
}

// A can do counter of the current set raised, for sets 0 and 1.
void RaiseCanDo(int32_t set, uint32_t offset) {
  if (set != 0 && set != 1) {
    return;
  }
  *uiGameCanDoGetCount(set, offset) += 1;
}

// The same counter lowered, never below 0.
void LowerCanDo(int32_t set, uint32_t offset) {
  if (set != 0 && set != 1) {
    return;
  }
  int32_t* count = uiGameCanDoGetCount(set, offset);
  if (*count > 0) {
    *count -= 1;
  }
}

}  // namespace

// EndCredits::CreateInstance(handle, out): a new end credits scene (scene 76), its text not found yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t EndCredits__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiEndCredits_s>(object, out, kSceneEndCredits, EndCreditsTable(), [](uiEndCredits_s* credits) { credits->text = 0; });
}
DETIP_NATIVE(sub_82600860, EndCredits__CreateInstance);

// EndCredits::OnInit(this, initData): the init data kept, the title set (empty without a name), the credits written
// into a new html text with their icons expanded, the html control told (message 2035), the screen blurred and the
// scene placed. The current can do set's counts rise: the end credits' and every scene's, then the other player's when
// the scene belongs to a user other than the ui's (marked in the pinata scene's +0x1D4), else the own player's.
// Returns 1.
uint32_t EndCredits__OnInit(uiEndCredits_s* self, const uiEndCreditsInit_s* initData) {
  uiXuiHandle title = 0;
  if (&self->init != initData) {
    std::memcpy(&self->init, initData, sizeof(uiEndCreditsInit_s));
  }
  const char16_t* titleText = u"";  // 0x82119F44
  const char* titleName = self->init.titleName;
  if (titleName != nullptr && titleName[0] != 0) {
    titleText = uiLocTextGetTextById(self->init.locText, "title", titleName);  // 0x82152BE8
  }
  uiXuiElementGetChildById(self->scene.scene.handle, u"title", &title);  // 0x82152BF0
  XuiTextElementSetText(&title, titleText);
  uiXuiElementGetChildById(self->scene.scene.handle, u"text", &self->text);  // 0x8214A220
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  const uiXuiHandle text = self->text;
  self->htmlText = html;
  // Retail writes the control through a null html text too (out of memory); natively it is skipped.
  if (html != nullptr) {
    uiXuiHtmlTextSetControl(html, text);
  }
  const char16_t* credits = uiLocTextGetTextById(self->init.locText, "credit", self->init.creditName);  // 0x82152BFC
  uiTextExpandIconTokens(self->htmlText, credits, 0, 1, 7, 1);
  ExperienceBar__SendMessage2035(self->text);
  self->scrolled = 0;
  self->blurEffect = nullptr;
  self->grown = 0;
  self->scene.scene.unknown_19C = 1;
  self->scene.scene.unknown_1A0 = 1;
  self->currentTime = 0.0f;
  EndCredits___MeSetScreenBlurred(self, 1);
  EndCredits___MeUpdatePosition(self);
  const int32_t set = uiGameCanDoGetCurrentSet();
  RaiseCanDo(set, kCanDoEndCredits);
  RaiseCanDo(set, kCanDoTotal);
  const uint8_t user = self->scene.scene.user;
  if (user != kAnyUser && uiSystemInstGetUserIndex() != user) {
    RaiseCanDo(set, kCanDoOtherPlayer);
    RaiseCanDo(set, kCanDoTotal);
    self->scene.localPlayer = 1;
    return 1;
  }
  RaiseCanDo(set, kCanDoOwnPlayer);
  RaiseCanDo(set, kCanDoTotal);
  return 1;
}
DETIP_NATIVE(sub_826008D8, EndCredits__OnInit);

// EndCredits::OnDestroy(this): the end credits' and every scene's counts lowered, the blur told to end and forgotten,
// the html text's textures dropped and the html text deleted, then the player's can do hold let go (64 for another
// player, else 68).
void EndCredits__OnDestroy(uiEndCredits_s* self) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  LowerCanDo(set, kCanDoEndCredits);
  LowerCanDo(set, kCanDoTotal);
  // Retail writes through a null blur too (out of memory when it was made); natively it is skipped.
  fx::effectScreenBlur* blur = self->blurEffect;
  if (blur != nullptr) {
    blur->holdForever = 0;
  }
  self->blurEffect = nullptr;
  // Retail clears the cache of a null html text too; natively it is skipped.
  if (self->htmlText != nullptr) {
    XuiHTMLText___MeClearTextureCache(self->htmlText);
  }
  uiXuiHtmlTextDestroy(self->htmlText);
  self->htmlText = nullptr;
  if (self->scene.localPlayer != 0) {
    uiGameCanDoRelease64();
  } else {
    uiGameCanDoRelease68();
  }
}
DETIP_NATIVE(sub_82600B50, EndCredits__OnDestroy);

// EndCredits::OnTick(this, seconds): the time runs on; from 4 seconds in, the text scrolls once to its last page; the
// scene grows until it is full size, and shows unless the current can do set hides it.
void EndCredits__OnTick(uiEndCredits_s* self, float seconds) {
  const float time = seconds + self->currentTime;
  self->currentTime = time;
  if (self->scrolled == 0 && !(time < kScrollDelay)) {
    uiXuiHtmlScrollInfo_s info = {};
    uiXuiHtmlControlGetVScrollInfo(self->text, &info);
    uiXuiHtmlControlVScrollBy(self->text, info.lastPosition - info.position);
    self->scrolled = 1;
  }
  if (self->grown == 0) {
    EndCredits___MeUpdatePosition(self);
  }
  const int32_t hidden = *uiGameCanDoGetCount(uiGameCanDoGetCurrentSet(), kCanDoHidden);
  XuiElementSetShow(self->scene.scene.handle, hidden == 0 ? 1u : 0u);
}
DETIP_NATIVE(sub_82600C10, EndCredits__OnTick);

// EndCredits::GameMessageHandler(this, msg): a removed avatar (160) that is the locator is forgotten. A button message
// (295) not yet handled, for button 82 or 83, tells the close callback (with its argument), closes the scene and is
// handled.
void EndCredits__GameMessageHandler(uiEndCredits_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarRemoved) {
    if (reinterpret_cast<const uiAvatarRemovedMsg_s*>(msg)->avatar == self->init.locator) {
      self->init.locator = nullptr;
    }
    return;
  }
  auto* button = reinterpret_cast<uiXuiButtonActionMsg_s*>(msg);
  if (id != kMsgButton || button->handled != 0) {
    return;
  }
  const int32_t* action = button->action;
  if (action == nullptr) {
    return;
  }
  const int32_t kind = *action;
  if (kind < kButtonFirst || kind > kButtonLast) {
    return;
  }
  const uiEndCreditsCloseFunc callback = self->init.closeCallback;
  if (callback != nullptr) {
    callback(self->init.closeArgument);
  }
  XuiClass_Scene__Close(&self->scene.scene);
  button->handled = 1;
}
DETIP_NATIVE(sub_82600CC8, EndCredits__GameMessageHandler);

// EndCredits::_MeUpdatePosition(this): the share of the grow time gone (1, and grown, once it is over) scales the scene
// and moves its centre from the locator's place on screen (or the screen's centre when there is no locator or it is
// not on screen) towards the screen's centre.
void EndCredits___MeUpdatePosition(uiEndCredits_s* self) {
  ml::mlVec position = {};
  avatar::avatarInst_s* locatorAvatar = self->init.locator;
  if (locatorAvatar == nullptr) {
    position = {0.0f, 0.0f, 0.0f};
  } else {
    const db::dbLocatorUnit_s* locator = nullptr;
    for (const uint32_t id : kLocators) {
      locator = avatar::avatarModelLocatorGetFirst(locatorAvatar, id);
      if (locator != nullptr) {
        break;
      }
    }
    model::modelInst_s* model = locatorAvatar->_model.draw;
    const anim::animPose_s* pose = model != nullptr ? gl::glModelGetPose(model) : nullptr;
    db::dbLocatorGetPosition(locator, &locatorAvatar->_mtx.basis, pose, &position);
  }
  const float time = self->currentTime;
  const float growSeconds = self->init.growSeconds;
  float share = 0.0f;
  if (!(time < growSeconds)) {
    self->grown = 1;
    share = 1.0f;
  } else {
    share = time / growSeconds;
  }
  const float rest = 1.0f - share;
  float pixel[2] = {};
  uint32_t onScreen = 0;
  // Native: the point in canvas units, the scene anchored to match (support_core.h, supportCamMapPosToCanvas), and the
  // canvas's centre where the original takes the back buffer's (the same on the console).
  support::supportCamMapPosToCanvas(&position, pixel, &onScreen, 1);
  uiXuiElementSetPlacedOverWorld(self->scene.scene.handle);
  float fromX = kCanvasCentreX;
  float fromY = kCanvasCentreY;
  if (onScreen != 0) {
    fromY = pixel[1];
    fromX = pixel[0];
  }
  const float toX = kCanvasCentreX * share;
  const float toY = kCanvasCentreY * share;
  position.z = 0.0f;
  const ml::mlVec scale = {share, share, 0.0f};
  const float x = toX + fromX * rest;
  const float y = toY + fromY * rest;
  float width = 0.0f;
  float height = 0.0f;
  XuiElementGetBounds(self->scene.scene.handle, &width, &height);
  const float scaledWidth = width * share;
  const float scaledHeight = height * share;
  position.x = x - scaledWidth * 0.5f;
  position.y = y - scaledHeight * 0.5f;
  uiXuiElementSetPosition(self->scene.scene.handle, &position);
  CXuiElement__SetScale(&self->scene.scene.handle, &scale);
}
DETIP_NATIVE(sub_82600D80, EndCredits___MeUpdatePosition);

// meInitMessage2035(msg) (name proposed): an XUIMessage for message 2035, the rest cleared.
void EndCredits__MeInitMessage2035(uiXuiMessage_s* msg) {
  *msg = {};
  msg->size = static_cast<uint32_t>(sizeof(uiXuiMessage_s));
  msg->id = kMessage2035;
}
DETIP_NATIVE(sub_82601028, EndCredits__MeInitMessage2035);

// meAttachMessageData(msg, data) (name proposed): the message's 24 byte data block attached and cleared.
void EndCredits__MeAttachMessageData(uiXuiMessage_s* msg, void* data) {
  msg->data = data;
  std::memset(data, 0, kMessage2035DataSize);
  msg->dataSize = kMessage2035DataSize;
}
DETIP_NATIVE(sub_82601058, EndCredits__MeAttachMessageData);

// EndCredits::_MeSetScreenBlurred(this, blurred): a screen blur made over the scene's scene (fading in over 0.3
// seconds, held 0.3, held for ever, at full strength), or the blur told to end and forgotten.
void EndCredits___MeSetScreenBlurred(uiEndCredits_s* self, uint32_t blurred) {
  if (blurred == 0) {
    // Retail writes through a null blur too; natively it is skipped.
    fx::effectScreenBlur* blur = self->blurEffect;
    if (blur != nullptr) {
      blur->holdForever = 0;
    }
    self->blurEffect = nullptr;
    return;
  }
  // The guest's operator new; the fx system frees its effects with the native Free.
  void* memory = Allocate(sizeof(fx::effectScreenBlur));
  if (memory == nullptr) {
    self->blurEffect = nullptr;
    return;
  }
  // The constructor takes its manual time and hold for ever from r7 and r8 (0 and 1 here); r5 and r6 are unused.
  self->blurEffect = fx::effectScreenBlur__effectScreenBlur(static_cast<fx::effectScreenBlur*>(memory), self->scene.scene.system->scene, kBlurAmount, kBlurAmount, 0, 1, 1.0f);
}
DETIP_NATIVE(sub_82600F78, EndCredits___MeSetScreenBlurred);

}  // namespace detip::native::ui
