// ui_xui_ingame_crate_sendmenu, native: the crate's send menu (scene 78: pick a friend to send the crate to, or type a
// message for it) and the crate's display box (scene 79), a shop display box showing what the crate holds.

#include <cstdint>

#include "core/native.h"
#include "game/app/app.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/player/player.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_crate/ui_xui_ingame_crate_sendmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_pending.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kDisplayBoxSceneId = 79;
constexpr uint32_t kSendMenuSceneId = 78;
constexpr uint32_t kCountDisplayBoxes = 64;   // the ui game's count of crate display boxes
constexpr uint32_t kCountSendMenus = 68;      // and of send menus
constexpr uint32_t kCountBlocking = 220;      // a state that keeps send menus shut
constexpr uint32_t kCountAll = 244;
constexpr uint32_t kAbilityAccept = 80;
constexpr uint32_t kAbilityTypeMessage = 139;
constexpr uint32_t kAbilityKeyboard = 194;
constexpr uint32_t kStatCanSend = 9052;
constexpr uint32_t kMsgAvatarGone = 160;
constexpr uint32_t kMsgPinataUi = 295;
constexpr uint32_t kMsgClose = 660;
constexpr uint32_t kNoAction = 220;
constexpr uint32_t kCrateSendFlags = 7;
constexpr uint32_t kCharacterCrate = 1831;
constexpr uint32_t kLineCrateSent = 45;
constexpr uint32_t kFriendsAndUser = 61;  // the friends list's properties: the user and their accepted friends, checked
constexpr uint32_t kUserAlone = 64;       // and the user alone (NoList)
constexpr uint32_t kGuideBladeKeyboard = 2;
constexpr uint32_t kTitleChars = 2048;

// The class statics the ensure looks up (0x83D1F898 and its base 0x83D1F894).
uiXuiClassStatics_s gGamertagListClass;

// The messages the send menu handles: 160 an avatar gone (+4 the avatar), 660 a close (+4 refused, +12 cleared to
// refuse; supportPinataMsgProposeAlertsBarSwitch_s) and 295 a ui choice (+4 the choice record, its id first; +12
// handled; supportPinataMsgAction_s). Each is read through its own sender's layout: in the 64 bit layout the guest's
// common "+4 data, +12 handled" view puts the handled word past the end of the 16 byte 660 message, and writing it
// there cleared a word of the sender's stack frame (found by --pointer-debug: a node pointer IngameAlertsBar kept in a
// saved register came back with its low half 0).
struct CrateAvatarMsg_s {
  obj::objMsg_s head;
  Ptr<const avatar::avatarInst_s> avatar;  // +4
};

// A scene opened or gone: its own count and the shared one of the current set raised or lowered (g1::RaiseOpenCounts
// and LowerOpenCounts).
void RaiseOpenCounts(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  *uiGameCanDoGetCount(set, offset) += 1;
  *uiGameCanDoGetCount(set, kCountAll) += 1;
}

void LowerOpenCounts(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  for (const uint32_t each : {offset, kCountAll}) {
    int32_t* count = uiGameCanDoGetCount(set, each);
    if (*count > 0) {
      *count -= 1;
    }
  }
}

// CrateDisplayBox's table (0x82152888): the shop display box's with the crate box's init and destroy, whether a send
// menu may open in the +0x9C slot and the item's texture (+0xA0).
const uiCrateDisplayBoxFuncs_s* CrateDisplayBoxFuncs() {
  return ClassTable<uiCrateDisplayBoxFuncs_s>([](uiCrateDisplayBoxFuncs_s& table) {
    table.box = *ShopDisplayBoxGetFuncs();
    table.box.scene.onInit = +[](uiXuiScene_s* scene, void* init) { return CrateDisplayBox__OnInit(SceneAs<uiCrateDisplayBox_s>(scene), init); };
    table.box.scene.onDestroy = +[](uiXuiScene_s* scene) { CrateDisplayBox__OnDestroy(SceneAs<uiCrateDisplayBox_s>(scene)); };
    table.box.wanted = +[](uiShopDisplayBox_s*) { return CrateSendMenu__MeCanOpen(); };
    table.setItemTexture = CrateDisplayBox__SetItemTexture;
  });
}

