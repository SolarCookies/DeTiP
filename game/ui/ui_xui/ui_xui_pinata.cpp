// ui_xui_pinata, native: the game's xui system (XuiSystemPinata over XuiSystem_c: its couch join timer, the couch
// social join button, the project classes) and the vision card code the linker placed after it: a card's bit string
// (one '0' or '1' per bit) read field by field into a card, any bad field raising the decode error flag; the card's
// place, date and use checks and what it gives (money, garden switches, items, pinatas); the encoder that writes a card
// back as a bit string; and the card's switches (credits, tricks, views, unlocks, garden repaints, volumes, presets).
//
// The vision light (the vision workspace's camera) is only touched when the workspace is set up: the original then
// writes through guest address 0. Other reads the original makes through a null pointer are noted where they stop.

#include <bit>
#include <cstring>
#include <initializer_list>
#include <string>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_support.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/app/app_trap_areas.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_couchsocial.h"
#include "game/diggablesurface/diggablesurface.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_prop/entity_avatar_pinata_prop.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal.h"
#include "game/entity/entity_body/entity_body_pinata/entity_body_pinata_animal/entity_body_pinata_animal_tricks.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_ambienttune.h"
#include "game/garden/garden.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/player/player.h"
#include "game/scene/scene_control.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/stats/stats.h"
#include "game/support/support_core_types.h"
#include "game/support/support_pinata_animal.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_label_types.h"
#include "game/support/support_pinata_msg.h"
#include "game/tags/tags.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_pinata.h"
#include "game/ui/ui_xui/ui_xui_pinata_pending.h"
#include "game/vision/vision.h"
#include "lib/fwaudio/audiosystemwrapper.h"

namespace detip::native::ui {

namespace {

// ---------------------------------------------------------------------------------------------------------------------
// The module's globals
// ---------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kDecodeBitsSize = 1032;  // 0x83D21720 up to the encoder's cards at 0x83D21B28

uint32_t gSecondCursorPending = 0;           // 0x83D21714
uint32_t gDecodeError = 0;                   // 0x83D21718 set by any bad field
Ptr<uiVisionCard_s> gDecodeChain;            // 0x83D2171C the cards being decoded
char gDecodeBits[kDecodeBitsSize];           // 0x83D21720 the code as bit characters
uiVisionDecodeState_s gDecodeState{};        // 0x82BA1168
uiVisionCardsWorkspace_s gCards{};           // 0x83D21B28
uint32_t gUnlockMode = 0;                    // 0x83E9AAE4 3 lets the unlock switches work
char gWriteDigits[33];                       // 0x83E9E79C meVisionWriteBits' digits

// ---------------------------------------------------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------------------------------------------------

constexpr float kJoinBlock = 2.0f;      // 0x820E6F80 seconds the couch join stays blocked
constexpr float kForever = -1.0f;       // 0x820F5ABC
constexpr float kLevelScale = 0.01f;    // 0x820E62A4 a level of 100 is 1
constexpr float kPerMinute = std::bit_cast<float>(0x3A360B61u);  // 1 / 1440, 0x821617DC
constexpr float kPerHour = std::bit_cast<float>(0x3D2AAAABu);    // 1 / 24, 0x821612BC
constexpr float kPerSecond = std::bit_cast<float>(0x37422E45u);  // 1 / 86400, 0x82161198
constexpr float kValueMultiplier = std::bit_cast<float>(0x3F866666u);  // 1.05, 0x82161D80

constexpr int32_t kTagNone = 1;           // a tag field that names no tag
constexpr int32_t kTagMax = 2259;
constexpr uint32_t kNoKey = 0xFFFFFFFFu;

// The app scene ids the card code tests.
constexpr int32_t kSceneIdGarden = 1;
constexpr int32_t kSceneIdJournal = 18;
constexpr int32_t kSceneIdNone = 29;    // what the tick uses without a scene unit

// The tag classes the card code tests.
constexpr int32_t kClassPinata = 0;
constexpr int32_t kClassCollectable = 2;
constexpr int32_t kClassAccessory = 4;
constexpr int32_t kClassItem = 12;
constexpr int32_t kClassHouse = 18;
constexpr int32_t kClassAward = 26;
constexpr int32_t kClassCount = 45;
constexpr int32_t kClassEverything = 46;

// The keys a card's bit string is scrambled with, by its column's check digit (0x82BA1020, 9 characters each).
constexpr const char* kCardKeys[16] = {
    "111100001", "111000010", "110100101", "110000110", "101101001", "101001010", "100101101", "100001110",
    "100001111", "100101100", "101001011", "101101000", "110000110", "110100101", "111000010", "111100001",
};

constexpr char kHexDigits[] = "0123456789ABCDEF";  // 0x82BF8140

// The trigger kind bytes by a card's trigger (0x82BA1160), the item rewards by its wildcard reward less 1
// (0x820D2EB4), and the seconds of each cooldown unit (0x8215A70C: an hour, a day, a week, four weeks).
constexpr uint8_t kTriggerBytes[8] = {0x12, 0x1A, 0x06, 0x17, 0x04, 0x14, 0x00, 0x00};
constexpr uint32_t kItemRewards[3] = {10, 20, 21};
constexpr float kCooldowns[4] = {3600.0f, 86400.0f, 604800.0f, 2419200.0f};

// The game regions a card's region bits stand for (0x8215A6F0).
constexpr uint32_t kRegions[7] = {0x0FF, 0x101, 0x102, 0x1FC, 0x201, 0x2FE, 0x3FF};
constexpr uint32_t kFirstYear = 2007;  // card dates count years from here

// The weather fields a card picks (0x82BF80B0) and the seconds of a weather time's unit.
constexpr uint32_t kWeatherFields[5] = {5, 6, 7, 8, 9};
constexpr uint32_t kSecondsPerUnit[4] = {1, 60, 3600, 86400};
constexpr uint32_t kWeatherControllerDef = 142;

// The preset cards a 0xF000 switch picks by its low byte (0x82BF8018): the id and the tag the card gets.
struct PresetCard {
  uint16_t id;
  int32_t tag;
};
constexpr PresetCard kPresetCards[19] = {
    {1, 471}, {2, 1620}, {3, 704}, {4, 705}, {5, 337}, {6, 1623}, {28, 460}, {29, 451}, {30, 334}, {31, 1626},
    {27, 452}, {26, 342}, {15, 474}, {14, 1922}, {13, 2007}, {12, 1936}, {11, 2004}, {10, 743}, {0, 1918},
};
constexpr uint32_t kPresetCooldownUnit = 3;
constexpr uint32_t kPresetCooldownUnits = 12;

// The strings the original keeps in its data.
constexpr char kLeaveCue[] = "XACT_CUE_COUCHSOCIAL_PLAYERLEAVES";  // 0x8215A668
constexpr char kJoinCue[] = "XACT_CUE_COUCHSOCIAL_PLAYERJOINS";    // 0x8215A68C
constexpr char16_t kMoneyFormat[] = u"%u";                          // 0x82134290
constexpr char kPlainSheepName[] = "Bigsheep";                      // 0x8215A71C
constexpr char kCapitalSheepName[] = "BIGsheep";                    // 0x8215A728
constexpr char kCategorySfx[] = "Sfx";                              // 0x82113F08
constexpr char kCategoryMusic[] = "Music";                          // 0x82113F0C
constexpr char kCategorySpeech[] = "Speech";                        // 0x82113F14

// The stats the card code sets.
constexpr uint32_t kStatVisionSeen = 4604;
constexpr uint32_t kStatVisionAlert = 9052;
constexpr uint32_t kStatVisionUnlocked = 9332;
constexpr uint32_t kStatVisionLocked = 9344;
constexpr uint32_t kStatPinata = 9351;
constexpr uint32_t kStatItem = 9355;
constexpr uint32_t kStatPest = 9356;
constexpr uint32_t kStatItemReward = 9357;
constexpr uint32_t kStatItemExtra = 9358;
constexpr uint32_t kStatTime = 9359;
constexpr uint32_t kStatWeather = 9360;
constexpr uint32_t kStatCreditsSet = 9361;
constexpr uint32_t kStatCredited = 9362;
constexpr uint32_t kStatMoney = 9363;
constexpr uint32_t kStatRuffianAsked = 9364;
constexpr uint32_t kStatRuffiansAwayPester = 9365;
constexpr uint32_t kStatRuffiansAway = 9366;
constexpr uint32_t kStatShowSeen = 9367;
constexpr uint32_t kStatSwitch = 9130;

constexpr uint32_t kMsgSetStat = 648;
constexpr uint32_t kMsgSwitches = 438;
constexpr uint32_t kRichMoney = 999999999;  // what the guest has to spend in its own garden

// The character lines the card code says (table 383 and 388).
constexpr int32_t kTableVision = 383;
constexpr int32_t kTableMoney = 388;
constexpr uint32_t kLineGreet = 206;
constexpr uint32_t kLineCannotPay = 207;
constexpr uint32_t kLineRefusedMoney = 208;
constexpr uint32_t kLineAskMoney = 209;
constexpr uint32_t kLineVision = 210;

// The ways a show request comes: the pinata standing in the garden, or one the card only names.
constexpr uint32_t kShowFromGarden = 85;
constexpr uint32_t kShowNamed = 170;
constexpr uint32_t kSceneHouse = 116;
constexpr uint32_t kJournalPage = 22;

// The vision lights.
constexpr uint32_t kLightRefused = 2;
constexpr uint32_t kLightFailed = 3;
constexpr uint32_t kLightBusy = 4;

// meVisionTick's steps.
enum VisionStep : uint32_t {
  kStepIdle = 0,
  kStepCheckKind = 1,
  kStepValidate = 2,
  kStepWaitAlert = 3,
  kStepBudget = 4,
  kStepGiven = 5,
  kStepApply = 6,
  kStepFree = 7,
};

// Why a card was refused (the decoder's refusal).
constexpr uint32_t kRefusedUsedUp = 1;
constexpr uint32_t kRefusedItem = 2;
constexpr uint32_t kRefusedTag = 3;
constexpr uint32_t kRefusedHour = 4;
constexpr uint32_t kRefusedDate = 5;
constexpr uint32_t kRefusedPlace = 6;
constexpr uint32_t kRefusedPlayer = 7;
constexpr uint32_t kRefusedRegion = 8;
constexpr uint32_t kRefusedLanguage = 9;

// ---------------------------------------------------------------------------------------------------------------------
// Shared helpers
// ---------------------------------------------------------------------------------------------------------------------

// The error flag raised, and whether it is.
void Fail() {
  gDecodeError = 1;
}

bool Failed() {
  return gDecodeError != 0;
}

// An integer as a float the way the original converts it (std, lfd, fcfid, frsp).
float IntToFloat(int64_t value) {
  return static_cast<float>(static_cast<double>(value));
}

// Ten to the power (1 for a power below 1).
uint32_t PowerOfTen(int32_t exponent) {
  uint32_t value = 1;
  for (int32_t i = 0; i < exponent; ++i) {
    value = (value + value * 4) * 2;
  }
  return value;
}

// The player of the garden being played, as the game inlines it: the guest while its garden plays and there is one,
// else the local player.
player::playerInst_s* PlayedPlayer() {
  return player::playerInstGetCurrentPlayer();
}

// The scene of the first app scene unit with id 1 (the garden), null when there is none.
app::appScene_s* SceneOfFirstUnit() {
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.id == kSceneIdGarden) {
      return unit.scene;
    }
  }
  return nullptr;
}

// The app scene id of the unit holding a scene, 29 without one.
int32_t SceneIdOf(const app::appScene_s* scene) {
  if (scene == nullptr) {
    return kSceneIdNone;
  }
  for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
    if (unit.scene == scene) {
      return unit.id;
    }
  }
  return kSceneIdNone;
}

// The cursors of a scene's garden (its pinata workspace's ui game block), null without a scene. The original adds the
// block's offset to the workspace without testing it; natively a scene without its workspace has none.
cursor::cursorMain_s* SceneCursors(app::appScene_s* scene) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  return reinterpret_cast<cursor::cursorMain_s*>(&scene->game->cursorTargets);
}

// Whether the scene's garden has a second player's cursor.
bool HasSecondCursor(app::appScene_s* scene) {
  const cursor::cursorMain_s* cursors = SceneCursors(scene);
  return cursors != nullptr && cursors->couch != nullptr;
}

// The first cursor of a scene's garden, null without one.
cursor::cursorInst_s* FirstCursor(app::appScene_s* scene) {
  const cursor::cursorMain_s* cursors = SceneCursors(scene);
  return cursors != nullptr ? cursors->main.get() : nullptr;
}

// The vision workspace when it is set up, else null (the original then uses guest address 0).
support::visionWorkspace_s* Vision() {
  support::visionWorkspace_s* vision = support::visionGetWorkspace();
  if (vision == nullptr || support::visionWorkspaceGetSetUp(vision) == 0) {
    return nullptr;
  }
  return vision;
}

// The vision light set to a mode, its timer to 1. The original stores the mode and the timer in either order; the
// light reads them only when it is set.
void SetLight(uint32_t mode) {
  support::visionWorkspace_s* vision = Vision();
  if (vision == nullptr) {
    return;
  }
  vision->camera.unknown_FC = mode;
  vision->camera.lightTimer = 1.0f;
  support::visionSetLight(&vision->camera, static_cast<int32_t>(mode));
}

// A character's line from a table, with its arguments.
uint32_t SayLine(int32_t table, uint32_t line, uiLocTextArgList_s* args) {
  return game::gameEventSendCharacterFromTableArgList(table, line, nullptr, 0u, 0u, args, 0u);
}

// A player's stat set to 1 (a 648 message to the player).
void SetPlayerStat(player::playerInst_s* player, uint32_t stat) {
  uiVisionSetStatMsg_s msg{};
  obj::objMsgInit(&msg.base, kMsgSetStat);
  msg.value = 1;
  msg.stat = stat;
  player::playerInstSendMessage(player, &msg);
}

// The session key of the signed in user, -1 when the user is not on Live.
uint32_t UserSessionKey() {
  const uint32_t user = uiSystemInstGetUserIndex();
  if (platform::online::liveUserGroupGetMember(user) == 0) {
    return kNoKey;
  }
  return live::liveUserGroupGetSessionKey(user, 0u);
}

// The animal body of a pinata (the actor's body, +0x970).
entity::entityBodyPinataAnimalInst_s* AnimalBodyOf(avatar::avatarInst_s* avatar) {
  return reinterpret_cast<entity::entityBodyPinataAnimalInst_s*>(actor::ActorOf(avatar)->body.get());
}

// A card's switch by index through its bytes (the list runs on over the fields after it).
uint8_t* SwitchBytes(uiVisionCardData_s* card, uint32_t index) {
  return reinterpret_cast<uint8_t*>(card) + offsetof(uiVisionCardData_s, switches) + index * sizeof(uint16_t);
}

const uint8_t* SwitchBytes(const uiVisionCardData_s* card, uint32_t index) {
  return reinterpret_cast<const uint8_t*>(card) + offsetof(uiVisionCardData_s, switches) + index * sizeof(uint16_t);
}

}  // namespace

uint16_t uiVisionCardSwitchGet(const uiVisionCardData_s* card, uint32_t index) {
  uint16_t value = 0;
  std::memcpy(&value, SwitchBytes(card, index), sizeof(value));
  return value;
}

void uiVisionCardSwitchSet(uiVisionCardData_s* card, uint32_t index, uint16_t value) {
  std::memcpy(SwitchBytes(card, index), &value, sizeof(value));
}

uint32_t& uiXuiGetSecondCursorPending() {
  return gSecondCursorPending;
}

uiVisionDecodeState_s* uiVisionGetDecodeState() {
  return &gDecodeState;
}

uiVisionCardsWorkspace_s* uiVisionGetCardsWorkspace() {
  return &gCards;
}

// =====================================================================================================================
// XuiSystemPinata
// =====================================================================================================================

// XuiSystemPinata::_MeOnInit(this): the join timer cleared, no second cursor pending, the html glyph substitutions set
// up.
void XuiSystemPinata___MeOnInit(uiXuiSystem_s* self) {
  self->joinTimer = 0.0f;
  gSecondCursorPending = 0;
  XuiHTMLText___MeInitGlyphSubs();
}
DETIP_NATIVE(sub_826478B8, XuiSystemPinata___MeOnInit);

// XuiSystemPinata::_MeOnTick(this): with a second cursor pending, nothing until no scene unit that stays is leaving or
// arriving (a trap area's) any more, then the pending flag cleared and the join blocked for 2 seconds; otherwise the
// join timer runs down to 0 (a NaN timer runs too).
void XuiSystemPinata___MeOnTick(uiXuiSystem_s* self) {
  if (gSecondCursorPending != 0) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (unit.unload == 0 && app::IsTrapArea(unit.id)) {
        return;
      }
    }
    gSecondCursorPending = 0;
    self->joinTimer = kJoinBlock;
    return;
  }
  const float timer = self->joinTimer;
  if (timer < 0.0f || timer == 0.0f) {
    return;
  }
  const float left = timer - app::appGetDeltaTick();
  self->joinTimer = left;
  if (left > 0.0f) {
    return;
  }
  self->joinTimer = 0.0f;
}
DETIP_NATIVE(sub_826478D8, XuiSystemPinata___MeOnTick);

// XuiSystemPinata::_MeOnKill(this): the text icon list destroyed and marked not ready.
void XuiSystemPinata___MeOnKill([[maybe_unused]] uiXuiSystem_s* self) {
  ds::dsList2Destruct(uiTextIconListGet());
  *uiTextIconListGetReady() = 0;
}
DETIP_NATIVE(sub_82647998, XuiSystemPinata___MeOnKill);

