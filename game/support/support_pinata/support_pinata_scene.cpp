// support_pinata_scene, native: the scene level questions of the pinata game: the controllers its scenes run (mate cut
// scenes, the mate house interior, the slot machine, hunts, fights and the tinker), whether a mini game or mate cut
// scene may start, the garden's static data cleared on a scene load, and the steps to follow an alert back to the main
// garden.

#include <cstdint>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_houseinterior/entity_scenecontrol_pinata_houseinterior_materoom_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_support.h"
#include "game/support/support_pinata_label.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_pinata_saving_types.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_types.h"

namespace detip::native::support {

using namespace pinata_garden;

namespace {

// appSceneId_e values the controllers live in.
constexpr int32_t kSceneIdGarden = 1;
constexpr int32_t kSceneIdMateHouse = 3;
constexpr int32_t kSceneIdFirstMinigame = 35;  // the mini game scenes run from 35 to 47
constexpr int32_t kSceneIdMinigameEnd = 48;

// The classes (objDefId_e) of the controllers asked for.
constexpr uint32_t kClassMateController = 136;
constexpr uint32_t kClassSlotMachine = 148;
constexpr uint32_t kClassHunter = 129;
constexpr uint32_t kClassFight = 132;
constexpr uint32_t kClassTinker = 141;

// The species tag that matches any mate controller's.
constexpr int32_t kAnySpecies = 1;

// Message 330: a listener answers nonzero when it is the mate house's interior controller.
constexpr uint32_t kMsgIsMateHouseInterior = 330;

struct MsgAnswer_s {
  obj::objMsg_s head;
  int32_t answer;
};

// Message 517: a happy meter event of a kind, for a time.
constexpr uint32_t kMsgCalmDown = 517;
constexpr uint32_t kCalmDownKind = 15;
constexpr uint32_t kCalmDownTime = 32000;
constexpr int32_t kCalmDownMost = 8;

struct MsgHappyMeterEvent_s {
  obj::objMsg_s head;
  uint32_t kind;
  uint32_t time;
};

// The narrator's lines when a mate cut scene is interrupted.
constexpr uint32_t kCharacterNarrator = 383;
constexpr uint32_t kLineCutSceneInterruptedSecond = 102;
constexpr uint32_t kLineCutSceneInterruptedFirst = 101;

// The gift slots: 9 tested, 12 cleared by a scene load and the mail crate's after them; -2 empty, 4 given.
constexpr uint32_t kGiftSlotCount = 9;
constexpr uint32_t kGiftSlotsCleared = 12;
constexpr int8_t kGiftSlotEmpty = -2;
constexpr int8_t kGiftSlotGiven = 4;

// Why the profile cannot be saved.
constexpr uint32_t kResultSaveBusy = 22;
constexpr uint32_t kResultNoProfile = 23;
constexpr uint32_t kResultGiftsPending = 20;

// The ambient tune kinds.
constexpr int32_t kAmbientMain = 1;
constexpr int32_t kAmbientMinigameFirst = 33;
constexpr int32_t kAmbientMinigameLast = 34;

// The ui game's can do sets: no player's mini game runs while the set in use is 1.
constexpr int32_t kNoMinigamePlayer = 1;
constexpr int32_t kThreadIdMinigame = 1;

// The first controller of a scene's whose class is `defId`, or null (also without a scene).
scene::sceneControlObjInst_s* FindControllerOfClass(app::appScene_s* scene, uint32_t defId) {
  if (scene == nullptr) {
    return nullptr;
  }
  for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr; node = node->nextPtr) {
    scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
    if (controller->objInstance.defId == defId) {
      return controller;
    }
  }
  return nullptr;
}

// Whether two game ids are the same: the key byte, the id, then the two bytes after the key.
bool SameObjId(const obj::gameIdComplete_s* a, const obj::gameIdComplete_s* b) {
  return a->key == b->key && a->id == b->id && a->unknown_03 == b->unknown_03 && a->save == b->save;
}

// The uid copy the original inlines: nothing when dst is src.
void CopyUid(obj::gameIdComplete_s* dst, const obj::gameIdComplete_s* src) {
  if (dst != src) {
    *dst = *src;
  }
}

}  // namespace

