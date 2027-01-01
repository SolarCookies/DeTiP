// ui_xui_ingame_shop_requirements, native: ShopRequirements (scene 87), the requirements screen of a shop item or a
// challenge: the list of requirements with its cursor, the shop keeper's (or Langston's) head, and the help text.

#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/challenge/challenge_requirement_inst.h"
#include "game/loc/loc_types.h"
#include "game/scene/scene_access.h"
#include "game/scene/scene_pinata.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/support/support_pinata_shop.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_displaybox_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::live {

// liveSessionInstIsHosting(session) (sub_821C2158). (As in cursor_cookiecutter_pending.h.)
uint32_t liveSessionInstIsHosting(uint32_t session);

}  // namespace detip::native::live

namespace detip::native::loc {

// The loc settings' language (0x82BF18D8 +256). Read inline. (As in ui_xui_ingame_competition_pending.h.)
int32_t locGetLanguage();

}  // namespace detip::native::loc

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneId = 87;
constexpr float kCursorDimmed = std::bit_cast<float>(0x3F266666u);  // 0.65, 0x82161190
constexpr uint32_t kMsgPinataUi = 295;
constexpr uint32_t kMsgClose = 660;
constexpr uint32_t kMsgPromotedFromJournal = 672;
constexpr int32_t kChoiceOpen = 80;
constexpr int32_t kChoiceBack = 81;
constexpr int32_t kChoiceClose = 82;
constexpr uint32_t kAbilityOpen = 80;
constexpr int32_t kKindNone = 1;
constexpr int32_t kKindWorld = 2;
constexpr int32_t kKindTutorial = 3;
constexpr uint32_t kManualRequirementKind = 16;

// The shops' names (0x820D3464), the title's loc text ids.
constexpr const char* kShopNames[] = {"GeneralStore", "PostOffice", "Doctor", "Inn", "Builder", "PetShop", "Tinker", "Hunter", "Langston", "MAX_SHOP", "ArcticSubgarden", "DesertSubgarden"};

// The ui game's can do counts the screen keeps: the requirements screen (+188), the other player's (+192) and the
// player's own (+196), and all open (+244).
constexpr uint32_t kCountRequirements = 188;
constexpr uint32_t kCountOtherPlayer = 192;
constexpr uint32_t kCountOwnPlayer = 196;
constexpr uint32_t kCountAll = 244;

// The class statics the selection callback looks up (0x83D21638 and its base 0x83D21634).
uiXuiClassStatics_s gShopRequirementsClass;

// The count at `offset` of the current set and the total, one up.
void CountView(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, offset) += 1;
    *uiGameCanDoGetCount(set, kCountAll) += 1;
  }
}

// The count at `offset` of the current set and the total, one down where above 0.
void UncountView(uint32_t offset) {
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set != 0 && set != 1) {
    return;
  }
  int32_t* count = uiGameCanDoGetCount(set, offset);
  if (*count > 0) {
    *count -= 1;
  }
  int32_t* total = uiGameCanDoGetCount(set, kCountAll);
  if (*total > 0) {
    *total -= 1;
  }
}

// The requirements list found, told of selection changes and kept.
uiXuiReqsList_s* BindReqs(uiShopRequirements_s* self, uiXuiHandle listHandle) {
  uiXuiReqsList_s* reqs = XuiClassPinataReqsList_c__GetObjectFromHandle(listHandle);
  self->reqs = reqs;
  reqs->hyper.selectionChanged = ShopRequirements_meSelectionChangeCallback;
  return reqs;
}

// The head image given the texture of an asset.
void SetHead(uiShopRequirements_s* self, uiXuiHandle icon, const uint8_t* aid) {
  const void* texture = asset::assetManOpen_821D1CD0(aid);
  self->headTexture = texture;
  uiXuiSystemImageElementSetTexture(icon, texture);
}

