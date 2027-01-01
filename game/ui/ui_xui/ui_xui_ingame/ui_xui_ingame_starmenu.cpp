// ui_xui_ingame_starmenu, native: the star menu (StarMenu, scene 77), the radial menu of eight leaves the player opens
// on a target in the garden (and the journal's, the village's, the competition's, the front end's, the pause menu's and
// the tool ring's packets), its dummy control, and the XDK message helpers the link placed beside it.

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "assets/asset_made.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_support.h"
#include "game/actor/actor_types.h"
#include "game/app/app.h"
#include "game/app/app_access.h"
#include "game/app/app_scene.h"
#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/avatar/avatar_types.h"
#include "game/cheats/cheats_shops.h"
#include "game/cursor/cursor.h"
#include "game/cursor/cursor_types.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_bag/entity_avatar_pinata_bag.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_crate/entity_avatar_pinata_crate_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_home/entity_avatar_pinata_home_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_signpost/entity_avatar_pinata_signpost.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_challenges.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_journal_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_mate_types.h"
#include "game/entity/entity_strategy/entity_strategy_decl_animal.h"
#include "game/entity/entity_strategy/entity_strategy_types.h"
#include "game/fx/fx.h"
#include "game/fx/fx_types.h"
#include "game/garden/garden.h"
#include "game/garden/garden_types.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc_detip.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/packets/packet_choice.h"
#include "game/modding/packets/packet_owning.h"
#include "game/modding/packets/packet_ring.h"
#include "game/modding/packets/packets.h"
#include "game/obj/obj.h"
#include "game/pinataactor/pinataactor_accessory.h"
#include "game/pinatajuice/pinatajuice_of.h"
#include "game/pinatajuice/pinatajuice_types.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/scene/scene_pinata_foodsource.h"
#include "game/scene/scene_sfx.h"
#include "game/scene/scene_types.h"
#include "game/replay/replay.h"
#include "game/settings/settings.h"
#include "game/settings/settings_screen.h"
#include "game/stats/stats.h"
#include "game/stats/stats_types.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_actor.h"
#include "game/support/support_pinata_garden.h"
#include "game/support/support_pinata_garden_types.h"
#include "game/support/support_pinata_label.h"
#include "game/support/support_pinata_msg.h"
#include "game/support/support_pinata_shop.h"
#include "game/support/support_pinata_sweet.h"
#include "game/support/support_pinata_world.h"
#include "game/ui/ui_loctext.h"
#include "game/ui/ui_own_textures.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_ida.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_starmenu_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_time_pending.h"
#include "game/ui/ui_xui/ui_xui_module_pending.h"
#include "game/ui/ui_xui/ui_xui_system.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "platform/platform.h"
#include "platform/platform_log.h"

namespace detip::native::ui {

namespace {

namespace fpu = ml::fpu;

using avatar::avatarInst_s;

constexpr uint32_t kStarMenuScene = 77;
constexpr uint32_t kNoLeaf = kStarMenuNoLeaf;
constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr uint32_t kFreedHandle = 0xEEEEEEEEu;
constexpr uint32_t kHandleLimit = 0x00960000u;

// The menu pad: one pad info shared by every open star menu (0x83E9A1F0), pushed when the first opens and popped with
// the last (its users at 0x83E9A1F4).
Ptr<pad::padInfo_s> g_pad;
uint32_t g_padUsers = 0;

uiXuiClassStatics_s g_starMenuClass;     // 0x83D216B0, 0x83D216AC
uiXuiClassStatics_s g_dummyControlClass; // 0x83D216A8, 0x83D216A4

// The leaves' colour names (0x82BA11C8), their visuals "leaf_<colour>".
constexpr const char16_t* kLeafColourNames[] = {u"Green", u"Red", u"Orange", u"Yellow", u"Lime", u"Blue", u"Purple", u"Pink"};

// Each tag class's kind of object (0x820D36F0): 1 the animals' classes, 2 the helpers', 3 the rest.
constexpr int32_t kTagClassKinds[] = {
    1, 1, 1, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
};

// The residents search's status flags (0x820DA098).
constexpr scene::scenePinataSearchFlags_s kResidentFlags{0x800, 0x4, 0};

// The cues the menu plays, at 0.8.
constexpr const char* kCueOpen = "XACT_CUE_MENUTOOLS_MENU_OPEN";
constexpr const char* kCueClose = "XACT_CUE_MENUTOOLS_MENU_CLOSE";
constexpr const char* kCueShortDown = "XACT_CUE_MENUTOOLS_SHORTDOWN";
constexpr float kCueVolume = std::bit_cast<float>(0x3F4CCCCDu);  // 0x8204CCD0, 0.8

constexpr float kBlurBlend = 0.3f;                                     // 0x8210AA10
constexpr float kQuarterTurn = std::bit_cast<float>(0x3F490FDBu);      // 0x821613E4, pi / 4
constexpr float kSelectionScale = std::bit_cast<float>(0x3F99999Au);   // 1.2, 0x821611E8
constexpr float kButtonRepeat = std::bit_cast<float>(0x3D4CCCCDu);     // 0.05, 0x820CC434
constexpr float kStickDeadZone = std::bit_cast<float>(0x3DCCCCCDu);    // 0.1, 0x8215C720
constexpr float kStickHysteresis = std::bit_cast<float>(0x3A83126Fu);  // 0.001, 0x8204A4A0
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);   // 0x821611A0
constexpr double kTwoPiDouble = std::bit_cast<double>(0x401921FB60000000ull);  // 0x821612B0

// The stick angle's thresholds (0x82161958 to 0x82161974) and the leaf above each, tested from the smallest up: the last
// one passed wins; above the last, leaf 1 again.
struct uiStarMenuLeafSector_s {
  float above;
  uint32_t leaf;
};
constexpr uiStarMenuLeafSector_s kLeafSectors[] = {
    {std::bit_cast<float>(0x3E9AA9BDu), 2},
    {std::bit_cast<float>(0x3FA95B24u), 4},
    {std::bit_cast<float>(0x3FF6B002u), 7},
    {std::bit_cast<float>(0x403CB05Bu), 6},
    {std::bit_cast<float>(0x40635ACAu), 5},
    {std::bit_cast<float>(0x40925992u), 3},
    {std::bit_cast<float>(0x40A5AECAu), 0},
};
constexpr float kLastSector = std::bit_cast<float>(0x40C65AF7u);

// Abilities, stats and the rest the menu uses.
constexpr uint32_t kAbilityA = 80;
constexpr uint32_t kAbilityB = 81;
constexpr uint32_t kAbilityJournalBack = 117;
constexpr uint32_t kAbilityCommand = 194;
constexpr uint32_t kStatCanFocus = 9074;
constexpr uint32_t kStatPauseFirstTime = 9112;
constexpr uint32_t kStatPlayerLeaf = 9078;
constexpr uint32_t kStatCrateSent = 9052;
constexpr uint32_t kStatCrateSentToHost = 9160;
constexpr uint32_t kActivityStarMenu = 7;
constexpr uint32_t kMaxLevel = 9999;       // the level the guest shows in the host's garden
constexpr uint32_t kMaxMoney = 999999999;  // the guest's money in the host's garden
constexpr int32_t kTagAccessoryCocoon = 1904;
constexpr int32_t kTagHarvester = 397;
constexpr int32_t kTagCrateReader = 397;
constexpr int32_t kTagAbility = 97;

// The kinds of target (avatarPinata_s.tagClass).
constexpr uint32_t kKindAnimal = 0;
constexpr uint32_t kKindHelper = 2;
constexpr uint32_t kKindTreePlant = 5;
constexpr uint32_t kKindTreePlant2 = 6;
constexpr uint32_t kKindCrateItem = 10;
constexpr uint32_t kKindHome = 18;
constexpr uint32_t kKindCrate = 46;

// The bags' items: the game's seed and fertiliser bags, and native only the two the More Bags setting adds, numbers no item
// of the game's has.
constexpr int32_t kItemSeedBag = 51;
constexpr int32_t kItemFertiliserBag = 52;
constexpr int32_t kItemCandyBag = 1002;
constexpr int32_t kItemProduceBag = 1003;

// The packets' items: the game's four, and native only the leaf that opens the packet ring's next page and the mods'
// packets, each by its number (modding::packets::Packet::surface, from 1) after that leaf's.
constexpr int32_t kItemPacketGrass = 5;
constexpr int32_t kItemPacketGrassLong = 6;
constexpr int32_t kItemPacketSnow = 7;
constexpr int32_t kItemPacketSand = 8;
constexpr int32_t kItemMorePackets = 0x10000;

// The loc texts naming the seed bag (the tool ring's) and the fertiliser bag (the plant ring's).
constexpr const char* kToolRingTexts = "aid_loctext_pinata_text_ui_starmenu_noselection";
constexpr const char* kPlantRingTexts = "aid_loctext_pinata_text_ui_starmenu_treeplant";

// The front end save slot leaf's item.
constexpr int32_t kItemSaveSlot = 146;

// The interface names _MeUpdateInterfaceForAvatar picks by what the cursor points at.
constexpr const char* kInterfaceSubGardenBorder = "updateinterface_subgardenborder";
constexpr const char* kInterfaceNoSelectionBorder = "updateinterface_noselectionborder";
constexpr const char* kInterfaceSubGarden = "updateinterface_subgarden";
constexpr const char* kInterfaceCocoon = "updateinterface_cocoon";
constexpr const char* kInterfaceAnimalInjured = "updateinterface_animalinjured";
constexpr const char* kInterfaceAnimalBaby = "updateinterface_animalbaby";
constexpr const char* kInterfaceAnimal = "updateinterface_animal";
constexpr const char* kInterfaceHelperHarvester = "updateinterface_helperharvester";
constexpr const char* kInterfaceHelper = "updateinterface_helper";
constexpr const char* kInterfaceHome = "updateinterface_home";
constexpr const char* kInterfaceCrate = "updateinterface_crate";
constexpr const char* kInterfaceTreePlant = "updateinterface_treeplant";
constexpr const char* kInterfaceGeneric = "updateinterface_generic";
constexpr const char* kInterfaceNoSelection = "updateinterface_noselection";

// The other rings' item assets, and the front end menus' and journal pages' name suffixes (0x82BA1448, and 504 bytes
// before it, read through the guest table natively kept in the front end conversion).
constexpr const char* kNameCompetition = "starMenuCompetition";
constexpr const char* kNameVillage = "starMenuVillage";
constexpr const char* kNamePacket = "starMenuPacket";

// The game messages the menu acts on, and the actions of messages 294 and 295.
constexpr uint32_t kMsgPanicWithoutFrontend = 131;
constexpr uint32_t kMsgPanicOnZero = 135;
constexpr uint32_t kMsgTargetInterface = 159;
constexpr uint32_t kMsgTargetGone = 160;
constexpr uint32_t kMsgStorageChanged = 245;
constexpr uint32_t kMsgSignInChanged = 246;
constexpr uint32_t kMsgActionPressed = 294;
constexpr uint32_t kMsgActionReleased = 295;
constexpr uint32_t kMsgActionCancelled = 298;
constexpr uint32_t kMsgCursorHotSwapTool = 302;
constexpr uint32_t kMsgToolEnable = 306;
constexpr uint32_t kMsgCrateSent = 557;
constexpr uint32_t kMsgQueryPlayerStat = 646;
constexpr uint32_t kMsgParentClosed = 660;
constexpr uint32_t kMsgUiQuery = 664;
constexpr uint32_t kMsgRefresh = 665;
constexpr uint32_t kMsgShopReply = 666;
constexpr uint32_t kMsgSceneChanged = 672;
constexpr uint32_t kMsgTargetChanged = 674;
constexpr uint32_t kMsgJournalOpenPage = 686;
constexpr uint32_t kMsgRefreshFromCursor = 697;
constexpr uint32_t kActionA = 80;
constexpr uint32_t kActionB = 81;
constexpr uint32_t kActionCloseJournal = 82;
constexpr uint32_t kActionClose = 84;
constexpr uint32_t kActionJournalBackAlt = 117;
constexpr uint32_t kActionNone = 220;
constexpr uint32_t kAnyLevel = 60;
constexpr uint32_t kToolPacket = 3;
constexpr uint32_t kToolBag = 5;
constexpr uint32_t kGuideKeyboardBlade = 2;

// The game messages the menu reads, each as its sender lays it out. On the console every one is words from +4 on; natively
// a pointer takes 8 bytes on an 8 byte boundary, so the two kinds differ:
// * an action (294, 295, 298: supportPinataMsgAction_s) and the pointer messages (159 the avatar exchanged and the one
//   taking its place, 160 an avatar gone, 672 the scene promoted, 674 a home's mating changed): one or two pointers, the
//   handled word and an action's player;
// * the word messages (135, 245, 246, 306, 660 a close asked for, 665 the menu refreshed, 666 the shop's reply): words at
//   +4 and +8 and the handled word at +12. Read through the pointer view, their words would be taken from +8 and the
//   handled word written at +24, past the end of the 16 byte 660 and over the sender's frame: the crash in
//   IngameAlertsBar::_MeTestAutomaticAlerts after the alerts bar's switch proposal (docs/native_missions.md).
struct uiStarMenuMsg_s {
  obj::objMsg_s head;
  Ptr<void> arg;             // +4
  Ptr<void> arg2;            // +8
  uint32_t handled;          // +12
  uint8_t player;            // +16 an action's player
  uint8_t unknown_11[3];
};
struct uiStarMenuWordMsg_s {
  obj::objMsg_s head;
  uint32_t word;             // +4
  uint32_t word2;            // +8
  uint32_t handled;          // +12
};

// The messages the menu sends: a tool hot swap (302: the tool, its level, the answer), a player stat asked for (646:
// the stat, the answer), a ui query (664: the query, the answer) and the crate's sent stat (557). A journal page (686)
// goes as support::supportPinataMsgJournalOpen_s.
struct uiStarMenuQueryMsg_s {
  obj::objMsg_s head;
  uint32_t value;      // +4
  uint32_t answer;     // +8
  uint32_t handled;    // +12
};

// The scene 116 (inside a home) is opened with.
struct uiStarMenuHomeInit_s {
  uint32_t unknown_00;
  Ptr<avatarInst_s> target;  // +4
  uint32_t a;                // +8 1
  uint32_t b;                // +12
};

// How a character's line about an owner shows (gameEventCharacterParams_s, laid out in entity_strategy_pending_id01.h).
struct uiStarMenuCharacterParams_s {
  uint32_t a;          // +0 1
  uint32_t unknown_04[2];
  uint32_t b;          // +12 1
  uint32_t unknown_10;
  Ptr<uint32_t> answer;
  uint32_t unknown_18[2];
};

// Whether the guest plays in the host's garden as the player asked (the guest shows the most money and level).
bool GuestInHostGarden(const player::playerInst_s* player) {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  return players->justForFunFlag != 0 && players->tutorialPlayer.get() == player;
}

uiXuiScenePinata_s* PinataOf(uiStarMenu_s* self) {
  return &self->scene;
}

uiXuiScene_s* SceneOf(uiStarMenu_s* self) {
  return &self->scene.scene;
}

// The button of a leaf. Retail quirk: for no leaf (8) the original reads the first leaf icon's word; natively 0.
uiXuiHandle LeafButton(const uiStarMenu_s* self, uint32_t leaf) {
  return leaf < kStarMenuLeaves ? self->leafButtons[leaf] : 0;
}

// The button object of a handle (the button class looked up first, as XuiClass_Button_c's _MeEnsure does it).
uiXuiButton_s* ButtonObject(uiXuiHandle handle) {
  XuiClass_Button_c___MeEnsureXuiClass_Button_c();
  void* object = nullptr;
  uiXuiObjectFromHandle(handle, &object);
  return static_cast<uiXuiButton_s*>(object);
}

// A cue played on the menu's scene at 0.8.
void PlayCue(uiStarMenu_s* self, const char* cue) {
  app::appScene_s* scene = XuiSystem_c__meGetSceneWorkspace(self->scene.scene.system);
  const uint32_t token = audio::audioCueIdGetToken(cue);
  scene::sceneSfxOneShotHash(scene, &token, nullptr, nullptr, kCueVolume);
}

// The drawn scene (the scene stack's really active unit's).
app::appScene_s* SlotScene() {
  return app::appSceneGetReallyActiveScene();
}

// A garden scene's first cursor, null when a link is missing.
cursor::cursorInst_s* SceneCursor(const app::appScene_s* scene) {
  if (scene == nullptr || scene->game == nullptr) {
    return nullptr;
  }
  return scene->game->cursorTargets.cursorShown;
}

// The cursor's target avatar (its target's info).
avatarInst_s* CursorTarget(const cursor::cursorInst_s* cursor) {
  return cursor->target->info.avatar;
}

// The visual of a control (attached first when it has none).
uiXuiHandle ControlVisual(uiXuiHandle* control) {
  uiXuiHandle visual = 0;
  if (uiXuiControlGetVisual(*control, &visual) < 0) {
    CXuiControl__AttachVisual(control);
    uiXuiControlGetVisual(*control, &visual);
  }
  return visual;
}

// A visual's new and hint backgrounds shown as asked.
void ShowBackgrounds(uiXuiHandle visual, uint32_t showNew, uint32_t showHint) {
  uiXuiHandle newBackground = 0;
  uiXuiHandle hintBackground = 0;
  uiXuiElementGetChildById(visual, u"newBackground", &newBackground);
  uiXuiElementGetChildById(visual, u"hintBackground", &hintBackground);
  XuiElementSetShow(newBackground, showNew);
  XuiElementSetShow(hintBackground, showHint);
}

// The pause scene class's object of the menu's element, null without one.
void* PauseSceneObject(const uiStarMenu_s* self) {
  const uiXuiHandle cast = uiXuiDynamicCast(self->scene.scene.handle, uiXuiPauseSceneClass());
  if (cast == 0) {
    return nullptr;
  }
  void* object = nullptr;
  uiXuiObjectFromHandle(cast, &object);
  return object;
}

// The pause scene's object marked (+72 and +76), as the menu does before it hands over to a nested scene or a pip.
void MarkPauseScene(const uiStarMenu_s* self) {
  for (const uint32_t field : {72u, 76u}) {
    void* object = PauseSceneObject(self);
    if (object != nullptr) {
      uiXuiPauseSceneSetWord(object, field, 1);
    }
  }
}

// The journal's page turn: the pause scene object's transition played on the menu.
void PlayJournalTransition(const uiStarMenu_s* self) {
  const uiXuiHandle handle = self->scene.scene.handle;
  const void* object = PauseSceneObject(self);
  if (object == nullptr) {
    return;
  }
  uiXuiPlayTransitionOnScene(handle, uiXuiPauseSceneGetTransition(object), 2, 1);
}

// A scene created from the menu (its id as the parent, the user, its owner and the init data). The new scene's id.
uint32_t CreateScene(uiStarMenu_s* self, uiXuiSystem_s* system, uint32_t sceneId, uint32_t user, void* init, uint32_t a, uint32_t b) {
  uiXuiSceneCreateInit_s params{};
  params.parent = self->scene.scene.id;
  params.user = static_cast<uint8_t>(user);
  params.rendersToTexture = 0;
  params.owner = self->scene.scene.owner;
  params.data = init;
  uiXuiHandle created = 0;
  return XuiSystem_c__CreateScene(system, sceneId, &created, &params, a, b);
}

// A nested star menu of a type (its target) created for a user, the pause scene marked and the menu navigated to it.
void OpenNestedMenu(uiStarMenu_s* self, int32_t type, void* arg, uint32_t user) {
  uiStarMenuInit_s init{};
  init.talking = 0;
  init.type = type;
  init.data = arg;
  const uint32_t scene = CreateScene(self, uiSystemInstGetXuiSystem(), kStarMenuScene, user, &init, 1, 1);
  MarkPauseScene(self);
  XuiClass_Scene__NavigateToScene(SceneOf(self), scene);
}

// The front end's controller told a button closed the menu (event 4, then -1 and 28).
void NotifyFrontendClosed(uiStarMenu_s* self) {
  StarMenu___MeFrontendButtonPressed(self);
  entity::scenecontrol::entitySceneControlPinataFrontendNotifyEx(self->frontendController, 4);
  entity::scenecontrol::entitySceneControlPinataFrontendNotify(self->frontendController, kNone, 28);
}

// A journal page opened by message 686.
void SendJournalPage(uint32_t page) {
  support::supportPinataMsgJournalOpen_s msg{};
  obj::objMsgInit(&msg.head, kMsgJournalOpenPage);
  msg.avatar = nullptr;
  msg.kind = page;
  msg.item = 63;
  msg.layout12 = 39;
  msg.layout16 = 4;
  msg.index = 1;
  msg.topItem = 0;
  msg.scroll = 0;
  support::_meSendMessageToJournal(&msg.head);
}

// The handle on top of the xui system's focus stack, -1 when it is empty.
uint32_t FocusTop(const uiStarMenu_s* self) {
  const ds::dsList_s* stack = self->scene.scene.system->focusManager->focusStack;
  const uint8_t* top = stack->top.get();
  if (top == stack->base.get()) {
    return kNone;
  }
  return *reinterpret_cast<const uint32_t*>(top - stack->blockSize);
}

// Whether a scene id is a real one (not -1, not freed, below the scene table's).
bool IsLiveSceneId(uint32_t id) {
  return id != kNone && id != kFreedHandle && (id & 0xFFFF0000u) < kHandleLimit;
}

// Native only: whether a leaf of the menu is the tool ring's seed bag standing for the ring of bags (More Bags).
bool OpensBags(const uiStarMenu_s* self, int32_t item) {
  return item == kItemSeedBag && self->type == kStarMenuAvatar && settings::settingsBool(settings::kMoreBags);
}

// Whether the tool ring's packet leaf opens the ring of packets: the player has more than the grass, or native only a mod's.
bool OpensPackets(player::playerInst_s* player) {
  return player::playerHasSpecialPacket(player) != 0 || !modding::packets::OwnedPackets().empty();
}

// Native only: the mod's packet a leaf's item stands for; null for every other item.
const modding::packets::Packet* PacketOfItem(int32_t item) {
  return item > kItemMorePackets ? modding::packets::PacketOfSurface(static_cast<uint16_t>(item - kItemMorePackets)) : nullptr;
}

// The menu interface of an asset reference name, built with the wanted leaf.
void BuildNamed(uiStarMenu_s* self, const char* name, uint32_t wantedLeaf, uint32_t changeFocus) {
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(name, aid);
  StarMenu___MeUpdateInterfaceWithItems(self, aid, wantedLeaf, changeFocus);
}

// What a pressed leaf's item works with: the menu, the leaf's button object, its item and the release's player.
struct uiStarMenuPress_s {
  uiStarMenu_s* self;
  uiXuiButton_s* button;
  int32_t item;
  uint32_t player;
};

// The tables: the scene's (vtbl_StarMenu) and the dummy control's (vtbl_StarMenuDummyControl).
const uiXuiSceneFuncs_s* StarMenuVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onStateChange = +[](uiXuiScene_s* scene, uint32_t state, uint32_t old) { StarMenu___MeOnStateChange(SceneAs<uiStarMenu_s>(scene), state, old); };
    table.canHandleButton = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t user) { return StarMenu___MeCanHandleButton(SceneAs<uiStarMenu_s>(scene), object, key, user); };
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return StarMenu__OnInit(SceneAs<uiStarMenu_s>(scene), static_cast<const uiStarMenuInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { StarMenu__OnDestroy(SceneAs<uiStarMenu_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { StarMenu__OnTick(SceneAs<uiStarMenu_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s* scene) { StarMenu__OnOpenShow(SceneAs<uiStarMenu_s>(scene)); };
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t back) { StarMenu__OnClosing(SceneAs<uiStarMenu_s>(scene), back); };
    table.onOpened = +[](uiXuiScene_s* scene) { StarMenu__OnTransToFinished(SceneAs<uiStarMenu_s>(scene)); };
    table.onNotifyKeyUp = +[](uiXuiScene_s* scene, uiXuiHandle object, uint32_t key, uint32_t) { return StarMenu__OnPressing(SceneAs<uiStarMenu_s>(scene), object, key); };
    table.onSetFocus = +[](uiXuiScene_s* scene, uint32_t from) { return StarMenu__OnSetFocus(SceneAs<uiStarMenu_s>(scene), from); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { StarMenu__GameMessageHandler(SceneAs<uiStarMenu_s>(scene), msg); };
  });
}

const uiXuiImplFuncs_s* DummyControlVtable() {
  return ClassTable<uiXuiImplFuncs_s>([](uiXuiImplFuncs_s& table) {
    table.objectProc = CXuiElementImplBase__ObjectProc;
    table.dispatchMessageMap = StarMenuDummyControl__DispatchMessageMap;
  });
}

}  // namespace

