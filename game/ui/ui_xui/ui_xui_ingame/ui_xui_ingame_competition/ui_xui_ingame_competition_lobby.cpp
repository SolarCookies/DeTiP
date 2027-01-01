// ui_xui_ingame_competition_lobby, native: the competition lobby's class plumbing (its CreateInstance, table and
// registration, the competition scrolly list it opens, the bare pinata scene, hyper list and accessories list classes
// this file also makes), the show message copies, the textures and judge texts, the message box callbacks, the set up
// and tear down, the presses, the navigation and the selection. The live session work is in
// ui_xui_ingame_competition_lobby_live.cpp, the scrolly lists in ui_xui_ingame_competition_lobby_lists.cpp and the
// slot itself in ui_xui_ingame_competition_lobby_slot.cpp.

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_obj.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

using namespace lobby;

namespace {

constexpr uint32_t kXmSetShowstate = 18;
constexpr uint32_t kNotifySelChanged = 4;   // XN_SELCHANGED, the first word of an XM_NOTIFY's data
constexpr uint32_t kSceneLobby = 92;
constexpr uint32_t kSceneScrollyList = 93;
constexpr int32_t kSceneGarden = 1;
constexpr int32_t kSceneCompetition = 6;

// The lobby's abilities beyond the shared ones.
constexpr uint32_t kAbilityGamerCard = 2;
constexpr uint32_t kAbilityRefresh = 26;
constexpr uint32_t kAbilitySlotAction = 143;

// The pad keys the lobby reads.
constexpr uint32_t kKeySelect = 22528;  // VK_PAD_A
constexpr uint32_t kKeyBack = 22529;    // VK_PAD_B
constexpr uint32_t kKeyY = 22531;       // VK_PAD_Y
constexpr uint32_t kKeyStart = 22548;   // VK_PAD_START
constexpr uint32_t kKeyExit = 22549;    // VK_PAD_BACK
constexpr uint32_t kKeyLeft[] = {22546, 22563, 22564, 22567};   // VK_PAD_DPAD_LEFT and the left stick's left, up left, down left
constexpr uint32_t kKeyRight[] = {22547, 22562, 22565, 22566};  // VK_PAD_DPAD_RIGHT and the left stick's right, up right, down right

// The competition types.
constexpr uint32_t kTypeRace = 0;
constexpr uint32_t kTypeShow = 1;
constexpr uint32_t kTypeAny = 2;

// The judge loc key buffer the judge texts are looked up with (0x83E9ECB0 on the guest, 2048 bytes).
char g_judgeKey[kTextChars];

// The classes this file registers and looks up: the lobby (0x83D1FAD4, 0x83D1FAD0), its scrolly list (0x83D1FADC,
// 0x83D1FAD8), the competition border (0x83D1FAA4, 0x83D1FAA0) and the wheel's "Time" scene (0x83D216F8, 0x83D216F4).
uiXuiClassStatics_s g_competitionLobbyClass;
uiXuiClassStatics_s g_competitionScrollyListClass;
uiXuiClassStatics_s g_competitionBorderClass;
uiXuiClassStatics_s g_timeClass;

// A scene handle carried as a popup's context.
void* ContextOfHandle(uint32_t handle) {
  return reinterpret_cast<void*>(static_cast<uintptr_t>(handle));
}
uint32_t HandleOfContext(void* context) {
  return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context));
}

void QuitClosedCallback(void* context) {
  CompetitionLobby_meQuitClosed(HandleOfContext(context));
}
void KickedCallback(void* context) {
  meKickedByHostCallback(HandleOfContext(context));
}

// The scene's word at +20, which the lobby sets while it is up.
void SetSceneUp(uiXuiScenePinata_s* scene, uint32_t up) {
  scene->scene.unknown_014 = up;
}

// The hold handlers a scene class keeps in its table's +0x40 and +0x44 (the lobby's and the scrolly list's): they take
// the control, key and user as the button handlers do, where uiXuiSceneFuncs_s types the two slots as plain answers.
// The casts go through the untyped function pointer.
using uiCompetitionHoldFunc = uint32_t (*)(uiXuiScene_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
using uiCompetitionAnyFunc = void (*)();

uiXuiSceneAnswerFunc AsHoldSlot(uiCompetitionHoldFunc handler) {
  return reinterpret_cast<uiXuiSceneAnswerFunc>(reinterpret_cast<uiCompetitionAnyFunc>(handler));
}
uiCompetitionHoldFunc HoldHandler(uiXuiSceneAnswerFunc slot) {
  return reinterpret_cast<uiCompetitionHoldFunc>(reinterpret_cast<uiCompetitionAnyFunc>(slot));
}

// Whether `control` is one of the lobby's four offline player buttons, the controls its holds and presses come from.
bool IsHoldTarget(const uiCompetitionLobby_s* self, uiXuiHandle control) {
  for (const uiXuiHandle target : self->holdTargets) {
    if (control == target) {
      return true;
    }
  }
  return false;
}

// The first slot whose local pad is `pad`, or null.
uiCompetitionLobbySlot_s* SlotOfPad(const uiCompetitionLobby_s* self, uint32_t pad) {
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    if (pad == self->slots[slot]->pad) {
      return self->slots[slot];
    }
  }
  return nullptr;
}

// The hold controls' hold routed to a slot's open scrolly list: unless holds are off, a hold on one of the four hold
// controls by the user of a slot goes to the list's hold start (+0x40) or end (+0x44). Returns its answer, else 1.
uint32_t HoldToSlotList(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user, bool end) {
  if (self->holdMode != 0 || !IsHoldTarget(self, control)) {
    return 1;
  }
  const uiCompetitionLobbySlot_s* gamer = SlotOfPad(self, user & 0xFFu);
  if (gamer == nullptr || gamer->list == nullptr) {
    return 1;
  }
  uiXuiScene_s* list = &gamer->list->base.scene;
  const uiXuiSceneFuncs_s* funcs = list->vtable;
  return HoldHandler(end ? funcs->slot44.get() : funcs->slot40.get())(list, control, key, user);
}

// The scene slots of the app whose scene is the garden scene get their +12 set to `value`.
void MarkGardenSceneSlots(uint32_t value) {
  app::appScene_s* garden = app::appSceneGetSceneInState(kSceneGarden);
  for (uint32_t index = 0; index < app::kAppSceneSlotCount; ++index) {
    app::appSceneSlot_s* slot = app::appSceneGetSlot(index);
    if (app::appSceneSlotGetScene(slot) == garden) {
      app::appSceneSlotSetWord12(slot, value);
    }
  }
}

// The garden partner's cursor of a scene, or null.
cursor::cursorInst_s* GardenPartnerCursor(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return nullptr;
  }
  const cursor::cursorMain_s* cursors = cursor::appSceneGetCursorMain(scene);
  return cursors != nullptr ? cursor::cursorMainGetPartnerCursor(cursors) : nullptr;
}

// The object handle of a handle manager id, 0 for -1.
uiXuiHandle ObjectOfId(uiXuiHandleManager_s* manager, uint32_t id) {
  return id != 0xFFFFFFFFu ? uiXuiHandleManagerGetObj(manager, id) : 0;
}

// The session key byte of a user (255 when the user is not signed in).
uint8_t SessionKeyByte(uint32_t user) {
  return live::liveUserGroupIsSignedIn(user) != 0 ? live::liveUserGroupGetSessionKeyByte(user) : kNoKey;
}

// A stats unit let go: its use count lowered.
void ReleaseStats(stats::statsManagerUnit_s* unit) {
  --unit->refCount;
}

// Whether `key` is one of four keys.
bool IsOneOf(uint32_t key, const uint32_t (&keys)[4]) {
  for (const uint32_t k : keys) {
    if (key == k) {
      return true;
    }
  }
  return false;
}

// The short down sound of the lobby's ui system.
void PlayShortDown(uiCompetitionLobby_s* self) {
  uiSystemPinataPlayShortDownSfx(uiXuiSystemGetSceneWorkspace(self->scene.scene.system, 1));
}

// A slot's four html texts and its four elements shown or hidden around a question in its confirm text.
void ShowSlotContents(uiCompetitionLobbySlot_s* gamer, uint32_t shown) {
  for (uint32_t text = 0; text < 4; ++text) {
    XuiElementSetShow_825F0F90(gamer->html[text]->element, shown);
  }
  for (const uiXuiHandle element : {gamer->pinataPic, gamer->figures[1], gamer->checkImage, gamer->figures[2]}) {
    XuiElementSetShow(element, shown);
  }
}

// The judge loc text of `judge` by a key printed from its shortest name with `format`.
template <typename... Extra>
const char16_t* JudgeText(uiCompetitionLobby_s* self, uint32_t judge, const char* format, Extra... extra) {
  g_judgeKey[0] = 0;
  const char* name = support::supportPinataTagGetShortestName(static_cast<int32_t>(judge));
  libcmt::sprintf_s(g_judgeKey, kTextChars, format, name, extra...);
  return uiLocTextGetText(uiCompetitionLobbyDataGetJudgeTextAid(self->data, judge), "judge", g_judgeKey);
}

// The tweak controls of the lobby's type: its two arrows' texts and buttons shown and enabled while the type has a
// tweak and the lobby is online, and its tweak background, title, description and number shown by the type's flag word
// itself (as the original passes it).
void ShowTweakControls(uiCompetitionLobby_s* self, uint32_t type) {
  const uint32_t hasTweak = uiCompetitionLobbyDataGetTypeHasTweak(self->data, type);
  const uint32_t shown = hasTweak != 0 && self->live != 0 ? 1u : 0u;
  XuiElementSetShow(self->topTweakUpArrow, shown);
  XuiElementSetShow(self->topTweakDownArrow, shown);
  uiXuiControlSetEnable(self->tweakUpArrow, shown);
  uiXuiControlSetEnable(self->tweakDownArrow, shown);
  for (const uiXuiHandle element : {self->tweakNumberBackground, self->tweakTitle, self->tweakDescription, self->tweakNumber}) {
    XuiElementSetShow(element, hasTweak);
  }
}

// The lobby's own table: the pinata scene's, with the lobby's handlers.
const uiXuiSceneFuncs_s* LobbyVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = +[](void* self, uiXuiMessage_s* msg) { return CompetitionLobby__DispatchMessageMap(static_cast<uiCompetitionLobby_s*>(self), msg); };
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionLobby__OnInit(SceneAs<uiCompetitionLobby_s>(scene), static_cast<const uiCompetitionLobbyInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CompetitionLobby__OnDestroy(SceneAs<uiCompetitionLobby_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { CompetitionLobby__OnTick(SceneAs<uiCompetitionLobby_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { CompetitionLobby__OnOpenShow(SceneAs<uiCompetitionLobby_s>(scene)); };
    table.slot40 = AsHoldSlot(+[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return CompetitionLobby__OnHoldStart(SceneAs<uiCompetitionLobby_s>(scene), control, key, user); });
    table.slot44 = AsHoldSlot(+[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return CompetitionLobby__OnHoldEnd(SceneAs<uiCompetitionLobby_s>(scene), control, key, user); });
    table.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return CompetitionLobby__OnPress(SceneAs<uiCompetitionLobby_s>(scene), control, key, user); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return CompetitionLobby__OnPressing(SceneAs<uiCompetitionLobby_s>(scene), control, key, user); };
    table.onControlNavigate = +[](uiXuiScene_s* scene, uiXuiHandle from, uiXuiHandle to) { return CompetitionLobby__OnControlNavigate(SceneAs<uiCompetitionLobby_s>(scene), from, to); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionLobby__GameMessageHandler(SceneAs<uiCompetitionLobby_s>(scene), msg); };
  });
}

