// ui_xui_ingame_avatar_info, native: AvatarInfo (scene 30), the info screen of an avatar under the cursor: a tab list
// (AvatarInfoTabList, its tabs in a dsList2_s of 88 byte entries) beside the AvatarInfoDisplay that shows the selected
// tab's page, the avatar's name in an html text, an avatar viewer, and the rename command.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/db/db_types.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/scene/scene_sfx.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_screen.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_screen_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 30;
constexpr uint32_t kTabEntryTextChars = 32;
constexpr float kHintOpacity = 0.65f;  // 0x3F266666

// The abilities the screen turns on and off.
constexpr uint32_t kAbilityLink = 80;
constexpr uint32_t kAbilityBack = 81;
constexpr uint32_t kAbilityClose = 82;
constexpr uint32_t kAbilityRenameCommand = 115;
constexpr uint32_t kAbilityRequirements = 116;
constexpr uint32_t kAbilityCycle = 117;
constexpr uint32_t kAbilityRename = 194;

// The ui game's can do counts: the open info screens (+8) and the shared one (+244) of the set in use.
constexpr uint32_t kCanDoOpenCount = 8;
constexpr uint32_t kCanDoSharedCount = 244;

// The player activity the screen sets while it is open.
constexpr uint32_t kActivityAvatarInfo = 10;

// The game messages the screen handles.
constexpr uint32_t kMsgJournalOpened = 294;  // its data: +0 117 for the avatar's journal entry
constexpr uint32_t kMsgAction = 295;         // its data points at the action, 220 without one; +12 handled
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgClose = 131;
constexpr uint32_t kMsgCloseUnless = 660;    // its data set keeps the screen (and clears handled)
constexpr uint32_t kMsgPromoted = 672;
constexpr uint32_t kMsgRenamed = 702;        // its data the player who renamed
constexpr uint32_t kJournalTagEntry = 117;
constexpr uint32_t kActionNone = 220;
constexpr uint32_t kSceneRequirements = 27;
constexpr uint32_t kJournalPageTag = 22;

// The player stats the screen asks for: the rename hint seen, the cloud icons of tabs 1 and 2, renames allowed.
constexpr uint32_t kStatRenameHint = 9114;
constexpr uint32_t kStatTabOne = 9204;
constexpr uint32_t kStatTabTwo = 9184;
constexpr uint32_t kStatRename = 9078;
constexpr uint32_t kAutoStatLighting = 21;
constexpr int32_t kSpeciesWithClouds = 65;
constexpr int32_t kPlayerStageRename = 2;

// The pip the rename hint shows (character table 383, entry 150), and the result that closes the screen.
constexpr uint32_t kCharacterHint = 383;
constexpr uint32_t kLineRenameHint = 150;
constexpr uint32_t kHintResultClose = 3;

uiXuiClassStatics_s g_viewerClass;   // 0x83D1F850, 0x83D1F7C4
uiXuiClassStatics_s g_displayClass;  // 0x83D1F9AC, 0x83D1F9A8
uiXuiClassStatics_s g_infoClass;     // 0x83D1FA04, 0x83D1FA00
uiXuiClassStatics_s g_tabListClass;  // 0x83D1FA0C, 0x83D1FA08

// The open avatar info screen (0x83DC35E0), null for none.
uiAvatarInfo_s* g_openAvatarInfo = nullptr;

// The tabs' name buffer (0x83A55070, 2048 characters).
char16_t g_tabText[kUiTextBufferSize];

// A game message with a pointer as its data (+4 on the guest): 294's data, 160's avatar and 702's player. The actions
// (295) and 660 are read through their senders' own layouts (supportPinataMsgAction_s and
// supportPinataMsgProposeAlertsBarSwitch_s): in the 64 bit layout the guest's common "+4 data, +12 handled" view puts
// the handled word past the end of the 16 byte 660 message, and writing it there cleared a word of the sender's stack
// frame (found by --pointer-debug).
struct uiAvatarInfoMsg_s {
  obj::objMsg_s head;
  Ptr<void> pointer;  // +4
};

cursor::cursorInst_s* CursorOf(const uiAvatarInfo_s* self) {
  return reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
}

entity::entityBodyPinataInst_s* BodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataInst_s*>(actor::ActorOf(avatar)->body.get());
}

void ModifyAbility(uiAvatarInfo_s* self, uint32_t ability, bool on) {
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, ability, on ? 1u : 0u);
}

// A command that only the local player's cursor gets: on when asked and the cursor is not a remote one.
bool LocalAnd(const uiAvatarInfo_s* self, bool on) {
  return on && cursor::cursorInstGetRemote(CursorOf(self)) == 0;
}

// A pinata not yet a resident: of tag class 0 or 2 with a body whose hidden flag is clear.
bool IsVisitor(avatar::avatarInst_s* avatar) {
  const int32_t kind = static_cast<int32_t>(avatar->_pinata.tagClass);
  if (kind != 0 && kind != 2) {
    return false;
  }
  const entity::entityBodyPinataInst_s* body = BodyOf(avatar);
  return body != nullptr && entity::entityBodyGetHidden(body) == 0;
}

// Whether the avatar can be named: no visitor and no pest.
bool CanRename(avatar::avatarInst_s* avatar) {
  if (IsVisitor(avatar)) {
    return false;
  }
  return support::supportPinataTagIsPest(avatar->_pinata.tag) == 0;
}

// The avatar's name copied into the shared text buffer and shown in the name text.
void ShowNameText(uiAvatarInfo_s* self, const char16_t* name) {
  char16_t* buffer = uiTextBuffer();
  libcmt::wcsncpy_s(buffer, kUiTextBufferSize, name, kUiTextBufferSize - 1);
  uiTextExpandIconTokens(self->nameText, buffer, 0, 1, 6, 1);
}

// The scene's focus handed back to the focus manager, when it has it.
void ReleaseFocus(uiAvatarInfo_s* self) {
  if (self->scene.scene.focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(self->scene.scene.system->focusManager, self->scene.scene.id);
    self->scene.scene.focusGiven = 0;
  }
}

// The button states of the info screen: on the tabs (the tab list focused, the page's buttons off) or on the page.
void SetOnPage(uiAvatarInfo_s* self, bool onPage) {
  const uiXuiHandle focused = onPage ? self->page->scene.scene.handle : self->tabList->hyper.list.handle;
  uiXuiElementSetFocus(focused, self->scene.scene.user);
  entity::XuiControlSetEnable(self->pageButton, onPage ? 0u : 1u);
  XuiElementSetShow(self->pageButton, onPage ? 0u : 1u);
  entity::XuiControlSetEnable(self->pageBack, onPage ? 0u : 1u);
  entity::XuiControlSetEnable(self->tabsButton, onPage ? 1u : 0u);
  XuiElementSetShow(self->tabsButton, onPage ? 1u : 0u);
  entity::XuiControlSetEnable(self->tabsBack, onPage ? 1u : 0u);
}

