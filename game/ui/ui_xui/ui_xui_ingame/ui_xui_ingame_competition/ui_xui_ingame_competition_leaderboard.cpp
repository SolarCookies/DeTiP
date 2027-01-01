// ui_xui_ingame_competition_leaderboard, native: the competition's leaderboard (CompetitionLeaderboard, scene 105) with
// its list (CompetitionLeaderboardItems: a dsList2_s of entries at +100, each with its rank, name, xuid and score), the
// judge's speech line (JudgeTalk, scene 102), and the list callbacks of the competition's lobby and the judge selection
// (its list finished and its live message handler).

#include <algorithm>
#include <bit>
#include <cstdint>

#include "core/native.h"
#include "game/ds/ds_list2.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/support/support_pinata_competition.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_support.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_lobby_data.h"
#include "ml/ml_fpu.h"

namespace detip::native::ui {

namespace {

constexpr float kVariants = 2.0f;
constexpr uint32_t kTextChars = 2048;
constexpr uint32_t kSeedMultiplier = 0x0019660Du;  // the Numerical Recipes LCG
constexpr uint32_t kSeedIncrement = 0x3C6EF35Fu;
constexpr uint32_t kSceneJudgeTalk = 102;
constexpr uint32_t kSceneLeaderboard = 105;
constexpr uint32_t kJudgeSlots = 4;

// The judge selection's messages.
constexpr uint32_t kMsgPickForSlot = 450;
constexpr uint32_t kMsgJudgePicked = 451;
constexpr uint32_t kMsgJoinedSelection = 453;
constexpr uint32_t kMsgSelectionDone = 455;

// The leaderboard's ui actions (message 295).
constexpr uint32_t kMsgUiAction = 295;
constexpr int32_t kNoAction = 220;
constexpr int32_t kActionReview = 1;
constexpr int32_t kActionGamerCard = 2;
constexpr int32_t kActionBack = 81;
constexpr int32_t kActionClose = 82;
constexpr uint32_t kNoScene = 0xEEEEEEEEu;
constexpr uint32_t kSceneIdLimit = 0x00960000u;

uiXuiClassStatics_s g_itemsClass;        // 0x83D1FACC, 0x83D1FAC8
uiXuiClassStatics_s g_leaderboardClass;  // 0x83D1FAC4, 0x83D1FAC0

// A ui action message (295): the action pressed (its kind first), the handled word (+12) and the user (the byte at
// +16).
struct uiObjMsgUiAction_s {
  obj::objMsg_s head;
  Ptr<const int32_t> action;  // +4
  Ptr<const void> trigger;    // +8 the action's trigger (supportPinataMsgAction_s): the handled word comes after it
  uint32_t handled;           // +12
  uint8_t user;               // +16
};

const uiCompetitionLeaderboardEntry_s* EntryAt(const uiCompetitionLeaderboardItems_s* items, uint32_t index) {
  return reinterpret_cast<const uiCompetitionLeaderboardEntry_s*>(items->entries.base.get() + items->entries.blockSize * index);
}

uiJudgeSelectionJudge_s* JudgeAt(uiJudgeSelection_s* self, uint32_t index) {
  return reinterpret_cast<uiJudgeSelectionJudge_s*>(self->judges.base.get() + self->judges.blockSize * index);
}

live::liveSessionInst_s* Session() {
  return live::liveSessionsGetCurrent();
}

bool IsSessionClient() {
  live::liveSessionInst_s* session = Session();
  return session != nullptr && live::liveSessionInstGetState(session) != 0 && live::liveSessionInstGetIsHost(session) == 0;
}

// The next step of a judge talk seed.
uint32_t StepSeed(uint32_t seed) {
  return seed * kSeedMultiplier + kSeedIncrement;
}

// vtbl_JudgeTalk: the pinata scene's table with the talk's init.
const uiXuiSceneFuncs_s* JudgeTalkVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void*) { return JudgeTalk__OnInit(SceneAs<uiJudgeTalk_s>(scene)); };
  });
}

