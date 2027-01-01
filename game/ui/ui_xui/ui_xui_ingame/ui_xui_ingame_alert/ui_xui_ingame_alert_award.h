#pragma once

// ui_xui_ingame_alert_award, native: IngameAlertAward (scene 131), the alert of an award the player earned, and the
// front end's class unregistration the link placed in its file. Offsets in the comments are the guest's. The alert
// starts with its IngameAlert, whose bundle load unit is the asset module's native one, so in the 32 bit check mode the
// class's own fields are asserted relative to the end of the IngameAlert (the guest's starts at +1088).

#include <cstddef>
#include <cstdint>

#include "game/award/award_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::ui {

// IngameAlertAward (1360 bytes on the guest).
inline constexpr uint32_t kAwardReqsAidSize = 128;
struct IngameAlertAward_s {
  IngameAlert_s alert;              // +0x000
  award::awardId_s award;           // +0x440 the award earned
  uint8_t bundleAid[8];             // +0x4B8 its rosette's bundle
  uint8_t statsAid[8];              // +0x4C0 the stats aid of its requirements
  char reqsAid[kAwardReqsAidSize];  // +0x4C8 its requirements aid without the value division
  Ptr<void> unit;                   // +0x548 its rosette texture's unit data
  int32_t nameNew;                  // +0x54C its name is new: the alerts bar's subject line shows it once
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertAward_s, award) == sizeof(IngameAlert_s) && offsetof(IngameAlertAward_s, reqsAid) - sizeof(IngameAlert_s) == 1224 - 1088);
static_assert(offsetof(IngameAlertAward_s, unit) - sizeof(IngameAlert_s) == 1352 - 1088 && sizeof(IngameAlertAward_s) - sizeof(IngameAlert_s) == 1360 - 1088);
#endif

const IngameAlertFuncs_s* IngameAlertAwardGetFuncs();  // native only
void uiXuiFrontendUnRegisterClasses();
uint32_t IngameAlertAward__OnInit(IngameAlertAward_s* self, IngameAlertParams_s* params);
void IngameAlertAward__OnDestroy(IngameAlertAward_s* self);
uint32_t IngameAlertAward__HandleCommand(IngameAlertAward_s* self, uint32_t command);
void IngameAlertAward___MeShowAward(IngameAlertAward_s* self);
void IngameAlertAward__AutomaticAction(IngameAlertAward_s* self);
uiGameAlertSaved_s* IngameAlertAward__CreateSaveableAlert(IngameAlertAward_s* self);
uint32_t IngameAlertAward__GetSubjectLineText(IngameAlertAward_s* self, char* key, uiLocTextArgList_s* args, const char** group, const char** tag);
const award::awardId_s* IngameAlertAward___MeTakeNewName(IngameAlertAward_s* self);
uint32_t uiXuiIngameAlertAwardGetAwardText(const char* reqsAid, uiLocTextArgList_s* args, const char** group, const char** key);

}  // namespace detip::native::ui
