// ui_xui_class_pinata_scrollylist, native: XuiClassPinataScrollyList, a pinata scene with a scrolling rack of entries
// (each with three textures, a name and a price label), its arrows and the select, back and exit callbacks.

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/audio/audio.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kScrollyListScene = 98;     // the scene id the list's XuiClass_Scene_Pinata gets
constexpr int32_t kListAllocSize = 10;        // the blocks both lists grow by
constexpr uint32_t kAbilityNavigate = 2;      // the help bar's navigate ability

constexpr int32_t kStateIdle = 0;
constexpr int32_t kStateForward = 1;
constexpr int32_t kStateBack = 2;
constexpr int32_t kStateForwardHeld = 3;
constexpr int32_t kStateBackHeld = 4;
constexpr int32_t kStateWaiting = 5;

constexpr uint32_t kKeyDpadLeft = 22532;
constexpr uint32_t kKeyDpadRight = 22533;
constexpr uint32_t kKeyThumbLeft = 22562;
constexpr uint32_t kKeyThumbRight = 22563;

constexpr uint32_t kFinishedSelect = 1;       // what SelectPressed, BackPressed and ExitPressed tell the callback
constexpr uint32_t kFinishedBack = 2;
constexpr uint32_t kFinishedExit = 3;

constexpr uint32_t kMsgActionExecute = 295;   // a button's action: the action's id is the button
constexpr uint32_t kButtonNone = 220;         // the code taken when the message has no action
constexpr uint32_t kButtonSelect = 2;
constexpr uint32_t kButtonSelectPressed = 80;
constexpr uint32_t kButtonBackPressed = 81;
constexpr uint32_t kButtonExitPressed = 82;

constexpr float kVolume = 1.0f;               // 0x8215C734
constexpr float kNoFrames = 0.0f;             // 0x8215C724, the frames SetSelection tells the navigate callback

constexpr const char* kNavigateCue = "XACT_CUE_MENUTOOLS_SELECTITEM";  // 0x8214B8C8

// The timeline's named frames (0x82BA1480).
constexpr const char16_t* kFrameNames[] = {u"Rare_Idle_Begin", u"Rare_Idle_End", u"Rare_Forward_Begin", u"Rare_Forward_End", u"Rare_Back_Begin", u"Rare_Back_End"};

// The icon token expansion the list's html text gets (uiTextExpandIconTokens' last four arguments).
void ExpandIntoHtml(uiXuiHtmlText_s* html, const char16_t* text) {
  uiTextExpandIconTokens(html, text, 0, 1, 6, 1);
}

uiXuiScrollyList_s* ListOf(uiXuiScene_s* scene) {
  return reinterpret_cast<uiXuiScrollyList_s*>(scene);
}

// The entry at an index (the list's base plus the index's blocks, as the original computes it).
uiXuiScrollyListItem_s* ItemAt(const uiXuiScrollyList_s* self, uint32_t index) {
  return reinterpret_cast<uiXuiScrollyListItem_s*>(self->items.base.get() + static_cast<int32_t>(self->items.blockSize) * static_cast<int32_t>(index));
}

uiXuiScrollyListImages_s* RackAt(const uiXuiScrollyList_s* self, int32_t index) {
  return reinterpret_cast<uiXuiScrollyListImages_s*>(self->rack.base.get() + static_cast<int32_t>(self->rack.blockSize) * index);
}

uiXuiScrollyListItem_s* SelectedItem(const uiXuiScrollyList_s* self) {
  return ItemAt(self, self->selection);
}

// XuiElementPlayTimeline (the CXuiElement wrapper, inlined into OnInit): the element of the handle at `element` plays
// its timeline; nothing when the handle is not an element.
void PlayTimeline(const uiXuiHandle* element, int32_t start, int32_t initial, int32_t end, uint32_t loop, uint32_t recurse) {
  const uiXuiHandle handle = *element;
  if (handle == 0) {
    return;
  }
  const uiXuiClass_s* elementClass = uiXuiElementClass();
  if (elementClass == nullptr) {
    return;
  }
  const uiXuiHandle cast = uiXuiDynamicCast(handle, elementClass);
  if (cast == 0) {
    return;
  }
  void* object = nullptr;
  if (uiXuiObjectFromHandle(cast, &object) < 0 || object == nullptr) {
    return;
  }
  uiXuiElementPlayTimeline(cast, start, initial, end, loop, recurse);
}

// What SelectPressed, BackPressed and ExitPressed share: the callback told (kind 1, 2 or 3) about the selection's entry;
// the scene closes unless the callback says no.
uint32_t CallbackAndClose(uiXuiScrollyList_s* self, uint32_t kind) {
  const uint32_t selection = self->selection;
  const uiXuiScrollyListItem_s* item = ItemAt(self, selection);
  if (self->finished != nullptr) {
    const uint32_t result = self->finished(kind, selection, item->data);
    if (result == 0) {
      return result;
    }
  }
  return XuiClass_Scene__Close(&self->base.scene);
}

// The arrows enabled and shown, or disabled and hidden (the back arrow enabled by the items flag).
void ShowArrows(uiXuiScrollyList_s* self, uint32_t enable) {
  entity::XuiControlSetEnable2(self->arrowForward, enable);
  entity::XuiControlSetEnable2(self->arrowBack, self->hasItems);
  XuiElementSetShow(self->arrowForward, enable);
  XuiElementSetShow(self->arrowBack, enable);
}

