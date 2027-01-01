// ui_xui_ingame_competition_judgeselection, native: JudgeSelection (scene 101), the screen where the players of a pinata
// show pick its judge from a scrolly list each (the AI and the slots without a player pick on a timer, a client asks
// the host), and AvatarFinder's scene (scene 6), which shares its source file. Its live message handler is in the
// leaderboard's file.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "core/native.h"
#include "core/native_alloc.h"
#include "game/actor/actor_mind_types.h"
#include "game/actor/actor_support.h"
#include "game/asset/asset.h"
#include "game/ds/ds_list2.h"
#include "game/entity/entity_mind/entity_mind_pincam/entity_mind_pincam_goal/entity_mind_pincam_goal_avatarcam.h"
#include "game/fx/fx.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/obj/obj.h"
#include "game/scene/scene_sfx.h"
#include "game/support/support_core.h"
#include "game/support/support_pinata_avatar.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ui {

// The judge list's callbacks are read by the scrolly list as its init block, the slot holder right after it, in both
// pointer modes.
static_assert(offsetof(uiScrollyListCallbacks_s, fill) == offsetof(uiXuiScrollyListInit_s, navigate) && offsetof(uiScrollyListCallbacks_s, finished) == offsetof(uiXuiScrollyListInit_s, finished) && offsetof(uiScrollyListCallbacks_s, select) == offsetof(uiXuiScrollyListInit_s, select));
static_assert(offsetof(uiScrollyListCallbacks_s, hasUser) == offsetof(uiXuiScrollyListInit_s, takesFocus) && offsetof(uiScrollyListCallbacks_s, showLabel) == offsetof(uiXuiScrollyListInit_s, showLabel) && offsetof(uiScrollyListCallbacks_s, pressable) == offsetof(uiXuiScrollyListInit_s, pressable));
static_assert(offsetof(uiScrollyListCallbacks_s, holder) == sizeof(uiXuiScrollyListInit_s));

namespace {

constexpr uint32_t kSceneJudgeSelection = 101;
constexpr uint32_t kSceneAvatarFinder = 6;
constexpr uint32_t kSceneScrollyList = 93;  // a CompetitionScrollyList
constexpr uint32_t kKeyAccept = 22528;      // VK_PAD_A
constexpr uint32_t kSessionCompetition = 1;
constexpr uint32_t kAiSlot = 4;
constexpr uint32_t kNoUser = 254;

// A judge's state.
constexpr int32_t kJudgeFree = 0;
constexpr uint32_t kJudgeUnknown = 2;
constexpr int32_t kJudgeHidden = 3;
constexpr int32_t kJudgeTaken = 4;
constexpr uint32_t kJudgeTagFirst = 382;
constexpr uint32_t kJudgeTagEnd = 429;

// The judge selection's messages and the live handler's range.
constexpr uint32_t kMsgPickForSlot = 450;
constexpr uint32_t kMsgJudgePicked = 451;
constexpr uint32_t kMsgJoinedSelection = 453;
constexpr uint32_t kMsgSelectionDone = 455;
constexpr uint32_t kLiveMsgFirst = 423;
constexpr uint32_t kLiveMsgLast = 456;

constexpr uint32_t kAbilityBack = 2;
constexpr uint32_t kAbilityAccept = 80;
constexpr uint32_t kAbilityLeft = 81;
constexpr uint32_t kAbilityRight = 82;
constexpr int32_t kListIdle = 0;
constexpr int32_t kListDone = 5;

constexpr float kWheelFrames = 120.0f;
constexpr float kAiWaitRange = 2.0f;
constexpr float kAiWaitLimit = 3.0f;
constexpr float kAiFirstWait = 2.5f;
constexpr float kListWobble = 0.2f;       // 0x3E4CCCCD
constexpr float kBlurStrength = 0.3f;     // 0x3E99999A
constexpr uint32_t kBlurEffectList = 23;

constexpr uint32_t kTextChars = 2048;
constexpr const char* kParamsName = "aid_misc_pinata_ui_params_cached_";

// The avatar finder's: the open counts it keeps (the ui state's +4), the messages it sends, the tags that search as
// class 46, and the classes that find nothing of their own.
constexpr uint32_t kUiStateOpenCount = 4;
constexpr uint32_t kUiStateShared = 244;
constexpr uint32_t kMsgFinderOpened = 661;
constexpr uint32_t kMsgCursorMoved = 597;
constexpr int32_t kNoClass = 46;
constexpr int32_t kMarkerModeInteractRadius = 3;
constexpr float kReachScale = 1.17f;     // 0x3F95C28F
constexpr float kMarkerHeight = 15.0f;
constexpr uint32_t kGoalCameraFocus = actor::actorMindGoalId_AvatarCamCouchSocial;

uiXuiClassStatics_s g_scrollyListClass;            // 0x83D1F8B0, 0x83D1F8AC
uiXuiClassStatics_s g_competitionScrollyListClass;  // 0x83D1FADC, 0x83D1FAD8

uiXuiScenePinata_s* SceneOf(uiJudgeSelection_s* self) {
  return &self->scene;
}

uiJudgeSelectionJudge_s* JudgeAt(uiJudgeSelection_s* self, uint32_t index) {
  return reinterpret_cast<uiJudgeSelectionJudge_s*>(self->judges.base.get() + self->judges.blockSize * index);
}

uiXuiHandle* ClockElement(uiJudgeSelection_s* self, uint32_t part, uint32_t slot) {
  return &self->clockElements[part + slot];
}

live::liveSessionInst_s* Session() {
  return live::liveSessionsGetCurrent();
}

// A client of a running session (the host decides).
bool IsSessionClient() {
  live::liveSessionInst_s* session = Session();
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
}

// A session of a competition kind (2 to 4).
bool IsCompetitionSession(const live::liveSessionInst_s* session) {
  const int32_t kind = live::liveSessionInstGetState(session);
  return kind == 2 || kind == 4 || kind == 3;
}

// The message sent to every member of a competition session that is in, as the 4 byte kind of live message.
void SendToMembers(live::liveSessionInst_s* session, uint32_t msgId, const void* msg) {
  if (session == nullptr || !IsCompetitionSession(session)) {
    return;
  }
  const int32_t count = live::liveSessionInstGetMemberCount(session);
  live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
  for (int32_t index = 0; index < count; ++index) {
    const uint8_t member = live::liveSessionInstGetMemberKey(session, static_cast<uint32_t>(index));
    const live::liveConnection_s* connection = live::liveSessionGroupGetConnection(members, static_cast<int8_t>(member));
    if (connection == nullptr || (live::liveConnectionGetFlags(connection) & 1) == 0) {
      continue;
    }
    void* address = live::liveSessionGroupGetAddress(members, member);
    if (address == nullptr) {
      continue;
    }
    live::liveMsgsOutboxSendEx(0, 101, 1, msgId, 4, msg, nullptr, 0, address, 0, 1, 0, 0);
  }
}

// A scrolly list's own scene destroyed: its transitions interrupted and its object destroyed, nothing for an id of -1
// or without an object.
void DestroyListScene(uiXuiScrollyList_s* list) {
  uiXuiSystem_s* system = uiXuiScrollyListGetSystem(list);
  const uint32_t id = uiXuiScrollyListGetSceneId(list);
  if (static_cast<int32_t>(id) == -1) {
    return;
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(system->handleManager, id);
  if (object == 0) {
    return;
  }
  uiXuiSceneInterruptTransitions(object);
  uiXuiDestroyObject(object);
}

// A heap copy of a wide string.
char16_t* CopyText(const char16_t* text) {
  const int32_t length = libcmt::lstrlenW(text);
  auto* copy = static_cast<char16_t*>(gl::glMemAlloc(static_cast<uint32_t>(length + 1) << 1));
  libcmt::wcsncpy_s(copy, static_cast<uint32_t>(length + 1), text, static_cast<uint32_t>(length));
  return copy;
}

// The competition's player of a slot (its lobby slot's player byte), -1 past slot 3 or without a lobby.
int8_t SlotUser(uiCompetitionLobby_s* lobby, uint32_t slot) {
  if (lobby == nullptr || static_cast<int32_t>(slot) >= static_cast<int32_t>(kJudgeSelectionSlots)) {
    return -1;
  }
  return CompetitionLobbySlotGetPlayer(CompetitionLobbyGetSlot(lobby, slot));
}

// The flags of the session member of a user, when it is there and in (bit 0). (Retail reads the members of no session
// at address 176; natively there is no member then.)
bool MemberFlags(int8_t user, uint32_t& flags) {
  live::liveSessionInst_s* session = Session();
  if (session == nullptr) {
    return false;
  }
  const live::liveConnection_s* connection = live::liveSessionGroupGetConnection(live::liveSessionInstGetMembers(session), user);
  if (connection == nullptr || (live::liveConnectionGetFlags(connection) & 1) == 0) {
    return false;
  }
  flags = live::liveConnectionGetFlags(live::liveSessionGroupGetConnection(live::liveSessionInstGetMembers(Session()), user));
  return true;
}

// A new wait of the global random step from 1 to 2: (step - 1) * range + base.
float RandomWait(float range, float base) {
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  return base + (random - 1.0f) * range;
}

// A scene opened: its own count and the shared one of the current ui state raised (states 0 and 1 only).
void RaiseOpenCounts(uint32_t offset) {
  const int32_t index = uiGameCanDoGetCurrentSet();
  if (index != 0 && index != 1) {
    return;
  }
  *uiGameCanDoGetCount(index, offset) += 1;
  *uiGameCanDoGetCount(index, kUiStateShared) += 1;
}

// A scene gone: the same counts lowered, neither below 0.
void LowerOpenCounts(uint32_t offset) {
  const int32_t index = uiGameCanDoGetCurrentSet();
  if (index != 0 && index != 1) {
    return;
  }
  int32_t* own = uiGameCanDoGetCount(index, offset);
  if (*own > 0) {
    *own -= 1;
  }
  int32_t* shared = uiGameCanDoGetCount(index, kUiStateShared);
  if (*shared > 0) {
    *shared -= 1;
  }
}

// vtbl_JudgeSelection: the pinata scene's table with the selection's message map, init, destroy, tick, closing and
// press; its open show does nothing.
const uiXuiSceneFuncs_s* JudgeSelectionVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.impl.dispatchMessageMap = +[](void* scene, uiXuiMessage_s* msg) { return JudgeSelection__DispatchMessageMap(static_cast<uiJudgeSelection_s*>(scene), msg); };
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return JudgeSelection__OnInit(SceneAs<uiJudgeSelection_s>(scene), static_cast<const uiJudgeSelectionInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { JudgeSelection__OnDestroy(SceneAs<uiJudgeSelection_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { JudgeSelection__OnTick(SceneAs<uiJudgeSelection_s>(scene), seconds); };
    table.onOpenStart = +[](uiXuiScene_s*) {};
    table.onCloseStart = +[](uiXuiScene_s* scene, uint32_t) { JudgeSelection__OnClosing(SceneAs<uiJudgeSelection_s>(scene)); };
    table.onNotifyPress = +[](uiXuiScene_s* scene, uiXuiHandle control, uint32_t key, uint32_t user) { return JudgeSelection__OnPress(SceneAs<uiJudgeSelection_s>(scene), control, key, user); };
  });
}

// The AvatarFinder table (0x8214DB10): the pinata scene's table with the finder's init, destroy, tick and message
// handler.
const uiXuiSceneFuncs_s* AvatarFinderVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return AvatarFinder__OnInit(SceneAs<uiAvatarFinder_s>(scene), static_cast<const uiAvatarFinderInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { AvatarFinder__OnDestroy(SceneAs<uiAvatarFinder_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { AvatarFinder__OnTick(SceneAs<uiAvatarFinder_s>(scene), seconds); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { AvatarFinder__GameMessageHandler(SceneAs<uiAvatarFinder_s>(scene), msg); };
  });
}

}  // namespace

// XuiClassPinataScrollyList::GetObjectFromHandle(handle): the scrolly list of a handle.
uiXuiScrollyList_s* ScrollyListGetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiXuiScrollyList_s*>(ObjectOfClass(handle, g_scrollyListClass, u"XuiClassPinataScrollyList", u"XuiScene"));
}
DETIP_NATIVE(sub_825D8D80, ScrollyListGetObjectFromHandle);

// AvatarFinder::CreateInstance(handle, out): a new avatar finder (scene 6). kXuiOk, or kXuiOutOfMemory.
int32_t AvatarFinder__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiAvatarFinder_s>(object, out, kSceneAvatarFinder, AvatarFinderVtable());
}
DETIP_NATIVE(sub_825D8DF8, AvatarFinder__CreateInstance);