// CrateSendMenu's table (vtbl_CrateSendMenu 0x82152988): the pinata scene's with the menu's init, destroy, tick and
// message handler.
const uiXuiSceneFuncs_s* CrateSendMenuFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CrateSendMenu__OnInit(SceneAs<uiCrateSendMenu_s>(scene), static_cast<const uiCrateSendMenuInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CrateSendMenu__OnDestroy(SceneAs<uiCrateSendMenu_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float) { CrateSendMenu__OnTick(SceneAs<uiCrateSendMenu_s>(scene)); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CrateSendMenu__GameMessageHandler(SceneAs<uiCrateSendMenu_s>(scene), msg); };
  });
}

// The send callback told of nothing picked (a zero xuid and no names), when there is one.
void TellNothingPicked(const uiCrateSendMenu_s* self) {
  if (self->send != nullptr) {
    self->send(self->context, 0, nullptr, nullptr, 0);
  }
}

}  // namespace

// CrateDisplayBox::CreateInstance(handle, out): a new crate display box, its fields cleared.
int32_t CrateDisplayBox__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCrateDisplayBox_s>(object, out, kDisplayBoxSceneId, &CrateDisplayBoxFuncs()->box.scene, [](uiCrateDisplayBox_s* crate) {
    uiShopDisplayBox_s& box = crate->box;
    box.unknown_1D8 = 0;
    box.amountText = 0;
    box.costText = 0;
    box.nameText = 0;
    box.iconItem = 0;
    box.groupItem = 0;
    box.groupBackground = 0;
    box.groupSpeech = 0;
    box.iconAssistant = 0;
  });
}
DETIP_NATIVE(sub_825FF120, CrateDisplayBox__CreateInstance);

// CrateDisplayBox::OnInit(this, initData): the display box set up, the question mark's aid looked up, and the box
// counted open. Returns 1.
uint32_t CrateDisplayBox__OnInit(uiCrateDisplayBox_s* self, void* init) {
  ShopDisplayBox__OnInit(&self->box, init);
  game::gameAssetRefGetAid("questionmark", self->questionMark);
  RaiseOpenCounts(kCountDisplayBoxes);
  return 1;
}
DETIP_NATIVE(sub_825FF1B8, CrateDisplayBox__OnInit);

// CrateDisplayBox::OnDestroy(this): the box counted gone, then the display box's own destroy.
void CrateDisplayBox__OnDestroy(uiCrateDisplayBox_s* self) {
  LowerOpenCounts(kCountDisplayBoxes);
  ShopDisplayBox__OnDestroy(&self->box);
}
DETIP_NATIVE(sub_825FF240, CrateDisplayBox__OnDestroy);

// CrateDisplayBox::SetItemTexture(this, aid) (name proposed): the item's texture shown, the question mark without one.
uint32_t CrateDisplayBox__SetItemTexture(uiCrateDisplayBox_s* self, const uint8_t* aid) {
  return support::supportPinataXuiImageSetAsset(&self->box, aid != nullptr ? aid : self->questionMark);
}
DETIP_NATIVE(sub_825FF298, CrateDisplayBox__SetItemTexture);

// CrateSendMenu::_MeCanOpen() (name proposed): 1 while the current set counts neither a send menu (+68) nor the state
// at +220.
uint32_t CrateSendMenu__MeCanOpen() {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (*uiGameCanDoGetCount(set, kCountBlocking) != 0) {
    return 0;
  }
  return *uiGameCanDoGetCount(set, kCountSendMenus) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825FF2B0, CrateSendMenu__MeCanOpen);

