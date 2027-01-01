// ui_game, native: the game's ui state (stage 1 game/ui/ui_game.cpp): the "can do" counters that menus and scenes hold
// to keep the player from doing things (one set of 248 bytes per player set, the current set at +0x1F0), the queries
// built on them, and lookups of the XUI scenes the ui system keeps open. It also opens the in game scenes (the speech
// bubble, the pip, the remote cameras, saving, the credits, the house border and interior) and keeps the button menu's
// flashing commands. The button menu's gate (uiGameShouldShowButtonMenu) reads the can do counters too, and the game
// profile's modes (meGameProfileSetMode) open its popups, device selection and saves.

#include "game/ui/ui_game.h"

#include <cstddef>
#include <cstring>
#include <initializer_list>

#include "core/native.h"
#include "game/asset/asset_aid.h"
#include "game/cursor/cursor_marker_types.h"
#include "game/app/app.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_access.h"
#include "game/ds/ds_list2.h"
#include "game/fs/fs.h"
#include "game/game/game_profile.h"
#include "game/game/game_profile_types.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/player/player.h"
#include "game/requirements/requirements.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_game/ui_game_cando.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_buttonmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_speechbubble.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

using cando::CanDo;
using cando::Count;
using cando::CurrentSet;
using cando::Counter;
using cando::ReleaseCanDo;
using cando::ReleaseCanDoForScene;

namespace {

// The can do sets (g_uiGameCanDoSets, 0x83DC23E8) and the ui hold count beside them (g_uiGameHoldCount, 0x83DC25E0).
uiGameCanDoSets_s g_canDoSets = {};
int32_t g_holdCount = 0;

// The words after the hold count (ui_game.h): the bad profile state (0x83DC25E4), then the frozen count (0x83DC25EC)
// and the held flag (0x83DC25F0) side by side, as supportPinataHappyMeterGetFrozenCount indexes them.
uint32_t g_badProfile = 0;

// Whether a profile was named "Pinata People" (0x83DC25DC).
uint32_t g_pinataPeopleNamed = 0;
constexpr uint32_t kHappyMeterFrozen = 0;
constexpr uint32_t kHappyMeterHeld = 1;
int32_t g_happyMeterEvents[2] = {};

// How many shows of the credits scene are open (0x83DC35E8) and how many saving notices it shows (0x83DC35EC).
uint32_t g_creditsShowCount = 0;
uint32_t g_creditsSavingCount = 0;

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The handle a freed slot leaves, and the slot count of the handle manager (a handle's high half is its scene id).
constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;
constexpr uint32_t kHandleSlotLimit = 0x960000u;

// The scene ids whose handle lists the lookups read, and the scenes the openers ask the xui system for.
constexpr uint32_t kSceneSpeechBubble = 70;
constexpr uint32_t kSceneScene78 = 78;
constexpr uint32_t kScenePip = 114;
constexpr uint32_t kSceneHouseBorder = 116;
constexpr uint32_t kSceneSplash = 120;
constexpr uint32_t kSceneIngameAll = 122;
constexpr uint32_t kSceneCredits = 123;
constexpr uint32_t kSceneButtonMenu = 125;
constexpr uint32_t kSceneAlertsBar = 127;
constexpr uint32_t kSceneSaving = 145;
constexpr uint32_t kSceneCutsceneCamera = 33;
constexpr uint32_t kSceneFightCamera = 34;
constexpr uint32_t kSceneMateCamera = 35;

// The pip's extra word handed to OpenScene.
constexpr uint32_t kPipOpenExtra = 9;

// The cursor's marker state the queries test: the cursor is in modes 12 to 14, or it is idle in mode 1.
constexpr int32_t kMarkerHeldFirst = 12;
constexpr int32_t kMarkerHeldLast = 14;
constexpr int32_t kMarkerMateReady = 1;

// The player activity the queries answer while the player is in a menu of the garden.
constexpr int32_t kActivityInMenu = 3;

// The tag whose usability keeps the front end's profile and the house interiors.
constexpr int32_t kTagFrontendProfile = 103;

// The xui system the ui system runs (MeUiSystemInst +0x28), null before the ui starts.
uiXuiSystem_s* XuiSystem() {
  return uiSystemGetInst()->xuiSystem;
}

// The user the ui is for (MeUiSystemInst +0x2C).
uint32_t UiUser() {
  return uiSystemGetInst()->user;
}

// The cursors of the top most garden scene: the box's main cursor (+0x14 of the block) or its couch cursor (+0x18);
// null without a scene. The original adds the block's offset to the pinata workspace without testing it; natively a
// scene without its workspace has none.
cursor::cursorInst_s* GardenCursor(app::appScene_s* scene, bool couch) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  const cursor::cursorMain_s* cursors = reinterpret_cast<const cursor::cursorMain_s*>(&scene->game->cursorTargets);
  return couch ? cursors->couch.get() : cursors->main.get();
}

cursor::cursorInst_s* TopGardenCursor(bool couch) {
  return GardenCursor(garden::gardenMainGetTopMostGardenScene(), couch);
}

// The marker state of a cursor (the first word of its +0xE0).
int32_t CursorMode(const cursor::cursorInst_s* cursor) {
  return cursor->marker->mode;
}

// The handle of the first scene in the handle list of a scene id (the list's node list: its first node's handle),
// -1 when there is none; `manager` is set to the xui system's handle manager.
uint32_t SceneHandle(uint32_t sceneId, uiXuiHandleManager_s*& manager) {
  manager = nullptr;
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return kNoHandle;
  }
  manager = system->handleManager;
  const uiXuiHandleList_s* list = manager->lists[sceneId];
  if (list == nullptr) {
    return kNoHandle;
  }
  const ds::dsList_s* nodes = list->list;
  if (nodes == nullptr || nodes->listSize == 0) {
    return kNoHandle;
  }
  return reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle;
}

// The scene instance of the first scene of a scene id, null when there is none. The original does not test the
// instance it gets.
uiXuiScene_s* SceneInstance(uint32_t sceneId) {
  uiXuiHandleManager_s* manager = nullptr;
  const uint32_t handle = SceneHandle(sceneId, manager);
  if (handle == kNoHandle) {
    return nullptr;
  }
  return XuiSystem_c__GetInstance(manager, handle);
}

// The owner (+12) of the first scene of a scene id, null without one.
obj::objInst_s* SceneOwner(uint32_t sceneId) {
  const uiXuiScene_s* inst = SceneInstance(sceneId);
  return inst != nullptr ? inst->owner.get() : nullptr;
}

// The object of the first scene of a scene id when its handle is a live one (the credits and alerts bar lookups test
// that); 0 when there is none.
uiXuiHandle LiveSceneObject(uint32_t sceneId) {
  uiXuiHandleManager_s* manager = nullptr;
  const uint32_t handle = SceneHandle(sceneId, manager);
  if (handle == kNoHandle || handle == kFreedHandle || (handle & 0xFFFF0000u) >= kHandleSlotLimit) {
    return 0;
  }
  return uiXuiHandleManagerGetObj(manager, handle);
}

// XuiSystem_c::OpenScene with no parent and the trailing arguments 0, as every opener here calls it.
uint32_t OpenScene(uiXuiSystem_s* system, uint32_t sceneId, const void* init, uint32_t user, void* owner, uint32_t extra = 0) {
  return uiXuiSystemOpenScene(system, sceneId, init, user, owner, 0, kNoHandle, extra, 0, 0, 0);
}

// The class statics a GetObjectFromHandle looks up on its first call (the class and its base, the scene class).
struct ClassStatics {
  uiXuiClass_s* own = nullptr;
  uiXuiClass_s* base = nullptr;
};

ClassStatics g_alertsBarClass;
ClassStatics g_creditsClass;
ClassStatics g_savingClass;

// What every X::GetObjectFromHandle inlines: the class and its base looked up by name on the first call, then the
// object of the handle. The original leaves its frame's slot as it was when the handle has no object; natively that is
// null.
void* ObjectOfClass(uiXuiHandle handle, ClassStatics& statics, const char16_t* name) {
  if (statics.own == nullptr) {
    statics.own = uiXuiFindClass(name);
    statics.base = uiXuiFindClass(u"XuiScene");
  }
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return object;
}

// The button menu behind its proxy: the menu's id in the proxy's xui system.
uiButtonMenu_s* ButtonMenuOfProxy(const XuiButtonMenuProxy_s* proxy) {
  return ButtonMenu__GetObjectFromHandle(uiXuiHandleManagerGetObj(proxy->system->handleManager, proxy->menu));
}

// The holds not counting counter +0x04's (the total less them when they hold).
int32_t TotalLessCounter4(const uiGameCanDoSet_s& set) {
  const int32_t total = set.holdCount;
  const int32_t held = set.counts[1];
  return held > 0 ? static_cast<int32_t>(static_cast<uint32_t>(total) - static_cast<uint32_t>(held)) : total;
}

// Whether every hold of the current set is counter +0x0C's.
bool OnlyHeldBy12() {
  const uiGameCanDoSet_s& set = CurrentSet();
  const int32_t total = set.holdCount;
  return total > 0 && total == Count(set, 12);
}

// strncpy_s(dst, size, src, size - 1): the name copied, cut to fit, always ended.
void CopyName(char* dst, uint32_t size, const char* src) {
  const size_t length = strnlen(src, size - 1);
  std::memcpy(dst, src, length);
  dst[length] = 0;
}