// CompetitionScrollyList's table (vtbl_CompetitionScrollyList): the scrolly list's, with its own OnInit.
const uiXuiSceneFuncs_s* CompetitionScrollyListVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClassPinataScrollyListGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionScrollyList__OnInit(SceneAs<uiXuiScrollyList_s>(scene), init); };
  });
}

// The lobby as the pinata scene with tab entries garden::meSetTabEntryValue takes.
garden::gardenTabScene_s* TabScene(uiCompetitionLobby_s* self) {
  return reinterpret_cast<garden::gardenTabScene_s*>(&self->scene);
}

}  // namespace

const uiXuiSceneFuncs_s* CompetitionLobby_GetVtable() {
  return LobbyVtable();
}

// XuiMessageSetShowstate(msg, data, show): an XM_SET_SHOWSTATE message (18) with its 4 bytes of data. Returns the
// message.
uiXuiMessage_s* XuiMessageSetShowstate(uiXuiMessage_s* msg, uint32_t* data, uint32_t show) {
  uiXuiMessageInit(msg, kXmSetShowstate);
  uiXuiMessageExtra(msg, data, sizeof(*data));
  *data = show;
  return msg;
}
DETIP_NATIVE(sub_825C4058, XuiMessageSetShowstate);

// XuiMessageSetShowstate(msg, data) shown, the journal's copy.
uiXuiMessage_s* XuiMessageSetShowstateShown(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmSetShowstate);
  uiXuiMessageExtra(msg, data, sizeof(*data));
  *data = 1;
  return msg;
}
DETIP_NATIVE(sub_8260CB10, XuiMessageSetShowstateShown);

// XuiMessageSetShowstate(msg, data) hidden, the photos' copy.
uiXuiMessage_s* XuiMessageSetShowstateHidden(uiXuiMessage_s* msg, uint32_t* data) {
  uiXuiMessageInit(msg, kXmSetShowstate);
  uiXuiMessageExtra(msg, data, sizeof(*data));
  *data = 0;
  return msg;
}
DETIP_NATIVE(sub_8262EB50, XuiMessageSetShowstateHidden);

// XuiElementSetShow(handle, show), the lobby's copy: an XM_SET_SHOWSTATE sent. Returns XuiSendMessage's answer.
int32_t XuiElementSetShow_825F0F90(uiXuiHandle element, uint32_t show) {
  uiXuiMessage_s msg;
  uint32_t data = 0;
  XuiMessageSetShowstate(&msg, &data, show);
  return uiXuiSendMessage(element, &msg);
}
DETIP_NATIVE(sub_825F0F90, XuiElementSetShow_825F0F90);

// XuiClass_Scene_Pinata::CreateInstance(hObj, out): a bare pinata scene (no constructor runs). kXuiOk, or
// kXuiOutOfMemory.
int32_t XuiClass_Scene_Pinata__CreateInstance(uiXuiHandle object, void** out) {
  auto* scene = AllocInstance<uiXuiScenePinata_s>(out);
  if (scene == nullptr) {
    return kXuiOutOfMemory;
  }
  scene->scene.handle = 0;
  scene->scene.vtable = XuiClass_Scene_PinataGetFuncs();
  scene->scene.handle = object;
  *out = scene;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4098, XuiClass_Scene_Pinata__CreateInstance);

// XuiClassPinataHyperList_c::CreateInstance(hObj, out): a new hyper list. kXuiOk, or kXuiOutOfMemory.
int32_t XuiClassPinataHyperList_c__CreateInstance(uiXuiHandle object, void** out) {
  auto* block = AllocInstance<uiXuiHyperList_s>(out);
  uiXuiHyperList_s* list = block != nullptr ? XuiClassPinataHyperList_c__XuiClassPinataHyperList_c(block) : nullptr;
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  list->list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4108, XuiClassPinataHyperList_c__CreateInstance);

// XuiClassPinataAccessoriesList::CreateInstance(hObj, out): a new accessories list, its new entry marker named and its
// accessory list (8 byte blocks) made. kXuiOk, or kXuiOutOfMemory.
int32_t XuiClassPinataAccessoriesList__CreateInstance(uiXuiHandle object, void** out) {
  auto* list = AllocInstance<uiXuiAccessoriesList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&list->hyper.list);
  list->hyper.selectionChanged = nullptr;
  list->hyper.entryName[0] = 0;
  list->hyper.tickWhileTransitioning = 0;
  list->hyper.list.vtable = &XuiClassPinataAccessoriesListGetFuncs()->list;
  libcmt::wcsncpy_s(list->hyper.entryName, kHyperListEntryNameChars, u"NEW_comp_reqs_entry", kHyperListEntryNameChars - 1);
  list->count = 0;
  ds::dsList2ConstructX(&list->accessories, static_cast<int32_t>(sizeof(uiXuiAccessoriesListEntry_s)), 4, 0);
  list->hyper.list.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825C4178, XuiClassPinataAccessoriesList__CreateInstance);

// CompetitionScrollyList::CreateInstance(hObj, out): a new scrolly list (scene 93) with no selection box yet. kXuiOk,
// or kXuiOutOfMemory.
int32_t CompetitionScrollyList__CreateInstance(uiXuiHandle object, void** out) {
  auto* list = AllocInstance<uiCompetitionScrollyList_s>(out);
  if (list == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassPinataScrollyList__XuiClassPinataScrollyList(&list->list, kSceneScrollyList);
  list->list.base.scene.vtable = CompetitionScrollyListVtable();
  list->selectionBox = 0;
  list->list.base.scene.handle = object;
  *out = list;
  return kXuiOk;
}
DETIP_NATIVE(sub_825F0FD8, CompetitionScrollyList__CreateInstance);

// CompetitionBorder::GetObjectFromHandle(handle): the competition border of a handle.
uiCompetitionBorder_s* CompetitionBorder__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiCompetitionBorder_s*>(ObjectOfClass(handle, g_competitionBorderClass, u"CompetitionBorder", u"XuiScene"));
}
DETIP_NATIVE(sub_825F1228, CompetitionBorder__GetObjectFromHandle);

// CompetitionScrollyList::OnInit(this, initData): the selection box found and, with a slot holder in the init data
// (its +28, the callbacks block's holder), stroked with the holder's width and colour (RGBA turned to ARGB); then the
// scrolly list's own init. Returns its answer.
uint32_t CompetitionScrollyList__OnInit(uiXuiScrollyList_s* self, void* initData) {
  uiXuiHandle* box = &reinterpret_cast<uiCompetitionScrollyList_s*>(self)->selectionBox;
  uiXuiElementGetChildById(self->base.scene.handle, u"selectionBox", box);
  const auto* holder = static_cast<const uiCompetitionHolder_s*>(static_cast<const uiCompetitionListCallbacks_s*>(initData)->texture.get());
  if (holder != nullptr) {
    const uint32_t colour = holder->rgba;
    uiXuiFigureSetStroke(*box, holder->strokeWidth, (colour >> 8) | (colour << 24));
  }
  return XuiClassPinataScrollyList__OnInit(self, static_cast<const uiXuiScrollyListInit_s*>(initData));
}
DETIP_NATIVE(sub_825F12A0, CompetitionScrollyList__OnInit);

// CompetitionLobby::_MeFreeSlotTextures(this, slot): the slot's three images cleared and their assets closed.
void CompetitionLobby___MeFreeSlotTextures(uiCompetitionLobby_s*, uiCompetitionLobbySlot_s* slot) {
  Ptr<const void>* textures[] = {&slot->itemPicTexture, &slot->typePicTexture, &slot->pinataPicTexture};
  const uiXuiHandle elements[] = {slot->itemPic, slot->typePic, slot->pinataPic};
  for (uint32_t i = 0; i < 3; ++i) {
    if (*textures[i] != nullptr) {
      uiXuiImageElementSetImagePath(elements[i], u"");
      assetManCloseData(*textures[i]);
      *textures[i] = nullptr;
    }
  }
}
DETIP_NATIVE(sub_825F2AA0, CompetitionLobby___MeFreeSlotTextures);

// CompetitionLobby::_MeSetTextureFromAid(this, element, holder, aid): the image asset of `aid` opened into the holder
// (the old one closed) and shown on the element through its texture path; no asset clears the image.
void CompetitionLobby___MeSetTextureFromAid(uiCompetitionLobby_s*, const uiXuiHandle* element, Ptr<const void>* holder, const uint8_t* aid) {
  if (*holder != nullptr) {
    assetManCloseData(*holder);
    *holder = nullptr;
  }
  const void* asset = asset::assetManOpen_821D1CD0(aid);
  *holder = asset;
  char16_t* text = uiTextBuffer();
  if (asset != nullptr) {
    uiXuiTextureUrlWrite(text, kTextChars, asset);
  } else {
    text[0] = 0;
  }
  uiXuiImageElementSetImagePath(*element, text);
}
DETIP_NATIVE(sub_825F2B40, CompetitionLobby___MeSetTextureFromAid);

// CompetitionLobby::OnHoldStart(this, control, key, user): a hold's start on a hold control goes to the user's slot's
// open scrolly list. Returns its answer, else 1.
uint32_t CompetitionLobby__OnHoldStart(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return HoldToSlotList(self, control, key, user, false);
}
DETIP_NATIVE(sub_825F2F38, CompetitionLobby__OnHoldStart);

// CompetitionLobby::OnHoldEnd(this, control, key, user): the hold's end, routed as OnHoldStart routes its start.
uint32_t CompetitionLobby__OnHoldEnd(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  return HoldToSlotList(self, control, key, user, true);
}
DETIP_NATIVE(sub_825F2FD8, CompetitionLobby__OnHoldEnd);

// The message box callback of leaving the lobby (name proposed: CompetitionLobby_meLeaveCallback)(this, a, cancelled):
// accepted, the leave is marked and either the competition is left from the garden scene (before the lobby is up) or
// the lobby closes; cancelled while the session properties have a mode, their mode goes back to 0.
void CompetitionLobby_meLeaveCallback(uiCompetitionLobby_s* self, uint32_t, uint32_t cancelled) {
  if (cancelled == 0) {
    const uint8_t stage = *game::gameLiveSessionPropertiesOnline();
    *game::gameLiveSessionPropertiesSignInChanged() = 1;
    if (stage < 1) {
      SendLeavingCompetition(1);
    } else if (stage == 1) {
      CompetitionLobby__Close(self, 1);
    }
    return;
  }
  if (*game::gameLiveSessionPropertiesMode() != 0) {
    game::gameLiveSessionPropertiesSetMode(0);
  }
}
DETIP_NATIVE(sub_825FA710, CompetitionLobby_meLeaveCallback);

// The quit message box closed (name proposed: CompetitionLobby_meQuitClosed)(handle): the lobby of the handle lets the
// close ability back, ends its quitting and takes the focus back to its refresh button. Retail quirk: a handle without
// a lobby object goes on with whatever the original's frame held; natively it stops there.
void CompetitionLobby_meQuitClosed(uint32_t handle) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(uiSystemInstGetXuiSystem()->handleManager, handle);
  if (object == 0) {
    return;
  }
  auto* lobby = static_cast<uiCompetitionLobby_s*>(entity::scenecontrol::CompetitionLobby__GetObjectFromHandle(object));
  if (lobby == nullptr) {
    return;
  }
  XuiClass_Scene_Pinata__ModifyAbility(&lobby->scene, kAbilityClose, 1);
  lobby->quitting = 0;
  uiXuiElementSetFocus(lobby->refreshButton, lobby->user);
}
DETIP_NATIVE(sub_825FB308, CompetitionLobby_meQuitClosed);