// ShopRequirements' table (vtbl_ShopRequirements 0x821586D8): the pinata scene's with the screen's init, destroy, tick
// and message handler.
const uiXuiSceneFuncs_s* ShopRequirementsFuncs() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return ShopRequirements__OnInit(SceneAs<uiShopRequirements_s>(scene), static_cast<const uiShopRequirementsInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { ShopRequirements__OnDestroy(SceneAs<uiShopRequirements_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { ShopRequirements__OnTick(SceneAs<uiShopRequirements_s>(scene), seconds); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { ShopRequirements__GameMessageHandler(SceneAs<uiShopRequirements_s>(scene), msg); };
  });
}

// The challenge requirements a world or tutorial screen is opened with.
const challenge::challengeRequirementInst_s* Challenges(const uiShopRequirementsInit_s* init) {
  return static_cast<const challenge::challengeRequirementInst_s*>(init->data.get());
}

// The open tutorial entry of the requirements, null for none.
const challenge::challengeRequirementTutorial_s* OpenTutorial(const challenge::challengeRequirementInst_s* challenges) {
  const ds::dsList2_s& list = challenges->tutorials;
  if (challenges->open == -1 || list.base == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<const challenge::challengeRequirementTutorial_s*>(list.base.get() + static_cast<uint32_t>(list.blockSize) * static_cast<uint32_t>(challenges->open));
}

// The open requirements screen (0x83E9A1EC).
uiShopRequirements_s* g_openRequirements = nullptr;

}  // namespace

uiShopRequirements_s*& ShopRequirementsOpen() {
  return g_openRequirements;
}

// ShopRequirements::CreateInstance(handle, out): a new requirements screen.
int32_t ShopRequirements__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiShopRequirements_s>(object, out, kSceneId, ShopRequirementsFuncs(), [](uiShopRequirements_s* screen) {
    screen->cursorElement = 0;
  });
}
DETIP_NATIVE(sub_82632D00, ShopRequirements__CreateInstance);

// ShopRequirements::OnInit(this, initData): the children found, the help text of the other alignment hidden, a dimmed
// hidden cursor made; for a challenge Langston's head and the challenge's requirements (1 none, 2 a world challenge, 3 a
// tutorial), for a shop its keeper's head and the shop's requirements; the open ability taken away and the screen
// counted in the player's views. Returns 1.
uint32_t ShopRequirements__OnInit(uiShopRequirements_s* self, const uiShopRequirementsInit_s* init) {
  uiXuiHandle help = 0;
  uiXuiHandle title = 0;
  uiXuiHandle otherHelp = 0;
  uiXuiHandle icon = 0;
  uiXuiHandle listReqs = 0;
  uint8_t headAid[8] = {};
  ShopRequirementsOpen() = self;
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_Cursor", &self->cursorElement);
  uiXuiElementGetChildById(self->scene.scene.handle, u"icon", &icon);
  uiXuiElementGetChildById(self->scene.scene.handle, u"controlTitle", &title);
  uiXuiElementGetChildById(self->scene.scene.handle, u"listReqs", &listReqs);
  const int32_t language = loc::locGetLanguage();
  const char16_t* otherId;
  if (language >= 8 && language <= 11) {
    uiXuiElementGetChildById(self->scene.scene.handle, u"challengeHelpTextLeftAligned", &help);
    otherId = u"challengeHelpText";
  } else {
    uiXuiElementGetChildById(self->scene.scene.handle, u"challengeHelpText", &help);
    otherId = u"challengeHelpTextLeftAligned";
  }
  uiXuiElementGetChildById(self->scene.scene.handle, otherId, &otherHelp);
  XuiElementSetShow(otherHelp, 0);
  JournalCursor_s* cursor = JournalCursor_New();
  if (cursor != nullptr) {
    cursor = JournalCursor__JournalCursor(cursor, self->cursorElement, nullptr);
  }
  self->cursor = cursor;
  // Retail quirk: without a cursor the lit word and opacity are written through a null pointer; natively they are not.
  if (cursor != nullptr) {
    JournalCursorSetLitAndOpacity(cursor, 0, kCursorDimmed);
  }
  XuiElementSetShow(self->cursorElement, 0);
  if (init->challenge != 0) {
    game::gameAssetRefGetAid("langstonHead", headAid);
    SetHead(self, icon, headAid);
    BindReqs(self, listReqs);
    uint8_t iconAid[8] = {};
    game::gameAssetRefGetAid("floaticon_maxcandiosity", iconAid);
    const int32_t kind = init->kind;
    if (kind == kKindNone) {
      XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &title, "NoChallenge");
      if (live::liveSessionInstIsHosting(0) != 0) {
        XuiClass_Scene_Pinata__SetElementLocText(&self->scene, &help, init->finishedAll != 0 ? "FinishedAllChallenges" : "ChallengeHelpText");
      } else {
        XuiClass_Scene_Pinata__SetElementLocText(&self->scene, &help, "ClientChallengeHelpText");
      }
    } else if (kind == kKindWorld || kind == kKindTutorial) {
      const requirements::reqAnimal_Structure_s* reqs = nullptr;
      const uint8_t* heading = nullptr;
      if (kind == kKindTutorial) {
        XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &title, "Tutorial");
        XuiElementSetShow(help, 0);
        const challenge::challengeRequirementTutorial_s* const tutorial = OpenTutorial(Challenges(init));
        if (tutorial != nullptr) {
          heading = tutorial->aid10;
          reqs = static_cast<const requirements::reqAnimal_Structure_s*>(tutorial->asset.get());
        }
      } else {
        XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &title, "World");
        XuiElementSetShow(help, 0);
        const challenge::challengeRequirementCountry_s& country = Challenges(init)->countries[init->index];
        if (country.inUse != 0) {
          heading = country.openAid;
          reqs = static_cast<const requirements::reqAnimal_Structure_s*>(country.openAsset.get());
        }
      }
      XuiClassPinataReqsList_c__ParseOpenReqs(self->reqs, reqs, heading, u"NEW_comp_reqs_entry");
      uint8_t locText[8] = {};
      game::gameAssetRefGetAid("challengeMiscLoctext", locText);
      const char16_t* text = uiLocTextGetTextById(locText, "text", "maxCandiosity");
      XuiClassPinataReqsList_c__AddManualRequirement(self->reqs, kManualRequirementKind, text, iconAid);
    }
  } else {
    support::supportPinataShopGetShopKeeperIconAid(init->shop, headAid);
    SetHead(self, icon, headAid);
    XuiClass_Scene_Pinata__SetElementLocTextControl(&self->scene, &title, kShopNames[init->shop]);
    XuiElementSetShow(help, 0);
    BindReqs(self, listReqs);
    XuiClassPinataReqsList_c__ParseShopReqs(self->reqs, init->shop);
  }
  self->cursorHidden = 1;
  XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityOpen, 0);
  CountView(kCountRequirements);
  const uint32_t player = self->scene.scene.user;
  uint32_t offset = kCountOwnPlayer;
  if (player != 255 && uiSystemInstGetUserIndex() != player) {
    self->scene.localPlayer = 1;
    offset = kCountOtherPlayer;
  }
  CountView(offset);
  return 1;
}
DETIP_NATIVE(sub_82632D78, ShopRequirements__OnInit);