// The bubble's finished callback the opener sets (meSpeechBubbleClosed, 0x8254FCE8): the guest calls it with the
// bubble's context in r3, which the opener sets to the cursor's couch flag; the callback takes that as its player.
void SpeechBubbleFinished(void* context, [[maybe_unused]] uint32_t result) {
  support::meSpeechBubbleClosed(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context)));
}

// The front end and loading border scenes (appSceneId_e) and the labels their aids come from.
constexpr int32_t kAppSceneFrontend = 19;
constexpr int32_t kAppSceneLoadingBorder = 20;
constexpr const char* kNewFrontendName = "newFrontend";
constexpr const char* kLoadingBorderName = "loadingBorderScript";

// The appScenePush the frontend and loading border openers inline (no parent, not loaded at once, playing): the label
// of an aid pushed as the next scene.
void PushScene(const uint8_t* aid, int32_t id, int32_t tickIfNotActive, int32_t makeActive) {
  char label[app::kAppSceneNameSize];
  asset::assetDbFindByHash(label, aid);
  app::appScenePush(nullptr, label, id, app::kSceneModePlay, 0, makeActive, tickIfNotActive);
}

}  // namespace

// The can do sets and the ui hold count. Native only.
uiGameCanDoSets_s* uiGameCanDoGetSets() {
  return &g_canDoSets;
}

int32_t* uiGameGetHoldCount() {
  return &g_holdCount;
}

// The words after the hold count. Native only: the original reads and writes them in place.
uint32_t* uiGameGetBadProfile() {
  return &g_badProfile;
}

// The bad profile state as the frontend names it, the reason it panicked, and the name a profile was given.
void uiGameCanDoSetPanicReason(uint32_t reason) {
  g_badProfile = reason;
}

uint32_t* uiGameGetPanicReason() {
  return &g_badProfile;
}

void uiGameSetPinataPeopleNamed(uint32_t named) {
  g_pinataPeopleNamed = named;
}

// The same word as the menu names it: the garden asks for the front end's rebuild through it.
int32_t* uiGameGetFrontendRebuild() {
  return reinterpret_cast<int32_t*>(&g_pinataPeopleNamed);
}

// The credits' counts, cleared by every new credits scene.
uint32_t* uiGameGetCreditsShowCount() {
  return &g_creditsShowCount;
}

uint32_t* uiGameGetCreditsSavingCount() {
  return &g_creditsSavingCount;
}

int32_t* uiGameGetFrontendCount() {
  return &g_happyMeterEvents[kHappyMeterFrozen];
}

uint32_t uiTutorialGetFrozen() {
  return static_cast<uint32_t>(g_happyMeterEvents[kHappyMeterFrozen]);
}

uint32_t uiTutorialGetReleased() {
  return static_cast<uint32_t>(g_happyMeterEvents[kHappyMeterHeld]);
}

// The accessors other modules declared for the can do sets. Native only: the original reads the sets in place.
int32_t uiGameCanDoGetCurrentSet() {
  return g_canDoSets.currentSet;
}

int32_t* uiGameCanDoGetCurrent() {
  return &g_canDoSets.currentSet;
}

int32_t& uiGameCanDoSetCurrent() {
  return g_canDoSets.currentSet;
}

uint32_t uiGameCanDoSetsGetPlayer() {
  return static_cast<uint32_t>(g_canDoSets.currentSet);
}

int32_t uiStateGetCurrentIndex() {
  return g_canDoSets.currentSet;
}

uint32_t uiStateGetIndex() {
  return static_cast<uint32_t>(g_canDoSets.currentSet);
}

uiGameCanDoSet_s* uiGameCanDoGetSet(uint32_t index) {
  return &g_canDoSets.sets[index];
}

int32_t* uiGameCanDoGetCount(int32_t set, uint32_t offset) {
  return &Counter(g_canDoSets.sets[set], offset);
}

int32_t& uiGameCanDoCount(uint32_t set, uint32_t offset) {
  return Counter(g_canDoSets.sets[set], offset);
}

int32_t* uiStateGetCounterOf(uint32_t state, uint32_t offset) {
  return &Counter(g_canDoSets.sets[state], offset);
}

uint32_t* uiStateGetWordAt(uint32_t index, uint32_t offset) {
  return reinterpret_cast<uint32_t*>(&Counter(g_canDoSets.sets[index], offset));
}

int32_t uiStateGetWord(uint32_t offset) {
  return CanDo(offset);
}

// The current set's counter at `offset`, null when the set in use is neither the first nor the second.
int32_t* uiStateGetCounter(uint32_t offset) {
  const int32_t set = g_canDoSets.currentSet;
  if (set != 0 && set != 1) {
    return nullptr;
  }
  return &Counter(g_canDoSets.sets[set], offset);
}

// A set's open menu count (+0x10).
int32_t uiGameCanDoGetMenuCount(int32_t set) {
  return Counter(g_canDoSets.sets[set], 16);
}

// The mini game's needs (+0x04 and +0x0C), the matings (+0x7C) and the hold count of a set.
int32_t* uiGameCanDoSetGetMinigameNeeded(uint32_t set) {
  return &Counter(g_canDoSets.sets[set], 4);
}

int32_t* uiGameCanDoSetGetMinigameWanted(uint32_t set) {
  return &Counter(g_canDoSets.sets[set], 12);
}

int32_t* uiGameCanDoSetGetMatings(uint32_t set) {
  return &Counter(g_canDoSets.sets[set], 124);
}

int32_t* uiGameCanDoSetGetHoldCount(uint32_t set) {
  return &g_canDoSets.sets[set].holdCount;
}

// The credits' two counts of a player's set: +0x4C for 0, the hold count for 1.
int32_t* uiGameCanDoSetsGetCount(uint32_t player, uint32_t which) {
  return &Counter(g_canDoSets.sets[player], which == 0 ? 76u : kCanDoTotal);
}

// The shop's counts of a set: +0xB4 and the hold count.
int32_t& uiGameCanDoSetShopCount(uint32_t set) {
  return Counter(g_canDoSets.sets[set], 180);
}

int32_t& uiGameCanDoSetShopCountToo(uint32_t set) {
  return g_canDoSets.sets[set].holdCount;
}

// The slot machine's inlined hold of counter +0xCC (uiGameCanDoReleaseCC undoes it), for sets 0 and 1.
void uiGameCanDoHoldCC() {
  const int32_t set = g_canDoSets.currentSet;
  if (set != 0 && set != 1) {
    return;
  }
  Counter(g_canDoSets.sets[set], 204) += 1;
  g_canDoSets.sets[set].holdCount += 1;
}

// uiGameCanDoReleaseForScene28 (name proposed): a hold of counter +0x28 released for the scene.
void uiGameCanDoReleaseForScene28(app::appScene_s* scene) {
  ReleaseCanDoForScene(scene, 40);
}
DETIP_NATIVE(sub_825AEFE0, uiGameCanDoReleaseForScene28);

// uiGameCanDoRelease34 (name proposed): a hold of counter +0x34 released.
void uiGameCanDoRelease34() {
  ReleaseCanDo(52);
}
DETIP_NATIVE(sub_825AF050, uiGameCanDoRelease34);

// uiGameCanDoRelease64 (name proposed): a hold of counter +0x64 released.
void uiGameCanDoRelease64() {
  ReleaseCanDo(100);
}
DETIP_NATIVE(sub_825AF0A8, uiGameCanDoRelease64);

// uiGameCanDoRelease68 (name proposed): a hold of counter +0x68 released.
void uiGameCanDoRelease68() {
  ReleaseCanDo(104);
}
DETIP_NATIVE(sub_825AF100, uiGameCanDoRelease68);

// uiGameSetDefaultInMenuCanDos: the in menu hold (+0x80) released.
void uiGameSetDefaultInMenuCanDos() {
  ReleaseCanDo(128);
}
DETIP_NATIVE(sub_825AF158, uiGameSetDefaultInMenuCanDos);

// uiGameCanDoReleaseForScene88 (name proposed): a hold of counter +0x88 released for the scene.
void uiGameCanDoReleaseForScene88(app::appScene_s* scene) {
  ReleaseCanDoForScene(scene, 136);
}
DETIP_NATIVE(sub_825AF1B0, uiGameCanDoReleaseForScene88);

// uiGameCanDoRelease90 (name proposed): a hold of counter +0x90 released.
void uiGameCanDoRelease90() {
  ReleaseCanDo(144);
}
DETIP_NATIVE(sub_825AF220, uiGameCanDoRelease90);

// uiGameCanDoRelease9C (name proposed): a hold of counter +0x9C released.
void uiGameCanDoRelease9C() {
  ReleaseCanDo(156);
}
DETIP_NATIVE(sub_825AF278, uiGameCanDoRelease9C);

// uiGameCanDoReleaseCC (name proposed): a hold of counter +0xCC released.
void uiGameCanDoReleaseCC() {
  ReleaseCanDo(204);
}
DETIP_NATIVE(sub_825AF2D0, uiGameCanDoReleaseCC);

// uiGameIsOnlyHeldForCursor (name proposed): whether every hold of the current set is counter +0x40's and the
// player's cursor (the main cursor for a nonzero player, else the couch cursor) is in marker states 12 to 14.
int32_t uiGameIsOnlyHeldForCursor(uint32_t player) {
  const int32_t total = CanDo(kCanDoTotal);
  if (total <= 0 || total != CanDo(64)) {
    return 0;
  }
  const cursor::cursorInst_s* cursor = TopGardenCursor(player == 0);
  if (cursor == nullptr) {
    return 0;
  }
  const int32_t mode = CursorMode(cursor);
  if (mode < kMarkerHeldFirst) {
    return 0;
  }
  return mode <= kMarkerHeldLast ? 1 : 0;
}
DETIP_NATIVE(sub_825AF328, uiGameIsOnlyHeldForCursor);

