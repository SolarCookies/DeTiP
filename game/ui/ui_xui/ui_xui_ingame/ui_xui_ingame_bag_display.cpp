// ui_xui_ingame_bag_display, native: BagDisplay (scene 8), the bag of seeds and items over the cursor: its error text
// that grows in (its scale eased toward the target at 6 a second, held for the error's time), its bag and the nested
// scrolly list of the bag's items, and the button that follows the cursor on screen.

#include <cmath>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/audio/audio.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_bag_display_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneBagDisplay = 8;
constexpr uint32_t kSceneScrollyList = 98;
constexpr float kScaleTolerance = 0.005f;    // 0x82161910
constexpr float kScaleSpeed = 6.0f;          // 0x821319B0, a second
constexpr float kScaleHidden = -0.005f;      // 0x82161984
constexpr uint32_t kCanDoBags = 12;
constexpr uint32_t kCanDoTotal = 244;
constexpr int32_t kFirstBagShop = 39;

using entity::BagOf;
using entity::entityAvatarPinataBagItem_s;

// The bag's item of an index (a block of its item list).
entityAvatarPinataBagItem_s* BagItem(avatar::avatarInst_s* bag, uint32_t index) {
  const ds::dsList2_s& items = BagOf(bag)->items;
  return reinterpret_cast<entityAvatarPinataBagItem_s*>(items.base.get() + static_cast<size_t>(items.blockSize) * index);
}

// The icon of a bag item: its image, else the bag's own texture.
const void* BagItemIcon(avatar::avatarInst_s* bag, uint32_t index) {
  const void* icon = BagItem(bag, index)->texture;
  if (icon == nullptr) {
    icon = BagOf(bag)->texture;
  }
  return icon;
}

// The scrolly list's item of an index, null when the index is outside the list.
uiXuiScrollyListItem_s* ListItem(uiXuiScrollyList_s* list, uint32_t index) {
  const ds::dsList2_s& items = list->items;
  if (!(static_cast<int32_t>(items.listSize) > static_cast<int32_t>(index)) || static_cast<int32_t>(index) < 0) {
    return nullptr;
  }
  return reinterpret_cast<uiXuiScrollyListItem_s*>(items.base.get() + static_cast<size_t>(items.blockSize) * index);
}