// Whether the unit's selected link shows and leads somewhere.
bool ListItemIsLive(const uiXuiHyperListUnit_s* unit) {
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  return link.shown != 0 && link.kind != 0;
}

// The page's CanBeSelected, through its table.
uint32_t PageCanBeSelected(uiAvatarInfoTab_s* page) {
  return reinterpret_cast<const uiAvatarInfoTabVtable_s*>(page->scene.scene.vtable.get())->canBeSelected(page);
}

// The tab of an entry block.
uiAvatarInfoTabEntry_s* TabAt(ds::dsList2_s* tabs, uint32_t index) {
  return reinterpret_cast<uiAvatarInfoTabEntry_s*>(tabs->base.get() + tabs->blockSize * index);
}

// The base list's do nothing slot (nullsub_1): the tab list's unit kill.
void NoKillUnit(void*, uiXuiHyperListUnit_s*, uiXuiListItem_s*, uint32_t) {}

// vtbl_AvatarInfoTabList: the hyper list's table with the journal option list's message map, the tab list's
// destructor, item count and unit fill.
const uiXuiHyperListFuncs_s* AvatarInfoTabListFuncs() {
  return ClassTable<uiXuiHyperListFuncs_s>([](uiXuiHyperListFuncs_s& table) {
    table = *XuiClassPinataHyperList_cGetFuncs();
    table.list.impl.dispatchMessageMap = JournalEntryOptionList__DispatchMessageMap;
    table.list.deletingDestructor = +[](void* list, uint32_t flags) -> void* { return AvatarInfoTabList__scalar_deleting_dtor(static_cast<uiAvatarInfoTabList_s*>(list), flags); };
    table.list.getItemCount = +[](void* list) { return static_cast<int32_t>(AvatarInfoTabList__GetItemCount(static_cast<uiAvatarInfoTabList_s*>(list))); };
    table.initHyperListUnit = +[](void* list, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return AvatarInfoTabList___MeInitHyperListUnit(static_cast<uiAvatarInfoTabList_s*>(list), unit, item, index); };
    table.killHyperListUnit = NoKillUnit;
  });
}

// vtbl_AvatarInfo: the pinata scene's table with the screen's message map, init, destroy, tick, open, closing, key up,
// focus and game message handler.
const uiXuiSceneFuncs_s* AvatarInfoFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = +[](void* scene, uiXuiMessage_s* msg) { return AvatarInfo__DispatchMessageMap(static_cast<uiAvatarInfo_s*>(scene), msg); };
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return AvatarInfo__OnInit(SceneAs<uiAvatarInfo_s>(scene), static_cast<const uiAvatarInfoInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { AvatarInfo__OnDestroy(SceneAs<uiAvatarInfo_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { AvatarInfo__OnTick(SceneAs<uiAvatarInfo_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { AvatarInfo__OnOpenShow(SceneAs<uiAvatarInfo_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t hide) { AvatarInfo__OnClosing(SceneAs<uiAvatarInfo_s>(scene), hide); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return static_cast<uint32_t>(AvatarInfo__OnPressing(SceneAs<uiAvatarInfo_s>(scene), object, key)); };
    table.onSetFocus = +[](uiXuiScene_s* scene, uint32_t) { return AvatarInfo__OnSetFocus(SceneAs<uiAvatarInfo_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AvatarInfo__GameMessageHandler(SceneAs<uiAvatarInfo_s>(scene), msg); };
  });
}

}  // namespace

// uiGameSetOpenAvatarInfo(info): the open avatar info screen kept (AvatarInfo::OnInit and OnDestroy write the word
// inline).
void uiGameSetOpenAvatarInfo(uiAvatarInfo_s* info) {
  g_openAvatarInfo = info;
}

// uiGameGetOpenAvatarInfo(): the open avatar info screen, null for none (pinatajuiceRenameAvatar reads the word inline).
uiAvatarInfo_s* uiGameGetOpenAvatarInfo() {
  return g_openAvatarInfo;
}

// XuiClassPinataAvatarViewer_c::GetObjectFromHandle(handle): the avatar viewer object of a handle.
uiXuiAvatarViewer_s* XuiClassPinataAvatarViewer_c__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiXuiAvatarViewer_s*>(ObjectOfClass(handle, g_viewerClass, u"XuiClassPinataAvatarViewer_c", u"XuiControl"));
}
DETIP_NATIVE(sub_825DD930, XuiClassPinataAvatarViewer_c__GetObjectFromHandle);

// AvatarInfoDisplay::_MeEnsureAvatarInfoDisplay(handle): the display object of a handle.
uiAvatarInfoDisplay_s* AvatarInfoDisplay___MeEnsureAvatarInfoDisplay(uiXuiHandle handle) {
  return static_cast<uiAvatarInfoDisplay_s*>(ObjectOfClass(handle, g_displayClass, u"AvatarInfoDisplay", u"XuiTabScene"));
}
DETIP_NATIVE(sub_825DD9A8, AvatarInfoDisplay___MeEnsureAvatarInfoDisplay);

// AvatarInfoTabList::CreateInstance(hObj, out): a new tab list with an empty list of 88 byte tabs. kXuiOk, or
// kXuiOutOfMemory.
int32_t AvatarInfoTabList__CreateInstance(uiXuiHandle object, void** out) {
  uiAvatarInfoTabList_s* list = AllocInstance<uiAvatarInfoTabList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &AvatarInfoTabListFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_comp_reqs_entry", kHyperListEntryNameChars - 1);
  auto* tabs = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(tabs, static_cast<int32_t>(sizeof(uiAvatarInfoTabEntry_s)), 7, 0);
  list->tabs = tabs;
  list->count = 0;
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825DDA20, AvatarInfoTabList__CreateInstance);

// AvatarInfo::CreateInstance(hObj, out): a new avatar info screen (scene 30). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarInfo__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarInfo_s>(object, out, kSceneId, AvatarInfoFuncs(), [](uiAvatarInfo_s* scene) {
    scene->viewer = 0;
    scene->speciesText = 0;
    scene->tabsButton = 0;
    scene->pageButton = 0;
    scene->tabsBack = 0;
    scene->pageBack = 0;
    scene->hint = 0;
    scene->selectedData = nullptr;
    scene->page = nullptr;
    scene->avatar = nullptr;
    scene->canAbility115 = 0;
    scene->canAbility80 = 0;
    scene->canAbility116 = 0;
  });
}
DETIP_NATIVE(sub_825DDAE0, AvatarInfo__CreateInstance);