// A leaderboard unit's one link, as the original sets it inline: no kind, its data 1, an empty game id (id 0, this
// box's key) and shown; the unit has at least that link.
void SetUnitDefaults(uiXuiHyperListUnit_s* unit) {
  uiXuiHyperListLink_s& link = unit->links[0];
  link.kind = 0;
  link.data = 1;
  link.gameId.id = 0;
  link.gameId.key = 0xFF;
  link.gameId.unknown_03 = 0;
  link.gameId.save = 0;
  link.shown = 1;
  unit->linkCount = std::max(unit->linkCount, 1u);
}

// vtbl_CompetitionLeaderboardItems: the hyper list's table with the journal entry option list's message map, the
// list's destructor and unit init, and the frontend search list's item count.
const uiXuiHyperListFuncs_s* LeaderboardItemsVtable() {
  return ClassTable<uiXuiHyperListFuncs_s>([](uiXuiHyperListFuncs_s& table) {
    table = *XuiClassPinataHyperList_cGetFuncs();
    table.list.impl.dispatchMessageMap = JournalEntryOptionList__DispatchMessageMap;
    table.list.deletingDestructor = +[](void* list, uint32_t flags) -> void* { return CompetitionLeaderboardItems__scalar_deleting_dtor(static_cast<uiCompetitionLeaderboardItems_s*>(list), flags); };
    // The leaderboard items share the search list items' layout up to the count (+120), as the original relies on.
    table.list.getItemCount = +[](void* list) { return static_cast<int32_t>(FrontendSearchListItems__GetItemCount(static_cast<uiFrontendSearchListItems_s*>(list))); };
    table.initHyperListUnit = +[](void* list, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) { return CompetitionLeaderboardItems___MeInitHyperListUnit(static_cast<uiCompetitionLeaderboardItems_s*>(list), unit, item, index); };
  });
}

// vtbl_CompetitionLeaderboard: the pinata scene's table with the leaderboard's init, destroy, tick and message handler.
const uiXuiSceneFuncs_s* LeaderboardVtable() {
  return ClassTable<uiXuiSceneFuncs_s>([](uiXuiSceneFuncs_s& table) {
    table = *XuiClass_Scene_PinataGetFuncs();
    table.onInit = +[](uiXuiScene_s* scene, void* init) { return CompetitionLeaderboard__OnInit(SceneAs<uiCompetitionLeaderboard_s>(scene), static_cast<const uiCompetitionLeaderboardInit_s*>(init)); };
    table.onDestroy = +[](uiXuiScene_s* scene) { CompetitionLeaderboard__OnDestroy(SceneAs<uiCompetitionLeaderboard_s>(scene)); };
    table.onTick = +[](uiXuiScene_s* scene, float seconds) { CompetitionLeaderboard__OnTick(SceneAs<uiCompetitionLeaderboard_s>(scene), seconds); };
    table.gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { CompetitionLeaderboard__GameMessageHandler(SceneAs<uiCompetitionLeaderboard_s>(scene), msg); };
  });
}

}  // namespace

// JudgeTalk::CreateInstance(hObj, out): a new judge talk line (scene 102). kXuiOk, or kXuiOutOfMemory.
int32_t JudgeTalk__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiJudgeTalk_s>(object, out, kSceneJudgeTalk, JudgeTalkVtable(), [](uiJudgeTalk_s* talk) { talk->text = 0; });
}
DETIP_NATIVE(sub_825ECD08, JudgeTalk__CreateInstance);

// JudgeTalk::OnInit(this): the text of the language's script (the left aligned one for languages 8 to 11) kept and the
// other hidden; the random seed taken from the competition or the time since boot, and during a competition stepped
// once and the line emptied and hidden. Returns 1.
uint32_t JudgeTalk__OnInit(uiJudgeTalk_s* self) {
  uiXuiHandle other = 0;
  const int32_t language = loc::locGetLanguage();
  const bool eastAsian = language >= 8 && language <= 11;
  uiXuiElementGetChildById(self->scene.scene.handle, eastAsian ? u"judgeTextLeftAligned" : u"judgeText", &self->text);
  uiXuiElementGetChildById(self->scene.scene.handle, eastAsian ? u"judgeText" : u"judgeTextLeftAligned", &other);
  XuiElementSetShow(other, 0);
  uint32_t seed = support::supportPinataCompetitionGetWorkspace()->shared[support::kCompetitionSharedJudgeTalkSeed];
  if (seed == 0) {
    seed = static_cast<uint32_t>(platform::QueryPerformanceCounter() - platform::platformGetBootCounter());
  }
  self->seed = seed;
  if (support::supportPinataCompetitionGetLobby() == nullptr) {
    return 1;
  }
  self->seed = StepSeed(self->seed);
  self->kind = 0;
  uiXuiTextElementSetText(self->text, nullptr);
  if (uiXuiElementIsShown(self->scene.scene.handle) != 0) {
    XuiElementSetShow(self->scene.scene.handle, 0);
  }
  return 1;
}
DETIP_NATIVE(sub_825ECD80, JudgeTalk__OnInit);

