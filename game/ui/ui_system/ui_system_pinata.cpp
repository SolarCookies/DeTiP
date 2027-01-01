// ui_system_pinata, native: the pinata game's ui system (stage 1 game/ui/ui_system/ui_system_pinata.cpp): its init (the
// shops' parameter tables copied from their params assets, the two pip lists kept open, the guide's lists, cues and
// timer from uiSystemParams) and kill, its tick (the guide's reminder line on a timer), the guide alerts it tracks, and
// the journal's opening and closing (the journal border scene, 124, with the music marked while it shows). Its message
// handler opens the journal page asked for once the journal is up, and a hyper list unit's link opens the journal where
// it points. The guide's refresh picks who voices the guide (the newest guide alert's tune, else the newest flagged
// avatar in the active scene) and rebuilds the guide text scene's line.

#include <algorithm>
#include <bit>
#include <iterator>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/app/app_scene.h"
#include "game/app/app_scene_types.h"
#include "game/asset/asset.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_msg_types.h"
#include "game/ui/ui_game.h"
#include "game/ui/ui_game/ui_game_shop.h"
#include "game/ui/ui_game_types.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_system_pending.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_border.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kNoHandle = 0xFFFFFFFFu;

// The two ui assets the system keeps open while it runs (the tweaks at 0x83D1E024, +0 and +4; the shops' tables
// follow them in the guest and are ui_game_shop's natively), and the word set while they are loaded (0x83DC23E4).
struct uiSystemPinataTweaks_s {
  Ptr<const asset::assetList_s> knownPips[2];
};

uiSystemPinataTweaks_s* Tweaks() {
  static uiSystemPinataTweaks_s* const tweaks = NewArray<uiSystemPinataTweaks_s>(1);
  return tweaks;
}

uint32_t g_tweaksLoaded = 0;

// The params assets' names: the system's own, the character event table, and the shops' tables.
constexpr const char* kNameUiParams = "uiSystemParams";             // 0x8214A268
constexpr const char* kNameCharacterEvents = "characterEventTable";  // 0x8214A278
constexpr const char* kNameHunterParams = "hunterParams";           // 0x82149F80
constexpr const char* kNameCalloutCost = "calloutCost";             // 0x82149F14
constexpr const char* kNamePetShopParams = "petShopParams";         // 0x82149F90
constexpr const char* kNameTinkerParams = "tinkerParams";           // 0x82149FD4

// An asset id's bytes (assetId_s as gameAssetRefGetAid fills it).
constexpr uint32_t kAidSize = 8;

// The guide's timer while it is off: a quiet NaN.
constexpr uint32_t kTimerOffBits = 0x7FC00000u;
constexpr uint32_t kExponentMask = 0x7F800000u;

// The guide speaker's sound (channel 7) and callout (107).
constexpr uint32_t kSfxGuideLine = 7;
constexpr int32_t kCalloutGuideLine = 107;

// The dsList2 blocks the guide's lists grow by.
constexpr int32_t kGuideListAllocSize = 10;

// The scenes the journal opens, and the handle list of the scenes over which it opens (122, the ingame alls).
constexpr uint32_t kSceneJournalBorder = 124;
constexpr uint32_t kSceneListJournal = 114;
constexpr uint32_t kSceneListIngameAll = 122;

// The app scene the guide's tune plays in (appSceneId_e 2, the UI master).
constexpr int32_t kAppSceneIdUIMaster = 2;

// The journal states and what they keep (journalState 1 to 10, set by the openers).
constexpr uint32_t kJournalStateMenu = 1;
constexpr uint32_t kJournalStateAvatar = 3;
constexpr uint32_t kJournalStateHowTo = 4;
constexpr uint32_t kJournalStateTagPage = 5;
constexpr uint32_t kJournalStatePlayerStatus = 6;
constexpr uint32_t kJournalStatePlayerLog = 7;
constexpr uint32_t kJournalStateSpace = 8;
constexpr uint32_t kJournalStateMenu58 = 9;
constexpr uint32_t kJournalStateComputerRecords = 10;
constexpr int32_t kJournalHowToContents = 39;
constexpr int32_t kJournalTagSection4 = 27;
constexpr uint32_t kShowEntryExtra = 22;

// The journal's sections the states open.
constexpr uint32_t kJournalMenuFirst = 0;
constexpr uint32_t kJournalMenu58 = 58;
constexpr uint32_t kJournalContentsHowTo = 14;
constexpr uint32_t kJournalAwardsAnimals = 1;
constexpr uint32_t kJournalAwardsSecond = 2;

// The 686 message state 3 builds: screen 2 of no section (63), the unset words 39 and 4, the avatar and its tag.
constexpr uint32_t kMsgJournalOpenPage = 686;
constexpr uint32_t kJournalScreenAvatar = 2;
constexpr uint32_t kJournalNoSection = 63;
constexpr uint32_t kJournalUnset12 = 39;
constexpr uint32_t kJournalUnset16 = 4;

