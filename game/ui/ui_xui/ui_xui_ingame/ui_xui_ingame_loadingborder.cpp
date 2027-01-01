// ui_xui_ingame_loadingborder, native: LoadingBorder (scene 141), the leaves that sweep in over a scene change with a
// random background and six random loading tips, while the border runs the load behind them as a series of states
// (waiting for saves, making or reading a save, starting the game session, pushing the garden, loading it and waiting
// until it may be entered), and its panic paths when a load, a pad, a save or a session fails.

#include <cstdint>
#include <cstring>

#include "core/native.h"
#include "game/app/app.h"
#include "game/app/app_main_file_types.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/ds/ds_list2.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/game_event/game_event_send.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/player/player_types.h"
#include "game/scene/scene_obj.h"
#include "game/scene/scene_pinata_saving.h"
#include "game/scene/scene_sfx.h"
#include "game/serialise/serialise.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_loadingborder_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "ml/ml_fpu.h"
#include "platform/platform_log.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kSceneLoadingBorder = 141;
constexpr uint32_t kSessionGroup = 101;
constexpr float kTimerDone = 0.001f;        // 0x8204A4A0
constexpr float kPreloadRetry = 2.5f;       // 0x820E75DC
constexpr float kTipShownSeconds = 3.0f;    // 0x8212B3DC
constexpr uint32_t kMsgGetLoadingParams = 669;
constexpr int32_t kFocusListScene = 144;    // the handle manager's list whose top fades the tips

// The text of the front end's box about a save that cannot be read (panic reason 5, popup event 22).
constexpr const char* kUnreadableSaveText = "aid_loctext_pinata_text_pip_badloadgame";

// The helpers' talking flag that holds the happy meter while the border saves (the guest's constant word at
// 0x82BA6D28 in the table of helper flags).
constexpr uint32_t kHappyMeterFreezeFlag = 0x10000000;

// The border's states (saveState): _MeSetLoadingBorderMode enters one and OnTick runs it.
constexpr uint32_t kStatePanic = 0;          // waits to be swept out, then goes to the front end
constexpr uint32_t kStateWaitSave = 1;       // waits for a save to end, then enters nextState
constexpr uint32_t kStateWaitSession = 2;    // waits for the game and live sessions to end, then goes to the front end
constexpr uint32_t kStateFrontend = 3;       // the front end pushed under the border
constexpr uint32_t kStateNewSave = 4;        // a new save made; waits for its file
constexpr uint32_t kStateNewGarden = 5;      // a new garden set to load
constexpr uint32_t kStateLoadSave = 6;       // a save being read; waits for its file
constexpr uint32_t kStateLoadMemory = 7;     // the garden kept in memory set to load
constexpr uint32_t kStateJoinSession = 8;    // waits for the live session to start or end
constexpr uint32_t kStateStartSession = 9;   // the game session started; waits for it to run (its mode 2)
constexpr uint32_t kStatePushGarden = 10;    // the garden scene pushed
constexpr uint32_t kStateLoading = 11;       // the garden loads under the border
constexpr uint32_t kStateEnter = 12;         // waits until the garden may be entered
constexpr uint32_t kStateEnterFrontend = 13; // goes to the front end at once
constexpr uint32_t kStateLeave = 14;         // the border swoops away
constexpr uint32_t kStateStart = 15;         // OnInit's, before the first mode

// A save file's modes (appMainFileSubUnit_s.mode) and the failed mode of its content (appMainFileUnit_s.mode).
constexpr int32_t kFileReady = 38;
constexpr int32_t kFileFailed = 41;
constexpr int32_t kUnitFailed = 29;

constexpr uint32_t kStatGardens = 9135;            // the gardens made
constexpr uint32_t kStatGardensJustForFun = 9177;  // and in just for fun games
constexpr uint32_t kStatVisitAllowed = 9150;
constexpr uint32_t kStatVisitOpen = 9163;

constexpr uint32_t kTipsUsable = 36;  // the tag whose use lets the tutorial tips show

// The loading border showing (0x83E9A1C4), its params (0x83E9A1C8), the tips (0x83E9A1D0, uiLoadingBorderTip_s blocks)
// and the loading screens that have come up (0x83E9A1D4).
uiLoadingBorder_s* g_active = nullptr;
uiLoadingBorderStaticParams_s g_params = {};
ds::dsList2_s* g_tips = nullptr;
uint32_t g_loadingScreens = 0;

// An index below count from a random float, toward zero.
uint32_t RandomIndex(uint32_t count) {
  const float countF = static_cast<float>(static_cast<int32_t>(count));
  return static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(ml::RandomUnit() * countF));
}