// StarMenu::CreateInstance(handle, out): a new star menu, constructed by StarMenu::StarMenu. kXuiOk, or kXuiOutOfMemory.
int32_t StarMenu__CreateInstance(uiXuiHandle object, void** out) {
  uiStarMenu_s* block = AllocInstance<uiStarMenu_s>(out);
  if (block == nullptr) {
    return kXuiOutOfMemory;
  }
  uiStarMenu_s* menu = StarMenu__StarMenu(block);
  if (menu == nullptr) {
    return kXuiOutOfMemory;
  }
  menu->scene.scene.handle = object;
  *out = menu;
  return kXuiOk;
}
DETIP_NATIVE(sub_826355A8, StarMenu__CreateInstance);

// StarMenuDummyControl::CreateInstance(handle, out): a new dummy control (a table and the handle). kXuiOk, or
// kXuiOutOfMemory.
int32_t StarMenuDummyControl__CreateInstance(uiXuiHandle object, void** out) {
  auto* control = AllocInstance<uiStarMenuDummyControl_s>(out);
  if (control == nullptr) {
    return kXuiOutOfMemory;
  }
  control->impl.handle = 0;
  control->impl.vtable = DummyControlVtable();
  control->impl.handle = object;
  *out = control;
  return kXuiOk;
}
DETIP_NATIVE(sub_82635618, StarMenuDummyControl__CreateInstance);

// StarMenuDummyControl::DestroyInstance(object): the block freed. kXuiOk.
int32_t StarMenuDummyControl__DestroyInstance(void* object) {
  FreeInstance(object);
  return kXuiOk;
}
DETIP_NATIVE(sub_82635688, StarMenuDummyControl__DestroyInstance);

// StarMenuDummyControl::DispatchMessageMap(this, msg): XM_GET_FOCUSABLE (11) answers yes and is handled. kXuiOk.
int32_t StarMenuDummyControl__DispatchMessageMap([[maybe_unused]] void* self, uiXuiMessage_s* msg) {
  if (msg->id != kXmGetFocusable) {
    return kXuiOk;
  }
  *static_cast<uint32_t*>(msg->data.get()) = 1;
  msg->handled = 1;
  return kXuiOk;
}
DETIP_NATIVE(sub_826356B0, StarMenuDummyControl__DispatchMessageMap);

// StarMenu::StarMenu(this): the scene built (scene 77), its elements and state cleared, the handles at -1, no leaf
// selected, the old stick at 0. Returns this.
uiStarMenu_s* StarMenu__StarMenu(uiStarMenu_s* self) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(PinataOf(self), static_cast<int32_t>(kStarMenuScene));
  self->scene.scene.vtable = StarMenuVtable();
  for (uiXuiHandle& leaf : self->leaves) {
    leaf = 0;
  }
  for (uiXuiHandle& button : self->leafButtons) {
    button = 0;
  }
  self->stickPrevious = {};
  self->btnSelection = 0;
  self->selectedLeafText = 0;
  self->dummyControl = 0;
  self->topControl = 0;
  self->bottomControl = 0;
  self->topText = 0;
  self->bottomText = 0;
  self->bottomLeftControl = 0;
  self->bottomLeftText = 0;
  self->target = nullptr;
  self->talking = 0;
  self->interfaceParam = 0;
  self->shopPending = 0;
  self->helperPending = 0;
  self->shopAway = 0;
  self->commandHeld = 0;
  self->heldPopup = 0;
  self->giveMoneyPending = 0;
  self->journalPage = nullptr;
  self->journalEnabled = 0;
  self->showNewBackground = 0;
  self->blurEffect = nullptr;
  self->topBubble = nullptr;
  self->bottomBubble = nullptr;
  self->hadSelection = 0;
  self->autoSaveCountdown = 0;
  self->frontendController = nullptr;
  self->unknown_284 = kNone;
  self->unknown_28C = kNone;
  self->unknown_288 = kNone;
  self->giveMoney = -1;
  self->sackEvent = -1;
  self->cashPip = -1;
  self->unknown_35C = kNone;
  self->selected = kNoLeaf;
  self->shopId = 12;
  self->refreshOnShow = 1;
  return self;
}
DETIP_NATIVE(sub_826356D8, StarMenu__StarMenu);

// StarMenu::_MeSetLeafColour(this, leaf, colour): the leaf's "Visual" property set to leaf_<colour> unless it is that
// already.
void StarMenu___MeSetLeafColour(uiStarMenu_s* self, uint32_t leaf, uint32_t colour) {
  uint32_t id = 0;
  uiXuiPropValue_s value{};
  value.type = 0;
  value.floatValue = 0.0f;
  const uiXuiHandle element = self->leaves[leaf];
  uiXuiObjectGetPropertyId(element, u"Visual", &id);
  uiXuiObjectGetProperty(element, id, 0, &value);
  char16_t* text = uiTextBuffer();
  text[0] = 0;
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"leaf_%s", kLeafColourNames[colour]);
  if (libcmt::wcscoll(text, value.text) != 0) {
    uiXuiPropValueFromString(text, kXuiPropTypeString, &value);
    uiXuiObjectSetProperty(element, id, 0, &value);
  }
  uiXuiPropValueClear(&value);
}
DETIP_NATIVE(sub_82638890, StarMenu___MeSetLeafColour);

// StarMenu::_MeSetShowNewBackground(this, button, show, hint): the button's visual attached when it has none, its new
// background shown for a new item without a hint and its hint background for one with a hint; showing marks the menu.
void StarMenu___MeSetShowNewBackground(uiStarMenu_s* self, uiXuiButton_s* button, uint32_t show, uint32_t hint) {
  if (show != 0) {
    self->showNewBackground = 1;
  }
  const uiXuiHandle visual = ControlVisual(&button->impl.handle);
  const bool isShown = show != 0;
  const bool isHint = hint != 0;
  ShowBackgrounds(visual, (isShown && !isHint) ? 1u : 0u, (isShown && isHint) ? 1u : 0u);
}
DETIP_NATIVE(sub_8263A528, StarMenu___MeSetShowNewBackground);

// StarMenu::OnTransToFinished(this): the open cue played and the selected leaf focused; the front end menu then goes
// back where it was asked to, refreshes when asked, and rebuilds (now, or later while busy) when the garden asked for it
// with nothing to go back to.
void StarMenu__OnTransToFinished(uiStarMenu_s* self) {
  PlayCue(self, kCueOpen);
  StarMenu___MeGiveLeafFocus(self, self->selected, 0, 0);
  if (self->type != kStarMenuFrontend) {
    return;
  }
  if (self->goBack != 0) {
    XuiClass_Scene__NavigateBackToScene(SceneOf(self), self->backTarget);
    self->goBack = 0;
  }
  if (self->refreshLater != 0) {
    StarMenu___MeFrontendRefresh(self, 1);
    self->refreshLater = 0;
  }
  int32_t* rebuild = uiGameGetFrontendRebuild();
  if (self->noNested == 0 || *rebuild == 0) {
    return;
  }
  *rebuild = 0;
  if (self->scene.scene.state != 0) {
    self->refreshLater = 1;
    return;
  }
  StarMenu___MeRefreshOrBuildMenu(self, nullptr, 0, 0);
}
DETIP_NATIVE(sub_8263AA50, StarMenu__OnTransToFinished);

// StarMenu::OnOpenShow(this): the scene shown; a menu waiting for its new background rebuilt for its target, an animal
// or helper target told the player focused it, the journal ring focusing its leaf and showing the first time pip once,
// and the front end's guide texture shown on its signpost.
void StarMenu__OnOpenShow(uiStarMenu_s* self) {
  XuiClass_Scene__OnOpenShow(SceneOf(self));
  if (self->showNewBackground != 0 && self->refreshOnShow == 0) {
    StarMenu___MeRefreshOrBuildMenu(self, self->target, 0, 0);
  }
  self->refreshOnShow = 0;
  avatarInst_s* target = self->target;
  if (target != nullptr) {
    const uint32_t kind = target->_pinata.tagClass;
    if (kind == kKindAnimal || kind == kKindHelper) {
      // The second argument is a focused flag here (the native declaration types it as the player).
      support::supportPinataMsg_Send_PlayerFocused(target, reinterpret_cast<player::playerInst_s*>(static_cast<uintptr_t>(1)));
    }
  }
  if (self->type == kStarMenuJournal) {
    StarMenu___MeGiveLeafFocus(self, self->selected, 0, 1);
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPauseFirstTime, player::playerInstGetCurrentPlayer()) != 0) {
      game::gameEventSendCharacterFromTableArgListAButton(383, 84, 0, self->scene.scene.owner.get(), 0, nullptr, nullptr, 0);
      support::supportPinataMsg_Send_SetClearPlayerStat(kStatPauseFirstTime, 0);
    }
  }
  if (self->type == kStarMenuFrontend && self->scene.scene.rendersToTexture != 0) {
    entity::entityAvatarPinataSignpostShowTexture(reinterpret_cast<avatarInst_s*>(self->scene.scene.owner.get()), self->scene.scene.dbTexture.get());
  }
}
DETIP_NATIVE(sub_8263AB90, StarMenu__OnOpenShow);

// StarMenu::OnClosing(this, closing): a menu with no live scene it nests in lets go of the pause scene's hold (+76) and,
// closing, plays its close cue; a talking target's item menu is told it closed, a held command given back. Closing, the
// pause menu gives back the crate's held ability with an auto save and a held credits scene goes. The target's displays
// come back (not for tags 173 and 174), the front end's guide texture goes, and the focus handle is given back.
void StarMenu__OnClosing(uiStarMenu_s* self, uint32_t closing) {
  const uint32_t nested = self->scene.scene.childScene;
  if (!IsLiveSceneId(nested)) {
    void* object = PauseSceneObject(self);
    if (object != nullptr) {
      uiXuiPauseSceneSetWord(object, 76, 0);
    }
    if (closing != 0) {
      StarMenu___MePlayCloseSfx(self);
    }
  }
  if (self->talking != 0) {
    // Stage 1 passes the menu's id first and the target second; the native declaration has (item, menu).
    support::supportPinataMsg_Send_CursorItemMenuHasClosed(self->target, self->scene.scene.id);
    self->talking = 0;
  }
  if (self->commandHeld != 0) {
    self->commandHeld = 0;
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityCommand, 1);
  }
  if (closing != 0) {
    int32_t* held = uiGameGetCrateHeldAbility();
    if (self->type == kStarMenuPause && *held != 0) {
      support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 0);
      *held = 0;
    }
    if (self->heldPopup != 0) {
      uiGameCloseCredits();
      self->heldPopup = 0;
    }
  }
  avatarInst_s* target = self->target;
  if (target != nullptr) {
    const int32_t tag = target->_pinata.tag;
    if (tag != 173 && tag != 174) {
      uiGameAvatarRefreshDisplay(target);
    }
  }
  if (self->type == kStarMenuFrontend && self->scene.scene.rendersToTexture != 0 && self->guideOnClose != 0) {
    entity::entityAvatarPinataSignpostReleaseTexture(reinterpret_cast<avatarInst_s*>(self->scene.scene.owner.get()), self->scene.scene.dbTexture.get());
  }
  uiXuiScene_s* scene = SceneOf(self);
  if (scene->takesFocus != 0 && scene->focusGiven != 0) {
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
  }
}
DETIP_NATIVE(sub_8263ACD0, StarMenu__OnClosing);

// StarMenu::_MeSetScreenBlurred(this, blurred, fade): the screen behind the menu blurred (a screen blur effect over the
// scene, fading with `fade`) or the blur let go; never for the front end menu.
void StarMenu___MeSetScreenBlurred(uiStarMenu_s* self, uint32_t blurred, uint32_t fade) {
  if (self->type == kStarMenuFrontend) {
    return;
  }
  if (blurred == 0) {
    fx::effectScreenBlur* blur = self->blurEffect;
    blur->holdForever = 0;
    self->blurEffect = nullptr;
    return;
  }
  void* memory = Allocate(sizeof(fx::effectScreenBlur));
  if (memory == nullptr) {
    self->blurEffect = nullptr;
    return;
  }
  self->blurEffect = fx::effectScreenBlur__effectScreenBlur(static_cast<fx::effectScreenBlur*>(memory), self->scene.scene.system->scene, kBlurBlend, kBlurBlend, fade, 1, 1.0f);
}
DETIP_NATIVE(sub_8263B6F0, StarMenu___MeSetScreenBlurred);

// StarMenu::_MePlayCloseSfx(this): the menu's close cue played at 0.8.
void StarMenu___MePlayCloseSfx(uiStarMenu_s* self) {
  PlayCue(self, kCueClose);
}
DETIP_NATIVE(sub_8263AE70, StarMenu___MePlayCloseSfx);

// StarMenu::_MeTotalRefresh(this, fromCursor): the menu rebuilt for its target, or for what the drawn scene's cursor
// holds (a picked up juice for tool 13, else its target), then the selected leaf given the focus again.
void StarMenu___MeTotalRefresh(uiStarMenu_s* self, uint32_t fromCursor) {
  avatarInst_s* target = self->target;
  if (fromCursor != 0) {
    target = nullptr;
    cursor::cursorInst_s* cursor = SceneCursor(SlotScene());
    if (cursor != nullptr) {
      cursor::cursorMarker_s* marker = cursor->marker;
      if (cursor::cursorMarkerGetKind(marker) == 13) {
        target = pinatajuice::pinatajuiceGetPickedUp(pinatajuice::JuiceOf(cursor::cursorMarkerGetFxCursor(marker, 0)));
      } else {
        target = CursorTarget(cursor::cursorMarkerGetCursor(marker));
      }
    }
  }
  StarMenu___MeRefreshOrBuildMenu(self, target, 0, 0);
  StarMenu___MeGiveLeafFocus(self, self->selected, 0, 0);
}
DETIP_NATIVE(sub_8263B250, StarMenu___MeTotalRefresh);

// StarMenu::OnSetFocus(this, from): for the avatar or journal ring whose player may focus it, or the front end menu,
// the selected leaf's button takes the focus when it is enabled. Returns 0.
uint32_t StarMenu__OnSetFocus(uiStarMenu_s* self, [[maybe_unused]] uint32_t from) {
  const int32_t type = self->type;
  bool focus = false;
  if ((type == kStarMenuAvatar || type == kStarMenuJournal) && support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanFocus, player::playerInstGetCurrentPlayer()) != 0) {
    focus = true;
  } else if (self->type == kStarMenuFrontend) {
    focus = true;
  }
  if (focus && uiXuiControlIsEnabled(LeafButton(self, self->selected)) != 0) {
    uiXuiElementSetFocus(LeafButton(self, self->selected), self->scene.scene.user);
  }
  return 0;
}
DETIP_NATIVE(sub_8263B628, StarMenu__OnSetFocus);

// StarMenu::_MeCanHandleButton(this, source, key, player): while the menu is opening or open (states 1 and 2), any key
// but A on the selection button; otherwise only in state 0 of an active (or input taking) scene, for the scene's user
// (or any user when the scene is for anyone).
uint32_t StarMenu___MeCanHandleButton(uiStarMenu_s* self, uiXuiHandle source, uint32_t key, uint32_t player) {
  const uiXuiScene_s* scene = SceneOf(self);
  const int32_t state = scene->state;
  if (state > 0 && state <= 2) {
    return (source == self->btnSelection && key != 22528) ? 1u : 0u;
  }
  if (scene->active == 0 && scene->wantsInput == 0) {
    return 0;
  }
  if (state != 0) {
    return 0;
  }
  const uint32_t user = scene->user;
  if (user == 255) {
    return 1;
  }
  return player == user ? 1u : 0u;
}
DETIP_NATIVE(sub_8263B798, StarMenu___MeCanHandleButton);

// StarMenu::LeafFactor(this, leaf, value): a value scaled by its leaf's factor (7, 0, 1, 6, 2, 5, 4 and 3 for leaves 0
// to 7). Past leaf 7 the original jumps through the table into whatever follows it; natively the value.
float StarMenu__LeafFactor([[maybe_unused]] uiStarMenu_s* self, uint32_t leaf, float value) {
  switch (leaf) {
    case 0:
      return value * 7.0f;  // 0x82161188
    case 1:
      return 0.0f;
    case 2:
      return value;
    case 3:
      return value * 6.0f;  // 0x821319B0
    case 4:
      return value * 2.0f;  // 0x820E6F80
    case 5:
      return value * 5.0f;  // 0x820E6E90
    case 6:
      return value * 4.0f;  // 0x8216118C
    case 7:
      return value * 3.0f;  // 0x8212B3DC
    default:
      return value;
  }
}
DETIP_NATIVE(sub_8263BBA8, StarMenu__LeafFactor);

// StarMenu::_MeGiveLeafFocus(this, leaf, playSfx, force): unless forced, only when the scene can take the focus (or no
// leaf is selected); the leaf becomes the selected one, its button (when enabled, or forced) takes the focus at full
// opacity with its leaf, else the dummy control does; the A ability follows, the selection pointer turns to the leaf,
// the short down cue plays when asked, and the journal ring's page keeps the leaf.
void StarMenu___MeGiveLeafFocus(uiStarMenu_s* self, uint32_t leaf, uint32_t playSfx, uint32_t force) {
  uiXuiScene_s* scene = SceneOf(self);
  if (force == 0 && XuiFocusManager__CanGetFocus(scene->system->focusManager, scene->id) == 0 && self->selected != kNoLeaf) {
    return;
  }
  self->selected = leaf;
  const uiXuiHandle control = LeafButton(self, leaf);
  uint32_t enabled = 1;
  if (force == 0) {
    enabled = static_cast<uint32_t>(uiXuiControlIsEnabled(control));
  }
  uiXuiSceneInterruptTransitions(scene->handle);
  const uint32_t user = scene->user;
  if (enabled != 0) {
    uiXuiElementSetFocus(control, user);
    uiXuiElementSetOpacity(control, 1.0f);
    uiXuiElementSetOpacity(self->selected < kStarMenuLeaves ? self->leaves[self->selected] : 0, 1.0f);
  } else {
    uiXuiElementSetFocus(self->dummyControl, user);
  }
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityA, enabled);
  if (enabled == 0) {
    self->hadSelection = 0;
  }
  StarMenu___MePointSelectionLeafAtSelectedLeaf(self);
  if (playSfx != 0) {
    PlayCue(self, kCueShortDown);
  }
  if (self->type == kStarMenuJournal) {
    self->journalPage->index1 = static_cast<int32_t>(self->selected);
  }
}
DETIP_NATIVE(sub_8263BE08, StarMenu___MeGiveLeafFocus);

// StarMenu::_MeOnStateChange(this, newState, oldState): the scene's own handling, except on a change to state 0 of a
// journal ring whose page is not enabled.
void StarMenu___MeOnStateChange(uiStarMenu_s* self, uint32_t newState, [[maybe_unused]] uint32_t oldState) {
  if (self->journalPage != nullptr && newState == 0 && self->journalEnabled == 0) {
    return;
  }
  XuiClass_Scene_Pinata___MeOnStateChange(PinataOf(self), newState);
}
DETIP_NATIVE(sub_8263BF68, StarMenu___MeOnStateChange);

// uiXuiIngameStarMenuRegisterClasses(): the StarMenu scene class and its StarMenuDummyControl registered.
void uiXuiIngameStarMenuRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"StarMenu", u"XuiScene", StarMenu__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_starMenuClass},
      {u"StarMenuDummyControl", u"XuiScene", StarMenuDummyControl__CreateInstance, StarMenuDummyControl__DestroyInstance, &g_dummyControlClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_8263BF98, uiXuiIngameStarMenuRegisterClasses);