// ShopRequirements::OnDestroy(this): the cursor deleted, no screen open, the head's texture closed, and the screen
// uncounted.
void ShopRequirements__OnDestroy(uiShopRequirements_s* self) {
  JournalCursor_Delete(self->cursor);
  self->cursor = nullptr;
  ShopRequirementsOpen() = nullptr;
  asset::assetManCloseUnitX(asset::meFindUnitByData(self->headTexture));
  self->headTexture = nullptr;
  UncountView(kCountRequirements);
  UncountView(self->scene.localPlayer != 0 ? kCountOtherPlayer : kCountOwnPlayer);
}
DETIP_NATIVE(sub_82633230, ShopRequirements__OnDestroy);

// ShopRequirements::OnTick(this, seconds): the cursor ticks; the other player's screen closes at once (the table's
// +0x88) once the scene is up and that player has no cursor.
void ShopRequirements__OnTick(uiShopRequirements_s* self, float seconds) {
  JournalCursor__Tick(self->cursor, seconds);
  if (self->scene.localPlayer == 0 || self->scene.scene.state != 0) {
    return;
  }
  const app::appScene_s* scene = self->scene.scene.system->scene;
  if (scene != nullptr) {
    // The original adds 2280 to the pinata workspace's address and tests the sum; natively a scene without a pinata
    // workspace has no cursors.
    scene::scenePinata_s* pinata = app::appSceneGetPinata(scene);
    if (pinata != nullptr && scene::scenePinataGetUiGameCursor(pinata, 1) != nullptr) {
      return;
    }
  }
  self->scene.scene.vtable->closeImmediately(&self->scene.scene, 0);
}
DETIP_NATIVE(sub_82633348, ShopRequirements__OnTick);