// XuiSystemPinata::_MeRegisterProjectClasses(this): the pinata base, frontend and ingame classes registered.
void XuiSystemPinata___MeRegisterProjectClasses([[maybe_unused]] uiXuiSystem_s* self) {
  uiXuiClassPinataRegisterBaseClasses();
  uiXuiFrontendRegisterClasses();
  uiXuiIngameRegisterClasses();
}
DETIP_NATIVE(sub_826479D0, XuiSystemPinata___MeRegisterProjectClasses);

// XuiSystemPinata::_MeUnRegisterProjectClasses(this): the pinata base, frontend and ingame classes unregistered.
void XuiSystemPinata___MeUnRegisterProjectClasses([[maybe_unused]] uiXuiSystem_s* self) {
  uiXuiClassPinataUnRegisterBaseClasses();
  uiXuiFrontendUnRegisterClasses();
  uiXuiIngameUnRegisterClasses();
}
DETIP_NATIVE(sub_826479F8, XuiSystemPinata___MeUnRegisterProjectClasses);

// XuiSystemPinata::_MeOnGameButtonPress(this, key): couch co-op from a pad's button. While joining is allowed the join
// is blocked for 2 seconds; the second cursor's own pad leaves (its cursor removed, with a sound) unless its marker is
// busy; another pad than the signed in user's joins as a new scene cursor (with a sound). 1 when the press is not
// handled here, 0 when it is.
uint32_t XuiSystemPinata___MeOnGameButtonPress(uiXuiSystem_s* self, const uiXuiKeystroke_s* key) {
  if (cursor::cursorCouchSocialCanStart(self, key) < 0) {
    return 1;
  }
  self->joinTimer = kJoinBlock;
  app::appScene_s* scene = garden::gardenMainGetTopMostGardenScene();
  uint32_t token = 0;
  if (scene != nullptr) {
    const cursor::cursorMain_s* cursors = SceneCursors(scene);
    cursor::cursorInst_s* second = cursors != nullptr ? cursors->couch.get() : nullptr;
    if (second != nullptr) {
      if (cursor::cursorMarkerGetBusy(second->marker) != 0) {
        return 0;
      }
      // Retail quirk: the cursor's pad is compared sign extended, so a pad byte from 0x80 never matches.
      if (static_cast<uint32_t>(key->userIndex) == static_cast<uint32_t>(static_cast<int32_t>(second->params.user))) {
        char cue[128] = {};
        std::memcpy(cue, kLeaveCue, sizeof(kLeaveCue));
        cursor::cursorCookieCutterRemoveSceneCursor(scene);
        token = audio::audioCueIdGetToken(cue);
        scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
        return 0;
      }
    }
  }
  if (static_cast<uint32_t>(key->userIndex) == uiSystemInstGetUserIndex()) {
    return 1;
  }
  uint8_t slot = 0;
  // XuiSystemPinata::_MeFindJoinSlot (sub_82647658) is native as cursor::cursorCouchSocialCreateSecondCursor.
  if (cursor::cursorCouchSocialCreateSecondCursor(self, key, scene, &slot) < 0) {
    return 0;
  }
  char cue[128] = {};
  std::memcpy(cue, kJoinCue, sizeof(kJoinCue));
  cursor::cursorInstCreateForJoiningPlayer(scene, key->userIndex, slot, kNoKey, 8u, 60u, 1u, 0u, 0u, 0u);
  token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, 1.0f);
  return 0;
}
DETIP_NATIVE(sub_82647A20, XuiSystemPinata___MeOnGameButtonPress);

// uiXuiPinataInit(context, outSystem): the game's xui system made (an XuiSystem_c with the pinata vtable), null
// without the block. The ui system's root maker.
void uiXuiPinataInit([[maybe_unused]] void* context, uiXuiSystem_s** outSystem) {
  uiXuiSystem_s* system = static_cast<uiXuiSystem_s*>(gl::glMemAlloc(sizeof(uiXuiSystem_s)));
  gl::glMemGetAllocSize(system);
  if (system == nullptr) {
    *outSystem = nullptr;
    return;
  }
  XuiSystem_c__XuiSystem_c(system);
  system->vtable = XuiSystemPinataGetFuncs();
  *outSystem = system;
}
DETIP_NATIVE(sub_82647BC8, uiXuiPinataInit);

namespace {

// The slots whose native types differ from the functions the guest puts there: the frame step given the milliseconds
// answers XuiAnimRun's result, which the slot drops; the frame takes no seconds and answers nothing.
void RunFrameMillisecondsSlot(uiXuiSystem_s* self, float milliseconds) {
  CXuiModule__RunFrameSeconds(self, milliseconds);
}

int32_t RunFrameSlot(uiXuiSystem_s* self, [[maybe_unused]] float seconds) {
  CXuiModule__RunFrame(self);
  return kXuiOk;
}

void ButtonPressSlot(uiXuiSystem_s* self, const void* keystroke) {
  XuiSystemPinata___MeOnGameButtonPress(self, static_cast<const uiXuiKeystroke_s*>(keystroke));
}

}  // namespace

const uiXuiSystemFuncs_s* XuiSystemPinataGetFuncs() {
  static const uiXuiSystemFuncs_s* const table = [] {
    uiXuiSystemFuncs_s* funcs = New<uiXuiSystemFuncs_s>();
    funcs->deletingDestructor = XuiSystem_c__scalar_deleting_dtor;
    funcs->uninit = CXuiModule__Uninit;
    funcs->runFrame = RunFrameMillisecondsSlot;
    funcs->runFrameSeconds = RunFrameSlot;
    funcs->processInput = CXuiModule__ProcessInput;
    funcs->render = CXuiModule__Render;
    funcs->preRender = CXuiModule__PreRender;
    funcs->registerXuiClasses = XuiSystem_c__RegisterXuiClasses;
    funcs->unregisterXuiClasses = XuiSystem_c__UnregisterXuiClasses;
    funcs->createMainCanvas = CXuiModule__CreateMainCanvas;
    funcs->registerProjectClasses = XuiSystemPinata___MeRegisterProjectClasses;
    funcs->unregisterProjectClasses = XuiSystemPinata___MeUnRegisterProjectClasses;
    funcs->onGameButtonPress = ButtonPressSlot;
    funcs->onInit = XuiSystemPinata___MeOnInit;
    funcs->onTick = XuiSystemPinata___MeOnTick;
    funcs->onKill = XuiSystemPinata___MeOnKill;
    return funcs;
  }();
  return table;
}

// =====================================================================================================================
// The card's bit string read
// =====================================================================================================================

// meVisionReadBits(cursor, remaining, bits, min, max) (name proposed): the next `bits` characters of the string at
// *cursor as a binary number (a digit's value, a letter's value less 55, by powers of two from the first); within
// min..max the cursor moves on and the remaining count drops. Returns the value, or -1 with the error raised when too
// few remain or the value is out of range.
uint32_t meVisionReadBits(char** cursor, uint32_t* remaining, uint32_t bits, uint32_t min, uint32_t max) {
  if (*remaining < bits) {
    Fail();
    return 0xFFFFFFFFu;
  }
  char digits[33];
  libcmt::strncpy_s(digits, 33u, *cursor, bits);
  uint32_t length = 0;
  while (digits[length] != 0) {
    ++length;
  }
  uint32_t weight = 1;
  for (int32_t shift = static_cast<int32_t>(length) - 1; shift > 0; --shift) {
    weight <<= 1;
  }
  uint32_t value = 0;
  for (uint32_t index = 0; index < length; ++index) {
    const int32_t c = static_cast<int8_t>(digits[index]);
    const int32_t digit = (c >= '0' && c <= '9') ? c - 48 : c - 55;
    value += static_cast<uint32_t>(digit) * weight;
    weight >>= 1;
  }
  if (value < min || value > max) {
    Fail();
    return 0xFFFFFFFFu;
  }
  *cursor += bits;
  *remaining -= bits;
  return value;
}
DETIP_NATIVE(sub_8264B958, meVisionReadBits);

namespace {

// A field of `bits` bits from the card's bit string.
uint32_t Bits(char** cursor, uint32_t* remaining, uint32_t bits, uint32_t min, uint32_t max) {
  return meVisionReadBits(cursor, remaining, bits, min, max);
}

// A part of a field read once: the word it goes to and its bit count and range.
struct Part {
  uint32_t* field;
  uint32_t bits;
  uint32_t min;
  uint32_t max;
};

// A field read once: its count must be 0, then each part read in order into its word, the count bumped after the last
// (whether the reads went well or not).
void ReadOnce(uint32_t* count, char** cursor, uint32_t* remaining, std::initializer_list<Part> parts) {
  if (!(*count < 1)) {
    Fail();
    return;
  }
  const Part* last = parts.end() - 1;
  for (const Part* part = parts.begin(); part != last; ++part) {
    *part->field = Bits(cursor, remaining, part->bits, part->min, part->max);
  }
  const uint32_t value = Bits(cursor, remaining, last->bits, last->min, last->max);
  const uint32_t counted = *count;
  *last->field = value;
  *count = counted + 1;
}

// A signed field of the card as the word the readers and writers move.
uint32_t* Word(int32_t* field) {
  return reinterpret_cast<uint32_t*>(field);
}

}  // namespace

// meVisionReadTag(cursor, remaining, outTag) (name proposed): a 12 bit tag (1 to 2259); a tag other than none that is
// not usable raises the error.
void meVisionReadTag(char** cursor, uint32_t* remaining, int32_t* outTag) {
  const int32_t tag = static_cast<int32_t>(Bits(cursor, remaining, 12, static_cast<uint32_t>(kTagNone), static_cast<uint32_t>(kTagMax)));
  *outTag = tag;
  if (tag == kTagNone) {
    return;
  }
  if (support::supportPinataTagIsUsable(tag) == 0) {
    Fail();
  }
}
DETIP_NATIVE(sub_8264BA68, meVisionReadTag);

// meVisionReadTagListEntry(card, cursor, remaining) (name proposed): one more item tag (16 at most), counted when it read
// cleanly.
void meVisionReadTagListEntry(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  const uint32_t count = card->itemCount;
  if (!(count < kVisionCardItems)) {
    Fail();
    return;
  }
  meVisionReadTag(cursor, remaining, &card->items[count]);
  if (!Failed()) {
    ++card->itemCount;
  }
}
DETIP_NATIVE(sub_8264BAC8, meVisionReadTagListEntry);

// meVisionReadTagListEntry2(card, cursor, remaining) (name proposed): one more unlock tag (16 at most), counted when it
// read cleanly.
void meVisionReadTagListEntry2(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  const uint32_t count = card->unlockCount;
  if (!(count < kVisionCardUnlocks)) {
    Fail();
    return;
  }
  meVisionReadTag(cursor, remaining, &card->unlockTags[count]);
  if (!Failed()) {
    ++card->unlockCount;
  }
}
DETIP_NATIVE(sub_8264BD30, meVisionReadTagListEntry2);

// meVisionReadTagOnce(card, cursor, remaining) (name proposed): the card's pinata tag, read once.
void meVisionReadTagOnce(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (card->pinataTagCount != 0) {
    Fail();
    return;
  }
  meVisionReadTag(cursor, remaining, &card->pinataTag);
  if (!Failed()) {
    ++card->pinataTagCount;
  }
}
DETIP_NATIVE(sub_8264BDB8, meVisionReadTagOnce);

// meVisionReadTagAndLevel(card, cursor, remaining) (name proposed): the request tag and, when it read cleanly, a 7 bit
// level up to 100 (counted whether the level read cleanly or not).
void meVisionReadTagAndLevel(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (card->requestTagCount != 0) {
    Fail();
    return;
  }
  meVisionReadTag(cursor, remaining, &card->requestTag);
  if (Failed()) {
    return;
  }
  const uint32_t level = Bits(cursor, remaining, 7, 0, 100);
  const uint32_t count = card->requestTagCount;
  card->requestTagLevel = static_cast<uint8_t>(level);
  card->requestTagCount = count + 1;
}
DETIP_NATIVE(sub_8264BE38, meVisionReadTagAndLevel);

// meVisionReadPairAndLevel(card, cursor, remaining) (name proposed): the request class (6 bits, up to 45) and its 7 bit
// level up to 100, counted when clean.
void meVisionReadPairAndLevel(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (card->requestClassCount != 0) {
    Fail();
    return;
  }
  card->requestClass = Bits(cursor, remaining, 6, 0, 45);
  card->requestClassLevel = static_cast<uint8_t>(Bits(cursor, remaining, 7, 0, 100));
  if (!Failed()) {
    ++card->requestClassCount;
  }
}
DETIP_NATIVE(sub_8264BEC0, meVisionReadPairAndLevel);

// The card's fields read once (names proposed), each with its parts.
void meVisionReadField404(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->fromDateCount, cursor, remaining, {{&card->fromDay, 5, 0, 31}, {&card->fromMonth, 4, 0, 12}, {&card->fromYear, 3, 0, 7}});
}
DETIP_NATIVE(sub_8264BF58, meVisionReadField404);

void meVisionReadField436(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->weekdaysCount, cursor, remaining, {{&card->firstWeekday, 3, 0, 6}, {&card->lastWeekday, 3, 0, 6}});
}
DETIP_NATIVE(sub_8264BFF8, meVisionReadField436);

void meVisionReadField280(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->tuneCount, cursor, remaining, {{&card->tune, 32, 0, 0xFFFFFFFFu}});
}
DETIP_NATIVE(sub_8264C080, meVisionReadField280);

// meVisionReadFlags(card, cursor, remaining) (name proposed): the 8 bit place flags, read once; setting both of bits 0
// and 1, 2 and 3, or 4 and 5 raises the error. Counted either way.
void meVisionReadFlags(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (!(card->placeCount < 1)) {
    Fail();
    return;
  }
  const uint32_t flags = Bits(cursor, remaining, 8, 0, 255) & 0xFFu;
  card->placeFlags = static_cast<uint8_t>(flags);
  if (((flags & 1u) != 0 && (flags & 2u) != 0) || ((flags & 4u) != 0 && (flags & 8u) != 0) || ((flags & 16u) != 0 && (flags & 32u) != 0)) {
    Fail();
  }
  ++card->placeCount;
}
DETIP_NATIVE(sub_8264C100, meVisionReadFlags);

void meVisionReadField420(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->untilDateCount, cursor, remaining, {{&card->untilDay, 5, 0, 31}, {&card->untilMonth, 4, 0, 12}, {&card->untilYear, 3, 0, 7}});
}
DETIP_NATIVE(sub_8264C1D8, meVisionReadField420);

void meVisionReadField448(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->fromHourCount, cursor, remaining, {{&card->fromHour, 5, 0, 24}});
}
DETIP_NATIVE(sub_8264C278, meVisionReadField448);

void meVisionReadField456(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->untilHourCount, cursor, remaining, {{&card->untilHour, 5, 0, 24}});
}
DETIP_NATIVE(sub_8264C2F8, meVisionReadField456);

void meVisionReadField512(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->playerCount, cursor, remaining, {{&card->playerHash, 28, 0, 0xFFFFFFFFu}, {&card->playerInverted, 1, 0, 1}, {Word(&card->playerQuiet), 1, 0, 1}});
}
DETIP_NATIVE(sub_8264C4A0, meVisionReadField512);

void meVisionReadField536(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->wildcardCount, cursor, remaining, {{&card->wildcardReward, 2, 1, 3}});
}
DETIP_NATIVE(sub_8264C540, meVisionReadField536);

void meVisionReadField528(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->variantCount, cursor, remaining, {{&card->variantColour, 4, 1, 15}});
}
DETIP_NATIVE(sub_8264C5C0, meVisionReadField528);

// meVisionReadField544(card, cursor, remaining) (name proposed): the regions, a 7 bit set and its inverted flag. Retail
// quirk: it is read only after its count is set, so a first read is the error and a card cannot name its regions.
void meVisionReadField544(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (card->regionCount == 0) {
    Fail();
    return;
  }
  card->regions = Bits(cursor, remaining, 7, 0, 127);
  const uint32_t flag = Bits(cursor, remaining, 1, 0, 1);
  const uint32_t count = card->regionCount;
  card->regionInverted = flag;
  card->regionCount = count + 1;
}
DETIP_NATIVE(sub_8264C640, meVisionReadField544);

void meVisionReadField556(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->languageCount, cursor, remaining, {{&card->language, 6, 0, 24}, {&card->languageInverted, 1, 0, 1}});
}
DETIP_NATIVE(sub_8264C6C8, meVisionReadField556);

void meVisionReadField168(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->colourCount, cursor, remaining, {{&card->colourIndex, 2, 0, 3}, {&card->colours[0], 2, 0, 2}, {&card->colours[1], 2, 0, 2}, {&card->colours[2], 2, 0, 2}});
}
DETIP_NATIVE(sub_8264C750, meVisionReadField168);

// meVisionReadHalfListEntry(card, cursor, remaining) (name proposed): one more 16 bit switch (16 at most), counted
// either way.
void meVisionReadHalfListEntry(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (!(card->switchCount < kVisionCardSwitches)) {
    Fail();
    return;
  }
  const uint32_t value = Bits(cursor, remaining, 16, 0, 0xFFFFu);
  uiVisionCardSwitchSet(card, card->switchCount, static_cast<uint16_t>(value));
  ++card->switchCount;
}
DETIP_NATIVE(sub_8264C908, meVisionReadHalfListEntry);

void meVisionReadField600(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->timeCount, cursor, remaining, {{&card->hour, 5, 0, 24}, {&card->minute, 6, 0, 59}});
}
DETIP_NATIVE(sub_8264C998, meVisionReadField600);