// strncpy_s(dst, size, src, size - 1): at most size - 1 characters copied and terminated.
void CopyText(char* dst, uint32_t size, const char* src) {
  uint32_t i = 0;
  for (; i + 1 < size && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

// wcsncpy_s(dst, size, src, size - 1).
void CopyText(char16_t* dst, uint32_t size, const char16_t* src) {
  uint32_t i = 0;
  for (; i + 1 < size && src[i] != 0; ++i) {
    dst[i] = src[i];
  }
  dst[i] = 0;
}

platform::ContentData_s* SaveContent(uiLoadingBorder_s* self) {
  static_assert(sizeof(platform::ContentData_s) == kLoadingBorderContentBytes);
  return reinterpret_cast<platform::ContentData_s*>(self->saveInfo.content);
}

void SetMode(uiLoadingBorder_s* self, uint32_t mode) {
  LoadingBorder___MeSetLoadingBorderMode(self, mode);
}

// Whether a garden's file just read can be opened (native only). One that cannot is named in the log and left as it is:
// were it opened, the next save would put the broken garden over it. The game's box about an unreadable save tells the
// player to delete it; for a garden of an early version, whose file is not damaged, the box says our own text.
bool GardenCanBeOpened(uiLoadingBorder_s* self, const uint8_t* saveData, uint32_t size, uint32_t newGarden) {
  if (newGarden != 0) {
    return true;
  }
  const char* why = nullptr;
  switch (serialise::serialiseSaveDataFindFault(saveData, size)) {
    case serialise::serialiseSaveFault::kNone:
      return true;
    case serialise::serialiseSaveFault::kUnreadable:
      why = "its data is damaged";
      break;
    case serialise::serialiseSaveFault::kNoAvatarParts:
      why = "it was saved by a program from before 2026-12-17, which did not save where its objects stand";
      uiLocTextPinataSayOnce(kUnreadableSaveText, "garden.early_version");
      break;
  }
  platform::LogError("garden: {} cannot be opened: {}; the file is left as it is", SaveContent(self)->fileName, why);
  platform::LogPreviousSave(self->saveFile->file->path);
  return false;
}

bool SavingIsActive() {
  return scene::scenePinataSavingIsActive() != 0;
}

bool IsClient() {
  return live::liveSessionInstIsClient(kSessionGroup) != 0;
}

// The save content the border holds let go (its users down, closed at none) and its file marked to close; the save is
// forgotten. Nothing without a content. Retail quirk: without a file the original writes guest address 1072.
void ReleaseSave(uiLoadingBorder_s* self) {
  app::appMainFileUnit_s* unit = self->saveUnit;
  if (unit == nullptr) {
    return;
  }
  --unit->counter;
  if (unit->counter == 0) {
    unit->flagForClose = 1;
  }
  if (self->saveFile != nullptr) {
    self->saveFile->flagForClose = 1;
  }
  self->saveUnit = nullptr;
  self->saveFile = nullptr;
}

// What a state left does with the save it held: a new save (state 4) that is ready becomes the auto save first, states
// 4 and 6 let the save go, state 8 ends the live search.
void EndSave(uiLoadingBorder_s* self, uint32_t state) {
  switch (state) {
    case kStateNewSave: {
      app::appMainFileSubUnit_s* file = self->saveFile;
      if (file != nullptr && file->mode == kFileReady) {
        scene::scenePinataSavingAutoSaveSet(0, &self->saveUnit->content.contentData, &file->header);
      }
      ReleaseSave(self);
      break;
    }
    case kStateLoadSave:
      ReleaseSave(self);
      break;
    case kStateJoinSession:
      live::liveSearchInstEnd();
      break;
    default:
      break;
  }
}

// The leaves cue stopped (and the audio ticked) when one plays.
void StopLeavesCue(uiLoadingBorder_s* self) {
  const uint32_t cue = self->border.loadingCue;
  if (cue == 0) {
    return;
  }
  audio::audioCueStop(cue, 0);
  self->border.loadingCue = 0;
  audio::audioMainTick();
}

// The front buffer given back when the border holds it.
void ReleaseFrontBuffer(uiLoadingBorder_s* self) {
  if (self->border.holdsFrontBuffer == 0) {
    return;
  }
  *render::renderGetFrontBufferUsers() -= 1;
  self->border.holdsFrontBuffer = 0;
}

// The leaves swoop in over the scene with their sound.
void SwoopAway(uiLoadingBorder_s* self) {
  Border___MePlayDisappearSwoopIn(&self->border);
  LoadingBorder___MePlayLeavesSfx(self);
}

void Leave(uiLoadingBorder_s* self) {
  self->saveState = kStateLeave;
  SwoopAway(self);
}

// The next scene pushed as the garden's id, playing and active, not loaded now (the inlined appScenePush; the garden's
// id sets the tick when not active from the multiplayer game). The blank garden and the front end both go as id 1.
void PushScene(const char* label) {
  app::appScenePush(nullptr, label, app::kAppSceneIdGarden, app::kSceneModePlay, 0, 1, 0);
}

// The save and load manager set to read a game (the game paused when it was idle).
void BeginGameLoad(uint32_t type) {
  if (type != 1) {
    if (type == 0) {
      pad::padHardwareRumblePause() = 1;
    }
    serialise::serialiseManagerSerialiseType() = 1;
  }
  serialise::serialiseManagerSave() = 0;
}

// The load stage started (stage 1) unless the load joins another box (modes 7 and 8) or a stage runs.
void StartLoadStage(uiLoadingBorder_s* self) {
  const int32_t mode = self->mode;
  if ((mode < 7 || mode > 8) && serialise::serialiseManagerStage() == 0) {
    serialise::serialiseManagerStage() = 1;
  }
}

// The network sync's eight load units let go (a load still running cancelled) and cleared to unused.
void ResetNetSyncUnits() {
  for (asset::assetDbPackageManagerLoadUnit_s& unit : asset::assetDbPackageManagerGetNetSyncWorkspace()->dynamicPackages) {
    bool loads = false;
    for (const uint8_t byte : unit.aidHash) {
      loads = loads || byte != 0;
    }
    if (loads) {
      if (unit.isLoading != 0) {
        asset::assetDbPackageManagerCancelLoad(&unit);
      } else {
        asset::assetDbPackageManagerFreeBundlesUsingLoadUnit(&unit);
      }
    }
    std::memset(static_cast<void*>(&unit), 0, sizeof(unit));
    unit.finishedLoading = 1;
    unit.loadingBundleId = -1;
    unit.packageInfoIndex = -1;
    unit.requiredPackageId = -1;
    unit.netSyncPlayer = asset::kNoNetSyncPlayer;
  }
}

// OnInit's mode 0, a new garden: its number is the player's gardens stat plus one, printed before the params' name into
// the save info and kept as the player's profile's save slot; the stat is set (twice when it still reads 0). Without a
// player the load goes straight on to the loading state.
void NumberNewGarden(uiLoadingBorder_s* self, const uiLoadingBorderParams_s* params) {
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    self->nextState = kStateLoading;
    return;
  }
  const uint32_t stat = player::playerInstGetJustForFunFlag() != 0 ? kStatGardensJustForFun : kStatGardens;
  self->nextState = kStateNewSave;
  const int32_t number = static_cast<int32_t>(support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player) + 1);
  self->saveInfo.newGarden.number = number;
  gl::glStringUnicodePrintf(self->saveInfo.newGarden.name, kLoadingBorderNameChars, u"%d. %s", number, static_cast<const char16_t*>(params->who.data.get()));  // 0x82156078
  player::playerInstGetProfile(player)->saveSlot = self->saveInfo.newGarden.number;
  // The original passes 1 as a second argument the native version does not take.
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(stat, player::playerInstGetCurrentPlayer()) == 0) {
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(stat);
  }
}