// uiGameIsSceneBusy(cursor) (name proposed): whether the cursor is busy: one of its five busy locks is set, it owns the
// pip or the scene of id 78, or the house border says so for its couch flag.
int32_t uiGameIsSceneBusy(cursor::cursorInst_s* cursor) {
  const cursor::cursorLocks_s& locks = cursor->locks;
  if (locks.talk != 0 || locks.screen != 0 || locks.unknown_3816 != 0 || locks.hijacked != 0 || locks.unknown_3824 != 0) {
    return 1;
  }
  const void* self = cursor;
  if (static_cast<const void*>(uiGameGetScene456Instance()) == self) {
    return 1;
  }
  if (static_cast<const void*>(uiGameGetScene312Instance()) == self) {
    return 1;
  }
  return uiGameIsScene464Shown(static_cast<uint32_t>(cursor->couch)) != 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AFBD0, uiGameIsSceneBusy);

// uiGameIsAlertBlocked (name proposed): whether any of the counters +0x78, +0x38, +0x7C, +0x14 and +0xAC holds.
int32_t uiGameIsAlertBlocked() {
  if (CanDo(120) > 0 || CanDo(56) > 0 || CanDo(124) > 0 || CanDo(20) > 0) {
    return 1;
  }
  return CanDo(172) > 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825B0528, uiGameIsAlertBlocked);

// uiGameGetCanDoMateMiniGame(secondPlayer): 1 unless the player's cursor (the couch cursor for a nonzero player, else
// the main cursor) is idle, can open its tools, and its marker is in state 1.
uint32_t uiGameGetCanDoMateMiniGame(uint32_t secondPlayer) {
  cursor::cursorInst_s* cursor = TopGardenCursor(secondPlayer != 0);
  if (cursor == nullptr) {
    return 1;
  }
  if (cursor::cursorInstIsBusy(cursor) != 0) {
    return 1;
  }
  if (cursor::cursorInstCanOpenTools(cursor) == 0) {
    return 1;
  }
  return CursorMode(cursor) == kMarkerMateReady ? 0u : 1u;
}
DETIP_NATIVE(sub_825B08F8, uiGameGetCanDoMateMiniGame);

// uiGameHold(take) (name proposed): the ui hold count taken (the first taker blends the cutscene in) or released (the
// last releaser blends it out).
void uiGameHold(uint32_t take) {
  if (take != 0) {
    const int32_t count = g_holdCount;
    if (count == 0) {
      scene::sceneCutsceneBlendIn();
    }
    g_holdCount = count + 1;
    return;
  }
  const int32_t count = g_holdCount - 1;
  g_holdCount = count;
  if (count == 0) {
    scene::sceneCutsceneBlendOut();
  }
}
DETIP_NATIVE(sub_825B4748, uiGameHold);

// uiGameIsHeld (name proposed): whether the ui hold count is above 0.
uint32_t uiGameIsHeld() {
  return g_holdCount > 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825B47B0, uiGameIsHeld);

// uiGameGetScene456Instance (name proposed): the owner of the first pip scene (the handle list at +0x1C8 of the
// manager, scene 114).
obj::objInst_s* uiGameGetScene456Instance() {
  return SceneOwner(kScenePip);
}
DETIP_NATIVE(sub_825B47D0, uiGameGetScene456Instance);

// uiGameIsScene456ForOtherUser (name proposed): whether the first pip scene belongs to a user (255 none) other than the
// ui system's.
int32_t uiGameIsScene456ForOtherUser() {
  const uiXuiScene_s* inst = SceneInstance(kScenePip);
  if (inst == nullptr) {
    return 0;
  }
  const uint8_t user = inst->user;
  if (user == 255) {
    return 0;
  }
  return UiUser() != user ? 1 : 0;
}
DETIP_NATIVE(sub_825B4860, uiGameIsScene456ForOtherUser);

// uiGameGetScene312Instance (name proposed): the owner of the first scene of id 78 (the list at +0x138).
obj::objInst_s* uiGameGetScene312Instance() {
  return SceneOwner(kSceneScene78);
}
DETIP_NATIVE(sub_825B4900, uiGameGetScene312Instance);

// uiGameIsScene464Shown(flag) (name proposed): the answer of virtual +0x98 of the first house border scene (the list at
// +0x1D0; for a zero flag, whether that answer is 0); 0 when there is none.
uint32_t uiGameIsScene464Shown(uint32_t flag) {
  uiXuiScene_s* inst = SceneInstance(kSceneHouseBorder);
  if (inst == nullptr) {
    return 0;
  }
  const uint32_t result = inst->vtable->getField468(inst);
  if (flag != 0) {
    return result;
  }
  return result == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825B4990, uiGameIsScene464Shown);

// IngameAlertsBar::GetObjectFromHandle(handle): the alerts bar object of the XUI handle.
IngameAlertsBar_s* IngameAlertsBar__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<IngameAlertsBar_s*>(ObjectOfClass(handle, g_alertsBarClass, u"IngameAlertsBar"));
}
DETIP_NATIVE(sub_825B37D0, IngameAlertsBar__GetObjectFromHandle);

// Credits::GetObjectFromHandle(handle): the credits object of the XUI handle.
Credits_s* Credits__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<Credits_s*>(ObjectOfClass(handle, g_creditsClass, u"Credits"));
}
DETIP_NATIVE(sub_825B3848, Credits__GetObjectFromHandle);

// uiGameIsCursorHeld(player) (name proposed): whether the player's cursor (the couch cursor for a nonzero player, else
// the main cursor) or its partner cursor is busy (+0xEC4). Without a partner the cursor's own word is answered as it
// is.
uint32_t uiGameIsCursorHeld(uint32_t player) {
  cursor::cursorInst_s* cursor = TopGardenCursor(player != 0);
  if (cursor == nullptr) {
    return 0;
  }
  const cursor::cursorInst_s* partner = cursor::cursorInstGetPartnerCursor(cursor);
  if (partner == nullptr) {
    return static_cast<uint32_t>(cursor->locks.busy);
  }
  if (cursor->locks.busy != 0) {
    return 1;
  }
  return partner->locks.busy != 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825B09B0, uiGameIsCursorHeld);

// uiGameCanDoCursorAction(player) (name proposed): whether the cursor may act. Holds besides counter +0x04's let it
// only when its cursor is held or every hold is counter +0x0C's; or, for a nonzero player, when the player is in a
// menu, counter +0x3C holds or the holds are only the cursor's; or, for player 0, when only the helper holds, or the
// holds are only the cursor's while the player is not in a menu. Then the mate mini game must not be possible.
uint32_t uiGameCanDoCursorAction(uint32_t player) {
  const auto allowed = [player]() {
    if (TotalLessCounter4(CurrentSet()) == 0) {
      return true;
    }
    if (player != 0) {
      if (uiGameIsCursorHeld(1) != 0 || OnlyHeldBy12()) {
        return true;
      }
      return support::supportPinataMsg_Send_QueryPlayerActivity() == kActivityInMenu || CanDo(60) > 0 || uiGameIsOnlyHeldForCursor(player) != 0;
    }
    if (uiGameIsCursorHeld(0) != 0 || OnlyHeldBy12() || uiGameIsHeldOnlyByHelper() != 0) {
      return true;
    }
    return uiGameIsOnlyHeldForCursor(0) != 0 && support::supportPinataMsg_Send_QueryPlayerActivity() != kActivityInMenu;
  };
  if (!allowed()) {
    return 0;
  }
  return uiGameGetCanDoMateMiniGame(player) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825AF3F0, uiGameCanDoCursorAction);

// uiGameCanDoButtonMenuAction(player) (name proposed): whether the button menu may act for the player: holds besides
// counter +0x04's let it only when the player's cursor is held, every hold is counter +0x0C's or +0x40's, or only the
// helper holds; and then no counter +0x58 hold may be on. The set is read again after the cursor query, as the
// original does.
int32_t uiGameCanDoButtonMenuAction(uint32_t player) {
  if (TotalLessCounter4(CurrentSet()) == 0) {
    return CanDo(88) > 0 ? 0 : 1;
  }
  const uint32_t held = uiGameIsCursorHeld(player);
  const uiGameCanDoSet_s& now = CurrentSet();
  if (held == 0) {
    const int32_t total = now.holdCount;
    const bool onlyListed = total > 0 && (total == Count(now, 12) || total == Count(now, 64));
    if (!onlyListed && uiGameIsHeldOnlyByHelper() == 0) {
      return 0;
    }
  }
  return Count(now, 88) > 0 ? 0 : 1;
}
DETIP_NATIVE(sub_825AF558, uiGameCanDoButtonMenuAction);