void meVisionReadField612(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->weatherCount, cursor, remaining, {{&card->weather, 3, 0, 4}});
}
DETIP_NATIVE(sub_8264CA20, meVisionReadField612);

void meVisionReadField620(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->weatherTimeCount, cursor, remaining, {{&card->weatherTimeUnit, 2, 0, 3}, {&card->weatherTime, 6, 0, 63}});
}
DETIP_NATIVE(sub_8264CAA0, meVisionReadField620);

void meVisionReadField576(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->cooldownCount, cursor, remaining, {{&card->cooldownUnit, 2, 0, 3}, {&card->cooldownUnits, 5, 0, 63}});
}
DETIP_NATIVE(sub_8264CB28, meVisionReadField576);

void meVisionReadField268(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->moneyCount, cursor, remaining, {{&card->moneyDigits, 7, 0, 127}, {Word(&card->moneyPower), 3, 0, 7}});
}
DETIP_NATIVE(sub_8264CBB0, meVisionReadField268);

void meVisionReadField568(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->useLimitCount, cursor, remaining, {{&card->useLimit, 5, 0, 31}});
}
DETIP_NATIVE(sub_8264CC38, meVisionReadField568);

// meVisionReadTwoLists(card, cursor, remaining) (name proposed): a count of up to 6 accessories (an 8 bit tag less 1904
// and a 4 bit colour up to 13 each), then a count of up to 6 extra accessories (an 8 bit tag less 1904 each); it stops
// at the first bad field.
void meVisionReadTwoLists(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  const uint32_t first = Bits(cursor, remaining, 4, 0, 6);
  card->accessoryCount = first;
  if (Failed()) {
    return;
  }
  if (first != 0) {
    for (uint32_t index = 0; index < card->accessoryCount; ++index) {
      card->accessoryTags[index] = static_cast<int32_t>(Bits(cursor, remaining, 8, 0, 255) + 1904u);
      if (Failed()) {
        return;
      }
      card->accessoryColours[index] = Bits(cursor, remaining, 4, 0, 13);
      if (Failed()) {
        return;
      }
    }
  }
  const uint32_t second = Bits(cursor, remaining, 4, 0, 6);
  card->extraAccessoryCount = second;
  if (Failed() || second == 0) {
    return;
  }
  for (uint32_t index = 0; index < card->extraAccessoryCount; ++index) {
    card->extraAccessoryTags[index] = static_cast<int32_t>(Bits(cursor, remaining, 8, 0, 255) + 1904u);
    if (Failed()) {
      return;
    }
  }
}
DETIP_NATIVE(sub_8264BB50, meVisionReadTwoLists);

// meVisionReadThreeFlags(card, cursor, remaining) (name proposed): three flags, read once.
void meVisionReadThreeFlags(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->flagsCount, cursor, remaining, {{&card->flagA, 1, 0, 1}, {&card->flagB, 1, 0, 1}, {Word(&card->makeAdult), 1, 0, 1}});
}
DETIP_NATIVE(sub_8264BC90, meVisionReadThreeFlags);

void meVisionReadField140(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  ReadOnce(&card->triggerCount, cursor, remaining, {{&card->trigger, 4, 0, 5}, {&card->triggerValues[0], 4, 0, 3}, {&card->triggerValues[1], 3, 0, 4}, {&card->triggerValues[2], 4, 0, 6}, {&card->triggerValues[3], 4, 0, 6}, {&card->triggerValues[4], 4, 0, 6}});
}
DETIP_NATIVE(sub_8264C810, meVisionReadField140);

// meVisionReadName(card, cursor, remaining) (name proposed): the card's name (33 characters at most, read once), 5
// bits a character: 0 ends it, 1 is a space (the next letter a capital), 2 and up a letter, the first of each word a
// capital. A character out of range, or a name too long, raises the error.
void meVisionReadName(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (card->nameCount != 0) {
    Fail();
    return;
  }
  bool capital = true;
  for (uint32_t index = 0;;) {
    const uint32_t code = Bits(cursor, remaining, 5, 0, 28);
    if (Failed()) {
      return;
    }
    char* at = &card->name[index];
    if (code < 1) {
      *at = 0;
    } else if (code == 1) {
      capital = true;
      *at = ' ';
    } else if (capital) {
      const int32_t c = static_cast<int8_t>(static_cast<uint8_t>(code + 63));
      *at = static_cast<char>(c);
      if (c < 'A' || c > 'Z') {
        Fail();
        return;
      }
      capital = false;
    } else {
      const int32_t c = static_cast<int8_t>(static_cast<uint8_t>(code + 95));
      *at = static_cast<char>(c);
      if (c < 'a' || c > 'z') {
        Fail();
        return;
      }
    }
    ++index;
    if (index >= 33) {
      Fail();
      return;
    }
    if (card->name[index - 1] == 0) {
      break;
    }
  }
  ++card->nameCount;
}
DETIP_NATIVE(sub_8264C378, meVisionReadName);

namespace {

// The field readers by opcode (0x82BF80C8); opcode 0 ends the fields.
using ReaderFunc = void (*)(uiVisionCard_s* card, char** cursor, uint32_t* remaining);
constexpr ReaderFunc kReaders[30] = {
    nullptr,                     // 0
    meVisionReadTagListEntry,    // 1 an item
    meVisionReadTagListEntry2,   // 2 an unlock
    meVisionReadField404,        // 3 the from date
    meVisionReadField420,        // 4 the until date
    meVisionReadField448,        // 5 the from hour
    meVisionReadField456,        // 6 the until hour
    meVisionReadName,            // 7
    meVisionReadField512,        // 8 the player
    meVisionReadField536,        // 9 the wildcard
    meVisionReadField528,        // 10 the variant
    meVisionReadThreeFlags,      // 11
    meVisionReadField544,        // 12 the regions
    meVisionReadField556,        // 13 the language
    meVisionReadField168,        // 14 the colours
    meVisionReadField140,        // 15 the trigger
    meVisionReadHalfListEntry,   // 16 a switch
    meVisionReadField600,        // 17 the time of day
    meVisionReadField612,        // 18 the weather
    meVisionReadField620,        // 19 the weather's time
    meVisionReadTagOnce,         // 20 the pinata
    meVisionReadFlags,           // 21 the place
    meVisionReadField568,        // 22 the use limit
    meVisionReadField576,        // 23 the cooldown
    meVisionReadField268,        // 24 the money
    meVisionReadField436,        // 25 the weekdays
    meVisionReadField280,        // 26 the tune
    meVisionReadTagAndLevel,     // 27 the request tag
    meVisionReadPairAndLevel,    // 28 the request class
    meVisionReadTwoLists,        // 29 the accessories
};

}  // namespace

// meVisionReadFields(card, cursor, remaining) (name proposed): the card's fields read in turn, each a 5 bit opcode (up to
// 29) naming its reader, until opcode 0 (given back to the string). No cursor, no bits left, an opcode without a reader
// or any bad field raises the error.
void meVisionReadFields(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  if (cursor == nullptr) {
    Fail();
    return;
  }
  for (;;) {
    if (*remaining == 0 || Failed()) {
      Fail();
      return;
    }
    const uint32_t op = Bits(cursor, remaining, 5, 0, 29);
    if (Failed()) {
      continue;
    }
    if (op == 0) {
      *cursor -= 5;
      *remaining += 5;
      return;
    }
    const ReaderFunc reader = kReaders[op];
    if (reader != nullptr) {
      reader(card, cursor, remaining);
    } else {
      Fail();
    }
  }
}
DETIP_NATIVE(sub_8264CCB8, meVisionReadFields);

// meVisionCheckSum(bits, cursor, remaining, totalBits) (name proposed): with bits left and a set check flag, a card of
// whole 60 bit rows ends with the checksum of the bits before (up to 32 bits); a wrong length or sum raises the error.
void meVisionCheckSum(const char* bits, char** cursor, uint32_t* remaining, uint32_t totalBits) {
  if (*remaining == 0) {
    return;
  }
  if (Bits(cursor, remaining, 1, 0, 1) == 0 || Failed()) {
    return;
  }
  if (totalBits != ((totalBits + 59u) / 60u) * 60u) {
    Fail();
    return;
  }
  const uint32_t left = *remaining;
  const uint32_t length = static_cast<int32_t>(left) < 32 ? left : 32u;
  const uint32_t sum = support::meVisionXorChecksum(bits, length, totalBits - left - 1u);
  const uint32_t sumBits = static_cast<int32_t>(left) < 32 ? left : 32u;
  uint32_t range = 1;
  for (int32_t count = static_cast<int32_t>(sumBits); count > 0; --count) {
    range <<= 1;
  }
  if (sum != Bits(cursor, remaining, sumBits, 0, range - 1u)) {
    Fail();
  }
}
DETIP_NATIVE(sub_8264CD90, meVisionCheckSum);

// meVisionDecodeCard(card, string) (name proposed): a card decoded from the bit string at *string: the card cleared
// with its defaults (one use, a cooldown of one day), a 5 bit header of 0, then a 4 bit kind (the card marked read):
// kind 1 has its fields read, kind 0 only its checksum checked over the decoder's buffer (the string then used up).
// *string is left where the reading stopped.
void meVisionDecodeCard(uiVisionCard_s* card, char** string) {
  char* cursor = *string;
  uint32_t remaining = static_cast<uint32_t>(std::strlen(cursor));
  gDecodeError = 0;
  gl::glMemClear1(static_cast<uiVisionCardData_s*>(card), 0, kVisionCardDataSize);
  card->cooldownUnit = 1;
  card->cooldownUnits = 1;
  card->useLimit = 1;
  const uint32_t header = Bits(&cursor, &remaining, 5, 0, 31);
  if (Failed()) {
    return;
  }
  if (header != 0 || card->headerCount != 0) {
    Fail();
    return;
  }
  const uint32_t kind = Bits(&cursor, &remaining, 4, 0, 15);
  card->headerCount = 1;
  card->kind = kind;
  if (kind == 1) {
    meVisionReadFields(card, &cursor, &remaining);
    *string = cursor;
    return;
  }
  if (kind < 1) {
    const uint32_t bitsLength = static_cast<uint32_t>(std::strlen(gDecodeBits));
    meVisionCheckSum(gDecodeBits, &cursor, &remaining, bitsLength);
    cursor = nullptr;
  }
  *string = cursor;
}
DETIP_NATIVE(sub_8264CE80, meVisionDecodeCard);

// =====================================================================================================================
// The bit string's helpers
// =====================================================================================================================

// meVisionStringHash(string) (name proposed): the elf style hash of a wide string's bytes as the guest holds them (big
// endian, the high byte first), up to two zero bytes in a row.
uint32_t meVisionStringHash(const char16_t* string) {
  const auto byteAt = [string](uint32_t index) {
    const char16_t c = string[index >> 1];
    return static_cast<uint32_t>((index & 1u) == 0 ? (c >> 8) & 0xFFu : c & 0xFFu);
  };
  uint32_t previous = byteAt(0);
  uint32_t hash = 0;
  for (uint32_t next = 1;; ++next) {
    const uint32_t c = byteAt(next);
    if (c == 0 && byteAt(next + 1) == 0) {
      return hash;
    }
    hash = (hash << 4) + (previous & 0xFFu);
    const uint32_t high = hash & 0xF0000000u;
    if (high != 0) {
      hash ^= ((high >> 24) & 0xFFu) | high;
    }
    previous = c;
  }
}
DETIP_NATIVE(sub_8264D370, meVisionStringHash);

// meVisionUnscramble(bits, row) (name proposed): the column's 59 bit characters compared with the row's 9 character key
// (repeated): each becomes '1' where they differ, '0' where they match.
void meVisionUnscramble(char* bits, uint32_t row) {
  const char* key = kCardKeys[row];
  for (uint32_t index = 0; index < 59; ++index) {
    const int32_t c = static_cast<int8_t>(bits[index]);
    const int32_t k = static_cast<int8_t>(key[index % 9]);
    bits[index] = static_cast<char>((k != c ? 1 : 0) + 48);
  }
}
DETIP_NATIVE(sub_8264D7E0, meVisionUnscramble);

// meVisionHexToBits(groups) (name proposed): groups of 15 hex digits (one character between groups, up to an empty one)
// written as bit characters to the decoder's buffer, 60 to a group and each group ended with a zero the next one writes
// over; a character that is not a hex digit raises the error and leaves its four bits as they were.
void meVisionHexToBits(const char* groups) {
  const char* source = groups;
  char* out = gDecodeBits;
  for (;;) {
    const char* at = source;
    char* dst = out;
    for (uint32_t count = 15; count != 0; --count, dst += 4, ++at) {
      const int32_t c = static_cast<int8_t>(*at);
      int32_t digit = 0;
      if (c >= '0' && c <= '9') {
        digit = c - 48;
      } else if (c >= 'A' && c <= 'F') {
        digit = c - 55;
      } else {
        gDecodeError = 1;
        continue;
      }
      for (uint32_t bit = 0; bit < 4; ++bit) {
        dst[bit] = ((1u << (3 - bit)) & static_cast<uint32_t>(digit)) != 0 ? '1' : '0';
      }
    }
    *dst = 0;
    source = at + 1;
    const char next = at[1];
    out = dst;
    if (next == 0) {
      return;
    }
  }
}
DETIP_NATIVE(sub_8264CFC8, meVisionHexToBits);

// meVisionBitsToHex(bits) (name proposed): a 64 bit character string turned in place into its 16 hex digits.
void meVisionBitsToHex(char* bits) {
  char copy[65];
  libcmt::strncpy_s(copy, 65u, bits, 64u);
  uint32_t out = 0;
  for (uint32_t index = 0; index < 64; index += 4, ++out) {
    const char* at = copy + index;
    uint32_t nibble = 0;
    if (at[0] == '1') {
      nibble = 8;
    }
    if (at[1] == '1') {
      nibble |= 4;
    }
    if (at[2] == '1') {
      nibble |= 2;
    }
    if (at[3] == '1') {
      nibble |= 1;
    }
    bits[out] = kHexDigits[nibble];
  }
  bits[out] = 0;
}
DETIP_NATIVE(sub_8264D858, meVisionBitsToHex);

// meVisionHexToBitString(hex) (name proposed): a 16 hex digit string turned in place into its 64 bit characters.
void meVisionHexToBitString(char* hex) {
  char copy[65];
  libcmt::strncpy_s(copy, 65u, hex, 64u);
  uint32_t out = 0;
  for (uint32_t index = 0; index < 16; ++index) {
    const int32_t c = static_cast<int8_t>(copy[index]);
    const int32_t digit = (c >= '0' && c <= '9') ? c - 48 : c - 55;
    for (uint32_t bit = 0; bit < 4; ++bit, ++out) {
      hex[out] = ((8 >> bit) & digit) != 0 ? '1' : '0';
    }
  }
  hex[out] = 0;
}
DETIP_NATIVE(sub_8264D910, meVisionHexToBitString);

// meVisionWriteBits(cursor, remaining, value, bits) (name proposed): value written in binary at *cursor, padded to
// `bits` digits: the digits are built in a shared 33 byte buffer, as many '0's as are missing appended one by one (each
// only while it fits, the cursor moving on each time), then the digits copied with strncpy_s and the cursor moved past
// them.
void meVisionWriteBits(char** cursor, uint32_t* remaining, uint32_t value, uint32_t bits) {
  if (value == 0) {
    libcmt::strncpy_s(gWriteDigits, 33u, "0", 32u);
  } else {
    char reversed[33];
    uint32_t count = 0;
    do {
      reversed[count++] = kHexDigits[value & 1u];
      value >>= 1;
    } while (value != 0);
    for (uint32_t i = 0; i < count; ++i) {
      gWriteDigits[i] = reversed[count - 1 - i];
    }
    gWriteDigits[count] = 0;
  }
  const uint32_t length = static_cast<uint32_t>(std::strlen(gWriteDigits));

  // Retail quirk: with fewer bits than digits the count wraps and the padding runs on and on.
  uint32_t padding = bits - length;
  if (padding != 0) {
    char* at = *cursor;
    uint32_t left = *remaining;
    while (padding != 0) {
      const uint32_t end = static_cast<uint32_t>(std::strlen(at));
      if (end + 1 < left) {
        at[end] = '0';
        at[end + 1] = 0;
      }
      --padding;
      ++at;
      --left;
    }
    *cursor = at;
    *remaining = left;
  }
  const uint32_t room = *remaining;
  libcmt::strncpy_s(*cursor, room, gWriteDigits, room - 1u);
  *cursor += length;
  *remaining -= length;
}
DETIP_NATIVE(sub_8264D9C8, meVisionWriteBits);

// meVisionWriteTwoLists(card, cursor, remaining) (name proposed): the opcode 29 field: the count of the accessories and
// each from the last, its tag (less 1904) and its colour; then the count of the extra accessories and each tag from
// the last. Both counts are used up.
void meVisionWriteTwoLists(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  meVisionWriteBits(cursor, remaining, 29u, 5u);
  meVisionWriteBits(cursor, remaining, card->accessoryCount, 4u);
  while (card->accessoryCount != 0) {
    const uint32_t last = card->accessoryCount - 1;
    meVisionWriteBits(cursor, remaining, static_cast<uint32_t>(card->accessoryTags[last]) - 1904u, 8u);
    meVisionWriteBits(cursor, remaining, card->accessoryColours[last], 4u);
    --card->accessoryCount;
  }
  meVisionWriteBits(cursor, remaining, card->extraAccessoryCount, 4u);
  while (card->extraAccessoryCount != 0) {
    const uint32_t last = card->extraAccessoryCount - 1;
    meVisionWriteBits(cursor, remaining, static_cast<uint32_t>(card->extraAccessoryTags[last]) - 1904u, 8u);
    --card->extraAccessoryCount;
  }
}
DETIP_NATIVE(sub_8264DB38, meVisionWriteTwoLists);