// _uiXuiIngameStarMenuOpen(objInst, target): the cursor's tool tasks stopped (1, 1), then the star menu scene opened
// for the signed in user on the object with the target in its block (the cursor's item menu told when it goes).
// Returns what OpenScene returns.
uint32_t _uiXuiIngameStarMenuOpen(obj::objInst_s* objInst, avatarInst_s* target) {
  const uint32_t user = uiSystemInstGetUserIndex();
  support::supportPinataMsg_Send_CursorToolStopTasks(1, 1);
  uiStarMenuInit_s params{};
  params.data = target;
  params.talking = 1;
  params.type = kStarMenuAvatar;
  return uiXuiSystemOpenScene(uiSystemInstGetXuiSystem(), kStarMenuScene, &params, user, objInst, 0, kNone, 0, 0, 0, 0);
}
DETIP_NATIVE(sub_8263C0C0, _uiXuiIngameStarMenuOpen);

// StarMenu::NotifyCrateMessageFinished(this, result): the target's command given back, then result 0 shows the menu
// again (its table's show) and result 3 closes it.
void StarMenu__NotifyCrateMessageFinished(uiStarMenu_s* self, uint32_t result) {
  avatarInst_s* target = self->target;
  if (target != nullptr) {
    support::supportPinataMsg_Send_AbilityModify(target, kAbilityCommand, 1);
  }
  if (result == 0) {
    self->scene.scene.vtable->show(SceneOf(self));
  } else if (static_cast<int32_t>(result) == 3) {
    XuiClass_Scene__Close(SceneOf(self));
  }
}
DETIP_NATIVE(sub_8263C140, StarMenu__NotifyCrateMessageFinished);

// uiXuiIngameStarmenuHandleCrateMessageCompleted(menu): the menu's target (a crate) sends its message.
void uiXuiIngameStarmenuHandleCrateMessageCompleted(void* menu) {
  avatarInst_s* crate = static_cast<uiStarMenu_s*>(menu)->target;
  if (crate == nullptr) {
    return;
  }
  entity::entityAvatarPinataCrateNetSyncSendMessage(crate);
}
DETIP_NATIVE(sub_8263C390, uiXuiIngameStarmenuHandleCrateMessageCompleted);

// StarMenu::LiveCheckTarget(target): in an active multiplayer live session, whether the target can enter a competition;
// else 0.
uint32_t StarMenu__LiveCheckTarget(avatarInst_s* target) {
  if (live::liveSessionInstIsActive(0) == 0) {
    return 0;
  }
  if (live::liveSessionInstIsMultiplayerGame(0) == 0) {
    return 0;
  }
  return support::meCanEnterCompetition(target);
}
DETIP_NATIVE(sub_8263C3A8, StarMenu__LiveCheckTarget);

// XuiControlGetText(handle): the control's outer asked for its source text. Returns the text.
const char16_t* XuiControlGetText_8263C408(uiXuiHandle handle) {
  uiXuiMessage_s msg;
  uiXuiSourceTextData_s data;
  XuiMessageGetSourceText_8263C460(&msg, &data, 0, 0, 0);
  uiXuiSendMessage(uiXuiGetOuter(handle), &msg);
  return static_cast<const char16_t*>(data.text.get());
}
DETIP_NATIVE(sub_8263C408, XuiControlGetText_8263C408);

// XuiMessageGetSourceText(msg, data, item, dataIndex, itemData): msg made an XM_GET_SOURCE_TEXT (2015) with its 40 byte
// data cleared, the item fields 0 and the selection value -1 (the arguments are constants in every caller).
void XuiMessageGetSourceText_8263C460(uiXuiMessage_s* msg, uiXuiSourceTextData_s* data, [[maybe_unused]] uint32_t item, [[maybe_unused]] uint32_t dataIndex, [[maybe_unused]] uint32_t itemData) {
  uiXuiMessageInit(msg, kXmGetSourceText);
  uiXuiMessageExtra(msg, data, static_cast<uint32_t>(sizeof(uiXuiSourceTextData_s)));
  data->item = 0;
  data->index = 0;
  data->isItemData = 0;
  // The word after the text: the list's selection value, -1 (0x820F5ABC).
  const float noValue = -1.0f;
  std::memcpy(data->unknown_10, &noValue, sizeof(noValue));
}
DETIP_NATIVE(sub_8263C460, XuiMessageGetSourceText_8263C460);

// XuiControlSetImageObject(handle): the control's outer sent an empty XM_SET_SOURCE_IMAGE. Returns what XuiSendMessage
// returns.
int32_t XuiControlSetImageObject_8263C4C0(uiXuiHandle handle) {
  uiXuiMessage_s msg;
  uiXuiSourceImage_s data;
  XuiMessageSetSourceImage_8263C520(&msg, &data);
  return uiXuiSendMessage(uiXuiGetOuter(handle), &msg);
}
DETIP_NATIVE(sub_8263C4C0, XuiControlSetImageObject_8263C4C0);

// XuiMessageSetSourceImage(msg, data): msg made an XM_SET_SOURCE_IMAGE (2018) with its 28 byte data cleared.
void XuiMessageSetSourceImage_8263C520(uiXuiMessage_s* msg, uiXuiSourceImage_s* data) {
  uiXuiMessageInit(msg, kXmSetSourceImage);
  uiXuiMessageExtra(msg, data, static_cast<uint32_t>(sizeof(uiXuiSourceImage_s)));
  data->unknown_00 = 0;
  data->index = 0;
  data->unknown_08 = 0;
  data->path = nullptr;
  data->brush = 0;
  data->unknown_18 = 0;
}
DETIP_NATIVE(sub_8263C520, XuiMessageSetSourceImage_8263C520);

// j_StarMenu::NotifyCrateCashFinished: the thunk the cash pip calls back, every argument passed on.
void j_StarMenu__NotifyCrateCashFinished(void* self, uint32_t result, uint32_t amount) {
  StarMenu__NotifyCrateCashFinished(static_cast<uiStarMenu_s*>(self), result, static_cast<int32_t>(amount));
}
DETIP_NATIVE(sub_8263C138, j_StarMenu__NotifyCrateCashFinished);

namespace {

// The A press's "new" mark: the item's seen stat (item + statBase) set, and unless the story acts on an item of the
// guide's list, the button's new and hint backgrounds hidden.
void MeMarkItemSeen(const uiStarMenuPress_s& press, uint32_t statBase) {
  support::supportPinataMsg_Send_SetClearPlayerStat(static_cast<uint32_t>(press.item) + statBase, 1);
  const uiSystemPinataState_s* state = uiSystemPinataGetState();
  if (state->guideFlag != 0 && support::supportPinataScriptCanStoryAct() != 0 && state->guideFlag != 0) {
    const int32_t* end = reinterpret_cast<const int32_t*>(state->guideClouds.top.get());
    for (const int32_t* at = reinterpret_cast<const int32_t*>(state->guideClouds.base.get()); at < end; ++at) {
      if (*at == press.item) {
        return;
      }
    }
  }
  ShowBackgrounds(ControlVisual(&press.button->impl.handle), 0, 0);
}

// Items 3, 4, 54 and 55 (the tools): message 302 with the button's tool at any level sent to the drawn scene's first
// cursor. Whether the cursor took it.
bool MeHotSwapTool(const uiStarMenuPress_s& press) {
  const uint32_t tool = press.button->unknown_250;
  app::appScene_s* scene = SlotScene();
  uiStarMenuQueryMsg_s msg{};
  obj::objMsgInit(&msg.head, kMsgCursorHotSwapTool);
  msg.value = tool;
  msg.handled = 0;
  msg.answer = kAnyLevel;
  cursor::cursorInst_s* cursor = SceneCursor(scene);
  if (cursor == nullptr) {
    return false;
  }
  obj::objInst_s* object = &cursor->base.objInstance;
  object->func->message(object, &msg.head);
  return msg.handled != 0;
}

// Items 5 to 8 and 51 to 53: the button's level of a tool hot swapped to the drawn scene's cursor. Whether the cursor
// took it.
bool MeHotSwapLevel(const uiStarMenuPress_s& press, uint32_t tool) {
  const uint32_t level = press.button->unknown_250;
  return support::supportPinataMsg_Send_CursorHotSwapToolLevel(SlotScene(), tool, level) != 0;
}

// Item 5 (packets): in the tool ring of a player with a special packet the packet ring opens, otherwise the packet
// level hot swaps. Whether the menu closes.
bool MePacketItem(const uiStarMenuPress_s& press) {
  if (press.self->type == kStarMenuAvatar && OpensPackets(player::playerInstGetCurrentPlayer())) {
    OpenNestedMenu(press.self, kStarMenuPacket, nullptr, uiSystemInstGetUserIndex());
    return false;
  }
  return MeHotSwapLevel(press, kToolPacket);
}

// Native only: a mod's packet, the packet tool of its base hot swapped as its own; or the packet ring's next page. Whether
// the menu closes.
bool MeModPacketItem(const uiStarMenuPress_s& press) {
  if (press.item == kItemMorePackets) {
    ++press.self->interfaceSelection;
    StarMenu___MeRefreshOrBuildMenu(press.self, nullptr, 0, 1);
    return false;
  }
  const modding::packets::Packet* const packet = PacketOfItem(press.item);
  if (packet == nullptr) {
    return false;
  }
  const modding::packets::ChoiceScope choice(*packet);
  return MeHotSwapLevel(press, kToolPacket);
}

// Items 51 to 53 (the bags) and native only the added bags: the bag hot swapped, or the seed bag's leaf of the tool ring
// opening the ring of bags. Whether the menu closes.
bool MeBagItem(const uiStarMenuPress_s& press) {
  if (OpensBags(press.self, press.item)) {
    OpenNestedMenu(press.self, kStarMenuBags, nullptr, uiSystemInstGetUserIndex());
    return false;
  }
  return MeHotSwapLevel(press, kToolBag);
}

// Item 9 (the mating room): the home's mating controller's two animals shown on the mate remote camera, the first time
// when the first animal's mate stat is not 1 yet. Closes.
bool MeShowMating(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  obj::gameIdComplete_s id{};
  if (entity::entityAvatarPinataHomeGetMatingSceneControllerId(self->target, &id) == 0) {
    return true;
  }
  const scene::sceneControlObjInst_s* controller = support::supportPinataSceneGetMateControllerForUser(&id);
  if (controller == nullptr) {
    return true;
  }
  const support::supportPinataStage_s* const stage = reinterpret_cast<const entity::scenecontrol::entitySceneControlPinataMateInst_s*>(controller)->stage;
  avatarInst_s* first = stage->sides[0].actor;
  avatarInst_s* second = stage->sides[1].actor;
  if (first == nullptr || second == nullptr) {
    return true;
  }
  const uint32_t mated = support::supportPinataMsg_Send_QueryAutoPlayerStat(5, first->_pinata.tag, player::playerInstGetCurrentPlayer());
  const uint32_t firstTime = mated != 1 ? 1u : 0u;
  avatarInst_s* target = self->target;
  void* alls = uiGameGetIngameAllsObj();
  uiGameShowMateRemoteCamera(alls, first, second, 1, firstTime, 0, 0, 1, target, 0, 0);
  return true;
}

// Item 10 (inside the home): scene 116 opened on the target. Closes, or does nothing without a xui system.
bool MeOpenHomeInside(const uiStarMenuPress_s& press) {
  avatarInst_s* target = press.self->target;
  uiXuiSystem_s* system = uiSystemInstGetXuiSystem();
  if (system == nullptr) {
    return false;
  }
  uiStarMenuHomeInit_s data{};
  data.target = target;
  data.a = 1;
  data.b = 0;
  const uint32_t user = uiSystemInstGetUserIndex();
  void* alls = uiGameGetIngameAllsObj();
  uiXuiSystemOpenScene(system, 116, &data, user, alls, 0, kNone, 0, 0, 0, 0);
  return true;
}

// Item 20: in the main garden the garden's challenges show their map, in a sub garden service 8 opens.
bool MeShowChallenges(const uiStarMenuPress_s& press) {
  const app::appScene_s* scene = press.self->scene.scene.system->scene;
  if (support::supportSceneIsThisTheMainGardenScene(scene) != 0) {
    void* challenges = garden::gardenMainGetGarden()->challenges;
    if (challenges != nullptr) {
      entity::scenecontrol::entitySceneControlPinataChallengesShowMap(static_cast<entity::scenecontrol::entitySceneControlPinataChallengesRuntime_s*>(challenges), press.self);
    }
  } else if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
    StarMenu___MeOpenService(press.self, 8);
  }
  return false;
}

// Item 25 (save): the serialise manager started unless it is saving already (+0 to 1, the pad rumble paused when it was
// idle; +4 0, +8 1, +12 1, +148 0); the front end menu tells its controller. Closes.
bool MeStartSave(const uiStarMenuPress_s& press) {
  if (*serialise::serialiseManagerWord(12) == 0) {
    int32_t* running = serialise::serialiseManagerWord(0);
    if (*running != 1) {
      if (*running == 0) {
        *pad::padHardwareGetRumblePaused() = 1;
      }
      *running = 1;
    }
    *serialise::serialiseManagerWord(4) = 0;
    *serialise::serialiseManagerWord(8) = 1;
    *serialise::serialiseManagerWord(12) = 1;
    *serialise::serialiseManagerWord(148) = 0;
  }
  if (press.self->type == kStarMenuFrontend) {
    NotifyFrontendClosed(press.self);
  }
  return true;
}

// Item 28: an animal or helper the drawn scene's cursor targets goes under its control (marker mode 5, the tool put
// away, cursor mode 4). Closes when it did.
bool MeTakeControl([[maybe_unused]] const uiStarMenuPress_s& press) {
  // Retail quirk: without a cursor the original reads through guest address 0 (+224); natively that stops here.
  cursor::cursorInst_s* cursor = SceneCursor(SlotScene());
  if (cursor == nullptr) {
    return false;
  }
  cursor::cursorMarker_s* marker = cursor->marker;
  const avatarInst_s* target = CursorTarget(cursor::cursorMarkerGetCursor(marker));
  if (target == nullptr) {
    return false;
  }
  const uint32_t kind = target->_pinata.tagClass;
  if (kind != kKindAnimal && kind != kKindHelper) {
    return false;
  }
  cursor::cursorMarkerSetMarkerMode(marker, 5, 8);
  if (cursor->tool != nullptr) {
    cursor::cursorToolKill(&cursor->tool, 0);
  }
  cursor::cursor_meSetCursorMode(cursor, 4, 0);
  return true;
}

// Item 30 (compete): unless the house view takes the press, a live multiplayer game opens the competition ring for the
// target (when LiveCheckTarget allows, else the menu closes); offline the competition is set up and the menu closes.
bool MeCompete(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  if (uiGameViewHouseInterior(6, self->scene.scene.user) != 0) {
    return false;
  }
  const uint32_t user = uiSystemInstGetUserIndex();
  if (live::liveSessionInstIsMultiplayerGame(0) == 0) {
    support::supportPinataCompetitionSetup(1, 0, user, self->target, kNone, 1);
    return true;
  }
  if (StarMenu__LiveCheckTarget(self->target) == 0) {
    return true;
  }
  OpenNestedMenu(self, kStarMenuCompetition, self->target, user);
  return false;
}

// Item 31 (the mate mini game): the menu closes, then an animal the drawn scene's cursor targets starts it.
bool MeMateMiniGame(const uiStarMenuPress_s& press) {
  XuiClass_Scene__Close(SceneOf(press.self));
  cursor::cursorInst_s* cursor = SceneCursor(SlotScene());
  // Retail quirk: without a cursor the original reads its target through guest address 220; natively none.
  avatarInst_s* target = cursor != nullptr ? CursorTarget(cursor) : nullptr;
  if (target == nullptr || target->_pinata.tagClass != kKindAnimal) {
    return false;
  }
  garden::gardenMain_s* garden = cursor->base.scene->game->garden;
  garden::gardenMateLaunchMateMiniGame(garden, &target->objectInstance._id.complete);
  return false;
}

// Item 32 (mate): for an animal the drawn scene's cursor targets, the house mating asked for (active, no callback).
bool MeRequestMate([[maybe_unused]] const uiStarMenuPress_s& press) {
  cursor::cursorInst_s* cursor = SceneCursor(SlotScene());
  const avatarInst_s* target = cursor != nullptr ? CursorTarget(cursor) : nullptr;
  if (target == nullptr || target->_pinata.tagClass != kKindAnimal) {
    return false;
  }
  support::supportPinataHouseMating_s* mating = support::supportPinataHouseGetMating();
  mating->active = 1;
  mating->callback = nullptr;
  mating->callbackArg = nullptr;
  return false;
}

// Item 33 for a target that is not an animal: its stats' first animation shown in a pip, the menu closed when it is.
bool MeShowStatsPip(const uiStarMenuPress_s& press, avatarInst_s* target) {
  const int32_t tag = target->_pinata.tag;
  stats::statsManagerUnit_s* unit = stats::meLoadStats(tag);
  uint8_t aid[asset::kAidSize];
  if (stats::statsActorMovementGetAnimAid0(unit != nullptr ? unit->common.get() : nullptr, aid) != 0) {
    uiGameShowPipEx(press.self->scene.scene.owner.get(), static_cast<uint32_t>(tag), 1, 0, aid, nullptr, nullptr, nullptr, 0, 0, 0, kNone, 0);
    XuiClass_Scene__Close(SceneOf(press.self));
  }
  // Retail quirk: the stats' use is let go even when meLoadStats found none (guest address 8); natively only with one.
  if (unit != nullptr) {
    unit->refCount -= 1;
  }
  return false;
}

// Item 33 (first sighting): an animal's first sighting cutscene played on the cutscene remote camera with its cue, then
// the menu closes; any other target goes to MeShowStatsPip.
bool MeFirstSighting(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  avatarInst_s* target = self->target;
  if (target == nullptr) {
    return false;
  }
  if (target->_pinata.tagClass != kKindAnimal) {
    return MeShowStatsPip(press, target);
  }
  char cue[128];
  char found[128];
  std::memcpy(cue, support::supportPinataTagGetFirstSightingAudioCue(found, target->_pinata.tag), sizeof(cue));
  uint8_t cutscene[128];
  if (uiGameGetFirstSightingCutscene(self->target->_pinata.tag, cutscene) == 0) {
    return false;
  }
  void* objInst = self->scene.scene.owner.get();
  const int32_t tag = self->target->_pinata.tag;
  app::appScene_s* scene = self->scene.scene.system->scene;
  const char16_t* name = pinataobj::pinataobjGetLocName(tag);
  uiGameShowCutsceneRemoteCamera(scene, objInst, cutscene, cue, 1.0f, 1, nullptr, nullptr, 1, 1, name, 1, tag, 1);
  return true;
}

// Item 34 (rename): the target's rename started; while it runs the command is held back.
bool MeRename(const uiStarMenuPress_s& press) {
  avatarInst_s* target = press.self->target;
  if (target == nullptr || uiGameAvatarRenameStart(target) == 0) {
    return false;
  }
  press.self->commandHeld = 1;
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(press.self), kAbilityCommand, 0);
  return false;
}

// The animal strategy of an actor target.
entity::entityStrategyPinataAnimalInst_s* StrategyOf(avatarInst_s* target) {
  return reinterpret_cast<entity::entityStrategyPinataAnimalInst_s*>(actor::ActorOf(target)->strategy.get());
}

// Item 36 (the special ability): a target of tag 97 has its strategy try selector 1106. Closes either way.
bool MeSpecialAbility(const uiStarMenuPress_s& press) {
  avatarInst_s* target = press.self->target;
  const int32_t tag = target->_pinata.tag;
  entity::entityStrategyPinataAnimalInst_s* strategy = StrategyOf(target);
  if (tag == kTagAbility) {
    entity::entityStrategyPinataSelectorTryToDo(strategy, 1106, &strategy->_selector);
  }
  return true;
}

// Item 37 (leave the garden): unless a controller drives it, the target's strategy tries selector 1089. Closes either
// way.
bool MeLeaveGarden(const uiStarMenuPress_s& press) {
  entity::entityStrategyPinataAnimalInst_s* strategy = StrategyOf(press.self->target);
  if (strategy->_controller == nullptr) {
    entity::entityStrategyPinataSelectorTryToDo(strategy, 1089, &strategy->_selector);
  }
  return true;
}

// Item 41 (sack the helper): A and B taken away, stats 9052 and 9160 cleared and the sack's line (383, 79) sent.
bool MeSackHelper(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  if (self->target == nullptr) {
    return false;
  }
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityA, 0);
  XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityB, 0);
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatCrateSent, 0);
  support::supportPinataMsg_Send_SetClearPlayerStat(kStatCrateSentToHost, 0);
  self->sackEvent = static_cast<int32_t>(game::gameEventSendCharacterFromTable(383, 79, nullptr, self->target, nullptr, 1));
  return false;
}

// NotifyCrateMessageFinished as the line's callback.
void CrateMessageFinished(void* context, uint32_t result) {
  StarMenu__NotifyCrateMessageFinished(static_cast<uiStarMenu_s*>(context), result);
}

// Item 44 (edit the crate's message): the crate's command held back, its message the text argument of the line (1, 42)
// that calls NotifyCrateMessageFinished back; the pause scene marked and the menu hidden.
bool MeEditCrateMessage(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  avatarInst_s* crate = self->target;
  if (crate == nullptr) {
    return false;
  }
  support::supportPinataMsg_Send_AbilityModify(crate, kAbilityCommand, 0);
  const char16_t* message = entity::CrateOf(self->target)->message;
  uiLocTextArgList_s* args = uiLocTextArgListInit();
  uiLocTextArgListAddTextArg(args, message, entity::kCrateMessageLength);
  game::gameEventSendCharacterFromTableEx(1, 42, kNone, 0, self->target, 0, CrateMessageFinished, self, args, 0, 0, 0, 1, kNone, 0, kNone);
  uiLocTextArgListRelease(args);
  MarkPauseScene(self);
  self->scene.scene.vtable->hide(SceneOf(self));
  return false;
}