// uiGameCanDoButtonMenuPress (name proposed): whether a button menu press may go through. Never while the happy meter's
// events are frozen and not held. Holds besides counter +0x04's let it through when every hold is counter +0x0C's,
// when counter +0x10 holds alongside +0x0C or +0x2C, or when only the helper holds; else only when every hold is
// counter +0x10's or counter +0xB4 or +0xB8 is on, and then without a counter +0x58 hold.
int32_t uiGameCanDoButtonMenuPress() {
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0 && entity::entityBodyPinataGetHappyMeterEventsHeld() == 0) {
    return 0;
  }
  const uiGameCanDoSet_s& set = CurrentSet();
  const int32_t total = set.holdCount;
  if (TotalLessCounter4(set) == 0) {
    return 1;
  }
  if (Count(set, 12) > 0) {
    if (total > 0 && total == Count(set, 12)) {
      return 1;
    }
    if (Count(set, 16) > 0) {
      return 1;
    }
  }
  if (Count(set, 44) > 0) {
    if (uiGameIsHeldOnlyByHelper() != 0) {
      return 1;
    }
    if (Count(set, 16) > 0) {
      return 1;
    }
  }
  if (!(total > 0 && total == Count(set, 16)) && Count(set, 180) == 0 && Count(set, 184) == 0) {
    return 0;
  }
  return Count(set, 88) > 0 ? 0 : 1;
}
DETIP_NATIVE(sub_825AF630, uiGameCanDoButtonMenuPress);

// uiGameCanDoCreateSecondCursor (name proposed): whether a second cursor may join. While the happy meter's events are
// held, only when counters +0x9C, +0x98, +0x60 and +0x4C are all clear; else holds besides counter +0x04's let it only
// when the main cursor is held, every hold is counter +0x0C's, or the player is in a menu.
uint32_t uiGameCanDoCreateSecondCursor() {
  if (entity::entityBodyPinataGetHappyMeterEventsHeld() != 0) {
    const uiGameCanDoSet_s& set = CurrentSet();
    if (Count(set, 156) != 0 || Count(set, 152) != 0 || Count(set, 96) != 0) {
      return 0;
    }
    return Count(set, 76) == 0 ? 1u : 0u;
  }
  if (TotalLessCounter4(CurrentSet()) == 0) {
    return 1;
  }
  if (uiGameIsCursorHeld(0) != 0) {
    return 1;
  }
  if (OnlyHeldBy12()) {
    return 1;
  }
  return support::supportPinataMsg_Send_QueryPlayerActivity() == kActivityInMenu ? 1u : 0u;
}
DETIP_NATIVE(sub_825AF750, uiGameCanDoCreateSecondCursor);

// uiGameCanShowAvatarDisplay (name proposed): whether the avatar display shows: none of ten counters may hold; with
// counter +0xB4 on in either set, only while a cursor is held and counter +0x18 is clear; else only with counters
// +0x14 and +0xDC clear.
uint32_t uiGameCanShowAvatarDisplay() {
  const uiGameCanDoSet_s& set = CurrentSet();
  for (const uint32_t counter : {8u, 152u, 168u, 108u, 112u, 156u, 164u, 4u, 60u, 16u}) {
    if (Count(set, counter) > 0) {
      return 0;
    }
  }
  if (Count(g_canDoSets.sets[0], 180) != 0 || Count(g_canDoSets.sets[1], 180) != 0) {
    if (uiGameIsCursorHeld(0) == 0 && uiGameIsCursorHeld(1) == 0) {
      return 0;
    }
    return CanDo(24) == 0 ? 1u : 0u;
  }
  if (Count(set, 20) != 0) {
    return 0;
  }
  return Count(set, 220) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825AF860, uiGameCanShowAvatarDisplay);

// uiGameIsFreeForFirstCursor (name proposed): whether nothing holds the main cursor back: no couch cursor, the happy
// meter not frozen, and the holds less counters +0x54 and +0x04 (and, when counter +0xB0 or +0x24 holds, less
// counters +0xB8, +0xDC, +0xB4, +0x14, +0x24 and +0xB0) come to 0.
int32_t uiGameIsFreeForFirstCursor() {
  const uiGameCanDoSet_s& set = CurrentSet();
  uint32_t left = static_cast<uint32_t>(set.holdCount);
  if (TopGardenCursor(true) != nullptr) {
    return 0;
  }
  if (support::supportPinataGetHappyMeterEventsFrozen() != 0) {
    return 0;
  }
  const int32_t held176 = Count(set, 176);
  if (held176 > 0 || Count(set, 36) > 0) {
    for (const uint32_t counter : {184u, 220u, 180u, 20u, 36u}) {
      left -= static_cast<uint32_t>(Count(set, counter));
    }
    left -= static_cast<uint32_t>(held176);
  }
  left -= static_cast<uint32_t>(Count(set, 84));
  left -= static_cast<uint32_t>(Count(set, 4));
  return left == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AF9B0, uiGameIsFreeForFirstCursor);

// uiGameCanShowBagButton(withCounter0) (name proposed): with a cursor held, whether counter +0x10 is clear; else
// whether the holds less counters +0x24, +0x54 and +0x0C (and, asked and counter +0x00 holding, less counters +0x88,
// +0x50 and +0x00) come to 0.
int32_t uiGameCanShowBagButton(uint32_t withCounter0) {
  if (uiGameIsCursorHeld(0) != 0 || uiGameIsCursorHeld(1) != 0) {
    return CanDo(16) == 0 ? 1 : 0;
  }
  const uiGameCanDoSet_s& set = CurrentSet();
  uint32_t left = static_cast<uint32_t>(set.holdCount);
  const int32_t held0 = Count(set, 0);
  if (withCounter0 != 0 && held0 != 0) {
    left = left - static_cast<uint32_t>(Count(set, 136)) - static_cast<uint32_t>(Count(set, 80)) - static_cast<uint32_t>(held0);
  }
  left = left - static_cast<uint32_t>(Count(set, 36)) - static_cast<uint32_t>(Count(set, 84)) - static_cast<uint32_t>(Count(set, 12));
  return left == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AFAD8, uiGameCanShowBagButton);

// uiGameCanShowButtonMenu (name proposed): whether the button menu shows: always while the xui system has a scene that
// takes the messages (+0x60) or there is no couch cursor; never with counters +0xD4, +0xC0 or +0x64 on, or when every
// hold is counter +0x9C's while the pip is another user's; else unless the couch cursor is busy. The xui system is not
// tested, as in the original.
int32_t uiGameCanShowButtonMenu() {
  if (static_cast<int32_t>(XuiSystem()->unknown_60) != -1) {
    return 1;
  }
  const uiGameCanDoSet_s& set = CurrentSet();
  if (Count(set, 212) > 0 || Count(set, 192) > 0 || Count(set, 100) > 0) {
    return 0;
  }
  cursor::cursorInst_s* cursor = TopGardenCursor(true);
  if (cursor == nullptr) {
    return 1;
  }
  const int32_t total = set.holdCount;
  if (total > 0 && total == Count(set, 156) && uiGameIsScene456ForOtherUser() != 0) {
    return 0;
  }
  return uiGameIsSceneBusy(cursor) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AFC68, uiGameCanShowButtonMenu);

// uiGameCanShowGuideText (name proposed): whether the guide text shows: none of fourteen counters may hold, and
// counter +0xDC only together with +0xB8.
int32_t uiGameCanShowGuideText() {
  const uiGameCanDoSet_s& set = CurrentSet();
  for (const uint32_t counter : {168u, 16u, 156u, 204u, 152u, 120u, 132u, 236u, 32u, 52u, 56u, 140u, 8u, 188u}) {
    if (Count(set, counter) > 0) {
      return 0;
    }
  }
  if (Count(set, 220) > 0 && Count(set, 184) == 0) {
    return 0;
  }
  return 1;
}
DETIP_NATIVE(sub_825B02A8, uiGameCanShowGuideText);

// uiGameCanShowAlerts (name proposed): whether the alerts show: twenty counters all clear.
uint32_t uiGameCanShowAlerts() {
  const uiGameCanDoSet_s& set = CurrentSet();
  for (const uint32_t counter : {84u, 120u, 56u, 92u, 124u, 152u, 8u, 52u, 32u, 156u, 236u, 148u, 20u, 168u, 64u, 200u, 208u, 40u, 240u}) {
    if (Count(set, counter) != 0) {
      return 0;
    }
  }
  return Count(set, 224) == 0 ? 1u : 0u;
}
DETIP_NATIVE(sub_825B03C8, uiGameCanShowAlerts);

// uiGameIsHeldForTopGarden (name proposed): whether counter +0x2C holds with nine others clear, and the top most garden
// scene is the drawn one (the scene of the app's really active unit).
uint32_t uiGameIsHeldForTopGarden() {
  const uiGameCanDoSet_s& set = CurrentSet();
  if (Count(set, 44) <= 0) {
    return 0;
  }
  for (const uint32_t counter : {16u, 80u, 92u, 120u, 124u, 152u, 200u}) {
    if (Count(set, counter) != 0) {
      return 0;
    }
  }
  if (Count(set, 20) > 0 || Count(set, 132) != 0) {
    return 0;
  }
  if (garden::gardenMainGetTopMostGardenScene() == nullptr) {
    return 0;
  }
  const app::appSceneUnit_s* unit = app::appSceneGetWorkspace()->reallyActiveScene;
  const app::appScene_s* drawn = unit != nullptr ? unit->scene.get() : nullptr;
  return garden::gardenMainGetTopMostGardenScene() == drawn ? 1u : 0u;
}
DETIP_NATIVE(sub_825B0598, uiGameIsHeldForTopGarden);

// uiGameClearCanDoSet(second) (name proposed): every counter of the first or the second set cleared, its total too.
// (The original also spills a few of its addresses below its stack pointer on the way; nothing reads them.)
void uiGameClearCanDoSet(uint32_t second) {
  g_canDoSets.sets[second != 0 ? 1 : 0] = {};
}
DETIP_NATIVE(sub_825B06A8, uiGameClearCanDoSet);

