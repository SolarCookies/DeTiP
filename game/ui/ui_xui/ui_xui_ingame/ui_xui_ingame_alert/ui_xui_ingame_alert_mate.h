#pragma once

// ui_xui_ingame_alert_mate, native: IngameAlertMate (scene 133), the alert of two animals ready to romance in a house,
// which opens the mate remote camera on them, and the mail alert's post office callbacks the link placed in its file.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ui {

// IngameAlertMate (1120 bytes on the guest). Stage 1 names the house avatar "the animal" and the house's tag "the
// house's id"; the mate event's fields (game_event_send.cpp meGameEventSendMateLocal) say what they are.
struct IngameAlertMate_s {
  IngameAlert_s alert;                    // +0x000
  int32_t houseTag;                       // +0x440 the house's tag (the event's field 5)
  Ptr<avatar::avatarInst_s> parentA;      // +0x444 the two animals romancing, null once gone
  Ptr<avatar::avatarInst_s> parentB;      // +0x448
  Ptr<avatar::avatarInst_s> house;        // +0x44C the house they romance in, null once gone
  obj::gameIdComplete_s uid;              // +0x450 the mating's uid
  uint8_t unknown_456[2];
  float timeLeft;                         // +0x458 seconds before the alert expires, below 0 once it has
  int32_t launched;                       // +0x45C the mate cutscene was asked for
};

// IngameAlert's fields are the guest's only up to its bundle (the asset module's native load unit), so the class's own
// fields are checked against IngameAlert_s's size rather than the guest's 1088.
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertMate_s, houseTag) == sizeof(IngameAlert_s) && offsetof(IngameAlertMate_s, uid) == sizeof(IngameAlert_s) + 16);
static_assert(sizeof(IngameAlertMate_s) == sizeof(IngameAlert_s) + 32);
#endif

const IngameAlertFuncs_s* IngameAlertMateGetFuncs();  // native only
void IngameAlertMail___MeGoToPostOfficeCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);
void IngameAlertMail_meCrateTakenCallback(uint32_t accepted);
void IngameAlertMate__OnDestroy(IngameAlertMate_s* self);
void IngameAlertMate__OnClosing(IngameAlertMate_s* self, uint32_t closing);
void IngameAlertMate__CustomOnTick(IngameAlertMate_s* self, float step);
void IngameAlertMate__CustomEnableCommands(IngameAlertMate_s* self);
uint32_t IngameAlertMate__HandleCommand(IngameAlertMate_s* self, uint32_t command);
uint32_t IngameAlertMate___MeInSubGarden();
void IngameAlertMate__AutomaticAction(IngameAlertMate_s* self);
uint32_t IngameAlertMate__OnInit(IngameAlertMate_s* self, IngameAlertMateParams_s* params);
void IngameAlertMate__GameMessageHandler(IngameAlertMate_s* self, obj::objMsg_s* msg);
void IngameAlertMate__ViewMateScene(IngameAlertMate_s* self);
uint32_t IngameAlertMate__GetSubjectLineText(IngameAlertMate_s* self, char* key, uiLocTextArgList_s* args);
void IngameAlertMate___MeQuitCutSceneOrAlert(IngameAlertMate_s* self);

}  // namespace detip::native::ui