// The label texture of a slot (name proposed: CompetitionLobby_meSlotLabelTexture)(this, slot): with a session member
// its label's texture (the players' label without one), else the slot's own item picture; nothing is replaced by the
// players' label too.
const void* CompetitionLobby_meSlotLabelTexture(uiCompetitionLobby_s* self, int32_t slot) {
  const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  const void* texture;
  if (static_cast<int8_t>(gamer->user) > -1) {
    support::supportPinataLabel_s* label = gamer->label != nullptr ? gamer->label.get() : support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu);
    texture = &label->texture;
  } else {
    texture = gamer->itemPicTexture;
  }
  if (texture == nullptr) {
    texture = &support::supportPinataLabelGetPlayersLabelTexture(0xFFFFFFFFu)->texture;
  }
  return texture;
}
DETIP_NATIVE(sub_825FB6E8, CompetitionLobby_meSlotLabelTexture);

// CompetitionLobby::GetJudgeNameText(this, judge): the judge's "Name_<name>" text.
const char16_t* CompetitionLobby__GetJudgeNameText(uiCompetitionLobby_s* self, uint32_t judge) {
  return JudgeText(self, judge, "Name_%s");
}
DETIP_NATIVE(sub_825FB830, CompetitionLobby__GetJudgeNameText);

// CompetitionLobby::GetJudgeDescriptionText(this, judge): the judge's "Description_<name>" text.
const char16_t* CompetitionLobby__GetJudgeDescriptionText(uiCompetitionLobby_s* self, uint32_t judge) {
  return JudgeText(self, judge, "Description_%s");
}
DETIP_NATIVE(sub_825FB8A0, CompetitionLobby__GetJudgeDescriptionText);

// CompetitionLobby::GetJudgeCommentText(this, judge, a, b): the judge's "<name>_Judge_<a>_<b>" comment text.
const char16_t* CompetitionLobby__GetJudgeCommentText(uiCompetitionLobby_s* self, uint32_t judge, uint32_t a, uint32_t b) {
  return JudgeText(self, judge, "%s_Judge_%i_%u", static_cast<int32_t>(a), b);
}
DETIP_NATIVE(sub_825FB910, CompetitionLobby__GetJudgeCommentText);

// The launch wheel turned (name proposed: CompetitionLobby_meSpinWheel; IDA calls 0x82643B80 _MeSetTextureFromAid)
// (wheel, turn): its rotating element rolled by turn * 2 pi and its timeline put at frame (1 - turn) * 120. Retail
// quirk: a lobby without a wheel (holding) passes null and the original reads low guest memory; natively nothing
// happens.
void CompetitionLobby_meSpinWheel(uiCompetitionWheel_s* self, float turn) {
  constexpr float kFrames = 120.0f;                            // 0x821613FC
  if (self == nullptr) {
    return;
  }
  ml::mlQuat rotation;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, turn * ml::kTwoPi);
  uiXuiElementSetRotation(self->rotating, &rotation);
  const int32_t at = ml::fpu::ConvertToInt32TowardZero(static_cast<double>((1.0f - turn) * kFrames));
  uiXuiElementPlayTimeline(self->timeline, at, at, at, 1, 1);
}
DETIP_NATIVE(sub_82643B80, CompetitionLobby_meSpinWheel);

// CompetitionLobby::_MeSetShowGamercardText(this, gamer, show): with `show`, while the competition session is active
// and of type 1, the html text says "showGamercard" (icons 5); otherwise its element is cleared. Returns the text
// call's answer (0 without an element).
uint32_t CompetitionLobby___MeSetShowGamercardText(uiCompetitionLobby_s* self, uiXuiHtmlText_s* gamer, uint64_t show) {
  if (show != 0 && live::liveSessionInstIsActive(kSessionCompetition) != 0) {
    const live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
    if (session != nullptr && live::liveSessionInstGetType(session) == 1) {
      return XuiClass_Scene_Pinata__SetElementLocTextHtml(&self->scene, gamer, "showGamercard", 5);
    }
  }
  const uiXuiHandle element = gamer->element;
  if (element == 0) {
    return 0;
  }
  XuiHTMLText__ClearXuiElementText(element, u"");
  return 0;
}
DETIP_NATIVE(sub_825FB378, CompetitionLobby___MeSetShowGamercardText);

// CompetitionLobby::CreateInstance(hObj, out): a new lobby, a pinata scene (scene 92) with its cursors' elements and
// its element handles cleared. kXuiOk, or kXuiOutOfMemory.
int32_t CompetitionLobby__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCompetitionLobby_s>(object, out, kSceneLobby, LobbyVtable(), [](uiCompetitionLobby_s* lobby) {
    for (uiCompetitionLobbyCursor_s& cursor : lobby->cursors) {
      cursor.element = 0;
    }
    uint8_t* handles = reinterpret_cast<uint8_t*>(lobby) + offsetof(uiCompetitionLobby_s, statusBar);
    gl::glMemClear1(handles, 0, static_cast<uint32_t>(offsetof(uiCompetitionLobby_s, quitting) - offsetof(uiCompetitionLobby_s, statusBar)));
  });
}
DETIP_NATIVE(sub_825F1050, CompetitionLobby__CreateInstance);

// uiXuiIngameCompetitionLobbyRegisterClasses(): the lobby and its scrolly list registered, both as scenes.
void uiXuiIngameCompetitionLobbyRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"CompetitionLobby", u"XuiScene", CompetitionLobby__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_competitionLobbyClass},
      {u"CompetitionScrollyList", u"XuiScene", CompetitionScrollyList__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_competitionScrollyListClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_825FBE60, uiXuiIngameCompetitionLobbyRegisterClasses);

// CompetitionLobby::OnNotifySelChanged(this, cursor, element): a slot's cursor moved to `element`. The journal cursor
// is sent there (the element's bounds, and its position from its full transform, which is kept), the cursor shown on
// its first move, and the element it is on remembered with the one before. Retail quirk: without an element object
// the original reads the old words of its frame for the transform; natively the kept transform is used.
void CompetitionLobby__OnNotifySelChanged(uiCompetitionLobby_s*, uiCompetitionLobbyCursor_s* cursor, uiXuiHandle element) {
  ml::mlMtx44 transform = cursor->transform;
  if (ElementObjectOfClass(element, uiXuiElementClass()) != nullptr) {
    uiXuiElementGetFullXForm(element, &transform);
  }
  const ml::mlVec2 position{transform.m[3][0], transform.m[3][1]};
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(element, &width, &height);
  JournalCursor__SetWanted(cursor->mover, element, 1, &position, width, height, 0.0, 1.0, 1, static_cast<uint32_t>(cursor->hidden), 1);
  if (cursor->hidden != 0) {
    XuiElementSetShow(cursor->element, 1);
    cursor->hidden = 0;
  }
  cursor->transform = transform;
  const uiXuiHandle was = cursor->on;
  cursor->on = element;
  cursor->wasOn = was;
}
DETIP_NATIVE(sub_825F5BA0, CompetitionLobby__OnNotifySelChanged);

// CompetitionLobby::_MeSelectSlotAndObject(this, focus): this box's focus moved to `focus`. Inside a slot's open
// scrolly list nothing changes (returns 0). Otherwise the slot whose button has the focus is selected (-1 for none) and
// the abilities follow it: accept and the slot's own action by the slot's state and button, and the gamer card on a
// player button of a slot with a xuid while the competition session is active and of type 1. Returns 1.
uint32_t CompetitionLobby___MeSelectSlotAndObject(uiCompetitionLobby_s* self, uiXuiHandle focus) {
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiXuiScrollyList_s* list = self->slots[slot]->list;
    if (list == nullptr) {
      continue;
    }
    const uiXuiHandle listHandle = list->base.scene.handle;
    uiXuiHandle outer = 0;
    const void* object = ElementObjectOfClass(focus, uiXuiElementClass());
    if (object != nullptr) {
      const uiXuiHandle parent = uiXuiElementObjectGetParentHandle(object);
      outer = parent != 0 ? uiXuiGetOuter(parent) : 0;
    }
    if (focus == listHandle || outer == listHandle) {
      return 0;
    }
  }
  const int32_t selected = SlotOfButton(self, focus);
  self->selectedSlot = selected;
  uiXuiScenePinata_s* scene = &self->scene;
  if (self->holdMode != 0) {
    if (self->searchMode == 1) {
      XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 0);
    } else if (selected == -1) {
      XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 1);
    } else {
      XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, self->slots[selected]->state == kCompetitionSlotSearchResult ? 1u : 0u);
    }
  } else if (selected == -1) {
    XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 1);
    XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilitySlotAction, 0);
  } else {
    uiCompetitionLobbySlot_s* gamer = self->slots[selected];
    if (gamer->list != nullptr) {
      XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 0);
    } else {
      switch (gamer->state) {
        case kCompetitionSlotEmpty:
        case kCompetitionSlotAi:
        case kCompetitionSlotOpen:
        case kCompetitionSlotOffline:
        case kCompetitionSlotSendingInvite:
          XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, static_cast<uint32_t>(self->live));
          XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilitySlotAction, 0);
          break;
        case kCompetitionSlotHost:
          if (focus == gamer->playerItem) {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 0);
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilitySlotAction, 0);
            self->savedAccept = 0;
          } else if (focus == gamer->playerPinata) {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, CompetitionLobby_meGamerCanTakePinata(self, gamer));
          } else {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 1);
          }
          break;
        case kCompetitionSlotFriend:
        case kCompetitionSlotInvitedFriend:
          if (focus == gamer->playerItem) {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 0);
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilitySlotAction, static_cast<uint32_t>(self->live));
          } else if (focus == gamer->playerPinata) {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, CompetitionLobby_meGamerCanTakePinata(self, gamer));
          } else {
            XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityAccept, 1);
          }
          break;
        default:
          break;
      }
    }
  }
  uint32_t gamerCard = 0;
  if (self->selectedSlot != -1) {
    const uiCompetitionLobbySlot_s* gamer = self->slots[self->selectedSlot];
    if (focus == gamer->playerItem && gamer->xuid != 0 && live::liveSessionInstIsActive(kSessionCompetition) != 0) {
      const live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
      gamerCard = session != nullptr && live::liveSessionInstGetType(session) == 1 ? 1u : 0u;
    }
  }
  XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityGamerCard, gamerCard);
  return 1;
}
DETIP_NATIVE(sub_825F6208, CompetitionLobby___MeSelectSlotAndObject);

// CompetitionLobby::DispatchMessageMap(this, msg): a selection change (XM_NOTIFY with XN_SELCHANGED) moves the cursor
// of the followed slot to this box's focus when the lobby selects the slot and object under it, answering 0; any other
// message goes to the scene's own map. Retail quirk: with no followed slot (-1) the original reads the word before the
// pad cursors as the cursor; natively there is none.
int32_t CompetitionLobby__DispatchMessageMap(uiCompetitionLobby_s* self, uiXuiMessage_s* msg) {
  if (msg->id != kXmNotify || *static_cast<const uint32_t*>(msg->data.get()) != kNotifySelChanged) {
    return XuiClass_Scene__DispatchMessageMap(&self->scene, msg);
  }
  const uint8_t mine = self->user;
  if (mine >= 4 && mine != kNoKey) {
    return 0;
  }
  const uiXuiHandle focus = MyFocus(self);
  const int32_t followed = self->selectedCursor;
  uiCompetitionLobbyCursor_s* cursor = followed >= 0 && followed < static_cast<int32_t>(kCompetitionSlots) ? self->padCursors[followed].get() : nullptr;
  if (focus == 0 || cursor == nullptr) {
    return 0;
  }
  if (CompetitionLobby___MeSelectSlotAndObject(self, focus) != 0) {
    CompetitionLobby__OnNotifySelChanged(self, self->padCursors[followed], focus);
  }
  return 0;
}
DETIP_NATIVE(sub_825F1140, CompetitionLobby__DispatchMessageMap);