// The tag classes the tag page state tells apart (supportPinataTagClassify): 0 an animal, 5 and 6 the second awards.
constexpr int32_t kTagClassAnimal = 0;
constexpr int32_t kTagClassSecondAwardsFirst = 5;
constexpr int32_t kTagClassSecondAwardsLast = 6;

// The game messages the pinata ui system handles.
constexpr int32_t kMsgAvatarGone = 160;
constexpr int32_t kMsgGameEvent = 482;
constexpr int32_t kMsgRefreshGuide = 672;
constexpr int32_t kMsgShopOnly = 683;
constexpr int32_t kMsgJournalUp = 690;

// The game event 482 that sets a callout's target: type 4 with no flag (fields[2]), its target in fields[3] and the two
// avatars of the callout in fields[0] and fields[1].
constexpr uint32_t kGameEventCalloutTarget = 4;

// The loctext entries of the guide file the guide text shows, and the guide text's empty line (0x82119F44).
constexpr const char* kLocFileGuide = "guide";              // 0x82152E08
constexpr const char* kLocPressButton = "pressButton";      // 0x82152E10
constexpr const char* kLocSelectWithCursor = "selectWithCursor";  // 0x82152DF4
constexpr char16_t kEmptyText[] = u"";

// The text asset id a scene's static texts are read with (128 characters, as XuiClass_Scene_Pinata's own callers).
constexpr uint32_t kLoctextIdSize = 128;

// The journal border's class and its XuiScene base, looked up once by the close (0x83D1FBA0, 0x83D1FB9C).
uiXuiClass_s* g_journalBorderClass = nullptr;
uiXuiClass_s* g_journalBorderBaseClass = nullptr;

uiSystemPinataState_s* State() {
  return uiSystemPinataGetState();
}

// The xui system the ui system runs (MeUiSystemInst +0x28).
uiXuiSystem_s* XuiSystem() {
  return uiSystemGetInst()->xuiSystem;
}

// The xui system's scene (its +0x64), the scene the openers pass the journal's transition.
app::appScene_s* MainScene() {
  return XuiSystem()->scene;
}

// The music player's tune (the pushed one, else the base one): its playing stream marked as kept while the journal
// shows (the stream's keepThroughSceneChange byte).
void MarkMusic(uint8_t showing) {
  entity::scenecontrol::entitySceneControlPinataAmbientTuneMusicPlayer_s& music = entity::scenecontrol::entitySceneControlPinataAmbientTuneGetMusicPlayer();
  entity::scenecontrol::entitySceneControlPinataAmbientTuneInst_s* player = music.pushed;
  if (player == nullptr) {
    player = music.base;
    if (player == nullptr) {
      return;
    }
  }
  const int32_t track = player->ambientStream;
  if (track == -1) {
    return;
  }
  player->streams->streams[track].keepThroughSceneChange = showing;
}

// The asset `name` stands for, opened (gameAssetRefGetAid into the frame's aid, then assetManOpen).
const void* OpenNamed(const char* name) {
  uint8_t aid[kAidSize];
  game::gameAssetRefGetAid(name, aid);
  return asset::assetManOpen_821D1CD0(aid);
}

// A shop's parameter table copied from its params asset, whose native record is the table's own type (the misc loader
// fills it from the installed json by field name).
template <typename Record>
void LoadTable(const char* name, Record* table) {
  const auto* data = static_cast<const Record*>(OpenNamed(name));
  *table = *data;
  asset::assetManCloseData(data);
}

// The last block of a dsList2 below its top.
uint8_t* LastBlock(const ds::dsList2_s* list, uint8_t* top) {
  return top - list->blockSize;
}

// The guide speaker says a line (sfx 7 with the cue, then callout 107) and becomes the one speaking.
void SpeakGuideLine(Ptr<avatar::avatarInst_s>* last, const char* cue) {
  uiSystemPinataState_s* state = State();
  uiSystemPinataReleaseGuideSfx();
  avatar::avatarSfxRequestExecDefault(*last, kSfxGuideLine, cue, 0, 0, 0, 1.0f);
  state->guideSpeaking = *last;
  avatar::avatarInst_s* speaker = *last;
  avatar::avatarCalloutExec(&speaker->_callout, kCalloutGuideLine, nullptr, nullptr, speaker, speaker);
}

}  // namespace

// The pinata ui system's state (0x82BA1618), made on first use with the journal's border and page ids at -1 as the
// guest's data has them.
uiSystemPinataState_s* uiSystemPinataGetState() {
  static uiSystemPinataState_s* const state = [] {
    uiSystemPinataState_s* made = NewArray<uiSystemPinataState_s>(1);
    made->journalBorder = kNoHandle;
    made->journalPage = kNoHandle;
    return made;
  }();
  return state;
}