// JudgeSelection::CreateInstance(handle, out): a new judge selection scene. kXuiOk, or kXuiOutOfMemory.
int32_t JudgeSelection__CreateInstance(uiXuiHandle object, void** out) {
  uiJudgeSelection_s* block = AllocInstance<uiJudgeSelection_s>(out);
  uiJudgeSelection_s* selection = block != nullptr ? JudgeSelection__JudgeSelection(block) : nullptr;
  if (selection == nullptr) {
    return kXuiOutOfMemory;
  }
  selection->scene.scene.handle = object;
  *out = selection;
  return kXuiOk;
}
DETIP_NATIVE(sub_825EAA40, JudgeSelection__CreateInstance);

// JudgeSelection::DispatchMessageMap(this, msg): an XM_NOTIFY (14) whose data's first word is 1 is swallowed (returns
// 0); the rest go to the scene's map.
int32_t JudgeSelection__DispatchMessageMap(uiJudgeSelection_s* self, uiXuiMessage_s* msg) {
  if (msg->id == kXmNotify && *static_cast<const uint32_t*>(msg->data.get()) == 1) {
    return 0;
  }
  return XuiClass_Scene__DispatchMessageMap(SceneOf(self), msg);
}
DETIP_NATIVE(sub_825EAAB0, JudgeSelection__DispatchMessageMap);

// JudgeSelection::JudgeSelection(this): the pinata scene for scene 101 with its players' elements and its clocks
// cleared. Returns this.
uiJudgeSelection_s* JudgeSelection__JudgeSelection(uiJudgeSelection_s* self) {
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(SceneOf(self), kSceneJudgeSelection);
  self->scene.scene.vtable = JudgeSelectionVtable();
  for (uint32_t slot = 0; slot < kJudgeSelectionSlots; ++slot) {
    uiJudgeSelectionPlayer_s& player = self->players[slot];
    player.scrollList = 0;
    player.judgeName = 0;
    player.judgeDescription = 0;
    player.misc = 0;
    player.judgeImage = 0;
  }
  for (uiXuiHandle& element : self->clockElements) {
    element = 0;
  }
  return self;
}
DETIP_NATIVE(sub_825EAAD8, JudgeSelection__JudgeSelection);