// CompetitionLobby::_MeSetLobbyMode(this, mode): the mode kept. Mode 5 hides the waiting text and puts the keep alive
// seconds at 1; modes 7 and 10 send that the garden scene leaves the competition; mode 9 (kicked) opens the kicked
// popup (event 81) when the game is up (the word at 0x83DC25E4 is 1) and this box is not a client.
void CompetitionLobby___MeSetLobbyMode(uiCompetitionLobby_s* self, uint32_t mode) {
  constexpr uint32_t kPopupKicked = 81;
  self->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case 5:
      XuiElementSetShow(self->statusBar, 0);
      self->keepAlive = 1.0f;
      return;
    case 7:
    case 10:
      SendLeavingCompetition(0);
      return;
    case 9:
      if (*uiGameGetPanicReason() != 1 || live::liveSessionInstIsClient(kSessionGroup) != 0) {
        return;
      }
      game::gameEventCreateButtonsAndPopup(nullptr, reinterpret_cast<uint32_t*>(&self->popup), nullptr, kPopupKicked, KickedCallback, ContextOfHandle(self->scene.scene.id));
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825F4B88, CompetitionLobby___MeSetLobbyMode);

// CompetitionLobby::_MeSetSlotConfirmingQuit(this, on): the lobby's controls while a quit question is or is not up.
// With `on`, the two tweak arrows' texts and buttons of a type that has a tweak are shown and enabled, and the two type
// arrows and their texts while the lobby holds or is live; otherwise all are hidden and disabled.
void CompetitionLobby___MeSetSlotConfirmingQuit(uiCompetitionLobby_s* self, uint32_t on) {
  const uint32_t tweakShown = on != 0 && uiCompetitionLobbyDataGetTypeHasTweak(self->data, self->type) != 0 ? 1u : 0u;
  XuiElementSetShow(self->topTweakUpArrow, tweakShown);
  XuiElementSetShow(self->topTweakDownArrow, tweakShown);
  uiXuiControlSetEnable(self->tweakUpArrow, tweakShown);
  uiXuiControlSetEnable(self->tweakDownArrow, tweakShown);
  const uint32_t typeShown = on != 0 && (self->holdMode != 0 || self->live != 0) ? 1u : 0u;
  uiXuiControlSetEnable(self->typeUpArrow, typeShown);
  uiXuiControlSetEnable(self->typeDownArrow, typeShown);
  XuiElementSetShow(self->topTypeDownArrow, typeShown);
  XuiElementSetShow(self->topTypeUpArrow, typeShown);
}
DETIP_NATIVE(sub_825F5748, CompetitionLobby___MeSetSlotConfirmingQuit);

// CompetitionLobby::_MeSetConfirmQuit(this, gamer, cursor, on): the question whether this box's slot quits. With `on`
// the slot's texts and elements hide and "confirmQuit" shows ("confirmQuitClient" under a remote host), with the
// actions of set 25 and the cursor on the slot's player button; otherwise they show again, the question hides, the
// actions of set 0 come back and the cursor returns to where it was. The selected slot follows the cursor.
void CompetitionLobby___MeSetConfirmQuit(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uiCompetitionLobbyCursor_s* cursor, uint32_t on) {
  constexpr uint32_t kActionsConfirmQuit = 25;
  if (on == static_cast<uint32_t>(gamer->quitAsked) || self->user != gamer->pad) {
    return;
  }
  gamer->quitAsked = static_cast<int32_t>(on);
  ShowSlotContents(gamer, on != 0 ? 0u : 1u);
  uiXuiHandle target;
  if (on != 0) {
    const char* text = CompetitionLobby_meHostIsRemote() != 0 ? "confirmQuitClient" : "confirmQuit";
    XuiClass_Scene_Pinata__SetElementLocTextHtml(&gamer->lobby->scene, gamer->html[4], text, 4);
    XuiElementSetShow_825F0F90(gamer->html[4]->element, 1);
    if (self->user == gamer->pad) {
      self->selectedSlot = SlotOfButton(self, gamer->playerItem);
      XuiClass_Scene_Pinata___MeSetActions(&self->scene, kActionsConfirmQuit);
    }
    target = gamer->playerItem;
  } else {
    XuiElementSetShow_825F0F90(gamer->html[4]->element, 0);
    XuiClass_Scene_Pinata___MeSetActions(&self->scene, 0);
    if (self->user == gamer->pad) {
      self->selectedSlot = SlotOfButton(self, cursor->wasOn);
    }
    target = cursor->wasOn;
  }
  CompetitionLobby__OnNotifySelChanged(self, cursor, target);
}
DETIP_NATIVE(sub_825F7BE0, CompetitionLobby___MeSetConfirmQuit);

// CompetitionLobby::_MeSetConfirmBoot(this, gamer, on): the question whether to boot the slot's player. With `on` the
// slot's texts and elements hide and "confirmBoot" shows (icons 4), with the actions of set 25; otherwise they show
// again and the question hides, with the actions of set 0.
void CompetitionLobby___MeSetConfirmBoot(uiCompetitionLobby_s* self, uiCompetitionLobbySlot_s* gamer, uint32_t on) {
  constexpr uint32_t kActionsConfirmBoot = 25;
  gamer->bootAsked = static_cast<int32_t>(on);
  ShowSlotContents(gamer, on != 0 ? 0u : 1u);
  uint32_t actions = 0;
  if (on != 0) {
    XuiClass_Scene_Pinata__SetElementLocTextHtml(&gamer->lobby->scene, gamer->html[4], "confirmBoot", 4);
    XuiElementSetShow_825F0F90(gamer->html[4]->element, 1);
    actions = kActionsConfirmBoot;
  } else {
    XuiElementSetShow_825F0F90(gamer->html[4]->element, 0);
  }
  XuiClass_Scene_Pinata___MeSetActions(&self->scene, actions);
}
DETIP_NATIVE(sub_825F7E70, CompetitionLobby___MeSetConfirmBoot);

// CompetitionLobby::_MeSetCompetitionType(this, type): the lobby takes competition type `type` (0 race, 1 show, 2 any),
// its game mode is asked for and its title, description and tweak texts, its two type pictures and its type image are
// set; online a race's tweak number is 3 and a show's the lobby data's show tweak. Not holding, the tweak controls
// follow the type. The tweak number is shown. Holding, an inactive session either searches again or (while an invite
// runs) drops a waiting invite and ends the search mode; not holding, online, the competitor data is sent.
void CompetitionLobby___MeSetCompetitionType(uiCompetitionLobby_s* self, uint32_t type) {
  constexpr uint32_t kRaceTweak = 3;
  uiXuiScenePinata_s* scene = &self->scene;
  self->type = type;
  if (self->typeImage != nullptr) {
    assetManCloseData(self->typeImage);
    self->typeImage = nullptr;
  }
  support::supportPinataCompetitionGetGameModeFromType(self->type);
  if (type == kTypeRace) {
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeTitle, "raceTitle");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeDescription, "raceDescription");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->tweakTitle, "raceTweak");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->tweakDescription, "raceTweakDescription");
    XuiElementSetShow(self->raceBackground, 1);
    XuiElementSetShow(self->showBackground, 0);
    CompetitionLobby___MeSetTextureFromAid(self, &self->typePic, &self->typeImage, uiCompetitionLobbyDataGetImage(self->data, kLobbyImageRace));
    if (self->live != 0) {
      self->tweak = kRaceTweak;
    }
  } else if (type == kTypeShow) {
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeTitle, "showTitle");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeDescription, "showDescription");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->tweakTitle, "showTweak");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->tweakDescription, "showTweakDescription");
    XuiElementSetShow(self->raceBackground, 0);
    XuiElementSetShow(self->showBackground, 1);
    CompetitionLobby___MeSetTextureFromAid(self, &self->typePic, &self->typeImage, uiCompetitionLobbyDataGetImage(self->data, kLobbyImageShow));
    if (self->live != 0) {
      self->tweak = uiCompetitionLobbyDataGetShowTweak(self->data);
    }
  } else if (type == kTypeAny) {
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeTitle, "anyTitle");
    XuiClass_Scene_Pinata__SetElementLocText(scene, &self->typeDescription, "anyDescription");
    uiXuiTextElementSetText(self->tweakTitle, u"");
    uiXuiTextElementSetText(self->tweakDescription, u"");
    XuiElementSetShow(self->raceBackground, 0);
    XuiElementSetShow(self->showBackground, 0);
  }
  if (self->holdMode == 0) {
    ShowTweakControls(self, type);
  }
  ShowTweakNumber(self);
  if (self->holdMode != 0) {
    if (game::gameLiveSessionIsInactive(kSessionCompetition) == 0) {
      return;
    }
    if (support::supportPinataCompetitionGetWorkspace()->padLocked == 0) {
      CompetitionLobby___MeSetSearchMode(self);
      return;
    }
    DropPendingInvite(self);
    return;
  }
  if (self->live != 0) {
    CompetitionLobby__SendCompetitorData(self);
  }
}
DETIP_NATIVE(sub_825F82B8, CompetitionLobby___MeSetCompetitionType);

// The slot to fill next (name proposed: CompetitionLobby_meChooseSlot)(this, invited): with `invited`, the first slot
// sending an invite; else the first empty, then open, then empty again, then ai one. Returns its index, -1 when none is.
int32_t CompetitionLobby_meChooseSlot(uiCompetitionLobby_s* self, uint32_t invited) {
  const auto find = [self](int32_t state) {
    for (int32_t slot = 0; slot < static_cast<int32_t>(kCompetitionSlots); ++slot) {
      if (self->slots[slot]->state == state) {
        return slot;
      }
    }
    return -1;
  };
  if (invited != 0) {
    const int32_t slot = find(kCompetitionSlotSendingInvite);
    if (slot != -1) {
      return slot;
    }
  }
  for (const int32_t state : {kCompetitionSlotEmpty, kCompetitionSlotOpen, kCompetitionSlotEmpty, kCompetitionSlotAi}) {
    const int32_t slot = find(state);
    if (slot != -1) {
      return slot;
    }
  }
  return -1;
}
DETIP_NATIVE(sub_825F9760, CompetitionLobby_meChooseSlot);

// The focus given back to the lobby (name proposed: CompetitionLobby_meRestoreFocus)(this): the lobby's element
// focused for this box's user.
void CompetitionLobby_meRestoreFocus(uiCompetitionLobby_s* self) {
  uiXuiElementSetFocus(self->scene.scene.handle, self->user);
}
DETIP_NATIVE(sub_825FB010, CompetitionLobby_meRestoreFocus);

