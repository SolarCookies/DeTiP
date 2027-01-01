// ui_xui_ingame_shop_displaybox, native: ShopDisplayBox (scene 86), the shop's display box: the item's name, cost and the
// amount bought or sold, sliding in and out as the shop wants it, and the shop keeper's speech bubble growing in and out
// with the phrase spoken.

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/cursor/cursor_types.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/scene/scene_sfx.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 86;
constexpr float kHiddenOffset = 300.0f;    // 0x821614D4
constexpr float kBubbleFastScroll = 5.0f;  // 0x820E6E90
constexpr float kBubbleTimes = 2.0f;       // 0x820E6F80
constexpr float kSlideSpeed = 500.0f;      // 0x82161768
constexpr float kGrowSpeed = 6.0f;         // 0x821319B0
constexpr float kScaleTolerance = std::bit_cast<float>(0x3C23D70Au);  // 0.01, 0x820E62A4
constexpr int32_t kBubbleLines = 8;
constexpr uint32_t kCountServiceViews = 152;
constexpr uint32_t kCueChars = 128;

uiXuiSpeechBubble_s* BubbleOf(uiXuiHandle handle) {
  return reinterpret_cast<uiXuiSpeechBubble_s*>(XuiClass_SpeechBubble__GetControlFromHandle(handle));
}

// A title text given its localised text, through the shared buffer.
void SetTitleText(uiShopDisplayBox_s* self, const char16_t* id, uiXuiHandle* title) {
  uiXuiElementGetChildById(self->groupItem, id, title);
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, title, nullptr);
  XuiTextElementSetText(title, uiTextBuffer());
}

// The speech phrase let go.
void ReleasePhrase(uiShopDisplayBox_s* self) {
  pinataactor::pinataactorSpeechPhrase_s* phrase = self->phrase;
  if (phrase == nullptr) {
    return;
  }
  pinataactor::pinataactorSpeechPhraseRelease(phrase);
  self->phrase = nullptr;
}

const uiShopDisplayBoxFuncs_s* FuncsOf(const uiShopDisplayBox_s* self) {
  return reinterpret_cast<const uiShopDisplayBoxFuncs_s*>(self->scene.scene.vtable.get());
}

}  // namespace

// vtbl_ShopDisplayBox (0x82158470): the pinata scene's table with the box's init, destroy, tick, close and whether the
// shop wants it shown (+0x9C: no service view open).
const uiShopDisplayBoxFuncs_s* ShopDisplayBoxGetFuncs() {
  return ClassTable<uiShopDisplayBoxFuncs_s>([](uiShopDisplayBoxFuncs_s& table) {
    table.scene = *XuiClass_Scene_PinataGetFuncs();
    table.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return ShopDisplayBox__OnInit(SceneAs<uiShopDisplayBox_s>(scene), init); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { ShopDisplayBox__OnDestroy(SceneAs<uiShopDisplayBox_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float seconds) { ShopDisplayBox__OnTick(SceneAs<uiShopDisplayBox_s>(scene), seconds); };
    table.scene.onClosed = +[](uiXuiScene_s* scene) { ShopDisplayBox__OnCloseHide(SceneAs<uiShopDisplayBox_s>(scene)); };
    table.wanted = +[](uiShopDisplayBox_s*) { return ShopDisplayBox__NoServiceViewOpen(); };
  });
}

// ShopDisplayBox::CreateInstance(handle, out): a new display box, its children not found yet.
int32_t ShopDisplayBox__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShopDisplayBox_s>(object, out, kSceneId, &ShopDisplayBoxGetFuncs()->scene, [](uiShopDisplayBox_s* box) {
    box->unknown_1D8 = 0;
    box->amountText = 0;
    box->costText = 0;
    box->nameText = 0;
    box->iconItem = 0;
    box->groupItem = 0;
    box->groupBackground = 0;
    box->groupSpeech = 0;
    box->iconAssistant = 0;
  });
}
DETIP_NATIVE(sub_82632138, ShopDisplayBox__CreateInstance);