// LoadingBorder's table (0x821562F8): Border's with the loading border's handlers.
const uiBorderVtable_s* LoadingBorderVtable() {
  return ClassTable<uiBorderVtable_s>([](uiBorderVtable_s& table) {
    table = *Border_GetVtable();
    table.scene.impl.dispatchMessageMap = LoadingBorder__DispatchMessageMap;
    table.scene.onInit = +[](uiXuiScene_s* scene, void*) { return LoadingBorder__OnInit(SceneAs<uiLoadingBorder_s>(scene)); };
    table.scene.onDestroy = +[](uiXuiScene_s* scene) { LoadingBorder__OnDestroy(SceneAs<uiLoadingBorder_s>(scene)); };
    table.scene.onTick = +[](uiXuiScene_s* scene, float) { LoadingBorder__OnTick(SceneAs<uiLoadingBorder_s>(scene)); };
    table.scene.onRender = +[](uiXuiScene_s* scene) { LoadingBorder__OnDraw(SceneAs<uiLoadingBorder_s>(scene)); };
    table.scene.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { LoadingBorder__GameMessageHandler(SceneAs<uiLoadingBorder_s>(scene), msg); };
    table.appearSweptIn = +[](uiBorder_s* border) { LoadingBorder___MeAppearSweptIn(reinterpret_cast<uiLoadingBorder_s*>(border)); };
    table.appearSweptOut = +[](uiBorder_s* border) { LoadingBorder___MeAppearSweptOut(reinterpret_cast<uiLoadingBorder_s*>(border)); };
    table.disappearSweptIn = +[](uiBorder_s* border) { LoadingBorder___MeDisappearSweptIn(reinterpret_cast<uiLoadingBorder_s*>(border)); };
    table.finished = +[](uiBorder_s* border) { LoadingBorder___MeFinished(reinterpret_cast<uiLoadingBorder_s*>(border)); };
  });
}

}  // namespace

uiLoadingBorder_s*& LoadingBorderActive() {
  return g_active;
}

float LoadingBorderGetTipSeconds() {
  return g_params.tipSeconds;
}

ds::dsList2_s*& LoadingBorderTips() {
  return g_tips;
}

uint32_t* LoadingBorderGetScreenCount() {
  return &g_loadingScreens;
}

// LoadingBorder::CreateInstance(handle, out): a new 13368 byte loading border (scene 141), no tip shown yet. kXuiOk, or
// kXuiOutOfMemory.
int32_t LoadingBorder__CreateInstance(uiXuiHandle object, void** out) {
  return BorderCreateInstance<uiLoadingBorder_s>(object, out, kSceneLoadingBorder, LoadingBorderVtable(), [](uiLoadingBorder_s* border) {
    border->tipsElement = 0;
    border->tipIndex = -1;
  });
}
DETIP_NATIVE(sub_8261DC28, LoadingBorder__CreateInstance);

// LoadingBorder::DispatchMessageMap(this, msg): the get source text message answers with the current tip (flagged for
// the east Asian languages, 8 to 11) unless the live game's main loop waits, and is handled; everything else goes to
// XuiClass_Scene's message map.
int32_t LoadingBorder__DispatchMessageMap(void* self, uiXuiMessage_s* msg) {
  if (msg->id != kXmGetSourceText) {
    return XuiClass_Scene__DispatchMessageMap(self, msg);
  }
  auto* border = static_cast<uiLoadingBorder_s*>(self);
  auto* text = static_cast<uiLoadingBorderSourceText_s*>(msg->data.get());
  if (game::gameLiveMainGetWaiting() == 0) {
    text->text = border->tips[border->tipIndex];
    LoadingSourceTextFlagEastAsian(text, loc::locGetLanguage());
  }
  msg->handled = 1;
  return 0;
}
DETIP_NATIVE(sub_8261DCA8, LoadingBorder__DispatchMessageMap);

// LoadingBorder::OnInit(this): the active scene's controllers (and the ui system) asked for the loading params; the
// border keeps the mode and the session settings, becomes the loading border, and sets the state the load goes on to
// per mode. Then it shows: the wait for saves begins, a random background and six random tips, the leaves sweep in with
// their sound, and the missing controller and pause screens are held off. Returns 1.
uint32_t LoadingBorder__OnInit(uiLoadingBorder_s* self) {
  static const uiLoadingBorderParams_s kNoParams = {};
  app::appScene_s* scene = BorderActiveScene();
  uiLoadingBorderMsgGetParams_s msg;
  obj::objMsgInit(&msg.head, kMsgGetLoadingParams);
  msg.params = nullptr;
  // Retail quirk: without an active scene the original reads the controller list at guest address 240.
  if (scene != nullptr) {
    for (ds::dsLinkedListNode_s* node = scene->control.sentinel.nextPtr; node != nullptr;) {
      auto* controller = reinterpret_cast<scene::sceneControlObjInst_s*>(reinterpret_cast<uint8_t*>(node) - offsetof(scene::sceneControlObjInst_s, listNode));
      node = node->nextPtr;
      controller->objInstance.func->message(&controller->objInstance, &msg.head);
    }
  }
  uiSystemMessageHandler(&msg);
  // Retail quirk: unanswered, the original reads the params at guest address 0; natively they read as zeros.
  const uiLoadingBorderParams_s* params = msg.params != nullptr ? msg.params.get() : &kNoParams;
  self->saveState = kStateStart;
  self->sweptOut = 0;
  self->saveUnit = nullptr;
  self->saveFile = nullptr;
  const int32_t mode = params->mode;
  self->mode = mode;
  self->happyMeterFrozen = 0;
  self->border.scene.scene.takesFocus = 0;
  self->joining = 0;
  self->scenePopped = 0;
  self->paramSession = params->session;
  self->preloadTimer = kPreloadRetry;
  g_active = self;
  self->paramSessionKind = params->sessionKind;
  self->border.scene.scene.wantsInput = 1;
  self->syncBegun = 0;
  self->sessionLost = 0;
  self->border.waitForSaveAtLoop = 0;
  switch (mode) {
    case 0:
      NumberNewGarden(self, params);
      break;
    case 1:
      self->nextState = kStateNewGarden;
      break;
    case 2:
    case 3:
      if (static_cast<const void*>(self->saveInfo.content) != params->who.data.get()) {
        std::memcpy(self->saveInfo.content, params->who.data.get(), kLoadingBorderContentBytes);
      }
      self->nextState = kStateLoadSave;
      break;
    case 4:
      self->nextState = kStateLoadMemory;
      break;
    case 5:
    case 6:
      self->nextState = kStateLoading;
      *live::liveMsgsInboxGetSessionFlags() &= 0xFFFFFFFCu;
      serialise::serialiseManagerClearSavedGardenInMemory();
      break;
    case 7:
      self->saveInfo.words[0] = params->who.user;
      self->saveInfo.words[1] = params->choice;
      self->nextState = kStateJoinSession;
      self->joining = 1;
      break;
    case 8:
      self->joining = 1;
      self->nextState = kStateJoinSession;
      self->saveInfo.words[0] = params->who.user;
      break;
    case 9:
      self->nextState = kStateLoading;
      break;
    default:
      break;
  }
  SetMode(self, kStateWaitSave);
  CXuiControl__AttachVisual(&self->border.scene.scene.handle);
  LoadingBorder_MeGetRandomBackground(self->backgroundAid);
  const void* background = asset::assetManOpen(self->backgroundAid);
  self->background = background;
  uiXuiSystemControlSetTexture_Obj(self->border.scene.scene.handle, background);
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(self->border.scene.scene.handle, &visual);
  uiXuiElementGetChildById(visual, u"load_thingy", &self->tipsElement);  // 0x82156088
  for (char16_t* tip : self->tips) {
    LoadingBorder_MeGetRandomTipText(tip, kLoadingBorderTipChars);
  }
  self->tipIndex = 1;
  const uint32_t screens = g_loadingScreens;
  self->tipTimer = 0.0f;
  g_loadingScreens = screens + 1;
  Border___MePlayAppearSwoopIn(&self->border);
  LoadingBorder___MePlayLeavesSfx(self);
  game::gameSetMatureEventsOn(0);
  *app::appMainGetNoControllerHaltDisable() += 1;
  *app::appMainGetPauseDisable() += 1;
  return 1;
}
DETIP_NATIVE(sub_8261DD20, LoadingBorder__OnInit);