// uiGameGetButtonMenuProxy: the button menu's proxy (+0x278), null without a button menu.
XuiButtonMenuProxy_s* uiGameGetButtonMenuProxy() {
  uiXuiHandleManager_s* manager = nullptr;
  const uint32_t handle = SceneHandle(kSceneButtonMenu, manager);
  if (handle == kNoHandle) {
    return nullptr;
  }
  return ButtonMenu__GetObjectFromHandle(uiXuiHandleManagerGetObj(manager, handle))->proxy;
}
DETIP_NATIVE(sub_825B38C0, uiGameGetButtonMenuProxy);

// uiGameClearAllButtonFlashes: the button menu's flashing commands cleared (the list's end back at its start).
void uiGameClearAllButtonFlashes() {
  const XuiButtonMenuProxy_s* proxy = uiGameGetButtonMenuProxy();
  if (proxy == nullptr) {
    return;
  }
  ds::dsList2_s* list = ButtonMenuOfProxy(proxy)->storyActions;
  list->listSize = 0;
  list->top = list->base;
}
DETIP_NATIVE(sub_825B3950, uiGameClearAllButtonFlashes);

// uiGameFlashButton(command, manuallyClearFlash): the command added to the button menu's flashing commands.
void uiGameFlashButton(uint32_t command, uint32_t manuallyClearFlash) {
  const XuiButtonMenuProxy_s* proxy = uiGameGetButtonMenuProxy();
  if (proxy == nullptr) {
    return;
  }
  auto* entry = static_cast<uiGameButtonFlash_s*>(ds::dsList2Insert(ButtonMenuOfProxy(proxy)->storyActions));
  entry->command = command;
  entry->manuallyClearFlash = manuallyClearFlash;
}
DETIP_NATIVE(sub_825B39A0, uiGameFlashButton);

// uiGameFlashButtonStop(command): the command's first entry taken off the button menu's flashing commands.
void uiGameFlashButtonStop(uint32_t command) {
  const XuiButtonMenuProxy_s* proxy = uiGameGetButtonMenuProxy();
  if (proxy == nullptr) {
    return;
  }
  uiButtonMenu_s* menu = ButtonMenuOfProxy(proxy);
  const ds::dsList2_s* list = menu->storyActions;
  auto* entry = reinterpret_cast<uiGameButtonFlash_s*>(list->base.get());
  const auto* top = reinterpret_cast<const uiGameButtonFlash_s*>(list->top.get());
  for (; entry != top; ++entry) {
    if (static_cast<int32_t>(command) == static_cast<int32_t>(entry->command)) {
      ds::dsList2RemoveBlock(menu->storyActions, entry);
      return;
    }
  }
}
DETIP_NATIVE(sub_825B3A08, uiGameFlashButtonStop);

// uiGameShowSpeechBubble(cursor, text, kind, avatar, closed, ui, extra, a, remember): the speech bubble scene opened
// over the avatar for the cursor's player, with the phrase's speech text, the optional settings and the closed
// callback (meSpeechBubbleClosed, whatever `closed` is) with `ui` as its context. Asked to remember a line of the
// character 383, the phrase's name goes into the player's said phrases (at most 50, the oldest let go), unless it is
// there already. The original answers what its last call left in r3: the bubble's handle, or after the remembering 1
// for a phrase already said and 0 for one added; natively the same, and 0 without the xui system (the original leaves
// the cursor there).
uint32_t uiGameShowSpeechBubble(cursor::cursorInst_s* cursor, const char* text, uint32_t kind, avatar::avatarInst_s* avatar, [[maybe_unused]] uiSpeechBubbleClosedFunc closed, void* ui, const uiXuiClassSpeechBubbleParams_s* extra, [[maybe_unused]] uint32_t a, uint32_t remember) {
  constexpr int32_t kSaidCharacter = 383;
  constexpr uint16_t kSaidLimit = 50;
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return 0;
  }
  SpeechBubbleInit_s init;
  gl::glMemClear1(&init, 0, sizeof(init));
  init.finishedContext = ui;
  init.canGetFocus = kind;
  init.followTalker = 1;
  init.pointAtTalker = 1;
  init.timelineFrame = -1;
  init.finished = SpeechBubbleFinished;
  init.talker = avatar;
  init.unknown_54 = 0;
  init.allowBackButton = 1;
  init.alignRight = cursor->couch;
  init.unknown_64 = cursor::cursorInstGetUserIndex(cursor);
  pinataactor::pinataactorSpeechPhrase_s* said = pinataactor::pinataactorSpeechPhraseInit(text);
  // The aid of the phrase's text is the first field of its asset.
  const char* name = said->data->text.c_str();
  init.phrase = said;
  init.control.text = uiLocTextGetText(name, "speech", "0");
  if (extra != nullptr) {
    init.hasParams = 1;
    std::memcpy(init.params, extra, sizeof(init.params));
  }
  const uint32_t handle = OpenScene(system, kSceneSpeechBubble, &init, init.unknown_64, cursor);
  if (remember == 0) {
    return handle;
  }
  if (avatar->_pinata.tag != kSaidCharacter) {
    return handle;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  ds::dsList2_s* list = &player->profile->conversations->speechbubbleItems;
  auto* first = reinterpret_cast<uiGameSaidPhrase_s*>(list->base.get());
  const auto* top = reinterpret_cast<const uiGameSaidPhrase_s*>(list->top.get());
  for (const uiGameSaidPhrase_s* entry = first; entry < top; ++entry) {
    if (entry->tag == kSaidCharacter) {
      const int32_t equal = asset::assetIdIsEqual(name, entry->name);
      if (equal != 0) {
        return static_cast<uint32_t>(equal);
      }
    }
  }
  if (list->listSize == kSaidLimit) {
    ds::dsList2RemoveBlock(list, first);
  }
  auto* entry = static_cast<uiGameSaidPhrase_s*>(ds::dsList2Insert(list));
  CopyName(entry->name, sizeof(entry->name), name);
  entry->tag = kSaidCharacter;
  return 0;
}
DETIP_NATIVE(sub_825B3A98, uiGameShowSpeechBubble);

// uiGameGotoFrontendEx(push): back to the front end: a session in mode 2 goes to mode 3, a running profile is let go
// (mode 0) unless tag 103 is usable; then the "newFrontend" scene is pushed (playing and active), or loaded alone when
// not pushed.
void uiGameGotoFrontendEx(uint32_t push) {
  uint8_t aid[asset::kAidSize];
  if (game::gameSessionGetMode() == 2) {
    game::meGameSessionSetMode(3);
  }
  const int32_t usable = support::supportPinataTagIsUsable(kTagFrontendProfile);
  if (usable == 0 && game::gameProfileGetWorkspace()->mode != 0) {
    game::meGameProfileSetMode(static_cast<uint32_t>(usable));
  }
  game::gameAssetRefGetAid(kNewFrontendName, aid);
  if (push == 0) {
    // appSceneLoad takes the aid as its label (it looks the aid's name up); stage 1 passes two more words it ignores.
    app::appSceneLoad(reinterpret_cast<const char*>(aid), kAppSceneFrontend);
    return;
  }
  PushScene(aid, kAppSceneFrontend, 0, 1);
}
DETIP_NATIVE(sub_825B3CA0, uiGameGotoFrontendEx);

// uiGameShowButtonMenu(list, show): the first scene of a scene id shown or hidden.
void uiGameShowButtonMenu(uint32_t list, uint32_t show) {
  const uiXuiScene_s* inst = SceneInstance(list);
  if (inst == nullptr) {
    return;
  }
  uiXuiElementSetShow(inst->handle, show);
}
DETIP_NATIVE(sub_825B3DE8, uiGameShowButtonMenu);

// uiGameShowCutsceneRemoteCamera(scene, owner, cutscene, cue, volume, canLeave, done, context, binoculars, unused,
// text, closes, castTag, tagKind): the cutscene remote camera scene (33) created with its init data for the ui user
// and navigated to first under the root canvas. Returns its handle, -1 without the xui system.
uint32_t uiGameShowCutsceneRemoteCamera(app::appScene_s* scene, void* owner, const uint8_t* cutscene, const char* cue, float volume, uint32_t canLeave, uiCutsceneDoneFunc done, void* context, uint32_t binoculars, [[maybe_unused]] uint32_t unused, const char16_t* text, uint32_t closes, int32_t castTag, uint32_t tagKind) {
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return kNoHandle;
  }
  uiGameCutsceneCameraInit_s init = {};
  const uint32_t user = UiUser() & 0xFFu;
  uiXuiSceneCreateInit_s info = {};
  init.volume = volume;
  info.user = static_cast<uint8_t>(user);
  init.text = text;
  init.scene = scene;
  init.cutscene = cutscene;
  init.cue = cue;
  init.binoculars = binoculars;
  init.tagKind = tagKind;
  init.castTag = castTag;
  init.camera.done = done;
  init.camera.context = context;
  init.camera.canLeave = canLeave;
  init.camera.closes = closes;
  info.parent = kNoHandle;
  info.data = &init;
  info.owner = static_cast<obj::objInst_s*>(owner);
  info.rendersToTexture = 0;
  uiXuiHandle created = 0;
  const uint32_t handle = XuiSystem_c__CreateScene(system, kSceneCutsceneCamera, &created, &info, 0, 0);
  const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, handle);
  uiXuiSceneNavigateFirst(system->root, object, user);
  return handle;
}
DETIP_NATIVE(sub_825B3E80, uiGameShowCutsceneRemoteCamera);