// JudgeSelection::OnDestroy(this): every judge's texts freed and images closed (the shared default image only once,
// below), the judge list freed, the scene's live message handler taken out of the inbox's list, and the taken and
// default images closed.
void JudgeSelection__OnDestroy(uiJudgeSelection_s* self) {
  ds::dsList2_s* judges = &self->judges;
  for (uint32_t index = 0; index < judges->listSize; ++index) {
    uiJudgeSelectionJudge_s* judge = JudgeAt(self, index);
    for (Ptr<char16_t>* text : {&judge->shownName, &judge->name, &judge->shownText, &judge->text}) {
      if (*text != nullptr) {
        gl::glMemFree(text->get());
      }
      *text = nullptr;
    }
    const void* image = judge->image;
    if (image != self->defaultImage.get()) {
      asset::assetManCloseData(image);
    }
    judge->image = nullptr;
    asset::assetManCloseData(judge->ownImage);
  }
  uint8_t* base = judges->base;
  if (base != nullptr && reinterpret_cast<uintptr_t>(base) != UINTPTR_MAX && ds::meKeepSpareList(judges) == 0) {
    gl::glMemFree(judges->base);
  }
  judges->base = nullptr;
  judges->top = nullptr;
  judges->max = nullptr;
  judges->listSize = 0;
  judges->blockSize = 0;
  judges->allocSize = 0;
  const uint32_t handler = self->inboxHandler;
  if (handler != 0) {
    live::liveMsgsInboxUnregisterHandler(handler);
  }
  self->inboxHandler = 0;
  asset::assetManCloseData(self->takenImage);
  self->takenImage = nullptr;
  asset::assetManCloseData(self->defaultImage);
  self->defaultImage = nullptr;
}
DETIP_NATIVE(sub_825EB000, JudgeSelection__OnDestroy);

// JudgeSelection::OnClosing(this): the closed callback told, and the screen blur let go (its hold forever word
// cleared). Retail quirk: without a blur the store goes to guest address 76; natively nothing is written then.
void JudgeSelection__OnClosing(uiJudgeSelection_s* self) {
  if (self->closed != nullptr) {
    self->closed(self->closedContext, self);
  }
  if (self->blur != nullptr) {
    self->blur->holdForever = 0;
  }
  self->blur = nullptr;
}
DETIP_NATIVE(sub_825EB1C8, JudgeSelection__OnClosing);

// JudgeSelection::OnPress(this, control, key, user): A pressed by another user than the ui's own presses select in that
// user's scrolly list. Returns 0.
uint32_t JudgeSelection__OnPress(uiJudgeSelection_s* self, uiXuiHandle, uint32_t key, uint32_t user) {
  if (user != uiSystemInstGetLocalUser() && key == kKeyAccept) {
    XuiClassPinataScrollyList__SelectPressed(self->players[user].list);
  }
  return 0;
}
DETIP_NATIVE(sub_825EB648, JudgeSelection__OnPress);

// The competition hud's A prompt for a slot (name proposed: JudgeSelection_meSetSlotPrompt)(slot, show): for slots 0
// to 3 of a player who is in the competition session and local, the hud of the ui's first scene shows or hides the
// slot's A prompt (labelled "showSelect", label 4, when shown). (Retail reads the lobby before it tests it for null;
// natively it is tested first.)
void JudgeSelection__MeSetSlotPrompt(int32_t slot, uint32_t show) {
  if (slot < 0 || slot >= static_cast<int32_t>(kJudgeSelectionSlots)) {
    return;
  }
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  const uint8_t user = static_cast<uint8_t>(CompetitionLobbySlotGetPlayer(CompetitionLobbyGetSlot(lobby, static_cast<uint32_t>(slot))));
  if (static_cast<int8_t>(user) <= -1) {
    return;
  }
  if (live::liveSessionGroupUserIsSet(kSessionCompetition, user) == 0) {
    return;
  }
  if (live::liveSessionGroupUserIsLocal(kSessionCompetition, user) == 0) {
    return;
  }
  uiXuiHandleManager_s* manager = uiSystemInstGetXuiSystem()->handleManager;
  const uint32_t first = uiXuiHandleManagerGetFirstSceneId(manager);
  uiCompetitionHud_s* hud = entity::scenecontrol::CompetitionHud__MeEnsureCompetitionHud(uiXuiHandleManagerGetObj(manager, first));
  CompetitionHud_SetSlotPrompt(hud, static_cast<uint32_t>(slot), kKeyAccept, show, show != 0 ? 4u : 0u);
}
DETIP_NATIVE(sub_825EC890, JudgeSelection__MeSetSlotPrompt);

// The slot's wheel spun (name proposed: JudgeSelection_meSpinSlotWheel)(this, slot, turn): the slot's hour hand rolled
// by turn * 2 pi and shown, and its countdown's timeline put at frame (1 - turn) * 120 and shown.
void JudgeSelection__MeSpinSlotWheel(uiJudgeSelection_s* self, uint32_t slot, float turn) {
  ml::mlQuat rotation;
  d3dx::D3DXQuaternionRotationYawPitchRoll(&rotation, 0.0f, 0.0f, turn * ml::kTwoPi);
  const uiXuiHandle hand = *ClockElement(self, kJudgeClockHand, slot);
  uiXuiElementSetRotation(hand, &rotation);
  XuiElementSetShow(*ClockElement(self, kJudgeClockHand, slot), 1);
  const uiXuiHandle countdown = *ClockElement(self, kJudgeClockCountdown, slot);
  const int32_t at = ml::fpu::ConvertToInt32TowardZero(static_cast<double>((1.0f - turn) * kWheelFrames));
  uiXuiElementPlayTimeline(countdown, at, at, at, 1, 1);
  XuiElementSetShow(countdown, 1);
}
DETIP_NATIVE(sub_825EB220, JudgeSelection__MeSpinSlotWheel);