// XuiClassPinataGamertagList::_MeEnsureXuiClassPinataGamertagList(handle): the gamer tag list of a handle, the class
// looked up on the first call.
uiXuiBlockList_s* XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList(uiXuiHandle handle) {
  return static_cast<uiXuiBlockList_s*>(ObjectOfClass(handle, gGamertagListClass, u"XuiClassPinataGamertagList", u"XuiList"));
}
DETIP_NATIVE(sub_825FF2F0, XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList);

// CrateSendMenu::CreateInstance(handle, out): a new send menu.
int32_t CrateSendMenu__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCrateSendMenu_s>(object, out, kSendMenuSceneId, CrateSendMenuFuncs(), [](uiCrateSendMenu_s* menu) {
    menu->noFriendsLabel = 0;
    menu->crate = nullptr;
    menu->send = nullptr;
    menu->context = nullptr;
  });
}
DETIP_NATIVE(sub_825FF368, CrateSendMenu__CreateInstance);

// CrateSendMenu::OnInit(this, initData): the gamer tag list found, the crate, the send callback and its context and the
// friends filter kept, no message yet, the keyboard ability as the init data says, the friends loading and accepting
// forbidden, the "no friends" label set and hidden, and the menu counted open. Returns 1.
uint32_t CrateSendMenu__OnInit(uiCrateSendMenu_s* self, const uiCrateSendMenuInit_s* init) {
  uiXuiHandle list = 0;
  uiXuiElementGetChildById(self->scene.scene.handle, u"gamertagList", &list);
  self->mode = 0;
  self->friends = nullptr;
  self->crate = init->crate;
  self->alert = 0xFFFFFFFFu;
  self->gamertag = nullptr;
  self->gamertagList = XuiClassPinataGamertagList___MeEnsureXuiClassPinataGamertagList(list);
  self->send = init->send;
  self->context = init->context;
  self->userOnly = init->userOnly;
  self->message[0] = 0;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityTypeMessage, init->keyboard);
  CrateSendMenu__SetMode(self, kCrateSendMenuLoading);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
  uiXuiElementGetChildById(self->scene.scene.handle, u"noFriendsLabel", &self->noFriendsLabel);
  XuiClass_Scene_Pinata__GetTextForElement(&self->scene, uiTextBuffer(), kUiTextBufferSize, &self->noFriendsLabel, nullptr);
  uiSetText(self->noFriendsLabel, uiTextBuffer());
  XuiElementSetShow(self->noFriendsLabel, 0);
  RaiseOpenCounts(kCountSendMenus);
  return 1;
}
DETIP_NATIVE(sub_825FF3F0, CrateSendMenu__OnInit);

// CrateSendMenu::OnDestroy(this): the friends list released and the menu counted gone.
void CrateSendMenu__OnDestroy(uiCrateSendMenu_s* self) {
  live::liveFriendsList_s* friends = self->friends;
  if (friends != nullptr) {
    live::liveFriendsListRelease(friends);
    self->friends = nullptr;
  }
  LowerOpenCounts(kCountSendMenus);
}
DETIP_NATIVE(sub_825FF530, CrateSendMenu__OnDestroy);