// meSupportPinataSaveGameCanSaveProfile(result, giftsPending): why the profile cannot be saved now: 22 while a save is
// busy, 23 without a profile, 20 while a gift slot holds an undelivered gift (giftsPending says whether no player is in
// the shop to take it), 0 when it can. The result word is cleared on every answer but 0.
uint32_t meSupportPinataSaveGameCanSaveProfile(uint32_t* result, uint32_t* giftsPending) {
  const scene::scenePinataSavingUnit_s& profile = scene::scenePinataSavingGetWorkspace()->units[scene::kSavingUnitProfile];
  if (profile.saveBlocked != 0) {
    *result = 0;
    if (giftsPending != nullptr) {
      *giftsPending = 0;
    }
    return kResultSaveBusy;
  }
  if (profile.hasContent == 0) {
    *result = 0;
    if (giftsPending != nullptr) {
      *giftsPending = 0;
    }
    return kResultNoProfile;
  }
  const int8_t* const keys = supportPinataServiceGetSlotKeys();
  for (uint32_t slot = 0; slot < kGiftSlotCount; ++slot) {
    const int8_t key = keys[slot];
    if (key != kGiftSlotGiven && key != kGiftSlotEmpty) {
      *result = 0;
      if (giftsPending != nullptr) {
        *giftsPending = supportPinataServiceIsAnyPlayerInShop() == 0 ? 1u : 0u;
      }
      return kResultGiftsPending;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825923A8, meSupportPinataSaveGameCanSaveProfile);

// supportPinataSceneGetMinigameSlot(object, first): the slot (0 to 4) of the mini game pinata tags 383, 387, 401, 394
// and 388 (0 for any other), added to first.
uint32_t supportPinataSceneGetMinigameSlot(avatar::avatarInst_s* object, uint32_t first) {
  uint32_t slot = 0;
  switch (object->_pinata.tag) {
    case 387:
      slot = 1;
      break;
    case 401:
      slot = 2;
      break;
    case 394:
      slot = 3;
      break;
    case 388:
      slot = 4;
      break;
    default:
      break;
  }
  return slot + first;
}
DETIP_NATIVE(sub_825924A8, supportPinataSceneGetMinigameSlot);

// supportPinataSceneSetAmbientTuneController(controller, kind): the controller of the main ambient tune (kind 1, which
// also drops the mini game's) or of a mini game's (kinds 33 and 34) set or, given none, cleared.
void supportPinataSceneSetAmbientTuneController(scene::sceneControlObjInst_s* controller, int32_t kind) {
  supportPinataSceneMusicBlock_s* const music = audio::audioGetMusicBlock();
  if (kind == kAmbientMain) {
    music->ambientMain = controller;
    if (controller != nullptr) {
      music->ambientMinigame = nullptr;
    }
    return;
  }
  if (kind >= kAmbientMinigameFirst && kind <= kAmbientMinigameLast) {
    music->ambientMinigame = controller;
  }
}
DETIP_NATIVE(sub_82592560, supportPinataSceneSetAmbientTuneController);

// supportPinataSceneIsMateControllerRunning(inMinigame, species): whether the garden runs a mate controller for the
// species (1 any species), only one in its mini game mode when inMinigame is set.
uint32_t supportPinataSceneIsMateControllerRunning(uint32_t inMinigame, int32_t species) {
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdGarden);
  if (scene == nullptr) {
    return 0;
  }
  for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr; node = node->nextPtr) {
    scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
    if (controller->objInstance.defId != kClassMateController) {
      continue;
    }
    const auto* const mate = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataMateInst_s*>(controller);
    if (inMinigame != 0 && mate->mode != entity::scenecontrol::kMateModeMinigame) {
      continue;
    }
    if (species == kAnySpecies || mate->speciesTag == species) {
      return 1;
    }
  }
  return 0;
}
DETIP_NATIVE(sub_825925E8, supportPinataSceneIsMateControllerRunning);