// uiGameShowMateRemoteCamera(owner, mateA, mateB, tag, canLeave, unused8, unused9, closes, house, viewing, alone): the
// mate remote camera scene (35) opened with its init data. Returns its handle, -1 without the xui system.
uint32_t uiGameShowMateRemoteCamera(void* owner, avatar::avatarInst_s* mateA, avatar::avatarInst_s* mateB, int32_t tag, uint32_t canLeave, [[maybe_unused]] uint32_t unused8, [[maybe_unused]] uint32_t unused9, uint32_t closes, avatar::avatarInst_s* house, uint32_t viewing, uint32_t alone) {
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return kNoHandle;
  }
  uiGameMateCameraInit_s init = {};
  init.mateA = mateA;
  init.house = house;
  init.alone = alone;
  init.mateB = mateB;
  init.tag = tag;
  init.viewing = viewing;
  init.camera.done = nullptr;
  init.camera.context = nullptr;
  init.camera.canLeave = canLeave;
  init.camera.closes = closes;
  return OpenScene(system, kSceneMateCamera, &init, UiUser(), owner);
}
DETIP_NATIVE(sub_825B3FA0, uiGameShowMateRemoteCamera);

// uiGameShowFightRemoteCamera(owner, fighterA, fighterB): the fight remote camera scene (34) opened with its init data
// (the binoculars shown, closing on its own). Returns its handle, -1 without the xui system.
uint32_t uiGameShowFightRemoteCamera(void* owner, avatar::avatarInst_s* fighterA, avatar::avatarInst_s* fighterB) {
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return kNoHandle;
  }
  uiGameFightCameraInit_s init = {};
  init.fighterA = fighterA;
  init.fighterB = fighterB;
  init.binoculars = 1;
  init.camera.closes = 1;
  init.camera.done = nullptr;
  init.camera.context = nullptr;
  init.camera.canLeave = 0;
  return OpenScene(system, kSceneFightCamera, &init, UiUser(), owner);
}
DETIP_NATIVE(sub_825B4068, uiGameShowFightRemoteCamera);

// uiGameShowSaving(owner): the saving scene (145) opened. Returns its handle. The xui system is not tested, as in the
// original.
uint32_t uiGameShowSaving(void* owner) {
  return OpenScene(XuiSystem(), kSceneSaving, nullptr, UiUser(), owner);
}
DETIP_NATIVE(sub_825B4118, uiGameShowSaving);

// uiGameCloseSaving(handle): the saving scene of the handle asked to close, unless the handle is -1.
void uiGameCloseSaving(uint32_t handle) {
  if (handle == kNoHandle) {
    return;
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(XuiSystem()->handleManager, handle);
  auto* saving = static_cast<Saving_s*>(ObjectOfClass(object, g_savingClass, u"Saving"));
  saving->closeRequested = 1;
}
DETIP_NATIVE(sub_825B4170, uiGameCloseSaving);

// uiGamePlayBackScene(unused, handle) (name proposed): the scene of the handle, when there is one, played back from its
// transition.
void uiGamePlayBackScene([[maybe_unused]] uint32_t unused, uint32_t handle) {
  if (handle == kNoHandle) {
    return;
  }
  const uiXuiHandle scene = uiXuiHandleManagerGetObj(XuiSystem()->handleManager, handle);
  if (scene == 0) {
    return;
  }
  uiXuiSceneInterruptTransitions(scene);
  uiXuiScenePlayBackFromTransition(scene);
}
DETIP_NATIVE(sub_825B4210, uiGamePlayBackScene);

// uiGameShowPipEx(owner, speaker, keepOpen, cancelOpen, aid, args, closed, context, switchToJournal, keepActions,
// extraActions, user, cutscene): the pip scene (114) opened with its init data for the user given (the ui user for -1;
// any user other than the ui's and 255 warns on the subject line first). The init data notes whether the owner is the
// couch cursor of the xui system's scene. Returns its handle, -1 without the xui system.
uint32_t uiGameShowPipEx(void* owner, uint32_t speaker, uint32_t keepOpen, uint32_t cancelOpen, const uint8_t* aid, uiLocTextArgList_s* args, uiGamePipClosedFunc closed, void* context, uint32_t switchToJournal, uint32_t keepActions, uint32_t extraActions, uint32_t user, uint32_t cutscene) {
  constexpr uint32_t kPipWord204 = 22;
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return kNoHandle;
  }
  uiGamePipInit_s init;
  init.finished = nullptr;
  std::memset(reinterpret_cast<uint8_t*>(&init) + sizeof(init.finished), 0, sizeof(init) - sizeof(init.finished));
  init.keepOpen = keepOpen;
  init.cancelOpen = cancelOpen;
  init.closed = closed;
  init.closedContext = context;
  init.pipAid = aid;
  init.args = args;
  init.slot = 0;
  init.speaker = speaker;
  init.switchToJournal = switchToJournal;
  init.keepActions = keepActions;
  init.unknown_B0 = 1;
  init.unknown_B4 = 0;
  init.extraActions = extraActions;
  init.noActions = 0;
  init.owner = owner;
  uint32_t second = 0;
  if (owner != nullptr) {
    const cursor::cursorInst_s* couch = GardenCursor(system->scene, true);
    second = owner == static_cast<const void*>(couch) ? 1u : 0u;
  }
  init.secondPlayer = second;
  init.unknown_CC = kPipWord204;
  init.cutscene = cutscene;
  const int32_t wanted = static_cast<int32_t>(user);
  if (wanted != 255 && UiUser() != user && wanted != -1) {
    uiGameAddSubjectLineWarning();
  }
  const uint32_t opener = wanted == -1 ? UiUser() : user;
  return OpenScene(system, kScenePip, &init, opener, owner, kPipOpenExtra);
}
DETIP_NATIVE(sub_825B4268, uiGameShowPipEx);

// uiGameShowCredits(user): the credits scene shown (once more in the show count), and hidden for a new user while it
// is still opening (state under 2).
void uiGameShowCredits(uint32_t user) {
  const uiXuiHandle object = LiveSceneObject(kSceneCredits);
  if (object == 0) {
    return;
  }
  Credits_s* credits = Credits__GetObjectFromHandle(object);
  const uint32_t count = g_creditsShowCount + 1;
  credits->shown = 1;
  g_creditsShowCount = count;
  if (static_cast<int32_t>(user) != static_cast<int32_t>(credits->base.localPlayer) && static_cast<uint32_t>(credits->base.scene.state) < 2) {
    credits->base.scene.vtable->hide(&credits->base.scene);
  }
  credits->base.localPlayer = user;
}
DETIP_NATIVE(sub_825B43D8, uiGameShowCredits);

// uiGameCloseCredits: one show of the credits scene less; the last one marks it not shown.
void uiGameCloseCredits() {
  const uiXuiHandle object = LiveSceneObject(kSceneCredits);
  if (object == 0) {
    return;
  }
  Credits_s* credits = Credits__GetObjectFromHandle(object);
  const uint32_t count = g_creditsShowCount - 1;
  g_creditsShowCount = count;
  if (count == 0) {
    credits->shown = 0;
  }
}
DETIP_NATIVE(sub_825B44D0, uiGameCloseCredits);

// uiGameSetCreditsSaving(on) (name proposed): the saving notice of the credits scene counted on, or off; the last off
// clears it and gives it 3 seconds more.
void uiGameSetCreditsSaving(uint32_t on) {
  constexpr float kSavingTime = 3.0f;
  const uiXuiHandle object = LiveSceneObject(kSceneCredits);
  if (object == 0) {
    return;
  }
  Credits_s* credits = Credits__GetObjectFromHandle(object);
  if (on != 0) {
    credits->saving = 1;
    g_creditsSavingCount += 1;
    return;
  }
  if (credits->saving == 0) {
    return;
  }
  const uint32_t count = g_creditsSavingCount - 1;
  g_creditsSavingCount = count;
  if (count != 0) {
    return;
  }
  credits->saving = 0;
  credits->savingSeconds = kSavingTime;
}
DETIP_NATIVE(sub_825B4588, uiGameSetCreditsSaving);

// uiGameGetImageFromTag(tag, image): the tag's icon aid from its stats; 1 when it is set and exists. Otherwise the
// "no texture" warning texture's aid, and 0.
uint32_t uiGameGetImageFromTag(int32_t tag, uint8_t* image) {
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  if (unit != nullptr) {
    stats::statsCommonGetIconAid(unit->common, image);
    unit->refCount -= 1;
    if (asset::AidIsSet(image) && asset::assetDbExists(image) != 0) {
      return 1;
    }
  } else {
    std::memset(image, 0, asset::kAidSize);
  }
  asset::statsCommonGetStatsAidFromTag("aid_texture_common_notexturewarning", image);
  return 0;
}
DETIP_NATIVE(sub_825B4698, uiGameGetImageFromTag);

// uiGameGetFirstSightingCutscene(tag, cutscene): the tag's first sighting cutscene aid copied out of its stats; 1 when
// it is set. 0 while the just for fun mode plays and the tag has requirement 25. The original copies from guest address
// 2136 and drops a use count at address 8 when the tag has no stats; natively the aid is cleared and no count dropped.
int32_t uiGameGetFirstSightingCutscene(int32_t tag, uint8_t* cutscene) {
  constexpr uint32_t kRequirementFirstSighting = 25;
  if (player::playerInstGetJustForFunFlag() != 0 && requirements::requirementsExist(tag, kRequirementFirstSighting) != 0) {
    return 0;
  }
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  const uint8_t* source = unit != nullptr ? stats::statsCommonGetFirstSightingCutsceneAid(unit->common) : nullptr;
  if (source == nullptr) {
    std::memset(cutscene, 0, asset::kAidSize);
  } else if (cutscene != source) {
    std::memcpy(cutscene, source, asset::kAidSize);
  }
  const int32_t found = asset::AidIsSet(cutscene) ? 1 : 0;
  if (unit != nullptr) {
    unit->refCount -= 1;
  }
  return found;
}
DETIP_NATIVE(sub_825B4A60, uiGameGetFirstSightingCutscene);

