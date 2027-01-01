// ui_xui_ingame_journal_entry2, native: the journal's entry page of a pinata object (an animal, plant or item): its name,
// level, value and info text, the avatar viewer showing it, and the link some objects have.

#include <cstring>

#include "core/native.h"
#include "game/gl/gl_string/gl_string.h"
#include "game/loc/loc.h"
#include "game/obj/obj.h"
#include "game/player/player.h"
#include "game/player/player_types.h"
#include "game/stats/stats.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_views.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_info/ui_xui_ingame_avatar_info_screen.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_core_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal_alerts_support.h"

namespace detip::native::ui {

namespace {

constexpr int32_t kSceneEntry2 = 50;
constexpr int32_t kClassLinkA = 2;        // links through the stats' aid at +1984, its name at +1992
constexpr int32_t kClassSeedPacket = 28;
constexpr int32_t kClassLinkB = 30;       // links through the stats' aid at +1104, its name at +1112
constexpr int32_t kTagHiddenInfo = 541;
constexpr uint32_t kEventHiddenInfo = 42;
constexpr uint32_t kMsgOpenLink = 696;

constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionViewLink = 89;
constexpr uint32_t kActionForward = 117;
constexpr uint32_t kActionForwardToo = 138;

// 696: the entry's link opened in the journal.
struct JournalOpenLinkMsg_s {
  obj::objMsg_s head;
  uint32_t unknown_04;
  uint8_t aid[8];                       // +0x08
  char name[kJournalLinkNameSize];      // +0x10
};

// Whether an aid is set (its eight bytes are not all 0).
bool HasAid(const uint8_t* aid) {
  uint64_t value = 0;
  std::memcpy(&value, aid, sizeof(value));
  return value != 0;
}

// The link of the entry's stats: the intro cutscene's aid copied, and the intro cue's name when there is an aid.
void CopyLink(JournalEntry2_s* self, const uint8_t* introCutsceneId, const char* introCueId) {
  std::memcpy(self->linkAid, introCutsceneId, sizeof(self->linkAid));
  if (HasAid(self->linkAid)) {
    libcmt::strncpy_s(self->linkName, kJournalLinkNameSize, introCueId, kJournalLinkNameSize - 1);
  }
}

// The second entry page's vtable (vtbl_JournalEntry2, 0x82154350).
const uiXuiSceneFuncs_s* JournalEntry2GetFuncs() {
  static const uiXuiSceneFuncs_s* const table = [] {
    uiXuiSceneFuncs_s* funcs = NewSceneFuncs<uiXuiSceneFuncs_s>();
    SetJournalPageSlots(funcs);
    funcs->onInit = +[](uiXuiScene_s* scene, void* init) { return JournalEntry2__OnInit(reinterpret_cast<JournalEntry2_s*>(scene), static_cast<const JournalEntryInit_s*>(init)); };
    funcs->onDestroy = +[]([[maybe_unused]] uiXuiScene_s* scene) { uiGameSetDefaultInMenuCanDos(); };
    funcs->onTick = +[]([[maybe_unused]] uiXuiScene_s* scene, [[maybe_unused]] float seconds) {};
    funcs->gameMessageHandler = +[](uiXuiScene_s* scene, obj::objMsg_s* msg) { JournalEntry2__GameMessageHandler(reinterpret_cast<JournalEntry2_s*>(scene), msg); };
    return funcs;
  }();
  return table;
}

}  // namespace

// JournalEntry2::CreateInstance(handle, out): a new entry page (scene 50), no handles and no page yet. S_OK, or
// E_OUTOFMEMORY.
int32_t JournalEntry2__CreateInstance(uiXuiHandle object, void** out) {
  JournalEntry2_s* entry = NewSceneInstance<JournalEntry2_s>(out);
  if (entry == nullptr) {
    return kXuiOutOfMemory;
  }
  XuiClass_Scene_Pinata__XuiClass_Scene_Pinata(&entry->base, kSceneEntry2);
  entry->base.scene.vtable = JournalEntry2GetFuncs();
  entry->nameText = 0;
  entry->infoText = 0;
  entry->valueText = 0;
  entry->levelText = 0;
  entry->entryViewer = 0;
  entry->page = nullptr;
  return BindSceneInstance(&entry->base, object, out);
}
DETIP_NATIVE(sub_8260CBE0, JournalEntry2__CreateInstance);

// JournalEntry2::OnInit(this, init): the page of the entry: its object shown in the viewer, its name (a seed packet
// whose seed the player has not seen is a mystery seed), value and level, its info (a hidden one while event 42 has not
// happened for tag 541), the link of a class 2 or 30 entry, the link ability by whether there is one, and the page view
// counted. Returns 1.
uint32_t JournalEntry2__OnInit(JournalEntry2_s* self, const JournalEntryInit_s* init) {
  self->page = init->page;
  const uiXuiHandle handle = self->base.scene.handle;
  uiXuiElementGetChildById(handle, u"text_EntryID", &self->nameText);  // 0x82153FF4
  uiXuiElementGetChildById(handle, u"text_Info", &self->infoText);  // 0x82154030
  uiXuiElementGetChildById(handle, u"text_LevelValue", &self->levelText);  // 0x82154054
  uiXuiElementGetChildById(handle, u"text_ValueValue", &self->valueText);  // 0x82154074
  uiXuiElementGetChildById(handle, u"control_EntryViewer", &self->entryViewer);  // 0x8214F43C
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_LevelTitle", nullptr);  // 0x821540F8
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_ValueTitle", nullptr);  // 0x82154118
  XuiClass_Scene_Pinata__SetElementLocTextById(&self->base, u"text_InfoTitle", nullptr);  // 0x82154010
  uiXuiAvatarViewer_s* viewer = XuiClassPinataAvatarViewer_c__GetObjectFromHandle(self->entryViewer);
  XuiClassPinataAvatarViewer_c__ViewPinataObject(viewer, self->page->tag, 0, nullptr, nullptr);
  stats::statsManagerUnit_s* unit = stats::meLoadStats(self->page->tag);
  const stats::statsCommon_s* stats = JournalStatsOf(unit);
  const int32_t tagClass = support::supportPinataTagClassify(self->page->tag);
  const char* section = JournalClassSection(tagClass);
  char16_t* text = uiTextBuffer();
  uiXuiTextElementSetText(self->nameText, pinataobj::pinataobjGetLocNameOfStats(stats));
  if (tagClass == kClassSeedPacket) {
    const int32_t seedTag = stats::StatsRead<stats::statsAvatarSeed_s>(stats, [](const stats::statsAvatarSeed_s& s) { return s.produceDb; });
    if (support::supportPinataMsg_Send_QueryAutoPlayerStat(21, seedTag, player::playerInstGetCurrentPlayer()) == 0) {
      char seedAid[128];
      game::gameAssetRefGetAidString("mysterySeed", seedAid);  // 0x8215432C
      loc::locMainGetStringFromTag(seedAid, "seed", "name", text, kUiTextBufferSize);  // 0x82154338, 0x82116134
      uiXuiTextElementSetText(self->nameText, text);
    }
  }
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", stats::StatsRead<stats::statsCommon_s>(stats, [](const stats::statsCommon_s& s) { return s.pricing.price; }));  // 0x82134290
  uiXuiTextElementSetText(self->valueText, text);
  gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"%u", stats::StatsRead<stats::statsCommon_s>(stats, [](const stats::statsCommon_s& s) { return s.gameLevel; }) & 0xFFFF);
  uiXuiTextElementSetText(self->levelText, text);
  char infoAid[128];
  stats::statsCommonGetJournalEntryLoctextAid(stats, infoAid);
  bool haveText = false;
  if (self->page->tag == kTagHiddenInfo && player::playerHistoryGetEventCount(player::playerInstGetCurrentPlayer()->history, 1, static_cast<int32_t>(kEventHiddenInfo)) == 0) {
    haveText = loc::locMainGetStringFromTag(infoAid, section, "hiddeninfo", text, kUiTextBufferSize) != 0;  // 0x82154340
  }
  if (!haveText && loc::locMainGetStringFromTag(infoAid, section, "info", text, kUiTextBufferSize) == 0) {  // 0x82131744
    gl::glStringUnicodePrintf(text, kUiTextBufferSize, u"");
  }
  uiSetText(self->infoText, text);
  std::memset(self->linkAid, 0, sizeof(self->linkAid));
  self->linkName[0] = 0;
  if (stats != nullptr && tagClass == kClassLinkA) {
    const stats::statsActorHelper_s* helper = stats::StatsAs<stats::statsActorHelper_s>(stats);
    CopyLink(self, helper->introCutsceneId, helper->introCueId);
  } else if (stats != nullptr && tagClass == kClassLinkB) {
    const stats::statsAvatarShopKeeper_s* shopkeeper = stats::StatsAs<stats::statsAvatarShopKeeper_s>(stats);
    CopyLink(self, shopkeeper->introCutsceneId, shopkeeper->introCueId);
  }
  XuiClass_Scene_Pinata__ModifyAbility(&self->base, kActionViewLink, HasAid(self->linkAid) ? 1 : 0);
  // The original lowers the use count without testing the unit.
  JournalReleaseStats(unit);
  JournalCountPageView();
  return 1;
}
DETIP_NATIVE(sub_8260CC70, JournalEntry2__OnInit);

// JournalEntry2::GameMessageHandler(this, msg): an action (295): back (81) or forward (117, 138) navigates, 89 opens
// the entry's link through a 696 message to the journal, 82 closes the journal; then the scene's own handling.
void JournalEntry2__GameMessageHandler(JournalEntry2_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        JournalActionHandled(msg);
        break;
      case kActionForward:
      case kActionForwardToo:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalActionHandled(msg);
        break;
      case kActionViewLink: {
        JournalOpenLinkMsg_s open;
        obj::objMsgInit(&open.head, kMsgOpenLink);
        std::memcpy(open.aid, self->linkAid, sizeof(open.aid));
        libcmt::strncpy_s(open.name, kJournalLinkNameSize, self->linkName, kJournalLinkNameSize - 1);
        support::_meSendMessageToJournal(&open.head);
        JournalActionHandled(msg);
        break;
      }
      case kActionClose:
        JournalCloseFromPage(&self->base);
        JournalActionHandled(msg);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(&self->base, msg);
}
DETIP_NATIVE(sub_8260D0D8, JournalEntry2__GameMessageHandler);

}  // namespace detip::native::ui