// AvatarInfo::DispatchMessageMap(this, msg): a selection change of its own tab list goes to OnNotifySelChanged (any
// other list's is dropped), everything else to the scene's message map.
int32_t AvatarInfo__DispatchMessageMap(uiAvatarInfo_s* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify) {
    const auto* notify = static_cast<const uiXuiNotify_s*>(msg->data.get());
    if (notify->action == kXuiNotifySelChanged) {
      if (notify->source != self->tabList->hyper.list.handle) {
        return 0;
      }
      return static_cast<int32_t>(AvatarInfo__OnNotifySelChanged(self));
    }
  }
  return XuiClass_Scene__DispatchMessageMap(self, msg);
}
DETIP_NATIVE(sub_825DDB88, AvatarInfo__DispatchMessageMap);

// AvatarInfo::OnDestroy(this): the name text and the cursor freed, the open counts lowered, the current scene's sounds
// resumed, the player's activity ended and the hold on the cursor's view given back.
void AvatarInfo__OnDestroy(uiAvatarInfo_s* self) {
  uiGameSetOpenAvatarInfo(nullptr);
  XuiHTMLText___MeClearTextureCache(self->nameText);
  uiXuiHtmlText_s* html = self->nameText;
  if (html != nullptr) {
    uiXuiHtmlTextDestroy(html);
  }
  self->nameText = nullptr;
  JournalCursor_Delete(self->journalCursor);
  self->journalCursor = nullptr;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* own = uiGameCanDoGetCount(set, kCanDoOpenCount);
    if (*own > 0) {
      --*own;
    }
    int32_t* shared = uiGameCanDoGetCount(set, kCanDoSharedCount);
    if (*shared > 0) {
      --*shared;
    }
  }
  app::appScene_s* scene = app::appSceneGetCurrentScene();
  if (scene != nullptr) {
    scene::sceneSfxPause(app::appSceneGetSfx(scene), 0);
  }
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityAvatarInfo, 0);
  cursor::cursorInst_s* cursor = CursorOf(self);
  int32_t* held = cursor::cursorInstGetInfoViewHeld(cursor);
  if (*held != 0) {
    int32_t* holds = cursor::cursorInstGetHoldCount(cursor);
    const int32_t users = *holds;
    *held = 0;
    *holds = users - 1;
  }
}
DETIP_NATIVE(sub_825DE448, AvatarInfo__OnDestroy);

// AvatarInfo::OnSetFocus(this): the page button and back shown while the page has something to focus, the tabs'
// hidden. Returns 0.
uint32_t AvatarInfo__OnSetFocus(uiAvatarInfo_s* self) {
  uiAvatarInfoTab_s* page = self->page;
  uint32_t focusable = 0;
  if (page != nullptr) {
    focusable = PageCanBeSelected(page);
  }
  XuiElementSetShow(self->pageButton, focusable);
  entity::XuiControlSetEnable(self->pageButton, focusable);
  entity::XuiControlSetEnable(self->pageBack, focusable);
  XuiElementSetShow(self->tabsButton, 0);
  entity::XuiControlSetEnable(self->tabsButton, 0);
  entity::XuiControlSetEnable(self->tabsBack, 0);
  return 0;
}
DETIP_NATIVE(sub_825DE550, AvatarInfo__OnSetFocus);

// AvatarInfo::OnOpenShow(this): the scene shown; for an animal that can be named and a player who has not seen the
// rename hint (player stat 9114), the hint is played (pip table 383, entry 150) and the commands wait for it.
void AvatarInfo__OnOpenShow(uiAvatarInfo_s* self) {
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
  if (self->avatarKind != 1 || !CanRename(self->avatar)) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRenameHint, player::playerInstGetCurrentPlayer()) == 0) {
    return;
  }
  game::gameEventSendCharacterFromTablePipCallback(kCharacterHint, kLineRenameHint, 0, CursorOf(self), 0, meRenameHintFinishedCallback, self, 0xFFFFFFFFu);
  AvatarInfo__EnableCommands(self, 0);
}
DETIP_NATIVE(sub_825DE5F8, AvatarInfo__OnOpenShow);

// AvatarInfo::OnClosing(this, hide): a rename in progress given up, the hint hidden when the scene hides, and the
// scene's focus handle taken off the focus manager.
void AvatarInfo__OnClosing(uiAvatarInfo_s* self, uint32_t hide) {
  if (self->renaming != 0) {
    self->renaming = 0;
    ModifyAbility(self, kAbilityRename, true);
  }
  if (hide != 0) {
    XuiElementSetShow(self->hint, 0);
  }
  if (self->scene.scene.takesFocus != 0 && self->scene.scene.focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(self->scene.scene.system->focusManager, self->scene.scene.id);
    self->scene.scene.focusGiven = 0;
  }
}
DETIP_NATIVE(sub_825DE6E8, AvatarInfo__OnClosing);

// AvatarInfo::OnTick(this, seconds): a finished rename shows the new name and gives the rename ability back; the tabs'
// cursor ticks.
void AvatarInfo__OnTick(uiAvatarInfo_s* self, float seconds) {
  if (self->renaming != 0 && uiGameAvatarRenameTick(self->avatar) != 0) {
    AvatarInfo___MeShowName(self);
    ModifyAbility(self, kAbilityRename, true);
    self->renaming = 0;
  }
  JournalCursor__Tick(self->journalCursor, seconds);
}
DETIP_NATIVE(sub_825DE768, AvatarInfo__OnTick);

// AvatarInfo::_MeShowName(this) (name proposed): the animal's own name, or its species name, in the name text; a
// helper's name too, with the species shown beside it unless the two are the same.
void AvatarInfo___MeShowName(uiAvatarInfo_s* self) {
  const int32_t kind = self->avatarKind;
  if (kind == 1) {
    avatar::avatarInst_s* avatar = self->avatar;
    const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(avatar));
    if (name == nullptr) {
      name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
    }
    ShowNameText(self, name);
    return;
  }
  if (kind != 2) {
    return;
  }
  avatar::avatarInst_s* avatar = self->avatar;
  const char16_t* name = pinatajuice::JuiceOf(avatar)->userDefinedName;
  if (name == nullptr) {
    name = pinataobj::pinataobjGetLocName(avatar->_pinata.tag);
  }
  ShowNameText(self, name);
  const char16_t* species = pinataobj::pinataobjGetLocName(self->avatar->_pinata.tag);
  if (libcmt::wcscoll(uiTextBuffer(), species) == 0) {
    XuiElementSetShow(self->speciesText, 0);
    return;
  }
  uiSetText(self->speciesText, species);
}
DETIP_NATIVE(sub_825DE7E8, AvatarInfo___MeShowName);