// uiGameOpenLoadingBorder: the "loadingBorderScript" scene pushed (playing, ticking when not active, not active).
void uiGameOpenLoadingBorder() {
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kLoadingBorderName, aid);
  PushScene(aid, kAppSceneLoadingBorder, 1, 0);
}
DETIP_NATIVE(sub_825B4B50, uiGameOpenLoadingBorder);

// uiGameGetIngameAllsObj: the owner of the ingame alls scene (+12 of its instance), null without one.
void* uiGameGetIngameAllsObj() {
  return SceneOwner(kSceneIngameAll);
}
DETIP_NATIVE(sub_825B4C30, uiGameGetIngameAllsObj);

// uiGameShowHouseBorder(house, houseTag, cursor) (name proposed): the house border scene (116) opened over the ingame
// alls scene to look inside the house, for the cursor's user (the ui user without a cursor). Returns 1, 0 without the
// xui system.
uint32_t uiGameShowHouseBorder(avatar::avatarInst_s* house, int32_t houseTag, cursor::cursorInst_s* cursor) {
  uiXuiSystem_s* system = XuiSystem();
  if (system == nullptr) {
    return 0;
  }
  uiGameHouseBorderInit_s init;
  gl::glMemClear1(&init, 0, sizeof(init));
  init.house = house;
  init.houseTag = houseTag;
  init.couch = cursor != nullptr ? cursor->couch : 0;
  const uint32_t user = cursor != nullptr ? cursor::cursorInstGetUserIndex(cursor) : UiUser();
  OpenScene(system, kSceneHouseBorder, &init, user, uiGameGetIngameAllsObj());
  return 1;
}
DETIP_NATIVE(sub_825B4CC0, uiGameShowHouseBorder);

// uiGameViewHouseInterior(house, user): unless tag 103 is usable, the splash scene (120) opened over the user's cursor
// (the couch cursor for a user other than the ui's, the main cursor for it or for user 255), or over the ingame alls
// scene without one. Returns 1 when it opened, else 0.
uint32_t uiGameViewHouseInterior(uint32_t house, uint32_t user) {
  if (support::supportPinataTagIsUsable(kTagFrontendProfile) != 0) {
    return 0;
  }
  const uint32_t init = house;
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  void* owner = nullptr;
  if (scene != nullptr) {
    const bool second = user != 255 && UiUser() != user;
    owner = GardenCursor(scene, second);
  }
  uiXuiSystem_s* system = XuiSystem();
  if (owner == nullptr) {
    owner = uiGameGetIngameAllsObj();
  }
  OpenScene(system, kSceneSplash, &init, user, owner);
  return 1;
}
DETIP_NATIVE(sub_825B4D98, uiGameViewHouseInterior);

// uiGameAddSubjectLineWarning: the alerts bar switched from its alerts to the subject line, when the player is on the
// bar and no alert is open.
void uiGameAddSubjectLineWarning() {
  const uiXuiHandle object = LiveSceneObject(kSceneAlertsBar);
  if (object == 0) {
    return;
  }
  IngameAlertsBar_s* bar = IngameAlertsBar__GetObjectFromHandle(object);
  if (bar->onBar == 0 || bar->viewing != 0) {
    return;
  }
  IngameAlertsBar___MeSwitchFromAlertsBar(bar);
}
DETIP_NATIVE(sub_825B4E78, uiGameAddSubjectLineWarning);

namespace {

// The can do counters that keep the button menu away while any is held, unless the holds are one of the combinations
// ButtonMenuAllowedWhileHeld lets through.
constexpr uint32_t kButtonMenuBlockers[] = {8, 144, 148, 156, 236, 168, 104, 52, 56, 16, 240, 216, 196, 68};

bool OwnsPip(const cursor::cursorInst_s* cursor) {
  return static_cast<const void*>(uiGameGetScene456Instance()) == static_cast<const void*>(cursor);
}

// While a blocking counter is held: nonzero when the button menu may show all the same. The cases follow the total of
// holds: when every hold is of counter +0x9C, the cursor must own the pip, hold a screen, or the pip must belong to
// another user; with counter +0x08 held, the cursor's lock at +0xEE8 decides; otherwise the holds must be one of the
// combinations of two, three, five or six holds the game knows.
uint32_t ButtonMenuAllowedWhileHeld(const cursor::cursorInst_s* cursor) {
  const int32_t total = CanDo(kCanDoTotal);
  if (total > 0 && total == CanDo(156)) {
    if (OwnsPip(cursor) || cursor->locks.screen != 0 || uiGameIsScene456ForOtherUser() != 0) {
      return 1;
    }
    return 0;
  }
  if (CanDo(8) > 0) {
    return static_cast<uint32_t>(cursor->locks.unknown_3816);
  }
  switch (total) {
    case 2:
      if (CanDo(64) > 0) {
        if (CanDo(156) > 0) {
          return OwnsPip(cursor) ? 1 : 0;
        }
        if (CanDo(68) <= 0) {
          return 0;
        }
        return static_cast<const void*>(uiGameGetScene312Instance()) == static_cast<const void*>(cursor) ? 1 : 0;
      }
      if (CanDo(240) > 0 && CanDo(136) > 0) {
        return static_cast<uint32_t>(cursor->locks.unknown_3824);
      }
      return CanDo(156) > 0 && CanDo(12) > 0 && OwnsPip(cursor) ? 1 : 0;
    case 3:
      if (CanDo(64) > 0 && CanDo(68) > 0 && CanDo(156) > 0) {
        return OwnsPip(cursor) ? 1 : 0;
      }
      if (CanDo(240) > 0 && CanDo(12) > 0 && CanDo(136) > 0) {
        return static_cast<uint32_t>(cursor->locks.unknown_3824);
      }
      return CanDo(156) > 0 && CanDo(224) > 0 && CanDo(100) > 0 && OwnsPip(cursor) ? 1 : 0;
    case 5:
      return CanDo(0) > 0 && CanDo(156) > 0 && CanDo(80) > 0 && CanDo(108) > 0 && CanDo(136) > 0 && OwnsPip(cursor) ? 1 : 0;
    case 6:
      return CanDo(0) > 0 && CanDo(12) > 0 && CanDo(156) > 0 && CanDo(80) > 0 && CanDo(108) > 0 && CanDo(136) > 0 && OwnsPip(cursor) ? 1 : 0;
    default:
      return 0;
  }
}

}  // namespace

// uiGameShouldShowButtonMenu (name proposed): whether the button menu may show: only while the xui system takes
// messages for every scene and the top most garden has its couch cursor. Blocking can do holds must be a combination
// the menu allows; the main cursor must not be busy, with counter +0x98 free. Then, while counter +0xB4 is held in
// either set, a cursor's busy lock decides; otherwise counter +0x14 (unless the happy meter events are held) lets it
// show when +0x1C is held or the house border says so, and without +0x14 counter +0xDC must be free.
int32_t uiGameShouldShowButtonMenu() {
  if (static_cast<int32_t>(XuiSystem()->unknown_60) != -1) {
    return 0;
  }
  const cursor::cursorInst_s* cursor = TopGardenCursor(true);
  if (cursor == nullptr) {
    return 0;
  }
  cursor::cursorInst_s* otherCursor = TopGardenCursor(false);
  bool blocked = false;
  for (const uint32_t counter : kButtonMenuBlockers) {
    if (CanDo(counter) != 0) {
      blocked = true;
      break;
    }
  }
  if (blocked && ButtonMenuAllowedWhileHeld(cursor) == 0) {
    return 0;
  }
  if (otherCursor != nullptr) {
    if (uiGameIsSceneBusy(otherCursor) != 0 || CanDo(152) != 0) {
      return 0;
    }
  }
  if (Count(g_canDoSets.sets[0], 180) != 0 || Count(g_canDoSets.sets[1], 180) != 0) {
    if (cursor->locks.busy != 0) {
      return 1;
    }
    // Retail quirk: without a main cursor the original reads guest address 0 + 0xEC4; natively that reads as clear.
    if (otherCursor == nullptr || otherCursor->locks.busy == 0) {
      return 0;
    }
    return CanDo(24) != 0 ? 0 : 1;
  }
  if (CanDo(20) > 0 && entity::entityBodyPinataGetHappyMeterEventsHeld() == 0) {
    if (CanDo(28) > 0) {
      return 1;
    }
    return static_cast<int32_t>(uiGameIsScene464Shown(1));
  }
  return CanDo(220) == 0 ? 1 : 0;
}
DETIP_NATIVE(sub_825AFD70, uiGameShouldShowButtonMenu);