// JudgeSelection::_MeCreateScrollyList(this, player, slot, show): the player's judge list created (scene 93) for the
// slot's local user (254, nobody, otherwise) and added under the player, every judge added (a taken one with the taken
// image), its wobble randomised, its arrows and markers shown or hidden by show, and its focus given to its user.
void JudgeSelection___MeCreateScrollyList(uiJudgeSelection_s* self, uiJudgeSelectionPlayer_s* player, uint32_t slot, uint32_t show) {
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  uint32_t user = 0xFFFFFFFFu;
  if (lobby != nullptr && static_cast<int32_t>(slot) < static_cast<int32_t>(kJudgeSelectionSlots)) {
    user = static_cast<uint8_t>(CompetitionLobbySlotGetPlayer(CompetitionLobbyGetSlot(lobby, slot)));
  }
  uint32_t listUser = kNoUser;
  if (static_cast<int8_t>(user) != -1 && live::liveSessionGroupUserIsSet(kSessionCompetition, user) != 0 && live::liveSessionGroupUserIsLocal(kSessionCompetition, user) != 0) {
    listUser = CompetitionLobbySlotGetUser(CompetitionLobbyGetSlot(lobby, slot));
  }
  const uint8_t userByte = static_cast<uint8_t>(listUser & 0xFF);
  uiXuiSceneCreateInit_s init{};
  init.parent = self->scene.scene.childScene;
  init.owner = self->scene.scene.owner;
  uiScrollyListCallbacks_s callbacks{};
  callbacks.hasUser = listUser != kNoUser ? 1u : 0u;
  callbacks.finished = JudgeSelection__ScrollyListFinished;
  callbacks.fill = CompetitionLeaderboard__FillLobbyItem;
  init.user = userByte;
  callbacks.pressable = 1;
  // The list's data is the callbacks. (Stage 1 decompiles this store as the scene's owner; the code stores the
  // callbacks' address, which CreateScene hands the list's init.)
  init.data = &callbacks;
  init.rendersToTexture = 0;
  uiXuiHandle created = 0;
  const uint32_t scene = XuiSystem_c__CreateScene(self->scene.scene.system, kSceneScrollyList, &created, &init, 0, 0);
  if (static_cast<int32_t>(scene) != -1) {
    CXuiElement__AddChild(player != nullptr ? &player->scrollList : &self->scene.scene.handle, created);
  }
  const uiXuiHandle object = uiXuiHandleManagerGetObj(self->scene.scene.system->handleManager, scene);
  auto* list = static_cast<uiXuiScrollyList_s*>(ObjectOfClass(object, g_competitionScrollyListClass, u"CompetitionScrollyList", u"XuiScene"));
  player->list = list;
  uiXuiSceneNavigateFirst(self->scene.scene.system->root, uiXuiScrollyListGetHandle(list), userByte);
  const uint32_t count = self->judges.listSize;
  for (uint32_t index = 0; index < count; ++index) {
    const uiJudgeSelectionJudge_s* judge = JudgeAt(self, index);
    const void* const images[3] = {judge->state == kJudgeFree ? nullptr : self->takenImage.get(), judge->image.get(), nullptr};
    XuiClassPinataScrollyList__AddItem(player->list, images, 3, judge->shownName, player, -1);
  }
  player->picked = 0;
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  uiXuiScrollyList_s* shown = player->list;
  player->wobble = (random - 1.0f) * kListWobble;
  *uiXuiScrollyListHasItems(shown) = show;
  entity::XuiControlSetEnable2(uiXuiScrollyListGetArrowUp(shown), show);
  entity::XuiControlSetEnable2(uiXuiScrollyListGetArrowDown(shown), *uiXuiScrollyListHasItems(shown));
  XuiElementSetShow(uiXuiScrollyListGetArrowUp(shown), show);
  XuiElementSetShow(uiXuiScrollyListGetArrowDown(shown), show);
  uiXuiScrollyList_s* again = player->list;
  XuiElementSetShow(uiXuiScrollyListGetArrowUp(again), show);
  XuiElementSetShow(uiXuiScrollyListGetArrowDown(again), show);
  uiXuiHandle image = 0;
  *uiXuiScrollyListPlaysSound(player->list) = show;
  uiXuiScrollyList_s* listNow = player->list;
  uiXuiElementGetChildById(uiXuiScrollyListGetHandle(listNow), u"XuiImage2", &image);
  XuiElementSetShow(image, 0);
  uiXuiElementGetChildById(uiXuiScrollyListGetHandle(listNow), u"XuiImage3", &image);
  XuiElementSetShow(image, 0);
  XuiElementSetShow(*ClockElement(self, kJudgeClock, slot), show);
  XuiElementSetShow(*ClockElement(self, kJudgeClockHand, slot), show);
  XuiElementSetShow(uiXuiScrollyListGetTextLabel(player->list), 0);
  uiXuiScrollyList_s* last = player->list;
  player->isAi = 0;
  *uiXuiScrollyListEnabled(last) = 1;
  if (listUser != kNoUser) {
    uiXuiElementSetFocus(uiXuiScrollyListGetHandle(player->list), userByte);
  }
  XuiClass_Scene_Pinata__ModifyAbility(uiXuiScrollyListGetScene(player->list), kAbilityLeft, 0);
  XuiClass_Scene_Pinata__ModifyAbility(uiXuiScrollyListGetScene(player->list), kAbilityRight, 0);
}
DETIP_NATIVE(sub_825EBE38, JudgeSelection___MeCreateScrollyList);

// JudgeSelection::_MeSelectJudge(this, judge, player): the judge taken by the player (when nobody has it): marked with
// the player's slot, the player's list closed (arrows off and hidden, the judge selected, the A prompt and accept
// ability off), the judge marked taken in every other list (their A prompt off where it was selected, the item's image
// the taken one), the slot's clock hidden, the judge's image shown and the pick sound played. The host tells everyone.
void JudgeSelection___MeSelectJudge(uiJudgeSelection_s* self, uint32_t judge, uiJudgeSelectionPlayer_s* player) {
  uiJudgeSelectionJudge_s* entry = JudgeAt(self, judge);
  if (entry->slot != -1) {
    return;
  }
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    if (&self->players[slot] == player) {
      entry->slot = static_cast<int32_t>(slot);
    }
  }
  entry->state = kJudgeTaken;
  uiXuiScrollyList_s* list = player->list;
  *uiXuiScrollyListHasItems(list) = 0;
  entity::XuiControlSetEnable2(uiXuiScrollyListGetArrowUp(list), 0);
  entity::XuiControlSetEnable2(uiXuiScrollyListGetArrowDown(list), *uiXuiScrollyListHasItems(list));
  XuiElementSetShow(uiXuiScrollyListGetArrowUp(list), 0);
  XuiElementSetShow(uiXuiScrollyListGetArrowDown(list), 0);
  XuiClassPinataScrollyList__SetSelection(player->list, judge);
  player->canPick = 0;
  player->picked = 1;
  JudgeSelection__MeSetSlotPrompt(entry->slot, 0);
  XuiClass_Scene_Pinata__ModifyAbility(uiXuiScrollyListGetScene(player->list), kAbilityAccept, 0);
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    uiJudgeSelectionPlayer_s* other = &self->players[slot];
    if (other == player) {
      continue;
    }
    JudgeAt(self, judge)->state = kJudgeTaken;
    if (uiXuiScrollyListGetSelection(other->list) == judge) {
      JudgeSelection__MeSetSlotPrompt(static_cast<int32_t>(slot), 0);
    }
    uiXuiScrollyList_s* otherList = other->list;
    if (XuiClassPinataScrollyListGetItemCount(otherList) <= static_cast<int32_t>(judge) || static_cast<int32_t>(judge) < 0) {
      continue;
    }
    XuiClassPinataScrollyListItemSetFirstImage(XuiClassPinataScrollyListGetItemAt(otherList, static_cast<int32_t>(judge)), self->takenImage);
    XuiClassPinataScrollyList___MeRefreshListAppearance(otherList, 0);
  }
  const int32_t pickedSlot = entry->slot;
  if (pickedSlot < static_cast<int32_t>(kJudgeSelectionSlots)) {
    XuiElementSetShow(*ClockElement(self, kJudgeClock, static_cast<uint32_t>(pickedSlot)), 0);
  }
  uiXuiElementSetOpacity(uiXuiScrollyListGetHandle(player->list), 0.0f);
  uiXuiSystemImageElementSetTexture(player->judgeImage, entry->ownImage);
  XuiElementSetShow(player->judgeImage, 1);
  app::appScene_s* workspace = uiXuiSystemGetSceneWorkspace(self->scene.scene.system, 0);
  scene::sceneSfxOneShotHash(workspace, &self->pickSound, nullptr, nullptr, 1.0f);
  if (IsSessionClient()) {
    return;
  }
  live::liveSessionInst_s* session = Session();
  uiJudgePickedMsg_s msg;
  msg.judge = judge;
  msg.confirmed = 1;
  msg.slot = static_cast<uint32_t>(entry->slot);
  SendToMembers(session, kMsgJudgePicked, &msg);
}
DETIP_NATIVE(sub_825EB928, JudgeSelection___MeSelectJudge);

// JudgeSelection::_MeOnSelectJudgeMessage(this, msgOffset, message, key): a judge pick from the session. The host makes a
// pick for a judge nobody has, or tells the sender it is taken; a client takes the pick the host confirmed (the accept
// ability off when it was not the local user's slot) or marks a remote slot's list selected.
void JudgeSelection___MeOnSelectJudgeMessage(uiJudgeSelection_s* self, uint32_t msgOffset, live::liveMsg_s* message, uint32_t key) {
  uiJudgePickedMsg_s data{};
  live::liveMsgsInstUnpackUsingStaticBufferForEx(message, reinterpret_cast<uint8_t*>(&data), nullptr, 0, msgOffset);
  if (!IsSessionClient()) {
    if (JudgeAt(self, data.judge)->slot == -1) {
      JudgeSelection___MeSelectJudge(self, data.judge, &self->players[data.slot]);
    } else {
      data.confirmed = 0;
      live::liveSessionSendMessage(1, 2, key, 1, kMsgJudgePicked, 4, &data, nullptr, 0);
    }
    return;
  }
  if (data.confirmed != 0) {
    const uint32_t slot = data.slot;
    JudgeSelection___MeSelectJudge(self, data.judge, &self->players[slot]);
    uint32_t localSlot = static_cast<uint32_t>(live::liveUserGroupGetDefault());
    if (static_cast<int32_t>(localSlot) != -1) {
      localSlot = live::liveUserGroupGetSessionKey(localSlot, 1);
    }
    if (slot != static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(localSlot)))) {
      XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityAccept, 0);
    }
    return;
  }
  uiJudgeSelectionPlayer_s* player = &self->players[data.slot];
  if (player->picked == 0) {
    *uiXuiScrollyListEnabled(player->list) = 1;
  }
}
DETIP_NATIVE(sub_825EB698, JudgeSelection___MeOnSelectJudgeMessage);

