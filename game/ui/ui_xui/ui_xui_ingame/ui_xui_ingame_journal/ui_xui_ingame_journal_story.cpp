// ui_xui_ingame_journal_story, native: the journal's story page.

#include "core/native.h"
#include "game/support/support_pinata_msg.h"
#include "game/ui/ui_xui/ui_xui.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_journal/ui_xui_ingame_journal_entry.h"

namespace detip::native::ui {

namespace {

constexpr uint32_t kActionOpen = 80;
constexpr uint32_t kActionBack = 81;
constexpr uint32_t kActionClose = 82;
constexpr uint32_t kActionForward = 117;

}  // namespace

// Ingame_Journal_Story::GameMessageHandler(this, msg): the journal's actions answered (80 just answered, 81 back, 117
// forward, 82 closes the journal), then the pinata scene's handling.
void Ingame_Journal_Story__GameMessageHandler(uiXuiScenePinata_s* self, obj::objMsg_s* msg) {
  if (msg->id == kJournalMsgAction) {
    switch (JournalActionOf(msg)) {
      case kActionBack:
        support::supportPinataMsg_Send_JournalNavigateBack(0, 0);
        JournalActionHandled(msg);
        break;
      case kActionOpen:
        JournalActionHandled(msg);
        break;
      case kActionForward:
        support::supportPinataMsg_Send_JournalNavigateBack(1, 0);
        JournalActionHandled(msg);
        break;
      case kActionClose:
        JournalCloseFromPage(self);
        JournalActionHandled(msg);
        break;
      default:
        break;
    }
  }
  XuiClass_Scene_Pinata__GameMessageHandler(self, msg);
}
DETIP_NATIVE(sub_8260D588, Ingame_Journal_Story__GameMessageHandler);

}  // namespace detip::native::ui