const asset::assetList_s* uiSystemPinataGetKnownPips(uint32_t index) {
  return Tweaks()->knownPips[index];
}

// The ui system's init (rex_meOnInit): the hook context (8 bytes, the character event table at +4), the shops' tables
// copied from their params assets, the avatar ui, the two pip lists kept open, and the guide's lists, cues and timer
// (off) from uiSystemParams. Returns the hook context.
void* uiSystemPinata_meOnInit() {
  uiSystemPinata_s* system = static_cast<uiSystemPinata_s*>(gl::glMemAlloc(sizeof(uiSystemPinata_s)));
  const uiSystemParams_s* params = static_cast<const uiSystemParams_s*>(OpenNamed(kNameUiParams));
  uint8_t eventsAid[kAidSize];
  game::gameAssetRefGetAid(kNameCharacterEvents, eventsAid);
  system->characterEvents = game_event::gameEventCharacterTableInit(eventsAid);
  LoadTable(kNameHunterParams, uiGameShopHunterGetParams());
  LoadTable(kNameCalloutCost, uiGameShopCalloutGetParams());
  LoadTable(kNamePetShopParams, uiGameShopPetShopGetParams());
  LoadTable(kNameTinkerParams, uiGameShopTinkerGetParams());
  uiGameAvatarInit();
  uiSystemPinataTweaks_s* tweaks = Tweaks();
  tweaks->knownPips[1] = static_cast<const asset::assetList_s*>(asset::assetManOpen_821D1CD0(params->assetA));
  tweaks->knownPips[0] = static_cast<const asset::assetList_s*>(asset::assetManOpen_821D1CD0(params->assetB));
  g_tweaksLoaded = 1;
  uiSystemPinataState_s* state = State();
  state->guideFlag = 0;
  ds::dsList2ConstructX(&state->guideClouds, sizeof(int32_t), kGuideListAllocSize, 0);
  ds::dsList2ConstructX(&state->guideAlerts, sizeof(uint32_t), kGuideListAllocSize, 0);
  ds::dsList2ConstructX(&state->guideFlagged, sizeof(Ptr<avatar::avatarInst_s>), kGuideListAllocSize, 0);
  ds::dsList2ConstructX(&state->guideSpeakers, sizeof(Ptr<avatar::avatarInst_s>), kGuideListAllocSize, 0);
  state->guideSpeaking = nullptr;
  state->guideTune = kNoHandle;
  scene::sceneSfxUnitInit(&state->guideSfx);
  libcmt::strncpy_s(state->guideIntroCue, kGuideCueChars, params->introCue.c_str(), kGuideCueChars - 1);
  libcmt::strncpy_s(state->guideLineCue, kGuideCueChars, params->lineCue.c_str(), kGuideCueChars - 1);
  state->guideVolume = params->volume;
  state->guideTimer = std::bit_cast<float>(kTimerOffBits);
  state->guideInterval = params->interval;
  state->guideRefresh = 0;
  state->guideTextScene = kNoHandle;
  state->guideShownAlert = kNoHandle;
  state->guideShownSpeaker = nullptr;
  state->guideParam2 = params->param2;
  std::copy(std::begin(params->pressEffectOpacityKeys), std::end(params->pressEffectOpacityKeys), state->pressEffectOpacityKeys);
  std::copy(std::begin(params->pressEffectScaleKeys), std::end(params->pressEffectScaleKeys), state->pressEffectScaleKeys);
  asset::assetManCloseData(params);
  return system;
}
DETIP_NATIVE(sub_825B58E0, uiSystemPinata_meOnInit);

// The ui system's kill (meOnKill)(system): the character event table and the hook context freed, the guide's lists
// destroyed, its sfx released and its tune stopped, and the two pip lists closed.
void uiSystemPinata_meOnKill(void* system) {
  uiSystemPinata_s* pinata = static_cast<uiSystemPinata_s*>(system);
  gl::glMemFree(pinata->characterEvents);
  pinata->characterEvents = nullptr;
  gl::glMemFree(pinata);
  uiSystemPinataState_s* state = State();
  state->guideFlag = 0;
  ds::dsList2Destruct(&state->guideClouds);
  uiSystemPinataReleaseGuideSfx();
  uiSystemPinataStopGuideTune();
  ds::dsList2Destruct(&state->guideAlerts);
  ds::dsList2Destruct(&state->guideFlagged);
  ds::dsList2Destruct(&state->guideSpeakers);
  uiSystemPinataTweaks_s* tweaks = Tweaks();
  if (tweaks->knownPips[1] != nullptr) {
    asset::assetManCloseData(tweaks->knownPips[1]);
    tweaks->knownPips[1] = nullptr;
  }
  if (tweaks->knownPips[0] != nullptr) {
    asset::assetManCloseData(tweaks->knownPips[0]);
    tweaks->knownPips[0] = nullptr;
  }
  g_tweaksLoaded = 0;
}
DETIP_NATIVE(sub_825B5C28, uiSystemPinata_meOnKill);