// Whether a step may start: the list is on and has entries, and a held step is not under way unless forced.
bool CanStep(const uiXuiScrollyList_s* self, uint32_t force) {
  if (self->enabled == 0) {
    return false;
  }
  if (self->state != kStateIdle && self->holding == 0 && force == 0) {
    return false;
  }
  return self->items.listSize != 0;
}

// The selected entry shown: its name expanded into the html text and its label set. The original reads the label of
// a missing entry at guest address 148; natively it is 0.
void ShowEntry(uiXuiScrollyList_s* self, const uiXuiScrollyListItem_s* item) {
  uiXuiHtmlText_s* html = self->html;
  if (html != nullptr) {
    ExpandIntoHtml(html, item != nullptr ? item->name : u"");
  }
  XuiClassPinataScrollyList___MeSetLabelText(self, item != nullptr ? static_cast<uint32_t>(item->label) : 0u);
}

// The navigate callback told of a step onto `item` and its frames (from `frames`), its answer allowing navigation in
// the help bar. The original subtracts the frame words in 64 bits and stores the doubleword where the callback answers,
// so an unanswered callback leaves the difference's sign word there.
void NotifyStep(uiXuiScrollyList_s* self, const uiXuiScrollyListItem_s* item, const uiXuiScrollyListFrames_s& frames) {
  if (self->navigate == nullptr) {
    return;
  }
  const uint64_t difference = static_cast<uint64_t>(static_cast<uint32_t>(frames.end)) - static_cast<uint64_t>(static_cast<uint32_t>(frames.start));
  const int64_t count = static_cast<int32_t>(static_cast<uint32_t>(difference));
  uint32_t answer = static_cast<uint32_t>(static_cast<uint64_t>(count) >> 32);
  self->navigate(self, self->selection, static_cast<uint32_t>(difference), item->repeat, item->data, &answer, static_cast<float>(static_cast<double>(count)));
  if (self->base.abilities != nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityNavigate, answer);
  }
}

// The end of a step: the selected entry shown and the navigate callback told.
void FinishStep(uiXuiScrollyList_s* self, const uiXuiScrollyListFrames_s& frames) {
  const uiXuiScrollyListItem_s* item = SelectedItem(self);
  ShowEntry(self, item);
  NotifyStep(self, item, frames);
}

// One step on (forward) or back as _MeNavigateForward and MeNavigateBack take it once it may start (and as the input
// handlers inline it): held or not, the animation played, the selection moved with wrapping, the navigation finished
// (the appearance refreshed going back) and the step finished.
void Step(uiXuiScrollyList_s* self, bool forward, uint32_t held) {
  self->holding = held;
  if (forward) {
    self->state = held != 0 ? kStateForwardHeld : kStateForward;
  } else {
    self->state = held != 0 ? kStateBackHeld : kStateBack;
  }
  XuiClassPinataScrollyList___MePlayNavigateAnimAndSFX(self, forward ? 1u : 0u);
  if (forward) {
    const uint32_t next = self->selection + 1;
    self->selection = next;
    if (!(static_cast<int32_t>(self->items.listSize) > static_cast<int32_t>(next))) {
      self->selection = 0;
    }
  } else {
    const int32_t previous = static_cast<int32_t>(self->selection) - 1;
    self->selection = static_cast<uint32_t>(previous);
    if (previous < 0) {
      self->selection = static_cast<uint32_t>(self->items.listSize) - 1u;
    }
  }
  XuiClassPinataScrollyList___MeFinishNavigate(self);
  if (!forward) {
    XuiClassPinataScrollyList___MeRefreshListAppearance(self, 0);
  }
  FinishStep(self, forward ? self->forward : self->back);
}

bool IsLeftKey(uint32_t key) {
  return key == kKeyThumbLeft || key == kKeyDpadLeft;
}

bool IsRightKey(uint32_t key) {
  return key == kKeyThumbRight || key == kKeyDpadRight;
}

// A press or a held press of left (forward) or right (back): taken while the list is on, idle or holding, and has
// entries (`count`, read before). Any other key is not taken (0); otherwise 1.
uint32_t PressStep(uiXuiScrollyList_s* self, uint32_t key, uint32_t count, uint32_t held) {
  const bool left = IsLeftKey(key);
  if (!left && !IsRightKey(key)) {
    return 0;
  }
  if (self->enabled == 0) {
    return 1;
  }
  if (self->state != kStateIdle && self->holding == 0) {
    return 1;
  }
  if (count == 0) {
    return 1;
  }
  Step(self, left, held);
  return 1;
}

// The idle timeline played from its start (state 0).
void PlayIdle(uiXuiScrollyList_s* self) {
  self->state = kStateIdle;
  const int32_t start = self->idle.start;
  PlayTimeline(&self->base.scene.handle, start, start, self->idle.end, 1, 1);
}

// An arrow button's object (the button class ensured first); null when the handle has none.
uiXuiButton_s* ButtonObject(uiXuiHandle handle) {
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiButton_s*>(object);
}

}  // namespace