namespace {

// An encoded field's part: its value and bit count.
struct EncodedPart {
  uint32_t value;
  uint32_t bits;
};

// A field the card holds once: written as its opcode and parts when its count is set, the count taken down.
void EncodeOnce(uint32_t* count, char** cursor, uint32_t* remaining, uint32_t opcode, std::initializer_list<EncodedPart> parts) {
  if (*count == 0) {
    return;
  }
  meVisionWriteBits(cursor, remaining, opcode, 5);
  for (const EncodedPart& part : parts) {
    meVisionWriteBits(cursor, remaining, part.value, part.bits);
  }
  --*count;
}

// A field the card may hold several times: one opcode and value for each, the count taken down after each.
void EncodeRepeated(uint32_t* count, char** cursor, uint32_t* remaining, uint32_t opcode, const uint32_t* value, uint32_t bits) {
  while (*count > 0) {
    meVisionWriteBits(cursor, remaining, opcode, 5);
    meVisionWriteBits(cursor, remaining, *value, bits);
    --*count;
  }
}

// A list of tags: each written as one opcode and value from the head, the rest shifted down over it, the slot each
// leaves set to 1.
void EncodeTagList(uint32_t* count, int32_t* tags, char** cursor, uint32_t* remaining, uint32_t opcode, uint32_t bits) {
  while (*count > 0) {
    meVisionWriteBits(cursor, remaining, opcode, 5);
    meVisionWriteBits(cursor, remaining, static_cast<uint32_t>(tags[0]), bits);
    for (uint32_t index = 1; index < *count; ++index) {
      const int32_t next = tags[index];
      tags[index] = 1;
      tags[index - 1] = next;
    }
    --*count;
  }
}

// The card's name as 5 bit characters: 0 ends it, 1 is a space, a lower case letter less 95, an upper case one less
// 63; any other character is left out. The end is written too.
void EncodeName(const uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  const char* at = card->name;
  for (;;) {
    const int32_t c = static_cast<int8_t>(*at);
    int32_t value = -1;
    if (c == 0) {
      value = 0;
    } else if (c == ' ') {
      value = 1;
    } else if (c >= 'a' && c <= 'z') {
      value = c - 95;
    } else if (c >= 'A' && c <= 'Z') {
      value = c - 63;
    }
    if (value >= 0) {
      meVisionWriteBits(cursor, remaining, static_cast<uint32_t>(value), 5);
    }
    // The original reads the character again to decide whether to go on.
    if (*at == 0) {
      return;
    }
    ++at;
  }
}

}  // namespace

// meVisionEncodeCard(card, cursor, remaining) (name proposed): every field the card holds written as its opcode and
// parts, the inverse of meVisionReadFields; each field's count is taken down as it is written, so the card is used up.
// The lists go head first, shifting the rest down.
void meVisionEncodeCard(uiVisionCard_s* card, char** cursor, uint32_t* remaining) {
  EncodeRepeated(&card->headerCount, cursor, remaining, 0, &card->kind, 4);
  EncodeOnce(&card->flagsCount, cursor, remaining, 11, {{card->flagA, 1}, {card->flagB, 1}, {static_cast<uint32_t>(card->makeAdult), 1}});
  EncodeTagList(&card->itemCount, card->items, cursor, remaining, 1, 12);
  if (card->accessoryCount > 0 || card->extraAccessoryCount > 0) {
    meVisionWriteTwoLists(card, cursor, remaining);
  }
  EncodeTagList(&card->unlockCount, card->unlockTags, cursor, remaining, 2, 12);
  EncodeRepeated(&card->pinataTagCount, cursor, remaining, 20, Word(&card->pinataTag), 12);
  EncodeRepeated(&card->useLimitCount, cursor, remaining, 22, &card->useLimit, 5);
  while (card->cooldownCount > 0) {
    meVisionWriteBits(cursor, remaining, 23, 5);
    meVisionWriteBits(cursor, remaining, card->cooldownUnit, 2);
    meVisionWriteBits(cursor, remaining, card->cooldownUnits, 5);
    --card->cooldownCount;
  }
  EncodeOnce(&card->fromDateCount, cursor, remaining, 3, {{card->fromDay, 5}, {card->fromMonth, 4}, {card->fromYear, 3}});
  EncodeOnce(&card->weekdaysCount, cursor, remaining, 25, {{card->firstWeekday, 3}, {card->lastWeekday, 3}});
  EncodeOnce(&card->tuneCount, cursor, remaining, 26, {{card->tune, 32}});
  if (card->requestTagCount != 0) {
    meVisionWriteBits(cursor, remaining, 27, 5);
    meVisionWriteBits(cursor, remaining, static_cast<uint32_t>(card->requestTag), 12);
    meVisionWriteBits(cursor, remaining, card->requestTagLevel, 7);
    --card->requestTagCount;
  }
  if (card->requestClassCount != 0) {
    meVisionWriteBits(cursor, remaining, 28, 5);
    meVisionWriteBits(cursor, remaining, card->requestClass, 6);
    meVisionWriteBits(cursor, remaining, card->requestClassLevel, 7);
    --card->requestClassCount;
  }
  if (card->placeCount != 0) {
    meVisionWriteBits(cursor, remaining, 21, 5);
    meVisionWriteBits(cursor, remaining, card->placeFlags, 8);
    --card->placeCount;
  }
  EncodeOnce(&card->untilDateCount, cursor, remaining, 4, {{card->untilDay, 5}, {card->untilMonth, 4}, {card->untilYear, 3}});
  EncodeOnce(&card->fromHourCount, cursor, remaining, 5, {{card->fromHour, 5}});
  EncodeOnce(&card->untilHourCount, cursor, remaining, 6, {{card->untilHour, 5}});
  EncodeOnce(&card->moneyCount, cursor, remaining, 24, {{card->moneyDigits, 7}, {static_cast<uint32_t>(card->moneyPower), 3}});
  EncodeOnce(&card->weatherTimeCount, cursor, remaining, 19, {{card->weatherTimeUnit, 2}, {card->weatherTime, 6}});
  // Retail quirk: the name's count is not taken down.
  if (card->nameCount != 0) {
    meVisionWriteBits(cursor, remaining, 7, 5);
    EncodeName(card, cursor, remaining);
  }
  EncodeOnce(&card->playerCount, cursor, remaining, 8, {{card->playerHash, 28}, {card->playerInverted, 1}, {static_cast<uint32_t>(card->playerQuiet), 1}});
  EncodeOnce(&card->wildcardCount, cursor, remaining, 9, {{card->wildcardReward, 2}});
  // Retail quirk: the variant takes down the wildcard's count, not its own.
  if (card->variantCount != 0) {
    meVisionWriteBits(cursor, remaining, 10, 5);
    meVisionWriteBits(cursor, remaining, card->variantColour, 4);
    --card->wildcardCount;
  }
  // Retail quirk: the regions and the language are written without their inverted flags, which the readers expect.
  EncodeOnce(&card->regionCount, cursor, remaining, 12, {{card->regions, 7}});
  EncodeOnce(&card->languageCount, cursor, remaining, 13, {{card->language, 6}});
  EncodeOnce(&card->triggerCount, cursor, remaining, 15, {{card->trigger, 4}, {card->triggerValues[0], 4}, {card->triggerValues[1], 3}, {card->triggerValues[2], 4}, {card->triggerValues[3], 4}, {card->triggerValues[4], 4}});
  EncodeOnce(&card->colourCount, cursor, remaining, 14, {{card->colourIndex, 2}, {card->colours[0], 2}, {card->colours[1], 2}, {card->colours[2], 2}});
  // The switches: each from the head, the rest shifted down, the slot each leaves cleared.
  while (card->switchCount > 0) {
    meVisionWriteBits(cursor, remaining, 16, 5);
    meVisionWriteBits(cursor, remaining, uiVisionCardSwitchGet(card, 0), 16);
    for (uint32_t index = 1; index < card->switchCount; ++index) {
      const uint16_t next = uiVisionCardSwitchGet(card, index);
      uiVisionCardSwitchSet(card, index, 0);
      uiVisionCardSwitchSet(card, index - 1, next);
    }
    --card->switchCount;
  }
  EncodeOnce(&card->timeCount, cursor, remaining, 17, {{card->hour, 5}, {card->minute, 6}});
  EncodeOnce(&card->weatherCount, cursor, remaining, 18, {{card->weather, 3}});
}
DETIP_NATIVE(sub_8264DD38, meVisionEncodeCard);

// =====================================================================================================================
// The encoder's cards
// =====================================================================================================================

// meVisionFreeCards() (name proposed): the encoder's cards freed and its bit string cleared.
void meVisionFreeCards() {
  gCards.count = 0;
  gl::glMemClear1(gCards.bits, 0, kVisionCardBitsSize);
  uiVisionCard_s* card = gCards.first;
  while (card != nullptr) {
    gCards.first = card->next;
    gl::glMemFree(card);
    card = gCards.first;
  }
}
DETIP_NATIVE(sub_8264DC48, meVisionFreeCards);

// meVisionNewCard() (name proposed): a cleared card added at the end of the encoder's chain, read (its header count
// bumped) and of kind 1. Returns the card.
uiVisionCard_s* meVisionNewCard() {
  uiVisionCard_s* card = static_cast<uiVisionCard_s*>(gl::glMemAllocCleared(sizeof(uiVisionCard_s)));
  uiVisionCard_s* first = gCards.first;
  if (first == nullptr) {
    gCards.first = card;
  } else {
    uiVisionCard_s* last = first;
    while (last->next != nullptr) {
      last = last->next;
    }
    last->next = card;
  }
  const uint32_t uses = card->headerCount;
  card->kind = 1;
  card->headerCount = uses + 1;
  return card;
}
DETIP_NATIVE(sub_8264DCB8, meVisionNewCard);

// =====================================================================================================================
// A card checked
// =====================================================================================================================

// meVisionCheckTagsFitBudget(card) (name proposed): the card's items added to the garden budget one by one while each
// is available, then all added ones taken out again (the last first); the first that does not fit is reported (the
// null tag with class 46 before any). Returns 1 when all fit.
uint32_t meVisionCheckTagsFitBudget(const uiVisionCard_s* card) {
  uint32_t fits = 1;
  int32_t failedTag = kTagNone;
  int32_t failedClass = kClassEverything;
  uint32_t added = 0;
  if (card->itemCount == 0) {
    return fits;
  }
  do {
    if (fits == 0) {
      break;
    }
    const int32_t tag = card->items[added];
    const int32_t tagClass = support::supportPinataTagClassify(tag);
    if (garden::gardenBudgetGetIsTagAvailable(tag, tagClass) != 0) {
      garden::gardenBudgetAddTag(tag, tagClass);
      ++added;
    } else {
      fits = 0;
      failedTag = tag;
      failedClass = tagClass;
    }
  } while (added < card->itemCount);
  while (added != 0) {
    const int32_t tag = card->items[added - 1];
    garden::gardenBudgetRemoveTag(tag, support::supportPinataTagClassify(tag));
    --added;
  }
  if (fits == 0) {
    garden::gardenBudgetSendTagWontFitEvent(failedTag, failedClass);
  }
  return fits;
}
DETIP_NATIVE(sub_82647C38, meVisionCheckTagsFitBudget);

// meVisionCheckPlace(card) (name proposed): whether the card's place conditions (its place flags, when set) hold: only
// in the guest's garden or only outside it, only with or without a second player's cursor, only in or outside a
// multiplayer game.
uint32_t meVisionCheckPlace(const uiVisionCard_s* card) {
  if (card->placeCount == 0) {
    return 1;
  }
  app::appScene_s* scene = SceneOfFirstUnit();
  const uint8_t flags = card->placeFlags;
  const int32_t guest = player::playerInstGetJustForFunFlag();
  if ((flags & kVisionPlaceGuestGarden) != 0 && guest == 0) {
    return 0;
  }
  if ((flags & kVisionPlaceNotGuestGarden) != 0 && guest != 0) {
    return 0;
  }
  if ((flags & kVisionPlaceSecondCursor) != 0 && (scene == nullptr || !HasSecondCursor(scene))) {
    return 0;
  }
  if ((flags & kVisionPlaceNoSecondCursor) != 0 && scene != nullptr && HasSecondCursor(scene)) {
    return 0;
  }
  if ((flags & kVisionPlaceMultiplayer) != 0 && live::liveSessionInstIsMultiplayerGame(0u) == 0) {
    return 0;
  }
  if ((flags & kVisionPlaceNotMultiplayer) != 0) {
    return live::liveSessionInstIsMultiplayerGame(0u) != 0 ? 0u : 1u;
  }
  return 1;
}
DETIP_NATIVE(sub_82647D20, meVisionCheckPlace);

// meVisionCheckDate(card, date) (name proposed): whether the date (its year counted from 2007) is within the card's
// from date and until date, a zero part not counting, and within its weekday range (which may wrap past the week's
// end).
uint32_t meVisionCheckDate(const uiVisionCard_s* card, const platform::SystemTime_s* date) {
  // -1 when the date's part is before the card's, 1 after, 0 equal or not set.
  const auto order = [](uint32_t limit, uint32_t value) {
    if (limit == 0) {
      return 0;
    }
    return value < limit ? -1 : (value > limit ? 1 : 0);
  };
  if (card->fromDateCount != 0) {
    int32_t before = order(card->fromYear, date->year);
    if (before == 0) {
      before = order(card->fromMonth, date->month);
    }
    if (before < 0) {
      return 0;
    }
    if (before == 0 && card->fromDay != 0 && date->day < card->fromDay) {
      return 0;
    }
  }
  if (card->untilDateCount != 0) {
    int32_t after = order(card->untilYear, date->year);
    if (after == 0) {
      after = order(card->untilMonth, date->month);
    }
    if (after > 0) {
      return 0;
    }
    if (after == 0 && card->untilDay != 0 && date->day > card->untilDay) {
      return 0;
    }
  }
  if (card->weekdaysCount == 0) {
    return 1;
  }
  const uint32_t first = card->firstWeekday;
  const uint32_t last = card->lastWeekday;
  const uint32_t weekday = date->dayOfWeek;
  if (first == last) {
    return weekday == first ? 1u : 0u;
  }
  if (first < last) {
    if (weekday < first) {
      return 0;
    }
    return weekday <= last ? 1u : 0u;
  }
  if (weekday >= first) {
    return 1;
  }
  return weekday > last ? 0u : 1u;
}
DETIP_NATIVE(sub_82647E68, meVisionCheckDate);

// meVisionCheckUses(card) (name proposed): whether the played player may use the card again: under the card's use
// limit (none for 0) of its wildcard cards of this code still running; then the player's spare card slot (+68) runs
// out after the card's cooldown (its units of its unit) from the player's clock, under the card's code. Returns 1 when
// used.
uint32_t meVisionCheckUses(const uiVisionCard_s* card) {
  player::playerInst_s* player = PlayedPlayer();
  const float units = static_cast<float>(card->cooldownUnits);
  const float now = player->time.playedPinataSecs;
  const uint32_t limit = card->useLimit;
  const float cooldown = kCooldowns[card->cooldownUnit] * units;
  uint32_t running = 0;
  for (const player::playerWildcardCard_s& record : player->vision.cards) {
    if (std::strncmp(gDecodeState.cardId, record.hexString, 64) == 0 && now < record.expirePinataTimeInSecs) {
      ++running;
    }
  }
  if (!(running < limit) && limit != 0) {
    return 0;
  }
  player::playerWildcardCard_s* record = &player->vision.unknown_00;
  record->expirePinataTimeInSecs = player->time.playedPinataSecs + cooldown;
  libcmt::strncpy_s(record->hexString, player::kWildcardHexBytes, gDecodeState.cardId, 64u);
  return 1;
}
DETIP_NATIVE(sub_82647F98, meVisionCheckUses);

// meVisionValidateCard(card, outAmount, outLightMode) (name proposed): whether the card may be used now: its player (by
// the hash of the Live name), its place, its date, its hours, its regions and language, its item tags, its unlock tags
// and its uses. A refusal records its reason in the decoder's state (and sets the light to refused for most), 0; 1
// when the card may be used.
uint32_t meVisionValidateCard(uiVisionCard_s* card, uint32_t* outAmount, uint32_t* outLightMode) {
  // A card's "only" condition: met when the test matches, unless the card's inverted word asks for the opposite.
  const auto holds = [](bool matches, uint32_t inverted) {
    return matches ? inverted == 0 : inverted != 0;
  };
  const auto refuse = [outLightMode](uint32_t reason, bool light) {
    if (light) {
      *outLightMode = kLightRefused;
    }
    gDecodeState.refusal = reason;
    return 0u;
  };
  platform::SystemTime_s now{};
  platform::SystemTimeGet(&now);
  if (card->playerCount != 0) {
    const uint32_t user = uiSystemInstGetUserIndex();
    bool matches = false;
    if (platform::online::liveUserGroupGetMember(user) != 0) {
      matches = card->playerHash == meVisionStringHash(platform::online::liveUserGroupGetGamertag(user));
    }
    if (!holds(matches, card->playerInverted)) {
      *outAmount = 1;
      return refuse(kRefusedPlayer, true);
    }
  }
  now.year = static_cast<uint16_t>(now.year + 0x10000u - kFirstYear);
  if (meVisionCheckPlace(card) == 0) {
    return refuse(kRefusedPlace, false);
  }
  if (meVisionCheckDate(card, &now) == 0) {
    return refuse(kRefusedDate, false);
  }
  const uint32_t hour = now.hour;
  if ((card->fromHourCount != 0 && hour < card->fromHour) || (card->untilHourCount != 0 && hour > card->untilHour)) {
    return refuse(kRefusedHour, false);
  }
  if (card->regionCount != 0) {
    const uint32_t region = platform::GetGameRegion();
    bool matches = false;
    for (uint32_t i = 0; i < 7; ++i) {
      if (kRegions[i] == region && (card->regions & (1u << i)) != 0) {
        matches = true;
        break;
      }
    }
    if (!holds(matches, card->regionInverted)) {
      return refuse(kRefusedRegion, true);
    }
  }
  if (card->languageCount != 0) {
    const bool matches = platform::GetLocale() == card->language;
    if (!holds(matches, card->languageInverted)) {
      return refuse(kRefusedLanguage, true);
    }
  }
  for (uint32_t index = 0; index < card->itemCount; ++index) {
    if (support::supportPinataTag_meIsOrdinaryItem(card->items[index]) == 0) {
      return refuse(kRefusedItem, true);
    }
  }
  for (uint32_t index = 0; index < card->unlockCount; ++index) {
    if (support::supportPinataTagIsUsable(card->unlockTags[index]) == 0) {
      return refuse(kRefusedTag, true);
    }
  }
  if (meVisionCheckUses(card) == 0) {
    return refuse(kRefusedUsedUp, false);
  }
  return 1;
}
DETIP_NATIVE(sub_82648BB8, meVisionValidateCard);