// LoadingBorder::OnDestroy(this): the save let go, the happy meter's helper flags cleared when the border froze them,
// the background closed, the missing controller and pause holds given back, the front buffer and the leaves cue let go;
// a session lost while loading (outside the panic modes, with the happy meter running) tells the player; then no
// loading border shows.
void LoadingBorder__OnDestroy(uiLoadingBorder_s* self) {
  app::appMainFileUnit_s* unit = self->saveUnit;
  if (unit != nullptr) {
    --unit->counter;
    if (unit->counter == 0) {
      unit->flagForClose = 1;
    }
    self->saveUnit = nullptr;
  }
  app::appMainFileSubUnit_s* file = self->saveFile;
  if (file != nullptr) {
    file->flagForClose = 1;
    self->saveFile = nullptr;
  }
  if (self->happyMeterFrozen != 0) {
    *player::playerGetHelpersTalkingFlags() &= ~kHappyMeterFreezeFlag;
  }
  const void* background = self->background;
  if (background != nullptr) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(background));
    self->background = nullptr;
  }
  *app::appMainGetNoControllerHaltDisable() -= 1;
  *app::appMainGetPauseDisable() -= 1;
  ReleaseFrontBuffer(self);
  StopLeavesCue(self);
  if (self->sessionLost != 0) {
    const uint32_t mode = static_cast<uint32_t>(self->mode);
    if (mode <= 8 && mode != 5 && mode != 6 && support::supportPinataGetHappyMeterEventsFrozen() == 0) {
      const uint32_t client = live::liveSessionInstIsClient(0);
      game::gameEventSendCharacterFromTable(383, client != 0 ? 235 : 234, nullptr, nullptr, nullptr, 1);
    }
  }
  game::gameSetMatureEventsOn(1);
  g_active = nullptr;
}
DETIP_NATIVE(sub_8261E108, LoadingBorder__OnDestroy);

// LoadingBorder::_MeGetRandomTipText(text, size): a random tip that may show again by now (looking on from a random
// one; the last looked at when none may), the tutorial tips 8, 18 and 19 swapped for tip 1 while tag 36 is not usable,
// its loc text copied into text (1024 characters), and the tip held back for the gap of loading screens.
void LoadingBorder_MeGetRandomTipText(char16_t* text, [[maybe_unused]] uint32_t size) {
  const uint32_t count = g_tips->listSize;
  uint32_t index = RandomIndex(count);
  if (count == 0) {
    // Retail quirk: with no tips the original reads a tip from a list with no blocks; natively the seed is stepped
    // again as it does and nothing more happens.
    RandomIndex(count);
    return;
  }
  const uint32_t shown = g_loadingScreens;
  uiLoadingBorderTip_s* entry = nullptr;
  for (uint32_t tried = 0;;) {
    entry = reinterpret_cast<uiLoadingBorderTip_s*>(g_tips->base.get() + static_cast<size_t>(g_tips->blockSize) * index);
    if (entry->nextScreen <= shown) {
      break;
    }
    index = (index + 1) % count;
    if (++tried >= count) {
      break;
    }
  }
  const char* aid = entry->aid;
  if (support::supportPinataTagIsUsable(kTipsUsable) == 0) {
    if (asset::assetIdIsEqual("aid_loctext_pinata_text_ui_loadingtips_8", entry->aid) != 0 || asset::assetIdIsEqual("aid_loctext_pinata_text_ui_loadingtips_18", entry->aid) != 0 || asset::assetIdIsEqual("aid_loctext_pinata_text_ui_loadingtips_19", entry->aid) != 0) {  // 0x821560A0, +128, +256
      aid = "aid_loctext_pinata_text_ui_loadingtips_1";  // 0x82156220
    }
  }
  const char16_t* loc = uiLocTextGetText(aid, "loading", "tip");  // 0x82122C44, 0x821562A0
  if (loc != nullptr) {
    CopyText(text, kLoadingBorderTipChars, loc);
  }
  entry->nextScreen = g_params.tipGap + g_loadingScreens;
}
DETIP_NATIVE(sub_8261E2B0, LoadingBorder_MeGetRandomTipText);