// ShopRequirements::GameMessageHandler(this, msg): 672 hands the journal's promotion on, 660 closes the screen when its
// +4 is 0 (else refuses, +12 cleared); a ui choice (295, +4 the choice record, its id first; +12 handled): 80 opens the
// journal page of the selected requirement, 81 goes back to the scene it came from (or closes), 82 closes. Then the
// scene's own handling. Each message is read through its sender's layout (supportPinataMsgProposeAlertsBarSwitch_s,
// supportPinataMsgAction_s): a common "+4 data, +12 handled" view of them is not one layout in 64 bit mode.
void ShopRequirements__GameMessageHandler(uiShopRequirements_s* self, obj::objMsg_s* msg) {
  const uint32_t id = msg->id;
  if (id == kMsgPromotedFromJournal) {
    XuiClass_Scene_Pinata___MeHandleAppScenePromotedFromJournal(&self->scene, msg);
  } else if (id == kMsgClose) {
    auto* close = reinterpret_cast<support::supportPinataMsgProposeAlertsBarSwitch_s*>(msg);
    if (close->a != 0) {
      close->accepted = 0;
    } else {
      XuiClass_Scene__Close(&self->scene.scene);
    }
  } else if (id == kMsgPinataUi) {
    auto* action = reinterpret_cast<support::supportPinataMsgAction_s*>(msg);
    if (action->action != nullptr) {
      const int32_t choice = static_cast<int32_t>(action->action->action);
      if (choice == kChoiceOpen) {
        // The original passes a second word, which XuiContainerGetCurSel does not take.
        const int32_t selected = XuiContainerGetCurSel(self->reqs->hyper.list.handle);
        ds::dsList_s* items = self->reqs->hyper.list.items;
        const auto* item = reinterpret_cast<const uiXuiListItem_s*>(items->base.get() + static_cast<uint32_t>(items->blockSize) * static_cast<uint32_t>(selected));
        uiXuiHyperListUnit_s* unit = uiXuiListItemGetHyperUnit(item);
        if (unit != nullptr) {
          uiXuiScene_s& scene = self->scene.scene;
          if (scene.focusGiven != 0) {
            XuiFocusManager___MeRemoveHandle(scene.system->focusManager, scene.id);
            scene.focusGiven = 0;
          }
          uiSystemPinataOpenJournalPageForHyperListUnit(unit, scene.id, 1);
        }
      } else if (choice == kChoiceBack || choice == kChoiceClose) {
        const uint32_t from = self->scene.scene.childScene;
        if (choice == kChoiceBack && from != 0xFFFFFFFFu && from != 0xEEEEEEEEu && (from & 0xFFFF0000u) < 0x00960000u) {
          // The original passes a third word, which the native NavigateBackToScene does not take.
          XuiClass_Scene__NavigateBackToScene(&self->scene.scene, from);
        } else {
          XuiClass_Scene__Close(&self->scene.scene);
        }
        action->answer = 1;
      }
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_826333D8, ShopRequirements__GameMessageHandler);

// ShopRequirements::SetCursorStuff(this, item, unit, position, width, height, rotation): the cursor sent to the selected
// link's element (shown there when it was waiting); the open ability follows whether the link can be opened (it shows
// and has a kind), unless the screen is the other player's.
void ShopRequirements__SetCursorStuff(uiShopRequirements_s* self, [[maybe_unused]] uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  const uint32_t canOpen = (link.shown != 0 && link.kind != 0) ? 1u : 0u;
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    // The link's data word (+4) goes where the cursor takes its target's element.
    JournalCursor__SetWanted(cursor, 0, static_cast<uint32_t>(link.data), position, width, height, rotation, 1.0f, canOpen, static_cast<uint32_t>(self->cursorHidden), 1);
    if (self->cursorHidden != 0) {
      XuiElementSetShow(self->cursorElement, 1);
      self->cursorHidden = 0;
    }
  }
  if (self->scene.localPlayer == 0) {
    XuiClass_Scene_Pinata__ModifyAbility(&self->scene, kAbilityOpen, canOpen);
  }
}
DETIP_NATIVE(sub_82633568, ShopRequirements__SetCursorStuff);

// ShopRequirements::meSelectionChangeCallback(element, item, unit, position, width, height, rotation): the requirements
// screen above the list moves its cursor (the class looked up on the first call).
void ShopRequirements_meSelectionChangeCallback(uiXuiHandle element, uiXuiListItem_s* item, uiXuiHyperListUnit_s* unit, const ml::mlVec2* position, float width, float height, float rotation) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(element, &parent);
  auto* screen = static_cast<uiShopRequirements_s*>(ObjectOfClass(parent, gShopRequirementsClass, u"ShopRequirements", u"XuiScene"));
  ShopRequirements__SetCursorStuff(screen, item, unit, position, width, height, rotation);
}
DETIP_NATIVE(sub_82633650, ShopRequirements_meSelectionChangeCallback);

}  // namespace detip::native::ui