// AvatarInfo::OnNotifySelChanged(this): the selected tab's actions set (20, or 21 to 23 for tabs 2, 3 and 7), its page
// shown in the display, and the page button shown and focused while the page has something to focus. Returns 0.
uint32_t AvatarInfo__OnNotifySelChanged(uiAvatarInfo_s* self) {
  const int32_t selected = XuiContainerGetCurSel(self->tabList->hyper.list.handle);
  if (selected == -1) {
    return 0;
  }
  const ds::dsList_s* items = self->tabList->hyper.list.items;
  const auto* item = reinterpret_cast<const uiXuiListItem_s*>(items->base.get() + items->blockSize * static_cast<uint32_t>(selected));
  const uint32_t tab = static_cast<const uiAvatarInfoTabEntry_s*>(uiXuiListItemGetHyperUnit(item)->data.pointer.get())->id;
  const uiXuiHandle displayObject = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, self->displayHandle);
  uiAvatarInfoDisplay_s* display = AvatarInfoDisplay___MeEnsureAvatarInfoDisplay(displayObject);
  uint32_t actions = 20;
  if (tab == 2) {
    actions = 21;
  } else if (tab == 3) {
    actions = 22;
  } else if (tab == 7) {
    actions = 23;
  }
  // Stage 1 passes two more words (1, 0), which the native _MeSetActions does not take.
  XuiClass_Scene_Pinata___MeSetActions(&self->scene, actions);
  uiAvatarInfoTab_s* page = AvatarInfoDisplay__GotoTab(display, tab);
  self->page = page;
  const uint32_t focusable = PageCanBeSelected(page);
  XuiElementSetShow(self->pageButton, focusable);
  entity::XuiControlSetEnable(self->pageButton, focusable);
  if (focusable != 0) {
    uiXuiElementSetFocus(self->scene.scene.handle, self->scene.scene.user);
  }
  return 0;
}
DETIP_NATIVE(sub_825DEE40, AvatarInfo__OnNotifySelChanged);

// AvatarInfo::SetCursorStuff(this, item, unit, position, width, height, rotation): the tabs' cursor sent to the
// selected link's control (lit while the link is live), the pending hint shown, and the link ability (80) on while the
// link is live for a local cursor.
void AvatarInfo__SetCursorStuff(uiAvatarInfo_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const bool live = ListItemIsLive(unit);
  JournalCursor_s* cursor = self->journalCursor;
  if (cursor != nullptr) {
    const uint32_t target = static_cast<uint32_t>(unit->links[unit->selected].data);
    JournalCursor__SetWanted(cursor, 0, target, position, width, height, rotation, 1.0f, live ? 1u : 0u, self->hintPending, 1);
    if (self->hintPending != 0) {
      XuiElementSetShow(self->hint, 1);
      self->hintPending = 0;
    }
  }
  self->selectedData = cursor != nullptr && live ? unit : nullptr;
  ModifyAbility(self, kAbilityLink, LocalAnd(self, live));
}
DETIP_NATIVE(sub_825DEF48, AvatarInfo__SetCursorStuff);

// AvatarInfo::_MeRefreshRenameButton(this): the rename command (115) on for an avatar that can be named (a helper
// always), while the ui's player is in stage 2 and the cursor is local.
void AvatarInfo___MeRefreshRenameButton(uiAvatarInfo_s* self) {
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  bool renamable = false;
  const int32_t kind = self->avatarKind;
  if (kind == 2) {
    renamable = true;
  } else if (kind == 1) {
    renamable = CanRename(self->avatar);
  }
  const int32_t stage = player != nullptr ? player::playerInstGetStage(player) : 0;
  ModifyAbility(self, kAbilityRenameCommand, LocalAnd(self, stage == kPlayerStageRename && renamable));
}
DETIP_NATIVE(sub_825DF468, AvatarInfo___MeRefreshRenameButton);

// AvatarInfoTabList::scalar_deleting_dtor(this, flags): the tabs destroyed and freed, then the XuiClassList_c part
// (its items freed), and the list freed when bit 0 of flags is set. Returns this.
uiAvatarInfoTabList_s* AvatarInfoTabList__scalar_deleting_dtor(uiAvatarInfoTabList_s* self, uint32_t flags) {
  self->hyper.list.vtable = &AvatarInfoTabListFuncs()->list;
  ds::dsList2_s* tabs = self->tabs;
  ds::dsList2Destruct(tabs);
  FreeInstance(tabs);
  ds::dsList_s* items = self->hyper.list.items;
  self->tabs = nullptr;
  self->hyper.list.vtable = XuiClassList_cGetFuncs();
  self->count = 0;
  FreeInstance(items);
  self->hyper.list.items = nullptr;
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_825DF580, AvatarInfoTabList__scalar_deleting_dtor);

// AvatarInfoTabList::_MeInitHyperListUnit(this, unit, item, index): the list item of tab `index` gets a new html text of
// the tab's name, the unit one empty link, and the item the tab's icons. Returns 1.
uint32_t AvatarInfoTabList___MeInitHyperListUnit(uiAvatarInfoTabList_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  uiAvatarInfoTabEntry_s* tab = TabAt(self->tabs, index);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, tab->text, 0, 0, 8, 0);
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 0;
  link.data = 1;
  link.shown = 0;
  link.gameId.key = 0xFF;
  link.gameId.id = 0;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  if (static_cast<int32_t>(unit->linkCount) < 1) {
    unit->linkCount = 1;
  }
  uiXuiClassListItemSetImage(item, 0, tab->icon);
  uint64_t selectedIcon = 0;
  std::memcpy(&selectedIcon, tab->selectedIcon, sizeof(selectedIcon));
  if (selectedIcon != 0) {
    uiXuiClassListItemSetImage(item, 1, tab->selectedIcon);
  }
  unit->data.pointer = tab;
  if (unit->links[0].shown != 0) {
    unit->selected = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_825DF608, AvatarInfoTabList___MeInitHyperListUnit);

// AvatarInfoTabList::GetItemCount(this): the number of tabs.
uint32_t AvatarInfoTabList__GetItemCount(uiAvatarInfoTabList_s* self) {
  return self->count;
}
DETIP_NATIVE(sub_825DF6F0, AvatarInfoTabList__GetItemCount);