// The ui system's tick (uiSystemPinata_meOnTick): the guide refreshed when asked; while its timer runs (not NaN) it
// counts down by the frame's seconds, and at 0 the guide's tune starts again, or the newest speaker says the reminder
// line and the timer starts again.
void uiSystemPinata_meOnTick() {
  uiSystemPinataState_s* state = State();
  if (state->guideRefresh != 0) {
    uiSystemPinataRefreshGuideText();
    state->guideRefresh = 0;
  }
  if ((std::bit_cast<uint32_t>(state->guideTimer) & kExponentMask) == kExponentMask) {
    return;
  }
  const float timer = state->guideTimer - app::appGetDeltaTick();
  state->guideTimer = timer;
  if (timer > 0.0f) {
    return;
  }
  if (static_cast<int32_t>(state->guideTune) != -1) {
    uiSystemPinataStartGuideTune(0);
    return;
  }
  if (state->guideSpeaking == nullptr) {
    return;
  }
  Ptr<avatar::avatarInst_s>* last = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(LastBlock(&state->guideSpeakers, state->guideSpeakers.top));
  SpeakGuideLine(last, state->guideLineCue);
  state->guideTimer = state->guideInterval;
}
DETIP_NATIVE(sub_825B6090, uiSystemPinata_meOnTick);

// _uiSystemPinataKillJournal(scene): the journal's scene popped (opened from the garden: the journal's scenes destroyed
// and the topmost garden scene popped instead), the journal closed and the music unmarked. Without a scene only the
// last two.
void _uiSystemPinataKillJournal(app::appScene_s* scene) {
  uiSystemPinataState_s* state = State();
  if (scene != nullptr) {
    if (state->journalFromGarden != 0) {
      meDestroyScenesInList(XuiSystem()->handleManager, kSceneListJournal);
      scene = garden::gardenMainGetTopMostGardenScene();
    }
    app::appScenePop(scene, 0);
  }
  state->journalState = kJournalStateClosed;
  state->journalTarget.tag = 0;
  MarkMusic(0);
}
DETIP_NATIVE(sub_825B61A0, _uiSystemPinataKillJournal);

// meStartToJournalTransition(scene): the journal border scene opened for the signed in user over the top scene of the
// ingame alls (its owner the border's), its id kept, and the music marked. The scene is not used.
void meStartToJournalTransition([[maybe_unused]] app::appScene_s* scene) {
  uiSystemInst_s* inst = uiSystemGetInst();
  uiXuiSystem_s* system = inst->xuiSystem;
  if (system != nullptr) {
    uiXuiHandleManager_s* handles = system->handleManager;
    uint32_t top = kNoHandle;
    const uiXuiHandleList_s* scenes = handles->lists[kSceneListIngameAll];
    if (scenes != nullptr) {
      const ds::dsList_s* nodes = scenes->list;
      if (nodes != nullptr && nodes->listSize != 0) {
        top = reinterpret_cast<const uiXuiHandleNode_s*>(nodes->base.get())->handle;
      }
    }
    const uiXuiScene_s* instance = XuiSystem_c__GetInstance(handles, top);
    // Retail reads the owner (+12) of a missing instance from guest address 12, zero; natively there is none.
    obj::objInst_s* owner = instance != nullptr ? instance->owner.get() : nullptr;
    State()->journalBorder = uiXuiSystemOpenScene(system, kSceneJournalBorder, nullptr, inst->user, owner, 0, kNoHandle, 0, 0, 0, 0);
  }
  MarkMusic(1);
}
DETIP_NATIVE(sub_825B6260, meStartToJournalTransition);

// uiSystemPinataShowJournalEntryForTag(scene, page, tag, extra): unless the journal is opening already, it opens on the
// entry of the tag's species, with the page and extra kept for when it is up.
void uiSystemPinataShowJournalEntryForTag(app::appScene_s* scene, uint32_t page, int32_t tag, uint32_t extra) {
  uiSystemPinataState_s* state = State();
  if (state->journalState != 0) {
    return;
  }
  state->journalState = kJournalStateTagEntry;
  state->journalTarget.tag = support::supportPinataAnimalGetBaseTag(tag);
  state->journalPage = page;
  state->journalExtra = extra;
  meStartToJournalTransition(scene);
}
DETIP_NATIVE(sub_825B6350, uiSystemPinataShowJournalEntryForTag);