// JudgeSelection::_MeSendSelections(this): each player who has picked tells the session which judge its list shows.
void JudgeSelection___MeSendSelections(uiJudgeSelection_s* self) {
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    uiJudgeSelectionPlayer_s* player = &self->players[slot];
    if (player->picked == 0) {
      continue;
    }
    live::liveSessionInst_s* session = Session();
    uiJudgePickedMsg_s msg;
    msg.slot = slot;
    msg.confirmed = 1;
    msg.judge = uiXuiScrollyListGetSelection(player->list);
    SendToMembers(session, kMsgJudgePicked, &msg);
  }
}
DETIP_NATIVE(sub_825EB808, JudgeSelection___MeSendSelections);

// JudgeSelection::_MeInitPlayers(this): each slot's timers and list set up (a remote player's list shown), the AI (slot
// 4, or a slot without a player) given its first wait, the others a wait of 1.
void JudgeSelection___MeInitPlayers(uiJudgeSelection_s* self) {
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    uiJudgeSelectionPlayer_s* player = &self->players[slot];
    uint32_t remote = 0;
    uint32_t flags = 0;
    const int8_t user = SlotUser(support::supportPinataCompetitionGetLobby(), slot);
    if (user != -1 && MemberFlags(user, flags)) {
      remote = flags & 2;
    }
    const int8_t userAgain = SlotUser(support::supportPinataCompetitionGetLobby(), slot);
    player->pickTimer = self->pickTime;
    player->pickTimer2 = self->pickTime2;
    int32_t local = 1;
    if (userAgain != -1 && MemberFlags(userAgain, flags) && (flags & 2) != 0) {
      local = 0;
    }
    player->canPick = local;
    JudgeSelection___MeCreateScrollyList(self, player, slot, remote);
    if (slot == kAiSlot || CompetitionLobbySlotGetPlayer(CompetitionLobbyGetSlot(support::supportPinataCompetitionGetLobby(), slot)) > -1) {
      player->aiTimer = 1.0f;
      continue;
    }
    player->isAi = 1;
    player->aiTimer = RandomWait(self->pickTime - kAiFirstWait, kAiFirstWait);
  }
}
DETIP_NATIVE(sub_825EBC00, JudgeSelection___MeInitPlayers);

// JudgeSelection::_MeInitJudgeData(this): the judges of the competition, tags 382 to 428 (a hidden one left out): their
// name and description texts, image and own image, and for a free judge the same texts and image as its shown ones,
// for an unknown one "???" and the default image.
void JudgeSelection___MeInitJudgeData(uiJudgeSelection_s* self) {
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  uint8_t image[16];
  for (uint32_t tag = kJudgeTagFirst; tag < kJudgeTagEnd; ++tag) {
    const int32_t state = CompetitionLobby___MeIsCharacterUnavailable(lobby, tag);
    if (state == kJudgeHidden) {
      continue;
    }
    auto* judge = static_cast<uiJudgeSelectionJudge_s*>(ds::dsList2Insert(&self->judges));
    judge->tag = static_cast<int32_t>(tag);
    judge->index = static_cast<int32_t>(tag - kJudgeTagFirst);
    judge->slot = -1;
    judge->state = state;
    judge->name = CopyText(CompetitionLobby__GetJudgeNameText(lobby, tag));
    judge->text = CopyText(CompetitionLobby__GetJudgeDescriptionText(lobby, tag));
    uiGameGetImageFromTag(static_cast<int32_t>(tag), image);
    judge->ownImage = asset::assetManOpen_821D1CD0(image);
    const uint32_t shownState = static_cast<uint32_t>(judge->state);
    if (shownState < kJudgeUnknown) {
      judge->shownName = CopyText(judge->name);
      judge->shownText = CopyText(judge->text);
      judge->image = asset::assetManOpen_821D1CD0(image);
    } else if (shownState == kJudgeUnknown) {
      judge->shownName = CopyText(u"???");
      judge->shownText = CopyText(u"???");
      judge->image = self->defaultImage;
    }
  }
}
DETIP_NATIVE(sub_825EC1F0, JudgeSelection___MeInitJudgeData);

// JudgeSelection::_MeTickAiPlayers(this, seconds): a player slot that has not picked gets a new wait of 1 to 3 seconds
// once its wait passes 3; once every player has picked, the AI's wait runs down and at 0 it picks (when its list shows
// a free judge).
void JudgeSelection___MeTickAiPlayers(uiJudgeSelection_s* self, float seconds) {
  bool allPicked = true;
  for (uint32_t slot = 0; slot < kJudgeSelectionSlots; ++slot) {
    uiJudgeSelectionPlayer_s* player = &self->players[slot];
    if (player->picked != 0) {
      continue;
    }
    if (player->aiTimer > kAiWaitLimit) {
      player->aiTimer = RandomWait(kAiWaitRange, 1.0f);
    }
    allPicked = false;
  }
  if (!allPicked) {
    return;
  }
  uiJudgeSelectionPlayer_s* ai = &self->players[kAiSlot];
  if (ai->picked != 0) {
    return;
  }
  if (ai->aiTimer > 0.0f) {
    ai->aiTimer -= seconds;
  }
  if (ai->aiTimer > 0.0f) {
    return;
  }
  uiXuiScrollyList_s* list = ai->list;
  if (uiXuiScrollyListGetState(list) != kListIdle) {
    return;
  }
  if (JudgeAt(self, uiXuiScrollyListGetSelection(list))->state != kJudgeFree) {
    return;
  }
  JudgeSelection___MeSelectJudgeForSlot(self, kAiSlot);
}
DETIP_NATIVE(sub_825EC3F8, JudgeSelection___MeTickAiPlayers);

// JudgeSelection::_MeFinishSelection(this): every slot's pick noted (the index of the judge its list shows) and its
// list's scene destroyed; the host sends the picks (message 455). A client only destroys the lists.
void JudgeSelection___MeFinishSelection(uiJudgeSelection_s* self) {
  if (IsSessionClient()) {
    for (uiJudgeSelectionPlayer_s& player : self->players) {
      DestroyListScene(player.list);
      player.list = nullptr;
    }
    return;
  }
  uint32_t msg[kJudgeSelectionPlayers];
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    uiJudgeSelectionPlayer_s& player = self->players[slot];
    uiXuiScrollyList_s* list = player.list;
    player.finalJudge = JudgeAt(self, uiXuiScrollyListGetSelection(list))->index;
    DestroyListScene(list);
    player.list = nullptr;
    msg[slot] = static_cast<uint32_t>(player.finalJudge);
  }
  SendToMembers(Session(), kMsgSelectionDone, msg);
}
DETIP_NATIVE(sub_825EC540, JudgeSelection___MeFinishSelection);