// AvatarInfoTabList::AddTab(this, id, text, icon, selectedIcon): a tab added (its selected icon cleared when there is
// none) and its item inserted at the end of the list. Returns XuiListInsertItems's answer.
int32_t AvatarInfoTabList__AddTab(uiAvatarInfoTabList_s* self, uint32_t id, const char16_t* text, const uint8_t* icon, const uint8_t* selectedIcon) {
  auto* tab = static_cast<uiAvatarInfoTabEntry_s*>(ds::dsList2Insert(self->tabs));
  tab->id = id;
  if (tab->icon != icon) {
    std::memcpy(tab->icon, icon, sizeof(tab->icon));
  }
  if (selectedIcon == nullptr) {
    std::memset(tab->selectedIcon, 0, sizeof(tab->selectedIcon));
  } else if (tab->selectedIcon != selectedIcon) {
    std::memcpy(tab->selectedIcon, selectedIcon, sizeof(tab->selectedIcon));
  }
  libcmt::wcsncpy_s(tab->text, kTabEntryTextChars, text, kTabEntryTextChars - 1);
  const uint32_t count = self->count;
  const ds::dsList_s* items = self->hyper.list.items;
  const uiXuiHandle handle = self->hyper.list.handle;
  self->hyper.list.inserting = 1;
  self->count = count + 1;
  const int32_t result = XuiListInsertItems(handle, static_cast<int32_t>(items->listSize), 1);
  self->hyper.list.inserting = 0;
  return result;
}
DETIP_NATIVE(sub_825DF6F8, AvatarInfoTabList__AddTab);

// AvatarInfoTabList_meSelectionChangeCallback(list, item, unit, position, width, height, rotation): the AvatarInfo that
// owns the list (the list's parent) moves its cursor through SetCursorStuff.
void AvatarInfoTabList_meSelectionChangeCallback(uiXuiHandle list, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  auto* info = static_cast<uiAvatarInfo_s*>(ObjectOfClass(parent, g_infoClass, u"AvatarInfo", u"XuiScene"));
  AvatarInfo__SetCursorStuff(info, item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_825DF818, AvatarInfoTabList_meSelectionChangeCallback);

// j_AvatarInfo__SetCursorStuff: a thunk to SetCursorStuff, the pages' callback.
void j_AvatarInfo__SetCursorStuff(uiAvatarInfo_s* self, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  AvatarInfo__SetCursorStuff(self, item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_825DF8C8, j_AvatarInfo__SetCursorStuff);

// uiXuiIngameAvatarInfoRegisterClasses(): AvatarInfo over XuiScene and AvatarInfoTabList over XuiList registered, then
// the display's classes.
void uiXuiIngameAvatarInfoRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"AvatarInfo", u"XuiScene", AvatarInfo__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_infoClass},
      {u"AvatarInfoTabList", u"XuiList", AvatarInfoTabList__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_tabListClass},
  };
  RegisterClasses(classes);
  uiXuiIngameAvatarInfoDisplayRegisterClasses();
}
DETIP_NATIVE(sub_825DF8D0, uiXuiIngameAvatarInfoRegisterClasses);

// AvatarInfo::EnableCommands(this, enable): the commands on or off. Turning them off first records which ones the scene
// allows (its abilities 115, 80 and 116); turning them on restores those.
void AvatarInfo__EnableCommands(uiAvatarInfo_s* self, uint32_t enable) {
  if (enable == 0) {
    const uint32_t* source = self->scene.abilities;
    self->canAbility115 = source != nullptr ? source[kAbilityRenameCommand] : 0u;
    self->canAbility80 = source != nullptr ? source[kAbilityLink] : 0u;
    self->canAbility116 = source != nullptr ? source[kAbilityRequirements] : 0u;
  }
  const bool on = enable != 0;
  ModifyAbility(self, kAbilityCycle, LocalAnd(self, on));
  ModifyAbility(self, kAbilityLink, on && self->canAbility80 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityRequirements, on && self->canAbility116 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityRenameCommand, on && self->canAbility115 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityBack, on);
  ModifyAbility(self, kAbilityClose, on);
}
DETIP_NATIVE(sub_825DFA08, AvatarInfo__EnableCommands);

// meRenameHintFinishedCallback(this, result, value): the rename hint's pip closed: result 3 closes the screen, anything
// else gives the commands back.
void meRenameHintFinishedCallback(void* context, uint32_t result, uint32_t value) {
  auto* self = static_cast<uiAvatarInfo_s*>(context);
  if (result == kHintResultClose) {
    XuiClass_Scene__Close(&self->scene.scene);
    return;
  }
  ModifyAbility(self, kAbilityCycle, LocalAnd(self, true));
  ModifyAbility(self, kAbilityLink, self->canAbility80 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityRequirements, self->canAbility116 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityRenameCommand, self->canAbility115 != 0 && LocalAnd(self, true));
  ModifyAbility(self, kAbilityBack, true);
  ModifyAbility(self, kAbilityClose, true);
}
DETIP_NATIVE(sub_825DFB88, meRenameHintFinishedCallback);

// AvatarInfo_meAvatarViewerCreatedAvatarCallback(viewer, this): the viewer's new avatar takes the animal's appearance;
// a visitor shows unshaded, every other animal shaded with its colour displacement.
void AvatarInfo_meAvatarViewerCreatedAvatarCallback(uiXuiHandle viewerHandle, void* user) {
  auto* self = static_cast<uiAvatarInfo_s*>(user);
  avatar::avatarInst_s* avatar = self->avatar;
  if (avatar == nullptr || support::supportPinataTagClassify(avatar->_pinata.tag) != 0) {
    return;
  }
  uiXuiAvatarViewer_s* viewer = XuiClassPinataAvatarViewer_c__GetObjectFromHandle(self->viewer);
  avatar::avatarInst_s* shown = viewer->avatar;
  if (shown != nullptr) {
    support::supportPinataAnimalCopyAppearance(self->avatar, shown);
  }
  avatar::avatarInst_s* animal = self->avatar;
  const bool displaced = !IsVisitor(animal);
  const float shade = displaced ? 0.0f : 1.0f;
  avatar::avatarInst_s* model = viewer->avatar;
  if (model != nullptr) {
    model::modelInst_s* instance = model->_model.draw;
    if (instance != nullptr) {
      avatar::glModelSetShade(instance, shade);
    }
  }
  if (!displaced) {
    return;
  }
  // Retail quirk: an animal without a body reads its colour through the null body (guest address 2948); natively it
  // takes none.
  const entity::entityBodyPinataInst_s* body = BodyOf(self->avatar);
  if (body == nullptr) {
    return;
  }
  const int32_t colour = entity::entityBodyGetColourDisplacement(body);
  if (colour >= 0) {
    XuiClassPinataAvatarViewer_c__SetColourDisplacement(viewer, static_cast<uint32_t>(colour));
  }
}
DETIP_NATIVE(sub_825DFC98, AvatarInfo_meAvatarViewerCreatedAvatarCallback);

