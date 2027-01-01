#pragma once

// ui_xui_ingame journal core, native: what the journal's core pages share (stage 1 ui_xui_support_xui2_g2.h and the
// helpers the entry file inlines): their objects of a handle, the page view counts, the stats units they borrow, the
// journal's actions and the list classes' vtables and registration.

#include <algorithm>
#include <cstdint>
#include <initializer_list>

#include "core/native_alloc.h"
#include "game/stats/stats_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

// JournalAvatarViewer (936 bytes): an avatar viewer telling the page when it takes the focus.
struct JournalAvatarViewer_s {
  uiXuiAvatarViewer_s viewer;                    // +0x000
  Fn<uiXuiHyperListSelectionFunc> focusChanged;  // +0x3A0 null for none
  uint32_t unknown_3A4;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(JournalAvatarViewer_s) == 936);
#endif

// The full and the dimmed opacity of a journal cursor (1.0 at 0x8215C734, 0.65 at 0x82161190).
inline constexpr float kJournalCursorLit = 1.0f;
inline constexpr float kJournalCursorDimmed = 0.65f;
// The scale a cursor is wanted at over a list's selected unit (1.15 at 0x82161978).
inline constexpr float kJournalCursorScale = 1.15f;

// The loc section of a tag class: its inline name (32 byte names at 0x82BA3CE0, which meInitSundry lowers at boot, so
// "animal" and not "Animal": loctext keys are hashed case and all), or "Unknown" (0x8213F5FC) for class 46, none. (A
// copy of the names as the image holds them, capitals and all, was used until 2026-12-19, so no entry's info text was
// ever found.)
inline constexpr int32_t kJournalClassNone = 46;
inline const char* JournalClassSection(int32_t tagClass) {
  return tagClass != kJournalClassNone ? support::supportPinataTagClassGetTables()->inlineNames[tagClass] : "Unknown";
}

// The object of a handle as one of the journal's classes (the X::GetObjectFromHandle getters). The original looks the
// class and its base class up by name into its statics on the first call and never reads them; natively the lookups
// are left out and the object of the handle answered.
template <typename T>
T* JournalObjectOf(uiXuiHandle handle) {
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<T*>(object);
}

// A page view counted (the page's own count at +128 and the count every page shares at +244 of the current ui state).
inline void JournalCountPageView() {
  for (const uint32_t offset : {128u, 244u}) {
    if (int32_t* count = uiStateGetCounter(offset)) {
      ++*count;
    }
  }
}

// A page view taken back: the same counts lowered, neither below 0.
inline void JournalLowerPageView() {
  for (const uint32_t offset : {128u, 244u}) {
    int32_t* count = uiStateGetCounter(offset);
    if (count != nullptr && *count > 0) {
      --*count;
    }
  }
}

// The stats of a stats unit (meLoadStats), null for none.
inline stats::statsCommon_s* JournalStatsOf(const stats::statsManagerUnit_s* unit) {
  return unit != nullptr ? unit->common.get() : nullptr;
}

// A stats unit let go: its use count lowered. The original lowers it through a null unit too (writing guest address
// 8); natively a null unit is left alone.
inline void JournalReleaseStats(stats::statsManagerUnit_s* unit) {
  if (unit != nullptr) {
    --unit->refCount;
  }
}

// The id of the action an action message (295) carries; 220 for a message without one.
inline constexpr uint32_t kJournalMsgAction = 295;
inline constexpr uint32_t kJournalNoAction = 220;
inline uint32_t JournalActionOf(const obj::objMsg_s* msg) {
  const support::supportPinataActionExec_s* action = reinterpret_cast<const support::supportPinataMsgAction_s*>(msg)->action;
  return action != nullptr ? action->action : kJournalNoAction;
}

// An action message answered as handled (its +12).
inline void JournalActionHandled(obj::objMsg_s* msg) {
  reinterpret_cast<support::supportPinataMsgAction_s*>(msg)->answer = 1;
}

// The journal closed from a page: the close ability (194) taken away and the journal of the page's scene closed.
inline void JournalCloseFromPage(uiXuiScenePinata_s* page) {
  XuiClass_Scene_Pinata__ModifyAbility(page, 194, 0);
  uiSystemPinataCloseJournal(page->scene.system->scene, 1, 0);
}