// Item 46 (the crate's cash): the cash to show (its cash for a live client, else its lowest level) and the difference to
// give kept in the helper's globals, the pip (1831, 46) that calls NotifyCrateCashFinished back shown, the pause scene
// marked and the menu hidden.
bool MeSetCrateCash(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  avatarInst_s* crate = self->target;
  if (crate == nullptr) {
    return false;
  }
  const entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
  const uint32_t shown = live::liveSessionInstIsClient(0) == 0 ? part->readOnlyCashLevel : part->cash;
  const uint32_t cash = part->cash;
  support::supportPinataHelperGiveMoneyPending() = shown;
  support::supportPinataHelperGiveMoneyAmount() = static_cast<int32_t>(cash - shown);
  self->cashPip = static_cast<int32_t>(game::gameEventSendCharacterFromTablePipCallback(1831, 46, 0, crate, 0, j_StarMenu__NotifyCrateCashFinished, self, kNone));
  MarkPauseScene(self);
  self->scene.scene.vtable->hide(SceneOf(self));
  return false;
}

// Item 56: the line of the target's owner (its stats' line, when set) sent as game event 383. Closes when sent.
bool MeSendOwnerLine(const uiStarMenuPress_s& press) {
  avatarInst_s* target = press.self->target;
  if (target == nullptr) {
    return false;
  }
  const stats::statsCommon_s* owner = nullptr;
  const pinatajuice::pinatajuiceInst_s* juice = pinatajuice::JuiceOf(target);
  if (juice != nullptr && juice->statsUnit != nullptr) {
    owner = juice->statsUnit->common;
  }
  // Retail quirk: without stats the original reads the line's id at guest address 2624; natively there is none.
  const uint8_t* line = owner != nullptr ? stats::statsGetOwnerLineAid(owner) : nullptr;
  uint64_t id = 0;
  if (line != nullptr) {
    std::memcpy(&id, line, sizeof(id));
  }
  if (id == 0) {
    return false;
  }
  uiStarMenuCharacterParams_s params{};
  params.b = 1;
  params.a = 1;
  game::gameEventSendCharacter(383, line, press.self->target, reinterpret_cast<game::gameEventCharacterParams_s*>(&params), 0, 0, 0, -1, 0, -1, 0);
  return true;
}

// Item 64 (the journal): unless it is opening already, the journal state takes the menu's id and the transition to the
// journal starts.
bool MeOpenJournal(const uiStarMenuPress_s& press) {
  app::appScene_s* scene = press.self->scene.scene.system->scene;
  uiSystemPinataState_s* state = uiSystemPinataGetState();
  if (state->journalState != 0) {
    return false;
  }
  state->journalPage = press.self->scene.scene.id;
  state->journalState = 1;
  state->journalTarget.tag = 0;
  meStartToJournalTransition(scene);
  return false;
}

// The journal ring's items 65 to 126: a journal page or menu opened, most with the page turn played.
bool MeJournalItem(const uiStarMenuPress_s& press) {
  const uint32_t item = static_cast<uint32_t>(press.item);
  switch (item) {
    case 65: case 66: case 68: case 69: case 70: case 71: case 77: case 115: case 122:
      support::supportPinataMsg_Send_JournalOpenMenu(item - 64);
      break;
    case 74:
      SendJournalPage(6);
      break;
    case 75:
      SendJournalPage(7);
      break;
    case 76:
      support::supportPinataMsg_Send_JournalOpenPlayerLog(0);
      break;
    case 113:
      support::supportPinataMsg_Send_JournalOpenPlayerStatus();
      break;
    case 116:
      support::supportPinataMsg_Send_OpenLeaderboardList();
      break;
    case 117:
      support::supportPinataMsg_Send_JournalOpenAwards(1, 0, 0);
      break;
    case 119:
      support::supportPinataMsg_Send_JournalOpenAwards(2, 0, 0);
      break;
    case 120:
      support::supportPinataMsg_Send_JournalOpenAwards(3, 0, 0);
      break;
    case 121:
      support::supportPinataMsg_Send_JournalOpenComputerRecords(0);
      break;
    case 123: case 124:
      support::supportPinataMsg_Send_JournalOpenPage17(item - 64, 0);
      break;
    case 125:
      SendJournalPage(10);
      break;
    case 126:
      support::supportPinataMsg_Send_JournalOpenResidentsList(0);
      break;
    default:
      // 67, 72, 78 and 81 to 111: a contents page, without the page turn. 73, 79, 80, 112, 114 and 118 do nothing.
      if (item == 67 || item == 72 || item == 78 || (item >= 81 && item <= 111)) {
        support::supportPinataMsg_Send_JournalOpenContents(item - 64, 0);
      }
      return false;
  }
  PlayJournalTransition(press.self);
  return false;
}

// The item of a pressed leaf run. Whether the menu closes.
bool MeRunItem(const uiStarMenuPress_s& press) {
  uiStarMenu_s* self = press.self;
  avatarInst_s* target = self->target;
  switch (press.item) {
    case 3: case 4: case 54: case 55:
      return MeHotSwapTool(press);
    case 5:
      return MePacketItem(press);
    case 6: case 7: case 8:
      return MeHotSwapLevel(press, kToolPacket);
    case 9:
      return MeShowMating(press);
    case 10:
      return MeOpenHomeInside(press);
    case 11:
      OpenNestedMenu(self, kStarMenuVillage, nullptr, uiSystemInstGetUserIndex());
      return false;
    case 12: case 13: case 15: case 16: case 17: case 18: case 19: {
      // The services: items 12 to 19 open services 0, 1, (14 none), 3, 4, 5, 6 and 7.
      constexpr uint32_t kServiceOf[] = {0, 1, 0, 3, 4, 5, 6, 7};
      StarMenu___MeOpenService(self, kServiceOf[press.item - 12]);
      return false;
    }
    case 20:
      return MeShowChallenges(press);
    case 24:
      XuiClass_Scene__NavigateToScene(SceneOf(self), CreateScene(self, self->scene.scene.system, 137, uiSystemInstGetUserIndex(), nullptr, 0, 0));
      return false;
    case 25:
      return MeStartSave(press);
    case 27: {
      const uint32_t scene = CreateScene(self, self->scene.scene.system, 27, self->scene.scene.user, nullptr, 0, 0);
      MarkPauseScene(self);
      XuiClass_Scene__NavigateToScene(SceneOf(self), scene);
      return false;
    }
    case 28:
      return MeTakeControl(press);
    case 29:
      return cursor::cursorInstDonHeadCam(SceneCursor(SlotScene())) != 0;
    case 30:
      return MeCompete(press);
    case 31:
      return MeMateMiniGame(press);
    case 32:
      return MeRequestMate(press);
    case 33:
      return MeFirstSighting(press);
    case 34:
      return MeRename(press);
    case 36:
      return MeSpecialAbility(press);
    case 37:
      return MeLeaveGarden(press);
    case 38:
      // Create a competition.
      if (target == nullptr) {
        return true;
      }
      support::supportPinataCompetitionSetup(1, 0, press.player, target, self->scene.scene.id, 0);
      return false;
    case 39: case 40:
      // Join one (40 with the second flag).
      support::supportPinataCompetitionSetup(0, press.item == 40 ? 1u : 0u, press.player, target, self->scene.scene.id, 0);
      return false;
    case 41:
      return MeSackHelper(press);
    case 42:
      if (target != nullptr) {
        self->giveMoney = static_cast<int32_t>(support::supportPinataHelperGiveMoneyStart(target, 0));
      }
      return false;
    case 43:
      // Read the crate's message: scene 84.
      if (target != nullptr) {
        uiXuiSystemOpenScene(uiSystemInstGetXuiSystem(), 84, nullptr, uiSystemInstGetUserIndex(), self->scene.scene.owner.get(), 0, kNone, 0, 0, 0, 0);
      }
      return false;
    case 44:
      return MeEditCrateMessage(press);
    case 45:
      if (target != nullptr) {
        entity::entityAvatarPinataCrateInstCreateMessage(target, self);
      }
      return false;
    case 46:
      return MeSetCrateCash(press);
    case 47:
      if (target != nullptr) {
        support::supportPinataCrateBeginSend(target, self, nullptr);
      }
      return false;
    case 48: {
      // Restart: the start of the game's scene script loaded (by its aid, as the original hands it on).
      uint8_t aid[asset::kAidSize];
      game::gameAssetRefGetAid("scenescriptforthestartofthegame", aid);
      app::appSceneLoad(reinterpret_cast<const char*>(aid), 30);
      return true;
    }
    case 50:
      return true;
    case 51: case 52: case 53: case kItemCandyBag: case kItemProduceBag:
      return MeBagItem(press);
    case 56:
      return MeSendOwnerLine(press);
    case 64:
      return MeOpenJournal(press);
    default:
      if (press.item >= 65 && press.item <= 126) {
        return MeJournalItem(press);
      }
      return press.item >= kItemMorePackets && MeModPacketItem(press);
  }
}

// The PC Settings leaf of the pause ring (MeLayOutPauseRing, below), stage 1's (game_ui/pause_entry.cpp): its item,
// a number no item of the game's has, so the game's own runs pass it by; its name and line; and the ring it was pressed
// on while the PC settings are open (null once that ring is gone). The Checkpoints leaf of the front end's Garden
// Select ring (MeLayOutGardenSelectRing) has the next such number, and then the pause ring's Quit to Desktop leaf.
constexpr uint32_t kItemPcSettings = 1000;
constexpr uint32_t kItemCheckpoints = 1001;
constexpr uint32_t kItemQuitToDesktop = 1002;
constexpr const char16_t* kPcSettingsName = u"PC Settings";
constexpr const char16_t* kPcSettingsAbout = u"Display, sound, controls and keys.";
uiStarMenu_s* g_pcSettingsRing = nullptr;
// PC Settings pressed: the screen opens over the ring, which is hidden but stays open under it so the game stays paused
// (as the game opened its own option pages from the ring, navigating to scene 88 or 89); when the screen closes the ring
// closes as its own Back closes it, which ends the pause.
void MeOpenPcSettings(uiStarMenu_s* self) {
  g_pcSettingsRing = self;
  XuiElementSetShow(self->scene.scene.handle, 0);
  settings::settingsScreenOpen([] {
    if (uiStarMenu_s* ring = std::exchange(g_pcSettingsRing, nullptr)) {
      XuiClass_Scene__Close(SceneOf(ring));
    }
  });
}

// Quit to Desktop asks on the ring the game asks on before its own quit leaf goes to the title, whose Yes is the same item
// for both. Whichever leaf opened the ring says what Yes does.
constexpr int32_t kItemQuitMenu = 160;
constexpr int32_t kItemQuitYes = 161;
constexpr uint32_t kPauseConfirmQuit = 12;  // kFrontendMenuNames
bool g_quitsToDesktop = false;

// Whether the press was one of Quit to Desktop's: its leaf, which opens the ring, or that ring's Yes.
bool MeRunQuitToDesktop(uiStarMenu_s* self, int32_t item) {
  if (item == kItemQuitMenu || item == static_cast<int32_t>(kItemQuitToDesktop)) {
    g_quitsToDesktop = item != kItemQuitMenu;
  }
  if (!g_quitsToDesktop) {
    return false;
  }
  if (item == static_cast<int32_t>(kItemQuitToDesktop)) {
    StarMenu__TransToFrontendMenu(self, kPauseConfirmQuit);
    return true;
  }
  if (item == kItemQuitYes) {
    platform::LogInfo("star menu: Quit to Desktop, the program ends");
    platform::RequestQuit();
    return true;
  }
  return false;
}

// Action A on the selected leaf: a front end item (129 to 167) goes to _MeHandleFrontendAction; any other first clears its
// "new" mark (items 2 to 61 and 64 to 126) and runs, the menu closing when the item asks. Handled, unless no leaf is
// selected.
void MeRunSelectedLeaf(uiStarMenu_s* self, uiStarMenuMsg_s* msg, uint32_t player) {
  const uint32_t leaf = self->selected;
  if (leaf == kNoLeaf) {
    return;
  }
  uiXuiButton_s* button = ButtonObject(LeafButton(self, leaf));
  const int32_t item = static_cast<int32_t>(button->unknown_20C);
  if (MeRunQuitToDesktop(self, item)) {
    msg->handled = 1;
    return;
  }
  if (item > 128 && item < 168) {
    StarMenu___MeHandleFrontendAction(self, static_cast<uint32_t>(item));
    msg->handled = 1;
    return;
  }
  if (static_cast<uint32_t>(item) == kItemPcSettings) {
    MeOpenPcSettings(self);
    msg->handled = 1;
    return;
  }
  if (static_cast<uint32_t>(item) == kItemCheckpoints) {
    replay::replayCheckpointsOpen();
    msg->handled = 1;
    return;
  }
  const uiStarMenuPress_s press{self, button, item, player};
  if (item > 1 && item < 62) {
    MeMarkItemSeen(press, 4763);
  } else if (item > 63 && item < 127) {
    MeMarkItemSeen(press, 4762);
  }
  if (MeRunItem(press)) {
    XuiClass_Scene__Close(SceneOf(self));
  }
  msg->handled = 1;
}

// The action an action message carries: through its pointer, kActionNone without one.
uint32_t ActionOf(const uiStarMenuMsg_s* msg) {
  const auto* action = static_cast<const uint32_t*>(msg->arg.get());
  return action != nullptr ? *action : kActionNone;
}

// Message 295, an action released: only when idle, shown and released as pressed; while a shop or helper reply is
// pending nothing more happens and the scene's handler is skipped (true). A runs the selected leaf, B goes back in the
// journal (its page turn) or the front end, 82 closes the journal, 84 closes the menu, 117 goes back in the journal.
bool MeOnActionReleased(uiStarMenu_s* self, uiStarMenuMsg_s* msg) {
  if (self->scene.scene.state != 0) {
    return false;
  }
  if (uiXuiElementIsShown(self->scene.scene.handle) == 0) {
    return false;
  }
  const uint32_t player = msg->player;
  if (ActionOf(msg) != self->hadSelection) {
    return false;
  }
  if (self->shopPending != 0 || self->helperPending != 0) {
    // Retail quirk: the message goes no further, not even to the scene's own handler.
    return true;
  }
  self->hadSelection = 0;
  const int32_t type = self->type;
  switch (ActionOf(msg)) {
    case kActionA:
      MeRunSelectedLeaf(self, msg, player);
      break;
    case kActionB:
      if (type == kStarMenuJournal) {
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        PlayJournalTransition(self);
      } else if (type == kStarMenuFrontend && StarMenu___MeFrontendProcessBack(self, 0) != 0) {
        msg->handled = 1;
      }
      break;
    case kActionCloseJournal:
      if (type == kStarMenuJournal) {
        XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityCommand, 0);
        StarMenu___MePlayCloseSfx(self);
        uiSystemPinataCloseJournal(self->scene.scene.system->scene, 1, 0);
        msg->handled = 1;
      }
      break;
    case kActionClose:
      if (type == kStarMenuFrontend) {
        NotifyFrontendClosed(self);
      }
      XuiClass_Scene__Close(SceneOf(self));
      msg->handled = 1;
      break;
    case kActionJournalBackAlt:
      if (type == kStarMenuJournal) {
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        PlayJournalTransition(self);
      }
      break;
    default:
      break;
  }
  return false;
}

// The id of the scene stack's unit holding a scene, 29 when none does (and -1 for no scene, as the original's search
// never matches it).
int32_t SceneIdOf(const app::appScene_s* workspace) {
  if (workspace == nullptr) {
    return 29;
  }
  const app::appSceneWorkspace_s* stack = app::appSceneGetWorkspace();
  for (const app::appSceneUnit_s& unit : stack->scenes) {
    if (unit.scene.get() == workspace) {
      return unit.id;
    }
  }
  return 29;
}

// Message 672's verdict: whether the menu shows over the scene now on top. Hidden over scenes 3, 18 and 22; over a
// garden hidden while a scene 36 to 47 is up (the first unit of each id) or the xui system's scene list (handle list
// 33) has a first entry other than -1; over anything else hidden for scenes 36 to 47.
uint32_t MeShowOverScene(const uiStarMenu_s* self, const app::appScene_s* workspace) {
  const int32_t sceneId = SceneIdOf(workspace);
  if (workspace != nullptr && (sceneId == 3 || sceneId == 18 || sceneId == 22)) {
    return 0;
  }
  if (support::supportSceneIsThisAGardenScene(workspace) == 0) {
    return (sceneId <= 35 || sceneId >= 48) ? 1u : 0u;
  }
  const app::appSceneWorkspace_s* stack = app::appSceneGetWorkspace();
  for (int32_t id = 36; id < 48; ++id) {
    for (const app::appSceneUnit_s& unit : stack->scenes) {
      if (unit.id == id) {
        if (unit.scene != nullptr) {
          return 0;
        }
        break;
      }
    }
  }
  uint32_t first = kNone;
  const uiXuiHandleList_s* list = self->scene.scene.system->handleManager->lists[33];
  if (list != nullptr) {
    const ds::dsList_s* items = list->list;
    if (items != nullptr && items->listSize != 0) {
      first = reinterpret_cast<const uiXuiHandleNode_s*>(items->base.get())->handle;
    }
  }
  return first == kNone ? 1u : 0u;
}

// Message 672: unless it is the journal's ring, the menu shown or hidden over the new top scene; a menu that gave the
// focus to the shop takes it back, rebuilds and focuses its leaf when it shows again. The hint flag follows.
void MeOnSceneChanged(uiStarMenu_s* self, const uiStarMenuMsg_s* msg) {
  if (self->type == kStarMenuJournal) {
    return;
  }
  const uint32_t show = MeShowOverScene(self, static_cast<const app::appScene_s*>(msg->arg.get()));
  uiXuiScene_s* scene = SceneOf(self);
  if (self->shopAway != 0 && show != 0) {
    scene->takesFocus = 1;
    XuiFocusManager__GiveFocusTo(scene->system->focusManager, scene->id);
    scene->focusGiven = 1;
    self->shopAway = 0;
    StarMenu___MeRefreshOrBuildMenu(self, self->target, 0, 0);
    StarMenu___MeGiveLeafFocus(self, self->selected, 0, 0);
  }
  if (static_cast<uint32_t>(uiXuiElementIsShown(scene->handle)) != show) {
    XuiElementSetShow(scene->handle, show);
  }
  StarMenu___MeUpdateHintFlag(self);
}

// The garden of the top most garden scene, null without one.
garden::gardenMain_s* TopGarden() {
  const app::appScene_s* top = garden::gardenMainGetTopMostGardenScene();
  return top != nullptr ? top->game->garden.get() : nullptr;
}

// The first cursor of the top most garden's own scene, null when a link is missing.
cursor::cursorInst_s* TopGardenCursor() {
  // Retail quirk: without a top garden scene the original reads the garden's scene at guest address 0.
  const garden::gardenMain_s* garden = TopGarden();
  return garden != nullptr ? SceneCursor(garden->scene) : nullptr;
}

// Message 666, the shop's reply to a pending open: when it opens, the menu lets the focus go and waits, and the top
// garden's shop opens on its cursor. The reply is no longer pending either way.
void MeOnShopReply(uiStarMenu_s* self, const uiStarMenuWordMsg_s* msg) {
  if (self->shopPending == 0) {
    return;
  }
  if (msg->word != 0) {
    uiXuiScene_s* scene = SceneOf(self);
    XuiFocusManager___MeRemoveHandle(scene->system->focusManager, scene->id);
    scene->focusGiven = 0;
    self->shopAway = 1;
    cursor::cursorInst_s* cursor = TopGardenCursor();
    garden::gardenShopOpenShop(TopGarden(), cursor, static_cast<int32_t>(self->shopId), 0, scene->id, nullptr);
  }
  self->shopPending = 0;
}

// Message 306: the tool ring's spade (item 3, tool 2) and watering can (item 4, tool 1) buttons enabled or disabled as
// the message says, then the whole menu refreshed from the cursor.
void MeOnToolEnable(uiStarMenu_s* self, const uiStarMenuWordMsg_s* msg) {
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    uiXuiButton_s* button = ButtonObject(self->leafButtons[leaf]);
    const int32_t item = static_cast<int32_t>(button->unknown_20C);
    const bool matches = (item == 3 && msg->word == 2) || (item == 4 && msg->word == 1);
    if (matches) {
      entity::XuiControlSetEnable(button->impl.handle, msg->word2 == 0 ? 1u : 0u);
    }
  }
  StarMenu___MeTotalRefresh(self, 1);
}

}  // namespace