// CompetitionLobby::_MeIsCharacterUnavailable(this, tag): whether ai character `tag` (382 to 420) may not be picked:
// 3 for a tag without stats or outside the characters (and for 409 and 410), 2 while the player has not unlocked it
// (its auto player stat 21 of the tag, or of an unlock tag first for some; player stat 9066 for 420), 1 when an ai slot
// has it as its judge already, else 0.
int32_t CompetitionLobby___MeIsCharacterUnavailable(uiCompetitionLobby_s* self, uint32_t tag) {
  constexpr uint32_t kFirstCharacter = 382;
  constexpr uint32_t kStatUnlocked = 21;
  constexpr uint32_t kStatLastCharacter = 9066;
  constexpr int32_t kUnavailable = 3;
  constexpr int32_t kLocked = 2;
  constexpr int32_t kTaken = 1;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(static_cast<int32_t>(tag));
  if (unit == nullptr || unit->common == nullptr) {
    return kUnavailable;
  }
  ReleaseStats(unit);
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const auto unlocked = [player](int32_t statTag) { return support::supportPinataMsg_Send_QueryAutoPlayerStat(kStatUnlocked, statTag, player) != 0; };
  const int32_t own = static_cast<int32_t>(tag);
  bool available;
  switch (tag - kFirstCharacter) {
    case 0: case 1: case 3: case 4: case 5: case 7: case 8: case 9: case 10: case 11: case 15: case 16: case 17: case 18: case 20: case 21:
      available = unlocked(own);
      break;
    case 2:
      available = unlocked(798);
      break;
    case 6:
      available = unlocked(1837) || unlocked(own);
      break;
    case 12:
      available = unlocked(1832) || unlocked(own);
      break;
    case 13:
      available = unlocked(1835);
      break;
    case 19:
      available = unlocked(1834) || unlocked(own);
      break;
    case 22:
      available = unlocked(1833);
      break;
    case 23:
      available = unlocked(1830);
      break;
    case 24:
      available = unlocked(1831);
      break;
    case 25:
      available = unlocked(1838);
      break;
    case 26:
      available = unlocked(1839);
      break;
    case 29: case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37:
      available = true;
      break;
    case 38:
      available = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatLastCharacter, player) != 0;
      break;
    default:
      return kUnavailable;
  }
  if (!available) {
    return kLocked;
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    const uiCompetitionLobbySlot_s* gamer = self->slots[slot];
    if (gamer->state == kCompetitionSlotAi && gamer->record.judge == own) {
      return kTaken;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825FB990, CompetitionLobby___MeIsCharacterUnavailable);

// CompetitionLobby::_MeGenerateRandomAiCharacter(this, slot): a random character tag from 382 to 428 that is free and
// no other slot has as its judge, drawn by the thread's random seed. Returns the tag, or 383 when none is free (the
// original leaves its empty candidate list then; natively it is destroyed either way).
uint32_t CompetitionLobby___MeGenerateRandomAiCharacter(uiCompetitionLobby_s* self, uint32_t slot) {
  constexpr uint32_t kFirstCharacter = 382;
  constexpr uint32_t kEndCharacter = 429;
  constexpr uint32_t kFallbackCharacter = 383;
  ds::dsList2_s candidates;
  ds::dsList2ConstructX(&candidates, static_cast<int32_t>(sizeof(uint32_t)), 100, 0);
  for (uint32_t tag = kFirstCharacter; tag < kEndCharacter; ++tag) {
    if (CompetitionLobby___MeIsCharacterUnavailable(self, tag) != 0) {
      continue;
    }
    bool taken = false;
    for (uint32_t other = 0; other < kCompetitionSlots && !taken; ++other) {
      taken = other != slot && self->slots[other]->record.judge == static_cast<int32_t>(tag);
    }
    if (!taken) {
      ds::dsList2InsertAndSetBlock(&candidates, &tag);
    }
  }
  uint8_t* const blocks = candidates.base;
  if (candidates.top.get() == blocks) {
    ds::dsList2Destruct(&candidates);
    return kFallbackCharacter;
  }
  uint32_t* seed = ml::mlRndGetGlobalPtr();
  *seed = *seed * 1664525u + 1013904223u;
  const float unit = std::bit_cast<float>((*seed & 0x7FFFFFu) | 0x3F800000u) - 1.0f;
  const uint32_t pick = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * static_cast<float>(candidates.listSize))));
  uint32_t character = 0;
  std::memcpy(&character, blocks + pick * candidates.blockSize, sizeof(character));
  ds::dsList2Destruct(&candidates);
  return character;
}
DETIP_NATIVE(sub_825F6EC0, CompetitionLobby___MeGenerateRandomAiCharacter);

// CompetitionLobby::_MeHandleSelectAtSlot(this): a select by this box's user on the selected slot. On its ready button
// the slot's ready state turns over (unless launched, or the wheel turns offline); on its player button the lobby joins
// the slot's search result while holding, opens the player list with friends to pick from, or makes the slot an ai
// one; on its pinata button the pinata list opens when a pinata is near the cursor. Retail quirk: with no slot selected
// (-1) the original reads the mode word as the slot; natively nothing happens.
void CompetitionLobby___MeHandleSelectAtSlot(uiCompetitionLobby_s* self) {
  const int32_t slot = self->selectedSlot;
  const uint8_t mine = self->user;
  const uiXuiHandle focus = MyFocus(self);
  if (focus == 0 || slot < 0 || slot >= static_cast<int32_t>(kCompetitionSlots)) {
    return;
  }
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  if (focus == gamer->playerCheck) {
    const int32_t state = gamer->ready;
    if (state == 2 || (self->allReady != 0 && self->live == 0)) {
      return;
    }
    CompetitionLobby__SetSlotReady(self, static_cast<uint32_t>(slot), state == 0 ? 1u : 0u, 1);
  } else if (focus == gamer->playerItem) {
    if (self->holdMode != 0) {
      CompetitionLobby___MeJoinGame(self, static_cast<uint32_t>(gamer->searchIndex));
    } else if (self->friends != nullptr) {
      CompetitionLobby___MeOpenScrollyListPlayer(self, gamer, mine);
    } else {
      CompetitionLobby__SetSlotToAi(self, gamer->index);
    }
  } else if (focus == gamer->playerPinata) {
    if (CompetitionLobby___MeGetClosestPinataToCursor(self, gamer) != nullptr) {
      CompetitionLobby___MeOpenScrollyListPinata(self, gamer, self->user);
    }
  }
}
DETIP_NATIVE(sub_825F9878, CompetitionLobby___MeHandleSelectAtSlot);

// CompetitionLobby::_MeHandleSelectAtTop(this): a select by this box's user on the lobby's top buttons. The two type
// arrows step the competition type back or on (three types while holding, two otherwise); the two tweak arrows step
// the tweak number within the type's range and show it. The refresh button, not holding, asks whether to quit (event
// 173, line 228 or 229 by the type) with the close ability off. Not holding, a tweak step, or a type step that lands on
// type 0, sends the tweak number to every member.
void CompetitionLobby___MeHandleSelectAtTop(uiCompetitionLobby_s* self) {
  constexpr uint32_t kEventQuit = 173;
  constexpr uint32_t kLineQuit = 228;
  const int32_t type = static_cast<int32_t>(self->type);
  const uint32_t lowest = uiCompetitionLobbyDataGetTypeTweakLowest(self->data, self->type);
  const uint32_t highest = uiCompetitionLobbyDataGetTypeTweakHighest(self->data, self->type);
  const uiXuiHandle focus = MyFocus(self);
  if (focus == 0) {
    return;
  }
  const bool holding = self->holdMode != 0;
  const auto setType = [self](int32_t newType) {
    CompetitionLobby___MeSetCompetitionType(self, static_cast<uint32_t>(newType));
    return newType == 0;
  };
  bool changed;
  if (focus == self->typeUpArrow) {
    int32_t newType = type - 1;
    if (newType < 0) {
      newType = holding ? 2 : 1;
    }
    changed = setType(newType);
  } else if (focus == self->typeDownArrow) {
    changed = setType(holding ? (type + 1) % 3 : (type + 1) % 2);
  } else if (focus == self->tweakUpArrow) {
    ++self->tweak;
    if (highest < self->tweak) {
      self->tweak = lowest;
    }
    if (lowest > self->tweak) {
      self->tweak = highest;
    }
    ShowTweakNumber(self);
    changed = true;
  } else if (focus == self->tweakDownArrow) {
    self->tweak = lowest == self->tweak ? highest : self->tweak - 1;
    ShowTweakNumber(self);
    changed = true;
  } else {
    if (focus == self->refreshButton && !holding) {
      game::gameEventSendCharacterFromTableEx(kEventQuit, kLineQuit + (type != 0 ? 1u : 0u), 0xFFFFFFFFu, 0u, static_cast<void*>(self->scene.scene.owner.get()), 0u, QuitClosedCallback, ContextOfHandle(self->scene.scene.id), nullptr, 0, 0, 1, 1, 0xFFFFFFFFu, 0, 0xFFFFFFFFu);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityClose, 0);
      self->quitting = 1;
    }
    return;
  }
  if (changed && self->holdMode == 0) {
    CompetitionLobby___MeSyncTweakNumber(self, kAllMembers);
  }
}
DETIP_NATIVE(sub_825F9B38, CompetitionLobby___MeHandleSelectAtTop);

// CompetitionLobby::OnPressing(this, control, key, user): while the lobby takes input (no hold, not quitting, offline
// players allowed) a press by another user than this box's on one of the hold controls is an offline player's
// direction press, given to the user's slot unless its scrolly list is open. Returns 1, or 0 when the lobby takes no
// input.
uint32_t CompetitionLobby__OnPressing(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  if (self->holdMode != 0 || self->quitting != 0 || self->offlineAllowed == 0 || user == self->user) {
    return 0;
  }
  if (!IsHoldTarget(self, control)) {
    return 1;
  }
  uiCompetitionLobbySlot_s* gamer = SlotOfPad(self, user & 0xFFu);
  if (gamer != nullptr && gamer->list == nullptr) {
    CompetitionLobby___MeProcessOfflinePlayerDirectionPress(self, gamer->index, key);
  }
  return 1;
}
DETIP_NATIVE(sub_825F2CC8, CompetitionLobby__OnPressing);

// CompetitionLobby::OnPress(this, control, key, user): unless the lobby holds, a press on one of the hold controls goes
// to the user's slot: to its open scrolly list (the list's own press handler first, then A selects, B backs out and
// Back exits) or to its offline player buttons. Start from a user without a slot adds an offline player: offline the
// host is asked, online the user takes the slot to fill next. Returns 1.
uint32_t CompetitionLobby__OnPress(uiCompetitionLobby_s* self, uiXuiHandle control, uint32_t key, uint32_t user) {
  if (self->holdMode != 0 || !IsHoldTarget(self, control)) {
    return 1;
  }
  uiCompetitionLobbySlot_s* gamer = SlotOfPad(self, user & 0xFFu);
  if (gamer != nullptr) {
    uiXuiScrollyList_s* list = gamer->list;
    if (list == nullptr) {
      CompetitionLobby___MeProcessOfflinePlayerButtonPress(self, gamer->index, key);
      return 1;
    }
    uiXuiScene_s* scene = &list->base.scene;
    if (scene->vtable->onNotifyPress(scene, control, key, user) != 0) {
      return 1;
    }
    if (key == kKeySelect) {
      XuiClassPinataScrollyList__SelectPressed(gamer->list);
    } else if (key == kKeyBack) {
      XuiClassPinataScrollyList__BackPressed(gamer->list);
    } else if (key == kKeyExit) {
      XuiClassPinataScrollyList__ExitPressed(gamer->list);
    }
    return 1;
  }
  if (key != kKeyStart) {
    return 1;
  }
  if (self->live == 0) {
    CompetitionLobby___MeAskHostToAddPlayer(self, user);
  } else if (CompetitionLobby_meChooseSlot(self, 0) != -1) {
    CompetitionLobby__SetSlotToOffline(self, user, 0xFFFFFFFFu);
  }
  return 1;
}
DETIP_NATIVE(sub_825F2DD0, CompetitionLobby__OnPress);