// uiSystemPinataCloseJournal(scene, closePage, fromGarden): the journal border marked exiting and swooped
// (Border::_MePlayAppearSwoopIn) and forgotten; the page scene closed, its transitions stopped and destroyed when asked,
// and forgotten. The scene is not used.
void uiSystemPinataCloseJournal([[maybe_unused]] app::appScene_s* scene, uint32_t closePage, uint32_t fromGarden) {
  uiSystemPinataState_s* state = State();
  uiXuiSystem_s* system = XuiSystem();
  const uint32_t border = state->journalBorder;
  if (static_cast<int32_t>(border) != -1) {
    state->journalFromGarden = fromGarden;
    const uiXuiHandle handle = uiXuiHandleManagerGetObj(system->handleManager, border);
    if (g_journalBorderClass == nullptr) {
      g_journalBorderClass = uiXuiFindClass(u"JournalBorder");    // 0x8214A24C
      g_journalBorderBaseClass = uiXuiFindClass(u"XuiScene");     // 0x82127A3C
    }
    void* object = nullptr;
    uiXuiObjectFromHandle(handle, &object);
    JournalBorder_s* journal = static_cast<JournalBorder_s*>(object);
    journal->exiting = 1;
    Border___MePlayAppearSwoopIn(reinterpret_cast<uiBorder_s*>(&journal->border));
    state->journalBorder = kNoHandle;
  }
  const uint32_t page = state->journalPage;
  if (static_cast<int32_t>(page) == -1) {
    return;
  }
  if (closePage != 0) {
    uiXuiScene_s* instance = XuiSystem_c__GetInstance(system->handleManager, page);
    if (instance != nullptr) {
      XuiClass_Scene___MeCloseFromHandle(instance);
      const uiXuiHandle object = uiXuiHandleManagerGetObj(instance->system->handleManager, instance->id);
      if (object != 0) {
        uiXuiSceneInterruptTransitions(object);
        uiXuiDestroyObject(object);
      }
    }
  }
  state->journalPage = kNoHandle;
}
DETIP_NATIVE(sub_825B63A8, uiSystemPinataCloseJournal);

namespace {

// Unless the journal is already opening, it opens in `journal` on the page, keeping `kept` (a tag or a flag) for it.
void OpenJournalIn(uint32_t journal, uint32_t page, int32_t kept) {
  app::appScene_s* scene = MainScene();
  uiSystemPinataState_s* state = State();
  if (state->journalState != 0) {
    return;
  }
  state->journalPage = page;
  state->journalState = journal;
  state->journalTarget.tag = kept;
  meStartToJournalTransition(scene);
}

}  // namespace

// uiSystemPinataOpenJournalSpace() (native only, ui_system.h): the journal opened at its garden space page, as the
// links of kind 6 open it.
void uiSystemPinataOpenJournalSpace() {
  OpenJournalIn(kJournalStateSpace, kNoHandle, 0);
}

// uiSystemPinataOpenJournalPageForHyperListUnit(unit, page, tag): the journal opened where the unit's selected link
// points: kind 1 a species' entry, kind 3 the tag's page, kinds 4 to 7 and 16 journal sections; the rest nothing.
void uiSystemPinataOpenJournalPageForHyperListUnit(uiXuiHyperListUnit_s* unit, uint32_t page, uint32_t tag) {
  const uiXuiHyperListLink_s* link = &unit->links[unit->selected];
  switch (static_cast<uint32_t>(link->kind)) {
    case 1:
      uiSystemPinataShowJournalEntryForTag(MainScene(), page, link->data, kShowEntryExtra);
      break;
    case 3:
      OpenJournalIn(kJournalStateTagPage, page, static_cast<int32_t>(tag));
      break;
    case 4:
      OpenJournalIn(kJournalStatePlayerStatus, page, 0);
      break;
    case 5:
      OpenJournalIn(kJournalStatePlayerLog, page, 0);
      break;
    case 6:
      OpenJournalIn(kJournalStateSpace, page, 0);
      break;
    case 7:
      OpenJournalIn(kJournalStateSpace, page, 1);
      break;
    case 16:
      OpenJournalIn(kJournalStateHowTo, page, kJournalTagSection4);
      break;
    default:
      break;
  }
}
DETIP_NATIVE(sub_825B64A8, uiSystemPinataOpenJournalPageForHyperListUnit);

// An alert showing the guide tracked (uiSystemPinataTrackGuideAlert)(alert, showing, now): added to or taken off the
// guide's alerts, then the guide refreshed now or on the next tick. An alert not tracked is left alone.
void uiSystemPinataTrackGuideAlert(uint32_t alert, uint32_t showing, uint32_t now) {
  uiSystemPinataState_s* state = State();
  ds::dsList2_s* list = &state->guideAlerts;
  if (showing != 0) {
    const uint32_t block = alert;
    ds::dsList2InsertAndSetBlock(list, &block);
  } else {
    uint32_t* top = reinterpret_cast<uint32_t*>(list->top.get());
    uint32_t* element = reinterpret_cast<uint32_t*>(list->base.get());
    while (element < top && *element != alert) {
      ++element;
    }
    if (!(element < top)) {
      return;
    }
    ds::dsList2RemoveBlock(list, element);
  }
  if (now != 0) {
    uiSystemPinataRefreshGuideText();
  } else {
    state->guideRefresh = 1;
  }
}
DETIP_NATIVE(sub_825B66B8, uiSystemPinataTrackGuideAlert);