// AvatarInfo::OnPressing(this, object, button): the face buttons, the triggers (22544, 22545) and 22549 are left to
// others; any other press on the open screen moves between the tabs (the tabs button or its back) and the page (the
// page button or its back), with the ui's short down sound. Handled.
int32_t AvatarInfo__OnPressing(uiAvatarInfo_s* self, uiXuiHandle object, uint32_t button) {
  const uint32_t key = button - 22528;
  if (key <= 3 || key == 16 || key == 17 || key == 21) {
    return 0;
  }
  if (self->scene.scene.state != 0) {
    return 1;
  }
  bool onPage = false;
  if (object == self->tabsButton || object == self->tabsBack) {
    onPage = false;
  } else if (object == self->pageButton || object == self->pageBack) {
    onPage = true;
  } else {
    return 1;
  }
  SetOnPage(self, onPage);
  uiSystemPinataPlayShortDownSfx(uiXuiSystemGetSceneWorkspace(self->scene.scene.system, 1));
  return 1;
}
DETIP_NATIVE(sub_825DE908, AvatarInfo__OnPressing);

// AvatarInfo::GameMessageHandler(this, msg): the avatar's journal entry opened (294) shows it in the journal; the
// avatar gone (160) or 131 closes the screen; the actions (295) open the selected link's journal page (80), close it
// (81, 82), start a rename (115) or open the requirements scene (116, scene 27); 660 closes it unless asked to stay,
// 672 takes the focus back once shown, and a rename by the ui's player (702) refreshes the rename button. Then the
// pinata scene's handler.
void AvatarInfo__GameMessageHandler(uiAvatarInfo_s* self, obj::objMsg_s* msg) {
  auto* message = reinterpret_cast<uiAvatarInfoMsg_s*>(msg);
  const uint32_t id = msg->id;
  bool close = false;
  if (id == kMsgJournalOpened) {
    const auto* data = static_cast<const uint32_t*>(message->pointer.get());
    if (data != nullptr && data[0] == kJournalTagEntry && self->avatar != nullptr) {
      ReleaseFocus(self);
      uiSystemPinataShowJournalEntryForTag(self->scene.scene.system->scene, self->scene.scene.id, self->avatar->_pinata.tag, kJournalPageTag);
    }
  } else if (id == kMsgAvatarGone) {
    if (message->pointer.get() == self->avatar.get()) {
      self->avatar = nullptr;
      close = true;
    }
  } else if (id == kMsgClose) {
    close = true;
  } else if (id == kMsgAction) {
    auto* choice = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    const uint32_t action = choice->action != nullptr ? choice->action->action : kActionNone;
    switch (action) {
      case kAbilityLink:
        if (self->selectedData != nullptr) {
          ReleaseFocus(self);
          uiSystemPinataOpenJournalPageForHyperListUnit(self->selectedData, self->scene.scene.id, static_cast<uint32_t>(self->avatar->_pinata.tag));
        }
        break;
      case kAbilityBack:
      case kAbilityClose:
        XuiClass_Scene__Close(&self->scene.scene);
        choice->answer = 1;
        break;
      case kAbilityRenameCommand: {
        avatar::avatarInst_s* avatar = self->avatar;
        if (avatar != nullptr && uiGameAvatarRenameStart(avatar) != 0) {
          self->renaming = 1;
          XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityRename, 0);
        }
        break;
      }
      case kAbilityRequirements: {
        uiXuiSceneCreateInit_s init{};
        init.data = nullptr;
        init.rendersToTexture = 0;
        init.owner = self->scene.scene.owner;
        init.parent = self->scene.scene.id;
        init.user = self->scene.scene.user;
        uiXuiHandle created = 0;
        const uint32_t scene = XuiSystem_c__CreateScene(self->scene.scene.system, kSceneRequirements, &created, &init, 0, 0);
        XuiClass_Scene__NavigateToScene(&self->scene.scene, scene);
        XuiClass_Scene___MePlayNamedFrames(&self->scene.scene, self->scene.scene.handle, u"TransBackFrom", u"EndTransBackFrom", 0);
        break;
      }
      default:
        break;
    }
  } else if (id == kMsgCloseUnless) {
    auto* closeUnless = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (closeUnless->a == 0) {
      close = true;
    } else {
      closeUnless->accepted = 0;
    }
  } else if (id == kMsgPromoted) {
    XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal(&self->scene, msg);
    if (self->scene.scene.focusGiven != 0 && uiXuiElementIsShown(self->scene.scene.handle) != 0) {
      uiXuiElementSetFocus(self->tabList->hyper.list.handle, self->scene.scene.user);
    }
  } else if (id == kMsgRenamed) {
    if (message->pointer.get() == player::playerInstGetCurrentPlayer()) {
      AvatarInfo___MeRefreshRenameButton(self);
    }
  }
  if (close) {
    XuiClass_Scene__Close(&self->scene.scene);
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825DEAC0, AvatarInfo__GameMessageHandler);