// The scrolly list's empty text (name proposed: XuiClassPinataScrollyList::GetEmptyText)(): L"". Also
// XuiClass_Scene_Pinata's slot +0x8C, so natively it takes the scene and ignores it.
const char16_t* XuiClassPinataScrollyList__GetEmptyText([[maybe_unused]] uiXuiScene_s* self) {
  return u"";
}
DETIP_NATIVE(sub_825C1EE8, XuiClassPinataScrollyList__GetEmptyText);

// The pinata scene's word at +468 (name proposed: XuiClassPinataScrollyList::GetField468)(this): its local player
// flag. Also XuiClass_Scene_Pinata's slot +0x98.
uint32_t XuiClassPinataScrollyList__GetField468(uiXuiScene_s* self) {
  return reinterpret_cast<const uiXuiScenePinata_s*>(self)->localPlayer;
}
DETIP_NATIVE(sub_825C1EF8, XuiClassPinataScrollyList__GetField468);

// XuiClassPinataScrollyList::CreateInstance(hObj, out): a new list: a pinata scene of id 98 with the list's fields.
// S_OK, or E_OUTOFMEMORY.
int32_t XuiClassPinataScrollyList__CreateInstance(uiXuiHandle object, void** out) {
  *out = nullptr;
  // Cleared, as every XUI class instance is natively (AllocInstance in ui_xui_ingame_avatar_support.h).
  uiXuiScrollyList_s* list = static_cast<uiXuiScrollyList_s*>(gl::glMemAllocCleared(sizeof(uiXuiScrollyList_s)));
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&list->base, kScrollyListScene);
  list->base.scene.vtable = XuiClassPinataScrollyListGetFuncs();
  list->arrowForward = 0;
  list->arrowBack = 0;
  list->textLabel = 0;
  list->label = 0;
  list->coin = 0;
  list->coinBg = 0;
  XuiClassPinataScrollyList__MeOnConstruct(list);
  list->base.scene.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C1F00, XuiClassPinataScrollyList__CreateInstance);

// XuiClassPinataScrollyList::XuiClassPinataScrollyList(this, scene): the list's own fields on a pinata scene. Returns
// this.
uiXuiScrollyList_s* XuiClassPinataScrollyList__XuiClassPinataScrollyList(uiXuiScrollyList_s* self, int32_t scene) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&self->base, scene);
  self->base.scene.vtable = XuiClassPinataScrollyListGetFuncs();
  self->arrowForward = 0;
  self->arrowBack = 0;
  self->textLabel = 0;
  self->label = 0;
  self->coin = 0;
  self->coinBg = 0;
  XuiClassPinataScrollyList__MeOnConstruct(self);
  return self;
}
DETIP_NATIVE(sub_825C1F98, XuiClassPinataScrollyList__XuiClassPinataScrollyList);