// The item of a list at an index (the list's items, a block each).
inline uiXuiListItem_s* JournalListItemAt(const uiXuiList_s* list, uint32_t index) {
  const ds::dsList_s* items = list->items;
  return reinterpret_cast<uiXuiListItem_s*>(items->base.get() + items->blockSize * index);
}

// The selected link of a hyper list unit.
inline uiXuiHyperListLink_s* JournalSelectedLink(uiXuiHyperListUnit_s* unit) {
  return &unit->links[unit->selected];
}

// Whether a unit's selected link shows and leads somewhere (its +92 and +76).
inline bool JournalUnitIsLive(uiXuiHyperListUnit_s* unit) {
  const uiXuiHyperListLink_s* link = JournalSelectedLink(unit);
  return link->shown != 0 && link->kind != 0;
}

// A unit filled as one plain link of a kind with its data, shown or not (the inlined unit set up of the list fillers).
inline void JournalSetUnitLink(uiXuiHyperListUnit_s* unit, int32_t kind, int32_t data, int32_t shown) {
  uiXuiHyperListLink_s* link = &unit->links[0];
  link->kind = kind;
  link->data = data;
  link->shown = shown;
  link->gameId.key = 0xFF;
  link->gameId.id = 0;
  link->gameId.unknown_03 = 0;
  link->gameId.save = 0;
  unit->linkCount = std::max(unit->linkCount, 1u);
}

// The slots every journal page's vtable fills alike (their tables in the vtable dump): the scene's OnOpenShow and
// OnClosing, nothing when a transition in ends (nullsub_1), a key up let through (ReturnOne), and the focus changes
// and the named frame start answered with 0 (rex_Null).
inline void SetJournalPageSlots(uiXuiSceneFuncs_s* funcs) {
  funcs->onOpenStart = XuiClass_Scene__OnOpenShow;
  funcs->onCloseStart = XuiClass_Scene__OnClosing;
  funcs->onOpened = +[]([[maybe_unused]] uiXuiScene_s* scene) {};
  funcs->onNotifyKeyUp = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uiXuiHandle object, [[maybe_unused]] uint32_t key, [[maybe_unused]] uint32_t user) { return 1u; };
  funcs->onSetFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
  funcs->onKillFocus = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] uint32_t value) { return 0u; };
  funcs->onNamedFrameStart = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] const char16_t* name) { return 0u; };
}

// A class instance of the journal that is not a scene bound to its element, as BindSceneInstance does for a scene.
// Returns S_OK.
inline int32_t BindJournalInstance(uiXuiHandle* handle, void* instance, uiXuiHandle object, void** out) {
  *handle = object;
  *out = instance;
  return kXuiOk;
}

// A hyper list class's vtable (an arena object built once by its GetFuncs): a copy of the hyper list's, whose slots
// the class then overrides.
inline uiXuiHyperListFuncs_s* NewHyperListFuncs() {
  uiXuiHyperListFuncs_s* funcs = New<uiXuiHyperListFuncs_s>();
  *funcs = *XuiClassPinataHyperList_cGetFuncs();
  return funcs;
}

// A journal class that is not a scene registered: its base class's name, the object procedure every game class has,
// its CreateInstance and DestroyInstance. The original's lookups of the class and its base class into its statics are
// made and their answers dropped, as RegisterSceneClass does.
inline void RegisterJournalClass(const char16_t* name, const char16_t* baseName, uiXuiCreateInstanceFunc create, uiXuiDestroyInstanceFunc destroy) {
  uiXuiClassInfo_s info = {};
  info.name = name;
  info.baseName = baseName;
  info.objectProc = CXuiElementImplBase___ObjectProc;
  info.createInstance = create;
  info.destroyInstance = destroy;
  uiXuiClass_s* handle = nullptr;
  uiXuiRegisterClass(&info, &handle);
  uiXuiFindClass(name);
  uiXuiFindClass(baseName);
}

// A journal list class registered: an XuiList with the DestroyInstance the journal's lists share.
inline void RegisterJournalListClass(const char16_t* name, uiXuiCreateInstanceFunc create) {
  RegisterJournalClass(name, u"XuiList", create, JournalVillageGossipList__DestroyInstance);
}

}  // namespace detip::native::ui