namespace {

// The popups of the game profile's modes: their text ids.
constexpr uint32_t kTextSelectProfile = 139;
constexpr uint32_t kTextCreateProfile = 134;
constexpr uint32_t kTextOverwriteProfile = 142;
constexpr uint32_t kTextWrongDevice = 50;
constexpr uint32_t kTextProfileSelected = 258;

// The save game enumeration: every user (stage 1 also passes 1, 4096 and 500, the native enumeration takes no more).
constexpr int32_t kEnumAllUsers = -1;

// The device blade's content: saved games (1), with the flags and the space it asks for.
constexpr uint32_t kContentSavedGame = 1;
constexpr uint32_t kDeviceFlagsSelect = 512;
constexpr uint64_t kDeviceSpaceCreate = 0x400000;

// The save slot the profile saves to and loads from.
constexpr uint32_t kProfileSlot = 1;

void OpenPopup(game::gameProfileWorkspace_s* profile, uint32_t text, game::gameEventPopupFunc callback) {
  game::gameEventCreateButtonsAndPopup(&profile->buttonMenu, &profile->pip, nullptr, text, callback, nullptr);
}

// A popup asking a choice: its callback takes the pip's result and choice too, which the pip passes to every finished
// callback; the popup holds it as a context only callback.
using ProfileChoiceFunc = void (*)(void* context, uint32_t result, uint32_t choice);
void OpenPopup(game::gameProfileWorkspace_s* profile, uint32_t text, ProfileChoiceFunc callback) {
  OpenPopup(profile, text, reinterpret_cast<game::gameEventPopupFunc>(reinterpret_cast<void (*)()>(callback)));
}

// The original also sets r5 to 1, which the callee takes as its third word.
void ClosePopup(game::gameProfileWorkspace_s* profile) {
  game::gameEventDestroyButtonsAndPopup(&profile->buttonMenu, &profile->pip, 1);
}

void ReleaseEnum(game::gameProfileWorkspace_s* profile) {
  fs::fsGameEnumInst_s* inst = profile->fileEnum;
  if (inst != nullptr) {
    fs::fsGameEnumInstRelease(inst);
    profile->fileEnum = nullptr;
  }
}

// The guide's device blade set up for saved games and opened: no device chosen yet, the blade's request filled in (its
// overlapped block cleared after), for the ui system's user when it has none.
void ChooseDevice(uint32_t flags, uint64_t space) {
  fs::fsGameDeviceWorkspace_s* chosen = fs::fsGameDeviceGetWorkspace();
  chosen->deviceId = 0;
  chosen->deviceChanged = 1;
  app::appMainGuideDeviceSelector_s* device = app::appMainGetGuideDeviceSelector();
  device->userIndex = -1;
  device->result = &chosen->deviceId;
  device->wanted = kContentSavedGame;
  device->flags = flags;
  device->bytesRequired = space;
  gl::glMemClear1(&device->overlapped, 0, sizeof(device->overlapped));
  if (device->userIndex == -1) {
    device->userIndex = static_cast<int32_t>(UiUser());
  }
  app::meAppMainGuideSetMode(static_cast<uint32_t>(app::kGuideModeDeviceStart));
}

// What leaving a mode undoes: a popup closed (modes 6 and 7 also let the device a failed load held on to go first); a
// save closed (modes 9 and 13: the file unit released and its file marked to close, then the saving scene closed).
void LeaveProfileMode(game::gameProfileWorkspace_s* profile, int32_t mode) {
  switch (mode) {
    case 6:
    case 7: {
      app::appMainFileReservedDevice_s* reserved = profile->reservedDevice;
      if (reserved != nullptr) {
        reserved->set = 0;
        reserved->deviceId = 0;
        profile->reservedDevice = nullptr;
      }
      ClosePopup(profile);
      return;
    }
    case 3:
    case 10:
    case 12:
      ClosePopup(profile);
      return;
    case 9:
    case 13: {
      app::appMainFileUnit_s* unit = profile->contentUnit;
      if (unit != nullptr) {
        --unit->counter;
        if (unit->counter == 0) {
          unit->flagForClose = 1;
        }
        profile->fileUnit->flagForClose = 1;
        profile->contentUnit = nullptr;
        profile->fileUnit = nullptr;
      }
      uiGameCloseSaving(profile->saveMessage);
      profile->saveMessage = kNoHandle;
      return;
    }
    default:
      return;
  }
}

}  // namespace

// The mini game globals of the ui system: the mini game's level (0x83DBDC20) and whether its pip is open (0x83DBDC24),
// which the mate mini game reads and writes inline. Native only.
uint32_t* uiGetMiniGameLevel() {
  static uint32_t level = 0;
  return &level;
}

uint32_t* uiGetMiniGameOpen() {
  static uint32_t open = 0;
  return &open;
}

}  // namespace detip::native::ui

namespace detip::native::game {

using namespace detip::native::ui;

// meGameProfileSetMode(mode): the game profile's mode changed: what the old mode had open is undone, then the new one
// started. 0 clears the player profile; 1 sets one up (on to 14 when that did not take); 2 starts enumerating the
// saves; 3, 6, 7, 10 and 12 open their popups; 4 and 8 open the guide's device blade (to select a profile, or to make
// room for a new one); 5 and 11 check the device (on to 14 when it fails); 9 creates a new save and 13 loads the
// save at the load index, each with the saving scene up; 14 stops enumerating and empties the list of saves.
void meGameProfileSetMode(uint32_t mode) {
  game::gameProfileWorkspace_s* profile = game::gameProfileGetWorkspace();
  LeaveProfileMode(profile, profile->mode);
  profile->mode = static_cast<int32_t>(mode);
  switch (mode) {
    case 0:
      game::meGameProfileClearPlayerProfile();
      return;
    case 1:
      game::meGameProfileClearPlayerProfile();
      game::meGameProfileSetupPlayerProfile(1);
      if (profile->allowSave == 0) {
        meGameProfileSetMode(14);
      }
      return;
    case 2:
      ReleaseEnum(profile);
      fs::fsGameEnumInstInit(&profile->fileEnum, kEnumAllUsers, 0);
      return;
    case 3:
      OpenPopup(profile, kTextSelectProfile, game::meGameProfileSelection);
      return;
    case 4:
      ChooseDevice(kDeviceFlagsSelect, 0);
      return;
    case 5:
    case 11:
      if (game::meGameProfileSetupCheckDeviceValidityForProfileCheck() == 0) {
        meGameProfileSetMode(14);
      }
      return;
    case 6:
      OpenPopup(profile, kTextCreateProfile, game::meGameProfileCreationConfirmation);
      return;
    case 7:
      OpenPopup(profile, kTextOverwriteProfile, game::meGameProfileOverwriteConfirmation);
      return;
    case 8:
      ChooseDevice(0, kDeviceSpaceCreate);
      return;
    case 9: {
      // The content the original builds in its frame: the chosen device, a saved game, and the names made for it.
      platform::ContentData_s content = {};
      content.contentType = kContentSavedGame;
      content.deviceId = fs::fsGameDeviceGetWorkspace()->deviceId;
      support::meSupportPinataSaveGameConstructNames(kProfileSlot, -1, content.fileName, content.displayName);
      support::supportPinataSaveGameCreateNew(kProfileSlot, &content, &profile->contentUnit, &profile->fileUnit);
      profile->saveMessage = uiGameShowSaving(nullptr);
      return;
    }
    case 10:
      OpenPopup(profile, kTextWrongDevice, game::meGameProfileCreationWarnWrong);
      return;
    case 12:
      OpenPopup(profile, kTextProfileSelected, game::meGameProfileSelectionDone);
      return;
    case 13: {
      // The save of the list at the load index (the list's block size times the index, the low word as mullw gives it).
      const uint32_t offset = static_cast<uint32_t>(profile->list.blockSize) * profile->loadIndex;
      const auto* content = reinterpret_cast<const platform::ContentData_s*>(profile->list.base.get() + offset);
      // Stage 1 passes a fifth word (-1) the native load takes no more.
      support::supportPinataSaveGameBeginLoad(kProfileSlot, content, &profile->contentUnit, &profile->fileUnit);
      profile->saveMessage = uiGameShowSaving(nullptr);
      return;
    }
    case 14: {
      ReleaseEnum(profile);
      profile->list.listSize = 0;
      profile->list.top = profile->list.base;
      return;
    }
    default:
      return;
  }
}
DETIP_NATIVE(sub_824DA050, meGameProfileSetMode);

}  // namespace detip::native::game

// The same words under the names other modules gave them (ui_game.h). Native only.

namespace detip::native::game {

int32_t* gameCutsceneBlendCount() {
  return ui::uiGameGetHoldCount();
}

int32_t* gameCutsceneBlendCountMirror() {
  return ui::uiGameGetFrontendCount();
}

}  // namespace detip::native::game

namespace detip::native::cutscene {

int32_t cutsceneMainGetBlendCount() {
  return *ui::uiGameGetHoldCount();
}

int32_t* cutsceneMainGetRoomCount() {
  return ui::uiGameGetHoldCount();
}

}  // namespace detip::native::cutscene

namespace detip::native::support {

int32_t supportPinataGetHappyMeterEventsFrozen() {
  return static_cast<int32_t>(ui::uiTutorialGetFrozen());
}

uint32_t* supportPinataHappyMeterGetFrozenCount(uint32_t which) {
  return reinterpret_cast<uint32_t*>(ui::uiGameGetFrontendCount() + which);
}

}  // namespace detip::native::support

namespace detip::native::entity {

int32_t entityBodyPinataGetHappyMeterEventsHeld() {
  return static_cast<int32_t>(ui::uiTutorialGetReleased());
}

}  // namespace detip::native::entity

namespace detip::native::game {

// The same word (0x83DC25F0) under the name the actor support gave it: while set, game events are held back.
uint32_t gameEventsGetDisabled() {
  return ui::uiTutorialGetReleased();
}

}  // namespace detip::native::game