// ShopDisplayBox::OnInit(this): the children found, the speech group shrunk to nothing, the box shown at its place (and
// hidden 300 below it), the speech bubble set up, the titles localised, the amount and cost at "0", no item named, no
// speech; never focused. The init block is not read. Returns 1.
uint32_t ShopDisplayBox__OnInit(uiShopDisplayBox_s* self, [[maybe_unused]] void* init) {
  uiXuiHandle title = 0;
  uiXuiHandle speechBox = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"groupItem", &self->groupItem);
  uiXuiElementGetChildById(self->scene.scene.handle, u"groupItemBackground", &self->groupBackground);
  uiXuiElementGetChildById(self->scene.scene.handle, u"groupItemSpeech", &self->groupSpeech);
  ml::mlVec vec = {0.0f, 0.0f, 1.0f};
  CXuiElement__SetScale(&self->groupSpeech, &vec);
  self->sliding = 0;
  self->shown = 1;
  uiXuiElementGetPosition(self->scene.scene.handle, &vec);
  self->shownY = vec.y;
  self->targetY = vec.y;
  self->hiddenY = vec.y + kHiddenOffset;
  uiXuiElementGetChildById(self->groupItem, u"CurrentBuySellAmountText", &self->amountText);
  uiXuiElementGetChildById(self->groupItem, u"ItemCostText", &self->costText);
  uiXuiElementGetChildById(self->groupItem, u"ItemNameText", &self->nameText);
  uiXuiElementGetChildById(self->scene.scene.handle, u"iconItem", &self->iconItem);
  uiXuiElementGetChildById(self->scene.scene.handle, u"iconAssistant", &self->iconAssistant);
  uiXuiElementGetChildById(self->groupSpeech, u"speechBox", &speechBox);
  self->bubble = BubbleOf(speechBox);
  uiXuiSpeechBubbleInit_s bubbleInit = {};
  bubbleInit.linesShown = kBubbleLines;
  uiXuiSpeechBubbleParams_s bubbleParams = {};
  bubbleParams.fastScrollSpeed = kBubbleFastScroll;
  bubbleParams.startShowTimeSecs = kBubbleTimes;
  bubbleParams.endShowTimeSecs = kBubbleTimes;
  bubbleParams.slowScrollSpeed = kBubbleTimes;
  XuiClass_SpeechBubble__OnInit(self->bubble, &bubbleInit, &bubbleParams);
  self->bubbleScale = 0.0f;
  SetTitleText(self, u"BuySellTotalText", &title);
  SetTitleText(self, u"ItemCostTitleText", &title);
  SetTitleText(self, u"ItemNameTitleText", &title);
  self->scene.scene.takesFocus = 0;
  XuiTextElementSetText(&self->amountText, u"0");
  XuiTextElementSetText(&self->costText, u"0");
  ShopDisplayBox__SetItemName(self, nullptr);
  self->bubbleScale = 0.0f;
  self->unitA = nullptr;
  self->unitB = nullptr;
  self->phrase = nullptr;
  self->speakWhenGrown = 0;
  return 1;
}
DETIP_NATIVE(sub_826321D0, ShopDisplayBox__OnInit);

// ShopDisplayBox::OnDestroy(this): the two assets closed, the phrase let go, and the scene's owner's (a cursor's) marker
// told the box is gone (its shop and crate boxes, +1016 and +1020, cleared). (The original answers what the phrase's release left in r3, which
// CrateDisplayBox::OnDestroy passes on.)
void ShopDisplayBox__OnDestroy(uiShopDisplayBox_s* self) {
  if (self->unitA != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(self->unitA));
    self->unitA = nullptr;
  }
  if (self->unitB != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(self->unitB));
    self->unitB = nullptr;
  }
  ReleasePhrase(self);
  auto* owner = reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
  if (owner != nullptr) {
    owner->marker->shopBox = nullptr;
    owner->marker->crateBox = nullptr;
  }
}
DETIP_NATIVE(sub_82632478, ShopDisplayBox__OnDestroy);

// ShopDisplayBox::OnCloseHide(this): the phrase let go, nothing to say once grown.
void ShopDisplayBox__OnCloseHide(uiShopDisplayBox_s* self) {
  ReleasePhrase(self);
  self->speakWhenGrown = 0;
}
DETIP_NATIVE(sub_82632508, ShopDisplayBox__OnCloseHide);

// ShopDisplayBox::OnTick(this, seconds): when the shop changes its mind the box slides the other way; while it slides it
// moves on (the descriptor's busy word says when it has settled); the speech group grows or shrinks towards its scale at
// 6 a second (within 0.01 it stops, and a phrase waiting for that starts speaking); a shown bubble ticks.
void ShopDisplayBox__OnTick(uiShopDisplayBox_s* self, float seconds) {
  const uint32_t wasShown = self->shown;
  const uint32_t wanted = FuncsOf(self)->wanted(self);
  if (wasShown != wanted) {
    const uint32_t shown = wasShown == 0 ? 1u : 0u;
    self->sliding = 1;
    self->shown = shown;
    self->targetY = shown != 0 ? self->shownY : self->hiddenY;
  }
  const int32_t sliding = self->sliding;
  self->scene.scene.desc.busy = sliding == 0 ? 1u : 0u;
  if (sliding != 0) {
    ShopDisplayBox__MeSlide(self, seconds);
  }
  const float target = self->shown != 0 ? self->bubbleScale : 0.0f;
  ml::mlVec scale = {};
  uiXuiElementGetScale(self->groupSpeech, &scale);
  const float current = scale.x;
  if (current < target - kScaleTolerance || !(current <= target + kScaleTolerance)) {
    const float difference = target - current;
    const float step = seconds * kGrowSpeed;
    const float overshoot = std::fabs(difference) - step;
    const float move = overshoot >= 0.0f ? step : 0.0f;
    const float signedMove = difference >= 0.0f ? move : -move;
    const float grown = signedMove + current;
    scale.x = overshoot >= 0.0f ? grown : target;
    scale.y = scale.x;
    CXuiElement__SetScale(&self->groupSpeech, &scale);
  } else if (self->speakWhenGrown != 0) {
    pinataactor::pinataactorSpeechPhrase_s* phrase = self->phrase;
    self->speakWhenGrown = 0;
    if (phrase != nullptr) {
      pinataactor::pinataactorSpeechPhraseStartSpeaking(phrase, nullptr, 0);
    }
  }
  if (entity::scenecontrol::mateminigame::XuiElementIsShown(self->bubble->impl.handle) != 0) {
    XuiClass_SpeechBubble__OnTick(self->bubble, seconds);
  }
}
DETIP_NATIVE(sub_82632558, ShopDisplayBox__OnTick);