// JudgeSelection::_MeSelectJudgeForSlot(this, slot): the slot picks (once): the first judge nobody has, from the one its
// list shows on (round the list). A client asks the host instead (message 450).
void JudgeSelection___MeSelectJudgeForSlot(uiJudgeSelection_s* self, uint32_t slot) {
  uiJudgeSelectionPlayer_s* player = &self->players[slot];
  if (IsSessionClient()) {
    uint32_t msg = slot;
    live::liveSessionInst_s* session = Session();
    if (session == nullptr || !IsCompetitionSession(session)) {
      return;
    }
    live::meLiveSessionGroupSendToSingleBox(session, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(session), 1, kMsgPickForSlot, 4, &msg, nullptr, 0, 0);
    return;
  }
  if (self->slotPicks[slot] != -1) {
    return;
  }
  uint32_t judge = uiXuiScrollyListGetSelection(player->list);
  for (;;) {
    const uiJudgeSelectionJudge_s* entry = JudgeAt(self, judge);
    if (entry->slot == -1 && entry->state == kJudgeFree) {
      break;
    }
    ++judge;
    if (judge >= self->judges.listSize) {
      judge = 0;
    }
  }
  self->slotPicks[slot] = static_cast<int32_t>(judge);
  JudgeSelection___MeSelectJudge(self, judge, player);
}
DETIP_NATIVE(sub_825EC758, JudgeSelection___MeSelectJudgeForSlot);

// JudgeSelection::OnInit(this, init): the screen set up: its title, params and images, the judges, every player's
// elements and list, each slot's clock, the live handler (messages 423 to 456) and the screen blur; a client tells the
// host it joined (message 453). Returns 1.
uint32_t JudgeSelection__OnInit(uiJudgeSelection_s* self, const uiJudgeSelectionInit_s* init) {
  XuiClass_Scene_Pinata__SetElementLocTextById(SceneOf(self), u"titleLabel", 0);
  self->localUser = uiSystemInstGetLocalUser();
  // Retail quirk: without a session the count is read at guest address 276; natively it is 0 then.
  live::liveSessionInst_s* session = Session();
  self->memberCountPlusOne = static_cast<uint32_t>((session != nullptr ? live::liveSessionInstGetWord1C4(session) : 0) + 1);
  const auto* params = static_cast<const uiJudgeSelectionParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(SceneOf(self), self->scene.scene.sceneId, kParamsName));
  self->params = params;
  self->pickSound = init->pickSound;
  self->finishDelay = params->finishDelay;
  ds::dsList2ConstructX(&self->judges, static_cast<int32_t>(sizeof(uiJudgeSelectionJudge_s)), 1, 0);
  self->takenImage = asset::assetManOpen_821D1CD0(self->params->takenImage);
  self->defaultImage = asset::assetManOpen_821D1CD0(self->params->defaultImage);
  JudgeSelection___MeInitJudgeData(self);
  const uiJudgeSelectionParams_s* paramsNow = self->params;
  self->closed = init->closed;
  self->closedContext = init->context;
  self->pickTime2 = paramsNow->pickTime2;
  self->pickTime = paramsNow->pickTime;
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  const uint8_t localUser = CompetitionLobbyGetLocalUser(lobby);
  int32_t localSlot = -1;
  for (uint32_t slot = 0; slot < kJudgeSelectionSlots; ++slot) {
    if (CompetitionLobbySlotGetUser(CompetitionLobbyGetSlot(lobby, slot)) == localUser) {
      localSlot = static_cast<int32_t>(slot);
      break;
    }
  }
  self->localSlot = localSlot;
  gl::glMemClear1(self->players, 0, sizeof(self->players));
  char16_t* text = uiTextBuffer();
  for (uint32_t number = 1; number <= kJudgeSelectionPlayers; ++number) {
    uiJudgeSelectionPlayer_s* player = &self->players[number - 1];
    struct Element {
      const char16_t* format;
      uiXuiHandle* field;
    };
    const Element elements[] = {
        {u"scrollList%d", &player->scrollList},
        {u"judgeName%d", &player->judgeName},
        {u"judgeDescription%d", &player->judgeDescription},
        {u"misc%d", &player->misc},
        {u"selectedJudge%d", &player->judgeImage},
    };
    for (const Element& element : elements) {
      gl::glStringUnicodePrintf(text, kTextChars, element.format, number);
      uiXuiElementGetChildById(self->scene.scene.handle, text, element.field);
    }
    XuiElementSetShow(player->judgeImage, 0);
    player->owner = self;
    player->finalJudge = 0;
    if (number - 1 < kJudgeSelectionSlots) {
      uiXuiHandle* clock = ClockElement(self, kJudgeClock, number - 1);
      gl::glStringUnicodePrintf(text, kTextChars, u"clock%d", number);
      uiXuiElementGetChildById(self->scene.scene.handle, text, clock);
      uiXuiElementGetChildById(*clock, u"hour_hand", ClockElement(self, kJudgeClockHand, number - 1));
      uiXuiElementGetChildById(*clock, u"countdown", ClockElement(self, kJudgeClockCountdown, number - 1));
    }
  }
  self->inboxHandler = live::liveMsgsInboxRegisterHandler(JudgeSelection_meLiveMessageHandler, kLiveMsgFirst, kLiveMsgLast, 0, self);
  JudgeSelection___MeInitPlayers(self);
  for (int32_t& pick : self->slotPicks) {
    pick = -1;
  }
  self->picksSent = 0;
  self->finished = 0;
  XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityLeft, 0);
  XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityRight, 0);
  XuiClass_Scene_Pinata__ModifyAbility(SceneOf(self), kAbilityBack, 0);
  if (IsSessionClient()) {
    live::liveSessionInst_s* client = Session();
    if (IsCompetitionSession(client)) {
      live::meLiveSessionGroupSendToSingleBox(client, 0xFFFFFFFFu, live::liveSessionInstGetHostAddress(client), 1, kMsgJoinedSelection, 4, nullptr, nullptr, 0, 0);
    }
  }
  self->blur = nullptr;
  auto* blur = New<fx::effectScreenBlur>();
  if (blur == nullptr) {
    self->blur = nullptr;
    return 1;
  }
  fx::effectBase__effectBase(&blur->base, self->scene.scene.system->scene, kBlurEffectList);
  const uint32_t flags = blur->base.flags;
  blur->manualTime = 1;
  blur->holdForever = 1;
  blur->faded = 0;
  blur->base.flags = flags | 3;
  blur->base.vtable = fx::effectScreenBlurGetFuncs();
  blur->fadeInTime = kBlurStrength;
  blur->holdTime = kBlurStrength;
  blur->time = 0.0f;
  blur->strength = 1.0f;
  self->blur = blur;
  return 1;
}
DETIP_NATIVE(sub_825EABB0, JudgeSelection__OnInit);