// meVisionIsColourCard(card) (name proposed): whether the card's only switch is a colour one (its high byte 0xF0 to
// 0xFF).
uint32_t meVisionIsColourCard(const uiVisionCard_s* card) {
  if (card->switchCount != 1) {
    return 0;
  }
  const uint32_t kind = static_cast<uint32_t>(uiVisionCardSwitchGet(card, 0)) & 0xFF00u;
  return kind >= 0xF000u ? 1u : 0u;
}
DETIP_NATIVE(sub_8264AEB0, meVisionIsColourCard);

// meVisionCheckCardChain(cards, outOnlySwitches) (name proposed): every decoded card of the chain must be of kind 0 or
// 1; a kind 1 card must carry no money and one switch of 83, 768, 1792, 2816 or 3328 (which clears the out flag). Any
// other card lights the refused light and fails (0); else 1.
uint32_t meVisionCheckCardChain(const uiVisionCard_s* cards, uint32_t* outOnlySwitches) {
  *outOnlySwitches = 1;
  for (const uiVisionCard_s* card = cards; card != nullptr; card = card->next) {
    const uint32_t kind = card->kind;
    if (kind < 1) {
      continue;
    }
    if (kind != 1) {
      return 0;
    }
    bool known = false;
    if (card->moneyCount == 0 && card->switchCount == 1) {
      switch (static_cast<int32_t>(uiVisionCardSwitchGet(card, 0))) {
        case 83:
        case 768:
        case 1792:
        case 2816:
        case 3328:
          known = true;
          break;
        default:
          break;
      }
    }
    if (!known) {
      SetLight(kLightRefused);
      return 0;
    }
    *outOnlySwitches = 0;
  }
  return 1;
}
DETIP_NATIVE(sub_8264ADC0, meVisionCheckCardChain);

// =====================================================================================================================
// A card applied
// =====================================================================================================================

// meVisionApplyCard(place, kind, apply, marker) (name proposed): what the item placement calls back before (apply set)
// and after it makes the item: before, a kind 29 card sets the player's pinata variant; after, the card goes to the
// item (the step set to apply without one). The item's juice then takes the marker's cursor's session key.
void meVisionApplyCard(avatar::avatarInst_s* place, int32_t kind, uint32_t apply, cursor::cursorMarker_s* marker) {
  if (apply == 0) {
    if (place == nullptr) {
      gDecodeState.step = kStepApply;
      return;
    }
    meVisionApplyCardToPlace(place);
  } else if (kind == 29) {
    *player::playerGetPlayerPinataVariant() = static_cast<uint8_t>(gDecodeState.card->colours[0]);
  }
  if (place != nullptr) {
    pinatajuice::JuiceOf(place)->sessionKey = static_cast<uint8_t>(cursor::cursorMarkerGetCursor(marker)->sessionKey);
  }
}
DETIP_NATIVE(sub_826496E0, meVisionApplyCard);

// meVisionApplyColourCodes(card) (name proposed): each 0x0Fyx switch sets item colour y to x. Returns 1, 0 for an x of
// 14 or more.
uint32_t meVisionApplyColourCodes(uiVisionCard_s* card) {
  for (uint32_t index = 0; index < card->switchCount; ++index) {
    const uint32_t code = uiVisionCardSwitchGet(card, index);
    if ((code & 0xFFFFFF00u) != 0x0F00u) {
      continue;
    }
    const uint32_t value = code & 0xFu;
    if (value >= 14) {
      return 0;
    }
    card->itemColours[(code >> 4) & 0xFu] = value;
  }
  return 1;
}
DETIP_NATIVE(sub_82649E30, meVisionApplyColourCodes);

// meVisionApplyCardToPlace(place) (name proposed): the place becomes the decoder's, and by its class the card's pinata
// (0), item (12) or garden (5, 6, 28) part applied with the place's tag; the step set to apply.
void meVisionApplyCardToPlace(avatar::avatarInst_s* place) {
  gDecodeState.place = place;
  const int32_t kind = static_cast<int32_t>(place->_pinata.tagClass);
  const int32_t value = place->_pinata.tag;
  switch (kind) {
    case kClassPinata:
      meVisionApplyPinata(gDecodeState.card, value);
      break;
    case kClassItem:
      meVisionApplyItem(gDecodeState.card, value);
      break;
    case 5:
    case 6:
    case 28:
      meVisionApplyGarden(gDecodeState.card, value);
      break;
    default:
      break;
  }
  gDecodeState.step = kStepApply;
}
DETIP_NATIVE(sub_826495E8, meVisionApplyCardToPlace);

// meVisionApplyTimeOfDay(card) (name proposed): a card with a time of day moves the garden's clock there (as a share of
// the day, a day on when the clock is already past it) unless it is warping there already, then the time stat is set.
void meVisionApplyTimeOfDay(const uiVisionCard_s* card) {
  if (card->timeCount == 0) {
    return;
  }
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return;
  }
  const float hour = IntToFloat(static_cast<int64_t>(static_cast<uint64_t>(card->hour)));
  const float minute = IntToFloat(static_cast<int64_t>(static_cast<uint64_t>(card->minute)));
  pinata::pinataClockState_s* clock = garden->time;
  const float day = hour * kPerHour + minute * kPerMinute;
  const float current = clock->warp.endTime;
  if (!(current == day)) {
    const float nextDay = day + 1.0f;
    if (!(current == nextDay)) {
      clock->warp.active = 1;
      const float now = clock->time * kPerSecond;
      clock->warp.startTime = now;
      clock->warp.endTime = day >= now ? day : nextDay;
    }
  }
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatTime);
}
DETIP_NATIVE(sub_82648F08, meVisionApplyTimeOfDay);

// meVisionApplyMoney(card, outCanAfford, outAmount) (name proposed): a money card asks for its amount (its digits times
// ten to its power); whether the played player has it (the guest always has in its own garden), and the money stat
// raised by it. Returns 1, or 0 for a card without money.
uint32_t meVisionApplyMoney(const uiVisionCard_s* card, uint32_t* outCanAfford, uint32_t* outAmount) {
  if (card->moneyCount == 0) {
    return 0;
  }
  const player::playerInst_s* guest = player::playerInstGetTutorialPlayer();
  player::playerInst_s* player = PlayedPlayer();
  uint32_t money;
  if (player::playerInstGetJustForFunFlag() != 0 && guest == player) {
    money = kRichMoney;
  } else {
    money = player->credits;
  }
  const uint32_t amount = card->moneyDigits * PowerOfTen(card->moneyPower);
  *outAmount = amount;
  *outCanAfford = money >= amount ? 1u : 0u;
  support::supportPinataMsg_RaisePlayerStat(kStatMoney, amount);
  return 1;
}
DETIP_NATIVE(sub_82648AC8, meVisionApplyMoney);

// meVisionApplyGarden(card, value) (name proposed): the garden kind's stat set (9353 for class 5, 9352 for 6, 9354 for
// 28), then each of the card's switches of kind 1 sent to the place as message 438 with its seven low bits.
void meVisionApplyGarden(const uiVisionCard_s* card, [[maybe_unused]] int32_t value) {
  switch (static_cast<int32_t>(gDecodeState.place->_pinata.tagClass)) {
    case 5:
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9353u);
      break;
    case 6:
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9352u);
      break;
    case 28:
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(9354u);
      break;
    default:
      break;
  }
  uiVisionSwitchesMsg_s msg{};
  for (uint32_t i = 0; i < card->switchCount; ++i) {
    const uint32_t entry = uiVisionCardSwitchGet(card, i);
    if ((entry & 0xFF00u) != 0x100u) {
      continue;
    }
    avatar::avatarInst_s* place = gDecodeState.place;
    obj::objMsgInit(&msg.base, kMsgSwitches);
    for (uint32_t bit = 0; bit < 7; ++bit) {
      msg.bits[bit] = (entry >> bit) & 1u;
    }
    obj::objInstSendMsg(&place->objectInstance, &msg.base);
  }
}
DETIP_NATIVE(sub_826493C8, meVisionApplyGarden);

// meVisionApplyItem(card, kind) (name proposed): the item stat set, the place's item set up for a trigger (tag 211: its
// kind byte and five values) or a counter (tag 208: four values from 1), then its reward (the wildcard's item reward)
// and its extra (the variant colour), each with its stat.
void meVisionApplyItem(const uiVisionCard_s* card, int32_t kind) {
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatItem);
  if (kind == 211) {
    uiVisionCardItem_s* item = avatar::avatarInstGetCardItem(gDecodeState.place);
    item->hasTrigger = 1;
    item->triggerValues[2] = static_cast<uint8_t>(card->triggerValues[2]);
    item->triggerValues[1] = static_cast<uint8_t>(card->triggerValues[1]);
    item->triggerValues[0] = static_cast<uint8_t>(card->triggerValues[0]);
    item->trigger = kTriggerBytes[card->trigger];
    item->triggerValues[3] = static_cast<uint8_t>(card->triggerValues[3]);
    item->triggerValues[4] = static_cast<uint8_t>(card->triggerValues[4]);
  } else if (kind == 208) {
    uiVisionCardItem_s* item = avatar::avatarInstGetCardItem(gDecodeState.place);
    item->counterStart = card->colourIndex + 1;
    item->counter[2] = static_cast<uint8_t>(card->colours[2] + 1);
    item->counter[1] = static_cast<uint8_t>(card->colours[1] + 1);
    item->counter[0] = static_cast<uint8_t>(card->colours[0] + 1);
  }
  if (card->wildcardCount != 0) {
    const uint32_t reward = kItemRewards[card->wildcardReward - 1];
    uiVisionCardItem_s* item = avatar::avatarInstGetCardItem(gDecodeState.place);
    item->hasReward = 1;
    item->reward = reward;
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatItemReward);
  }
  if (card->variantCount != 0) {
    uiVisionCardItem_s* item = avatar::avatarInstGetCardItem(gDecodeState.place);
    item->hasExtra = 1;
    item->extra = card->variantColour;
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatItemExtra);
  }
}
DETIP_NATIVE(sub_826494C0, meVisionApplyItem);

// meVisionApplyAccessories(card) (name proposed): the card's accessories put on the decoder's place, when it is a
// pinata: the item tags that are accessories (class 4) with their colours, then the accessory list from the last with
// its colours and the extra list from the last. 0 when there is no such place or a tag is not usable (the rest are
// left), else 1. The lists' counts are used up.
uint32_t meVisionApplyAccessories(uiVisionCard_s* card) {
  avatar::avatarInst_s* avatar = gDecodeState.place;
  if (avatar == nullptr || static_cast<int32_t>(avatar->_pinata.tagClass) != kClassPinata) {
    return 0;
  }
  const auto add = [avatar](int32_t tag, uint32_t colour) {
    pinataactor::pinataactorAccessoryAddEx(avatar, tag, 0.0f, 1.0f, 0u, 0u, static_cast<int32_t>(colour));
  };
  for (uint32_t index = 0; index < card->itemCount; ++index) {
    const int32_t tag = card->items[index];
    if (support::supportPinataTagClassify(tag) != kClassAccessory) {
      continue;
    }
    if (support::supportPinataTagIsUsable(tag) == 0) {
      return 0;
    }
    add(tag, card->itemColours[index]);
  }
  while (card->accessoryCount != 0) {
    --card->accessoryCount;
    const int32_t tag = card->accessoryTags[card->accessoryCount];
    if (support::supportPinataTagIsUsable(tag) == 0) {
      return 0;
    }
    add(tag, card->accessoryColours[card->accessoryCount]);
  }
  while (card->extraAccessoryCount != 0) {
    --card->extraAccessoryCount;
    const int32_t tag = card->extraAccessoryTags[card->extraAccessoryCount];
    if (support::supportPinataTagIsUsable(tag) == 0) {
      return 0;
    }
    add(tag, 0u);
  }
  return 1;
}
DETIP_NATIVE(sub_82648FE0, meVisionApplyAccessories);

// meVisionApplyPinata(card, species) (name proposed): the card applied to the decoder's place: its name (Bigsheep
// written BIGsheep) or a rename asked for, its age and scale when it makes an adult, the species' own colours (29) or
// pattern (32) or else its wildcard and variant colour, its accessories and the player's label; its value multiplier,
// and it becomes a resident (unless its short name holds "pest", which makes it a visitor). Notes each in the player's
// stats.
void meVisionApplyPinata(uiVisionCard_s* card, int32_t species) {
  constexpr float kAdultScale = 0.5f;  // 0x820CC70C
  constexpr int32_t kSpeciesColours = 29;
  constexpr int32_t kSpeciesPattern = 32;
  constexpr uint32_t kValueMultiplierType = 7;
  avatar::avatarInst_s* avatar = gDecodeState.place;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPinata);
  if (card->nameCount != 0) {
    const char* name = card->name;
    const char* source = gl::glStringCompare(name, kPlainSheepName) != 0 ? name : kCapitalSheepName;
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodeConvertAnsi2Unicode(text, source, kUiTextBufferSize);
    pinatajuice::pinatajuiceSetUserDefinedName(pinatajuice::JuiceOf(gDecodeState.place), text);
  } else {
    uiGameAvatarRenameNewResident(gDecodeState.place);
  }
  if (card->flagsCount != 0 && card->makeAdult != 0) {
    support::supportPinataMsg_Send_SetAge(gDecodeState.place, 0.0f);
    pinatajuice::pinatajuiceSetGameScale(pinatajuice::JuiceOf(gDecodeState.place), static_cast<double>(kAdultScale));
  }
  if (species == kSpeciesColours) {
    const uint32_t red = (card->colours[0] + 1u) & 0xFFu;
    const uint32_t green = (card->colours[1] + 1u) & 0xFFu;
    const uint32_t blue = (card->colours[2] + 1u) & 0xFFu;
    support::supportPinataAnimalDinosaurSetSwitches(avatar, red, green, blue);
    support::supportPinataAnimalDinosaurSetColourIndex(avatar, card->colourIndex);
  } else if (species == kSpeciesPattern) {
    support::supportPinataAnimalDragonSetSwitches(avatar, card->triggerValues[0], card->triggerValues[1], card->triggerValues[2], card->triggerValues[3], card->triggerValues[4]);
    entity::entityBodyPinataAnimalDragonSetupTextures(avatar, kTriggerBytes[card->trigger]);
  } else {
    if (card->wildcardCount != 0) {
      const uint32_t reward = kItemRewards[card->wildcardReward - 1];
      entity::entityBodyPinataAnimalSetIsWildcard(AnimalBodyOf(avatar), reward);
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatItemReward);
    }
    if (card->variantCount != 0) {
      entity::entityBodyPinataAnimalSetVariantColour(AnimalBodyOf(avatar), static_cast<int32_t>(card->variantColour));
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatItemExtra);
    }
  }
  meVisionApplyAccessories(card);
  support::supportPinataLabelApplyPlayersLabel(gDecodeState.place);
  pinatajuice::pinatajuiceSetValueMultiplier(pinatajuice::JuiceOf(gDecodeState.place), kValueMultiplierType, static_cast<double>(kValueMultiplier));
  avatar::avatarInst_s* resident = gDecodeState.place;
  const int32_t tag = resident->_pinata.tag;
  if (support::supportPinataTagClassify(tag) == kClassPinata) {
    if (tags::IsSour(tag)) {
      support::supportPinataMsg_Send_SetResident(gDecodeState.place, 0u, 1u);
      support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatPest);
      return;
    }
    resident = gDecodeState.place;
  }
  support::supportPinataMsg_Send_SetResident(resident, 1u, 1u);
}
DETIP_NATIVE(sub_82649188, meVisionApplyPinata);

// meVisionApplyWeather(card) (name proposed): with weather on the card, the garden's weather controller is the only one
// left on and its field set for the card's weather time (in its unit, when set; else for ever). The weather count is
// used up by one and noted in the player's stats.
void meVisionApplyWeather(uiVisionCard_s* card) {
  if (card->weatherCount == 0) {
    return;
  }
  app::appScene_s* scene = SceneOfFirstUnit();
  float duration = kForever;
  scene::sceneControl_s* controller = scene::sceneControlFindControllerFromObjDefId(app::appSceneGetControllers(scene), kWeatherControllerDef);
  entity::meSwitchOffAllOtherWeatherControllers(scene, nullptr);
  if (card->weatherTimeCount != 0 && card->weatherTimeUnit <= 3) {
    const uint32_t seconds = card->weatherTime * kSecondsPerUnit[card->weatherTimeUnit];
    duration = IntToFloat(static_cast<int64_t>(seconds));
  }
  entity::scenecontrol::entitySceneControlPinataWeatherController_meSetWeatherField(reinterpret_cast<entity::scenecontrol::entitySceneControlPinataWeatherControllerInst_s*>(controller), kWeatherFields[card->weather], duration);
  --card->weatherCount;
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatWeather);
}
DETIP_NATIVE(sub_8264AC40, meVisionApplyWeather);