// ShopDisplayBox::_MeSlide(this, seconds) (name proposed): the box moves towards its target y at 500 a second, stopping
// there (equal or NaN, it stops at once).
void ShopDisplayBox__MeSlide(uiShopDisplayBox_s* self, float seconds) {
  ml::mlVec position = {};
  uiXuiElementGetPosition(self->scene.scene.handle, &position);
  const float target = self->targetY;
  const float y = position.y;
  if (y > target) {
    const float next = y - seconds * kSlideSpeed;
    position.y = next;
    if (!(next > target)) {
      position.y = target;
      self->sliding = 0;
    }
  } else if (y < target) {
    const float next = y + seconds * kSlideSpeed;
    position.y = next;
    if (!(next < target)) {
      position.y = target;
      self->sliding = 0;
    }
  } else {
    self->sliding = 0;
    return;
  }
  uiXuiElementSetPosition(self->scene.scene.handle, &position);
}
DETIP_NATIVE(sub_82632A58, ShopDisplayBox__MeSlide);

// ShopDisplayBox::SetItemValue(this, value): the cost text shows the value.
void ShopDisplayBox__SetItemValue(uiShopDisplayBox_s* self, int32_t value) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%d", value);
  XuiTextElementSetText(&self->costText, text);
}
DETIP_NATIVE(sub_826326E8, ShopDisplayBox__SetItemValue);

// ShopDisplayBox::SetItemName(this, name): the name text shows the name, or the localised "NothingSelected" of the
// scene's loc text without one.
void ShopDisplayBox__SetItemName(uiShopDisplayBox_s* self, const char16_t* name) {
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  if (name != nullptr) {
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%s", name);
    XuiTextElementSetText(&self->nameText, text);
    return;
  }
  char locId[128];
  char tag[256];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->scene, locId);
  const void* loc = XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.scene.desc.package, reinterpret_cast<const uint8_t*>(locId));
  loc::meMangleTagName("text", "NothingSelected", tag, sizeof(tag));
  loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(loc), tag, text, kUiTextBufferSize, 0);
  XuiTextElementSetText(&self->nameText, text);
}
DETIP_NATIVE(sub_82632750, ShopDisplayBox__SetItemName);

// ShopDisplayBox::ShowItemInfo(this): the speech group shrinks away and the phrase is let go.
void ShopDisplayBox__ShowItemInfo(uiShopDisplayBox_s* self) {
  self->bubbleScale = 0.0f;
  ReleasePhrase(self);
}
DETIP_NATIVE(sub_826328E8, ShopDisplayBox__ShowItemInfo);

// ShopDisplayBox::SetAndShowSpeech(this, phrase): the phrase kept (the old one let go), its "shopspeech" text in the
// bubble (or "Missing speech text"), the speech group growing to full size, the bubble's open sound when it was not shown
// yet, and the phrase to start once grown.
void ShopDisplayBox__SetAndShowSpeech(uiShopDisplayBox_s* box, pinataactor::pinataactorSpeechPhrase_s* speech) {
  ReleasePhrase(box);
  box->phrase = speech;
  const char16_t* text = uiLocTextGetText(speech->data->text.c_str(), "shopspeech", speech->data->shopTextName.c_str());
  if (text == nullptr) {
    text = u"Missing speech text";
  }
  XuiClass_SpeechBubble__SetSpeechText(box->bubble, text);
  box->bubbleScale = 1.0f;
  if (entity::scenecontrol::mateminigame::XuiElementIsShown(box->bubble->impl.handle) == 0) {
    char cue[kCueChars] = {};
    std::memcpy(cue, "XACT_CUE_ALERTS_ALERT_SPEECHBUBBLEOPEN", 39);
    app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(box->scene.scene.system);
    const uint32_t token = audio::audioCueIdGetToken(cue);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
  }
  box->speakWhenGrown = 1;
}
DETIP_NATIVE(sub_82632938, ShopDisplayBox__SetAndShowSpeech);

// ShopDisplayBox::NoServiceViewOpen() (name proposed): whether the current set counts no service views (+152).
uint32_t ShopDisplayBox__NoServiceViewOpen() {
  return *uiGameCanDoGetCount(uiGameCanDoGetCurrentSet(), kCountServiceViews) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82632A30, ShopDisplayBox__NoServiceViewOpen);

}  // namespace detip::native::ui