// XuiClassPinataScrollyList::OnDestroy(this): its html text's textures let go and the html text deleted, its items
// cleared, both lists destroyed and its focus handle given back.
void XuiClassPinataScrollyList__OnDestroy(uiXuiScrollyList_s* self) {
  XuiHTMLText___MeClearTextureCache(self->html);
  uiXuiHtmlText_s* html = self->html;
  if (html != nullptr) {
    uiXuiHtmlTextDestroy(html);
  }
  self->html = nullptr;
  XuiClassPinataScrollyList__ClearItems(self);
  ds::dsList2Destruct(&self->items);
  ds::dsList2Destruct(&self->rack);
  uiXuiScene_s* scene = &self->base.scene;
  if (scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
}
DETIP_NATIVE(sub_825C2440, XuiClassPinataScrollyList__OnDestroy);

// The label elements shown or hidden (name proposed: XuiClassPinataScrollyList::_MeShowLabel)(this, show): each of
// the price label, the coin and its background that is valid.
void XuiClassPinataScrollyList___MeShowLabel(uiXuiScrollyList_s* self, uint32_t show) {
  for (const uiXuiHandle element : {self->label, self->coin, self->coinBg}) {
    if (uiXuiHandleIsValid(element) != 0) {
      XuiElementSetShow(element, show);
    }
  }
}
DETIP_NATIVE(sub_825C24D8, XuiClassPinataScrollyList___MeShowLabel);

// XuiClassPinataScrollyList::SelectPressed(this): the select callback (1); the scene closes unless it says no.
uint32_t XuiClassPinataScrollyList__SelectPressed(uiXuiScrollyList_s* self) {
  return CallbackAndClose(self, kFinishedSelect);
}
DETIP_NATIVE(sub_825C27B0, XuiClassPinataScrollyList__SelectPressed);

// XuiClassPinataScrollyList::BackPressed(this): the back callback (2); the scene closes unless it says no.
uint32_t XuiClassPinataScrollyList__BackPressed(uiXuiScrollyList_s* self) {
  return CallbackAndClose(self, kFinishedBack);
}
DETIP_NATIVE(sub_825C2818, XuiClassPinataScrollyList__BackPressed);

// XuiClassPinataScrollyList::ExitPressed(this): the exit callback (3); the scene closes unless it says no.
uint32_t XuiClassPinataScrollyList__ExitPressed(uiXuiScrollyList_s* self) {
  return CallbackAndClose(self, kFinishedExit);
}
DETIP_NATIVE(sub_825C2880, XuiClassPinataScrollyList__ExitPressed);

// XuiClassPinataScrollyList::OnHoldEnd(this, hObj, key): a held left or right ends (the right ones only count while
// the list has items; without items every key does). Whether it was taken.
uint32_t XuiClassPinataScrollyList__OnHoldEnd(uiXuiScrollyList_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  if (key == kKeyThumbLeft || key == kKeyDpadLeft || self->hasItems == 0 || key == kKeyThumbRight || key == kKeyDpadRight) {
    self->holding = 0;
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_825C35F8, XuiClassPinataScrollyList__OnHoldEnd);

// XuiClassPinataScrollyList::AddItem(this, images, count, name, data, label): a new cleared entry with its name, data,
// label and `count` textures; the first item enables and shows the arrows. The index of the new entry.
int32_t XuiClassPinataScrollyList__AddItem(uiXuiScrollyList_s* self, const void* const* images, uint32_t count, const char16_t* name, void* data, int32_t label) {
  uiXuiScrollyListItem_s* item = static_cast<uiXuiScrollyListItem_s*>(ds::dsList2InsertAndClear(&self->items));
  if (name != nullptr && name[0] != 0) {
    libcmt::wcsncpy_s(item->name, kScrollyListNameSize, name, kScrollyListNameSize - 1);
  }
  item->data = data;
  item->label = label;
  for (int32_t index = 0; index < static_cast<int32_t>(count); ++index) {
    item->images[index] = images[index];
  }
  if (self->hasItems == 0) {
    self->hasItems = 1;
    ShowArrows(self, 1);
  }
  return static_cast<int32_t>(self->items.listSize) - 1;
}
DETIP_NATIVE(sub_825C3640, XuiClassPinataScrollyList__AddItem);

// XuiClassPinataScrollyList::ClearItems(this): every image of the rack emptied, the entries emptied, the html text
// blanked, the label reset to 0 (when its handle is valid) and the arrows disabled and hidden.
void XuiClassPinataScrollyList__ClearItems(uiXuiScrollyList_s* self) {
  char16_t* buffer = uiTextBuffer();
  const int32_t triples = static_cast<int32_t>(self->rack.listSize);
  for (int32_t index = 0; index < triples; ++index) {
    const uiXuiScrollyListImages_s* triple = RackAt(self, index);
    for (const uiXuiHandle image : triple->images) {
      buffer[0] = 0;
      uiXuiImageElementSetImagePath(image, buffer);
    }
  }
  self->items.listSize = 0;
  self->items.top = self->items.base;
  uiXuiHtmlText_s* html = self->html;
  self->state = kStateIdle;
  self->idleShown = 0;
  self->selection = 0;
  self->holding = 0;
  if (html != nullptr) {
    ExpandIntoHtml(html, u"");
  }
  if (uiXuiHandleIsValid(self->label) != 0) {
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%u", 0u);
    XuiTextElementSetText(&self->label, buffer);
  }
  self->hasItems = 0;
  ShowArrows(self, 0);
}
DETIP_NATIVE(sub_825C3720, XuiClassPinataScrollyList__ClearItems);

// XuiClassPinataScrollyList::MeOnConstruct(this): no state, items, selection, navigation or callback, and the two
// lists made (the rack's image triples and the entries).
void XuiClassPinataScrollyList__MeOnConstruct(uiXuiScrollyList_s* self) {
  self->state = kStateIdle;
  self->idleShown = 0;
  self->timeline = nullptr;
  self->selection = 0;
  self->navigatePending = 0;
  self->navigateTarget = 0;
  self->navigateSettle = 0;
  self->navigate = nullptr;
  self->holding = 0;
  self->hasItems = 0;
  ds::dsList2ConstructX(&self->rack, static_cast<int32_t>(sizeof(uiXuiScrollyListImages_s)), kListAllocSize, 0);
  ds::dsList2ConstructX(&self->items, static_cast<int32_t>(sizeof(uiXuiScrollyListItem_s)), kListAllocSize, 0);
}
DETIP_NATIVE(sub_825C3890, XuiClassPinataScrollyList__MeOnConstruct);

// The end of a navigation (name proposed: XuiClassPinataScrollyList::_MeFinishNavigate)(this): when a navigation to
// the current selection is pending in states 1 to 4, either the idle timeline plays (state 0) or the list waits in
// state 5; the navigation is then over.
void XuiClassPinataScrollyList___MeFinishNavigate(uiXuiScrollyList_s* self) {
  if (self->navigatePending == 0) {
    return;
  }
  const int32_t state = self->state;
  if (state <= kStateIdle || state > kStateBackHeld || self->navigateTarget != static_cast<int32_t>(self->selection)) {
    return;
  }
  if (self->navigateSettle != 0) {
    self->state = kStateIdle;
    const int32_t start = self->idle.start;
    PlayTimeline(&self->base.scene.handle, start, start, self->idle.end, 1, 1);
  } else {
    self->state = kStateWaiting;
  }
  self->navigateSettle = 0;
  self->navigatePending = 0;
  self->holding = 0;
}
DETIP_NATIVE(sub_825C3AE8, XuiClassPinataScrollyList___MeFinishNavigate);

// XuiClassPinataScrollyList::_MeSetLabelText(this, value): the label shows the number when its element is valid.
void XuiClassPinataScrollyList___MeSetLabelText(uiXuiScrollyList_s* self, uint32_t value) {
  if (uiXuiHandleIsValid(self->label) == 0) {
    return;
  }
  char16_t* buffer = uiTextBuffer();
  gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%u", value);
  XuiTextElementSetText(&self->label, buffer);
}
DETIP_NATIVE(sub_825C3F28, XuiClassPinataScrollyList___MeSetLabelText);

// XuiClassPinataScrollyList::_MeNavigateForward(this, held, force): one entry on (wrapping to the first), the forward
// animation played and the step finished.
void XuiClassPinataScrollyList___MeNavigateForward(uiXuiScrollyList_s* self, uint32_t held, uint32_t force) {
  if (!CanStep(self, force)) {
    return;
  }
  Step(self, true, held);
}
DETIP_NATIVE(sub_825C3978, XuiClassPinataScrollyList___MeNavigateForward);

// XuiClassPinataScrollyList::MeNavigateBack(this, held, force): one entry back (wrapping to the last), the back
// animation played, the list's appearance refreshed and the step finished.
void XuiClassPinataScrollyList__MeNavigateBack(uiXuiScrollyList_s* self, uint32_t held, uint32_t force) {
  if (!CanStep(self, force)) {
    return;
  }
  Step(self, false, held);
}
DETIP_NATIVE(sub_825C3B90, XuiClassPinataScrollyList__MeNavigateBack);

// XuiClassPinataScrollyList::_MePlayNavigateAnimAndSFX(this, forward): the forward or back timeline played once, and
// the navigate sound when the list plays sounds.
void XuiClassPinataScrollyList___MePlayNavigateAnimAndSFX(uiXuiScrollyList_s* self, uint32_t forward) {
  const uiXuiScrollyListFrames_s& frames = forward != 0 ? self->forward : self->back;
  const int32_t start = frames.start;
  PlayTimeline(&self->base.scene.handle, start, start, frames.end, 0, 1);
  if (self->playSound == 0) {
    return;
  }
  app::appScene_s* scene = uiXuiSystemGetSceneWorkspace(self->base.scene.system, 0);
  const uint32_t token = audio::audioCueIdGetToken(kNavigateCue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kVolume);
}
DETIP_NATIVE(sub_825C3D08, XuiClassPinataScrollyList___MePlayNavigateAnimAndSFX);

// XuiClassPinataScrollyList::OnInit(this, init): the callbacks and options from the init data, the timeline's named
// frames found, the label's html text made, the arrows set up (their visuals and keys when asked), the label and coin
// elements found, the rack's items and their three image elements gathered, the idle timeline started and navigation
// disallowed in the help bar. Returns 1.
uint32_t XuiClassPinataScrollyList__OnInit(uiXuiScrollyList_s* self, const uiXuiScrollyListInit_s* init) {
  uint32_t arrowKeys = 0;
  uint32_t showLabel = 0;
  if (init != nullptr) {
    self->navigate = init->navigate;
    self->finished = init->finished;
    self->select = init->select;
    self->base.scene.takesFocus = init->takesFocus;
    arrowKeys = init->arrowKeys;
    showLabel = init->showLabel;
    self->pressable = init->pressable;
  } else {
    self->pressable = 0;
  }
  const uiXuiHandle* handle = &self->base.scene.handle;
  int32_t* const frames[] = {&self->idle.start, &self->idle.end, &self->forward.start, &self->forward.end, &self->back.start, &self->back.end};
  for (uint32_t index = 0; index < 6; ++index) {
    uiXuiElementFindNamedFrame(*handle, kFrameNames[index], frames[index]);
  }
  self->playSound = 1;
  self->enabled = 1;
  uiXuiElementGetChildById(*handle, u"text_label", &self->textLabel);
  self->html = uiXuiHtmlTextCreate();
  // Retail quirk: without the html text the original writes the element at guest address 4116; natively it is skipped.
  if (self->html != nullptr) {
    uiXuiHtmlTextSetControl(self->html, self->textLabel);
  }
  if (self->html != nullptr) {
    ExpandIntoHtml(self->html, u"");
  }
  uiXuiElementGetChildById(*handle, u"button_forward", &self->arrowForward);
  uiXuiElementGetChildById(*handle, u"button_back", &self->arrowBack);
  uiXuiButton_s* forward = ButtonObject(self->arrowForward);
  uiXuiButton_s* back = ButtonObject(self->arrowBack);
  if (arrowKeys != 0) {
    XuiClass_Scene___MeSetProperty(&self->base.scene, self->arrowForward, u"Visual", u"finder_arrow_right");
    XuiClass_Scene___MeSetProperty(&self->base.scene, self->arrowBack, u"Visual", u"finder_arrow_left");
    XuiClass_Button_c__SetPressKey(forward, kKeyDpadLeft);
    XuiClass_Button_c__SetPressKey(back, kKeyDpadRight);
  }
  const uint32_t user = self->base.scene.user;
  uiXuiButtonSetUsesUser(forward, 1);
  uiXuiButtonSetUser(forward, user);
  uiXuiButtonSetUsesUser(back, 1);
  uiXuiButtonSetUser(back, self->base.scene.user);
  if (uiXuiElementGetChildById(*handle, u"itemPrice", &self->label) >= 0) {
    XuiClassPinataScrollyList___MeSetLabelText(self, 0);
  }
  uiXuiElementGetChildById(*handle, u"coin", &self->coin);
  uiXuiElementGetChildById(*handle, u"coin_bg", &self->coinBg);
  XuiClassPinataScrollyList___MeShowLabel(self, showLabel);
  uiXuiButtonSetRepeats(forward, 1);
  uiXuiButtonSetRepeats(back, 1);
  BagDisplay__SetButtonsEnabled(self, 0);
  uiXuiHandle rack = 0;
  uiXuiElementGetChildById(*handle, u"rack", &rack);
  char16_t* buffer = uiTextBuffer();
  for (int32_t item = 0;; ++item) {
    gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"item%i", item);
    uiXuiHandle itemElement = 0;
    if (uiXuiElementGetChildById(rack, buffer, &itemElement) < 0) {
      break;
    }
    uiXuiScrollyListImages_s* triple = static_cast<uiXuiScrollyListImages_s*>(ds::dsList2Insert(&self->rack));
    for (int32_t element = 0; element < static_cast<int32_t>(kScrollyListImages); ++element) {
      gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"element%i", element);
      uiXuiHandle image = 0;
      if (uiXuiElementGetChildById(itemElement, buffer, &image) >= 0) {
        triple->images[element] = image;
        buffer[0] = 0;
        uiXuiImageElementSetImagePath(image, buffer);
      } else {
        triple->images[element] = 0;
      }
    }
  }
  uiXuiTimeline_s* timeline = self->timeline;
  CXuiElement__GetTimeline(handle, &timeline);
  self->timeline = timeline;
  // XuiElementPlayTimeline, inlined: the idle animation from its start, looping.
  const int32_t start = self->idle.start;
  PlayTimeline(handle, start, start, self->idle.end, 1, 1);
  if (self->base.abilities != nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityNavigate, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_825C1FF8, XuiClassPinataScrollyList__OnInit);

// XuiClassPinataScrollyList::GameMessageHandler(this, msg): an action message (295) runs the select callback (button
// 2) or, while the list has items, Select, Back or Exit pressed (80 to 82), and is answered. Then the pinata scene's
// handler.
void XuiClassPinataScrollyList__GameMessageHandler(uiXuiScrollyList_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgActionExecute) {
    support::supportPinataMsgAction_s* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    const uint32_t selection = self->selection;
    const uiXuiScrollyListItem_s* item = ItemAt(self, selection);
    const uint32_t button = action->action != nullptr ? action->action->action : kButtonNone;
    bool handled = false;
    if (button == kButtonSelect) {
      if (self->select != nullptr) {
        self->select(selection, item->data);
      }
      handled = true;
    } else if (button >= kButtonSelectPressed && button <= kButtonExitPressed && self->hasItems != 0) {
      if (button == kButtonSelectPressed) {
        XuiClassPinataScrollyList__SelectPressed(self);
      } else if (button == kButtonBackPressed) {
        XuiClassPinataScrollyList__BackPressed(self);
      } else {
        XuiClassPinataScrollyList__ExitPressed(self);
      }
      handled = true;
    }
    if (handled) {
      action->answer = 1;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_825C2568, XuiClassPinataScrollyList__GameMessageHandler);

// XuiClassPinataScrollyList::SetSelection(this, index): the entry selected and shown (state 5), and the navigate
// callback told of it with no frames. The original leaves r5 (the frames word) and the answer word unset.
void XuiClassPinataScrollyList__SetSelection(uiXuiScrollyList_s* self, uint32_t index) {
  self->selection = index;
  self->state = kStateWaiting;
  const uiXuiScrollyListItem_s* item = ItemAt(self, index);
  ShowEntry(self, item);
  if (self->navigate == nullptr) {
    return;
  }
  uint32_t answer = 0;
  self->navigate(self, self->selection, 0, item->repeat, item->data, &answer, kNoFrames);
  if (self->base.abilities != nullptr) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->base, kAbilityNavigate, answer);
  }
}
DETIP_NATIVE(sub_825C28E8, XuiClassPinataScrollyList__SetSelection);