// meVisionUseCard(card, place, key, scene) (name proposed): a card applied with the decoder's state saved around it:
// the state cleared and given the card and the session key its item goes to, its colour codes applied (a card whose
// first item is 29 sets the player's pinata variant), the place's defaults applied, the card applied to the place
// (without one the step is apply), and its switches run. Returns 1.
uint32_t meVisionUseCard(uiVisionCard_s* card, avatar::avatarInst_s* place, uint32_t key, app::appScene_s* scene) {
  const uiVisionDecodeState_s saved = gDecodeState;
  gDecodeState = uiVisionDecodeState_s{};
  gDecodeState.card = card;
  gDecodeState.itemSlot = static_cast<uint8_t>(key);
  const int32_t kind = card->items[0];
  meVisionApplyColourCodes(card);
  if (kind == 29) {
    *player::playerGetPlayerPinataVariant() = static_cast<uint8_t>(gDecodeState.card->colours[0]);
  }
  support::supportPinataAvatarPlaceApplyDefaults(place, scene);
  if (place != nullptr) {
    meVisionApplyCardToPlace(place);
  } else {
    gDecodeState.step = kStepApply;
  }
  meVisionRunSwitches(gDecodeState.card, scene);
  gDecodeState = saved;
  return 1;
}
DETIP_NATIVE(sub_8264B860, meVisionUseCard);

// meVisionGiveItemToCursor(card, slot, outGiven) (name proposed): the card's first item put on the garden cursor of the
// slot, while no menu is open and the cursor may act: the cursor's item tool opened and its marker recoiled; an
// accessory (class 4) goes on the marker with its amount, anything else is loaded for placing (*outGiven set). The
// value is the card's money when it has some, else -1. 1 when given.
uint32_t meVisionGiveItemToCursor(const uiVisionCard_s* card, uint32_t slot, uint32_t* outGiven) {
  app::appScene_s* scene = SceneOfFirstUnit();
  if (card->itemCount == 0) {
    return 0;
  }
  const int32_t tag = card->items[0];
  if (support::supportPinataTag_meIsOrdinaryItem(tag) == 0) {
    return 0;
  }
  if (uiGameCanDoGetMenuCount(uiGameCanDoGetCurrentSet()) > 0 || uiGameCanDoCursorAction(0u) == 0) {
    return 0;
  }
  // The original asks the cursor block of guest address 0 without a scene, which has no cursor.
  cursor::cursorMain_s* cursors = SceneCursors(scene);
  if (cursors == nullptr) {
    return 0;
  }
  cursor::cursorInst_s* cursor = cursor::cursorMainGetCursor(cursors, static_cast<uint8_t>(slot));
  if (cursor == nullptr) {
    return 0;
  }
  int32_t value = -1;
  if (card->moneyCount != 0) {
    value = static_cast<int32_t>(card->moneyDigits) * static_cast<int32_t>(PowerOfTen(card->moneyPower));
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  cursor::cursorInstOpenToolEx(cursor, 0u, 1u, 1u, nullptr, 0u);
  cursor::cursorMarkerRecoil(marker, 1u, 0u);
  if (support::supportPinataTagClassify(tag) != kClassAccessory) {
    *outGiven = 1;
    cursor::cursorMarker_meLoadBundlesForPlacingItem(marker, nullptr, 0u, tag, 15u, static_cast<uint32_t>(value), 20u, 1u, 1u, meVisionApplyCard);
    return 1;
  }
  *outGiven = 0;
  cursor::cursorMarker_meInitAccessory(marker, tag, card->itemColours[0], 1u, value);
  cursor::cursorMarkerSetMarkerMode(marker, 8u, 5u);
  return 1;
}
DETIP_NATIVE(sub_82649780, meVisionGiveItemToCursor);

namespace {

// Step 0: in the garden, the first sight of the vision cards greets the player (once the player may see them); then the
// next decoded card, if any, becomes the card in use.
void TickIdle(int32_t sceneId) {
  if (sceneId == kSceneIdGarden) {
    support::visionWorkspace_s* vision = Vision();
    player::playerInst_s* player = PlayedPlayer();
    if (vision != nullptr && vision->camera.active != 0 && player != nullptr && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisionLocked, player) == 0) {
      bool greet = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisionUnlocked, player) != 0;
      if (!greet && player::playerInstGetJustForFunFlag() != 0) {
        greet = player::playerInstGetTutorialPlayer() == player;
      }
      if (!greet) {
        greet = player->level >= 4;
      }
      if (greet) {
        SayLine(kTableVision, kLineGreet, nullptr);
        SetPlayerStat(player, kStatVisionLocked);
        SetPlayerStat(player, kStatVisionSeen);
      }
    }
  }
  uiVisionCard_s* next = gDecodeState.nextCard;
  if (next == nullptr) {
    return;
  }
  gDecodeState.card = next;
  gDecodeState.step = kStepCheckKind;
  gDecodeState.nextCard = next->next;
}

// Step 2: the card validated; a valid card in the garden asks for its price (step 3 waits for the answer) or says it
// cannot be paid; an invalid one ends the chain with its light, saying so in the garden when it asked for money.
void TickValidate(int32_t sceneId) {
  uint32_t amount = 0;
  uint32_t lightMode = kLightFailed;
  gDecodeState.refusal = 0;
  if (meVisionValidateCard(gDecodeState.card, &amount, &lightMode) == 0) {
    const uiVisionCard_s* card = gDecodeState.card;
    const uiVisionCard_s* next = card->next;
    if (next == nullptr || next->kind == 0) {
      if (amount != 0 && sceneId == kSceneIdGarden && card->playerQuiet == 0) {
        SayLine(kTableMoney, kLineRefusedMoney, nullptr);
      }
      SetLight(lightMode);
    }
    gDecodeState.step = kStepFree;
    return;
  }
  SetLight(kLightBusy);
  if (sceneId != kSceneIdGarden || meVisionApplyMoney(gDecodeState.card, &lightMode, &amount) == 0) {
    gDecodeState.step = kStepBudget;
    return;
  }
  char16_t* text = uiTextBuffer();
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, kMoneyFormat, amount);
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  const uint32_t length = static_cast<uint32_t>(std::char_traits<char16_t>::length(text));
  uiLocTextArgListAddTextArg(args, text, length);
  if (lightMode != 0) {
    gDecodeState.alert = static_cast<int32_t>(SayLine(kTableMoney, kLineAskMoney, args));
    gDecodeState.step = kStepWaitAlert;
  } else {
    SayLine(kTableMoney, kLineCannotPay, args);
    gDecodeState.step = kStepFree;
  }
  uiLocTextArgListRelease(args);
}

// Step 4: the card's items must fit the garden's budget, and outside the garden only some cards work (the journal the
// switch 83, scenes 36 to 44 a request tag, a request class or a switch of kind 768 or 2304); a card that works has
// its colour codes applied and its item given (step 5 when given), else the player remembers it (unless it is a colour
// card) and it goes on to step 6. A card that fails ends the chain, lighting the failed light when it was the last.
void TickBudget(int32_t sceneId) {
  const uint32_t fits = meVisionCheckTagsFitBudget(gDecodeState.card);
  uiVisionCard_s* card = gDecodeState.card;
  bool works = false;
  if (fits != 0) {
    if (sceneId == kSceneIdGarden) {
      works = true;
    } else if (card->itemCount == 0) {
      if (sceneId == kSceneIdJournal) {
        works = card->switchCount == 1 && uiVisionCardSwitchGet(card, 0) == 83;
      } else if (sceneId > 35 && sceneId <= 44) {
        if (card->requestTagCount == 1 || card->requestClassCount == 1) {
          works = true;
        } else if (card->switchCount == 1) {
          const int32_t kind = static_cast<int32_t>(uiVisionCardSwitchGet(card, 0) & 0xFF00u);
          works = kind == 768 || kind == 2304;
        }
      }
    }
  }
  if (!works) {
    if (card->next == nullptr) {
      SetLight(kLightFailed);
    }
    gDecodeState.step = kStepFree;
    return;
  }
  meVisionApplyColourCodes(card);
  uint32_t given = 0;
  if (meVisionGiveItemToCursor(gDecodeState.card, gDecodeState.itemSlot, &given) != 0 && given != 0) {
    gDecodeState.step = kStepGiven;
    return;
  }
  if (meVisionIsColourCard(gDecodeState.card) == 0) {
    // Retail quirk: the played player is taken as the game inlines it here, without checking for none.
    player::playerInst_s* player = PlayedPlayer();
    player::playerWildcardCard_s* record = &player->vision.unknown_00;
    player::playerRememberedNameAdd(player, record->hexString, static_cast<double>(record->expirePinataTimeInSecs));
    gl::glMemClear1(record, 0, sizeof(player::playerWildcardCard_s));
  }
  gDecodeState.step = kStepApply;
}

// Step 6: the card's unlock tags unlocked, its time of day and switches applied (lighting the failed light when the
// switches fail); then, unless a switch moved the step on, its weather, its ambient tune (lighting the failed light
// when it cannot be queued), the offer of its request tag or its request class, and the cards of kind 1 after it
// freed.
void TickApply(app::appScene_s* scene) {
  uiVisionCard_s* card = gDecodeState.card;
  if (card->unlockCount != 0) {
    for (uint32_t index = 0; index < card->unlockCount; ++index) {
      const int32_t tag = card->unlockTags[index];
      const int32_t kind = support::supportPinataTagClassify(tag);
      meVisionUnlockTag(tag, kind, 0u);
    }
    card = gDecodeState.card;
  }
  meVisionApplyTimeOfDay(card);
  if (meVisionRunSwitches(gDecodeState.card, scene) == 0) {
    SetLight(kLightFailed);
  }
  if (gDecodeState.step != kStepApply) {
    return;
  }
  meVisionApplyWeather(gDecodeState.card);
  card = gDecodeState.card;
  if (card->tuneCount > 0) {
    const uint32_t tune = card->tune;
    if (entity::scenecontrol::ambientTuneQueueLoop(&tune) == 0) {
      SetLight(kLightFailed);
    }
    --card->tuneCount;
    card = gDecodeState.card;
  }
  uiVisionCard_s* first = card;
  if (card->requestTagCount != 0) {
    const uint32_t level = card->requestTagLevel;
    const int32_t tag = card->requestTag;
    --card->requestTagCount;
    *uiGameShopGetOfferClassRate() = 1.0f;
    card = gDecodeState.card;
    *uiGameShopGetOfferClass() = kClassEverything;
    *uiGameShopGetOfferTag() = tag;
    *uiGameShopGetOfferRate() = IntToFloat(static_cast<int64_t>(level)) * kLevelScale;
  }
  if (first->requestClassCount != 0) {
    const uint32_t level = first->requestClassLevel;
    const uint32_t value = first->requestClass;
    --first->requestClassCount;
    *uiGameShopGetOfferRate() = 1.0f;
    card = gDecodeState.card;
    *uiGameShopGetOfferTag() = 0;
    *uiGameShopGetOfferClass() = static_cast<int32_t>(value);
    *uiGameShopGetOfferClassRate() = IntToFloat(static_cast<int64_t>(level)) * kLevelScale;
  }
  gDecodeState.step = kStepFree;
  // The cards of kind 1 right after this one freed, the chain closed over them.
  Ptr<uiVisionCard_s>* link = &card->next;
  for (uiVisionCard_s* next = *link; next != nullptr && next->kind == 1; next = *link) {
    uiVisionCard_s* freed = *link;
    uiVisionCard_s* after = freed->next;
    gl::glMemFree(freed);
    uiVisionCard_s* current = gDecodeState.card;
    if (gDecodeState.nextCard == current->next) {
      gDecodeState.nextCard = after;
    }
    current->next = after;
    link = &gDecodeState.card->next;
  }
}

}  // namespace

// meVisionTick(scene) (name proposed): one step of using the decoded vision cards, by the decoder's step: take the next
// card (greeting the player in the garden the first time), check its kind, validate it and ask for its price, wait for
// the answer, check its budget and give its item, apply it, or free it.
void meVisionTick(app::appScene_s* scene) {
  const int32_t sceneId = SceneIdOf(scene);
  switch (gDecodeState.step) {
    case kStepIdle:
      TickIdle(sceneId);
      return;
    case kStepCheckKind: {
      const uint32_t kind = gDecodeState.card->kind;
      if (kind == 1) {
        gDecodeState.step = kStepValidate;
        return;
      }
      if (kind > 1) {
        SetLight(kLightRefused);
      }
      gDecodeState.step = kStepFree;
      return;
    }
    case kStepValidate:
      TickValidate(sceneId);
      return;
    case kStepWaitAlert: {
      const int32_t alert = gDecodeState.alert;
      if (alert == -1 || uiGameAlertCheckViewed(static_cast<uint32_t>(alert)) == 0) {
        return;
      }
      // Retail quirk: the played player is taken as the game inlines it here, without checking for none.
      player::playerInst_s* player = PlayedPlayer();
      const uint32_t answered = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatVisionAlert, player);
      gDecodeState.alert = -1;
      gDecodeState.step = answered != 0 ? kStepBudget : kStepFree;
      return;
    }
    case kStepBudget:
      TickBudget(sceneId);
      return;
    case kStepApply:
      TickApply(scene);
      return;
    case kStepFree:
      gl::glMemFree(gDecodeState.card);
      gDecodeState.card = nullptr;
      gDecodeState.step = kStepIdle;
      return;
    default:
      return;
  }
}
DETIP_NATIVE(sub_8264AF98, meVisionTick);

// meVisionDecodeCardString(string, pad) (name proposed): a card's hex string decoded into a chain of cards (one per
// field group, until the bit string runs out or a field fails). A failed decode lights the refused light and frees the
// chain. A good one: a client checks the chain (one of switches only goes to the host, which then decodes it again),
// else the chain is queued as the next card with its code and pad, unless a card is queued already (then it is freed).
// The host is told the result when the card came from another pad. 1 when the decode succeeded.
uint32_t meVisionDecodeCardString(const char* string, uint32_t pad) {
  gDecodeError = 0;
  meVisionHexToBits(string);
  char* cursor = gDecodeBits;
  bool failed = false;
  for (;;) {
    if (Failed()) {
      failed = true;
      break;
    }
    uiVisionCard_s* card = static_cast<uiVisionCard_s*>(gl::glMemAllocCleared(sizeof(uiVisionCard_s)));
    uiVisionCard_s* last = gDecodeChain;
    if (last == nullptr) {
      gDecodeChain = card;
    } else {
      while (last->next != nullptr) {
        last = last->next;
      }
      last->next = card;
    }
    meVisionDecodeCard(card, &cursor);
    if (cursor == nullptr) {
      failed = Failed();
      break;
    }
  }

  const auto freeChain = [](uiVisionCard_s* cards) {
    while (cards != nullptr) {
      uiVisionCard_s* next = cards->next;
      gl::glMemFree(cards);
      cards = next;
      gDecodeChain = cards;
    }
  };
  // While hosting, a card from another pad than the user's own gets its result sent back (`quiet` holds it back).
  const auto tellHost = [pad](uint32_t ok, bool quiet) {
    if (live::liveSessionInstIsHosting(0u) == 0) {
      return;
    }
    const uint32_t key = UserSessionKey();
    if (static_cast<int8_t>(key) == static_cast<int8_t>(pad) || quiet) {
      return;
    }
    support::meVisionNetSendCardResult(pad, ok);
  };

  if (failed) {
    SetLight(kLightRefused);
    freeChain(gDecodeChain);
    tellHost(0, false);
    return Failed() ? 0u : 1u;
  }

  uiVisionCard_s* cards = gDecodeChain;
  const bool hasItem = cards->itemCount != 0;
  if (live::liveSessionInstIsClient(0u) != 0) {
    uint32_t onlySwitches = 0;
    if (meVisionCheckCardChain(cards, &onlySwitches) == 0) {
      freeChain(gDecodeChain);
      tellHost(0, false);
      return Failed() ? 0u : 1u;
    }
    if (onlySwitches != 0) {
      // The native definition types its second argument as a cursor; the original hands it the card chain (whose item
      // count at +8 it tests).
      support::meVisionNetSendCardCode(string, reinterpret_cast<cursor::cursorInst_s*>(gDecodeChain.get()), UserSessionKey());
      freeChain(gDecodeChain);
      tellHost(0, false);
      return Failed() ? 0u : 1u;
    }
    cards = gDecodeChain;
  }
  if (gDecodeState.nextCard != nullptr) {
    freeChain(cards);
    tellHost(0, false);
    return Failed() ? 0u : 1u;
  }
  libcmt::strncpy_s(gDecodeState.cardId, 65u, string, 65u);
  gDecodeState.nextCard = cards;
  gDecodeState.itemSlot = static_cast<uint8_t>(pad);
  gDecodeChain = nullptr;
  tellHost(1, hasItem);
  return Failed() ? 0u : 1u;
}
DETIP_NATIVE(sub_8264D0A0, meVisionDecodeCardString);

// =====================================================================================================================
// What a card's switches do
// =====================================================================================================================