// CompetitionLobby::_MeProcessOfflinePlayerDirectionPress(this, slot, key): left and right move an offline player's
// cursor between the slot's player, pinata and ready buttons, with the short down sound. Left only from the ready
// button of a slot not asked to quit and not ready; right not while asked to quit.
void CompetitionLobby___MeProcessOfflinePlayerDirectionPress(uiCompetitionLobby_s* self, uint32_t slot, uint32_t key) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  uiCompetitionLobbyCursor_s* cursor = gamer->cursor;
  if (cursor == nullptr) {
    return;
  }
  const uiXuiHandle on = cursor->on;
  uiXuiHandle target;
  if (IsOneOf(key, kKeyLeft)) {
    if (gamer->quitAsked != 0 || gamer->ready == 1 || on != gamer->playerCheck) {
      return;
    }
    target = gamer->playerPinata;
  } else if (IsOneOf(key, kKeyRight)) {
    if (gamer->quitAsked != 0) {
      return;
    }
    if (on == gamer->playerItem) {
      target = gamer->playerPinata;
    } else if (on == gamer->playerPinata) {
      target = gamer->playerCheck;
    } else {
      return;
    }
  } else {
    return;
  }
  CompetitionLobby__OnNotifySelChanged(self, cursor, target);
  PlayShortDown(self);
}
DETIP_NATIVE(sub_825F3560, CompetitionLobby___MeProcessOfflinePlayerDirectionPress);

