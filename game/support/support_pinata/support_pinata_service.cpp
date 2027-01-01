// support_pinata_service, native: who uses each shop service: the player of the local box, a service taken and given
// up, the tutorial's counts while a local player shops, and leaving a shop or being sent out of one.

#include <algorithm>
#include <cstdint>

#include "core/native.h"
#include "game/app/app_trap_areas.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_hunter_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_slotmachine_types.h"
#include "game/obj/obj.h"
#include "game/scene/scene_obj.h"
#include "game/support/support_pinata_service_pending.h"
#include "game/support/support_pinata_shop_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_subgarden_border.h"

namespace detip::native::support {

using namespace pinata_shop;

namespace {

// The signposts that lead into the trap gardens of services 10 and 11, and out of a sub garden.
constexpr uint32_t kSignpostTrapFirst = 0;
constexpr uint32_t kSignpostTrapLast = 1;
constexpr uint32_t kSignpostPostOffice = 2;

// The abilities a trap garden's signpost and the post office's token are told about.
constexpr uint32_t kAbilityInShop = 173;
constexpr uint32_t kAbilityPostOffice = 194;

// The trap gardens' scene ids: service 10's, then service 11's.
constexpr uint32_t kSceneIdTrapFirst = 33;

constexpr uint32_t kMsgStarMenuRefresh = 665;
constexpr uint32_t kMsgSummonDragon = 682;

// The user data of a hunt that summons the dragon, and the hunter's user byte for nobody.
constexpr uint32_t kHunterUserDragon = 2;
constexpr uint8_t kKeyNobodyByte = 0xFE;

// The tutorial's can do set the counts move in while a sub garden is shown.
constexpr int32_t kCanDoSetSubGarden = 1;

// The message the star menu is refreshed with: whether the host asks it (+4).
struct StarMenuRefreshMsg_s {
  obj::objMsg_s head;
  uint32_t fromHost;
};

// The trap scene id of trap service 10 or 11, a mod's trap area when that is the one open.
uint32_t TrapSceneId(uint32_t service) {
  return static_cast<uint32_t>(app::OpenTrapArea(service != kServiceTrapFirst ? kSceneIdTrapFirst + 1 : kSceneIdTrapFirst));
}

// The tutorial's can do set whose counts a scene moves: the main garden's always, a sub garden's only while that set is
// current. -1 when the counts stay.
int32_t TutorialSet(app::appScene_s* scene) {
  const int32_t sub = supportSceneIsThisASubGardenScene(scene);
  if (sub != 0 && ui::uiGameCanDoSetCurrent() != kCanDoSetSubGarden) {
    return -1;
  }
  return sub;
}

// The star menu refreshed through the ui system's message handler.
void RefreshStarMenu(uint32_t fromHost) {
  StarMenuRefreshMsg_s msg{};
  obj::objMsgInit(&msg.head, kMsgStarMenuRefresh);
  msg.fromHost = fromHost;
  ui::uiSystemMessageHandler(&msg);
}

}  // namespace

// supportPinataService_meGetLocalSlot(): the trap service (10 or 11) the local user uses, 12 when none.
uint32_t supportPinataService_meGetLocalSlot() {
  const int32_t key = static_cast<int8_t>(LocalSessionKey());
  for (uint32_t service = kServiceTrapFirst; service < kServiceCount; ++service) {
    if (SlotKey(service) == key) {
      return service;
    }
  }
  return kServiceCount;
}
DETIP_NATIVE(sub_82595CC8, supportPinataService_meGetLocalSlot);

// supportPinataService_meFindShop(key): the shop a session key uses, 12 when none.
uint32_t supportPinataService_meFindShop(uint32_t key) {
  return ShopOfKey(static_cast<int8_t>(key));
}
DETIP_NATIVE(sub_82596058, supportPinataService_meFindShop);

// supportPinataService_meLeaveTutorialCount(service): a local player leaves a shop: the tutorial's counts of the active
// scene's set drop, never under zero.
void supportPinataService_meLeaveTutorialCount(uint32_t service) {
  if (static_cast<int32_t>(service) >= static_cast<int32_t>(kShopCount)) {
    return;
  }
  const uint8_t keyByte = Workspace()->slotKeys[service];
  const int32_t key = static_cast<int8_t>(keyByte);
  if (key == kServiceKeyNobody || key == kServiceKeyAi || !IsUserLocal(keyByte)) {
    return;
  }
  app::appScene_s* const scene = ActiveScene();
  if (scene == nullptr) {
    return;
  }
  const int32_t set = TutorialSet(scene);
  if (set < 0) {
    return;
  }
  int32_t& inShop = ui::uiGameCanDoSetShopCount(static_cast<uint32_t>(set));
  if (inShop > 0) {
    --inShop;
  }
  int32_t& inShopToo = ui::uiGameCanDoSetShopCountToo(static_cast<uint32_t>(set));
  if (inShopToo > 0) {
    --inShopToo;
  }
}
DETIP_NATIVE(sub_82595F60, supportPinataService_meLeaveTutorialCount);

// supportPinataService_meSetSlotKey(service, key): the service's user set; a trap garden's signpost is told whether
// anybody is in it (its in shop ability).
void supportPinataService_meSetSlotKey(uint32_t service, uint32_t key) {
  Workspace()->slotKeys[service] = static_cast<uint8_t>(key);
  avatar::avatarInst_s* signpost = nullptr;
  if (static_cast<int32_t>(service) == static_cast<int32_t>(kServiceTrapFirst)) {
    signpost = entity::entityAvatarPinataSignpostGetSlot(kSignpostTrapFirst);
  } else if (static_cast<int32_t>(service) == static_cast<int32_t>(kServiceTrapLast)) {
    signpost = entity::entityAvatarPinataSignpostGetSlot(kSignpostTrapLast);
  } else {
    return;
  }
  if (signpost == nullptr) {
    return;
  }
  const uint32_t nobody = static_cast<int8_t>(key) <= kServiceKeyNobody ? 1u : 0u;
  supportPinataMsg_Send_AbilityModify(signpost, kAbilityInShop, nobody);
}
DETIP_NATIVE(sub_82596148, supportPinataService_meSetSlotKey);

// supportPinataServiceSetServiceInUse(fromShop, service, key): the service's user changes to key. A local player's
// arrival counts for the tutorial; the host sends the list, refreshes the star menu and empties a shop's list, and a
// trap garden a player takes from the shop stops its traps' automatic ticks (the traps the garden left there).
void supportPinataServiceSetServiceInUse(uint32_t fromShop, uint32_t service, uint32_t key) {
  const int32_t newKey = static_cast<int8_t>(key);
  if (newKey == SlotKey(service)) {
    return;
  }
  supportPinataService_meLeaveTutorialCount(service);
  supportPinataService_meSetSlotKey(service, key);
  if (newKey >= -1 && newKey < 4 && IsUserLocal(key) && static_cast<int32_t>(service) < static_cast<int32_t>(kShopCount)) {
    // Retail quirk: the active slot's scene goes to the sub garden test unchecked.
    const int32_t set = TutorialSet(ActiveScene());
    if (set >= 0) {
      int32_t& inShop = ui::uiGameCanDoSetShopCount(static_cast<uint32_t>(set));
      ++inShop;
      int32_t& inShopToo = ui::uiGameCanDoSetShopCountToo(static_cast<uint32_t>(set));
      ++inShopToo;
    }
  }
  if (!IsHosting() || service == kServicePostOffice) {
    return;
  }
  supportPinataServiceNetSyncSendListUpdate(service);
  if (static_cast<int32_t>(service) < static_cast<int32_t>(kShopCount)) {
    RefreshStarMenu(1);
    ResetServiceList(service);
    return;
  }
  if (static_cast<int32_t>(service) >= static_cast<int32_t>(kServiceCount) || fromShop == 0 || newKey <= 0 || newKey >= 4) {
    return;
  }
  const int32_t scene = static_cast<int32_t>(TrapSceneId(service));
  ds::dsList2_s* const list = traps::trapsManagerGetTraps();
  uint8_t* const top = list->top;
  for (uint8_t* entry = list->base; entry < top; entry += list->blockSize) {
    auto* const trap = reinterpret_cast<traps::trapData_s*>(entry);
    if (trap->sceneId == scene) {
      trap->autoTick = 0;
    }
  }
}
DETIP_NATIVE(sub_82595D60, supportPinataServiceSetServiceInUse);

// supportPinataServiceIsAnyPlayerInShop(): whether either player of the garden scene's cursors uses a shop.
uint32_t supportPinataServiceIsAnyPlayerInShop() {
  for (uint32_t index = 0; index < 2; ++index) {
    cursor::cursorMain_s* const cursors = cursor::cursorMainGetWorkspace(garden::gardenMainGetGardenScene());
    // Retail quirk: without cursors the original reads the cursor from guest address 20 or 24; natively there is none.
    if (cursors == nullptr) {
      continue;
    }
    cursor::cursorInst_s* const cursor = index == 0 ? cursor::cursorMainGetLocalCursor(cursors) : cursor::cursorMainGetSecondCursor(cursors);
    if (cursor != nullptr && ShopOfKey(static_cast<int8_t>(cursor::cursorInstGetBox(cursor))) != kServiceCount) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_82596098, supportPinataServiceIsAnyPlayerInShop);

// supportPinataServiceKillShopScene(user): the top garden scene's shop is left when it has a border; the slot machine
// is told it is closing. Returns whether there was a slot machine to tell.
uint32_t supportPinataServiceKillShopScene(uint32_t user) {
  app::appScene_s* const top = garden::gardenMainGetTopMostGardenScene();
  garden::gardenMain_s* const garden = top != nullptr ? top->game->garden.get() : nullptr;
  if (garden::gardenShopGetShopBorder(garden) == nullptr) {
    return 0;
  }
  uint32_t told = 0;
  auto* const machine = reinterpret_cast<entity::scenecontrol::entitySceneControlPinataSlotMachineInst_s*>(supportPinataSceneGetSlotMachineController());
  if (machine != nullptr) {
    told = 1;
    machine->closing = static_cast<int32_t>(told);
  }
  garden::gardenShopExitShopping(garden, nullptr, 1, user);
  return told;
}
DETIP_NATIVE(sub_825961C0, supportPinataServiceKillShopScene);

// supportPinataService_meLeaveService(a, popScene, key): the player of key (the local one for -1) leaves the post
// office when that is the service it uses; the star menu and the pad's hud close; then with popScene in a sub garden the
// top scene is popped; else with a sub garden border open on its way into a sub garden the scenes over the active one
// are popped, and without a border the post office's signpost switches the garden scene.
void supportPinataService_meLeaveService([[maybe_unused]] uint32_t a, uint32_t popScene, uint32_t key) {
  const int32_t player = static_cast<int8_t>(static_cast<int8_t>(key) == -1 ? LocalSessionKey() : key);
  for (uint32_t service = 0; service < kShopCount; ++service) {
    if (SlotKey(service) != player) {
      continue;
    }
    if (service == kServicePostOffice) {
      cursor::cursorInst_s* const cursor = ActiveLocalCursor();
      supportPinataServiceKillShopScene(1);
      ResetServiceList(kServicePostOffice);
      supportPinataServiceSetServiceInUse(0, kServicePostOffice, static_cast<uint32_t>(kServiceKeyNobody));
      // Retail quirk: a missing cursor reads its marker from guest address 224; natively the marker is null.
      avatar::avatarInst_s* const token = cursor::cursorMarkerGetActiveToken(cursor != nullptr ? cursor::cursorInstGetMarker(cursor) : nullptr);
      supportPinataMsg_Send_AbilityModify(token, kAbilityPostOffice, 1);
    }
    break;
  }
  if (app::appScene_s* const top = garden::gardenMainGetTopMostGardenScene(); top != nullptr) {
    if (SceneCursors(top) != nullptr) {
      if (cursor::cursorInst_s* const cursor = LocalCursor(top); cursor != nullptr) {
        cursor::cursorMarkerCloseStarMenu(cursor::cursorInstGetMarker(cursor));
      }
    }
  }
  const int32_t pads = static_cast<int32_t>(ui::uiGamePadHudGetCount()) - 1;
  if (ui::uiXuiScene_s* const hud = ui::uiGamePadHudGet(static_cast<uint32_t>(std::max(pads, 0))); hud != nullptr) {
    ui::CoOpHud__Deactivate(reinterpret_cast<ui::uiCoOpHud_s*>(hud));  // the pad's hud scene is a CoOpHud
  }
  app::appScene_s* const scene = garden::gardenMainGetTopMostGardenScene();
  if (popScene != 0 && scene != nullptr && supportSceneIsThisASubGardenScene(scene) != 0) {
    app::appScenePop(garden::gardenMainGetTopMostGardenScene(), 0);
    return;
  }
  ui::uiSubGardenBorder_s* const border = ui::SubGardenBorderOpen();
  if (border == nullptr) {
    if (avatar::avatarInst_s* const signpost = entity::entityAvatarPinataSignpostGetSlot(kSignpostPostOffice); signpost != nullptr) {
      entity::entityAvatarPinataSignpost_meSwitchGardenScene(signpost);
    }
    return;
  }
  if (border->threadId == 0) {
    return;
  }
  app::appScene_s* const active = ActiveScene();
  if (garden::gardenMainGetTopMostGardenScene() != active) {
    app::appScenePop(garden::gardenMainGetTopMostGardenScene(), 0);
  }
  if (ui::uiGameCanDoSetCurrent() != 0) {
    ui::uiGameCanDoSetCurrent() = 0;
    ui::uiGameClearCanDoSet(1);
  }
  ui::XuiClass_Scene__Close(&border->border.scene.scene);
}
DETIP_NATIVE(sub_82596238, supportPinataService_meLeaveService);

// supportPinataServiceLeavingShop(service, key, user): the player of key leaves a service. A client tells the host; the
// hunter's user may summon the dragon; a trap garden is let go; a shop sends its helper to the garden.
void supportPinataServiceLeavingShop(uint32_t service, uint32_t key, uint32_t user) {
  if (service == kServiceCount) {
    return;
  }
  if (IsClient() && service != kServicePostOffice) {
    supportPinataServiceNetSyncSendServiceUseDone(key, user, service);
    return;
  }
  const uint32_t nobody = static_cast<uint32_t>(kServiceKeyNobody);
  if (service == kServiceHunter) {
    auto* const hunter = user != 0 ? reinterpret_cast<entity::scenecontrol::entitySceneControlPinataHunterInst_s*>(supportPinataSceneGetHunterController()) : nullptr;
    if (hunter == nullptr) {
      supportPinataServiceSetServiceInUse(0, kServiceHunter, nobody);
      return;
    }
    if (user == kHunterUserDragon) {
      app::appScene_s* const scene = garden::gardenMainGetScene(garden::gardenMainGetGarden());
      obj::objMsg_s msg{};
      obj::objMsgInit(&msg, kMsgSummonDragon);
      scene::sceneObjMsgSendToAllInScene(scene, &msg);
      supportPinataServiceSetServiceInUse(0, kServiceHunter, nobody);
      hunter->sentByPlayer = kKeyNobodyByte;
      return;
    }
    supportPinataServiceSetServiceInUse(1, kServiceHunter, static_cast<uint32_t>(kServiceKeyAi));
    hunter->sentByPlayer = static_cast<uint8_t>(key);
    return;
  }
  if (static_cast<int32_t>(service) > 9 && static_cast<int32_t>(service) <= static_cast<int32_t>(kServiceTrapLast)) {
    supportPinataServiceSetServiceInUse(0, service, nobody);
    traps::trapsManager_meLeavingSubGarden(TrapSceneId(service));
    return;
  }
  if (supportPinataMsg_Send_SendHelperFromShopToGarden(service, key) != 0 && service != kServiceDoctor) {
    supportPinataServiceSetServiceInUse(1, service, static_cast<uint32_t>(kServiceKeyAi));
    return;
  }
  supportPinataServiceSetServiceInUse(1, service, nobody);
}
DETIP_NATIVE(sub_82596490, supportPinataServiceLeavingShop);

// supportPinataServiceClientHandleBeingKickedFromShop(service, key): the host sent the player of key out of a service:
// its marker lets the shop's items go, stops waiting and recoils, the shop's list empties, the shop scene is killed, and
// without a slot machine the cursor's tool opens again.
void supportPinataServiceClientHandleBeingKickedFromShop(uint32_t service, uint32_t key) {
  cursor::cursorInst_s* const cursor = cursor::cursorMainGetCursor(SceneCursors(garden::gardenMainGetTopMostGardenScene()), static_cast<uint8_t>(key));
  cursor::cursorMarker_s* const marker = cursor::cursorInstGetMarker(cursor);
  cursor::cursorMarkerShopUnBillAll(marker);
  ResetServiceList(service);
  cursor::cursorMarkerSetWaitingForLiveReply(marker, 0, 0);
  cursor::cursorMarkerRecoil(marker, 1, 0);
  const uint32_t told = supportPinataServiceKillShopScene(0);
  cursor::cursorInst_s* const tool = cursor::cursorMarkerGetCursor(marker);
  if (tool == nullptr || told != 0) {
    return;
  }
  cursor::cursorOpenTool(tool, 0);
}
DETIP_NATIVE(sub_82596610, supportPinataServiceClientHandleBeingKickedFromShop);

}  // namespace detip::native::support