// meVisionFindCardPinata(card, kind) (name proposed): the pinata a card names, when it is of the class `kind`: with no
// tag the one the garden's first cursor holds, else the closest pinata of the tag to that cursor. Null for none.
avatar::avatarInst_s* meVisionFindCardPinata(const uiVisionCard_s* card, uint32_t kind) {
  constexpr uint32_t kSearchAnyPinata = 0x400800;
  constexpr uint32_t kSearchLocations = 4;
  app::appScene_s* scene = SceneOfFirstUnit();
  avatar::avatarInst_s* pinata = nullptr;
  if (card->pinataTag == kTagNone) {
    // Retail quirk: without the cursors the held object is read from guest address 220; natively there is none.
    cursor::cursorInst_s* cursor = FirstCursor(scene);
    if (cursor == nullptr || cursor->target == nullptr) {
      return nullptr;
    }
    pinata = cursor->target->info.avatar;
  } else {
    if (support::supportPinataTag_meIsOrdinaryItem(card->pinataTag) == 0) {
      return nullptr;
    }
    scene::scenePinataSearchFlags_s filter{};
    filter.locations = kSearchLocations;
    filter.attributes = kSearchAnyPinata;
    filter.ignore = 0;
    // Retail quirk: without the cursors the search starts from guest address 3924; natively there is no search.
    cursor::cursorInst_s* cursor = FirstCursor(scene);
    if (cursor == nullptr) {
      return nullptr;
    }
    pinata = scene::scenePinataSearchFindClosestPinataTag(scene, nullptr, &cursor->position, card->pinataTag, 0u, nullptr, &filter, 0u, 0.0f);
  }
  if (pinata == nullptr || pinata->_pinata.tagClass != kind) {
    return nullptr;
  }
  return pinata;
}
DETIP_NATIVE(sub_82649948, meVisionFindCardPinata);

// meVisionShowRomance(card, request) (name proposed): for a usable pinata tag, the romance view: of the garden's pinata
// of the tag (request 85) or of the tag alone (request 170, only for a pinata tag), once the interior is loaded for
// viewing; the show is noted as seen. 1 when shown.
uint32_t meVisionShowRomance(const uiVisionCard_s* card, uint32_t request) {
  if (card->pinataTagCount != 1 || support::supportPinataTagIsUsable(card->pinataTag) == 0) {
    return 0;
  }
  const uint32_t how = request & 0xFFu;
  avatar::avatarInst_s* pinata = nullptr;
  if (how == kShowFromGarden) {
    pinata = meVisionFindCardPinata(card, 0u);
    if (pinata == nullptr) {
      return 0;
    }
  } else if (how != kShowNamed || support::supportPinataTagClassify(card->pinataTag) != kClassPinata) {
    return 0;
  }
  const int32_t tag = card->pinataTag;
  uint8_t interior[32] = {};
  if (support::meLoadInteriorForViewing(tag, tag, interior) == 0) {
    return 0;
  }
  const int32_t shown = card->pinataTag;
  void* alls = uiGameGetIngameAllsObj();
  uiGameShowMateRemoteCamera(alls, pinata, pinata, shown, 1u, 0u, 0u, 0u, nullptr, 1u, 0u);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatShowSeen);
  return 1;
}
DETIP_NATIVE(sub_82649A68, meVisionShowRomance);

// meVisionShowFirstSighting(tag) (name proposed): the tag's first sighting cutscene shown through the remote camera in
// the garden, with its audio cue and name; the show is noted as seen. 0 when the tag has no such cutscene.
uint32_t meVisionShowFirstSighting(int32_t tag) {
  app::appScene_s* scene = SceneOfFirstUnit();
  char cueSource[176] = {};
  char cue[128];
  uint8_t cutscene[16] = {};
  std::memcpy(cue, support::supportPinataTagGetFirstSightingAudioCue(cueSource, tag), sizeof(cue));
  if (uiGameGetFirstSightingCutscene(tag, cutscene) == 0) {
    return 0;
  }
  const char16_t* name = pinataobj::pinataobjGetLocName(tag);
  void* alls = uiGameGetIngameAllsObj();
  uiGameShowCutsceneRemoteCamera(scene, alls, cutscene, cue, 1.0f, 1u, nullptr, nullptr, 1u, 1u, name, 1u, tag, 1u);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatShowSeen);
  return 1;
}
DETIP_NATIVE(sub_82649BC8, meVisionShowFirstSighting);

// meVisionShowHouse(card, request) (name proposed): for a usable pinata tag, the house scene (116) opened on the garden
// pinata's house (request 85) or on the tag (request 170, only for a house tag). 1 when asked for, even with no xui
// system to open it.
uint32_t meVisionShowHouse(const uiVisionCard_s* card, uint32_t request) {
  // The house scene's init data: the house's tag at +8.
  struct HouseSceneData {
    uint32_t unknown_00;
    uint32_t unknown_04;
    int32_t subject;
    uint32_t unknown_0C;
  };
  if (card->pinataTagCount != 1 || support::supportPinataTagIsUsable(card->pinataTag) == 0) {
    return 0;
  }
  const uint32_t how = request & 0xFFu;
  HouseSceneData fromGarden{};
  HouseSceneData named{};
  HouseSceneData* data = nullptr;
  int32_t subject = 0;
  if (how == kShowFromGarden) {
    avatar::avatarInst_s* pinata = meVisionFindCardPinata(card, static_cast<uint32_t>(kClassHouse));
    if (pinata == nullptr) {
      return 0;
    }
    subject = pinata->_pinata.tag;
    data = &fromGarden;
  } else if (how == kShowNamed) {
    subject = card->pinataTag;
    if (support::supportPinataTagClassify(subject) != kClassHouse) {
      return 0;
    }
    data = &named;
  } else {
    return 0;
  }
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  if (system != nullptr) {
    gl::glMemClear1(data, 0, sizeof(HouseSceneData));
    data->subject = subject;
    data->unknown_04 = 0;
    data->unknown_0C = 0;
    const uint32_t user = uiSystemInstGetUserIndex();
    void* alls = uiGameGetIngameAllsObj();
    uiXuiSystemOpenScene(system, kSceneHouse, data, user, alls, 0u, 0xFFFFFFFFu, 0u, 0u, 0u, 0u);
  }
  return 1;
}
DETIP_NATIVE(sub_82649CC0, meVisionShowHouse);