// StarMenu::GameMessageHandler(this, msg): the menu's own handling of a game message, then the pinata scene's. While a
// shop or helper reply is pending an action release stops here.
void StarMenu__GameMessageHandler(uiStarMenu_s* self, obj::objMsg_s* msg) {
  auto* message = reinterpret_cast<uiStarMenuMsg_s*>(msg);
  auto* words = reinterpret_cast<uiStarMenuWordMsg_s*>(msg);
  switch (msg->id) {
    case kMsgPanicWithoutFrontend:
      if (self->frontendController == nullptr) {
        StarMenu__PanicButton(self);
      }
      break;
    case kMsgPanicOnZero:
      if (*reinterpret_cast<const uint8_t*>(&words->word) == 0) {
        StarMenu__PanicButton(self);
      }
      break;
    case kMsgTargetInterface:
      if (message->arg.get() == self->target.get()) {
        StarMenu___MeUpdateInterfaceForAvatar(self, static_cast<avatarInst_s*>(message->arg2.get()), 0, self->interfaceParam, 1);
      }
      break;
    case kMsgTargetGone:
      if (message->arg.get() == self->target.get()) {
        self->target = nullptr;
        if ((app::appMainGuideGetInst()->activeBlades & kGuideKeyboardBlade) == 0 && self->cashPip == -1) {
          XuiClass_Scene__Close(SceneOf(self));
        }
      }
      break;
    case kMsgStorageChanged:
      if (words->word != 0) {
        StarMenu__PanicButton(self);
      }
      break;
    case kMsgSignInChanged: {
      // slw: a shift of 32 or more gives 0.
      const uint32_t shift = uiSystemInstGetUserIndex() & 63;
      const uint32_t userBit = shift < 32 ? (1u << shift) : 0u;
      if ((userBit & words->word) != 0) {
        StarMenu__PanicButton(self);
      }
      break;
    }
    case kMsgActionPressed:
      if (self->scene.scene.state == 0 && uiXuiElementIsShown(self->scene.scene.handle) != 0) {
        self->hadSelection = ActionOf(message);
      }
      break;
    case kMsgActionReleased:
      if (MeOnActionReleased(self, message)) {
        return;
      }
      break;
    case kMsgActionCancelled:
      if (self->scene.scene.state == 0 && uiXuiElementIsShown(self->scene.scene.handle) != 0) {
        self->hadSelection = 0;
      }
      break;
    case kMsgToolEnable:
      MeOnToolEnable(self, words);
      break;
    case kMsgParentClosed:
      if (words->word != 0) {
        words->handled = 0;
      } else {
        self->scene.scene.childScene = kNone;
        XuiClass_Scene__Close(SceneOf(self));
      }
      break;
    case kMsgRefresh:
      StarMenu___MeTotalRefresh(self, words->word);
      break;
    case kMsgShopReply:
      MeOnShopReply(self, words);
      break;
    case kMsgSceneChanged:
      MeOnSceneChanged(self, message);
      break;
    case kMsgTargetChanged: {
      avatarInst_s* target = self->target;
      if (target != message->arg.get()) {
        break;
      }
      const int32_t state = self->scene.scene.state;
      if (state == 0 || state == 1 || state == 2) {
        StarMenu___MeUpdateInterfaceForAvatar(self, target, 0, self->interfaceParam, 0);
        StarMenu___MeGiveLeafFocus(self, self->selected, 0, 0);
      } else {
        self->showNewBackground = 1;
      }
      break;
    }
    case kMsgRefreshFromCursor:
      StarMenu___MeTotalRefresh(self, 1);
      break;
    default:
      break;
  }
  XuiClass_Scene_Pinata__GameMessageHandler(PinataOf(self), msg);
}
DETIP_NATIVE(sub_82636350, StarMenu__GameMessageHandler);

namespace {

// The items asset's loc text section.
constexpr const char* kStarMenuSection = "starmenu";

// The journal pages' name suffixes by their section (0x82BA1250) and the front end menus' by their mode (0x82BA1448), the
// item assets "aid_misc_pinata_ui_journal_<suffix>" and "frontendStarMenu<suffix>". Past either table the original
// reads the data after it; natively the suffix is empty.
constexpr const char* kJournalSectionNames[] = {
    "MainMenu", "Encyclopaedia", "Misc", "Pinata", "Characters", "Tools", "Constructions", "Plants", "Surfaces",
    "Services", "LeafosGossip", "LeafosLog", "PlayerLog", "PlayerAchievements", "HowTos", "StoryMenu", "Story",
    "Misc_Accesories", "Misc_Produce", "Misc_TinkeredItems", "Misc_Gems", "Misc_Money", "Misc_Sweets", "Tools_Shovel",
    "Tools_Packets", "Tools_Fertiliser", "Tools_WateringCan", "Tools_TrickStick", "Tools_Bag",
    "Constructions_Decorations", "Constructions_HelperHouses", "Constructions_PinataHouses",
    "Constructions_OtherBuildings", "Constructions_GardenJunk", "Plants_Flowers", "Plants_WaterFlowers",
    "Plants_Bushes", "Plants_Trees", "Plants_Weeds", "Plants_Vegetables", "Plants_Seeds", "Plants_Fruit",
    "Characters_FamilyMembers", "Characters_Helpers", "Characters_Traders", "Characters_Ruffian",
    "Characters_RuffianMinions", "Characters_ServiceProviders", "Characters_ServiceProviders2",
    "Achievements_PlayerStatus", "Achievements_BonusInfo", "Achievements_Awards", "Achievements_Leaderboard",
    "Awards_Pinata", "Awards_DedosChallenges", "Awards_Plants", "Awards_Tools", "ComputerRecords", "PhotoAlbums",
    "PhotoAlbums_Player", "PhotoAlbums_Unlocked", "GardenSpace", "ResidentAnimals",
};
constexpr const char* kFrontendMenuNames[] = {
    "MainMenu", "PlayGardenOffline", "PlayGardenOnXboxLive", "CreateGameLive", "PlayGardenOnSystemLink",
    "CreateGameSystemLink", "LoadGarden", "GardenMenu", "GardenOptions", "PauseMain", "PauseConfirmSaveAndContinue",
    "PauseConfirmSaveAndQuit", "PauseConfirmQuit", "PauseCouch",
};

const char* StarMenuJournalPageSuffix(uint32_t section) {
  return section < std::size(kJournalSectionNames) ? kJournalSectionNames[section] : "";
}

const char* StarMenuFrontendMenuSuffix(uint32_t menu) {
  return menu < std::size(kFrontendMenuNames) ? kFrontendMenuNames[menu] : "";
}

// One leaf being built: the menu, the items asset, the leaf, its record, item and button object, the current player's
// permissions when the build started, and what the item's case decides besides whether it is enabled.
struct uiStarMenuLeafBuild_s {
  uiStarMenu_s* self;
  const uiStarMenuItems_s* items;
  uint32_t leaf;
  const uiStarMenuItemRecord_s* record;
  int32_t item;
  uiXuiButton_s* button;
  uint32_t permissions;
  bool frontend = false;                            // a front end item: _MeGetFrontendCustomItemText gives its text
  bool disabledLabel = false;                       // disabled, showing its disabled label and texture
  support::supportPinataLabel_s* gamerPicture = nullptr;  // the player's label for the leaf's icon (item 27)
  uint8_t shopUser = 0xFE;                          // the session key of the player in the leaf's shop, -2 for none
};

constexpr int8_t kShopFree = -2;
constexpr int8_t kShopClosed = 4;

// The current player as the original's GetCurrentPlayer inlines it (UiPlayer).
player::playerInst_s* PlayerFrom() {
  return player::playerInstGetCurrentPlayer();
}

// Whether a shop's leaf (items 12 to 20) is unlocked: either of its two player stats (item + 4620, item + 4981) set for
// the host. Both are asked.
bool ShopUnlocked(int32_t item) {
  player::playerInst_s* host = player::playerMainGetHost();
  const uint32_t first = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(item + 4620), host);
  const uint32_t second = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(item + 4981), host);
  return first != 0 || second != 0;
}

// Whether the player may use a tool: its permissions at least `needed`, the tool not confiscated and the profile letting
// it (asked about tool - 1).
bool ToolUsable(player::playerInst_s* player, uint32_t tool, uint32_t needed) {
  if (player->permissions < needed) {
    return false;
  }
  if (player->toolConfiscated.get()[tool].confiscated != 0) {
    return false;
  }
  return player::playerProfileGetToolIsUseable(player->profile, player, 0, tool - 1) != 0;
}

// Items 3, 4, 5, 6 to 8 and 54 (the tool ring's tools and packets): the button's parameter set (the tool, or the
// packet's level), then enabled for a current player who may use it.
uint32_t MeToolItemEnabled(uiStarMenuLeafBuild_s& b) {
  struct uiStarMenuTool_s {
    uint32_t param;
    uint32_t tool;
    uint32_t needed;
  };
  switch (b.item) {
    case 3: case 4: case 5: case 54: {
      const uiStarMenuTool_s tool = b.item == 3 ? uiStarMenuTool_s{2, 2, 1} : b.item == 4 ? uiStarMenuTool_s{1, 1, 1} : b.item == 5 ? uiStarMenuTool_s{22, 3, 2} : uiStarMenuTool_s{6, 6, 1};
      b.button->unknown_250 = tool.param;
      player::playerInst_s* player = XuiClass_Scene_Pinata__GetCurrentPlayer();
      if (player == nullptr) {
        return 0;
      }
      const bool usable = ToolUsable(player, tool.tool, tool.needed);
      if (b.item == 5) {
        return (b.permissions == 2 ? 1u : 0u) & (usable ? 1u : 0u);
      }
      return (usable && b.permissions != 0) ? 1u : 0u;
    }
    default: {
      // Items 6, 7 and 8: long grass, snow and sand, levels 23, 25 and 24.
      const uint32_t level = b.item == 6 ? 23u : b.item == 7 ? 25u : 24u;
      b.button->unknown_250 = level;
      player::playerInst_s* player = XuiClass_Scene_Pinata__GetCurrentPlayer();
      if (player == nullptr) {
        return 0;
      }
      return (b.permissions == 2 ? 1u : 0u) & static_cast<uint32_t>(player::playerGetPacketIsUseable(player, level));
    }
  }
}

// Items 12 to 19 (the shops; 14 has none): unlocked and nobody in the shop, for a player with permissions. The post
// office (13) for a host skips the permissions and, in a just for fun garden, needs unhandled digital objects. The
// builder (16), the trader (18) and the tinker (19) take a closed shop as disabled with its label, and but the trader
// need a tag stat in a just for fun garden; the trader needs a local player.
uint32_t MeShopItemEnabled(uiStarMenuLeafBuild_s& b) {
  b.shopUser = garden::gardenMainGetSettings()[b.item - 12];
  const int8_t user = static_cast<int8_t>(b.shopUser);
  const bool justForFun = player::playerGetWorkspace()->justForFunFlag != 0;
  if (b.item == 13 && live::liveSessionInstIsClient(0) == 0) {
    uint32_t available = 0;
    if (ShopUnlocked(b.item)) {
      available = 1;
      if (justForFun) {
        available = game::gameDigitalObjectsHasUnhandled();
      }
    }
    return (user == kShopFree ? 1u : 0u) & available;
  }
  if (!ShopUnlocked(b.item)) {
    return 0;
  }
  if (b.item == 16 || b.item == 18 || b.item == 19) {
    if (user != kShopFree && user != kShopClosed) {
      return 0;
    }
    if (b.item == 18 ? b.permissions != 2 : b.permissions == 0) {
      return 0;
    }
    if (user == kShopClosed) {
      b.disabledLabel = true;
      return 0;
    }
    if (b.item == 18 || player::playerGetWorkspace()->justForFunFlag == 0) {
      return 1;
    }
    return support::supportPinataScriptHasAnyTagStat();
  }
  if (user != kShopFree || b.permissions == 0) {
    return 0;
  }
  return 1;
}

// The items of a target (an animal, a helper, a home or a crate) and the competitions.
uint32_t MeTargetItemEnabled(uiStarMenuLeafBuild_s& b) {
  uiStarMenu_s* self = b.self;
  avatarInst_s* target = self->target;
  const bool justForFun = player::playerGetWorkspace()->justForFunFlag != 0;
  switch (b.item) {
    case 9: {
      // The mating room: a home of this box's user with a mating scene controller.
      if (target == nullptr || target->_pinata.tagClass != kKindHome) {
        return 0;
      }
      const uint32_t key = uiSystemGetDefaultUserSessionKey(0);
      if (entity::HomeOf(target)->matingUser != static_cast<int8_t>(key)) {
        return 0;
      }
      obj::gameIdComplete_s id{};
      return entity::entityAvatarPinataHomeGetMatingSceneControllerId(target, &id) != 0 ? 1u : 0u;
    }
    case 10: {
      // Inside the home: a home whose stats' type is below 2.
      if (target == nullptr || target->_pinata.tagClass != kKindHome) {
        return 0;
      }
      const stats::statsManagerUnit_s* unit = pinatajuice::JuiceOf(target)->statsUnit;
      return stats::statsAvatarHomeGetType(unit != nullptr ? unit->common.get() : nullptr) < 2 ? 1u : 0u;
    }
    case 28: case 29: case 33: {
      // A target that is no crate and whose class is of the animals' kind.
      if (target == nullptr) {
        return 0;
      }
      const uint32_t kind = target->_pinata.tagClass;
      if (kind == kKindCrate) {
        return 0;
      }
      // Past the table the original reads whatever follows it; natively none matches.
      return kind < std::size(kTagClassKinds) && kTagClassKinds[kind] == 1 ? 1u : 0u;
    }
    case 30:
      // Compete: not for a live client; offline always, online when LiveCheckTarget allows.
      if (live::liveSessionInstIsClient(0) != 0) {
        return 0;
      }
      if (live::liveSessionInstIsMultiplayerGame(0) == 0) {
        return 1;
      }
      return StarMenu__LiveCheckTarget(target);
    case 31: case 32: case 56:
      return (target != nullptr && target->_pinata.tagClass == kKindAnimal) ? 1u : 0u;
    case 34: {
      // Rename: an animal whose body, when it has one, allows it, for a player with permissions.
      if (target == nullptr || target->_pinata.tagClass != kKindAnimal) {
        return 0;
      }
      const auto* body = reinterpret_cast<const entity::entityBodyPinataInst_s*>(actor::ActorOf(target)->body.get());
      if (body != nullptr && entity::entityBodyGetHidden(body) == 0) {
        return 0;
      }
      return b.permissions != 0 ? 1u : 0u;
    }
    case 35:
      if (target == nullptr) {
        return 0;
      }
      return (target->_pinata.tagClass == kKindAnimal || target->_pinata.tagClass == kKindHelper) ? 1u : 0u;
    case 37:
      return live::liveSessionInstIsClient(0) == 0 ? 1u : 0u;
    case 41:
      // Sack the helper: a hired helper, for a local player. Retail quirk: without a target the original reads its tag
      // at guest address 132; natively none is hired.
      if (target == nullptr || support::supportPinataTagIsHiredHelp(target->_pinata.tag) == 0) {
        return 0;
      }
      return b.permissions == 2 ? 1u : 0u;
    case 42:
      if (support::supportPinataActorInteractionCanBeGivenCash(target) == 0) {
        return 0;
      }
      return b.permissions != 0 ? 1u : 0u;
    case 43:
      // Read the crate's message: tag 397, for a local player (the same quirk as item 41 without a target).
      if (target == nullptr || target->_pinata.tag != kTagCrateReader) {
        return 0;
      }
      return b.permissions == 2 ? 1u : 0u;
    case 44:
      // Edit the crate's message: one is written.
      if (target == nullptr) {
        return 0;
      }
      return entity::CrateOf(target)->message[0] != 0 ? 1u : 0u;
    case 45: case 46:
      if (justForFun) {
        return 0;
      }
      if (target == nullptr) {
        return 0;
      }
      return b.permissions == 2 ? 1u : 0u;
    default: {
      // Item 47 (send the crate): not in a just for fun garden, nor for a live client whose user group is being set
      // up; a live client's crate also needs no special avatars in it.
      if (justForFun) {
        return 0;
      }
      if (live::liveSessionInstIsClient(0) != 0 && live::liveUserGroupGetDefaultUsersState() == 1) {
        return 0;
      }
      if (target == nullptr) {
        return 0;
      }
      const uint32_t enabled = b.permissions == 2 ? 1u : 0u;
      if (live::liveSessionInstIsClient(0) == 0) {
        return enabled;
      }
      return (entity::CrateOf(target)->numWildcards <= 0 ? 1u : 0u) & enabled;
    }
  }
}

// Items 51 to 53 and 55 (the bags and the couch cursor): the button's parameter set, then enabled as the host's bag or
// the couch cursor's permission allows. Native only: an added bag with the seed bag, once something it holds is unlocked.
uint32_t MeBagItemEnabled(uiStarMenuLeafBuild_s& b) {
  const uint32_t permitted = b.permissions != 0 ? 1u : 0u;
  switch (b.item) {
    case 51: case 53: {
      const int32_t bag = b.item == 51 ? 39 : 41;
      b.button->unknown_250 = static_cast<uint32_t>(bag);
      player::playerInst_s* host = player::playerMainGetHost();
      if (host == nullptr) {
        return 0;
      }
      return static_cast<uint32_t>(player::playerGetBagIsUseable(host, bag)) & permitted;
    }
    case 52: {
      // The host's stat 9171 has bit 4 and stat 4632, the ui system answers query 1850, and this is no tutorial garden.
      b.button->unknown_250 = 40;
      player::playerInst_s* host = player::playerMainGetHost();
      if (host == nullptr) {
        return 0;
      }
      pinatascript::pinatascriptPlayerStatInst_s* stats = host->profile->stats;
      uint32_t usable = 0;
      if ((pinatascript::pinatascriptPlayerStatInstGetStat(stats, 9171) & 4) != 0 && pinatascript::pinatascriptPlayerStatInstGetStat(stats, 4632) != 0) {
        uiStarMenuQueryMsg_s msg{};
        obj::objMsgInit(&msg.head, kMsgUiQuery);
        msg.answer = 0;
        msg.value = 1850;
        uiSystemMessageHandler(&msg);
        if (msg.answer != 0 && player::playerGetWorkspace()->tutorialFlag == 0) {
          usable = 1;
        }
      }
      return permitted & usable;
    }
    case kItemCandyBag: case kItemProduceBag: {
      const int32_t bag = b.item == kItemCandyBag ? entity::kBagCandy : entity::kBagProduce;
      b.button->unknown_250 = static_cast<uint32_t>(bag);
      player::playerInst_s* host = player::playerMainGetHost();
      if (host == nullptr || player::playerGetBagIsUseable(host, entity::kBagSeeds) == 0) {
        return 0;
      }
      return entity::entityAvatarPinataBagHasItems(bag) ? permitted : 0u;
    }
    default:
      b.button->unknown_250 = 7;
      return support::supportPinataPermissions_meCanUseCouchCursor();
  }
}

// The journal ring's items (65 to 126).
uint32_t MeJournalItemEnabled(uiStarMenuLeafBuild_s& b) {
  const player::playerInstWorkspace_s* players = player::playerGetWorkspace();
  switch (b.item) {
    case 74: case 75: case 76: {
      // Pages 6 and 7 and the player log: the profile has entries for them.
      player::playerInst_s* player = XuiClass_Scene_Pinata__GetCurrentPlayer();
      if (player == nullptr) {
        return 0;
      }
      const player::profileInst_s* profile = player->profile;
      if (b.item == 76) {
        return profile->alerts->items->listSize != 0 ? 1u : 0u;
      }
      const player::playerConversations_s* heard = profile->conversations;
      return (b.item == 74 ? heard->speechbubbleItems.listSize : heard->pipItems.listSize) != 0 ? 1u : 0u;
    }
    case 78:
      // Any of the player stats 4580 to 4617.
      for (uint32_t index = 1; index < 39; ++index) {
        if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(4579 + index, PlayerFrom()) != 0) {
          return 1;
        }
      }
      return 0;
    case 116:
      if (players->justForFunFlag != 0) {
        return 0;
      }
      return support::supportPinataLeaderboardsCanShow() != 0 ? 1u : 0u;
    case 122: case 123: {
      const uint32_t first = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9225, players->localPlayer);
      const uint32_t second = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9381, player::playerGetWorkspace()->localPlayer);
      return first + second != 0 ? 1u : 0u;
    }
    case 124:
      return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(9226, players->localPlayer) != 0 ? 1u : 0u;
    case 125:
      return support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) == 0 ? 1u : 0u;
    case 126: {
      // The residents list: outside a sub garden, any pinata of the thread's scene with the residents' status flags.
      if (support::supportSceneIsThisASubGardenScene(garden::gardenMainGetTopMostGardenScene()) != 0) {
        return 0;
      }
      app::appScene_s* scene = app::appSceneGetThreadWorkspace(1);
      ds::dsList2_s list{};
      const ml::mlVec origin{0.0f, 0.0f, 0.0f};
      scene::_scenePinataSearchFindAllInClassWithPinataStatusFlags(scene, nullptr, &origin, 1, 0, 0, 0, &kResidentFlags, 0.0f, 1, 1, 0, &list);
      const uint32_t found = list.listSize != 0 ? 1u : 0u;
      ds::dsList2Destruct(&list);
      return found;
    }
    default:
      // 65 to 73, 81 to 111, 117 and 119 to 121: the player stat item + 4637.
      return support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(b.item + 4637), PlayerFrom());
  }
}