// AvatarInfo::_MeUpdateInterfaceWithItems(this, aid): the tab list refilled from the avatar info params asset `aid` (a
// uimenuitems asset, db::dbUIMenuItems_s; stage 1 stepped its op codes by size to the Null one): each item becomes a
// tab, its id the item's type, its icon the item's texture, named from the avatar info loc text by its loctextEntry. Tab 1 shows unless the just for fun view is up and the
// avatar is no visitor; tabs 2 to 6 skip visitors and, for an animal species, pests; tab 1 gets the cloud icon once the
// player has player stat 9204, and tab 2 for species 65 once it has stat 9184. Species 65 past its visit with stat 9184
// then opens on its second tab, that page's instance hidden. Ends with OnNotifySelChanged, whose answer it gives.
uint32_t AvatarInfo___MeUpdateInterfaceWithItems(uiAvatarInfo_s* self, const char* aid) {
  uint8_t icon[8];
  uint8_t iconAid[8];
  uint8_t locText[8];
  char cloudAid[game::kAidTextChars];
  char tag[256];
  const auto* params = static_cast<const db::dbUIMenuItems_s*>(asset::assetManOpen(aid));
  game::gameAssetRefGetAid("avatarinfo_loctext", locText);
  uiAvatarInfoTabList_s* list = self->tabList;
  const int32_t items = static_cast<int32_t>(list->hyper.list.items->listSize);
  if (items > 0) {
    XuiListDeleteItems(list->hyper.list.handle, 0, items);
  }
  for (const db::dbUIMenuItem_s& entry : params->items) {
    std::memcpy(iconAid, entry.texture, sizeof(iconAid));
    std::memset(icon, 0, sizeof(icon));
    bool cloud = false;
    bool add = true;
    const uint32_t id = static_cast<uint32_t>(entry.type);
    avatar::avatarInst_s* avatar = self->avatar;
    if (id == 1) {
      const int32_t secondView = player::playerInstGetJustForFunFlag();
      add = IsVisitor(avatar) || secondView == 0;
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTabOne, player::playerInstGetCurrentPlayer()) != 0) {
        cloud = true;
      }
    } else if (id >= 2 && id <= 6) {
      if (id == 2 && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTabTwo, player::playerInstGetCurrentPlayer()) != 0 && self->avatar->_pinata.tag == kSpeciesWithClouds) {
        cloud = true;
      }
      avatar::avatarInst_s* shown = self->avatar;
      if (IsVisitor(shown)) {
        add = false;
      } else {
        const int32_t species = shown->_pinata.tag;
        if (support::supportPinataTagClassify(species) == 0) {
          add = !tags::IsSour(species);
        }
      }
    }
    if (add) {
      const uint8_t* selectedIcon = nullptr;
      if (id >= 1 && id <= 6) {
        if (cloud) {
          if (game::gameAssetRefGetAidString("cloudIcon", cloudAid) != 0) {
            asset::statsCommonGetStatsAidFromTag(cloudAid, icon);
          } else {
            std::memset(icon, 0, sizeof(icon));
          }
        }
        uint64_t iconWord = 0;
        std::memcpy(&iconWord, icon, sizeof(iconWord));
        if (iconWord != 0) {
          selectedIcon = icon;
        }
      }
      const char16_t* text = nullptr;
      uint64_t locWord = 0;
      std::memcpy(&locWord, locText, sizeof(locWord));
      if (locWord != 0) {
        loc::meMangleTagName("avatarinfo", entry.loctextEntry.c_str(), tag, sizeof(tag));
        const void* asset = asset::assetManOpen_821D1CD0(locText);
        const int32_t found = loc::meGetStringFromTagInOpenAsset(static_cast<const loc::locText_s*>(asset), tag, g_tabText, kUiTextBufferSize, 0);
        asset::assetManCloseUnitX(asset::meFindUnitByData(asset));
        if (found != 0) {
          text = g_tabText;
        }
      }
      AvatarInfoTabList__AddTab(self->tabList, entry.type, text, iconAid, selectedIcon);
    }
  }
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatTabTwo, player::playerInstGetCurrentPlayer()) != 0) {
    avatar::avatarInst_s* avatar = self->avatar;
    if (avatar->_pinata.tag == kSpeciesWithClouds && !IsVisitor(avatar)) {
      XuiContainerSetCurSel(self->tabList->hyper.list.handle, 1);
      uiAvatarInfoDisplay_s* display = AvatarInfoDisplay___MeEnsureAvatarInfoDisplay(uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, self->displayHandle));
      // The page of tab 2: the display's children counted from its first tab (stage 1 reads the children less the
      // first tab's words, then the second word).
      const uint32_t* children = display->scene.scene.children.get() - display->firstTab;
      uiXuiScene_s* instance = uiXuiSystemGetInstance(display->scene.scene.system->handleManager, children[1]);
      XuiElementSetShow(instance->handle, 0);
    }
  }
  return AvatarInfo__OnNotifySelChanged(self);
}
DETIP_NATIVE(sub_825DF048, AvatarInfo___MeUpdateInterfaceWithItems);