// CrateSendMenu::OnTick(this): the friends list loads, then the picking starts; once the confirmation alert has been seen
// and the player can send, the crate goes to the picked friend (directly, or through the host on a client) and the menu
// closes; a message typed in the guide brings the picking back.
void CrateSendMenu__OnTick(uiCrateSendMenu_s* self) {
  const uint32_t mode = self->mode;
  if (mode == kCrateSendMenuLoading) {
    if (live::liveFriendsListTick(self->friends) != 0) {
      CrateSendMenu__SetMode(self, kCrateSendMenuPicking);
    }
    return;
  }
  if (mode == kCrateSendMenuTyping) {
    if ((app::appMainGuideGetActiveBlades() & kGuideBladeKeyboard) == 0) {
      CrateSendMenu__SetMode(self, kCrateSendMenuPicking);
    }
    return;
  }
  if (mode != kCrateSendMenuPicking) {
    return;
  }
  const uint32_t alert = self->alert;
  if (static_cast<int32_t>(alert) == -1 || uiGameAlertCheckViewed(alert) == 0) {
    return;
  }
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanSend, player::playerInstGetCurrentPlayer()) != 0) {
    avatar::avatarInst_s* crate = self->crate;
    if (crate != nullptr) {
      const uint32_t client = live::liveSessionInstIsClient(0);
      const uiXuiGamertagListEntry_s* gamertag = self->gamertag;
      const uint64_t xuid = gamertag->xuid;
      if (client == 0) {
        entity::entityAvatarPinataCrateInstSend(crate, xuid, gamertag->gamertag, kCrateSendFlags);
      } else {
        entity::entityAvatarPinataCrateNetSyncRequestSendTo(crate, xuid, gamertag->gamertag);
        support::supportPinataMsg_Send_CrateSent(self->crate);
      }
    }
    CrateSendMenu__SetMode(self, kCrateSendMenuSent);
    XuiClass_Scene__Close(&self->scene.scene);
  }
  self->gamertag = nullptr;
  self->alert = 0xFFFFFFFFu;
}
DETIP_NATIVE(sub_825FF5C8, CrateSendMenu__OnTick);