// wcsncpy_s(dst, size, src, size - 1): at most size - 1 characters copied and terminated.
void CopyName(char16_t* dst, uint32_t size, const char16_t* src) {
  uint32_t i = 0;
  for (; i + 1 < size && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

// strncpy_s(dst, size, src, size - 1): at most size - 1 characters copied and terminated.
void CopyKey(char* dst, uint32_t size, const char* src) {
  uint32_t i = 0;
  for (; i + 1 < size && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

// BagDisplay's table (0x8214FAD0): the pinata scene's with the display's handlers.
const uiXuiSceneFuncs_s* BagDisplayVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return BagDisplay__OnInit(SceneAs<uiBagDisplay_s>(scene), static_cast<const uiBagDisplayInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { BagDisplay__OnDestroy(SceneAs<uiBagDisplay_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { BagDisplay__OnTick(SceneAs<uiBagDisplay_s>(scene), seconds); };
  });
}

}  // namespace

// BagDisplay::SetButtonsEnabled(list, enable): the scrolly list's word at +548 set and its two arrows enabled (the back
// arrow from that word) and shown or not.
void BagDisplay__SetButtonsEnabled(uiXuiScrollyList_s* list, uint32_t enable) {
  list->hasItems = enable;
  uiXuiControlSetEnable(list->arrowForward, enable);
  uiXuiControlSetEnable(list->arrowBack, list->hasItems);
  XuiElementSetShow(list->arrowForward, enable);
  XuiElementSetShow(list->arrowBack, enable);
}
DETIP_NATIVE(sub_825C3910, BagDisplay__SetButtonsEnabled);

// BagDisplay::CreateInstance(handle, out): a new bag display (756 bytes, scene 8). kXuiOk, or kXuiOutOfMemory.
int32_t BagDisplay__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiBagDisplay_s>(object, out, kSceneBagDisplay, BagDisplayVtable(), [](uiBagDisplay_s* display) {
    display->errorText = 0;
    display->errorLabel = 0;
    display->bag = nullptr;
  });
}
DETIP_NATIVE(sub_825E0FA8, BagDisplay__CreateInstance);

// BagDisplay::OnInit(this, init): the bag taken, the error text found and flattened (its scale's y 0), the scrolly list
// (scene 98) nested with SelectEntry as its step callback and filled with one item per bag item (its icon, display and
// price), stepped toward the start item when there is one, the scene hidden and the current can do set's bags counted,
// then the credits shown. Returns 1.
uint32_t BagDisplay__OnInit(uiBagDisplay_s* self, const uiBagDisplayInit_s* init) {
  uiXuiScene_s* scene = &self->scene.scene;
  self->targetScale = 0.0f;
  self->errorKey[0] = 0;
  self->errorHold = 0.0f;
  self->bag = init->bag;
  uiXuiElementGetChildById(scene->handle, u"errorText", &self->errorText);          // 0x8214FAA0
  uiXuiElementGetChildById(self->errorText, u"errorTextText", &self->errorLabel);  // 0x8214FAB4
  ml::mlVec scale;
  uiXuiElementGetScale(self->errorText, &scale);
  scale.y = 0.0f;
  CXuiElement__SetScale(&self->errorText, &scale);
  uiXuiScrollyListInit_s nest = {};
  nest.arrowKeys = 1;
  nest.navigate = +[](uiXuiScrollyList_s* list, uint32_t selection, uint32_t frames, uint32_t repeat, void* data, uint32_t*, float) -> uint32_t {
    BagDisplay__SelectEntry(list, selection, frames, repeat, data);
    return 0;
  };
  nest.showLabel = 1;
  uint32_t nested = 0;
  XuiClass_Scene___MeNestScene(scene, u"sceneScrollyList", kSceneScrollyList, 1, &nested, scene->user, scene->owner, &nest);  // 0x8214DAEC
  const uint32_t object = uiXuiHandleManagerGetObj(scene->system->handleManager, nested);
  uiXuiScrollyList_s* list = ScrollyListGetObjectFromHandle(object);
  avatar::avatarInst_s* bag = self->bag;
  self->list = list;
  self->showButtons = 1;
  const uint32_t count = BagOf(bag)->items.listSize;
  if (count != 0) {
    // The images of a list item: none first, then the item's icon.
    const void* images[2] = {nullptr, nullptr};
    for (uint32_t index = 0; index < count; ++index) {
      avatar::avatarInst_s* bagNow = self->bag;
      images[1] = BagItemIcon(bagNow, index);
      const int32_t cost = entity::entityAvatarPinataBag_meGetItemPriceFromTag(BagItem(bagNow, index)->tag);
      avatar::avatarInst_s* bagForItem = self->bag;
      const char16_t* display = entity::entityAvatarPinataBagUpdateDisplay(bagForItem, index);
      XuiClassPinataScrollyList__AddItem(self->list, images, 2, display, bagForItem, cost);
    }
  }
  const uint32_t start = init->start;
  if (start != 0) {
    if (start < (count >> 1)) {
      XuiClassPinataScrollyList___MeNavigateForward(self->list, 1, 1);
    } else {
      XuiClassPinataScrollyList__MeNavigateBack(self->list, 1, 1);
    }
    uiXuiScrollyList_s* scrolled = self->list;
    scrolled->navigatePending = 1;
    scrolled->navigateTarget = static_cast<int32_t>(init->start);
    scrolled->navigateSettle = 1;
  }
  XuiElementSetShow(scene->handle, 0);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, kCanDoBags) += 1;
    *uiGameCanDoGetCount(set, kCanDoTotal) += 1;
  }
  uiGameShowCredits(0);
  return 1;
}
DETIP_NATIVE(sub_825E1028, BagDisplay__OnInit);