// XuiClassPinataScrollyList::OnTick(this): once the step's timeline is done (or the idle entry was not shown yet) the
// state moves on: idle shows its entry once, a step goes on while its entry asks to (else back to idle), a held step
// repeats while held. The original reads a missing timeline's state at guest address 4; natively it is not done.
void XuiClassPinataScrollyList__OnTick(uiXuiScrollyList_s* self) {
  const int32_t state = self->state;
  const bool timelineDone = state != kStateIdle && self->timeline != nullptr && uiXuiTimelineGetPlayState(self->timeline) == 1;
  if (!timelineDone && self->idleShown != 0) {
    return;
  }
  const uiXuiScrollyListItem_s* item = SelectedItem(self);
  // A step ends: it goes on while the entry asks to, else the list goes back to idle.
  const auto goOn = [&](bool forward) {
    if (item->repeat != 0) {
      if (forward) {
        XuiClassPinataScrollyList___MeNavigateForward(self, 0, 1);
      } else {
        XuiClassPinataScrollyList__MeNavigateBack(self, 0, 1);
      }
    } else {
      PlayIdle(self);
    }
  };
  // A held step repeats while the list is on and has entries.
  const auto repeat = [&](bool forward) {
    if (self->enabled != 0 && self->items.listSize != 0) {
      Step(self, forward, 1);
    }
  };
  switch (state) {
    case kStateIdle:
      XuiClassPinataScrollyList___MeRefreshListAppearance(self, 0);
      ShowEntry(self, item);
      self->idleShown = 1;
      NotifyStep(self, item, self->forward);
      break;
    case kStateForward:
      XuiClassPinataScrollyList___MeRefreshListAppearance(self, 1);
      goOn(true);
      break;
    case kStateBack:
      goOn(false);
      break;
    case kStateForwardHeld:
      XuiClassPinataScrollyList___MeRefreshListAppearance(self, 1);
      if (self->holding != 0) {
        repeat(true);
      } else {
        goOn(true);
      }
      break;
    case kStateBackHeld:
      if (self->holding != 0) {
        repeat(false);
      } else {
        goOn(false);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825C29C8, XuiClassPinataScrollyList__OnTick);

// XuiClassPinataScrollyList::OnPressing(this, hObj, key): on a pressable list with items and no navigation pending,
// left steps forward and right back. Whether the key was taken.
uint32_t XuiClassPinataScrollyList__OnPressing(uiXuiScrollyList_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  if (self->pressable == 0) {
    return 1;
  }
  const uint32_t count = self->items.listSize;
  if (count == 0 || self->hasItems == 0 || self->navigatePending != 0) {
    return 1;
  }
  return PressStep(self, key, count, 0);
}
DETIP_NATIVE(sub_825C2E00, XuiClassPinataScrollyList__OnPressing);

// XuiClassPinataScrollyList::OnPress(this, hObj, key): as OnPressing, for a list that is not pressable.
uint32_t XuiClassPinataScrollyList__OnPress(uiXuiScrollyList_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  if (self->pressable != 0) {
    return 1;
  }
  const uint32_t count = self->items.listSize;
  if (count == 0 || self->hasItems == 0 || self->navigatePending != 0) {
    return 1;
  }
  return PressStep(self, key, count, 0);
}
DETIP_NATIVE(sub_825C30B0, XuiClassPinataScrollyList__OnPress);

// XuiClassPinataScrollyList::OnHoldStart(this, hObj, key): holding left or right on a list with items starts a held
// step forward or back. Whether the key was taken.
uint32_t XuiClassPinataScrollyList__OnHoldStart(uiXuiScrollyList_s* self, [[maybe_unused]] uiXuiHandle object, uint32_t key) {
  const uint32_t count = self->items.listSize;
  if (count == 0 || self->hasItems == 0) {
    return 1;
  }
  return PressStep(self, key, count, 1);
}
DETIP_NATIVE(sub_825C3360, XuiClassPinataScrollyList__OnHoldStart);

// XuiClassPinataScrollyList::_MeRefreshListAppearance(this, force): the rack's image triples show their entries'
// textures, wrapping round the entries: from the middle triple on the selection and those after it, then backwards
// from the triple before the middle the entries before the selection. Skipped while a forward step plays unless
// forced. With fewer than two triples the original starts one triple before the rack; natively that triple is skipped.
void XuiClassPinataScrollyList___MeRefreshListAppearance(uiXuiScrollyList_s* self, uint32_t force) {
  if (force == 0) {
    const int32_t state = self->state;
    if (state == kStateForward || state == kStateForwardHeld) {
      return;
    }
  }
  const int32_t count = static_cast<int32_t>(self->items.listSize);
  if (count == 0) {
    return;
  }
  const int32_t triples = static_cast<int32_t>(self->rack.listSize);
  const int32_t middle = static_cast<int32_t>(self->rack.listSize >> 1) - 1;
  int32_t entry = static_cast<int32_t>(self->selection);
  for (int32_t index = middle; index < triples; ++index) {
    if (index >= 0) {
      const uiXuiScrollyListImages_s* triple = RackAt(self, index);
      const uiXuiScrollyListItem_s* item = ItemAt(self, static_cast<uint32_t>(entry));
      for (uint32_t image = 0; image < kScrollyListImages; ++image) {
        uiXuiSystemImageElementSetTexture(triple->images[image], item->images[image]);
      }
    }
    entry += 1;
    if (entry == count) {
      entry = 0;
    }
  }
  const int32_t selection = static_cast<int32_t>(self->selection);
  entry = selection == 0 ? count - 1 : selection - 1;
  for (int32_t index = middle - 1; index >= 0; --index) {
    const uiXuiScrollyListImages_s* triple = RackAt(self, index);
    const uiXuiScrollyListItem_s* item = ItemAt(self, static_cast<uint32_t>(entry));
    for (uint32_t image = 0; image < kScrollyListImages; ++image) {
      uiXuiSystemImageElementSetTexture(triple->images[image], item->images[image]);
    }
    entry -= 1;
    if (entry < 0) {
      entry = count - 1;
    }
  }
}
DETIP_NATIVE(sub_825C3DC8, XuiClassPinataScrollyList___MeRefreshListAppearance);

// The fields the list's owners read and write inline (AvatarFinder::OnTick and GameMessageHandler, the judge
// selection): the state (+472), the idle entry shown (+544), the held step word (+552), the selection (+560), the
// entries (+524, their count the half word at +540) and an entry's textures (+128, +132) and repeat word (+144).
int32_t uiXuiScrollyListGetState(const uiXuiScrollyList_s* list) {
  return list->state;
}

uint32_t uiXuiScrollyListIsFilled(const uiXuiScrollyList_s* list) {
  return list->idleShown;
}

uint32_t* uiXuiScrollyListPaging(uiXuiScrollyList_s* list) {
  return &list->holding;
}

uint32_t uiXuiScrollyListGetSelection(const uiXuiScrollyList_s* list) {
  return list->selection;
}

int32_t XuiClassPinataScrollyListGetItemCount(const uiXuiScrollyList_s* list) {
  return static_cast<int32_t>(list->items.listSize);
}

uiXuiScrollyListItem_s* XuiClassPinataScrollyListGetItemAt(uiXuiScrollyList_s* list, int32_t index) {
  return ItemAt(list, static_cast<uint32_t>(index));
}

// The list's scene and its fields the judge selection and the leaderboard read and write inline: its handle (+4), its
// system (+32), its user (the byte at +372), its id (+376), its forward and back arrows (+476, +480), its text label
// (+484), whether it has items (+548, which enables the back arrow), whether it plays its navigate sound (+556) and
// whether it takes input (+576).
uiXuiScenePinata_s* uiXuiScrollyListGetScene(uiXuiScrollyList_s* list) {
  return &list->base;
}

uiXuiHandle uiXuiScrollyListGetHandle(const uiXuiScrollyList_s* list) {
  return list->base.scene.handle;
}

uiXuiSystem_s* uiXuiScrollyListGetSystem(const uiXuiScrollyList_s* list) {
  return list->base.scene.system;
}

uint8_t uiXuiScrollyListGetUser(const uiXuiScrollyList_s* list) {
  return list->base.scene.user;
}

uint32_t uiXuiScrollyListGetSceneId(const uiXuiScrollyList_s* list) {
  return list->base.scene.id;
}

uiXuiHandle uiXuiScrollyListGetArrowUp(const uiXuiScrollyList_s* list) {
  return list->arrowForward;
}

uiXuiHandle uiXuiScrollyListGetArrowDown(const uiXuiScrollyList_s* list) {
  return list->arrowBack;
}

uiXuiHandle uiXuiScrollyListGetTextLabel(const uiXuiScrollyList_s* list) {
  return list->textLabel;
}

uint32_t* uiXuiScrollyListHasItems(uiXuiScrollyList_s* list) {
  return &list->hasItems;
}

uint32_t* uiXuiScrollyListPlaysSound(uiXuiScrollyList_s* list) {
  return &list->playSound;
}

uint32_t* uiXuiScrollyListEnabled(uiXuiScrollyList_s* list) {
  return &list->enabled;
}

// An entry's first texture (+0x80), what the judge selection swaps for its taken marker.
void XuiClassPinataScrollyListItemSetFirstImage(uiXuiScrollyListItem_s* item, const void* image) {
  item->images[0] = image;
}

void XuiClassPinataScrollyListItemSetImages(uiXuiScrollyListItem_s* item, const void* first, const void* second) {
  item->images[0] = first;
  item->images[1] = second;
}

// A gone entry keeps its place but is stepped over: its repeat word set, a step landing on it goes on.
void XuiClassPinataScrollyListItemSetGone(uiXuiScrollyListItem_s* item) {
  item->repeat = 1;
}

const uiXuiSceneFuncs_s* XuiClassPinataScrollyListGetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = uiXuiSceneFuncsDerive(XuiClass_Scene_PinataGetFuncs());
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return XuiClassPinataScrollyList__OnInit(ListOf(scene), static_cast<const uiXuiScrollyListInit_s*>(init)); };
    funcs->onDestroy = +[](uiXuiScene_s* scene) { XuiClassPinataScrollyList__OnDestroy(ListOf(scene)); };
    funcs->onTick = +[](uiXuiScene_s* scene, [[maybe_unused]] float seconds) { XuiClassPinataScrollyList__OnTick(ListOf(scene)); };
    // Slots +0x40 and +0x44 hold OnHoldStart and OnHoldEnd on the guest (the buttons call them with the button, key
    // and user); uiXuiSceneFuncs_s types them as answers of the scene alone, so they keep the pinata scene's until the
    // slot type takes the button's arguments.
    funcs->onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return XuiClassPinataScrollyList__OnPress(ListOf(scene), object, key); };
    funcs->onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, [[maybe_unused]] uint32_t user) { return XuiClassPinataScrollyList__OnPressing(ListOf(scene), object, key); };
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { XuiClassPinataScrollyList__GameMessageHandler(ListOf(scene), msg); };
    funcs->getEmptyText = XuiClassPinataScrollyList__GetEmptyText;
    funcs->getField468 = XuiClassPinataScrollyList__GetField468;
    return funcs;
  }();
  return table;
}

}  // namespace detip::native::ui