// JudgeSelection::OnTick(this, seconds): each local player who has not picked has its clock run down (its wheel spun
// with the time left; at 0 a judge is picked for it and its clock hidden); the host runs the AI players' clocks and
// picks for them; a list a player has not finished is navigated forward. Once every list is done (the host, or a client
// whose picks were sent), the finish delay runs down, then the selection finishes and the screen closes.
void JudgeSelection__OnTick(uiJudgeSelection_s* self, float seconds) {
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  bool humansPicked = true;
  for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
    uiJudgeSelectionPlayer_s* player = &self->players[slot];
    const int8_t user = slot < kJudgeSelectionSlots ? CompetitionLobbySlotGetPlayer(CompetitionLobbyGetSlot(lobby, slot)) : static_cast<int8_t>(-1);
    if (slot < kJudgeSelectionSlots) {
      const int32_t isAi = player->isAi;
      if (isAi == 0 && user > -1) {
        if (player->picked == 0) {
          humansPicked = false;
          const uint32_t key = static_cast<uint32_t>(static_cast<int32_t>(user));
          if (live::liveSessionGroupUserIsSet(kSessionCompetition, key) != 0 && live::liveSessionGroupUserIsLocal(kSessionCompetition, key) != 0 && player->canPick == 0) {
            const float timer = player->pickTimer;
            if (timer > 0.0f) {
              const float left = timer - seconds;
              player->pickTimer = left;
              if (!(left > 0.0f)) {
                JudgeSelection___MeSelectJudgeForSlot(self, slot);
                XuiElementSetShow(*ClockElement(self, kJudgeClock, slot), 0);
              } else {
                const float turn = std::max(0.0f, left) / self->pickTime;
                JudgeSelection__MeSpinSlotWheel(self, slot, turn);
              }
            }
          }
        }
      } else {
        uiXuiScrollyList_s* list = player->list;
        if (list != nullptr && live::liveSessionInstIsHosting(kSessionCompetition) != 0 && !(isAi == 0 && user > -1)) {
          if (player->aiTimer > 0.0f) {
            player->aiTimer -= seconds;
          }
          if (!(player->aiTimer > 0.0f) && uiXuiScrollyListGetState(list) == kListIdle && JudgeAt(self, uiXuiScrollyListGetSelection(list))->state == kJudgeFree) {
            JudgeSelection___MeSelectJudgeForSlot(self, slot);
          }
        }
      }
    }
    if (player->canPick == 0 || player->list == nullptr || player->picked != 0) {
      continue;
    }
    if (slot == kAiSlot && humansPicked && live::liveSessionInstIsHosting(kSessionCompetition) != 0) {
      JudgeSelection___MeTickAiPlayers(self, seconds);
      if (player->picked != 0) {
        continue;
      }
    }
    uiXuiScrollyList_s* list = player->list;
    const int32_t state = uiXuiScrollyListGetState(list);
    if (state != kListDone && state == kListIdle) {
      XuiClassPinataScrollyList___MeNavigateForward(list, 0, 1);
    }
  }
  if (self->finished != 0) {
    return;
  }
  if (IsSessionClient()) {
    if (self->picksSent == 0) {
      return;
    }
  } else {
    for (const uiJudgeSelectionPlayer_s& player : self->players) {
      if (player.picked == 0 && uiXuiScrollyListGetState(player.list) != kListDone) {
        return;
      }
    }
    for (const uiJudgeSelectionPlayer_s& player : self->players) {
      const int32_t state = uiXuiScrollyListGetState(player.list);
      if (state != kListIdle && state != kListDone) {
        return;
      }
    }
  }
  self->finishDelay -= seconds;
  if (self->finishDelay > 0.0f) {
    return;
  }
  JudgeSelection___MeFinishSelection(self);
  XuiClass_Scene__Close(&self->scene.scene);
  self->finished = 1;
}
DETIP_NATIVE(sub_825EB2F8, JudgeSelection__OnTick);

// A player's judge once the selection finished (-1 for none) and its judge list, which the show reads inline.
int32_t JudgeSelectionGetFinalJudge(const uiJudgeSelection_s* self, uint32_t player) {
  return self->players[player].finalJudge;
}

uiXuiScrollyList_s* JudgeSelectionGetList(uiJudgeSelection_s* self, uint32_t player) {
  return self->players[player].list;
}

namespace {

// The classes that find nothing of their own (the original's switch on class - 1).
bool ClassFindsNothing(uint32_t cls) {
  switch (cls) {
    case 1: case 3: case 4: case 7: case 8: case 23: case 29: case 30: case 31: case 32: case 33: case 37: case 38: case 44:
      return true;
    default:
      return false;
  }
}

// The tags that search as class 46: 917, 173, 859, 906, 2162, 2168 and 2169.
bool SearchesByTag(int32_t tag) {
  return tag == 917 || tag == 173 || tag == 859 || tag == 906 || tag == 2162 || (tag > 2167 && tag <= 2169);
}

cursor::cursorInst_s* CursorOf(const uiAvatarFinder_s* self) {
  return reinterpret_cast<cursor::cursorInst_s*>(self->scene.scene.owner.get());
}

// The focus of the camera focus goal of the cursor's camera owner (the remote cursor's camera is its partner's, the partner already
// looked up), null for none.
entity::entityMindPincamCouchFocus_s* CameraFocus(cursor::cursorInst_s* cursor, cursor::cursorInst_s* partner, int32_t remote) {
  cursor::cursorInst_s* owner = remote != 0 ? partner : cursor;
  if (cursor::cursorInstGetRemote(owner) != 0) {
    owner = cursor::cursorInstGetPartnerCursor(owner);
  }
  const actor::actorMindInst_s* mind = actor::ActorOf(cursor::cursorInstGetCameraAvatar(owner))->mind;
  for (ds::dsLinkedListNode_s* node = mind->_goal.sentinel.nextPtr; node != nullptr; node = node->nextPtr) {
    if (reinterpret_cast<const actor::actorMindGoal_s*>(node)->id == kGoalCameraFocus) {
      return entity::CouchFocusOf(reinterpret_cast<actor::actorMindGoal_AvatarCamCouchSocial_s*>(node));
    }
  }
  return nullptr;
}

const uiAvatarFinderParams_s* FinderParams(uiAvatarFinder_s* self) {
  return static_cast<const uiAvatarFinderParams_s*>(XuiClass_Scene_Pinata__MeGetDefaultResource(&self->scene, self->scene.scene.sceneId, kParamsName));
}

}  // namespace

// The found avatar a finder's scrolly list entry stands for: the data AvatarFinder_meFindAvatars gave it (the entry's
// +140, read inline by the original).
const uiAvatarFinderTarget_s* XuiClassPinataScrollyListItemGetTarget(const uiXuiScrollyListItem_s* item) {
  return static_cast<const uiAvatarFinderTarget_s*>(item->data.get());
}

// AvatarFinder::OnInit(this, init): the finder the shoulder buttons open (cursorInstTickMenus), on the avatar under the
// cursor when there is one: the avatars like it searched for (its class, or 46 and the named kinds for a few tags). With
// nothing under the cursor, a class that finds nothing of its own, or a pinata that is a resident (or has no body), the
// search is for class 0 and residents only; a visitor under the cursor finds the pinatas of a settled owner. Then the
// camera's goal held for the cursor, the close delay and marker art from the ui params, the cursor's tool tasks stopped,
// and the ui told when something was found. Returns 1.
uint32_t AvatarFinder__OnInit(uiAvatarFinder_s* self, const uiAvatarFinderInit_s* init) {
  RaiseOpenCounts(kUiStateOpenCount);
  avatar::avatarInst_s* avatar = init->avatar;
  int32_t cls = 0;
  uint32_t residentsOnly = 1;
  uint32_t byTag = 0;
  if (avatar != nullptr) {
    const uint32_t avatarClass = avatar->_pinata.tagClass;
    if (!(avatarClass - 1 <= 43 && ClassFindsNothing(avatarClass))) {
      cls = static_cast<int32_t>(avatarClass);
      residentsOnly = 0;
      if (avatarClass == 0) {
        const int32_t again = static_cast<int32_t>(avatar->_pinata.tagClass);
        const auto* body = reinterpret_cast<const entity::entityBodyPinataInst_s*>(actor::ActorOf(avatar)->body.get());
        if ((again == 0 || again == 2) && body != nullptr && entity::entityBodyGetHidden(body) == 0) {
          residentsOnly = 0;
        } else {
          residentsOnly = 1;
        }
      }
      if (SearchesByTag(avatar->_pinata.tag)) {
        byTag = 1;
        cls = kNoClass;
      }
    }
  }
  cursor::cursorInst_s* cursor = CursorOf(self);
  const uint32_t defaultOpen = cursor::meIsDefaultCursorOpen(cursor);
  cursor::cursorInst_s* partner = cursor::cursorInstGetPartnerCursor(cursor);
  if (partner != nullptr) {
    const int32_t remote = cursor::cursorInstGetRemote(cursor);
    entity::entityMindPincamCouchFocus_s* focus = CameraFocus(cursor, partner, remote);
    if (focus != nullptr) {
      focus->held[remote != 0 ? 1 : 0] = 1;
    }
  }
  self->list = nullptr;
  self->foundCount = 0;
  AvatarFinder_meFindAvatars(self, cls, residentsOnly, byTag, defaultOpen);
  const uiAvatarFinderParams_s* params = FinderParams(self);
  self->moveCursor = 1;
  self->closeDelay = params->closeDelay;
  self->movedBack = 0;
  self->movedForward = 0;
  self->markerArt = asset::assetManOpen(params->markerArt.c_str());
  self->scene.scene.takesFocus = 0;
  const int32_t remote = cursor::cursorInstGetRemote(cursor);
  support::supportPinataMsg_Send_CursorToolStopTasks(remote == 0 ? 1u : 0u, static_cast<uint32_t>(remote));
  if (self->foundCount != 0) {
    obj::objMsg_s msg;
    obj::objMsgInit(&msg, kMsgFinderOpened);
    uiSystemMessageHandler(&msg);
  }
  return 1;
}
DETIP_NATIVE(sub_825D8E70, AvatarFinder__OnInit);