// Whether a leaf's item is enabled (the value the control's enable gets, not always 0 or 1), its case also setting the
// button's parameter, the shop's user, the disabled label and the player's label. Front end items (129 to 167) ask
// _MeGetFrontendItemEnabled; an item no case knows is disabled.
uint32_t MeLeafItemEnabled(uiStarMenuLeafBuild_s& b) {
  uiStarMenu_s* self = b.self;
  const int32_t item = b.item;
  if (item > 128 && item < 168) {
    b.frontend = true;
    return StarMenu___MeGetFrontendItemEnabled(self, static_cast<uint32_t>(item), b.leaf);
  }
  switch (item) {
    case 3: case 4: case 5: case 6: case 7: case 8: case 54:
      return MeToolItemEnabled(b);
    case 9: case 10: case 28: case 29: case 30: case 31: case 32: case 33: case 34: case 35: case 37: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 56:
      return MeTargetItemEnabled(b);
    case 11:
      // The village: any of the shops 12 and 15 to 20 unlocked, for a player with permissions.
      for (const int32_t shop : {12, 15, 16, 17, 18, 19, 20}) {
        if (ShopUnlocked(shop)) {
          return b.permissions != 0 ? 1u : 0u;
        }
      }
      return 0;
    case 12: case 13: case 15: case 16: case 17: case 18: case 19:
      return MeShopItemEnabled(b);
    case 20: {
      // In the main garden its challenges (for the host); in a sub garden service 8 once unlocked.
      const app::appScene_s* scene = self->scene.scene.system->scene;
      if (support::supportSceneIsThisTheMainGardenScene(scene) != 0) {
        // Retail quirk: the challenges' address (+19400 of the garden) is tested for null, never the challenges.
        return live::liveSessionInstIsHosting(0) != 0 ? 1u : 0u;
      }
      if (support::supportSceneIsThisASubGardenScene(scene) == 0) {
        return 0;
      }
      if (!ShopUnlocked(item)) {
        return 0;
      }
      return b.permissions != 0 ? 1u : 0u;
    }
    case 24: {
      // The stores: the garden of the thread's scene has a totem pole with heads, outside just for fun gardens, for a
      // local player.
      const app::appScene_s* scene = app::appSceneGetThreadWorkspace(1);
      if (scene->game->garden->totemPole == nullptr) {
        return 0;
      }
      if (player::playerGetWorkspace()->justForFunFlag != 0) {
        return 0;
      }
      const app::appScene_s* again = app::appSceneGetThreadWorkspace(1);
      if (entity::entityAvatarPinataTotemPoleGetHeads(again->game->garden->totemPole)->listSize == 0) {
        return 0;
      }
      return b.permissions == 2 ? 1u : 0u;
    }
    case 25: case 26: case 38: case 39: case 40: case 48: case 64: case 77: case 113:
      return 1;
    case 27: {
      // The player's own leaf: its icon the player's label; enabled by player stat 9078, and for an animal target by its
      // juice's label being the player's.
      if (XuiClass_Scene_Pinata__GetCurrentPlayer() == nullptr) {
        return 0;
      }
      b.gamerPicture = support::supportPinataLabelGetPlayersLabelTexture(kNone);
      player::playerInst_s* player = XuiClass_Scene_Pinata__GetCurrentPlayer();
      const uint32_t stat = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatPlayerLeaf, player);
      if (stat == 0) {
        return 0;
      }
      const avatarInst_s* target = self->target;
      if (target == nullptr || target->_pinata.tagClass != kKindAnimal) {
        return stat;
      }
      return pinatajuice::JuiceOf(target)->labelIsPlayerLabel;
    }
    case 51: case 52: case 53: case 55: case kItemCandyBag: case kItemProduceBag:
      return MeBagItemEnabled(b);
    case kItemMorePackets:
      return 1;
    case 65: case 66: case 67: case 68: case 69: case 70: case 71: case 72: case 73: case 74: case 75: case 76: case 78:
    case 116: case 117: case 119: case 120: case 121: case 122: case 123: case 124: case 125: case 126:
      return MeJournalItemEnabled(b);
    default:
      if (item >= 81 && item <= 111) {
        return MeJournalItemEnabled(b);
      }
      if (const modding::packets::Packet* const packet = PacketOfItem(item)) {
        b.button->unknown_250 = modding::packets::ToolLevelOf(packet->base);
        return b.permissions == 2 ? 1u : 0u;
      }
      // 14, 21 to 23, 36, 49, 50, 57 to 63, 79, 80, 112, 114, 115, 118, and items outside 3 to 126.
      return 0;
  }
}

// Native only: the name of a leaf the More Bags setting changes or adds, empty for every other.
std::string_view MoreBagsLabel(const uiStarMenuLeafBuild_s& b) {
  if (OpensBags(b.self, b.item)) {
    return loc::locDetipText("starmenu.bags");
  }
  if (b.item == kItemCandyBag) {
    return loc::locDetipText("starmenu.bags.candy");
  }
  return b.item == kItemProduceBag ? loc::locDetipText("starmenu.bags.produce") : std::string_view{};
}

// Native only: the name of a leaf that is ours or a mod's, empty for the game's own.
std::string_view OwnLabel(const uiStarMenuLeafBuild_s& b) {
  if (b.item == kItemMorePackets) {
    return loc::locDetipText("starmenu.packets.more");
  }
  const modding::packets::Packet* const packet = PacketOfItem(b.item);
  return packet != nullptr ? std::string_view(packet->name) : MoreBagsLabel(b);
}

// The leaf button's text: an enabled leaf shows its label (a front end item's own text first, the "Packets" label for
// the tool ring's packets of a player with a special packet), a disabled one its disabled label when its case asked for
// it, else nothing. Returns whether the visual's "text" child shows.
uint32_t MeSetLeafText(const uiStarMenuLeafBuild_s& b, uint32_t enabled) {
  uiStarMenu_s* self = b.self;
  const uiXuiHandle control = b.button->impl.handle;
  // Native only: the fertiliser bag's name is in the plant ring's texts, not in the tool ring's the ring of bags has.
  const bool fertiliserOfBags = self->type == kStarMenuBags && b.item == kItemFertiliserBag;
  const char* locText = fertiliserOfBags ? kPlantRingTexts : b.items->locText.c_str();
  if (enabled == 0) {
    if (!b.disabledLabel) {
      uiSetText(control, u"");
      return 0;
    }
    uiSetText(control, uiLocTextGetText(locText, kStarMenuSection, b.record->disabledLabel.c_str()));
    return 1;
  }
  if (const std::string_view label = OwnLabel(b); !label.empty()) {
    uiSetText(control, loc::locDetipUtf16(label).c_str());
    return 0;
  }
  uint32_t showText = 0;
  const char16_t* text = nullptr;
  if (b.frontend) {
    text = StarMenu___MeGetFrontendCustomItemText(self, static_cast<uint32_t>(b.item), locText, b.record, b.leaf, &showText, &self->textIsHtml[b.leaf]);
  } else if (b.item == 5 && self->type == kStarMenuAvatar && OpensPackets(player::playerInstGetCurrentPlayer())) {
    text = uiLocTextGetText(locText, kStarMenuSection, "Packets");
  }
  if (text == nullptr) {
    text = uiLocTextGetText(locText, kStarMenuSection, b.record->label.c_str());
  }
  uiSetText(control, text);
  return showText;
}

// The pause menu's description of an enabled leaf copied into a buffer the button keeps, the one before freed; without
// a text the old one stays.
void MeCopyLeafDescription(const uiStarMenuLeafBuild_s& b) {
  const char16_t* text = uiLocTextGetText(b.items->locText.c_str(), kStarMenuSection, b.record->description.c_str());
  if (text == nullptr) {
    return;
  }
  Ptr<char16_t>* description = uiXuiButtonGetDescription(b.button);
  if (*description != nullptr) {
    gl::glMemFree(description->get());
    *description = nullptr;
  }
  const uint32_t length = static_cast<uint32_t>(libcmt::lstrlenW(text)) + 1;
  auto* copy = static_cast<char16_t*>(gl::glMemAlloc((length + 1) * 2));
  libcmt::wcsncpy_s(copy, length, text, length - 1);
  *description = copy;
}

// The leaf's gamer tag ("gamerpic" of its visual): in a multiplayer game shown with the label of the player in the
// leaf's shop (session keys 0 to 3), set again only when that player changed; hidden otherwise.
void MeShowShopUser(const uiStarMenuLeafBuild_s& b, uiXuiHandle* slot) {
  uiXuiHandle child = 0;
  CXuiControl__AttachVisual(slot);
  uiXuiHandle visual = 0;
  uiXuiControlGetVisual(*slot, &visual);
  if (uiXuiElementGetChildById(visual, u"gamerpic", &child) < 0) {
    return;
  }
  uiXuiGamerTag_s* tag = XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(child);
  const int32_t user = static_cast<int8_t>(b.shopUser);
  if (user < 0 || user >= 4 || live::liveSessionInstIsMultiplayerGame(0) == 0) {
    XuiElementSetShow(tag->impl.handle, 0);
    return;
  }
  XuiElementSetShow(tag->impl.handle, 1);
  if (user == tag->user) {
    return;
  }
  tag->user = static_cast<int8_t>(b.shopUser);
  const uint32_t key = live::liveSessionInstIsMultiplayerGame(0) != 0 ? static_cast<uint32_t>(b.shopUser) : kNone;
  support::supportPinataLabel_s* label = support::supportPinataLabelGetPlayersLabelTexture(key);
  if (label != nullptr) {
    char16_t* text = uiTextBuffer();
    uiXuiTextureUrlWrite(text, kUiTextBufferSize, &label->texture);
    uiXuiControlSetImagePath(tag->impl.handle, text);
  }
  XuiElementSetShow(tag->couch, 0);
  XuiClassPinataGamerTag___MeShowListButton(tag);
}

// The leaf's new and hint backgrounds. While the story acts with its list of items (the guide's), only a listed item
// shows its hint (the tool ring's packets in a nested menu not when 8 is listed too) and the rest stay as they are;
// otherwise items 2 to 61 and 64 to 126 show "new" while their seen stat is 0. Disabled leaves and other items show
// neither.
void MeShowItemMarks(const uiStarMenuLeafBuild_s& b, uint32_t enabled) {
  uiStarMenu_s* self = b.self;
  uiXuiHandle* control = &b.button->impl.handle;
  if (enabled == 0) {
    ShowBackgrounds(ControlVisual(control), 0, 0);
    return;
  }
  const uiSystemPinataState_s* state = uiSystemPinataGetState();
  if (state->guideFlag != 0 && support::supportPinataScriptCanStoryAct() != 0) {
    if (state->guideFlag == 0) {
      return;
    }
    const int32_t* first = reinterpret_cast<const int32_t*>(state->guideClouds.base.get());
    const int32_t* end = reinterpret_cast<const int32_t*>(state->guideClouds.top.get());
    const auto listHas = [first, end](int32_t item) {
      for (const int32_t* at = first; at < end; ++at) {
        if (*at == item) {
          return true;
        }
      }
      return false;
    };
    if (!listHas(b.item)) {
      return;
    }
    if (self->scene.scene.childScene != kNone && b.item == 5 && listHas(8)) {
      return;
    }
    self->showNewBackground = 1;
    ShowBackgrounds(ControlVisual(control), 0, 1);
    return;
  }
  uint32_t statBase = 0;
  if (b.item > 1 && b.item < 62) {
    statBase = 4763;
  } else if (b.item > 63 && b.item < 127) {
    statBase = 4762;
  }
  if (statBase != 0) {
    const uint32_t seen = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(static_cast<uint32_t>(b.item) + statBase, player::playerInstGetCurrentPlayer());
    StarMenu___MeSetShowNewBackground(self, b.button, seen == 0 ? 1u : 0u, 0);
    return;
  }
  ShowBackgrounds(ControlVisual(control), 0, 0);
}

// The leaf's icon let go: closed when the menu opened it.
void ReleaseLeafIcon(uiStarMenu_s* self, uint32_t leaf) {
  const void* data = self->leafIcons[leaf];
  if (data == nullptr) {
    return;
  }
  if (self->canFreeIcon[leaf] != 0) {
    asset::assetManCloseUnitX(asset::meFindUnitByData(data));
  }
  self->leafIcons[leaf] = nullptr;
  self->canFreeIcon[leaf] = 0;
}

// The leaf's icon: the player's label when its case gave one (unless its default flag is set), else the record's
// texture for an enabled leaf (the "packetsIcon" asset for the tool ring's packets of a player with a special packet),
// the disabled texture for a disabled leaf with its label, or no image. An icon the menu opens it also closes.
void MeSetLeafIcon(const uiStarMenuLeafBuild_s& b, uiXuiHandle slot, uint32_t enabled) {
  uiStarMenu_s* self = b.self;
  support::supportPinataLabel_s* picture = b.gamerPicture;
  if (picture != nullptr && (picture->rawData.flags & support::kLabelFlagDefault) == 0) {
    ReleaseLeafIcon(self, b.leaf);
    self->leafIcons[b.leaf] = &picture->texture;
    self->canFreeIcon[b.leaf] = 0;
    uiXuiSystemControlSetTexture_Obj(slot, &picture->texture);
    return;
  }
  const uint8_t* texture = nullptr;
  uint8_t aid[asset::kAidSize];
  if (enabled != 0) {
    if (b.item == 5 && self->type == kStarMenuAvatar) {
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (player != nullptr && OpensPackets(player) && game::gameAssetRefGetAid("packetsIcon", aid) != 0) {
        texture = aid;
      }
    }
    if (texture == nullptr) {
      texture = b.record->texture;
    }
  } else if (b.disabledLabel) {
    texture = b.record->disabledTexture;
  }
  if (texture == nullptr) {
    XuiControlSetImageObject_8263C4C0(b.button->impl.handle);
    return;
  }
  ReleaseLeafIcon(self, b.leaf);
  void* data = asset::assetManOpen_821D1CD0(texture);
  self->leafIcons[b.leaf] = data;
  self->canFreeIcon[b.leaf] = 1;
  uiXuiSystemControlSetTexture_Obj(slot, data);
}

// The menu's handle taken off the guide's hint list, the guide text refreshed after.
void RemoveFromHintList(uiStarMenu_s* self) {
  ds::dsList2_s* list = &uiSystemPinataGetState()->guideAlerts;
  const uint32_t handle = self->scene.scene.id;
  uint8_t* end = list->top.get();
  for (uint8_t* entry = list->base.get(); entry < end; entry += sizeof(uint32_t)) {
    if (*reinterpret_cast<const uint32_t*>(entry) != handle) {
      continue;
    }
    uint32_t blockSize = list->blockSize;
    uint8_t* last = end - blockSize;
    if (entry < last) {
      std::memmove(entry, entry + blockSize, static_cast<size_t>(last - entry));
      blockSize = list->blockSize;
      end = list->top.get();
    }
    const uint16_t count = list->listSize;
    list->top = end - (blockSize & 0xFFFFu);
    list->listSize = static_cast<uint16_t>(count - 1);
    uiSystemPinataRefreshGuideText();
    break;
  }
  self->hintShown = 0;
}

// Native only: the pause ring laid out as stage 1's (game_ui/pause_entry.cpp, docs/native_settings.md). After the
// game builds the main pause ring (its control style leaf at the top, its quit leaf at the bottom), the leaves of the
// game's options the PC settings now hold change: the control style becomes PC Settings, blue, with the game's video
// options icon, and opens the PC settings screen; the camera look up and down becomes Quit to Desktop; the camera look
// across, video options and audio options leaves are left empty and disabled. Save, save and quit, and quit stay the game's.
constexpr uint32_t kItemLookUpDown = 150;
constexpr uint32_t kItemLookAcross = 151;
constexpr uint32_t kItemControlStyle = 152;
constexpr uint32_t kItemAudioOptions = 158;
constexpr uint32_t kItemVideoOptions = 159;
constexpr uint32_t kControlStyleLeaf = 1;
constexpr uint32_t kQuitLeaf = 7;
constexpr uint32_t kLeafColourRed = 1;  // kLeafColourNames
constexpr uint32_t kLeafColourBlue = 5;

constexpr const char16_t* kQuitToDesktopName = u"Quit to Desktop";
constexpr const char16_t* kQuitToDesktopAbout = u"Any unsaved progress will be lost.";

uint32_t LeafItem(const uiStarMenu_s* self, uint32_t leaf) {
  return ButtonObject(LeafButton(self, leaf))->unknown_20C;
}

// The leaf's description (the pause ring's top box) replaced, the one before freed; none for an empty text.
void MeDescribeLeaf(uiXuiButton_s* button, std::u16string_view text) {
  Ptr<char16_t>* description = uiXuiButtonGetDescription(button);
  if (*description != nullptr) {
    gl::glMemFree(description->get());
    *description = nullptr;
  }
  if (text.empty()) {
    return;
  }
  auto* copy = static_cast<char16_t*>(gl::glMemAlloc(static_cast<uint32_t>((text.size() + 1) * sizeof(char16_t))));
  std::memcpy(copy, text.data(), text.size() * sizeof(char16_t));
  copy[text.size()] = 0;
  *description = copy;
}

// A leaf made one of the program's own, enabled, its icon left as it is.
void MeMakeOwnLeaf(uiStarMenu_s* self, uint32_t leaf, uint32_t item, uint32_t colour, const char16_t* name, const char16_t* about) {
  uiXuiButton_s* button = ButtonObject(LeafButton(self, leaf));
  const uiXuiHandle control = button->impl.handle;
  StarMenu___MeSetLeafColour(self, leaf, colour);
  uiSetText(control, about);
  MeDescribeLeaf(button, name);
  ShowBackgrounds(ControlVisual(&button->impl.handle), 0, 0);
  button->unknown_20C = item;
  entity::XuiControlSetEnable(control, 1);
  entity::XuiControlSetEnable(self->leaves[leaf], 1);
}

// A leaf's icon replaced by another texture; nothing without one.
void MeSetLeafIcon(uiStarMenu_s* self, uint32_t leaf, const uint8_t* texture) {
  void* data = texture != nullptr ? asset::assetManOpen_821D1CD0(texture) : nullptr;
  if (data == nullptr) {
    return;
  }
  ReleaseLeafIcon(self, leaf);
  self->leafIcons[leaf] = data;
  self->canFreeIcon[leaf] = 1;
  uiXuiSystemControlSetTexture_Obj(self->leafButtons[leaf], data);
}

void MeSetLeafIcon(uiStarMenu_s* self, uint32_t leaf, const char* texture) {
  if (!assets::HasAsset(texture)) {
    return;  // one of the program's own that could not be made
  }
  uint8_t aid[asset::kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(texture, aid);
  MeSetLeafIcon(self, leaf, aid);
}

void MeLayOutPauseRing(uiStarMenu_s* self, const uiStarMenuItems_s* items) {
  if (self->type != kStarMenuPause || self->scene.scene.childScene != kNone) {
    return;
  }
  if (LeafItem(self, kControlStyleLeaf) != kItemControlStyle || LeafItem(self, kQuitLeaf) != static_cast<uint32_t>(kItemQuitMenu)) {
    return;
  }
  const uint8_t* settingsIcon = nullptr;
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    if (static_cast<uint32_t>(items->records[leaf].item) == kItemVideoOptions) {
      settingsIcon = items->records[leaf].texture;
    }
  }
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    uiXuiButton_s* button = ButtonObject(LeafButton(self, leaf));
    const uint32_t item = button->unknown_20C;
    const uiXuiHandle control = button->impl.handle;
    if (item == kItemControlStyle) {
      MeMakeOwnLeaf(self, leaf, kItemPcSettings, kLeafColourBlue, kPcSettingsName, kPcSettingsAbout);
      MeSetLeafIcon(self, leaf, settingsIcon);
    } else if (item == kItemLookUpDown) {
      MeMakeOwnLeaf(self, leaf, kItemQuitToDesktop, kLeafColourRed, kQuitToDesktopName, kQuitToDesktopAbout);
      MeSetLeafIcon(self, leaf, kQuitToDesktopIcon);
    } else if (item == kItemLookAcross || item == kItemVideoOptions || item == kItemAudioOptions) {
      uiSetText(control, u"");
      MeDescribeLeaf(button, {});
      ShowBackgrounds(ControlVisual(&button->impl.handle), 0, 0);
      button->unknown_20C = 0;
      entity::XuiControlSetEnable(control, 0);
      entity::XuiControlSetEnable(self->leaves[leaf], 0);
      ReleaseLeafIcon(self, leaf);
      XuiControlSetImageObject_8263C4C0(control);
    }
  }
  // The selection the build made is read again (the boxes show its texts), from the top leaf when it was emptied.
  if (self->selected >= kStarMenuLeaves || uiXuiControlIsEnabled(LeafButton(self, self->selected)) == 0) {
    self->selected = kControlStyleLeaf;
  }
}

// Native only: the program's Checkpoints leaf on the front end's Garden Select ring (docs/native_load_garden.md). The
// game's ring has New Garden at the top (leaf 1) and Load Garden at the bottom (leaf 6) and leaves the other six empty
// (item 0); the saved gardens are on Load Garden's own ring. The east leaf (4, Right) becomes Checkpoints, purple, with
// the game's clock face icon: enabled while the playthrough has a checkpoint, and choosing it opens the replay's
// continuation screen on them over the ring (replay.h).
constexpr uint32_t kItemNewGarden = 134;
constexpr uint32_t kItemLoadGarden = 135;
constexpr uint32_t kNewGardenLeaf = 1;
constexpr uint32_t kLoadGardenLeaf = 6;
constexpr uint32_t kCheckpointsLeaf = 4;
constexpr uint32_t kLeafColourPurple = 6;  // kLeafColourNames
constexpr const char16_t* kCheckpointsName = u"Checkpoints";
constexpr const char* kCheckpointsIcon = "aid_texture_pinata_ui_icon_clockface";

void MeLayOutGardenSelectRing(uiStarMenu_s* self) {
  // A run that records none, as in the builds made for players, has no leaf for them.
  if (self->type != kStarMenuFrontend || !(replay::replayRecording() || replay::replayPlaying())) {
    return;
  }
  if (LeafItem(self, kNewGardenLeaf) != kItemNewGarden || LeafItem(self, kLoadGardenLeaf) != kItemLoadGarden || LeafItem(self, kCheckpointsLeaf) != 0) {
    return;
  }
  const uint32_t enabled = replay::replayCheckpointsAvailable() ? 1u : 0u;
  uiXuiButton_s* button = ButtonObject(LeafButton(self, kCheckpointsLeaf));
  const uiXuiHandle control = button->impl.handle;
  StarMenu___MeSetLeafColour(self, kCheckpointsLeaf, kLeafColourPurple);
  uiSetText(control, kCheckpointsName);
  ShowBackgrounds(ControlVisual(&button->impl.handle), 0, 0);
  button->unknown_20C = kItemCheckpoints;
  entity::XuiControlSetEnable(control, enabled);
  entity::XuiControlSetEnable(self->leaves[kCheckpointsLeaf], enabled);
  uint8_t icon[asset::kAidSize] = {};
  asset::statsCommonGetStatsAidFromTag(kCheckpointsIcon, icon);
  ReleaseLeafIcon(self, kCheckpointsLeaf);
  void* data = asset::assetManOpen_821D1CD0(icon);
  self->leafIcons[kCheckpointsLeaf] = data;
  self->canFreeIcon[kCheckpointsLeaf] = data != nullptr ? 1 : 0;
  if (data != nullptr) {
    uiXuiSystemControlSetTexture_Obj(self->leafButtons[kCheckpointsLeaf], data);
  }
}