// BagDisplay::OnDestroy(this): the current can do set's bags and total counted down when its bags are above 0, then
// the credits closed.
void BagDisplay__OnDestroy([[maybe_unused]] uiBagDisplay_s* self) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* bags = uiGameCanDoGetCount(set, kCanDoBags);
    if (*bags > 0) {
      *bags -= 1;
      int32_t* total = uiGameCanDoGetCount(set, kCanDoTotal);
      if (*total > 0) {
        *total -= 1;
      }
    }
  }
  uiGameCloseCredits();
}
DETIP_NATIVE(sub_825E1250, BagDisplay__OnDestroy);

// BagDisplay::OnTick(this, step): the error text's scale eased toward its target at 6 a second (held while the hold
// time runs down once it has grown), and the list told whether the error is hidden (its scale near 0).
void BagDisplay__OnTick(uiBagDisplay_s* self, float step) {
  ml::mlVec scale;
  uiXuiElementGetScale(self->errorText, &scale);
  const float target = self->targetScale;
  float y = scale.y;
  if (y < target - kScaleTolerance || !(y <= target + kScaleTolerance)) {
    const float hold = self->errorHold;
    if (!(y < target) && !(hold <= 0.0f)) {
      self->errorHold = hold - step;
    } else {
      const float difference = target - y;
      const float stepSize = step * kScaleSpeed;
      const float overshoot = std::fabs(difference) - stepSize;
      const float move = overshoot >= 0.0f ? stepSize : 0.0f;
      const float signedMove = difference >= 0.0f ? move : -move;
      const float moved = signedMove + y;
      y = overshoot >= 0.0f ? moved : target;
      scale.y = y;
      CXuiElement__SetScale(&self->errorText, &scale);
    }
    XuiClassPinataScrollyList___MeShowLabel(self->list, 0);
  }
  const bool hidden = !(y < kScaleHidden) && y <= kScaleTolerance;
  XuiClassPinataScrollyList___MeShowLabel(self->list, hidden ? 1 : 0);
}
DETIP_NATIVE(sub_825E12B8, BagDisplay__OnTick);

// BagDisplay::ShowErrorText(this, key, hold): an error shown by its loc text key (set again only when it changed) and
// held for the cached ui params' time when asked; a new or regrown error plays the "fertiliser bad" cue in the bag's
// scene. The target scale goes to 1.
void BagDisplay__ShowErrorText(uiBagDisplay_s* self, const char* key, uint32_t hold) {
  bool play = self->targetScale == 0.0f;
  if (gl::glStringCompare(self->errorKey, key) != 0) {
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &self->errorLabel, key);
    CopyKey(self->errorKey, kBagDisplayErrorKeyChars, key);
    play = true;
  }
  if (hold != 0) {
    const auto* params = static_cast<const uiBagDisplayUiParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->scene, self->scene.scene.sceneId, "aid_misc_pinata_ui_params_cached_"));  // 0x8214BC90
    self->errorHold = params->errorHoldSeconds;
  } else {
    self->errorHold = 0.0f;
  }
  if (play) {
    char name[128] = {};
    std::memcpy(name, "XACT_SOUNDBANK_ALERTS_FERTILISERBAD", 36);  // 0x82130FE4
    app::appScene_s* scene = self->bag->scene;
    const uint32_t token = audio::audioCueIdGetToken(name);
    scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
  }
  self->targetScale = 1.0f;
}
DETIP_NATIVE(sub_825E13C0, BagDisplay__ShowErrorText);