namespace {

// The journal page the state asks for, opened now that the journal is up (by the state, 1 to 10).
void OpenRequestedJournalPage() {
  uiSystemPinataState_s* state = State();
  const int32_t kept = state->journalTarget.tag;
  switch (state->journalState) {
    case kJournalStateMenu:
      support::supportPinataMsg_Send_JournalOpenMenu(kJournalMenuFirst);
      break;
    case kJournalStateTagEntry:
      support::supportPinataMsg_Send_JournalOpenForTag(kept, state->journalExtra);
      break;
    case kJournalStateAvatar: {
      const avatar::avatarInst_s* avatar = state->journalTarget.avatar;
      support::supportPinataMsgJournalOpen_s msg;
      obj::objMsgInit(&msg.head, kMsgJournalOpenPage);
      msg.avatar = const_cast<avatar::avatarInst_s*>(avatar);
      msg.kind = kJournalScreenAvatar;
      msg.item = kJournalNoSection;
      msg.layout12 = kJournalUnset12;
      msg.layout16 = kJournalUnset16;
      msg.index = static_cast<uint32_t>(avatar->_pinata.tag);
      msg.topItem = 0;
      msg.scroll = 0;
      support::_meSendMessageToJournal(&msg.head);
      break;
    }
    case kJournalStateHowTo:
      if (kept == kJournalHowToContents) {
        support::supportPinataMsg_Send_JournalOpenContents(kJournalContentsHowTo, 0);
      } else {
        support::supportPinataMsg_Send_JournalOpenHowTo(static_cast<uint32_t>(kept));
      }
      break;
    case kJournalStateTagPage: {
      const int32_t kind = support::supportPinataTagClassify(kept);
      if (kind == kTagClassAnimal) {
        support::supportPinataMsg_Send_JournalOpenAwards(kJournalAwardsAnimals, 0, 0);
      } else if (kind >= kTagClassSecondAwardsFirst && kind <= kTagClassSecondAwardsLast) {
        support::supportPinataMsg_Send_JournalOpenAwards(kJournalAwardsSecond, 0, 0);
      } else {
        support::supportPinataMsg_Send_JournalOpenPlayerStatus();
      }
      break;
    }
    case kJournalStatePlayerStatus:
      support::supportPinataMsg_Send_JournalOpenPlayerStatus();
      break;
    case kJournalStatePlayerLog:
      support::supportPinataMsg_Send_JournalOpenPlayerLog(0);
      break;
    case kJournalStateSpace:
      support::supportPinataMsg_Send_JournalOpenSpace(static_cast<uint32_t>(kept));
      break;
    case kJournalStateMenu58:
      support::supportPinataMsg_Send_JournalOpenMenu(kJournalMenu58);
      break;
    case kJournalStateComputerRecords:
      support::supportPinataMsg_Send_JournalOpenComputerRecords(0);
      break;
    default:
      break;
  }
}

// Message 482 (a game event): an event setting a callout's target gives it to the fight alert of the current player's
// alerts that matches the event's two avatars (by their tags). The alerts are searched from the last.
void SetCalloutTarget(const support::supportPinataGameEvent_s* event) {
  if (event->type != kGameEventCalloutTarget || event->fields[2].value != 0) {
    return;
  }
  const uint32_t target = event->fields[3].word;
  if (target == 0) {
    return;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return;
  }
  const ds::dsList_s* list = player->profile->alerts->items;
  const int32_t first = static_cast<const avatar::avatarInst_s*>(event->fields[0].pointer.get())->_pinata.tag;
  const int32_t second = static_cast<const avatar::avatarInst_s*>(event->fields[1].pointer.get())->_pinata.tag;
  if (list->top == list->base) {
    return;
  }
  const int32_t blockSize = static_cast<int32_t>(list->blockSize);
  uint8_t* base = list->base;
  for (int32_t i = static_cast<int32_t>(list->listSize) - 1; i >= 0; --i) {
    const player::playerAlertEntry_s* entry = reinterpret_cast<const player::playerAlertEntry_s*>(base + blockSize * i);
    uiGameAlertSavedFight_s* fight = reinterpret_cast<uiGameAlertSavedFight_s*>(entry->savedAlert.get());
    if (static_cast<int32_t>(fight->head.kind) == static_cast<int32_t>(kSavedAlertFight) && fight->tagA == first && fight->tagB == second) {
      fight->unknown_1C = target;
      return;
    }
  }
}

}  // namespace