// CrateSendMenu::GameMessageHandler(this, msg): 160 for the crate closes the menu; 660 (unless refused, or while the
// scene moves) closes it; 295 accepts a friend (the confirmation alert raised and the send callback told), goes back (82,
// 84), shows a gamer card (88) or opens the keyboard (139). Then the scene's handling.
void CrateSendMenu__GameMessageHandler(uiCrateSendMenu_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgAvatarGone) {
    if (self->crate.get() == reinterpret_cast<const CrateAvatarMsg_s*>(msg)->avatar.get()) {
      self->crate = nullptr;
      XuiClass_Scene__Close(&self->scene.scene);
    }
  } else if (id == kMsgClose) {
    auto* close = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (close->a != 0 || self->scene.scene.state != 0) {
      close->accepted = 0;
    } else {
      XuiClass_Scene__Close(&self->scene.scene);
    }
  } else if (id == kMsgPinataUi) {
    auto* choice = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    const uint32_t ability = choice->action != nullptr ? choice->action->action : kNoAction;
    switch (ability - 80u) {
      case 0: {
        self->gamertag = XuiClassPinataGamertagList__GetSelectedGamertag(self->gamertagList);
        if (self->crate != nullptr) {
          uiLocTextArgList_s* args = uiLocTextArgListInit();
          char16_t* text = uiTextBuffer();
          gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%s", self->gamertag->gamertag);
          const int32_t length = libcmt::lstrlenW(text);
          uiLocTextArgListAddTextArg(args, text, static_cast<uint32_t>(length) + 1);
          self->alert = game::gameEventSendCharacterFromTableEx(kCharacterCrate, kLineCrateSent, 0xFFFFFFFFu, 0, self->scene.scene.owner, 0, 0, 0, args, 0, 0, 0, 1, 0xFFFFFFFFu, 0, self->scene.scene.user);
          uiLocTextArgListRelease(args);
        }
        if (self->send != nullptr) {
          const uiXuiGamertagListEntry_s* gamertag = self->gamertag;
          const uint32_t sent = self->send(self->context, gamertag->xuid, gamertag->gamertag, self->message, gamertag->isUser);
          if (sent != 0) {
            XuiClass_Scene__Close(&self->scene.scene);
          } else {
            self->scene.scene.vtable->hide(&self->scene.scene);
          }
        }
        choice->answer = 1;
        break;
      }
      case 2:
        TellNothingPicked(self);
        XuiClass_Scene__Close(&self->scene.scene);
        choice->answer = 1;
        break;
      case 4: {
        TellNothingPicked(self);
        const uint32_t from = self->scene.scene.childScene;
        if (static_cast<int32_t>(from) != -1 && from != 0xEEEEEEEEu && (from & 0xFFFF0000u) < 0x960000u) {
          // The original passes a third word, which the native NavigateBackToScene does not take.
          XuiClass_Scene__NavigateBackToScene(&self->scene.scene, from);
        } else {
          XuiClass_Scene__Close(&self->scene.scene);
        }
        choice->answer = 1;
        break;
      }
      case 8: {
        const uiXuiGamertagListEntry_s* gamertag = XuiClassPinataGamertagList__GetSelectedGamertag(self->gamertagList);
        platform::online::ShowGamerCardUI(uiSystemInstGetUserIndex(), gamertag->xuid);
        break;
      }
      case 59:
        CrateSendMenu__SetMode(self, kCrateSendMenuTyping);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825FF718, CrateSendMenu__GameMessageHandler);

// CrateSendMenu::SetMode(this, mode): the old mode left (the "no friends" label hidden and accepting forbidden after
// picking; the typed message cleaned and the keyboard allowed after typing), then the new one entered: loading makes the
// friends list, picking fills the gamer tag list (accepting and the focus only with friends, the label without), typing
// opens the guide's keyboard with the crate's title and description.
void CrateSendMenu__SetMode(uiCrateSendMenu_s* self, uint32_t mode) {
  const uint32_t old = self->mode;
  if (old == mode) {
    return;
  }
  if (old == kCrateSendMenuPicking) {
    XuiElementSetShow(self->noFriendsLabel, 0);
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, 0);
  } else if (old == kCrateSendMenuTyping) {
    gl::glStringUnicodeReplaceFunnyBracketsWithSpaces(self->message, kCrateMessageChars);
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityKeyboard, 1);
  }
  self->mode = mode;
  if (mode == kCrateSendMenuLoading) {
    live::liveFriendsList_s* friends = nullptr;
    live::liveFriendsListInit(&friends, uiSystemInstGetUserIndex(), self->userOnly != 0 ? kUserAlone : kFriendsAndUser);
    self->friends = friends;
    return;
  }
  if (mode == kCrateSendMenuPicking) {
    const uint32_t hasFriends = live::liveFriendsListGetCount(self->friends) != 0 ? 1u : 0u;
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityAccept, hasFriends);
    XuiClassPinataGamertagList__PopulateList(self->gamertagList, self->friends);
    if (hasFriends != 0) {
      uiXuiElementSetFocus(self->gamertagList->list.handle, self->scene.scene.user);
      XuiContainerSetCurSel(self->gamertagList->list.handle, 0);
    }
    XuiElementSetShow(self->noFriendsLabel, hasFriends == 0 ? 1u : 0u);
    return;
  }
  if (mode != kCrateSendMenuTyping) {
    return;
  }
  uint8_t aid[8] = {};
  char16_t title[kTitleChars];
  char16_t description[kTitleChars];
  game::gameAssetRefGetAid("crateGameLoctextRef", aid);
  const char16_t* titleText = uiLocTextGetTextById(aid, "crate", "guide_title");
  gl::glStringUnicodePrintf(title, kTitleChars, u"%s", titleText);
  game::gameAssetRefGetAid("crateGameLoctextRef", aid);
  const char16_t* descriptionText = uiLocTextGetTextById(aid, "crate", "guide_description");
  gl::glStringUnicodePrintf(description, kTitleChars, u"%s", descriptionText);
  app::appMainGuideRunKeyboard(0xFFFFFFFFu, 0, self->message, title, description, self->message, kCrateMessageChars, nullptr, nullptr, 1);
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityKeyboard, 0);
}
DETIP_NATIVE(sub_825FFB30, CrateSendMenu__SetMode);

}  // namespace detip::native::ui