// LoadingBorder::_MeGetRandomBackground(aid): the aid of a random loading background copied into aid (128 bytes).
void LoadingBorder_MeGetRandomBackground(char* aid) {
  char name[128];
  game::gameAssetRefGetAidString("loadingBackgrounds", name);  // 0x821562A4
  asset::assetIdArray_s* list = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(list, name);
  const uint32_t count = list->aidList.listSize;
  const uint32_t index = RandomIndex(count);
  CopyText(aid, 128, reinterpret_cast<const char*>(list->aidList.base.get() + static_cast<size_t>(list->aidList.blockSize) * index));
  asset::assetIdArrayFree(list);
}
DETIP_NATIVE(sub_8261E4B0, LoadingBorder_MeGetRandomBackground);

// LoadingBorder::OnDraw(this): the tip's timer runs on by the frame's seconds, the next tip taking over once it reaches
// the tip time (a NaN too); the tips fade out while the top of the handle manager's list 144 is a scene.
void LoadingBorder__OnDraw(uiLoadingBorder_s* self) {
  uiXuiSystem_s* system = self->border.scene.scene.system;
  // The xui system's frame seconds (its +112).
  const float shown = system->frameSeconds + self->tipTimer;
  self->tipTimer = shown;
  if (!(g_params.tipSeconds > shown)) {
    const int32_t index = self->tipIndex;
    self->tipTimer = 0.0f;
    self->tipIndex = static_cast<int32_t>((static_cast<uint32_t>(index) + 1) % kLoadingBorderTips);
  }
  float opacity = 1.0f;
  const uiXuiHandleList_s* focus = system->handleManager->lists[kFocusListScene];
  if (focus != nullptr) {
    const ds::dsList_s* list = focus->list;
    if (list != nullptr && list->listSize != 0 && *reinterpret_cast<const int32_t*>(list->base.get()) != -1) {
      opacity = 0.0f;
    }
  }
  uiXuiElementSetOpacity(self->tipsElement, opacity);
}
DETIP_NATIVE(sub_8261E590, LoadingBorder__OnDraw);