// AvatarFinder::OnDestroy(this): the cursor forgets the finder's scene, the camera's goal let go, the found avatars'
// assets closed and their list destroyed, the marker art closed, the open counts lowered and the ui told.
void AvatarFinder__OnDestroy(uiAvatarFinder_s* self) {
  cursor::cursorInst_s* cursor = CursorOf(self);
  uint32_t* finderScene = cursor::cursorInstGetFinderScene(cursor);
  if (self->scene.scene.id == *finderScene) {
    *finderScene = 0xFFFFFFFFu;
  }
  cursor::cursorInst_s* partner = cursor::cursorInstGetPartnerCursor(cursor);
  if (partner != nullptr) {
    const int32_t remote = cursor::cursorInstGetRemote(cursor);
    entity::entityMindPincamCouchFocus_s* focus = CameraFocus(cursor, partner, remote);
    if (focus != nullptr) {
      focus->held[remote != 0 ? 1 : 0] = 0;
    }
  }
  if (self->foundCount != 0) {
    auto* const end = reinterpret_cast<uiAvatarFinderTarget_s*>(self->found.top.get());
    for (auto* target = reinterpret_cast<uiAvatarFinderTarget_s*>(self->found.base.get()); target < end; ++target) {
      if (target->image != nullptr) {
        asset::assetManCloseData(target->image);
        target->image = nullptr;
      }
      if (target->item != nullptr) {
        asset::assetManCloseData(target->item);
        target->item = nullptr;
      }
    }
    ds::dsList2Destruct(&self->found);
  }
  asset::assetManCloseData(self->markerArt);
  self->list = nullptr;
  LowerOpenCounts(kUiStateOpenCount);
  obj::objMsg_s msg;
  obj::objMsgInit(&msg, kMsgFinderOpened);
  uiSystemMessageHandler(&msg);
}
DETIP_NATIVE(sub_825D9180, AvatarFinder__OnDestroy);

// AvatarFinder::OnTick(this, seconds): with nothing found the finder closes at once. Otherwise (once its list is filled,
// and while the scene is not closing) the pad's shoulder buttons page the list back and forward; a new selection moves
// the cursor to the selected avatar (unless the camera is already near it) and tells the avatar; with nothing to move
// to, the close delay runs down and the finder closes. The finder follows the cursor on screen.
void AvatarFinder__OnTick(uiAvatarFinder_s* self, float seconds) {
  if (self->foundCount == 0) {
    self->scene.scene.vtable->closeImmediately(&self->scene.scene, 0);
    return;
  }
  uiXuiScrollyList_s* list = self->list;
  if (uiXuiScrollyListIsFilled(list) == 0) {
    return;
  }
  const int32_t transition = self->scene.scene.state;
  if (transition >= 3 && transition <= 5) {
    return;
  }
  cursor::cursorInst_s* cursor = CursorOf(self);
  const uint32_t buttons = cursor::cursorInstGetPadButtons(cursor);
  const uint32_t back = (buttons >> 8) & 1;
  const uint32_t forward = (buttons >> 9) & 1;
  if (back == forward) {
    if (self->movedBack != 0 || self->movedForward != 0) {
      *uiXuiScrollyListPaging(list) = 0;
      self->movedForward = 0;
      self->movedBack = 0;
    }
  } else if (back != 0) {
    if (self->movedBack == 0) {
      XuiClassPinataScrollyList__MeNavigateBack(list, 1, 1);
      self->movedForward = 0;
      self->moveCursor = 1;
      self->movedBack = 1;
    }
  } else if (self->movedForward == 0) {
    XuiClassPinataScrollyList___MeNavigateForward(list, 1, 1);
    self->moveCursor = 1;
    self->movedForward = 1;
    self->movedBack = 0;
  }
  ml::mlVec target;
  ml::mlVec pos;
  float radius = 0.0f;
  if (self->moveCursor != 0) {
    const uiAvatarFinderParams_s* params = FinderParams(self);
    uiXuiScrollyList_s* shown = self->list;
    self->closeDelay = params->closeDelay;
    if (uiXuiScrollyListGetState(shown) == 0) {
      const uiXuiScrollyListItem_s* item = XuiClassPinataScrollyListGetItemAt(shown, static_cast<int32_t>(uiXuiScrollyListGetSelection(shown)));
      const uiAvatarFinderTarget_s* holder = XuiClassPinataScrollyListItemGetTarget(item);
      if (holder->avatar != nullptr) {
        ml::mlVec focus;
        const float near = AvatarFinder_meGetCameraFocus(self, &focus);
        const uint32_t wateringCan = cursor::cursorMarkerGetMode(cursor::cursorInstGetMarker(cursor)) == kMarkerModeInteractRadius ? 1u : 0u;
        support::supportPinataAvatarGetInteractPosAndRadius(holder->avatar, &pos, &radius, wateringCan);
        target = pos;
        bool move = true;
        if (near != 0.0f) {
          const float distance = DistanceXZ(focus, pos);
          move = !(near < distance + radius * kReachScale);
        }
        if (move) {
          cursor::cursorInstSetPosAndRot(cursor, &target, nullptr, 0);
          cursor::cursorToolBagTickTargets(cursor::cursorInstGetBagTargets(cursor));
          avatar::avatarInst_s* selected = holder->avatar;
          obj::objMsg_s msg;
          obj::objMsgInit(&msg, kMsgCursorMoved);
          selected->objectInstance.func->message(&selected->objectInstance, &msg);
        }
      }
      self->moveCursor = 0;
    }
  } else {
    const float delay = self->closeDelay - seconds;
    self->closeDelay = delay;
    if (!(delay > 0.0f)) {
      XuiClass_Scene__Close(&self->scene.scene);
    }
  }
  const ml::mlVec* followed = cursor::cursorInstGetPosition(CursorOf(self));
  target = {followed->x, followed->y + kMarkerHeight, followed->z};
  float pixel[2];
  uint32_t onScreen = 0;
  // Native: in canvas units, the scene anchored to match (support_core.h, supportCamMapPosToCanvas).
  support::supportCamMapPosToCanvas(&target, pixel, &onScreen, 0);
  uiXuiElementSetPlacedOverWorld(self->scene.scene.handle);
  float width = 0.0f;
  float height = 0.0f;
  uiXuiElementGetBounds(self->scene.scene.handle, &width, &height);
  const float pixelX = pixel[0];
  const float pixelY = pixel[1];
  target = {pixelX - width * 0.5f, pixelY - height, 0.0f};
  uiXuiElementSetPosition(self->scene.scene.handle, &target);
}
DETIP_NATIVE(sub_825D9310, AvatarFinder__OnTick);

}  // namespace detip::native::ui