// AvatarInfo::OnInit(this, init): the screen for the avatar (init's kind and avatar) made the open info screen: its
// name, species, buttons, cursor hint and entry viewer found (the _CS ones in the local player's layout), an html text
// and a JournalCursor made, the commands set, the tab list hooked, the viewer showing the avatar's species, its name
// written (an animal's with its medal, a helper's own name) and its params' info display nested (scenes 13 to 15, 150
// for other kinds) with each page's callback, the tabs filled, the open counts raised, player activity 10 set, the
// current scene's sounds paused and the cursor's view held. Returns 1.
uint32_t AvatarInfo__OnInit(uiAvatarInfo_s* self, const uiAvatarInfoInit_s* init) {
  static constexpr const char* kMedals[] = {"[BRONZE_MEDAL]", "[SILVER_MEDAL]", "[GOLD_MEDAL]"};
  uiXuiHandle group = 0;
  self->renaming = 0;
  uiGameSetOpenAvatarInfo(self);
  self->avatar = init->avatar;
  self->avatarKind = init->kind;
  uiXuiHandle handle = 0;
  const auto child = [self](const char16_t* id, uiXuiHandle* out) { uiXuiElementGetChildById(self->scene.scene.handle, id, out); };
  child(u"groupName", &group);
  child(u"controlSpecies", &self->speciesText);
  child(u"leftButton", &self->tabsButton);
  child(u"rightButton", &self->pageButton);
  child(u"leftButtonDpad", &self->tabsBack);
  child(u"rightButtonDpad", &self->pageBack);
  child(u"button_Cursor", &self->hint);
  child(u"control_EntryViewer", &self->viewer);
  if (self->scene.localPlayer != 0) {
    uiXuiHandle headTag = 0;
    child(u"head_tag", &headTag);
    const auto showAll = [&](uint32_t show) {
      XuiElementSetShow(group, show);
      XuiElementSetShow(self->speciesText, show);
      XuiElementSetShow(self->viewer, show);
      XuiElementSetShow(headTag, show);
    };
    showAll(0);
    child(u"groupName_CS", &group);
    child(u"controlSpecies_CS", &self->speciesText);
    child(u"control_EntryViewer_CS", &self->viewer);
    child(u"head_tag_CS", &headTag);
    showAll(1);
  }
  uiXuiElementGetChildById(group, u"htmlText", &handle);
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  const uiXuiHandle htmlHandle = handle;
  self->nameText = html;
  uiXuiHtmlTextSetControl(html, htmlHandle);
  JournalCursor_s* memory = JournalCursor_New();
  JournalCursor_s* cursor = memory != nullptr ? JournalCursor__JournalCursor(memory, self->hint, nullptr) : nullptr;
  self->journalCursor = cursor;
  // Retail quirk: without the cursor, guest addresses 16 and 64 are written; natively nothing is.
  if (cursor != nullptr) {
    JournalCursorSetLitAndOpacity(cursor, 0, kHintOpacity);
  }
  XuiElementSetShow(self->hint, 0);
  self->hintPending = 1;
  ModifyAbility(self, kAbilityLink, false);
  ModifyAbility(self, kAbilityCycle, cursor::cursorInstGetRemote(CursorOf(self)) == 0);
  entity::XuiControlSetEnable(self->tabsButton, 0);
  XuiElementSetShow(self->tabsButton, 0);
  entity::XuiControlSetEnable(self->pageButton, 0);
  XuiElementSetShow(self->pageButton, 0);
  entity::XuiControlSetEnable(self->tabsBack, 0);
  entity::XuiControlSetEnable(self->pageBack, 0);
  child(u"listTab", &handle);
  // Retail keeps the list object in a frame slot it does not clear first; natively a handle with no object is null.
  auto* tabList = static_cast<uiAvatarInfoTabList_s*>(ObjectOfClass(handle, g_tabListClass, u"AvatarInfoTabList", u"XuiList"));
  self->tabList = tabList;
  tabList->hyper.selectionChanged = AvatarInfoTabList_meSelectionChangeCallback;
  uiXuiAvatarViewer_s* viewer = XuiClassPinataAvatarViewer_c__GetObjectFromHandle(self->viewer);
  XuiClassPinataAvatarViewer_c__ViewPinataObject(viewer, self->avatar->_pinata.tag, 0, AvatarInfo_meAvatarViewerCreatedAvatarCallback, self);
  const int32_t species = self->avatar->_pinata.tag;
  viewer->enableLighting = support::supportPinataMsg_Send_QueryAutoPlayerStat(kAutoStatLighting, species, player::playerInstGetCurrentPlayer());
  uint32_t sceneId = 150;
  char params[game::kAidTextChars];
  params[0] = 0;
  char16_t* buffer = uiTextBuffer();
  const int32_t kind = self->avatarKind;
  if (kind == 1) {
    sceneId = 13;
    game::gameAssetRefGetAidString("avatarInfoParamsAnimal", params);
    avatar::avatarInst_s* avatar = self->avatar;
    bool named = false;
    if (!IsVisitor(avatar) && support::supportPinataTagIsPest(avatar->_pinata.tag) == 0) {
      avatar::avatarInst_s* animal = self->avatar;
      named = true;
      char16_t medalName[40];
      const char16_t* name = pinatajuice::pinatajuiceStatusGetUserDefinedNameAndStatus(pinatajuice::JuiceOf(animal));
      if (name == nullptr) {
        name = pinataobj::pinataobjGetLocName(animal->_pinata.tag);
      }
      libcmt::wcsncpy_s(medalName, 36, name, 35);
      // Retail reads the medal through the animal's body unchecked; natively an animal without a body has none.
      const entity::entityBodyPinataInst_s* body = BodyOf(self->avatar);
      const int32_t medal = body != nullptr ? entity::entityBodyGetMedal(body) : 0;
      const char* medalText = medal >= 1 && medal <= 3 ? kMedals[medal - 1] : "";
      gl::glStringUnicodePrintf(buffer, kUiTextBufferSize, u"%hs%s", medalText, medalName);
      uiTextExpandIconTokens(self->nameText, buffer, 0, 1, 6, 1);
      uiSetText(self->speciesText, pinataobj::pinataobjGetLocName(self->avatar->_pinata.tag));
    } else {
      uiTextExpandIconTokens(self->nameText, pinataobj::pinataobjGetLocName(self->avatar->_pinata.tag), 0, 1, 6, 1);
      XuiElementSetShow(self->speciesText, 0);
    }
    ModifyAbility(self, kAbilityRequirements, cursor::cursorInstGetRemote(CursorOf(self)) == 0);
    bool rename = false;
    if (named && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatRename, player::playerInstGetCurrentPlayer()) != 0) {
      rename = cursor::cursorInstGetRemote(CursorOf(self)) == 0;
    }
    ModifyAbility(self, kAbilityRequirements, rename);
    AvatarInfo___MeRefreshRenameButton(self);
  } else if (kind == 2) {
    sceneId = 14;
    game::gameAssetRefGetAidString("avatarInfoParamsHelper", params);
    avatar::avatarInst_s* helper = self->avatar;
    const char16_t* name = pinatajuice::JuiceOf(helper)->userDefinedName;
    if (name == nullptr) {
      name = pinataobj::pinataobjGetLocName(helper->_pinata.tag);
    }
    libcmt::wcsncpy_s(buffer, kUiTextBufferSize, name, kUiTextBufferSize - 1);
    uiTextExpandIconTokens(self->nameText, buffer, 0, 1, 6, 1);
    const char16_t* speciesName = pinataobj::pinataobjGetLocName(self->avatar->_pinata.tag);
    if (libcmt::wcscoll(buffer, speciesName) != 0) {
      uiSetText(self->speciesText, speciesName);
    } else {
      XuiElementSetShow(self->speciesText, 0);
    }
    AvatarInfo___MeRefreshRenameButton(self);
  } else if (kind == 3) {
    sceneId = 15;
    game::gameAssetRefGetAidString("avatarInfoParamsPlant", params);
    uiTextExpandIconTokens(self->nameText, pinataobj::pinataobjGetLocName(self->avatar->_pinata.tag), 0, 1, 6, 1);
    XuiElementSetShow(self->speciesText, 0);
  }
  XuiClass_Scene___MeNestScene(&self->scene.scene, u"scene_infoDisplay", sceneId, 1, &self->displayHandle, uiSystemInstGetUserIndex(), self->scene.scene.owner, const_cast<uiAvatarInfoInit_s*>(init));
  uiAvatarInfoDisplay_s* display = AvatarInfoDisplay___MeEnsureAvatarInfoDisplay(uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, self->displayHandle));
  for (uint32_t page = 0; page < uiXuiTabSceneGetCount(display->scene.scene.handle); ++page) {
    const uint32_t id = display->scene.scene.children[page];
    // The original looks the id up in its handle list inline (meGetNode); nothing for an id of -1.
    const uiXuiHandle object = static_cast<int32_t>(id) != -1 ? uiXuiHandleManagerGetObj(display->scene.scene.system->handleManager, id) : 0u;
    uiAvatarInfoTab_s* tab = AvatarInfoTab__GetObjectFromHandle(object);
    tab->setCursor = j_AvatarInfo__SetCursorStuff;
    tab->owner = self;
    tab->locText = display->locText;
  }
  AvatarInfo___MeUpdateInterfaceWithItems(self, params);
  self->scene.scene.pauseSceneTimer = 1;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* own = uiGameCanDoGetCount(set, kCanDoOpenCount);
    ++*own;
    int32_t* shared = uiGameCanDoGetCount(set, kCanDoSharedCount);
    ++*shared;
  }
  support::supportPinataMsg_Send_SetPlayerActivity(kActivityAvatarInfo, 1);
  app::appScene_s* active = app::appSceneGetCurrentScene();
  if (active != nullptr) {
    scene::sceneSfxPause(app::appSceneGetSfx(active), 1);
  }
  cursor::cursorInst_s* owner = CursorOf(self);
  int32_t* held = cursor::cursorInstGetInfoViewHeld(owner);
  if (*held == 0) {
    int32_t* holds = cursor::cursorInstGetHoldCount(owner);
    const int32_t users = *holds;
    *held = 1;
    *holds = users + 1;
  }
  return 1;
}
DETIP_NATIVE(sub_825DDC00, AvatarInfo__OnInit);

}  // namespace detip::native::ui