// LoadingBorder::OnTick(this): runs the border's state (see kStatePanic and on).
void LoadingBorder__OnTick(uiLoadingBorder_s* self) {
  switch (self->saveState) {
    case kStatePanic:
      if (self->sweptOut != 0) {
        SetMode(self, kStateFrontend);
      }
      break;
    case kStateWaitSave:
      if (!SavingIsActive()) {
        SetMode(self, self->nextState);
      }
      break;
    case kStateWaitSession:
      if (self->mode != 4 && (game::gameSessionGetMode() != 0 || live::liveSessionsGetByKey(0) != nullptr || live::liveSessionsGetByKey(1) != nullptr)) {
        break;
      }
      if (!SavingIsActive()) {
        SetMode(self, kStateFrontend);
      }
      break;
    case kStateFrontend:
      Leave(self);
      break;
    case kStateNewSave: {
      // A new save's file ready moves on to the session; a failed one (its content failed, or the file) or none panics
      // the border (reason 4).
      const app::appMainFileSubUnit_s* file = self->saveFile;
      if (file != nullptr) {
        const int32_t fileMode = file->mode;
        if (fileMode == kFileReady) {
          SetMode(self, kStateStartSession);
          break;
        }
        if (self->saveUnit->mode != kUnitFailed && fileMode != kFileFailed) {
          break;
        }
      }
      uiGameCanDoSetPanicReason(4);
      SetMode(self, kStatePanic);
      break;
    }
    case kStateNewGarden:
      SetMode(self, kStateStartSession);
      break;
    case kStateLoadSave: {
      // A read save's file ready with its data: the content becomes the auto save and the data goes to the save and
      // load manager, then on to the session; a failed read (or a ready one without data, natively also one that cannot
      // be opened) panics the border (reason 5).
      app::appMainFileSubUnit_s* file = self->saveFile;
      const int32_t fileMode = file->mode;
      if (fileMode == kFileReady) {
        const uint32_t size = file->sizeOfData;
        const uint8_t* data = static_cast<const uint8_t*>(file->data.get());
        const uint32_t newGarden = size != 0 ? serialise::serialiseSaveDataGetHeaderWord(data, 36) : 0;
        if (size != 0 && GardenCanBeOpened(self, data + 48, size - 48, newGarden)) {
          scene::scenePinataSavingAutoSaveSet(0, &self->saveUnit->content.contentData, &file->header);
          serialise::serialiseManagerLoadFromData(data + 48, size - 48, newGarden, 1);
          SetMode(self, kStateStartSession);
          break;
        }
      } else if (self->saveUnit->mode != kUnitFailed && fileMode != kFileFailed) {
        break;
      }
      uiGameCanDoSetPanicReason(5);
      SetMode(self, kStatePanic);
      break;
    }
    case kStateLoadMemory:
      // Unless a load stage runs, the save and load manager reads the garden kept in memory (its blocks' used bytes
      // added up); then on to the session.
      if (serialise::serialiseManagerStage() == 0) {
        uint32_t size = 0;
        ds::dsMemoryContainer_s* saved = serialise::serialiseManagerGetSavedGardenInMemory();
        for (ds::dsMemoryContainerUnit_s* block = saved != nullptr ? &saved->firstUnit : nullptr; block != nullptr;) {
          const uint8_t* end = block->top;
          const uint8_t* start = block->base;
          block = reinterpret_cast<ds::dsMemoryContainerUnit_s*>(block->node.nextPtr.get());
          size += static_cast<uint32_t>(end - start);
        }
        const uint32_t type = serialise::serialiseManagerSerialiseType();
        serialise::serialiseManagerSaveDataSize() = size;
        serialise::serialiseManagerSaveData() = serialise::serialiseManagerGetSavedGardenData();
        BeginGameLoad(type);
        serialise::serialiseManagerNewGarden() = 0;
      }
      SetMode(self, kStateStartSession);
      break;
    case kStateJoinSession:
      if (game::gameLiveSessionIsActive(kSessionGroup) != 0) {
        live::liveSearchInstEnd();
        self->saveState = kStatePushGarden;
      } else if (game::gameLiveSessionIsInactive(kSessionGroup) != 0) {
        SetMode(self, kStatePanic);
      }
      break;
    case kStateStartSession:
      if (game::gameSessionGetMode() == 2) {
        self->saveState = kStatePushGarden;
      }
      break;
    case kStatePushGarden:
      // A client whose user has a key in the session pushes the blank garden scene once the border swept out and lets
      // the save go; the host goes straight on. Then the garden loads.
      if (live::liveSessionInstIsHosting(kSessionGroup) == 0) {
        const uint32_t user = uiSystemInstGetUserIndex();
        uint32_t key = 0xFFFFFFFFu;
        if (live::liveUserGroupGetMember(user) != 0) {
          key = live::liveUserGroupGetSessionKey(user, kSessionGroup);
        }
        if (self->sweptOut == 0 || static_cast<int8_t>(key) == -1) {
          break;
        }
        char label[128] = {};
        std::memcpy(label, "aid_script_pinata_game_garden_blank", 36);  // 0x82123830
        PushScene(label);
        EndSave(self, self->saveState);
      }
      self->saveState = kStateLoading;
      break;
    case kStateLoading:
      // Once no save runs and the border swept out: a panicked load (modes 5 and 6) waits for the sessions to end; any
      // other asks a client's preload list, lets the save go and waits to enter, starting the load stage. Either way
      // the network sync's load units are reset.
      if (SavingIsActive() || self->sweptOut == 0) {
        break;
      }
      if (self->mode >= 5 && self->mode <= 6) {
        SetMode(self, kStateWaitSession);
      } else {
        if (IsClient()) {
          asset::assetDbPackageManagerNetSyncRequestPreloadList();
        }
        EndSave(self, self->saveState);
        self->saveState = kStateEnter;
        StartLoadStage(self);
      }
      ResetNetSyncUnits();
      break;
    case kStateEnter:
    case kStateEnterFrontend:
      // With the save and load manager idle and the garden open to enter, a client in state 12 begins the session sync
      // and waits for it; otherwise the save is let go and the border swoops away.
      if (serialise::serialiseManagerSerialiseType() != 0 || LoadingBorder___MeCanEnterGarden(self) == 0) {
        break;
      }
      if (self->syncBegun != 0) {
        break;
      }
      if (self->saveState == kStateEnter) {
        game::gameLiveSessionSyncBegin();
        if (IsClient()) {
          self->syncBegun = 1;
          break;
        }
      }
      EndSave(self, self->saveState);
      Leave(self);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8261E640, LoadingBorder__OnTick);

// LoadingBorder::_MeCanEnterGarden(this): while the state is 12 the garden waits: for a garden played by the
// tutorial's player until the visit stats (9150, then 9163) allow it, without a multiplayer game while the guide shows,
// and for a client until the host's package preload list came (asked again every 2.5 seconds); a client then empties
// the garden's obstacles it has not taken over yet. Then the garden may be entered once the tip has shown 3 seconds.
uint32_t LoadingBorder___MeCanEnterGarden(uiLoadingBorder_s* self) {
  if (self->saveState == kStateEnter) {
    const int32_t guestPlays = player::playerInstGetTutorialFlag();
    player::playerInst_s* host = player::playerInstGetLocalPlayer();
    player::playerInst_s* guest = player::playerInstGetTutorialPlayer();
    player::playerInst_s* player = (guestPlays != 0 || player::playerInstGetJustForFunFlag() != 0) && guest != nullptr ? guest : host;
    if (player != nullptr && guestPlays != 0) {
      if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisitAllowed, guest != nullptr ? guest : host) == 0) {
        if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisitOpen, player::playerInstGetCurrentPlayer()) == 0) {
          return 0;
        }
      }
    }
    if (live::liveSessionInstIsMultiplayerGame(kSessionGroup) == 0 && app::appMainGetGuideActive() != 0) {
      return 0;
    }
    const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
    if (asset::assetDbPackageManagerGetNetSyncWorkspace()->packagesPreloaded == 0 && session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0) {
      const float timer = self->preloadTimer;
      if (timer > 0.0f) {
        const float left = timer - gl::glTickerGetSecs();
        self->preloadTimer = left;
        if (!(left > 0.0f)) {
          self->preloadTimer = 0.0f;
        }
      }
      if (!(self->preloadTimer < kTimerDone)) {
        return 0;
      }
      self->preloadTimer = kPreloadRetry;
      asset::assetDbPackageManagerNetSyncRequestPreloadList();
      return 0;
    }
    if (live::liveSessionInstIsClient(kSessionGroup) != 0) {
      const uint32_t user = uiSystemInstGetUserIndex();
      uint32_t key = 0xFFFFFFFFu;
      if (live::liveUserGroupGetMember(user) != 0) {
        key = live::liveUserGroupGetSessionKey(user, kSessionGroup);
      }
      if (static_cast<int8_t>(key) == -1) {
        return 0;
      }
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      if (garden != nullptr && garden->obstacle.initialised != 0) {
        ds::dsList2_s& obstacles = garden->obstacle.obstacleList;
        const uint8_t* end = obstacles.top;
        for (uint8_t* slot = obstacles.base; slot < end; slot += sizeof(Ptr<avatar::avatarInst_s>)) {
          avatar::avatarInst_s* avatar = *reinterpret_cast<Ptr<avatar::avatarInst_s>*>(slot);
          if (avatar::avatarInstGetIsRemoved(avatar) == 0) {
            // The inlined sceneAvatarRemoveInstX: the avatars hanging from it, then the avatar, out of the scene.
            scene::sceneAvatarRemoveInstX(avatar);
          }
        }
        if (garden->obstacle.initialised != 0) {
          ds::dsList2Destruct(&obstacles);
          garden->obstacle.initialised = 0;
        }
      }
    }
  }
  return self->tipTimer < kTipShownSeconds ? 0 : 1;
}
DETIP_NATIVE(sub_8261EE20, LoadingBorder___MeCanEnterGarden);