// supportPinataSceneGetMateControllerForUser(uid): the garden's mate controller whose game id is the uid, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetMateControllerForUser(const obj::gameIdComplete_s* uid) {
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdGarden);
  if (scene == nullptr) {
    return nullptr;
  }
  for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr; node = node->nextPtr) {
    scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
    if (controller->objInstance.defId == kClassMateController && SameObjId(uid, &controller->objInstance._id.complete)) {
      return controller;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82592680, supportPinataSceneGetMateControllerForUser);

// supportPinataSceneInterruptMateCutScene(uid, secondPlayer): when the mate house runs the cut scene of the mate with
// the uid, the narrator says it was interrupted.
void supportPinataSceneInterruptMateCutScene(const obj::gameIdComplete_s* uid, uint32_t secondPlayer) {
  scene::sceneControlObjInst_s* const interior = supportPinataSceneGetMateHouseInteriorController();
  if (interior == nullptr) {
    return;
  }
  obj::gameIdComplete_s copy;
  CopyUid(&copy, &reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataHouseInteriorMateRoomInst_s*>(interior)->mateControllerUid);
  // The key bytes are compared sign extended, the rest as unsigned: equal either way.
  if (!SameObjId(&copy, uid)) {
    return;
  }
  const uint32_t line = secondPlayer != 0 ? kLineCutSceneInterruptedSecond : kLineCutSceneInterruptedFirst;
  game::gameEventSendCharacterFromTable(kCharacterNarrator, line, nullptr, nullptr, nullptr, 1);
}
DETIP_NATIVE(sub_82592738, supportPinataSceneInterruptMateCutScene);

// supportPinataSceneGetMateHouseInteriorController(): the mate house controller that answers message 330, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetMateHouseInteriorController() {
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdMateHouse);
  if (scene == nullptr) {
    return nullptr;
  }
  for (ds::dsLinkedListNode_s* node = FirstControllerNode(scene); node != nullptr; node = node->nextPtr) {
    scene::sceneControlObjInst_s* const controller = ControllerOfNode(node);
    MsgAnswer_s msg = MakeMsg<MsgAnswer_s>(kMsgIsMateHouseInterior);
    msg.answer = 0;
    SendMsg(&controller->objInstance, &msg.head);
    if (msg.answer != 0) {
      return controller;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_82592840, supportPinataSceneGetMateHouseInteriorController);

// supportPinataSceneGetSlotMachineController(): the slot machine of the first mini game scene (ids 35 to 47) that has
// one, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetSlotMachineController() {
  for (int32_t id = kSceneIdFirstMinigame; id < kSceneIdMinigameEnd; ++id) {
    if (scene::sceneControlObjInst_s* const controller = FindControllerOfClass(appSceneGetSceneInState(id), kClassSlotMachine); controller != nullptr) {
      return controller;
    }
  }
  return nullptr;
}
DETIP_NATIVE(sub_825928F8, supportPinataSceneGetSlotMachineController);

// supportPinataSceneGetHunterController(): the garden's hunt controller, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetHunterController() {
  return FindControllerOfClass(appSceneGetSceneInState(kSceneIdGarden), kClassHunter);
}
DETIP_NATIVE(sub_82592970, supportPinataSceneGetHunterController);

// supportPinataSceneGetFightController(): the garden's fight controller, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetFightController() {
  return FindControllerOfClass(appSceneGetSceneInState(kSceneIdGarden), kClassFight);
}
DETIP_NATIVE(sub_825929E0, supportPinataSceneGetFightController);

// supportPinataSceneGetTinkerController(): the garden's tinker controller, or null.
scene::sceneControlObjInst_s* supportPinataSceneGetTinkerController() {
  return FindControllerOfClass(appSceneGetSceneInState(kSceneIdGarden), kClassTinker);
}
DETIP_NATIVE(sub_82592A50, supportPinataSceneGetTinkerController);

// supportPinataSceneCanLaunchMinigame(): whether a mini game may start: no player's mini game runs, the running player
// has what it needs (or wants nothing more), nothing else happens, no mate mini game is due, the drawn scene is a mini
// game thread and mating is allowed.
int32_t supportPinataSceneCanLaunchMinigame() {
  const int32_t player = *ui::uiGameCanDoGetCurrent();
  if (player == kNoMinigamePlayer) {
    return 0;
  }
  const uint32_t set = static_cast<uint32_t>(player);
  const int32_t have = *ui::uiGameCanDoSetGetHoldCount(set);
  const int32_t needed = *ui::uiGameCanDoSetGetMinigameNeeded(set);
  const int32_t missing = needed > 0 ? have - needed : have;
  if (missing != 0 && (!(have > 0) || have != *ui::uiGameCanDoSetGetMinigameWanted(set))) {
    return 0;
  }
  if (supportPinataScriptGetNothingHappens() != 0) {
    return 0;
  }
  // The original hands GetNothingHappens' 0, still in r3, to uiGameGetCanDoMateMiniGame as the player.
  if (ui::uiGameGetCanDoMateMiniGame(0) != 0) {
    return 0;
  }
  const app::appScene_s* const scene = app::appSceneGetReallyActiveScene();
  if (scene == nullptr) {
    return 0;
  }
  if (!app::appSceneIsThreadId(scene, kThreadIdMinigame)) {
    return 0;
  }
  return ui::uiXuiSystemIsMatingAllowed() != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_82592AC0, supportPinataSceneCanLaunchMinigame);