// BagDisplay::RefreshItem(this, index) (name proposed): the list item of a bag item gets its icon (the item's image, or
// the bag's own texture), its name (also into the selected item's html text) and its price.
void BagDisplay__RefreshItem(uiBagDisplay_s* self, uint32_t index) {
  const void* icon = BagItemIcon(self->bag, index);
  uiXuiScrollyList_s* list = self->list;
  uiXuiScrollyListItem_s* item = ListItem(list, index);
  if (item != nullptr) {
    item->images[0] = nullptr;
    item->images[1] = icon;
    XuiClassPinataScrollyList___MeRefreshListAppearance(list, 0);
  }
  const char16_t* name = entity::entityAvatarPinataBagUpdateDisplay(self->bag, index);
  list = self->list;
  item = ListItem(list, index);
  if (item != nullptr) {
    if (name != nullptr && name[0] != 0) {
      CopyName(item->name, kScrollyListNameSize, name);
    } else {
      item->name[0] = 0;
    }
    if (static_cast<int32_t>(index) == static_cast<int32_t>(list->selection)) {
      uiXuiHtmlText_s* html = list->html;
      if (html != nullptr) {
        uiTextExpandIconTokens(html, item->name, 0, 1, 6, 1);
      }
    }
  }
  const int32_t price = entity::entityAvatarPinataBag_meGetItemPriceFromTag(BagItem(self->bag, index)->tag);
  list = self->list;
  item = ListItem(list, index);
  if (item != nullptr) {
    item->label = price;
    if (static_cast<int32_t>(index) == static_cast<int32_t>(list->selection)) {
      XuiClassPinataScrollyList___MeSetLabelText(list, static_cast<uint32_t>(price));
    }
  }
}
DETIP_NATIVE(sub_825E14F0, BagDisplay__RefreshItem);

// BagDisplay::_MeSetButtonPosition(this, position): the scene put over the cursor's spot on screen (centred above it)
// and shown with the list's buttons while the spot is on screen and the button may show; otherwise hidden, and the
// list's buttons switched off when it may not show.
void BagDisplay___MeSetButtonPosition(uiBagDisplay_s* self, const ml::mlVec* position) {
  uiXuiScene_s* scene = &self->scene.scene;
  float pixel[3] = {0.0f, 0.0f, 0.0f};
  uint32_t onScreen = 0;
  // Native: in canvas units, the scene anchored to match (support_core.h, supportCamMapPosToCanvas).
  support::supportCamMapPosToCanvas(position, pixel, &onScreen, 1);
  uiXuiElementSetPlacedOverWorld(scene->handle);
  const uint32_t remote = scene->user != uiSystemInstGetUserIndex() ? 1 : 0;
  const int32_t mayShow = uiGameCanShowBagButton(remote);
  if (onScreen != 0 && mayShow != 0) {
    float width = 0.0f;
    float height = 0.0f;
    uiXuiElementGetBounds(scene->handle, &width, &height);
    const ml::mlVec placed = {pixel[0] - width * 0.5f, pixel[1] - height, 0.0f};
    uiXuiElementSetPosition(scene->handle, &placed);
    XuiElementSetShow(scene->handle, 1);
    BagDisplay__SetButtonsEnabled(self->list, self->showButtons != 0 ? 1 : 0);
    return;
  }
  XuiElementSetShow(scene->handle, 0);
  if (mayShow == 0) {
    BagDisplay__SetButtonsEnabled(self->list, 0);
    self->list->holding = 0;
  }
}
DETIP_NATIVE(sub_825E1670, BagDisplay___MeSetButtonPosition);

// The bag's step callback (name proposed: BagDisplay::SelectEntry)(list, index, frames, repeat, bag): the bag's current
// item set, its colour shown on the bag's model and its tag remembered for the bag's shop (from 39).
void BagDisplay__SelectEntry([[maybe_unused]] uiXuiScrollyList_s* list, uint32_t index, [[maybe_unused]] uint32_t frames, [[maybe_unused]] uint32_t repeat, void* bag) {
  auto* avatar = static_cast<avatar::avatarInst_s*>(bag);
  entityAvatarPinataBagItem_s* entry = BagItem(avatar, index);
  BagOf(avatar)->currentItem = entry;
  entity::entityAvatarPinataBag_meSetModelColourDisplacement(avatar, entry);
  *uiGameGetLastBagItem(static_cast<uint32_t>(BagOf(avatar)->shop - kFirstBagShop)) = entry->tag;
}
DETIP_NATIVE(sub_825E1798, BagDisplay__SelectEntry);

// j_XuiClass_Scene__Close: a thunk to XuiClass_Scene::Close with every register passed on.
uint32_t BagDisplay__CloseThunk(uiXuiScene_s* scene) {
  return XuiClass_Scene__Close(scene);
}
DETIP_NATIVE(sub_825E1808, BagDisplay__CloseThunk);

}  // namespace detip::native::ui
