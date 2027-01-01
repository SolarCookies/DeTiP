#pragma once

// ui_xui_ingame_alert_fight, native: IngameAlertFight (scene 130), the alert of a fight between two animals with its
// remote camera on them. Offsets in the comments are the guest's; in the 32 bit check mode the class's own fields are
// asserted relative to the end of the IngameAlert (the guest's starts at +1088), whose bundle load unit is the asset
// module's native one.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert/ui_xui_ingame_alert_classes_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::obj {
struct objMsg_s;
}  // namespace detip::native::obj

namespace detip::native::ui {

// IngameAlertFight (1296 bytes on the guest).
inline constexpr uint32_t kFighterNameChars = 36;
struct IngameAlertFight_s {
  IngameAlert_s alert;                    // +0x000
  uint8_t unknown_440[44];
  Ptr<avatar::avatarInst_s> fighterA;     // +0x46C null once gone
  Ptr<avatar::avatarInst_s> fighterB;     // +0x470
  int32_t tagA;                           // +0x474
  int32_t tagB;                           // +0x478
  char16_t nameA[kFighterNameChars];      // +0x47C
  char16_t nameB[kFighterNameChars];      // +0x4C4
  uint32_t unknown_50C;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertFight_s, fighterA) - sizeof(IngameAlert_s) == 1132 - 1088 && offsetof(IngameAlertFight_s, nameA) - sizeof(IngameAlert_s) == 1148 - 1088);
static_assert(offsetof(IngameAlertFight_s, nameB) - sizeof(IngameAlert_s) == 1220 - 1088 && sizeof(IngameAlertFight_s) - sizeof(IngameAlert_s) == 1296 - 1088);
#endif

const IngameAlertFuncs_s* IngameAlertFightGetFuncs();  // native only
uint32_t IngameAlertFight__OnInit(IngameAlertFight_s* self, IngameAlertParams_s* params);
uint32_t IngameAlertFight__HandleCommand(IngameAlertFight_s* self, uint32_t command);
void IngameAlertFight__ViewFight(IngameAlertFight_s* self);
void IngameAlertFight__AutomaticAction(IngameAlertFight_s* self);
uiGameAlertSaved_s* IngameAlertFight__CreateSaveableAlert(IngameAlertFight_s* self);
uint32_t IngameAlertFight__GetSubjectLineText(IngameAlertFight_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName);
void IngameAlertFight__GameMessageHandler(IngameAlertFight_s* self, obj::objMsg_s* msg);

// The fight alert's return confirmation (IngameAlertReturnFunc), defined in ui_xui_ingame_alert_firstsighting.cpp
// where the link put it.
void IngameAlertFight___MeViewFightCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

}  // namespace detip::native::ui