// supportPinataSceneCanLaunchMateCutscene(): whether the drawn scene is the main garden or a sub garden and mating is
// allowed.
uint32_t supportPinataSceneCanLaunchMateCutscene() {
  const app::appScene_s* const scene = app::appSceneGetReallyActiveScene();
  if (supportSceneIsThisTheMainGardenScene(scene) == 0 && supportSceneIsThisASubGardenScene(scene) == 0) {
    return 0;
  }
  return ui::uiXuiSystemIsMatingAllowed() != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_82592B88, supportPinataSceneCanLaunchMateCutscene);

// supportPinataSceneGetUidForMateMinigame(uid): the mate mini game's uid copied out.
void supportPinataSceneGetUidForMateMinigame(obj::gameIdComplete_s* uid) {
  CopyUid(uid, &audio::audioGetMusicBlock()->minigameUid);
}
DETIP_NATIVE(sub_82592BF8, supportPinataSceneGetUidForMateMinigame);

// supportPinataSceneSetUidForMateCutscene(uid): the mate cut scene's uid set.
void supportPinataSceneSetUidForMateCutscene(const obj::gameIdComplete_s* uid) {
  CopyUid(&audio::audioGetMusicBlock()->cutsceneUid, uid);
}
DETIP_NATIVE(sub_82592C50, supportPinataSceneSetUidForMateCutscene);

// supportPinataSceneGetMatings() (native only): the garden's matings, the dsList2_s at 0x83DBDC0C (the garden static
// data's first member; 40 byte blocks of entitySceneControlPinataMating_s, constructed by the live main init).
ds::dsList2_s* supportPinataSceneGetMatings() {
  static ds::dsList2_s matings = {};
  return &matings;
}

// supportPinataSceneClearStaticGardenData(): the garden's static data reset for a new scene: the package manager's net
// sync, the hold count, both players' can do sets, the gift slots, the shop, the pinata ui system's journal and guide
// state (0x82BA1618) and the label wait, the mating's house, and the garden's matings and the guide's clouds emptied. Returns 0: the original leaves what supportPinataShopInit returned in r3, which the native shop init, returning nothing, has not got.
uint32_t supportPinataSceneClearStaticGardenData() {
  asset::assetDbPackageManagerNetSyncInit();
  *ui::uiGameGetHoldCount() = 0;
  ui::uiGameClearCanDoSet(0);
  ui::uiGameClearCanDoSet(1);
  int8_t* const keys = supportPinataServiceGetSlotKeys();
  for (uint32_t i = 0; i < kGiftSlotsCleared; ++i) {
    keys[i] = kGiftSlotEmpty;
  }
  keys[kGiftSlotsCleared] = kGiftSlotEmpty;
  supportPinataShopInit();
  // The matings list's block count (stage 1 calls the half word the shop flags); its top follows at the end.
  supportPinataSceneGetMatings()->listSize = 0;
  ui::uiSystemPinataState_s* const state = ui::uiSystemPinataGetState();
  state->journalState = ui::kJournalStateClosed;
  state->journalBorder = 0xFFFFFFFFu;
  state->journalPage = 0xFFFFFFFFu;
  state->guideFlag = 0;
  state->guideClouds.listSize = 0;
  supportPinataLabelGetWaitingCardCode()[0] = 0;
  // The original clears the journal target's word; natively the target is a pointer wide, cleared whole.
  state->journalTarget.avatar = nullptr;
  state->journalFromGarden = 0;
  supportPinataHouseGetMating()->house = nullptr;
  // The garden's matings and the guide's clouds emptied: each list's top set back to its base.
  ds::dsList2_s* const matings = supportPinataSceneGetMatings();
  ds::dsList2_s* const clouds = &state->guideClouds;
  matings->top = matings->base;
  clouds->top = clouds->base;
  return 0;
}
DETIP_NATIVE(sub_82592CB0, supportPinataSceneClearStaticGardenData);