// CompetitionLeaderboardItems::GetObjectFromHandle(handle): the leaderboard list object of a handle.
uiCompetitionLeaderboardItems_s* CompetitionLeaderboardItems__GetObjectFromHandle(uiXuiHandle handle) {
  return static_cast<uiCompetitionLeaderboardItems_s*>(ObjectOfClass(handle, g_itemsClass, u"CompetitionLeaderboardItems", u"XuiList"));
}
DETIP_NATIVE(sub_825ED080, CompetitionLeaderboardItems__GetObjectFromHandle);

// CompetitionLeaderboardItems::CreateInstance(hObj, out): a new leaderboard list. kXuiOk, or kXuiOutOfMemory.
int32_t CompetitionLeaderboardItems__CreateInstance(uiXuiHandle object, void** out) {
  uiCompetitionLeaderboardItems_s* items = AllocInstance<uiCompetitionLeaderboardItems_s>(out);
  if (items == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClassList_c__XuiClassList_c(&items->list);
  items->selectionChanged = nullptr;
  items->entryVisual[0] = 0;
  items->unknown_60 = 0;
  items->list.vtable = &LeaderboardItemsVtable()->list;
  items->count = 0;
  items->showScores = 0;
  items->locText = nullptr;
  items->list.handle = object;
  *out = items;
  return kXuiOk;
}
DETIP_NATIVE(sub_825ED0F8, CompetitionLeaderboardItems__CreateInstance);

// CompetitionLeaderboard::CreateInstance(hObj, out): a new leaderboard (scene 105). kXuiOk, or kXuiOutOfMemory.
int32_t CompetitionLeaderboard__CreateInstance(uiXuiHandle object, void** out) {
  return CreateSceneInstance<uiCompetitionLeaderboard_s>(object, out, kSceneLeaderboard, LeaderboardVtable(), [](uiCompetitionLeaderboard_s* board) {
    board->list = 0;
    board->cursorHint = 0;
  });
}
DETIP_NATIVE(sub_825ED180, CompetitionLeaderboard__CreateInstance);

// CompetitionLeaderboard::OnDestroy(this): the cursor deleted.
void CompetitionLeaderboard__OnDestroy(uiCompetitionLeaderboard_s* self) {
  JournalCursor_Delete(self->cursor);
  self->cursor = nullptr;
}
DETIP_NATIVE(sub_825ED4D8, CompetitionLeaderboard__OnDestroy);

// CompetitionLeaderboard::OnTick(this, seconds): the cursor ticks when there is one.
void CompetitionLeaderboard__OnTick(uiCompetitionLeaderboard_s* self, float seconds) {
  JournalCursor_s* cursor = self->cursor;
  if (cursor == nullptr) {
    return;
  }
  JournalCursor__Tick(cursor, seconds);
}
DETIP_NATIVE(sub_825ED510, CompetitionLeaderboard__OnTick);

// CompetitionLeaderboard::SetCursorStuff(this, a, data, position, x, y, z): the cursor sent to the position (lit while
// the selected unit's link shows and links somewhere) and its hint shown; the leaderboard's selection callback gets the selected entry's xuid.
void CompetitionLeaderboard__SetCursorStuff(uiCompetitionLeaderboard_s* self, uint32_t, void* data, const ml::mlVec2* position, double x, double y, double z) {
  const auto* const unit = static_cast<const uiXuiHyperListUnit_s*>(data);
  const uiXuiHyperListLink_s& link = unit->links[unit->selected];
  JournalCursor_s* cursor = self->cursor;
  if (cursor != nullptr) {
    const uint32_t hintPending = static_cast<uint32_t>(self->cursorHintPending);
    const uint32_t live = link.shown != 0 && link.kind != 0 ? 1u : 0u;
    JournalCursor__SetWanted(cursor, 0, 1, position, x, y, z, 1.0f, live != 0 ? 1u : 0u, hintPending, 1);
    XuiElementSetShow(self->cursorHint, 1);
    self->cursorHintPending = 0;
  }
  if (self->selection == nullptr) {
    return;
  }
  uiCompetitionLeaderboardItems_s* items = CompetitionLeaderboardItems__GetObjectFromHandle(self->list);
  const int32_t selected = XuiContainerGetCurSel(items->list.handle);
  const uint64_t aid = EntryAt(items, static_cast<uint32_t>(selected))->xuid;
  const int32_t selection = XuiContainerGetCurSel(items->list.handle);
  self->selection(self->context, static_cast<uint32_t>(selection), aid);
}
DETIP_NATIVE(sub_825ED890, CompetitionLeaderboard__SetCursorStuff);

// CompetitionLeaderboardItems::scalar_deleting_dtor(this, flags): its entries destroyed when it has some, then the
// XuiClassList_c part (its items freed), and the list freed when bit 0 of flags is set. Returns this.
uiCompetitionLeaderboardItems_s* CompetitionLeaderboardItems__scalar_deleting_dtor(uiCompetitionLeaderboardItems_s* self, uint32_t flags) {
  self->list.vtable = &LeaderboardItemsVtable()->list;
  if (self->entries.blockSize != 0 && reinterpret_cast<uintptr_t>(self->entries.base.get()) != UINTPTR_MAX) {
    ds::dsList2Destruct(&self->entries);
  }
  ds::dsList_s* items = self->list.items;
  self->count = 0;
  self->list.vtable = XuiClassList_cGetFuncs();
  FreeInstance(items);
  self->list.items = nullptr;
  if ((flags & 1) != 0) {
    FreeInstance(self);
  }
  return self;
}
DETIP_NATIVE(sub_825ED998, CompetitionLeaderboardItems__scalar_deleting_dtor);

// CompetitionLeaderboardItems::_MeInitHyperListUnit(this, unit, item, index): the unit's defaults, the entry's rank (a
// number, or the "unplacedLabel" loc text) in an html text, its name (or "No Player"), and its score when the list
// shows scores. Returns 1.
uint32_t CompetitionLeaderboardItems___MeInitHyperListUnit(uiCompetitionLeaderboardItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index) {
  char16_t* text = uiTextBuffer();
  const uiCompetitionLeaderboardEntry_s* entry = EntryAt(self, index);
  SetUnitDefaults(unit);
  const int32_t rank = entry->rank;
  if (rank >= 0) {
    gl::glStringUnicodePrintf(text, kTextChars, u"%d", rank);
  } else {
    char tag[256];
    loc::meMangleTagName("text", "unplacedLabel", tag, 256);
    loc::meGetStringFromTagInOpenAsset(self->locText, tag, text, kTextChars, 0);
  }
  uiXuiHtmlText_s* html = uiXuiHtmlTextCreate();
  item->slots[0].text = html;
  uiTextExpandIconTokens(html, text, 0, 0, 8, 0);
  const char16_t* name = entry->name;
  if (name == nullptr) {
    gl::glStringUnicodePrintf(text, kTextChars, u"No Player");
    name = text;
  }
  uiXuiClassListItemSetText(item, 1, name);
  if (self->showScores != 0) {
    gl::glStringUnicodePrintf(text, kTextChars, u"%0.3f", static_cast<double>(entry->score));
    uiXuiClassListItemSetText(item, 2, text);
  }
  return 1;
}
DETIP_NATIVE(sub_825EDA20, CompetitionLeaderboardItems___MeInitHyperListUnit);

// uiXuiIngameCompetitionLeaderboardRegisterClasses(): the leaderboard and its list registered.
void uiXuiIngameCompetitionLeaderboardRegisterClasses() {
  const uiXuiClassRegistration_s classes[] = {
      {u"CompetitionLeaderboard", u"XuiScene", CompetitionLeaderboard__CreateInstance, XuiShared_XuiClassDestroyInstance, &g_leaderboardClass},
      {u"CompetitionLeaderboardItems", u"XuiList", CompetitionLeaderboardItems__CreateInstance, JournalVillageGossipList__DestroyInstance, &g_itemsClass},
  };
  RegisterClasses(classes);
}
DETIP_NATIVE(sub_825EDBA0, uiXuiIngameCompetitionLeaderboardRegisterClasses);

// CompetitionLeaderboard_meSelectionChangeCallback(list, a, data, position, x, y, z): the leaderboard that owns the list
// moves its cursor.
void CompetitionLeaderboard_meSelectionChangeCallback(uiXuiHandle list, uint32_t a, void* data, const ml::mlVec2* position, double x, double y, double z) {
  uiXuiHandle parent = 0;
  uiXuiElementGetParent(list, &parent);
  auto* board = static_cast<uiCompetitionLeaderboard_s*>(ObjectOfClass(parent, g_leaderboardClass, u"CompetitionLeaderboard", u"XuiScene"));
  CompetitionLeaderboard__SetCursorStuff(board, a, data, position, x, y, z);
}
DETIP_NATIVE(sub_825EDCD0, CompetitionLeaderboard_meSelectionChangeCallback);

// The lobby's judge list item fill (name proposed: CompetitionLeaderboard_FillLobbyItem)(list, index, a, b, player):
// the judge's shown description and name (its real name once taken) on the player's elements; for a player who is not
// the AI's, the player of the list's user among the lobby's four slots gets its A prompt while the judge is free.
void CompetitionLeaderboard__FillLobbyItem(uiXuiScrollyList_s* self, uint32_t index, uint32_t, uint32_t, uiJudgeSelectionPlayer_s* item) {
  uiJudgeSelection_s* owner = item->owner;
  const uiJudgeSelectionJudge_s* entry = JudgeAt(owner, index);
  uiXuiTextElementSetText(item->judgeDescription, entry->shownText);
  uiXuiTextElementSetText(item->judgeName, entry->state == 4 ? entry->name.get() : entry->shownName.get());
  if (item->isAi != 0) {
    return;
  }
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  const uint8_t user = uiXuiScrollyListGetUser(self);
  for (uint32_t player = 0; player < kJudgeSlots; ++player) {
    if (CompetitionLobbySlotGetUser(CompetitionLobbyGetSlot(lobby, player)) == user) {
      JudgeSelection__MeSetSlotPrompt(static_cast<int32_t>(player), entry->state == 0 ? 1u : 0u);
      return;
    }
  }
}
DETIP_NATIVE(sub_825EC990, CompetitionLeaderboard__FillLobbyItem);

// JudgeSelection::ScrollyListFinished(list, judge, player): a player's list settled on judge. The host takes the judge
// for the player when nobody has it; a client sends the pick to the host (message 451). The list is no longer
// selected. Returns 0.
uint32_t JudgeSelection__ScrollyListFinished(uiXuiScrollyList_s*, uint32_t judge, uiJudgeSelectionPlayer_s* player) {
  uiJudgeSelection_s* self = player->owner;
  uint32_t slot = 0xFFFFFFFFu;
  for (uint32_t index = 0; index < kJudgeSelectionPlayers; ++index) {
    if (&self->players[index] == player) {
      slot = index;
    }
  }
  uiJudgePickedMsg_s msg{};
  msg.judge = judge;
  msg.slot = slot;
  if (!IsSessionClient()) {
    if (JudgeAt(self, judge)->slot == -1) {
      JudgeSelection___MeSelectJudge(self, judge, player);
    }
    return 0;
  }
  live::liveSessionInst_s* session = Session();
  const uint8_t host = live::liveSessionInstGetOwnMember(session);
  const int32_t kind = live::liveSessionInstGetState(session);
  if ((kind == 2 || kind == 4 || kind == 3) && static_cast<int8_t>(host) != -1) {
    live::liveSessionGroup_s* members = live::liveSessionInstGetMembers(session);
    const live::liveConnection_s* member = live::liveSessionGroupGetConnection(members, static_cast<int8_t>(host));
    if (member != nullptr && (live::liveConnectionGetFlags(member) & 1) != 0) {
      void* address = live::liveSessionGroupGetAddress(members, host);
      if (address != nullptr) {
        live::liveMsgsOutboxSendEx(0, 101, 1, kMsgJudgePicked, 4, &msg, nullptr, 0, address, 0, 1, 0, 0);
      }
    }
  }
  *uiXuiScrollyListEnabled(player->list) = 0;
  return 0;
}
DETIP_NATIVE(sub_825ECA58, JudgeSelection__ScrollyListFinished);

// JudgeSelection_meLiveMessageHandler(peer, data, offset, address, this): the judge selection's live messages: a pick
// request (450) picked for its slot, a pick (451) handled, a client joined (453) answered with the picks so far, the
// picks done (455) kept per player and marked sent. Returns 0. The message's bytes are read through the opaque
// liveMsg_s view the unpacks take.
uint32_t JudgeSelection_meLiveMessageHandler(live::liveSessionUser_s* peer, const uint8_t* data, uint32_t offset, [[maybe_unused]] const live::liveNetworkAddress_s* address, void* context) {
  auto* self = static_cast<uiJudgeSelection_s*>(context);
  live::liveMsg_s* const message = reinterpret_cast<live::liveMsg_s*>(const_cast<uint8_t*>(data));
  uint32_t header[4] = {};
  uint32_t picks[kJudgeSelectionPlayers] = {};
  live::netPackInstCompressFrom(live::liveMsgsGetNetPack(), message, header, 0, offset);
  const uint32_t id = header[0] & 0xFFFF;
  const uint8_t key = live::liveMsgsPeerGetKey(peer);
  switch (id) {
    case kMsgPickForSlot:
      live::liveMsgsInstUnpackUsingStaticBufferForEx(message, reinterpret_cast<uint8_t*>(header), nullptr, 0, offset);
      JudgeSelection___MeSelectJudgeForSlot(self, header[0]);
      break;
    case kMsgJudgePicked:
      JudgeSelection___MeOnSelectJudgeMessage(self, offset, message, key);
      break;
    case kMsgJoinedSelection:
      JudgeSelection___MeSendSelections(self);
      break;
    case kMsgSelectionDone:
      live::liveMsgsInstUnpackUsingStaticBufferForEx(message, reinterpret_cast<uint8_t*>(picks), nullptr, 0, offset);
      for (uint32_t slot = 0; slot < kJudgeSelectionPlayers; ++slot) {
        self->players[slot].finalJudge = static_cast<int32_t>(picks[slot]);
      }
      self->picksSent = 1;
      break;
    default:
      break;
  }
  return 0;
}
DETIP_NATIVE(sub_825ECBC8, JudgeSelection_meLiveMessageHandler);

// JudgeTalk::SetText(this, tag, kind): the judge's line of kind for the judge of tag (its seed stepped first for the
// line's variant, 0 or 1): none (0, hidden), its greeting (1) or a consider line (2, by variant) from the judge texts
// of the lobby's loc text, or one of the lobby's comment lines (3 to 5, by variant). Shown when it has a line.
void JudgeTalk__SetText(uiJudgeTalk_s* self, uint32_t tag, uint32_t kind) {
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby == nullptr) {
    return;
  }
  const uint32_t seed = StepSeed(self->seed);
  self->seed = seed;
  self->kind = kind;
  const float unit = std::bit_cast<float>((seed & 0x007FFFFFu) | 0x3F800000u) - 1.0f;
  const uint32_t variant = static_cast<uint32_t>(ml::fpu::ConvertToInt32TowardZero(static_cast<double>(unit * kVariants)));
  const char16_t* text = nullptr;
  uint32_t shown = 1;
  char lineName[2048];
  const auto lineFromTexts = [&](const char* format, uint32_t number) {
    lineName[0] = 0;
    const char* name = support::supportPinataTagGetShortestName(static_cast<int32_t>(tag));
    libcmt::sprintf_s(lineName, sizeof(lineName), format, name, number);
    return uiLocTextGetText(CompetitionLobbyGetJudgeTexts(lobby, tag), "judge", lineName);
  };
  switch (kind) {
    case 0:
      shown = 0;
      break;
    case 1:
      text = lineFromTexts("%s_Greeting%u", 0);
      break;
    case 2:
      text = lineFromTexts("%s_Consider%u", variant);
      break;
    case 3:
    case 4:
    case 5:
      text = CompetitionLobby__GetJudgeCommentText(lobby, tag, kind - 2, variant);
      break;
    default:
      break;
  }
  uiXuiTextElementSetText(self->text, text);
  if (static_cast<uint32_t>(uiXuiElementIsShown(self->scene.scene.handle)) != shown) {
    XuiElementSetShow(self->scene.scene.handle, shown);
  }
}
DETIP_NATIVE(sub_825ECEA8, JudgeTalk__SetText);

