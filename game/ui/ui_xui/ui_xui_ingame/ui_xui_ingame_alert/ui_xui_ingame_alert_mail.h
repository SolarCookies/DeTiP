#pragma once

// ui_xui_ingame_alert_mail, native: IngameAlertMail (scene 132), the alert of a letter or crate in the mail box (and of
// a sprung trap), with its pip, the post office and the crate it collects, and the text argument helpers the link
// placed in its file. Offsets in the comments are the guest's; in the 32 bit check mode the class's own fields are
// asserted relative to the end of the IngameAlert (the guest's starts at +1088), whose bundle load unit is the asset
// module's native one.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/support/support_core_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

// IngameAlertMail (1688 bytes on the guest). Its params' mailId is the time the mail was sent (a SYSTEMTIME) and their
// sentId the mail's own 16 byte id.
inline constexpr int32_t kMailKindLetter = 1;
struct IngameAlertMail_s {
  IngameAlert_s alert;                 // +0x000
  char16_t sender[kSavedMailSenderChars];   // +0x440
  char16_t text[kSavedMailTextChars];       // +0x460
  platform::SystemTime_s sent;         // +0x660 the params' mailId
  uint8_t id[16];                      // +0x670 the params' sentId
  int32_t kind;                        // +0x680 1 a letter; 33 and 34 sprung traps (arctic, desert)
  uint32_t unknown_684;
  uint8_t pipAid[8];                   // +0x688 the pip's bundle
  Ptr<void> crate;                     // +0x690 the crate's digital object data, null for none
  uint32_t flags;                      // +0x694 0x40 and 0x100 make it a letter
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertMail_s, sender) == sizeof(IngameAlert_s) && offsetof(IngameAlertMail_s, sent) - sizeof(IngameAlert_s) == 1632 - 1088);
static_assert(offsetof(IngameAlertMail_s, kind) - sizeof(IngameAlert_s) == 1664 - 1088 && offsetof(IngameAlertMail_s, crate) - sizeof(IngameAlert_s) == 1680 - 1088);
static_assert(sizeof(IngameAlertMail_s) - sizeof(IngameAlert_s) == 1688 - 1088);
#endif

const IngameAlertFuncs_s* IngameAlertMailGetFuncs();  // native only
const char16_t* uiXuiIngameAlertTrapTriggeredFormArgList(const char* aid, const char* group, const char* tag, uiLocTextArgList_s* args);
void uiXuiIngameAlertMailFormArgList(uiLocTextArgList_s* args, const platform::SystemTime_s* sent, const char16_t* sender, const char16_t* text);
uint32_t IngameAlertMail__OnInit(IngameAlertMail_s* self, IngameAlertMailParams_s* params);
void IngameAlertMail__OnDestroy(IngameAlertMail_s* self);
void IngameAlertMail___MeEnableCommands(IngameAlertMail_s* self);
uint32_t IngameAlertMail__GetSubjectLineText(IngameAlertMail_s* self, char* key);
void IngameAlertMail__GameMessageHandler(IngameAlertMail_s* self, obj::objMsg_s* msg);
uiGameAlertSaved_s* IngameAlertMail__CreateSaveableAlert(IngameAlertMail_s* self);
void IngameAlertMail__AutomaticAction(IngameAlertMail_s* self);
uint32_t IngameAlertMail__HandleCommand(IngameAlertMail_s* self, uint32_t command);
void IngameAlertMail___MeShowMail(IngameAlertMail_s* self);
void IngameAlertMail___MeGoToPostOffice(IngameAlertMail_s* self);
void IngameAlertMail_meCollectCrate(IngameAlertMail_s* self);
void IngameAlertMail_meRefreshCommands(IngameAlertMail_s* self);
void IngameAlertMail__CustomEnableCommands(IngameAlertMail_s* self, uint32_t enable);
uint32_t IngameAlertMail_meTakeCrate(IngameAlertMail_s* alert);
void meReturnToMainGardenAndEnterPostOfficeCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

}  // namespace detip::native::ui