// supportPinataScenePrepareToFollowAlertToMainGarden(): the first player's cursor moved out of a sub garden, the top
// garden scene popped, the local player taken out of the shop, a running mini game stopped, the garden cursor's held
// item let go, and the release tested. Returns what uiGameCanDoRelease14 returned, as the original does.
uint32_t supportPinataScenePrepareToFollowAlertToMainGarden() {
  cursor::cursorInst_s* const cursor = SceneFirstCursor(garden::gardenMainGetTopMostGardenScene());
  if (cursor != nullptr && cursor->marker != nullptr) {
    supportPinataCursorMoveCursorOutOfSubGarden(cursor);
    cursor::cursorInstClampToGarden(cursor, 0);
  }
  app::appScenePop(garden::gardenMainGetTopMostGardenScene(), 0);
  const uint32_t user = live::liveUiSystemGetUser();
  uint32_t sessionKey = 0xFFFFFFFFu;
  if (live::liveUserGroupIsSignedIn(user) != 0) {
    sessionKey = live::liveUserGroupGetSessionKey(user, 0);
  }
  supportPinataServiceLeavingShop(supportPinataService_meGetLocalSlot(), sessionKey, 0);
  int32_t* const current = ui::uiGameCanDoGetCurrent();
  if (*current != 0) {
    *current = 0;
    ui::uiGameClearCanDoSet(1);
  }
  cursor::cursorInst_s* const gardenCursor = SceneFirstCursor(appSceneGetSceneInState(kSceneIdGarden));
  if (gardenCursor != nullptr && gardenCursor->marker != nullptr && *cursor::cursorInstGetHeld(gardenCursor) != 0) {
    uint32_t* const count = cursor::cursorInstGetHeldCount(gardenCursor);
    const uint32_t held = *count;
    *cursor::cursorInstGetHeld(gardenCursor) = 0;
    *count = held - 1;
  }
  // Stage 1 hands back what the release leaves in r3; the native release returns nothing.
  ui::uiGameCanDoRelease14();
  return 0;
}
DETIP_NATIVE(sub_82592D90, supportPinataScenePrepareToFollowAlertToMainGarden);

// supportPinataSceneCalmGardenPinatas(): up to eight of the garden's calm pinatas (animals in a scene, not being
// deleted, resident, not leaving, sick or flagged) sent message 517 (kind 15, 32000).
void supportPinataSceneCalmGardenPinatas() {
  app::appScene_s* const scene = appSceneGetSceneInState(kSceneIdGarden);
  if (scene == nullptr) {
    return;
  }
  int32_t sent = 0;
  for (ds::dsLinkedListNode_s* node = FirstAvatarNode(scene); node != nullptr; node = node->nextPtr) {
    avatar::avatarInst_s* const pinata = avatar::avatarInstFromListNode(node);
    if (pinata->_pinata.tagClass != 0 || pinata->scene == nullptr || pinata->deleteListNode.prevPtr != nullptr) {
      continue;
    }
    actor::actorBodyInst_s* const body = BodyOf(pinata);
    if (body != nullptr && BodyFlag(body, kBodyFlagWantResident) == 0) {
      continue;
    }
    if (BodyFlag(body, kBodyFlagLeaving) != 0 || BodyFlag(body, kBodyFlag1070) != 0 || BodyFlag(body, kBodyFlagSick) != 0 || BodyFlag(body, kBodyFlag1156) != 0) {
      continue;
    }
    MsgHappyMeterEvent_s msg = MakeMsg<MsgHappyMeterEvent_s>(kMsgCalmDown);
    msg.kind = kCalmDownKind;
    msg.time = kCalmDownTime;
    SendMsg(pinata, &msg.head);
    if (!(++sent < kCalmDownMost)) {
      return;
    }
  }
}
DETIP_NATIVE(sub_82592F08, supportPinataSceneCalmGardenPinatas);

}  // namespace detip::native::support