// meVisionOpenJournalForTag(card, scene, tag) (name proposed): the tag's stats lose a reference; unless the tag is an
// award or its stats keep it out of the journal, the journal opens on it (from the garden, or by message in the
// journal's scene), and the played player's wildcard cards of the decoded code run out now. 1 when opened.
uint32_t meVisionOpenJournalForTag([[maybe_unused]] const uiVisionCard_s* card, app::appScene_s* scene, int32_t tag) {
  stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
  // Retail quirk: without stats the tag is read from guest address 0 and the reference taken at 0 + 8; natively the
  // journal stays shut.
  if (stats == nullptr) {
    return 0;
  }
  const stats::statsCommon_s* owner = stats->common;
  int32_t marked = 1;
  if (support::supportPinataTagClassify(owner->ownTag) != kClassAward) {
    marked = owner->excludeFromJournal;
  }
  --stats->refCount;
  if (marked != 0) {
    return 0;
  }
  if (scene != nullptr) {
    for (const app::appSceneUnit_s& unit : app::appSceneGetWorkspace()->scenes) {
      if (unit.scene != scene) {
        continue;
      }
      const int32_t id = unit.id;
      if (id == kSceneIdGarden) {
        uiSystemPinataShowJournalEntryForTag(scene, 0xFFFFFFFFu, tag, kJournalPage);
      } else if (id == kSceneIdJournal) {
        support::supportPinataMsg_Send_JournalOpenForTag(tag, kJournalPage);
      }
      break;
    }
  }
  player::playerInst_s* player = PlayedPlayer();
  if (player != nullptr) {
    const float time = player->time.playedPinataSecs;
    for (player::playerWildcardCard_s& record : player->vision.cards) {
      if (std::strncmp(gDecodeState.cardId, record.hexString, 64) == 0) {
        record.expirePinataTimeInSecs = time;
      }
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8264A520, meVisionOpenJournalForTag);

// meVisionUnlockAll() (name proposed): in unlock mode 3 every usable tag given quietly, the unlock stats set and journal
// entry 400 unlocked. Returns 1, 0 in any other mode.
uint32_t meVisionUnlockAll() {
  if (gUnlockMode != 3) {
    return 0;
  }
  for (int32_t tag = tags::kNullTag; tag < tags::End(); ++tag) {
    if (support::supportPinataTagIsUsable(tag) != 0) {
      const int32_t kind = support::supportPinataTagClassify(tag);
      meVisionUnlockTag(tag, kind, 1u);
    }
  }
  support::supportPinataMsg_Send_SetClearPlayerStat(9119u, 1u);
  support::supportPinataMsg_Send_SetClearPlayerStat(9130u, 1u);
  support::supportPinataMsg_Send_SetClearPlayerStat(9078u, 1u);
  support::supportPinataMsg_Send_SetClearPlayerStat(9113u, 1u);
  support::supportPinataMsg_Send_JournalEntryUnlock(400);
  support::supportPinataMsg_Send_SetClearPlayerStat(9066u, 1u);
  return 1;
}
DETIP_NATIVE(sub_826489F8, meVisionUnlockAll);

// meVisionUnlockTag(tag, kind, quiet) (name proposed): a usable tag given: its species unlocked in the player's shop
// unless already there, its journal entry unlocked, and the stat its class sets: a pinata (0) its auto stats (unless
// quiet), seen twice and the unlock trigger; the classes 23, 33, 38 and 44 a stat by the tag's place in its range; a
// garden switch (30) its own stat; class 37 the tag's stat value, a reference taken from its stats. 0 for an unusable
// tag, else 1.
uint32_t meVisionUnlockTag(int32_t tag, int32_t kind, uint32_t quiet) {
  constexpr uint32_t kNewSpeciesStats[] = {1, 2, 5, 3};
  constexpr uint32_t kStatSpeciesSeen = 11;
  constexpr uint32_t kTriggerUnlock = 5;
  constexpr uint32_t kTriggerKindSpecies = 4;
  constexpr int32_t kGardenSwitchFirst = 1830;
  constexpr uint32_t kGardenSwitchStats[] = {4632, 4633, 4634, 4635, 4636, 4637, 0, 4638, 4639, 4640};
  if (support::supportPinataTagIsUsable(tag) == 0) {
    return 0;
  }
  player::playerInst_s* player = PlayedPlayer();
  uiGameShopUnlockablesManagerInst_s* manager = player->profile->unlockables;
  if (uiGameShopUnlockablesManagerInstHasUnlockedEntry(manager, tag) == 0) {
    uiGameShopUnlockablesManagerInstUnlockSpecies(manager, static_cast<uint32_t>(tag));
  }
  support::supportPinataMsg_Send_JournalEntryUnlock(tag);
  switch (kind) {
    case 0:
      if (quiet == 0) {
        for (const uint32_t stat : kNewSpeciesStats) {
          support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(stat, tag, 1u);
        }
      }
      support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(kStatSpeciesSeen, tag, 0xFFFFFFFFu);
      support::supportPinataMsg_Send_CheekilySetAutoPlayerStat(kStatSpeciesSeen, tag, 0xFFFFFFFFu);
      uiGameShopUnlockablesManagerInstCheckTrigger(manager, kTriggerUnlock, tag, kTriggerKindSpecies);
      return 1;
    case 23:
      support::supportPinataMsg_Send_CheekilySetPlayerStat(9026u, static_cast<uint32_t>(tag - 950));
      return 1;
    case 30: {
      const uint32_t index = static_cast<uint32_t>(tag - kGardenSwitchFirst);
      if (index <= 9 && kGardenSwitchStats[index] != 0) {
        support::supportPinataMsg_Send_SetClearPlayerStat(kGardenSwitchStats[index], 1u);
      }
      return 1;
    }
    case 33:
      if (tag >= 1111 && tag <= 1132) {
        support::supportPinataMsg_Send_CheekilySetPlayerStat(9027u, static_cast<uint32_t>(tag - 1111));
      } else if (tag >= 1133 && tag <= 1154) {
        support::supportPinataMsg_Send_CheekilySetPlayerStat(9028u, static_cast<uint32_t>(tag - 1133));
      } else if (tag >= 1155 && tag <= 1176) {
        support::supportPinataMsg_Send_CheekilySetPlayerStat(9029u, static_cast<uint32_t>(tag - 1155));
      }
      return 1;
    case 37: {
      stats::statsManagerUnit_s* stats = stats::meLoadStats(tag);
      // Retail quirk: without stats the tag's data is read from guest address 0 and the reference taken at 0 + 8;
      // natively nothing is sent.
      if (stats == nullptr) {
        return 1;
      }
      support::supportPinataMsg_Send_CheekilySetPlayerStat(9025u, stats::statsCommonGetStatValue(stats->common) & 0xFFFFu);
      --stats->refCount;
      return 1;
    }
    case 38:
      support::supportPinataMsg_Send_CheekilySetPlayerStat(9171u, static_cast<uint32_t>(tag - 2149));
      return 1;
    case 44:
      support::supportPinataMsg_Send_CheekilySetPlayerStat(9181u, static_cast<uint32_t>(tag - 2206));
      return 1;
    default:
      return 1;
  }
}
DETIP_NATIVE(sub_826485C0, meVisionUnlockTag);

namespace {

// The paint sweep: brushes of radius 64 every 64 units over x and z from -256 to 256 (y 0).
constexpr float kSweepStart = -256.0f;  // 0x821619E4
constexpr float kSweepStep = 64.0f;     // 0x821613F0
constexpr float kSweepEnd = 256.0f;     // 0x821611CC
constexpr float kDigDepth = 18.0f;      // 0x8212B3E0

// The surface kinds meVisionRunSwitches paints (meVisionPaintGardenSurface's argument).
enum PaintKind : uint32_t {
  kPaintRemoveSand = 3,
  kPaintAddSand = 4,
  kPaintGrass = 27,
  kPaintGrassTwoLayers = 29,
  kPaintAddSnow = 37,
  kPaintRemoveSnow = 38,
  kPaintFlatten = 75,
  kPaintDig = 76,
  kPaintFlattenAgain = 77,
  kPaintMeadow = 120,
};

// The dig brush modes (dig down, or flatten to 0), and the sand and snow brush's modes and what it works on.
constexpr uint32_t kDigDown = 0;
constexpr uint32_t kDigFlatten = 3;
constexpr uint32_t kSandModeRemove = 0;
constexpr uint32_t kSandModeAdd = 1;
constexpr uint32_t kSand = 0;
constexpr uint32_t kSnow = 1;
constexpr uint32_t kBackgroundDef = 23;  // the scene background that holds the garden's surface

// The garden surface of the scene's garden, null when there is none (or the garden's first background is not one).
diggablesurface::diggablesurfaceInst_s* GardenSurface(app::appScene_s* scene) {
  const app::appScene_s* gardenScene = scene->game->garden->scene;
  avatar::avatarInst_s* background = app::appSceneGetFirstBackground(gardenScene);
  if (background == nullptr || background->objectInstance.defId != kBackgroundDef) {
    return nullptr;
  }
  return avatar::avatarInstGetDiggableSurface(background);
}

// One grass layer painted at (x, z) and sent to the others (locked and not instant, then the remote brush), then the
// surface marked to count its tags again.
void PaintGrass(diggablesurface::diggablesurfaceInst_s* surface, float x, float z, uint32_t layer, uint32_t kind, uint32_t sendFlag) {
  diggablesurface::meApplyGrassBrush(surface, x, z, kSweepStep, layer, kind, 1u, 0u);
  diggablesurface::meApplyGrassRemoteBrush(x, z, kSweepStep, layer, kind, sendFlag);
  surface->tagCountCacheInvalid = 1;
}

// The dig brush at the sweep position: the radius 64, the height and depth given, then mode, smoothing, the flag, no dry
// ground and the lock.
void PaintDig(diggablesurface::diggablesurfaceInst_s* surface, const ml::mlVec* pos, float size, uint32_t mode, uint32_t smooth) {
  diggablesurface::diggablesurfaceDigApplyLocalBrush(surface, pos, kSweepStep, size, size, mode, smooth, 1u, 0u, 1u, 1u);
}

}  // namespace

// meVisionPaintGardenSurface(kind) (name proposed): the garden's whole surface swept in steps of 64 from -256 to 256 on
// x and z, a brush of radius 64 at each point: sand taken off or poured on (kinds 3, 4), snow poured on or taken off
// (37, 38), grass layers (27, 29, 120) or the dig brush (flatten for 75 and 77, dig 18 deep for 76). 0 without the
// garden's surface, else 1. A sand brush may move the sweep, which carries on from where it left the position.
uint32_t meVisionPaintGardenSurface(uint32_t kind) {
  app::appScene_s* scene = SceneOfFirstUnit();
  if (scene == nullptr) {
    return 0;
  }
  diggablesurface::diggablesurfaceInst_s* surface = GardenSurface(scene);
  if (surface == nullptr) {
    return 0;
  }
  ml::mlVec pos{};
  float x = kSweepStart;
  pos.x = x;
  pos.y = 0.0f;
  do {
    float z = kSweepStart;
    pos.z = z;
    do {
      uint32_t mode = kSandModeRemove;
      uint32_t which = kSand;
      bool sand = false;
      switch (kind) {
        case kPaintRemoveSand:
          sand = true;
          break;
        case kPaintAddSand:
          mode = kSandModeAdd;
          sand = true;
          break;
        case kPaintGrass:
          PaintGrass(surface, x, z, 1, 1, 0);
          break;
        case kPaintGrassTwoLayers:
          PaintGrass(surface, x, z, 1, 1, 0);
          PaintGrass(surface, x, z, 1, 2, 1);
          break;
        case kPaintAddSnow:
          mode = kSandModeAdd;
          which = kSnow;
          sand = true;
          break;
        case kPaintRemoveSnow:
          which = kSnow;
          sand = true;
          break;
        case kPaintFlatten:
        case kPaintFlattenAgain:
          PaintDig(surface, &pos, 0.0f, kDigFlatten, 1);
          break;
        case kPaintDig:
          PaintDig(surface, &pos, kDigDepth, kDigDown, 0);
          break;
        case kPaintMeadow:
          PaintGrass(surface, x, z, 3, 11, 0);
          break;
        default:
          break;
      }
      if (sand) {
        diggablesurface::diggablesurfaceSandAndSnowApplyLocalBrush(surface, &pos, kSweepStep, mode, which, 1u);
        x = pos.x;
        z = pos.z;
      }
      z += kSweepStep;
      pos.z = z;
    } while (!(z > kSweepEnd));
    x += kSweepStep;
    pos.x = x;
  } while (!(x > kSweepEnd));
  return 1;
}
DETIP_NATIVE(sub_826480B0, meVisionPaintGardenSurface);

namespace {

// The ruffian switches the original keeps for the high bytes 'A' to 'G' (beta card letters): three ruffians of tag 390
// to 393 asked for, Professor Pester (403) when he is not in the garden, or the ruffians sent away (with or without
// him). Retail quirk: they are tested against a high byte, a multiple of 256, less 65, so `which` is never below 7 and
// none runs.
uint32_t RunRuffianSwitch(uint32_t which) {
  constexpr int32_t kRuffianTags[] = {391, 392, 390, 393};
  constexpr int32_t kRuffianPester = 403;
  if (which > 6) {
    return 0;
  }
  garden::gardenMain_s* garden = garden::gardenMainGetGarden();
  if (garden == nullptr) {
    return 0;
  }
  entity::entitySceneControlPinataRuffianLists_s* ruffians = &garden->ruffians;
  if (which < 4) {
    entity::scenecontrol::meAddRuffianToBeCreated(ruffians, kRuffianTags[which], 1);
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRuffianAsked);
    return 1;
  }
  if (which == 4) {
    if (ruffians->runtime.professorIsActive == 0) {
      entity::scenecontrol::meAddRuffianToBeCreated(ruffians, kRuffianPester, 1);
    }
    support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(kStatRuffianAsked);
    return 1;
  }
  const uint32_t withPester = which == 5 ? 0u : 1u;
  entity::scenecontrol::meSendKindOneRuffiansAway(ruffians, withPester);
  support::supportPinataMsg_Send_SetClearPlayerStatForPlayer(withPester != 0 ? kStatRuffiansAwayPester : kStatRuffiansAway);
  return 1;
}

// The switches meVisionRunSwitch runs by the value's high byte.
enum SwitchKind : uint32_t {
  kSwitchSetCredits = 0x300,
  kSwitchTricks = 0x500,
  kSwitchRomance = 0x700,
  kSwitchCredit = 0x900,
  kSwitchFirstSighting = 0xB00,
  kSwitchHouse = 0xD00,
  kSwitchTimeScale = 0x1000,
  kSwitchUnlockClass = 0x1100,
  kSwitchDinosaurColour = 0x1300,
  kSwitchPresetCard = 0xF000,
};

constexpr uint32_t kCreditDebit = 0x80;  // a credit switch takes the money instead
constexpr uint32_t kCreditPowerMask = 0x7F;
constexpr uint32_t kTrickMask = 0xF0;    // the tricks switch takes the low four bits only
constexpr int32_t kTagDinosaur = 29;
constexpr uint32_t kMaxDinosaurColour = 3;

}  // namespace

// meVisionRunSwitch(card, value) (name proposed): one card switch by its high byte: the player's credits set to ten to
// the low byte (0x300) or credited or debited ten to the low seven bits (0x900, bit 7 debits); the card's pinata taught
// or asked for tricks by the low bits (0x500); the romance (0x700), first sighting (0xB00) or house view (0xD00); the
// garden's time scale (0x1000, at least 1); every tag of a class unlocked in unlock mode 3 (0x1100); the dinosaur's
// colour (0x1300); a preset card (0xF000, which always answers 0). Returns 1 when done, else 0.
uint32_t meVisionRunSwitch(uiVisionCard_s* card, uint32_t value) {
  const uint32_t high = value & 0xFF00u;
  const uint32_t low = value & 0xFFu;
  if (high <= kSwitchSetCredits) {
    if (high != kSwitchSetCredits) {
      return RunRuffianSwitch(high - 65);
    }
    player::playerInst_s* player = PlayedPlayer();
    if (player == nullptr) {
      return 0;
    }
    const uint32_t credits = PowerOfTen(static_cast<int32_t>(low));
    player::playerCreditsSetBalance(player, credits);
    // The original passes a third argument (0) the native definition does not take, then the r4 playerCreditsSetBalance
    // leaves, which it does not change: the new balance.
    support::supportPinataMsg_RaisePlayerStat(kStatCreditsSet, credits);
    return 1;
  }
  switch (high) {
    case kSwitchTricks: {
      if (card->pinataTagCount != 1) {
        return 0;
      }
      avatar::avatarInst_s* pinata = meVisionFindCardPinata(card, 0u);
      if (pinata == nullptr) {
        return 0;
      }
      entity::entityBodyPinataAnimalInst_s* tricks = AnimalBodyOf(pinata);
      if ((low & kTrickMask) != 0 || low == 0) {
        return 0;
      }
      if ((low & 1u) != 0) {
        entity::entityBodyPinataAnimalTricksLearnTrick(tricks, UserSessionKey(), 1);
      }
      if ((low & 2u) != 0) {
        entity::entityBodyPinataAnimalTricksLearnTrick(tricks, UserSessionKey(), 2);
      }
      // The original passes a third argument (1), which the native definition does not take.
      if ((low & 4u) != 0) {
        entity::entityBodyPinataAnimalTricksRequestTrick(tricks, 1);
      }
      if ((low & 8u) != 0) {
        entity::entityBodyPinataAnimalTricksRequestTrick(tricks, 2);
      }
      return 1;
    }
    case kSwitchRomance:
      return meVisionShowRomance(card, value);
    case kSwitchCredit: {
      player::playerInst_s* player = PlayedPlayer();
      if (player == nullptr) {
        return 0;
      }
      const uint32_t amount = PowerOfTen(static_cast<int32_t>(value & kCreditPowerMask));
      if ((value & kCreditDebit) != 0) {
        player::playerCreditsDebit(player, amount);
        return 1;
      }
      player::playerCreditsCredit(player, amount);
      support::supportPinataMsg_RaisePlayerStat(kStatCredited, amount);
      return 1;
    }
    case kSwitchFirstSighting: {
      if (card->pinataTagCount != 1 || support::supportPinataTagIsUsable(card->pinataTag) == 0) {
        return 0;
      }
      if (low == kShowFromGarden) {
        avatar::avatarInst_s* pinata = meVisionFindCardPinata(card, 0u);
        if (pinata == nullptr) {
          return 0;
        }
        meVisionShowFirstSighting(pinata->_pinata.tag);
        return 1;
      }
      if (low != kShowNamed) {
        return 0;
      }
      const int32_t tag = card->pinataTag;
      if (support::supportPinataTagClassify(tag) != kClassPinata) {
        return 0;
      }
      meVisionShowFirstSighting(tag);
      return 1;
    }
    case kSwitchHouse:
      return meVisionShowHouse(card, value);
    case kSwitchTimeScale: {
      const float scale = IntToFloat(static_cast<int64_t>(low));
      if (scale < 1.0f) {
        return 0;
      }
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      garden->time->timeScale = scale;
      return 1;
    }
    case kSwitchUnlockClass: {
      if (gUnlockMode != 3) {
        return 0;
      }
      const int32_t tagClass = static_cast<int32_t>(low);
      if (tagClass >= kClassCount) {
        return 0;
      }
      int32_t first = kTagNone;
      int32_t last = kTagNone;
      if (tagClass != kClassEverything) {
        last = support::supportPinataTagClassLastTag(tagClass);
        first = support::supportPinataTagClassFirstTag(tagClass);
      }
      for (int32_t tag = first; tag < last; ++tag) {
        meVisionUnlockTag(tag, tagClass, 0u);
      }
      return 1;
    }
    case kSwitchDinosaurColour: {
      if (low > kMaxDinosaurColour) {
        return 0;
      }
      garden::gardenMain_s* garden = garden::gardenMainGetGarden();
      const ml::mlVec origin{};                      // 0x820EB760
      const scene::scenePinataSearchFlags_s flags{};  // 0x820DA08C
      avatar::avatarInst_s* dinosaur = scene::scenePinataSearchFindClosestPinataTag(garden->scene, nullptr, &origin, kTagDinosaur, 0u, nullptr, &flags, 0u, 0.0f);
      if (dinosaur == nullptr) {
        return 0;
      }
      support::supportPinataAnimalDinosaurReleaseTextures(dinosaur);
      support::supportPinataAnimalDinosaurSetColourIndex(dinosaur, low);
      return 1;
    }
    case kSwitchPresetCard:
      for (const PresetCard& preset : kPresetCards) {
        if (low != preset.id) {
          continue;
        }
        card->itemCount = 1;
        card->useLimitCount = 1;
        card->useLimit = 1;
        card->cooldownCount = 1;
        card->cooldownUnit = kPresetCooldownUnit;
        card->items[0] = preset.tag;
        card->cooldownUnits = kPresetCooldownUnits;
        card->switchCount = 0;
        gDecodeState.step = kStepValidate;
      }
      return 0;
    default:
      return 0;
  }
}
DETIP_NATIVE(sub_82649E98, meVisionRunSwitch);

namespace {

// The switches meVisionRunSwitches handles itself (the rest go to meVisionRunSwitch).
enum CardSwitch : uint32_t {
  kCardSwitchHold = 0x10,
  kCardSwitchUiCount = 0x11,
  kCardSwitchStat = 0x12,
  kCardSwitchUnlockStart = 0x14,
  kCardSwitchRestoreGarden = 0x20,
  kCardSwitchGrass = 0x21,
  kCardSwitchGrassTwoLayers = 0x22,
  kCardSwitchSnow = 0x23,
  kCardSwitchSand = 0x24,
  kCardSwitchUnlockAll = 0x30,
  kCardSwitchWideGarden = 0x31,
  kCardSwitchMusic = 0x32,
  kCardSwitchSpeech = 0x33,
  kCardSwitchSfx = 0x34,
  kCardSwitchFourthVolume = 0x35,
  kCardSwitchUnlockOpen = 0x38,
  kCardSwitchTotem = 0x50,
  kCardSwitchCollection = 0x51,
  kCardSwitchSayLine = 0x52,
  kCardSwitchJournal = 0x53,
  kCardSwitchUnlockNext = 0x55,
};

constexpr int32_t kWideGarden = 512;

// The saved volumes' slots (the audio volumes' four floats).
constexpr uint32_t kVolumeSfx = 0;
constexpr uint32_t kVolumeSpeech = 1;
constexpr uint32_t kVolumeMusic = 2;
constexpr uint32_t kVolumeFourth = 3;

// A saved volume toggled between on and off (above a half goes to 0) and its category set to it (no fade).
void ToggleVolume(uint32_t slot, const char* category) {
  float* volumes = desc::descAudioVolumesGet();
  const float volume = volumes[slot] > 0.5f ? 0.0f : 1.0f;
  volumes[slot] = volume;
  audio::audioCategorySetVolume(category, volume, 0.0f);
}

// The unlock mode stepped from `from` to the next. Whether it was at `from` (the switches then end the run).
bool StepUnlockMode(uint32_t from) {
  if (gUnlockMode != from) {
    return false;
  }
  gUnlockMode = from + 1;
  return true;
}

}  // namespace

// meVisionRunSwitches(card, scene) (name proposed): the card's switches run in order: the ui hold toggled, the ui hold
// count stepped, a stat set, the unlock mode stepped (a step ends the run with 1), the garden surface repainted
// (restored: flattened, grassed, no sand or snow; or grass, snow or sand poured over it), everything unlocked, the
// garden widened, a volume toggled, a totem piece turned on or off and a collection tag unlocked (both end the run),
// the vision line said, the journal opened on the card's tag, and every other value through meVisionRunSwitch. 0 when a
// switch fails, else 1.
uint32_t meVisionRunSwitches(uiVisionCard_s* card, app::appScene_s* scene) {
  for (uint32_t i = 0; i < card->switchCount; ++i) {
    const uint32_t value = uiVisionCardSwitchGet(card, i);
    uint32_t done = 1;
    switch (value) {
      case kCardSwitchHold:
        uiGameHold(uiGameIsHeld() == 0 ? 1u : 0u);
        break;
      case kCardSwitchUiCount: {
        uint32_t* count = uiSystemInstGetHoldCount();
        if (*count == 0) {
          *count = 1;
        } else {
          --*count;
        }
        break;
      }
      case kCardSwitchStat:
        support::supportPinataMsg_Send_SetClearPlayerStat(kStatSwitch, 1u);
        break;
      case kCardSwitchUnlockStart:
        if (StepUnlockMode(0)) {
          return 1;
        }
        break;
      case kCardSwitchRestoreGarden:
        for (const uint32_t kind : {75u, 120u, 3u}) {
          if (meVisionPaintGardenSurface(kind) == 0) {
            return 0;
          }
        }
        done = meVisionPaintGardenSurface(38u);
        break;
      case kCardSwitchGrass:
        done = meVisionPaintGardenSurface(27u);
        break;
      case kCardSwitchGrassTwoLayers:
        done = meVisionPaintGardenSurface(29u);
        break;
      case kCardSwitchSnow:
        done = meVisionPaintGardenSurface(37u);
        break;
      case kCardSwitchSand:
        done = meVisionPaintGardenSurface(4u);
        break;
      case kCardSwitchUnlockAll:
        done = meVisionUnlockAll();
        break;
      case kCardSwitchWideGarden: {
        garden::gardenMain_s* garden = garden::gardenMainGetGarden();
        if (garden == nullptr) {
          return 0;
        }
        garden::gardenMainUpdateGardenWidth(garden, kWideGarden);
        break;
      }
      case kCardSwitchMusic:
        ToggleVolume(kVolumeMusic, kCategoryMusic);
        break;
      case kCardSwitchSpeech:
        ToggleVolume(kVolumeSpeech, kCategorySpeech);
        break;
      case kCardSwitchSfx:
        ToggleVolume(kVolumeSfx, kCategorySfx);
        break;
      case kCardSwitchFourthVolume: {
        float* volumes = desc::descAudioVolumesGet();
        volumes[kVolumeFourth] = volumes[kVolumeFourth] > 0.5f ? 0.0f : 1.0f;
        break;
      }
      case kCardSwitchUnlockOpen:
        if (StepUnlockMode(2)) {
          return 1;
        }
        break;
      case kCardSwitchTotem: {
        if (card->pinataTagCount != 1) {
          break;
        }
        if (support::supportPinataTagIsUsable(card->pinataTag) == 0) {
          return 0;
        }
        if (support::supportPinataTagIsTotemPiece(card->pinataTag) == 0) {
          break;
        }
        const int32_t tag = card->pinataTag;
        garden::gardenMain_s* garden = garden::gardenMainGetGarden();
        if (player::playerInstGetJustForFunFlag() != 0) {
          return 1;
        }
        avatar::avatarInst_s* pole = garden->totemPole;
        if (pole == nullptr) {
          return 1;
        }
        const ds::dsList2_s* heads = &entity::PropOf(pole)->avatarStack;
        for (const uint8_t* entry = heads->base; entry < heads->top; entry += heads->blockSize) {
          avatar::avatarInst_s* piece = *reinterpret_cast<const Ptr<avatar::avatarInst_s>*>(entry);
          if (entity::avatar_support::PinataAvatarOf(piece)->juice.tag != tag) {
            continue;
          }
          if (support::supportPinataMsg_Send_GetTurnedOn(piece) != 0) {
            support::supportPinataMsg_Send_TurnOff(piece);
          } else {
            support::supportPinataMsg_Send_TurnOn(piece);
          }
          return 1;
        }
        return 1;
      }
      case kCardSwitchCollection: {
        if (card->pinataTagCount != 1) {
          break;
        }
        if (card->pinataTag == kTagNone) {
          support::supportPinataSaveGameUnlockAllCollectionTags();
          return 1;
        }
        if (support::supportPinataTagIsUsable(card->pinataTag) == 0) {
          return 0;
        }
        const int32_t tagClass = support::supportPinataTagClassify(card->pinataTag);
        if (tagClass != kClassPinata && tagClass != kClassCollectable) {
          break;
        }
        support::supportPinataSaveGameUnlockCollectionTag(card->pinataTag);
        return 1;
      }
      case kCardSwitchSayLine:
        if (app::appSceneGetThreadId(scene) == 0) {
          return 0;
        }
        SayLine(kTableVision, kLineVision, nullptr);
        break;
      case kCardSwitchJournal:
        if (card->pinataTagCount != 1 || support::supportPinataTagIsUsable(card->pinataTag) == 0) {
          return 0;
        }
        done = meVisionOpenJournalForTag(card, scene, card->pinataTag);
        break;
      case kCardSwitchUnlockNext:
        if (StepUnlockMode(1)) {
          return 1;
        }
        break;
      default:
        // The original passes the scene as a third argument, which meVisionRunSwitch does not read.
        done = meVisionRunSwitch(card, value);
        break;
    }
    if (done == 0) {
      return 0;
    }
  }
  return 1;
}
DETIP_NATIVE(sub_8264A690, meVisionRunSwitches);

}  // namespace detip::native::ui