// CompetitionLobby::_MeProcessOfflinePlayerButtonPress(this, slot, key): a button of an offline player's slot. A, while
// asked to quit, quits (online the slot becomes an ai slot, offline it is cleaned up); else on the pinata button it
// opens the pinata list when a pinata may be taken, on the ready button it turns the ready state over (not once
// launched or while the wheel turns). B puts the quit question away, or asks it from the player button. Y on the player
// button of a slot with a xuid shows its gamer card while the competition session is of type 1 and the pad is signed
// in. Back asks the quit question, a ready slot first becoming not ready (SetSlotReady inlined).
void CompetitionLobby___MeProcessOfflinePlayerButtonPress(uiCompetitionLobby_s* self, uint32_t slot, uint32_t key) {
  uiCompetitionLobbySlot_s* gamer = self->slots[slot];
  uiCompetitionLobbyCursor_s* cursor = gamer->cursor;
  if (cursor == nullptr) {
    return;
  }
  const uiXuiHandle on = cursor->on;
  const bool quitAsked = gamer->quitAsked != 0;
  switch (key) {
    case kKeySelect:
      if (quitAsked) {
        CompetitionLobby___MeSetConfirmQuit(self, gamer, cursor, 0);
        if (self->live != 0) {
          CompetitionLobby__SetSlotToAi(self, slot);
        } else {
          CompetitionLobby___MeCleanUpSlot(self, self->slots[slot]);
        }
      } else if (on == gamer->playerPinata) {
        if (CompetitionLobby_meGamerCanTakePinata(self, gamer) != 0) {
          CompetitionLobby___MeOpenScrollyListPinata(self, gamer, gamer->pad);
        }
      } else if (on == gamer->playerCheck) {
        const int32_t state = gamer->ready;
        if (state != 2 && self->allReady == 0) {
          CompetitionLobby__SetSlotReady(self, slot, state == 0 ? 1u : 0u, 1);
        }
      }
      return;
    case kKeyBack:
      if (quitAsked) {
        CompetitionLobby___MeSetConfirmQuit(self, gamer, cursor, 0);
      } else if (on == gamer->playerItem) {
        CompetitionLobby___MeSetConfirmQuit(self, gamer, cursor, 1);
      }
      return;
    case kKeyY: {
      const live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
      if (on != gamer->playerItem || quitAsked || gamer->xuid == 0 || session == nullptr || live::liveSessionInstGetType(session) != 1) {
        return;
      }
      if (platform::online::GetSigninState(gamer->pad) != 0) {
        platform::online::ShowGamerCardUI(gamer->pad, gamer->xuid);
      }
      return;
    }
    case kKeyExit:
      if (quitAsked) {
        return;
      }
      if (gamer->ready == 1) {
        ApplySlotReady(self, gamer->index, 0, 1);
      }
      CompetitionLobby___MeSetConfirmQuit(self, gamer, gamer->cursor, 1);
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_825F3078, CompetitionLobby___MeProcessOfflinePlayerButtonPress);

// CompetitionLobby::OnControlNavigate(this, from, to): where a move of the focus from `from` toward `to` lands. Nothing
// changes (returns `to`) without a from, while quitting, without offline players allowed, while holding with an invite
// running, or on a slot asked to quit or to boot (or this box's ready slot). Holding, the two type arrows lead to the
// refresh button, and moving up from the first or down from the last search result scrolls the results. Online, the
// type arrows lead to the refresh button with the short down sound, and the tweak arrows (when the type has no tweak)
// lead to the type arrows. Offline, the type arrows lead into the slots. Otherwise the move stays on `from`. A move onto
// or off the refresh button changes the tab's ability (80 or 3), and a real move plays the short down sound.
uiXuiHandle CompetitionLobby__OnControlNavigate(uiCompetitionLobby_s* self, uiXuiHandle from, uiXuiHandle to) {
  if (from == 0 || self->quitting != 0 || self->offlineAllowed == 0) {
    return to;
  }
  const bool holding = self->holdMode != 0;
  if (holding && support::supportPinataCompetitionGetWorkspace()->padLocked != 0) {
    return to;
  }
  const int32_t selected = self->selectedSlot;
  bool hasSlot = false;
  bool mySlot = false;
  if (selected != -1) {
    const uiCompetitionLobbySlot_s* gamer = self->slots[selected];
    if (gamer->quitAsked != 0 || gamer->bootAsked != 0) {
      return to;
    }
    hasSlot = true;
    mySlot = self->user == gamer->pad;
    if (mySlot && gamer->ready == 1) {
      return to;
    }
  }
  const auto onSelectedSlot = [self, from, selected] { return SlotOfButton(self, from) == selected; };
  uiXuiHandle result = from;
  if (holding) {
    if (self->searchMode == 1) {
      return to;
    }
    const uiXuiHandle typeOn = self->typeDownArrow;
    const uiXuiHandle typeBack = self->typeUpArrow;
    if ((to == typeOn && from == typeBack) || (to == typeBack && from == typeOn)) {
      result = self->refreshButton;
    } else {
      if (from == self->tweakUpArrow || from == self->tweakDownArrow) {
        return to;
      }
      const uiCompetitionLobbySlot_s* last = self->slots[kCompetitionSlots - 1];
      const uiCompetitionLobbySlot_s* top = self->slots[0];
      if (to == last->playerItem && from == typeBack) {
        if (last->state == kCompetitionSlotSearchResult && *live::liveSearchResultsGetCount() > last->searchIndex + 1) {
          const int32_t first = top->searchIndex + 1;
          if (first >= 0) {
            CompetitionLobby___MeSetTopSearchResult(self, static_cast<uint32_t>(first));
            return to;
          }
        }
      } else if (to == top->playerItem && from == typeOn) {
        if (top->state == kCompetitionSlotSearchResult && top->searchIndex > 0) {
          const int32_t first = top->searchIndex - 1;
          if (first >= 0) {
            CompetitionLobby___MeSetTopSearchResult(self, static_cast<uint32_t>(first));
            return to;
          }
        }
      } else if (hasSlot && onSelectedSlot()) {
        return to;
      }
    }
  } else if (self->live != 0) {
    if (hasSlot && onSelectedSlot() && !mySlot) {
      return to;
    }
    const uiXuiHandle typeOn = self->typeDownArrow;
    const uiXuiHandle typeBack = self->typeUpArrow;
    if ((to == typeOn && from == typeBack) || (to == typeBack && from == typeOn)) {
      PlayShortDown(self);
      return self->refreshButton;
    }
    const uiCompetitionLobbySlot_s* top = self->slots[0];
    if (from == top->playerItem && to == self->tweakDownArrow) {
      result = top->playerPinata;
    } else if (uiCompetitionLobbyDataGetTypeHasTweak(self->data, self->type) == 0) {
      if (from == self->tweakUpArrow) {
        result = typeBack;
      } else if (from == self->tweakDownArrow) {
        result = typeOn;
      }
    }
  } else {
    if (from == self->typeDownArrow) {
      result = self->slots[kCompetitionSlots - 1]->playerItem;
    } else if (from == self->typeUpArrow) {
      result = self->slots[0]->playerItem;
    } else if (from == self->tweakUpArrow || from == self->tweakDownArrow) {
      return to;
    } else if (onSelectedSlot() && !mySlot) {
      return to;
    }
  }
  if (result == to) {
    return result;
  }
  if (to == self->refreshButton) {
    garden::meSetTabEntryValue(TabScene(self), 0, static_cast<int32_t>(kAbilityAccept));
  } else if (result == self->refreshButton) {
    garden::meSetTabEntryValue(TabScene(self), 0, static_cast<int32_t>(kAbilityBack));
  }
  if (result != 0) {
    PlayShortDown(self);
  }
  return result;
}
DETIP_NATIVE(sub_825F5158, CompetitionLobby__OnControlNavigate);

// CompetitionLobby::OnOpenShow(this): the app's scene slots of the garden scene have their +12 cleared, the scene
// shows, and the focus goes to the refresh button (while holding, not opened to join and no invite running) or to the
// first slot's player button, which is selected, with the tab's ability set for it (3 or 80). Returns the ability
// call's answer.
uint32_t CompetitionLobby__OnOpenShow(uiCompetitionLobby_s* self) {
  MarkGardenSceneSlots(0);
  XuiClass_Scene__OnOpenShow(&self->scene.scene);
  uint32_t ability;
  if (self->holdMode != 0 && self->joinSession == 0 && support::supportPinataCompetitionGetWorkspace()->padLocked == 0) {
    uiXuiElementSetFocus(self->refreshButton, self->user);
    CompetitionLobby___MeSelectSlotAndObject(self, self->refreshButton);
    ability = kAbilityBack;
  } else {
    uiXuiElementSetFocus(self->slots[0]->playerItem, self->user);
    CompetitionLobby___MeSelectSlotAndObject(self, self->slots[0]->playerItem);
    ability = kAbilityAccept;
  }
  return static_cast<uint32_t>(garden::meSetTabEntryValue(TabScene(self), 0, static_cast<int32_t>(ability)));
}
DETIP_NATIVE(sub_825F1768, CompetitionLobby__OnOpenShow);

// CompetitionLobby::_MeInitialiseLobby(this, a): the lobby set up. Its data asset is opened and the character tags 411
// to 419 unlocked; the four slot cursors are made (their journal cursors hidden) and this box's cursor follows its
// session key's slot. Without a hold the wheel is found, reset and its picture faded out. The four offline player
// buttons become hold controls, the lobby's controls are found and shown for its mode, and the four slots made.
// Holding, the lobby takes competition type 2 (inlined, its texts through GetTextForElement), empties its slots and
// goes to mode 0; offline the slots are set up and the host asked for its slots (412); online this box hosts: slot 0
// is the host's, the friends list is set up, the others are ai slots, a waiting invite is played back, lobby mode 5,
// and the session request is queued as the host migration does. Then the ui game holds, the three live inbox handlers
// are registered and, not holding, this box's session key goes to every connected member (407). Ability 26 is turned
// off. Returns 1.
uint32_t CompetitionLobby___MeInitialiseLobby(uiCompetitionLobby_s* self, uint32_t) {
  constexpr uint32_t kStatUnlocked = 21;
  constexpr int32_t kFirstUnlockedTag = 411;
  constexpr int32_t kUnlockedTags = 9;
  constexpr uint32_t kFriendsListProperties = 30;
  constexpr float kCursorStopped = std::bit_cast<float>(0x3F266666u);  // 0x82161190: 0.65
  uiXuiScenePinata_s* scene = &self->scene;
  uiXuiHandle top = 0;
  self->data = static_cast<const uiCompetitionLobbyData_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(scene, scene->scene.sceneId, "aid_misc_pinata_ui_params_cached_"));
  for (int32_t i = 0; i < kUnlockedTags; ++i) {
    support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(kStatUnlocked, kFirstUnlockedTag + i, 1);
  }
  self->unknown_438 = 0;
  char16_t* text = uiTextBuffer();
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbyCursor_s* cursor = &self->cursors[slot];
    gl::glStringUnicodePrintf(text, kTextChars, u"button_Cursor%u", slot + 1);
    uiXuiElementGetChildById(scene->scene.handle, text, &cursor->element);
    JournalCursor_s* block = JournalCursor_Allocate();
    JournalCursor_s* mover = block != nullptr ? JournalCursor__JournalCursor(block, cursor->element, nullptr) : nullptr;
    cursor->mover = mover;
    // Retail quirk: the opacity and lit word are written through a null cursor too; natively only to a cursor.
    if (mover != nullptr) {
      JournalCursorSetWantedOpacity(mover, kCursorStopped);
      JournalCursorSetLit(mover, 0);
    }
    XuiElementSetShow(cursor->element, 0);
    cursor->hidden = 1;
    cursor->on = 0;
    cursor->wasOn = 0;
    cursor->transform = ml::mlMtx44{};
    self->padCursors[slot] = nullptr;
  }
  // Retail quirk: a user not in a session (key -1) stores the cursor in the word before the pad cursors; natively only
  // a key of a slot stores it.
  const int32_t mySlot = static_cast<int8_t>(SessionKeyByte(live::liveUiSystemGetUser()));
  self->selectedCursor = mySlot;
  if (mySlot >= 0 && mySlot < static_cast<int32_t>(kCompetitionSlots)) {
    self->padCursors[mySlot] = &self->cursors[0];
  }
  if (self->holdMode != 0) {
    self->wheel = nullptr;
    self->wheelPicture = nullptr;
  } else {
    uiXuiHandleManager_s* manager = scene->scene.system->handleManager;
    const uiXuiHandle handle = ObjectOfId(manager, uiXuiHandleManagerGetListHead(manager, 544));
    // Retail quirk: without a "Time" scene the original goes on with an old frame word as the wheel; natively the
    // wheel stays null and is left alone.
    auto* wheel = static_cast<uiCompetitionWheel_s*>(ObjectOfClass(handle, g_timeClass, u"Time", u"XuiScene"));
    self->wheel = wheel;
    if (wheel != nullptr) {
      wheel->inUse = 1;
      XuiElementSetShow(wheel->picture, 0);
      XuiElementSetShow(wheel->timeline, 1);
      XuiElementSetShow(wheel->other, 1);
    }
    CompetitionLobby_meSpinWheel(self->wheel, 0.0f);
    self->allReady = 0;
    self->countdown = uiCompetitionLobbyDataGetWheelSeconds(self->data);
    const uint32_t pictureId = uiXuiHandleManagerGetListHead(scene->scene.system->handleManager, 504);
    if (pictureId == 0xFFFFFFFFu) {
      self->wheelPicture = nullptr;
    } else {
      uiXuiScenePinata_s* picture = uiXuiSystemGetSceneInstance(scene->scene.system->handleManager, pictureId);
      self->wheelPicture = picture;
      if (picture != nullptr) {
        uiXuiElementSetOpacity(picture->scene.handle, 0.0f);
      }
    }
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    if (slot == 0) {
      gl::glStringUnicodePrintf(text, kTextChars, u"offlinePlayerButton");
    } else {
      gl::glStringUnicodePrintf(text, kTextChars, u"offlinePlayerButton%u", slot + 1);
    }
    uiXuiElementGetChildById(scene->scene.handle, text, &self->holdTargets[slot]);
    XuiClass_Button_c___MeEnsureXuiClass_Button_c();
    // Retail quirk: a button without an object has the previous object's fields set again; natively it is skipped.
    void* object = nullptr;
    uiXuiObjectFromHandle(self->holdTargets[slot], &object);
    if (object != nullptr) {
      // The offline player button answers its slot's user, holds and keeps its user's press.
      auto* const button = static_cast<uiXuiButton_s*>(object);
      button->user = slot;
      button->holdable = 1;
      button->userKnown = 1;
      button->keepPress = 1;
    }
  }
  uiXuiElementGetChildById(scene->scene.handle, u"statusBar", &self->statusBar);
  uiXuiElementGetChildById(scene->scene.handle, u"typeUpArrow", &self->typeUpArrow);
  uiXuiElementGetChildById(scene->scene.handle, u"typeDownArrow", &self->typeDownArrow);
  uiXuiElementGetChildById(scene->scene.handle, u"tweakUpArrow", &self->tweakUpArrow);
  uiXuiElementGetChildById(scene->scene.handle, u"tweakDownArrow", &self->tweakDownArrow);
  uiXuiElementGetChildById(scene->scene.handle, u"top", &top);
  uiXuiElementGetChildById(scene->scene.handle, u"refreshButton", &self->refreshButton);
  uiXuiElementGetChildById(top, u"typeTitle", &self->typeTitle);
  uiXuiElementGetChildById(top, u"typeDescription", &self->typeDescription);
  uiXuiElementGetChildById(top, u"tweakTitle", &self->tweakTitle);
  uiXuiElementGetChildById(top, u"tweakNumber", &self->tweakNumber);
  uiXuiElementGetChildById(top, u"typePic", &self->typePic);
  uiXuiElementGetChildById(top, u"tweakDescription", &self->tweakDescription);
  uiXuiElementGetChildById(top, u"refreshIcon", &self->refreshIcon);
  uiXuiElementGetChildById(top, u"howToIcon", &self->howToIcon);
  uiXuiElementGetChildById(top, u"tweakUpArrow", &self->topTweakUpArrow);
  uiXuiElementGetChildById(top, u"tweakDownArrow", &self->topTweakDownArrow);
  uiXuiElementGetChildById(top, u"typeUpArrow", &self->topTypeUpArrow);
  uiXuiElementGetChildById(top, u"typeDownArrow", &self->topTypeDownArrow);
  uiXuiElementGetChildById(top, u"tweakNumberBackground", &self->tweakNumberBackground);
  uiXuiElementGetChildById(scene->scene.handle, u"searchResultsUpArrow", &self->searchResultsUpArrow);
  uiXuiElementGetChildById(scene->scene.handle, u"searchResultsDownArrow", &self->searchResultsDownArrow);
  uiXuiElementGetChildById(top, u"raceBackground", &self->raceBackground);
  uiXuiElementGetChildById(top, u"showBackground", &self->showBackground);
  self->typeImage = nullptr;
  if (self->holdMode != 0) {
    XuiElementSetShow(self->refreshIcon, 1);
    for (const uiXuiHandle element : {self->howToIcon, self->tweakTitle, self->tweakNumber, self->tweakDescription, self->typePic, self->topTweakUpArrow, self->topTweakDownArrow, self->tweakNumberBackground}) {
      XuiElementSetShow(element, 0);
    }
  } else {
    XuiElementSetShow(self->refreshIcon, 0);
    XuiElementSetShow(self->searchResultsDownArrow, 0);
    XuiElementSetShow(self->searchResultsUpArrow, 0);
    XuiElementSetShow(self->howToIcon, self->live != 0 ? 1u : 0u);
    CompetitionLobby___MeSetCompetitionType(self, kTypeRace);
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    auto* block = static_cast<uiCompetitionLobbySlot_s*>(gl::glMemAlloc(sizeof(uiCompetitionLobbySlot_s)));
    self->slots[slot] = block != nullptr ? XuiCompetitionLobbySlot__XuiCompetitionLobbySlot(block, self, slot) : nullptr;
  }
  if (self->holdMode != 0) {
    // CompetitionLobby::_MeSetCompetitionType(this, 2) inlined, with its texts taken through GetTextForElement. Its
    // tweak controls and competitor data parts are for a lobby that does not hold, so they never run here.
    self->friends = nullptr;
    self->type = kTypeAny;
    if (self->typeImage != nullptr) {
      assetManCloseData(self->typeImage);
      self->typeImage = nullptr;
    }
    support::supportPinataCompetitionGetGameModeFromType(self->type);
    XuiClass_Scene_Pinata__GetTextForElement(scene, text, kTextChars, &self->typeTitle, "anyTitle");
    uiXuiTextElementSetText(self->typeTitle, text);
    XuiClass_Scene_Pinata__GetTextForElement(scene, text, kTextChars, &self->typeDescription, "anyDescription");
    uiXuiTextElementSetText(self->typeDescription, text);
    uiXuiTextElementSetText(self->tweakTitle, u"");
    uiXuiTextElementSetText(self->tweakDescription, u"");
    XuiElementSetShow(self->raceBackground, 0);
    XuiElementSetShow(self->showBackground, 0);
    ShowTweakNumber(self);
    if (game::gameLiveSessionIsInactive(kSessionCompetition) != 0) {
      if (support::supportPinataCompetitionGetWorkspace()->padLocked == 0) {
        CompetitionLobby___MeSetSearchMode(self);
      } else {
        DropPendingInvite(self);
      }
    }
    for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
      XuiCompetitionLobbySlot__SetSlotToEmpty(self->slots[slot]);
    }
    CompetitionLobby___MeSetLobbyMode(self, 0);
  } else if (self->live == 0) {
    CompetitionLobby__InitialiseSlots(self);
    live::liveSessionInst_s* session = live::liveSessionsGetByKey(kSessionCompetition);
    if (session != nullptr && SessionIsRunning(session)) {
      live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, kMsgAskHostForSlots, kLiveChannel, nullptr, nullptr, 0, 0);
    }
    self->friends = nullptr;
  } else {
    uiCompetitionLobbySlot_s* host = self->slots[0];
    CompetitionLobby___MeCleanUpSlot(self, host);
    XuiCompetitionLobbySlot__SetSlotToHost(host);
    CompetitionLobby___MeSlotChanged(self, 0, 1);
    if (support::supportPinataCompetitionGetWorkspace()->kind == 1) {
      live::liveFriendsList_s* friends = live::liveFriendsListAllocate();
      self->friends = friends;
      live::liveFriendsListSetup(friends, self->user, kFriendsListProperties);
    } else {
      self->friends = nullptr;
    }
    for (uint32_t slot = 1; slot < kCompetitionSlots; ++slot) {
      XuiCompetitionLobbySlot__SetSlotToAi(self->slots[slot]);
    }
    CompetitionLobby___MeSelectSlotAndObject(self, self->typeUpArrow);
    const int32_t invite = self->pendingInvite;
    self->searchMode = 0;
    if (invite != -1) {
      const uiXuiHandle inviteScene = ObjectOfId(uiSystemInstGetXuiSystem()->handleManager, static_cast<uint32_t>(invite));
      if (inviteScene != 0) {
        uiXuiSceneInterruptTransitions(inviteScene);
        uiXuiScenePlayBackFromTransition(inviteScene);
      }
      self->pendingInvite = -1;
    }
    CompetitionLobby___MeSetLobbyMode(self, 5);
    // The session request queued, the competition type 0 taken and the session marked hosted here: the steps of
    // CompetitionLobby::HostMigrated, which the original inlines.
    CompetitionLobby__HostMigrated(self);
  }
  CompetitionLobby___MeSelectSlotAndObject(self, self->typeUpArrow);
  // The current can do set (a player's, 0 or 1) holds its lobby counter (+52) and its total (+244) one up.
  constexpr uint32_t kCanDoLobby = 52;
  constexpr uint32_t kCanDoTotal = 244;
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, kCanDoLobby) += 1;
    *uiGameCanDoGetCount(set, kCanDoTotal) += 1;
  }
  self->handlerSession = live::liveMsgsInboxRegisterHandler(meLobbyLiveMessageHandler, 406, 419, 0, self);
  self->handlerSystem = live::liveMsgsInboxRegisterHandler(meLobbyLiveMessageHandler, 11, 26, 0, self);
  self->handlerCompetition = live::liveMsgsInboxRegisterHandler(meLobbyLiveMessageHandler, 423, 456, 0, self);
  if (self->holdMode == 0) {
    const uint8_t key = SessionKeyByte(live::liveUiSystemGetUser());
    SendToMembers(live::liveSessionsGetByKey(kSessionCompetition), kMsgSessionKey, &key);
  }
  XuiClass_Scene_Pinata__ModifyAbility(scene, kAbilityRefresh, 0);
  return 1;
}
DETIP_NATIVE(sub_825F1A20, CompetitionLobby___MeInitialiseLobby);