// The pinata ui system's message hook (meOnMessage)(system, msg): a game event (482, a callout's target), an avatar
// taken off the guide's flagged list (160, the guide refreshed), the guide's refresh asked (672), the journal up (690,
// the page it was asked for opened). Then, unless a client gets the shop only message (683), the current player's shop
// unlockables handle it. Answers what they answer, else 1 when the journal page was handled.
uint32_t uiSystemPinata_meOnMessage([[maybe_unused]] void* system, void* msg) {
  obj::objMsg_s* message = static_cast<obj::objMsg_s*>(msg);
  uiSystemPinataState_s* state = State();
  uint32_t handled = 0;
  const int32_t id = static_cast<int32_t>(message->id);
  if (id == kMsgGameEvent) {
    SetCalloutTarget(reinterpret_cast<const support::supportPinataMsgGameEvent_s*>(message)->event);
  } else if (id == kMsgAvatarGone) {
    const avatar::avatarInst_s* avatar = reinterpret_cast<const support::supportPinataMsgAvatar_s*>(message)->avatar;
    ds::dsList2_s* flagged = &state->guideFlagged;
    Ptr<avatar::avatarInst_s>* top = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(flagged->top.get());
    for (Ptr<avatar::avatarInst_s>* element = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(flagged->base.get()); element < top; ++element) {
      if (*element == avatar) {
        ds::dsList2RemoveBlock(flagged, element);
        uiSystemPinataRefreshGuideText();
        break;
      }
    }
  } else if (id == kMsgRefreshGuide) {
    state->guideRefresh = 1;
  } else if (id == kMsgJournalUp) {
    OpenRequestedJournalPage();
    handled = 1;
  }

  if (live::liveSessionInstIsClient(0) != 0 && static_cast<int32_t>(message->id) == kMsgShopOnly) {
    return handled;
  }
  player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  if (player == nullptr) {
    return handled;
  }
  player::profileInst_s* profile = player->profile;
  if (profile == nullptr) {
    return handled;
  }
  uiGameShopUnlockablesManagerInst_s* shop = profile->unlockables;
  if (shop == nullptr) {
    return handled;
  }
  return uiGameShopUnlockablesManagerInstMessageHandler(shop, message);
}
DETIP_NATIVE(sub_825B5D18, uiSystemPinata_meOnMessage);

namespace {

// The scene object of a guide alert's scene id.
uiXuiScenePinata_s* GuideAlertObject(uint32_t id) {
  const uiXuiHandle object = uiXuiHandleManagerGetObj(XuiSystem()->handleManager, id);
  return static_cast<uiXuiScenePinata_s*>(entity::scenecontrol::XuiClass_Scene_Pinata__GetObjectFromHandle(object));
}

// The newest speaker says the guide's intro line unless it is the one speaking already. Returns whether the guide's
// timer starts again; without speakers the guide's sfx is let go.
bool VoiceThroughLastSpeaker() {
  uiSystemPinataState_s* state = State();
  ds::dsList2_s* speakers = &state->guideSpeakers;
  uint8_t* top = speakers->top;
  if (top == speakers->base) {
    uiSystemPinataReleaseGuideSfx();
    return false;
  }
  Ptr<avatar::avatarInst_s>* last = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(LastBlock(speakers, top));
  if (*last == state->guideSpeaking) {
    return true;
  }
  SpeakGuideLine(last, state->guideIntroCue);
  return true;
}

// The newest guide alert's tune played through the UI master scene's sfx (the alert told so, its vtable's +0x90)
// unless it plays already. Returns whether the guide's timer starts again; without a UI master scene nothing happens.
bool VoiceThroughLastAlert(uint8_t* alertsTop) {
  app::appScene_s* scene = nullptr;
  bool found = false;
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == kAppSceneIdUIMaster) {
      scene = unit.scene;
      found = true;
      break;
    }
  }
  if (!found || scene == nullptr) {
    return false;
  }
  uiSystemPinataState_s* state = State();
  const uint32_t* last = reinterpret_cast<const uint32_t*>(LastBlock(&state->guideAlerts, alertsTop));
  if (*last == state->guideTune) {
    return true;
  }
  uiSystemPinataReleaseGuideSfx();
  scene::sceneSfxUnitRequestPlay(&scene->sfx, &state->guideSfx, 0, nullptr, state->guideIntroCue, 0, nullptr, state->guideVolume);
  uiXuiScenePinata_s* alert = GuideAlertObject(*last);
  alert->scene.vtable->slot90(&alert->scene);
  state->guideTune = *last;
  return true;
}