// LoadingBorder::GameMessageHandler(this, msg): the failures panic the border (the session gone, 251 and 252, on a
// client, or marked lost on the host; a pad of the ui's user gone, 246; a load failure, 131, outside the panic modes; a
// storage change, 135; a save failure, 245); a close request (660) is refused; then the pinata scene's handling.
void LoadingBorder__GameMessageHandler(uiLoadingBorder_s* self, obj::objMsg_s* msg) {
  auto* words = reinterpret_cast<uiBorderMsgWords_s*>(msg);
  const uint32_t id = msg->id;
  if (id == 251 || id == 252) {
    const live::liveSessionInst_s* session = live::liveSessionsGetCurrentGroup();
    if (session != nullptr && live::liveSessionInstGetWord492(session) != 0) {
      const uint32_t client = live::liveSessionInstIsClient(0);
      const uint32_t answered = words->word04;
      if (client != 0) {
        if (answered == 0) {
          LoadingBorder__PanicButton(self, 10, 0);
        }
      } else if (answered == 0) {
        self->sessionLost = 1;
      }
      words->word04 = 1;
    }
  } else if (id == 660) {
    words->word0C = 0;
  } else if (id == 246) {
    // A shift of 32 or more gives 0, as slw does.
    const uint32_t shift = uiSystemInstGetUserIndex() & 0x3Fu;
    const uint32_t bit = shift >= 32 ? 0u : 1u << shift;
    if ((bit & words->word04) != 0) {
      LoadingBorder__PanicButton(self, 3, words->word0C);
    }
  } else if (id == 131) {
    const int32_t mode = self->mode;
    if (mode < 5 || mode > 6) {
      uint32_t reason = 1;
      if (words->word0C == 0) {
        reason = (words->word04 == 0x8014060Bu ? 1u : 0u) + 8u;
      }
      LoadingBorder__PanicButton(self, reason, words->word08);
    }
  } else if (id == 135) {
    // The storage change's first byte after the id.
    const uint8_t removed = *reinterpret_cast<const uint8_t*>(&words->word04);
    LoadingBorder__PanicButton(self, removed == 0 ? 12 : 17, 1);
  } else if (id == 245) {
    if (words->word04 != 0) {
      self->saveUnit = nullptr;
      self->saveFile = nullptr;
      LoadingBorder__PanicButton(self, 2, words->word08);
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->border.scene, msg);
}
DETIP_NATIVE(sub_8261F0A0, LoadingBorder__GameMessageHandler);

// LoadingBorder::_MeSetLoadingBorderMode(this, mode): the save of the state left let go, then the state entered: 0 and
// 2 end a running game session (2 not for the load mode 4), 1 waits for saves (auto saving a new or loaded garden first)
// and freezes the happy meter's helpers, 3 goes to the front end, 4 and 5 set up a new garden's load (4 making its save
// first), 6 reads a save, 9 starts the game session, 12 starts the load stage, 13 goes to the front end at once, 14
// swoops the border away.
void LoadingBorder___MeSetLoadingBorderMode(uiLoadingBorder_s* self, uint32_t mode) {
  EndSave(self, self->saveState);
  self->saveState = mode;
  switch (mode) {
    case kStateWaitSave: {
      const int32_t loadMode = self->mode;
      if (loadMode == 0 || loadMode == 2) {
        support::supportPinataSaveGameAutoSaveToDefaultSpot(0, 1, 0, 0);
      }
      *player::playerGetHelpersTalkingFlags() = kHappyMeterFreezeFlag | *player::playerGetHelpersTalkingFlags();
      self->happyMeterFrozen = 1;
      break;
    }
    case kStateWaitSession:
      if (self->mode == 4) {
        break;
      }
      [[fallthrough]];
    case kStatePanic:
      if (game::gameSessionGetMode() == 2) {
        game::meGameSessionSetMode(3);
      }
      break;
    case kStateFrontend: {
      // The active scene popped, the front end pushed, the leaves cue stopped and the loading loop played.
      char label[128];
      app::appScene_s* scene = BorderActiveScene();
      if (scene != nullptr) {
        app::appScenePop(scene, 0);
      }
      game::gameAssetRefGetAidString("newFrontend", label);  // 0x8214A1C0
      PushScene(label);
      StopLeavesCue(self);
      Border___MePlayLoadingLoop(&self->border);
      break;
    }
    case kStateNewSave: {
      // A new save made from the numbered name; the border keeps its content and file. (The original passes a fifth
      // argument, 0, the native version does not take.)
      platform::ContentData_s content = {};
      support::supportPinataSaveGameCreateContentData(0, &content, self->saveInfo.newGarden.name, self->saveInfo.newGarden.number);
      support::supportPinataSaveGameCreateNew(0, &content, &self->saveUnit, &self->saveFile);
      [[fallthrough]];
    }
    case kStateNewGarden:
      if (serialise::serialiseManagerStage() == 0) {
        const uint32_t type = serialise::serialiseManagerSerialiseType();
        serialise::serialiseManagerReadTree() = nullptr;
        BeginGameLoad(type);
        serialise::serialiseManagerNewGarden() = 1;
      }
      break;
    case kStateLoadSave:
      // The original passes a fifth argument, -1, the native version does not take.
      support::supportPinataSaveGameBeginLoad(0, SaveContent(self), &self->saveUnit, &self->saveFile);
      break;
    case kStateStartSession: {
      // Outside the load mode 4: the game session set up from the params (a multiplayer session of the params' kind,
      // kind 0 when the session's flag 1 is set) for the local user group and started (mode 1); its flag 4 cleared when
      // the user may start it, its kind cleared when not.
      if (self->mode == 4) {
        break;
      }
      const uint32_t multiplayer = self->paramSession;
      uint32_t kind = self->paramSessionKind;
      const uint32_t user = static_cast<uint32_t>(live::liveGetLocalUserGroup());
      const uint32_t flags = game::gameSessionFlags();
      game::gameSessionKind() = kind;
      game::gameSessionUser() = user;
      game::gameSessionMultiplayer() = multiplayer != 0 ? 1 : 0;
      if ((flags & 1) != 0) {
        kind = 0;
        game::gameSessionKind() = 0;
      }
      const uint32_t canStart = live::liveSessionInstCanStartSession(user, kind);
      if (static_cast<int32_t>(obj::objNetSyncCanSync(canStart)) < 0) {
        game::gameSessionKind() = 0;
      } else {
        game::gameSessionFlags() = flags & ~4u;
      }
      game::meGameSessionSetMode(1);
      break;
    }
    case kStateEnter:
      StartLoadStage(self);
      break;
    case kStateEnterFrontend:
      uiGameGotoFrontendEx(1);
      break;
    case kStateLeave:
      SwoopAway(self);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8261F2B8, LoadingBorder___MeSetLoadingBorderMode);

// LoadingBorder::_MePlayLeavesSfx(this): the leaves sound played once in the border's scene.
void LoadingBorder___MePlayLeavesSfx(uiLoadingBorder_s* self) {
  char cue[128] = {};
  std::memcpy(cue, "XACT_CUE_LEAVESLOAD_LEAVES", 27);  // 0x821562B8
  app::appScene_s* scene = self->border.scene.scene.system->scene;
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
}
DETIP_NATIVE(sub_8261F768, LoadingBorder___MePlayLeavesSfx);

// LoadingBorder::_MeAppearSweptIn(this): outside the modes 12 and 13 the dance's appearance swoops with the leaves'
// sound.
void LoadingBorder___MeAppearSweptIn(uiLoadingBorder_s* self) {
  const int32_t mode = self->mode;
  if (mode >= 12 && mode <= 13) {
    return;
  }
  Border___MePlayAppearSwoopOut(&self->border);
  LoadingBorder___MePlayLeavesSfx(self);
}
DETIP_NATIVE(sub_8261F7E8, LoadingBorder___MeAppearSweptIn);

// LoadingBorder::_MeAppearSweptOut(this): the active scene popped (once only in the panic modes), then the loading loop
// plays and the border counts as swept out.
void LoadingBorder___MeAppearSweptOut(uiLoadingBorder_s* self) {
  const int32_t mode = self->mode;
  bool pop = true;
  if (mode >= 5 && mode <= 6) {
    if (self->scenePopped != 0) {
      pop = false;
    } else {
      self->scenePopped = 1;
    }
  }
  if (pop) {
    app::appScene_s* scene = BorderActiveScene();
    if (scene != nullptr) {
      app::appScenePop(scene, 0);
    }
  }
  Border___MePlayLoadingLoop(&self->border);
  self->sweptOut = 1;
}
DETIP_NATIVE(sub_8261F838, LoadingBorder___MeAppearSweptOut);

// LoadingBorder::_MeDisappearSweptIn(this): the front buffer and the leaves cue let go, the swoop out played with the
// leaves' sound.
void LoadingBorder___MeDisappearSweptIn(uiLoadingBorder_s* self) {
  ReleaseFrontBuffer(self);
  StopLeavesCue(self);
  Border___MePlayDisappearSwoopOut(&self->border);
  LoadingBorder___MePlayLeavesSfx(self);
}
DETIP_NATIVE(sub_8261F908, LoadingBorder___MeDisappearSweptIn);

// LoadingBorder::_MeFinished(this): the loading scene (unit id 20) popped.
void LoadingBorder___MeFinished([[maybe_unused]] uiLoadingBorder_s* self) {
  app::appScenePop(appSceneGetSceneById(20), 0);
}
DETIP_NATIVE(sub_8261F990, LoadingBorder___MeFinished);

// LoadingBorder::InitStaticData(): the border's params copied from their asset, and the tips list built from the
// loading tips asset list (each tip may show from the first loading screen); the asset list freed (the original
// inlines assetIdArrayFree).
void LoadingBorder__InitStaticData() {
  char paramsName[128];
  char tipsName[128];
  game::gameAssetRefGetAidString("loadingBorderParams", paramsName);  // 0x821562D4
  const auto* params = static_cast<const uiLoadingBorderStaticParams_s*>(asset::assetManOpen(paramsName));
  g_params = *params;
  asset::assetManCloseUnitX(asset::meFindUnitByData(params));
  game::gameAssetRefGetAidString("loadingTips", tipsName);  // 0x821562E8
  asset::assetIdArray_s* list = asset::assetIdArrayAllocX(128, 0);
  asset::assetDbGetList(list, tipsName);
  const uint32_t count = list->aidList.listSize;
  auto* tips = static_cast<ds::dsList2_s*>(gl::glMemAlloc(sizeof(ds::dsList2_s)));
  ds::dsList2ConstructX(tips, static_cast<int32_t>(sizeof(uiLoadingBorderTip_s)), static_cast<int32_t>(count), 1);
  g_tips = tips;
  for (uint32_t tip = 0; tip < count; ++tip) {
    auto* entry = reinterpret_cast<uiLoadingBorderTip_s*>(g_tips->base.get() + static_cast<size_t>(g_tips->blockSize) * tip);
    entry->nextScreen = 0;
    CopyText(entry->aid, sizeof(entry->aid), reinterpret_cast<const char*>(list->aidList.base.get() + static_cast<size_t>(list->aidList.blockSize) * tip));
  }
  asset::assetIdArrayFree(list);
}
DETIP_NATIVE(sub_8261F9D0, LoadingBorder__InitStaticData);

// LoadingBorder::PanicButton(this, reason, quiet): the reason kept; a save failure (2) makes the wait for joining
// players forget its announcements, and the reasons 2, 3, 6 and 7 put a signed in profile back to mode 0; the save and
// load manager reset, the border in the panic mode 5; a load that stood in a save state ends it (state 11), and one about to enter (12) panics
// the border's state unless quiet.
void LoadingBorder__PanicButton(uiLoadingBorder_s* self, uint32_t reason, uint32_t quiet) {
  uiGameCanDoSetPanicReason(reason);
  const uint32_t kind = reason - 2;
  if (kind <= 5 && kind != 2 && kind != 3) {
    if (kind == 0) {
      game::gameLiveMainForgetAll();
    }
    if (game::gameProfileGetSignedIn() != 0) {
      game::meGameProfileSetMode(0);
    }
  }
  serialise::serialiseManagerReset();
  const uint32_t state = self->saveState;
  self->syncBegun = 0;
  self->mode = 5;
  switch (state) {
    case 1:
    case 2:
    case 4:
    case 5:
    case 6:
    case 8:
    case 9:
    case 10:
      EndSave(self, state);
      self->saveState = kStateLoading;
      break;
    case kStateEnter:
      // The original passes a third argument, 1, the native version does not take.
      if (quiet == 0) {
        SetMode(self, kStatePanic);
      }
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_8261FBE8, LoadingBorder__PanicButton);

// LoadingBorder::CancelSave() (name proposed): the showing loading border's save stopped as a panic would (state 14),
// the leaves swooping in with their sound.
void LoadingBorder__CancelSave() {
  uiLoadingBorder_s* border = g_active;
  if (border == nullptr) {
    return;
  }
  EndSave(border, border->saveState);
  border->saveState = kStateLeave;
  Border___MePlayDisappearSwoopIn(&border->border);
  LoadingBorder___MePlayLeavesSfx(border);
}
DETIP_NATIVE(sub_8261FDD0, LoadingBorder__CancelSave);

}  // namespace detip::native::ui