// CompetitionLobby::OnInit(this, init): the lobby takes its init block, registers its live inbox handler for messages
// 420 to 422 and sets itself up. Offline and not holding it either joins the given session (search mode 3, lobby mode
// 0, the lobby details sent when this box hosts the group session) or waits offline (search mode 4, lobby mode 5);
// online the open places are made private and the garden partner's pad takes an offline slot. Then the scene is marked
// up and the pad info set up. Returns 1.
uint32_t CompetitionLobby__OnInit(uiCompetitionLobby_s* self, const uiCompetitionLobbyInit_s* init) {
  constexpr uint32_t kPadInfoKind = 1;
  constexpr uint32_t kPadInfoFlags = 2;
  self->offlineAllowed = 1;
  support::supportPinataCompetitionSetLobby(self);
  self->live = init->live;
  self->joinSession = init->joinSession;
  self->selectedSlot = -1;
  self->user = init->user;
  self->holdMode = init->holdMode;
  self->allReady = 0;
  self->showAgain = 0;
  self->popup = -1;
  self->popupButtons = -1;
  ds::dsList2ConstructX(&self->changedSlots, static_cast<int32_t>(sizeof(uint32_t)), 4, 0);
  for (uiCompetitionLobbyCursor_s& cursor : self->cursors) {
    cursor.mover = nullptr;
  }
  self->handlerSession = 0;
  self->handlerCompetition = 0;
  self->handlerSystem = 0;
  self->search = nullptr;
  self->handlerLobby = live::liveMsgsInboxRegisterHandler(meLobbyLiveMessageHandler, 420, 422, 0, self);
  self->tweak = 0;
  self->quitting = 0;
  self->pendingInvite = -1;
  CompetitionLobby___MeInitialiseLobby(self, 1);
  CompetitionLobby__GetNextEmptySlot(self);
  if (self->live == 0 && self->holdMode == 0) {
    uint32_t mode;
    if (init->joinSession != 0) {
      CompetitionLobby___MeJoinGame(self, init->session);
      self->holdMode = 1;
      self->searchMode = 3;
      if (live::liveSessionInstIsActive(kSessionGroup) != 0 && live::liveSessionInstIsHosting(kSessionGroup) != 0) {
        support::meSendCompetitionLobbyDetails();
      }
      mode = 0;
    } else {
      self->searchMode = 4;
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
      XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityBack, 0);
      mode = 5;
    }
    CompetitionLobby___MeSetLobbyMode(self, mode);
  }
  if (self->live != 0) {
    CompetitionLobby_meMakeOpenPlacesPrivate();
    const cursor::cursorInst_s* partner = GardenPartnerCursor(app::appSceneGetSceneInState(kSceneGarden));
    if (partner != nullptr) {
      CompetitionLobby__SetSlotToOffline(self, static_cast<uint32_t>(static_cast<int32_t>(cursor::cursorInstGetPadByte(partner))), 0xFFFFFFFFu);
    }
  }
  SetSceneUp(&self->scene, 1);
  self->pads.unknown_00 = 1;
  self->pads.numPads = 0;
  self->pads.pushed = 0;
  pad::padInfoInit(&self->pads.pads, kPadInfoKind, kPadInfoFlags);
  self->pads.name[0] = '\0';
  return 1;
}
DETIP_NATIVE(sub_825F1320, CompetitionLobby__OnInit);

// CompetitionLobby::Close(this, leave): unless the lobby is in a transition's state 3 to 5, the launch is sent when no
// hosted group session runs (or the running one is this box's), the lobby goes to mode 8 and the competition is left:
// with `leave` under a remote host, the garden scene leaves it and the top scene of the xui system closes at once;
// otherwise the garden scene leaves without a message, the competition border returns to the garden and an open popup
// goes away. Then the scene closes.
void CompetitionLobby__Close(uiCompetitionLobby_s* self, uint32_t leave) {
  const int32_t state = self->scene.scene.state;
  if (state < 3 || state > 5) {
    const live::liveSessionInst_s* group = live::liveSessionsGetByKey(kSessionGroup);
    if (group == nullptr || live::liveSessionInstGetState(group) == 0 || live::liveSessionInstGetIsHost(group) != 0) {
      // Retail quirk: the original hands the launch the active flag as its lobby; the launch never reads it.
      if (live::liveSessionInstIsActive(kSessionGroup) != 0) {
        CompetitionLobby_meSendLaunch(self);
      }
    }
    CompetitionLobby___MeSetLobbyMode(self, static_cast<uint32_t>(kCompetitionLobbyModeLaunching));
    if (leave != 0 && CompetitionLobby_meHostIsRemote() != 0) {
      SendLeavingCompetition(1);
      uiXuiHandleManager_s* manager = uiSystemInstGetXuiSystem()->handleManager;
      const uint32_t id = uiXuiHandleManagerGetListHead(manager, 432);
      if (id != 0xFFFFFFFFu) {
        uiXuiScenePinata_s* top = uiXuiSystemGetSceneInstance(manager, id);
        if (top != nullptr) {
          top->scene.vtable->closeImmediately(&top->scene, 0);
        }
      }
    } else {
      SendLeavingCompetition(0);
      uiXuiHandleManager_s* manager = self->scene.scene.system->handleManager;
      const uiXuiHandle object = ObjectOfId(manager, uiXuiHandleManagerGetListHead(manager, 432));
      CompetitionBorder__ReturnToGarden(CompetitionBorder__GetObjectFromHandle(object));
      const int32_t popup = self->popup;
      SetSceneUp(&self->scene, 0);
      if (popup != -1) {
        game::gameEventDestroyButtonsAndPopup(reinterpret_cast<uint32_t*>(&self->popupButtons), reinterpret_cast<uint32_t*>(&self->popup), 1);
      }
    }
  }
  XuiClass_Scene__Close(&self->scene.scene);
}
DETIP_NATIVE(sub_825F1550, CompetitionLobby__Close);

// CompetitionLobby::_MeFreeLobby(this): message 711 goes to the controllers of types 153 and 154 of the competition
// scene; a held release is let go; the wheel is reset and its picture made opaque; three of the live inbox handlers
// unregistered; each slot's journal cursor and slot freed; the type's image closed, the friends list released and,
// while holding, the search ended.
void CompetitionLobby___MeFreeLobby(uiCompetitionLobby_s* self) {
  constexpr uint32_t kMsgLobbyFreed = 711;
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgLobbyFreed);
  app::appScene_s* competition = app::appSceneGetSceneInState(kSceneCompetition);
  scene::sceneControlSendMsgToAllControllersOfTypeInScene(competition, 153, &msg);
  scene::sceneControlSendMsgToAllControllersOfTypeInScene(competition, 154, &msg);
  uiGameCanDoRelease34();
  uiCompetitionWheel_s* wheel = self->wheel;
  if (wheel != nullptr) {
    wheel->inUse = 0;
    XuiElementSetShow(wheel->picture, 1);
    XuiElementSetShow(wheel->timeline, 0);
    XuiElementSetShow(wheel->other, 0);
  }
  if (self->wheelPicture != nullptr) {
    uiXuiElementSetOpacity(self->wheelPicture->scene.handle, 1.0f);
  }
  for (uint32_t* handler : {&self->handlerSession, &self->handlerSystem, &self->handlerCompetition}) {
    if (*handler != 0) {
      live::liveMsgsInboxUnregisterHandler(*handler);
      *handler = 0;
    }
  }
  for (uint32_t slot = 0; slot < kCompetitionSlots; ++slot) {
    uiCompetitionLobbyCursor_s& cursor = self->cursors[slot];
    if (cursor.mover != nullptr) {
      JournalCursor_Delete(cursor.mover);
    }
    cursor.mover = nullptr;
    uiCompetitionLobbySlot_s* record = self->slots[slot];
    // Retail quirk: the textures are freed through a missing slot too; natively only a slot's.
    if (record != nullptr) {
      CompetitionLobby___MeFreeSlotTextures(self, record);
      XuiCompetitionLobbySlot__Destruct(record);
      gl::glMemFree(record);
    }
    self->slots[slot] = nullptr;
  }
  if (self->typeImage != nullptr) {
    assetManCloseData(self->typeImage);
    self->typeImage = nullptr;
  }
  if (self->friends != nullptr) {
    live::liveFriendsListRelease(self->friends);
    self->friends = nullptr;
  }
  if (self->holdMode != 0) {
    live::liveSearchInstEnd();
  }
}
DETIP_NATIVE(sub_825F2898, CompetitionLobby___MeFreeLobby);

// CompetitionLobby::OnDestroy(this): in a multiplayer game the app's scene slots of the garden scene are marked (+12);
// the lobby is freed, its changed slot list destroyed and its lobby inbox handler unregistered; every scene of the app's
// slots (last first) hears message 709; the pad info is released and cleared, the competition forgets its lobby, a
// waiting invite is played back and the search request given back.
void CompetitionLobby__OnDestroy(uiCompetitionLobby_s* self) {
  constexpr uint32_t kMsgLobbyDestroyed = 709;
  if (live::liveSessionInstIsMultiplayerGame(kSessionGroup) != 0) {
    MarkGardenSceneSlots(1);
  }
  CompetitionLobby___MeFreeLobby(self);
  ds::dsList2Destruct(&self->changedSlots);
  if (self->handlerLobby != 0) {
    live::liveMsgsInboxUnregisterHandler(self->handlerLobby);
    // Retail quirk: the original clears the session handler's word here, not the lobby handler's.
    self->handlerSession = 0;
  }
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgLobbyDestroyed);
  for (uint32_t index = app::kAppSceneSlotCount; index-- > 0;) {
    app::appScene_s* appScene = app::appSceneSlotGetScene(app::appSceneGetSlot(index));
    if (appScene != nullptr) {
      scene::sceneObjMsgSendToAllInScene(appScene, &msg);
    }
  }
  pad::padInfoRelease(self->pads.pads);
  self->pads.pads = nullptr;
  self->pads.unknown_00 = 0;
  self->pads.numPads = 0;
  self->pads.pushed = 0;
  self->pads.name[0] = '\0';
  support::supportPinataCompetitionSetLobby(nullptr);
  const int32_t invite = self->pendingInvite;
  if (invite != -1) {
    uiGamePlayBackScene(0, static_cast<uint32_t>(invite));
    self->pendingInvite = -1;
  }
  CompetitionLobby_meReleaseSearch(self);
}
DETIP_NATIVE(sub_825F18B0, CompetitionLobby__OnDestroy);

}  // namespace detip::native::ui