// The guide text scene shows the loctext entry `name` of the guide file filled with `args` (released after), its
// fallback text emptied first.
void ShowGuideLine(GuideText_s* scene, uiLocTextArgList_s* args, const char* name) {
  char id[kLoctextIdSize];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&scene->base, id);
  const void* loctext = XuiClass_Scene_Pinata__GetStaticTextLoctext(scene->base.scene.desc.package, reinterpret_cast<const uint8_t*>(id));
  const char16_t* text = uiLocTextPinataGetParsedTextFromOpenAsset(loctext, kLocFileGuide, name, args);
  uiLocTextArgListRelease(args);
  libcmt::wcsncpy_s(scene->fallback, kGuideTextSize, kEmptyText, kGuideTextSize - 1);
  GuideText__SetText(scene, text);
}

}  // namespace

// uiSystemPinataRefreshGuideText(): the guide's speakers rebuilt from its flagged avatars in the active scene and its
// timer stopped; the newest guide alert's tune plays, or without alerts the newest speaker says the intro line, and the
// timer starts again. Then the guide text scene shows the alert's line ("pressButton"), the speaker's species
// ("selectWithCursor"), or nothing. (The original answers what SetText left in r3; its callers drop it.)
void uiSystemPinataRefreshGuideText() {
  uiSystemPinataState_s* state = State();
  ds::dsList2_s* speakers = &state->guideSpeakers;
  uint8_t* speakersFirst = speakers->base;
  const app::appSceneUnit_s* activeUnit = app::appSceneGetWorkspace()->activeScene;
  Ptr<avatar::avatarInst_s>* element = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(state->guideFlagged.base.get());
  Ptr<avatar::avatarInst_s>* flaggedTop = reinterpret_cast<Ptr<avatar::avatarInst_s>*>(state->guideFlagged.top.get());
  state->guideTimer = std::bit_cast<float>(kTimerOffBits);
  speakers->top = speakersFirst;
  speakers->listSize = 0;
  const app::appScene_s* activeScene = activeUnit != nullptr ? activeUnit->scene.get() : nullptr;
  for (; element < flaggedTop; ++element) {
    if ((*element)->scene == activeScene) {
      ds::dsList2InsertAndSetBlock(speakers, element);
    }
  }

  uint8_t* alertsTop = state->guideAlerts.top;
  bool restartTimer;
  if (alertsTop == state->guideAlerts.base) {
    uiSystemPinataStopGuideTune();
    restartTimer = VoiceThroughLastSpeaker();
  } else {
    restartTimer = VoiceThroughLastAlert(alertsTop);
  }
  if (restartTimer) {
    state->guideTimer = state->guideInterval;
  }

  GuideText_s* scene = static_cast<GuideText_s*>(uiSystemPinataGetGuideTextScene());
  if (scene == nullptr) {
    return;
  }
  if (static_cast<int32_t>(state->guideTune) != -1) {
    uiXuiScenePinata_s* alert = GuideAlertObject(state->guideTune);
    const char16_t* line = alert->scene.vtable->getEmptyText(&alert->scene);
    if (line != nullptr && line[0] != 0) {
      uiLocTextArgList_s* args = uiLocTextArgListInit();
      const int32_t length = xapi::lstrlenW(line);
      uiLocTextArgListAddTextArg(args, line, static_cast<uint32_t>(length + 1));
      ShowGuideLine(scene, args, kLocPressButton);
    } else {
      GuideText__SetText(scene, kEmptyText);
    }
    state->guideShownAlert = state->guideTune;
    return;
  }
  avatar::avatarInst_s* speaking = state->guideSpeaking;
  if (speaking != nullptr) {
    const int32_t tag = speaking->_pinata.tag;
    uiLocTextArgList_s* args = uiLocTextArgListInit();
    uiLocTextArgListAddTagNameArg(args, tag);
    ShowGuideLine(scene, args, kLocSelectWithCursor);
    state->guideShownSpeaker = state->guideSpeaking;
    return;
  }
  if (state->guideShownSpeaker == nullptr && static_cast<int32_t>(state->guideShownAlert) == -1) {
    return;
  }
  GuideText__SetText(scene, kEmptyText);
  state->guideShownAlert = kNoHandle;
  state->guideShownSpeaker = nullptr;
}
DETIP_NATIVE(sub_825B6758, uiSystemPinataRefreshGuideText);

}  // namespace detip::native::ui

namespace detip::native::support {

// The pinatas flagged to the guide (+156 of the pinata ui system's state) and whether the list changed (+460). Native
// only: the juice writes both in place.
ds::dsList2_s* supportPinataGetFlaggedList() {
  return &ui::uiSystemPinataGetState()->guideFlagged;
}

uint32_t* supportPinataGetFlaggedChanged() {
  return &ui::uiSystemPinataGetState()->guideRefresh;
}

}  // namespace detip::native::support