// CompetitionLeaderboard::OnInit(this, init): the leaderboard of init: the labels (without a custom label the player
// label widens to 650), the list and cursor elements, the list given the selection callback, the rank texts and the
// entries, the cursor's visual set to the local player's slot, and a journal cursor made (hidden until the first
// selection). Returns 1.
uint32_t CompetitionLeaderboard__OnInit(uiCompetitionLeaderboard_s* self, const uiCompetitionLeaderboardInit_s* init) {
  constexpr float kWideLabel = 650.0f;
  self->selection = init->selection;
  self->owner = init->owner;
  self->context = init->context;
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"titleLabel", 0);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"rankLabel", 0);
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"playerLabel", 0);
  if (init->custom != 0) {
    XuiClass_Scene_Pinata__SetElementLocTextById(&self->scene, u"customLabel", 0);
  } else {
    uiXuiHandle custom = 0;
    uiXuiHandle label = 0;
    uiXuiElementGetChildById(self->scene.scene.handle, u"customLabel", &custom);
    XuiElementSetShow(custom, 0);
    uiXuiElementGetChildById(self->scene.scene.handle, u"playerLabel", &label);
    float width = 0.0f;
    float height = 0.0f;
    uiXuiElementGetBounds(label, &width, &height);
    support::CXuiElement_SetBounds(reinterpret_cast<uiXuiObject_s*>(&label), kWideLabel, height);
  }
  uiXuiElementGetChildById(self->scene.scene.handle, u"leaderboardDisplayList", &self->list);
  uiXuiElementGetChildById(self->scene.scene.handle, u"button_Cursor", &self->cursorHint);
  uiCompetitionLeaderboardItems_s* items = CompetitionLeaderboardItems__GetObjectFromHandle(self->list);
  items->selectionChanged = CompetitionLeaderboard_meSelectionChangeCallback;
  char locTextId[128];
  XuiClass_Scene_Pinata__GetStaticTextLoctextId(&self->scene, locTextId);
  const auto* locText = static_cast<const loc::locText_s*>(XuiClass_Scene_Pinata__GetStaticTextLoctext(self->scene.scene.desc.package, reinterpret_cast<const uint8_t*>(locTextId)));
  const ds::dsList2_s* source = init->entries;
  ds::dsList2_s* entries = &items->entries;
  if (items->entries.blockSize != 0 && reinterpret_cast<uintptr_t>(entries->base.get()) != UINTPTR_MAX) {
    // The list emptied in place: no blocks used, the top back at the base.
    entries->listSize = 0;
    entries->top = entries->base;
  }
  items->locText = locText;
  const int32_t custom = init->custom;
  items->showScores = custom;
  libcmt::wcsncpy_s(items->entryVisual, 32, custom != 0 ? u"competition_leaderboard_entry3" : u"competition_leaderboard_entry2", 31);
  ds::dsList2Clone(source, entries, 1);
  const uint32_t count = entries->listSize;
  items->list.inserting = 1;
  items->count = count;
  XuiListInsertItems(items->list.handle, 0, static_cast<int32_t>(count));
  items->list.inserting = 0;
  uiCompetitionLobby_s* lobby = support::supportPinataCompetitionGetLobby();
  if (lobby != nullptr) {
    uiXuiPropValue_s value{};
    uint32_t id = 0;
    uiXuiObjectGetPropertyId(self->cursorHint, u"Visual", &id);
    const uint8_t localUser = CompetitionLobbyGetLocalUser(lobby);
    uint32_t localSlot = 0xFFFFFFFFu;
    for (uint32_t slot = 0; slot < 4; ++slot) {
      if (CompetitionLobbySlotGetUser(CompetitionLobbyGetSlot(lobby, slot)) == localUser) {
        localSlot = slot;
        break;
      }
    }
    char16_t* text = uiTextBuffer();
    gl::glStringUnicodePrintf(text, kTextChars, u"NEW_journal_cursor%d", localSlot + 1);
    uiXuiPropValueFromString(text, kXuiPropTypeString, &value);
    uiXuiObjectSetProperty(self->cursorHint, id, 0, &value);
    uiXuiPropValueClear(&value);
  }
  JournalCursor_s* block = JournalCursor_New();
  JournalCursor_s* cursor = block != nullptr ? JournalCursor__JournalCursor(block, self->cursorHint, nullptr) : nullptr;
  self->cursor = cursor;
  // Retail quirk: without a cursor the two stores go to guest addresses 16 and 64; natively nothing is written then.
  if (cursor != nullptr) {
    JournalCursorSetLitAndOpacity(cursor, 1, 1.0f);
  }
  XuiElementSetShow(self->cursorHint, 0);
  self->cursorHintPending = 1;
  return 1;
}
DETIP_NATIVE(sub_825ED200, CompetitionLeaderboard__OnInit);