// Native only: the ring of bags the More Bags setting opens from the tool ring (docs/native_bags.md): the seed bag at the
// top, candy to the right, fertiliser at the bottom and produce to the left, each with the icon the shop's reels show for
// its class. The game's two bags keep the names their own rings show, the added two have ours (MoreBagsLabel).
const uiStarMenuItems_s& BagsRingItems() {
  struct uiStarMenuBag_s {
    uint32_t leaf;
    int32_t item;
    const char* label;
    int32_t colour;  // kLeafColourNames
    const char* icon;
  };
  static constexpr uiStarMenuBag_s kBags[] = {
      {1, kItemSeedBag, "Seed_Bag", 0, "aid_texture_pinata_ui_icon_class_seed"},
      {4, kItemCandyBag, "", 7, "aid_texture_pinata_ui_icon_class_sweet"},
      {6, kItemFertiliserBag, "Fertiliser_Bag", 2, "aid_texture_pinata_ui_icon_class_fertiliser"},
      {3, kItemProduceBag, "", 1, "aid_texture_pinata_ui_icon_class_produce"},
  };
  static const uiStarMenuItems_s kItems = [] {
    uiStarMenuItems_s items{};
    items.locText = kToolRingTexts;
    for (const uiStarMenuBag_s& bag : kBags) {
      uiStarMenuItemRecord_s& record = items.records[bag.leaf];
      record.item = bag.item;
      record.label = bag.label;
      record.colour = bag.colour;
      asset::statsCommonGetStatsAidFromTag(bag.icon, record.texture);
    }
    return items;
  }();
  return kItems;
}

// Native only: the ring of packets with the mods' the player has (modding/packets/packet_ring.h): the game's own ring with
// them on its empty leaves, and with more of them than those a leaf more that opens the next page. A mod's packet has its
// base's colour, and its base's icon when it has none of its own.
uiStarMenuItems_s PacketRingItems(const uiStarMenuItems_s& game, uint32_t page) {
  namespace packets = modding::packets;
  static_assert(packets::kRingLeaves == kStarMenuLeaves);
  constexpr std::array<int32_t, packets::kBaseCount> kBaseItems = {kItemPacketGrass, kItemPacketGrassLong, kItemPacketSand, kItemPacketSnow};
  constexpr int32_t kMoreColour = 6;  // kLeafColourNames, purple

  std::array<bool, kStarMenuLeaves> taken{};
  std::array<const uiStarMenuItemRecord_s*, packets::kBaseCount> ofBase{};
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    const uiStarMenuItemRecord_s& record = game.records[leaf];
    taken[leaf] = record.item != 0;
    if (const auto base = std::ranges::find(kBaseItems, record.item); base != kBaseItems.end()) {
      ofBase[static_cast<size_t>(base - kBaseItems.begin())] = &record;
    }
  }
  const std::vector<const packets::Packet*> owned = packets::OwnedPackets();
  const packets::RingPage ring = packets::LayOutRing(owned, taken, page);

  uiStarMenuItems_s items = game;
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    const packets::Packet* const packet = ring.packets[leaf];
    if (packet == nullptr) {
      if (!ring.showsGames) {
        items.records[leaf] = {};
      }
      continue;
    }
    const uiStarMenuItemRecord_s* const base = ofBase[static_cast<size_t>(packet->base)];
    uiStarMenuItemRecord_s& record = items.records[leaf];
    record = base != nullptr ? *base : uiStarMenuItemRecord_s{};
    record.item = kItemMorePackets + packet->surface;
    std::string why;
    if (const std::string icon = packet->icon.empty() ? std::string() : modding::GameTextureOf(packet->icon, &why); !icon.empty()) {
      asset::statsCommonGetStatsAidFromTag(icon.c_str(), record.texture);
    }
  }
  if (ring.moreLeaf) {
    uiStarMenuItemRecord_s& record = items.records[*ring.moreLeaf];
    record = {};
    record.item = kItemMorePackets;
    record.colour = kMoreColour;
    game::gameAssetRefGetAid("packetsIcon", record.texture);
  }
  return items;
}

// The ring built from its items. Per leaf: whether its item is enabled, its colour, text, gamer tag, new and hint marks,
// item, enable state and icon. Then the front end's save texts and the top text, and with changeFocus the selection
// (wantedLeaf when not 0, else leaf 1 when enabled, else the first enabled leaf; the tool ring takes leaf 1 while player
// stat 9074 says so) written and the pointer turned to it.
void MeBuildRing(uiStarMenu_s* self, const uiStarMenuItems_s* items, uint32_t wantedLeaf, uint32_t changeFocus) {
  uint32_t firstEnabled = kNoLeaf;
  uint32_t focusLeaf = kNoLeaf;
  uiTextBuffer()[0] = 0;
  if (wantedLeaf != 0) {
    focusLeaf = wantedLeaf;
  }
  const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
  const uint32_t permissions = player != nullptr ? player->permissions : 0u;
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    uiXuiHandle* slot = &self->leafButtons[leaf];
    const uiStarMenuItemRecord_s* record = &items->records[leaf];
    uiXuiButton_s* button = ButtonObject(*slot);
    const int32_t item = record->item;
    uiStarMenuLeafBuild_s b{self, items, leaf, record, item, button, permissions};
    const uint32_t enabled = MeLeafItemEnabled(b);

    StarMenu___MeSetLeafColour(self, leaf, static_cast<uint32_t>(record->colour));
    if (item == 27) {
      XuiClass_Scene___MeSetProperty(SceneOf(self), *slot, u"Visual", u"leaf_Button_For_Tag");
      CXuiControl__AttachVisual(slot);
    }
    self->textIsHtml[leaf] = 0;
    if (enabled != 0) {
      if (firstEnabled == kNoLeaf || leaf == 1) {
        firstEnabled = leaf;
      }
      if (focusLeaf == kNoLeaf || (leaf == 1 && wantedLeaf == 0)) {
        focusLeaf = leaf;
      }
    }
    const uint32_t showText = MeSetLeafText(b, enabled);
    if (self->type == kStarMenuPause && self->scene.scene.childScene == kNone && enabled != 0) {
      MeCopyLeafDescription(b);
    }
    MeShowShopUser(b, slot);

    // The visual's "text" child, shown when the leaf's text asked for it (which also marks the menu).
    uiXuiHandle child = 0;
    if (showText != 0) {
      self->showNewBackground = 1;
    }
    uiXuiElementGetChildById(ControlVisual(&button->impl.handle), u"text", &child);
    XuiElementSetShow(child, showText);

    MeShowItemMarks(b, enabled);
    button->unknown_20C = static_cast<uint32_t>(item);
    entity::XuiControlSetEnable(button->impl.handle, enabled);
    entity::XuiControlSetEnable(self->leaves[leaf], enabled);
    MeSetLeafIcon(b, *slot, enabled);
  }

  const char* locText = items->locText.c_str();
  if (self->type == kStarMenuFrontend) {
    struct uiStarMenuSaveText_s {
      char16_t* field;
      const char* key;
    };
    const uiStarMenuSaveText_s texts[] = {
        {self->saveDescription, "SaveGameDescription"},
        {self->saveDescriptionInvalid, "SaveGameDescriptionInvalid"},
        {self->saveDescriptionCorrupt, "SaveGameDescriptionCOrrupt"},
    };
    for (const uiStarMenuSaveText_s& text : texts) {
      libcmt::wcsncpy_s(text.field, kStarMenuSaveTextChars, uiLocTextGetText(locText, kStarMenuSection, text.key), kStarMenuSaveTextChars - 1);
    }
  }
  if (self->hasTopText != 0) {
    uiXuiTextElementSetText(self->topText, uiLocTextGetText(locText, kStarMenuSection, items->topText.c_str()));
  }
  MeLayOutPauseRing(self, items);
  MeLayOutGardenSelectRing(self);

  bool leafOneFirst = false;
  if (self->type == kStarMenuAvatar) {
    player::playerInst_s* current = player::playerInstGetCurrentPlayer();
    if (current != nullptr) {
      uiStarMenuQueryMsg_s msg{};
      obj::objMsgInit(&msg.head, kMsgQueryPlayerStat);
      msg.answer = 0;
      msg.value = kStatCanFocus;
      player::playerInstSendMessage(current, &msg);
      leafOneFirst = msg.answer != 0;
    }
  }
  uint32_t selected = 1;
  if (!leafOneFirst) {
    if (focusLeaf != kNoLeaf) {
      selected = focusLeaf;
    } else if (firstEnabled != kNoLeaf) {
      selected = firstEnabled;
    }
  }
  if (changeFocus != 0) {
    self->selected = selected;
    StarMenu___MePointSelectionLeafAtSelectedLeaf(self);
    const uint32_t leaf = self->selected;
    float roll = 0.0f;
    if (leaf <= 7) {
      roll = StarMenu__LeafFactor(self, leaf, kQuarterTurn);
    }
    ml::mlQuat rotation;
    d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, roll);
    uiXuiElementSetRotation(self->btnSelection, &rotation);
  }
}

}  // namespace

// StarMenu::_MeUpdateInterfaceWithItems(this, itemsAid, wantedLeaf, changeFocus): the ring built from its items asset
// (MeBuildRing), the asset open meanwhile. Returns 1.
uint32_t StarMenu___MeUpdateInterfaceWithItems(uiStarMenu_s* self, const uint8_t* itemsAid, uint32_t wantedLeaf, uint32_t changeFocus) {
  const auto* items = static_cast<const uiStarMenuItems_s*>(asset::assetManOpen_821D1CD0(itemsAid));
  MeBuildRing(self, items, wantedLeaf, changeFocus);
  asset::assetManCloseUnitX(asset::meFindUnitByData(items));
  return 1;
}
DETIP_NATIVE(sub_82638960, StarMenu___MeUpdateInterfaceWithItems);

// StarMenu::OnInit(this, init): the menu pad pushed for the first menu, the eight leaves and their buttons found (each
// with nothing to free, input on), the selection, texts and bubbles found and emptied, the selection button repeating
// every 0.05 s; then the menu set up by its type: the journal ring's (built from its page, journal back on with pages
// behind, the pause scene object marked, the selection text grown to 1.2), the front end's, the pause menu's, or a ring
// built for its target without journal back. The rings but the front end, the journal and the pause menu hold the
// credits scene and show the player's level (9999 for the guest in the host's garden). The ui game counts one more
// star menu. Returns 1.
uint32_t StarMenu__OnInit(uiStarMenu_s* self, const uiStarMenuInit_s* init) {
  uiXuiHandle found = 0;
  uiXuiHandle levelControl = 0;
  const uint32_t users = g_padUsers;
  uiTextBuffer()[0] = 0;
  uint32_t count = users;
  if (users == 0) {
    pad::padInfoInit(&g_pad, 3, 1);
    pad::padInfoSetPlayer(g_pad, uiSystemInstGetUserIndex());
    pad::padManagerPush(g_pad, "StarMenu pad");
    count = g_padUsers;
  }
  g_padUsers = count + 1;

  const uiXuiHandle handle = self->scene.scene.handle;
  char16_t* text = uiTextBuffer();
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    self->leafIcons[leaf] = nullptr;
    self->canFreeIcon[leaf] = 1;
    self->textIsHtml[leaf] = 0;
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"leaf_%d", leaf);
    uiXuiElementGetChildById(handle, text, &self->leaves[leaf]);
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"leafbutton_%d", leaf);
    uiXuiElementGetChildById(handle, text, &self->leafButtons[leaf]);
    uiXuiButton_s* button = ButtonObject(self->leafButtons[leaf]);
    uiXuiElementEnableInput(button->impl.handle, 1);
  }
  uiXuiElementGetChildById(handle, u"control_Dummy", &self->dummyControl);
  uiXuiElementGetChildById(handle, u"button_Selection", &self->btnSelection);
  uiXuiElementGetChildById(handle, u"text_Selection", &self->selectedLeafText);
  uiXuiElementGetChildById(handle, u"control_TopText", &self->topControl);
  uiXuiElementGetChildById(handle, u"control_BottomText", &self->bottomControl);
  uiXuiElementGetChildById(handle, u"control_BottomLeftText", &self->bottomLeftControl);
  uiXuiElementGetChildById(handle, u"text_TopText", &self->topText);
  uiXuiElementGetChildById(handle, u"text_BottomText", &self->bottomText);
  uiXuiElementGetChildById(handle, u"text_BottomLeftText", &self->bottomLeftText);
  uiXuiElementGetChildById(handle, u"text_TopTextHtml", &found);
  self->topBubble = XuiClass_SpeechBubble__GetObjectFromHandle(found);
  uiXuiElementGetChildById(handle, u"text_BottomTextHtml", &found);
  self->bottomBubble = XuiClass_SpeechBubble__GetObjectFromHandle(found);
  self->hasTopText = 0;
  XuiElementSetShow(self->topControl, 0);
  XuiElementSetShow(self->bottomControl, 0);
  XuiElementSetShow(self->topText, 0);
  uiXuiTextElementSetText(self->topText, u"");
  XuiElementSetShow(self->topBubble->impl.handle, 0);
  XuiClass_SpeechBubble__SetSpeechText(self->topBubble, u"");
  XuiElementSetShow(self->bottomText, 0);
  uiXuiTextElementSetText(self->bottomText, u"");
  XuiElementSetShow(self->bottomBubble->impl.handle, 0);
  XuiClass_SpeechBubble__SetSpeechText(self->bottomBubble, u"");
  self->showsHtmlText = 0;
  XuiElementSetShow(self->bottomLeftControl, 0);
  XuiElementSetShow(self->bottomLeftText, 0);
  uiXuiTextElementSetText(self->bottomLeftText, u"");
  uiXuiButton_s* selection = ButtonObject(self->btnSelection);
  selection->holdTime = kButtonRepeat;
  uiXuiElementEnableInput(selection->impl.handle, 1);

  const int32_t type = init->type;
  self->interfaceSelection = 0;
  self->type = type;
  if (type == kStarMenuJournal) {
    auto* page = static_cast<entity::scenecontrol::entitySceneControlPinataJournalPage_s*>(init->data.get());
    self->journalPage = page;
    self->journalEnabled = static_cast<int32_t>(page->enable);
    StarMenu___MeRefreshOrBuildMenu(self, nullptr, static_cast<uint32_t>(page->index1), 1);
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityJournalBack, self->journalPage->depth > 0 ? 1u : 0u);
    MarkPauseScene(self);
    const ml::mlVec scale{kSelectionScale, kSelectionScale, 1.0f};
    CXuiElement__SetScale(&self->selectedLeafText, &scale);
  } else if (type == kStarMenuFrontend) {
    StarMenu___MeSetupFrontend(self, init->data.get(), init->mode, init->title, init->slot, init->list.get(), init->selection);
  } else if (type == kStarMenuPause) {
    StarMenu___MeSetupPause(self, init->pauseMode);
  } else {
    StarMenu___MeRefreshOrBuildMenu(self, static_cast<avatarInst_s*>(init->data.get()), 0, 1);
    XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityJournalBack, 0);
  }

  const int32_t shownType = self->type;
  const bool showsLevel = shownType == kStarMenuAvatar || shownType == kStarMenuVillage || shownType == kStarMenuCompetition || shownType == kStarMenuPacket || shownType == kStarMenuBags;
  if (showsLevel) {
    uiGameShowCredits(self->scene.localPlayer);
    self->heldPopup = 1;
  }
  uiXuiElementGetChildById(handle, u"player_level", &levelControl);
  const uint32_t levelType = static_cast<uint32_t>(self->type);
  if (levelType == 0 || levelType == 2 || levelType == 3 || levelType == 6 || levelType == kStarMenuBags) {
    found = 0;
    uiXuiElementGetChildById(levelControl, u"text_level", &found);
    const player::playerInst_s* player = player::playerInstGetCurrentPlayer();
    if (player == nullptr) {
      uiXuiTextElementSetText(found, u"");
    } else {
      const uint32_t level = GuestInHostGarden(player) ? kMaxLevel : player->level;
      gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", level);
      uiXuiTextElementSetText(found, text);
    }
  } else if (levelType <= 6) {
    XuiElementSetShow(levelControl, 0);
  }

  self->hintShown = 0;
  self->talking = static_cast<int32_t>(init->talking);
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    *uiGameCanDoGetCount(set, 220) += 1;
    *uiGameCanDoGetCount(set, 244) += 1;
  }
  return 1;
}
DETIP_NATIVE(sub_82635810, StarMenu__OnInit);

// The menu pad every open star menu shares, whose stick StarMenu::_MeCheckPadSelection reads (0x83E9A1F0, read inline
// by the original).
pad::padInfo_s* uiStarMenuGetPad() {
  return g_pad;
}

// StarMenu::OnDestroy(this): the menu pad popped and released with the last menu; the ui game counts one star menu
// fewer; the credits scene let go; the cursor's item menu told it closed and an animal or helper target that it lost
// the player's focus; the activity of the rings that set it cleared, the front end's save game, blur and guide texture
// let go, or the pause menu cleaned up; the leaf icons the menu opened closed; a helper's give money control released;
// and the menu taken off the guide's hint list.
void StarMenu__OnDestroy(uiStarMenu_s* self) {
  if (g_pcSettingsRing == self) {
    g_pcSettingsRing = nullptr;
  }
  const uint32_t users = g_padUsers - 1;
  g_padUsers = users;
  if (users == 0) {
    pad::padManagerPop(g_pad);
    pad::padInfoRelease(g_pad);
    g_pad = nullptr;
  }
  const int32_t set = uiGameCanDoGetCurrentSet();
  if (set == 0 || set == 1) {
    int32_t* starMenus = uiGameCanDoGetCount(set, 220);
    if (*starMenus > 0) {
      *starMenus -= 1;
    }
    int32_t* menus = uiGameCanDoGetCount(set, 244);
    if (*menus > 0) {
      *menus -= 1;
    }
  }
  if (self->heldPopup != 0) {
    uiGameCloseCredits();
    self->heldPopup = 0;
  }
  if (self->talking != 0) {
    // Stage 1 passes the menu's id first and the target second; the native declaration has (item, menu).
    support::supportPinataMsg_Send_CursorItemMenuHasClosed(self->target, self->scene.scene.id);
  }
  avatarInst_s* target = self->target;
  self->talking = 0;
  if (target != nullptr) {
    const uint32_t kind = target->_pinata.tagClass;
    if (kind == kKindAnimal || kind == kKindHelper) {
      support::supportPinataMsg_Send_PlayerFocused(target, nullptr);
    }
  }
  switch (static_cast<uint32_t>(self->type)) {
    case 0:
    case 2:
    case 3:
    case 6:
    case kStarMenuBags:
      support::supportPinataMsg_Send_SetPlayerActivity(kActivityStarMenu, 0);
      break;
    case 4:
      StarMenu___MeFrontendCleanUpSaveGame(self);
      if (self->noNested != 0 && self->type != kStarMenuFrontend) {
        self->blurEffect->holdForever = 0;
        self->blurEffect = nullptr;
      }
      if (self->scene.scene.rendersToTexture != 0 && self->guideOnClose == 0) {
        entity::entityAvatarPinataSignpostReleaseTexture(reinterpret_cast<avatarInst_s*>(self->scene.scene.owner.get()), self->scene.scene.dbTexture.get());
      }
      break;
    case 5:
      StarMenu___MePauseCleanUp(self);
      break;
    default:
      break;
  }
  for (uint32_t leaf = 0; leaf < kStarMenuLeaves; ++leaf) {
    const void* data = self->leafIcons[leaf];
    if (data == nullptr) {
      continue;
    }
    if (self->canFreeIcon[leaf] != 0) {
      asset::assetManCloseUnitX(asset::meFindUnitByData(data));
    }
    self->leafIcons[leaf] = nullptr;
    self->canFreeIcon[leaf] = 0;
  }
  if (self->giveMoneyPending != 0 && self->target != nullptr) {
    support::supportPinataActorInteractionNetSyncSendReleaseControl(self->target, 0);
  }
  if (self->hintShown != 0) {
    RemoveFromHintList(self);
  }
}
DETIP_NATIVE(sub_82635EA0, StarMenu__OnDestroy);

namespace {

// Native only: the ring of packets with the mods' built, at the page the menu is on (its interfaceSelection, which only the
// avatar's and the journal's rings use otherwise).
void BuildPacketRing(uiStarMenu_s* self, uint32_t wantedLeaf, uint32_t changeFocus) {
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(kNamePacket, aid);
  const auto* const game = static_cast<const uiStarMenuItems_s*>(asset::assetManOpen_821D1CD0(aid));
  const uiStarMenuItems_s items = PacketRingItems(*game, self->interfaceSelection);
  asset::assetManCloseUnitX(asset::meFindUnitByData(game));
  MeBuildRing(self, &items, wantedLeaf, changeFocus);
}

}  // namespace

// StarMenu::_MeRefreshOrBuildMenu(this, target, wantedLeaf, changeFocus): the interface of the menu's type built: the
// avatar's (for the target), the journal page's, the village's, the competition's (for the target), the front end
// menus' own, the packets', or native only the bags'. Each but the journal's and the front end's marks the player busy in the menu (activity
// 7) when it takes the focus.
void StarMenu___MeRefreshOrBuildMenu(uiStarMenu_s* self, avatarInst_s* target, uint32_t wantedLeaf, uint32_t changeFocus) {
  const cheats::ShopsOpen shops(self->type == kStarMenuAvatar || self->type == kStarMenuVillage);  // native only: the cheat Unlock All Shops
  switch (static_cast<uint32_t>(self->type)) {
    case 0:
      StarMenu___MeUpdateInterfaceForAvatar(self, target, wantedLeaf, self->interfaceSelection, changeFocus);
      break;
    case 1: {
      if (changeFocus == 0) {
        return;
      }
      const entity::scenecontrol::entitySceneControlPinataJournalPage_s* page = self->journalPage;
      const uint32_t selection = self->interfaceSelection;
      self->target = nullptr;
      self->interfaceParam = selection;
      char name[128];
      uint8_t aid[asset::kAidSize];
      asset::assetIdPrintf(name, "aid_misc_pinata_ui_journal_%s", StarMenuJournalPageSuffix(static_cast<uint32_t>(page->section)));
      asset::statsCommonGetStatsAidFromTag(name, aid);
      StarMenu___MeUpdateInterfaceWithItems(self, aid, wantedLeaf, 1);
      return;
    }
    case 2:
      BuildNamed(self, kNameVillage, wantedLeaf, changeFocus);
      break;
    case 3:
      self->target = target;
      BuildNamed(self, kNameCompetition, wantedLeaf, changeFocus);
      break;
    case 4:
    case 5: {
      char* name = uiNameBuffer();
      libcmt::sprintf_s(name, kUiTextBufferSize, "%s%s", "frontendStarMenu", StarMenuFrontendMenuSuffix(self->frontendMenu));
      BuildNamed(self, name, 0, changeFocus);
      return;
    }
    case 6:
      if (modding::packets::OwnedPackets().empty()) {
        BuildNamed(self, kNamePacket, wantedLeaf, changeFocus);
      } else {
        BuildPacketRing(self, wantedLeaf, changeFocus);
      }
      break;
    case kStarMenuBags:
      MeBuildRing(self, &BagsRingItems(), wantedLeaf, changeFocus);
      break;
    default:
      return;
  }
  if (changeFocus != 0) {
    support::supportPinataMsg_Send_SetPlayerActivity(kActivityStarMenu, 1);
  }
}
DETIP_NATIVE(sub_82636138, StarMenu___MeRefreshOrBuildMenu);