// CompetitionLeaderboard::GameMessageHandler(this, msg): the ui actions on the leaderboard (295): review the selected
// player (1) or show their gamer card (2) in a live session, back (81: the owner told, back to the scene it came from
// when that is a scene, else closed) and close (82: the owner told with 3). Each marks the message handled; then the
// pinata scene's handler.
void CompetitionLeaderboard__GameMessageHandler(uiCompetitionLeaderboard_s* self, obj::objMsg_s* msg) {
  if (msg->id == kMsgUiAction) {
    auto* action = reinterpret_cast<uiObjMsgUiAction_s*>(msg);
    const int32_t kind = action->action != nullptr ? *action->action : kNoAction;
    bool handled = true;
    if (kind == kActionReview || kind == kActionGamerCard) {
      const uiXuiHandle list = self->list;
      if (list != 0) {
        uiCompetitionLeaderboardItems_s* items = CompetitionLeaderboardItems__GetObjectFromHandle(list);
        if (XuiContainerGetCurSel(items->list.handle) > -1) {
          const uint32_t selected = static_cast<uint32_t>(XuiContainerGetCurSel(items->list.handle));
          // Retail reads the kind of no session at address 0; natively there is no session then.
          live::liveSessionInst_s* session = Session();
          if (kind == kActionReview) {
            const uint64_t xuid = EntryAt(items, selected)->xuid;
            if (session != nullptr && live::liveSessionInstGetKind(session) == 1) {
              const uint64_t* player = live::liveUserGroupGetMemberXuid(action->user);
              if (player != nullptr && *player != xuid) {
                const int32_t user = live::liveUserGroupGetDefault();
                if (user != -1) {
                  platform::online::ShowPlayerReviewUI(static_cast<uint32_t>(user), xuid);
                }
              }
            }
          } else if (session != nullptr && live::liveSessionInstGetKind(session) == 1) {
            const int32_t user = live::liveUserGroupGetDefault();
            if (user != -1) {
              platform::online::ShowGamerCardUI(static_cast<uint32_t>(user), EntryAt(items, selected)->xuid);
            }
          }
        }
      }
    } else if (kind == kActionBack) {
      if (self->owner != nullptr) {
        self->owner(self->context, 0);
      }
      const uint32_t back = static_cast<uint32_t>(self->scene.scene.childScene);
      if (static_cast<int32_t>(back) != -1 && back != kNoScene && (back & 0xFFFF0000u) < kSceneIdLimit) {
        XuiClass_Scene__NavigateBackToScene(&self->scene.scene, back);
      } else {
        XuiClass_Scene__Close(&self->scene.scene);
      }
    } else if (kind == kActionClose) {
      if (self->owner != nullptr) {
        self->owner(self->context, 3);
      }
      XuiClass_Scene__Close(&self->scene.scene);
    } else {
      handled = false;
    }
    if (handled) {
      action->handled = 1;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->scene, msg);
}
DETIP_NATIVE(sub_825ED528, CompetitionLeaderboard__GameMessageHandler);

}  // namespace detip::native::ui