// StarMenu::_MeUpdateHintFlag(this): while the guide's story list is on, the story may act, the menu shows and has its
// render target, the ui user's session key is in no shop and the player is not in activity 8, a leaf whose hint
// background shows puts the menu on the guide's hint list (once); otherwise it comes off. Retail quirk: a session key
// found in the first nine shops skips the leaves.
void StarMenu___MeUpdateHintFlag(uiStarMenu_s* self) {
  uiSystemPinataState_s* state = uiSystemPinataGetState();
  bool hinted = false;
  if (state->guideFlag != 0 && support::supportPinataScriptCanStoryAct() != 0 && uiXuiElementIsShown(self->scene.scene.handle) != 0 && self->scene.scene.hasRenderTarget != 0) {
    const uint32_t user = uiSystemInstGetUserIndex();
    const uint32_t key = live::liveUserIsSignedIn(user) != 0 ? live::liveUserGroupGetSessionKey(user, 0) : kNone;
    bool inShop = false;
    const uint8_t* shops = garden::gardenMainGetSettings();
    for (uint32_t shop = 0; shop < 9; ++shop) {
      if (static_cast<int8_t>(shops[shop]) == static_cast<int8_t>(key)) {
        inShop = true;
        break;
      }
    }
    if (!inShop && support::supportPinataMsg_Send_QueryPlayerActivity() != 8) {
      for (uint32_t leaf = 0; leaf < kStarMenuLeaves && !hinted; ++leaf) {
        const uiXuiButton_s* button = ButtonObject(self->leafButtons[leaf]);
        if (uiXuiControlIsEnabled(button->impl.handle) == 0) {
          continue;
        }
        uiXuiHandle hint = 0;
        uiXuiHandle visual = 0;
        if (uiXuiControlGetVisual(button->impl.handle, &visual) < 0) {
          continue;
        }
        uiXuiElementGetChildById(visual, u"hintBackground", &hint);
        if (uiXuiElementIsShown(hint) != 0) {
          hinted = true;
        }
      }
    }
  }
  if (hinted) {
    if (self->hintShown == 0) {
      const uint32_t handle = self->scene.scene.id;
      ds::dsList2InsertAndSetBlock(&state->guideAlerts, &handle);
      state->guideRefresh = 1;
      self->hintShown = 1;
    }
    return;
  }
  if (self->hintShown == 0) {
    return;
  }
  const uint32_t handle = self->scene.scene.id;
  uint8_t* end = state->guideAlerts.top.get();
  for (uint8_t* entry = state->guideAlerts.base.get(); entry < end; entry += sizeof(uint32_t)) {
    if (*reinterpret_cast<const uint32_t*>(entry) == handle) {
      ds::dsList2RemoveBlock(&state->guideAlerts, entry);
      state->guideRefresh = 1;
      break;
    }
  }
  self->hintShown = 0;
}
DETIP_NATIVE(sub_8263A5F8, StarMenu___MeUpdateHintFlag);

// StarMenu::_MeUpdateInterfaceForAvatar(this, target, wantedLeaf, param, changeFocus): the interface for what the cursor
// points at (none in the avatar and journal rings once stat 9074 is set): with no parameter the cursor's sub garden or
// no selection borders while it cannot open tools in modes 6 and 7, or the sub garden's; else by the target's kind: a
// cocoon, an injured, baby or grown animal, the harvester or another helper, a home, a crate item, a tree or plant, or
// anything else. Returns 1.
uint32_t StarMenu___MeUpdateInterfaceForAvatar(uiStarMenu_s* self, avatarInst_s* target, uint32_t wantedLeaf, uint32_t param, uint32_t changeFocus) {
  const int32_t type = self->type;
  self->interfaceParam = param;
  self->target = target;
  if (type == kStarMenuAvatar || type == kStarMenuJournal) {
    if (support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCanFocus, player::playerInstGetCurrentPlayer()) != 0) {
      self->target = nullptr;
    }
  }
  cursor::cursorInst_s* cursor = reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
  const char* name = nullptr;
  if (param == 0) {
    const app::appScene_s* scene = self->scene.scene.system->scene;
    if (cursor::cursorInstCanOpenTools(cursor) == 0 && cursor->wantedMode >= 6 && cursor->wantedMode <= 7) {
      name = support::supportSceneIsThisASubGardenScene(scene) != 0 ? kInterfaceSubGardenBorder : kInterfaceNoSelectionBorder;
    } else if (support::supportSceneIsThisASubGardenScene(scene) != 0) {
      name = kInterfaceSubGarden;
    }
  }
  if (name == nullptr) {
    avatarInst_s* avatar = self->target;
    if (avatar == nullptr) {
      name = kInterfaceNoSelection;
    } else {
      switch (avatar->_pinata.tagClass) {
        case kKindAnimal:
          if (pinataactor::pinataactorAccessoryHasAccessory(avatar, kTagAccessoryCocoon) != 0) {
            name = kInterfaceCocoon;
          } else if (!(pinatajuice::JuiceOf(avatar)->health >= 1.0f)) {
            name = kInterfaceAnimalInjured;
          } else {
            const float age = support::supportPinataMsg_Send_GetAge(avatar);
            name = !(age >= 0.5f) ? kInterfaceAnimalBaby : kInterfaceAnimal;
          }
          break;
        case kKindHelper:
          name = avatar->_pinata.tag == kTagHarvester ? kInterfaceHelperHarvester : kInterfaceHelper;
          break;
        case kKindHome:
          name = kInterfaceHome;
          break;
        case kKindCrateItem:
          name = kInterfaceCrate;
          break;
        case kKindTreePlant:
        case kKindTreePlant2:
          name = kInterfaceTreePlant;
          break;
        default:
          name = kInterfaceGeneric;
          break;
      }
    }
  }
  uint8_t aid[asset::kAidSize];
  game::gameAssetRefGetAid(name, aid);
  StarMenu___MeUpdateInterfaceWithItems(self, aid, wantedLeaf, changeFocus);
  return 1;
}
DETIP_NATIVE(sub_8263A7D8, StarMenu___MeUpdateInterfaceForAvatar);

// StarMenu::OnTick(this, seconds): the pad selection checked; the journal back button on once the page enables it; the
// front end ticked; then whichever wait is on: a rename (the command back once it ends), a helper's give money (started
// once its money level is known, else dropped when there is none), the sack alert (once viewed: the crate sent stat told
// to the crate or its host, A and B back, the menu closed) or the give money alert (once viewed: A and B back, the menu
// closed). A save countdown closes the menu and saves at its end; the hint flag updated.
void StarMenu__OnTick(uiStarMenu_s* self, float seconds) {
  StarMenu___MeCheckPadSelection(self);
  const entity::scenecontrol::entitySceneControlPinataJournalPage_s* page = self->journalPage;
  if (page != nullptr) {
    const int32_t enabled = static_cast<int32_t>(page->enable);
    if (self->journalEnabled != enabled) {
      self->journalEnabled = enabled;
      if (enabled != 0) {
        XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityCommand, 1);
      }
    }
  }
  if (self->type == kStarMenuFrontend) {
    StarMenu___MeFrontendTick(self, seconds);
  }

  bool close = false;
  if (self->commandHeld != 0) {
    avatarInst_s* target = self->target;
    if (target == nullptr || uiGameAvatarRenameTick(target) != 0) {
      self->commandHeld = 0;
      XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityCommand, 1);
    }
  } else if (self->giveMoneyPending != 0) {
    avatarInst_s* target = self->target;
    // Retail quirk: the money level's address (the juice's interaction control) is tested for null, not the juice.
    const pinatajuice::pinatajuiceInst_s* juice = target != nullptr ? pinatajuice::JuiceOf(target) : nullptr;
    const pinatajuice::pinatajuiceInteractionEntry_s* level = juice != nullptr ? &juice->interactionCtrl.entries[0] : nullptr;
    if (level != nullptr && static_cast<int8_t>(level->key) == -1) {
      self->giveMoney = static_cast<int32_t>(support::supportPinataHelperGiveMoneyStart(target, 0));
      self->giveMoneyPending = 0;
    } else if (level == nullptr || level->value == 0) {
      self->helperPending = 0;
      self->giveMoneyPending = 0;
    }
  } else if (self->sackEvent != -1) {
    if (uiGameAlertCheckViewed(static_cast<uint32_t>(self->sackEvent)) != 0) {
      const bool sent = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCrateSent, player::playerInstGetCurrentPlayer()) != 0 || support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCrateSentToHost, player::playerInstGetCurrentPlayer()) != 0;
      if (sent && self->target != nullptr) {
        if (live::liveSessionInstIsClient(0) == 0) {
          const uint32_t value = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCrateSentToHost, player::playerInstGetCurrentPlayer());
          obj::objInst_s* target = &self->target->objectInstance;
          uiStarMenuQueryMsg_s msg{};
          obj::objMsgInit(&msg.head, kMsgCrateSent);
          msg.value = value;
          target->func->message(target, &msg.head);
        } else {
          const uint32_t value = support::supportPinataMsg_Send_QueryPlayerStatForPlayer(kStatCrateSentToHost, player::playerInstGetCurrentPlayer());
          pinataactor::pinataactorNetSyncSendFlagToHost(self->target, value);
        }
      }
      XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityA, 1);
      XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityB, 1);
      self->sackEvent = -1;
      close = true;
    }
  } else if (self->giveMoney != -1) {
    if (uiGameAlertCheckViewed(static_cast<uint32_t>(self->giveMoney)) != 0) {
      XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityA, 1);
      XuiClass_Scene_Pinata__ModifyAbility(PinataOf(self), kAbilityB, 1);
      self->giveMoney = -1;
      self->helperPending = 0;
      close = true;
    }
  }
  if (close) {
    XuiClass_Scene__Close(SceneOf(self));
  }

  const int32_t countdown = self->autoSaveCountdown;
  if (countdown > 0) {
    self->autoSaveCountdown = countdown - 1;
    if (countdown - 1 == 0) {
      XuiClass_Scene__Close(SceneOf(self));
      support::supportPinataSaveGameAutoSaveToDefaultSpot(1, 1, 0, 0);
    }
  }
  StarMenu___MeUpdateHintFlag(self);
}
DETIP_NATIVE(sub_8263AEF8, StarMenu__OnTick);

// StarMenu::OnPressing(this, handle, key): with an alert pending every key passes (0); A (0x5800) is taken unless the
// selected leaf is enabled and shown, and only while the menu has the focus; B, X, Y, the right shoulder and the back
// button pass; start closes the idle pause menu and is taken; any other key is taken while the menu has the focus.
uint32_t StarMenu__OnPressing(uiStarMenu_s* self, [[maybe_unused]] uiXuiHandle handle, uint32_t key) {
  if (self->sackEvent != -1 || self->giveMoney != -1 || self->cashPip != -1) {
    return 0;
  }
  const uint32_t index = key - 0x5800;
  if (index > 21) {
    return FocusTop(self) == self->scene.scene.id ? 1u : 0u;
  }
  switch (index) {
    case 0: {
      if (FocusTop(self) != self->scene.scene.id) {
        return 0;
      }
      const uint32_t leaf = self->selected;
      if (leaf == kNoLeaf) {
        return 1;
      }
      const uiXuiButton_s* button = ButtonObject(LeafButton(self, leaf));
      if (uiXuiControlIsEnabled(button->impl.handle) == 0) {
        return 1;
      }
      if (uiXuiElementIsShown(button->impl.handle) == 0) {
        return 1;
      }
      return 0;
    }
    case 1:
    case 2:
    case 3:
    case 17:
    case 21:
      return 0;
    case 20:
      if (self->type == kStarMenuPause && self->scene.scene.state == 0) {
        XuiClass_Scene__Close(SceneOf(self));
      }
      return 1;
    default:
      return FocusTop(self) == self->scene.scene.id ? 1u : 0u;
  }
}
DETIP_NATIVE(sub_8263B320, StarMenu__OnPressing);

// StarMenu::_MeOpenService(this, service): the service's store asked for the host: a shop opens in the garden (as a
// request to the host for a networked client, unless it is the garden shop 8), when it is free or the garden shop, the
// menu's focus handed to the shop; when the shop cannot open, the focus goes to the dummy control. A service scene
// opens nested (scene 87) with the menu's id, user, owner and the service.
void StarMenu___MeOpenService(uiStarMenu_s* self, uint32_t service) {
  const cheats::ShopsOpen shops(true);  // native only: the cheat Unlock All Shops
  uint32_t shop = 0;
  uint32_t scene = 0;
  support::supportPinataScript_meQueryStorePair(service, player::playerMainGetHost(), &shop, &scene);
  if (shop != 0) {
    if (live::liveSessionInstIsClient(0) != 0 && service != 8) {
      self->shopId = service;
      self->shopPending = 1;
      support::supportPinataServiceNetSyncRequestUseService(service);
      return;
    }
    if (garden::gardenMainGetSettings()[service] == 254 || service == 8) {
      uiXuiScene_s* own = SceneOf(self);
      XuiFocusManager___MeRemoveHandle(own->system->focusManager, own->id);
      self->shopAway = 1;
      own->focusGiven = 0;
      cursor::cursorInst_s* cursor = TopGardenCursor();
      if (garden::gardenShopOpenShop(TopGarden(), cursor, static_cast<int32_t>(service), 0, own->id, nullptr) != 0) {
        return;
      }
    }
    uiXuiElementSetFocus(self->dummyControl, self->scene.scene.user);
    return;
  }
  if (scene == 0) {
    return;
  }
  struct uiStarMenuServiceInit_s {
    uint32_t unknown_00;
    uint32_t service;
  };
  uiStarMenuServiceInit_s serviceBlock{0, service};
  uiXuiSceneCreateInit_s init{};
  init.owner = self->scene.scene.owner;
  init.parent = self->scene.scene.id;
  init.user = self->scene.scene.user;
  init.data = &serviceBlock;
  init.rendersToTexture = 0;
  uiXuiHandle out = 0;
  const uint32_t created = XuiSystem_c__CreateScene(self->scene.scene.system, 87, &out, &init, 0, 0);
  XuiClass_Scene__NavigateToScene(SceneOf(self), created);
}
DETIP_NATIVE(sub_8263B810, StarMenu___MeOpenService);

// StarMenu::_MeMapPadStickToLeaf(this, stick): the leaf the stick points at, the selection pointer turned to it; the
// selected leaf while the stick is in its dead zone (0.1) or moved back from where it was.
uint32_t StarMenu___MeMapPadStickToLeaf(uiStarMenu_s* self, const ml::mlVec2* stick) {
  const float x = stick->x;
  const float y = stick->y;
  const float length = std::sqrt(x * x + y * y);
  if (length < kStickDeadZone) {
    return self->selected;
  }
  const float py = self->stickPrevious.y;
  const float previous = std::sqrt(self->stickPrevious.x * self->stickPrevious.x + py * py) - kStickHysteresis;
  if (length < previous) {
    return self->selected;
  }
  float angle = 0.0f;
  if (!(x == 0.0f && y == 0.0f)) {
    angle = math::mathATan2(y, x);
  }
  // The angle from straight up, wrapped into [0, 2 pi) the way the original rounds it: turns minus their nearest whole.
  const float turns = (angle - ml::kHalfPi) * ml::kInverseTwoPi;
  const float whole = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(turns) - kAlmostHalf));
  const float wrapped = ml::kTwoPi - static_cast<float>((static_cast<double>(turns) - static_cast<double>(whole)) * kTwoPiDouble);
  uint32_t leaf = 1;
  for (const uiStarMenuLeafSector_s& sector : kLeafSectors) {
    if (wrapped > sector.above) {
      leaf = sector.leaf;
    }
  }
  float roll = 0.0f;
  if (wrapped > kLastSector) {
    leaf = 1;
    roll = StarMenu__LeafFactor(self, leaf, kQuarterTurn);
  } else if (leaf <= 7) {
    roll = StarMenu__LeafFactor(self, leaf, kQuarterTurn);
  }
  ml::mlQuat rotation;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, roll);
  uiXuiElementSetRotation(self->btnSelection, &rotation);
  return leaf;
}
DETIP_NATIVE(sub_8263B9B8, StarMenu___MeMapPadStickToLeaf);

// StarMenu::_MePointSelectionLeafAtSelectedLeaf(this): the selected leaf's text put where it shows: an enabled leaf's
// own text (a front end save slot leaf its slot's description), nothing for a disabled one. Without the top text it
// goes on the selection text; the pause menu's top level shows the leaf's description on top and the text below; the
// others show the text below in its html bubble or as plain text.
void StarMenu___MePointSelectionLeafAtSelectedLeaf(uiStarMenu_s* self) {
  const uiXuiHandle button = LeafButton(self, self->selected);
  const char16_t* text = nullptr;
  if (uiXuiControlIsEnabled(button) == 0) {
    text = u"";
  } else {
    const int32_t type = self->type;
    if (type == kStarMenuFrontend || type == kStarMenuPause) {
      const uint32_t leaf = self->selected;
      const uiXuiButton_s* leafButton = ButtonObject(LeafButton(self, leaf));
      if (static_cast<int32_t>(leafButton->unknown_20C) == kItemSaveSlot && self->saveMode == 6) {
        const uint32_t slot = StarMenu___MeFrontendMapLeafToSaveGameSlot(self, leaf);
        if (slot < self->saveCount) {
          const ds::dsList2_s* slots = self->saveList;
          text = reinterpret_cast<const uiStarMenuSaveEntry_s*>(slots->base.get() + static_cast<uint32_t>(slots->blockSize) * slot)->description;
        }
      }
    }
    if (text == nullptr) {
      text = XuiControlGetText_8263C408(button);
    }
  }
  if (self->hasTopText == 0) {
    uiXuiTextElementSetText(self->selectedLeafText, text);
    return;
  }
  if (self->type == kStarMenuPause && self->scene.scene.childScene == kNone) {
    uiXuiButton_s* leafButton = ButtonObject(button);
    const char16_t* top = uiXuiButtonGetDescription(leafButton)->get();
    if (top == nullptr) {
      top = u"";
    }
    XuiClass_SpeechBubble__SetSpeechText(self->topBubble, top);
    uiXuiTextElementSetText(self->topText, u"");
    XuiClass_SpeechBubble__SetSpeechText(self->bottomBubble, text);
    uiXuiTextElementSetText(self->bottomText, u"");
    return;
  }
  uiXuiSpeechBubble_s* bubble = self->bottomBubble;
  const uint32_t selected = self->selected;
  if (selected < kStarMenuLeaves && self->textIsHtml[selected] != 0) {
    XuiClass_SpeechBubble__SetSpeechText(bubble, text);
    uiXuiTextElementSetText(self->bottomText, u"");
  } else {
    XuiClass_SpeechBubble__SetSpeechText(bubble, u"");
    uiXuiTextElementSetText(self->bottomText, text);
  }
}
DETIP_NATIVE(sub_8263BC50, StarMenu___MePointSelectionLeafAtSelectedLeaf);

// StarMenu::NotifyCrateCashFinished(this, result, amount): the crate cash pip closed. Accepted (1) with a crate: the
// host moves the cash between the player and the crate (a negative amount moves nothing) and sends the crate's money
// level; a client pays a positive amount it can afford and sends it as the level. Then by the result: 0 and 3 close the
// menu, 1 and 2 show it again; anything else does nothing.
void StarMenu__NotifyCrateCashFinished(uiStarMenu_s* self, uint32_t result, int32_t amount) {
  avatarInst_s* crate = self->target;
  self->cashPip = -1;
  if (crate != nullptr && result == 1) {
    if (live::liveSessionInstIsClient(0) == 0) {
      if (amount >= 0) {
        const entity::entityAvatarPinataCrateInst_s* part = entity::CrateOf(crate);
        const uint32_t cash = part->readOnlyCashLevel;
        const uint32_t moved = cash - part->cash + static_cast<uint32_t>(amount);
        player::playerInst_s* player = player::playerInstGetCurrentPlayer();
        const uint32_t balance = GuestInHostGarden(player) ? kMaxMoney : player->credits;
        player::playerCreditsSetBalance(player, balance - moved);
        entity::entityAvatarPinataCrateInstSetCash(self->target, cash + static_cast<uint32_t>(amount));
        entity::entityAvatarPinataCrateNetSyncSendMoneyLevel(self->target, 0);
      }
    } else if (amount > 0) {
      player::playerInst_s* player = player::playerInstGetCurrentPlayer();
      if (player::playerCreditsGetCanAfford(player, static_cast<uint32_t>(amount)) != 0) {
        player::playerCreditsDebit(player, static_cast<uint32_t>(amount));
        entity::entityAvatarPinataCrateNetSyncSendMoneyLevel(self->target, static_cast<uint32_t>(amount));
      }
    }
  } else if (result > 3) {
    return;
  }
  switch (result) {
    case 1:
    case 2:
      self->scene.scene.vtable->show(SceneOf(self));
      break;
    default:
      XuiClass_Scene__Close(SceneOf(self));
      break;
  }
}
DETIP_NATIVE(sub_8263C1C0, StarMenu__NotifyCrateCashFinished);

}  // namespace detip::native::ui
