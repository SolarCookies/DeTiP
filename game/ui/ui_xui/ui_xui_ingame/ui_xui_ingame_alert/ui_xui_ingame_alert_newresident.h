#pragma once

// ui_xui_ingame_alert_newresident, native: IngameAlertNewResident (scene 135), the alert of an animal that became a
// resident, which opens the remote camera on it, and the mate alert's view callback the link placed in its file.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::avatar {
struct avatarInst_s;
}  // namespace detip::native::avatar

namespace detip::native::ui {

// IngameAlertNewResident (1104 bytes on the guest).
struct IngameAlertNewResident_s {
  IngameAlert_s alert;                    // +0x000
  Ptr<avatar::avatarInst_s> animal;       // +0x440 null once gone
  int32_t species;                        // +0x444 its base tag
  int32_t hasTag;                         // +0x448 the event named the species
  uint32_t unknown_44C;
};

// IngameAlert's fields are the guest's only up to its bundle (the asset module's native load unit), so the class's own
// fields are checked against IngameAlert_s's size rather than the guest's 1088.
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertNewResident_s, animal) == sizeof(IngameAlert_s) && sizeof(IngameAlertNewResident_s) == sizeof(IngameAlert_s) + 16);
#endif

const IngameAlertFuncs_s* IngameAlertNewResidentGetFuncs();  // native only
void IngameAlertMate___MeViewMateSceneCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);
uint32_t IngameAlertNewResident__OnInit(IngameAlertNewResident_s* self, IngameAlertParams_s* params);
void IngameAlertNewResident__CustomEnableCommands(IngameAlertNewResident_s* self);
uint32_t IngameAlertNewResident__HandleCommand(IngameAlertNewResident_s* self, uint32_t command);
void IngameAlertNewResident__ViewAnimal(IngameAlertNewResident_s* self);
uint32_t IngameAlertNewResident__GetSubjectLineText(IngameAlertNewResident_s* self, char* key, uiLocTextArgList_s* args, const char** label, const char** tag);
void IngameAlertNewResident__AutomaticAction(IngameAlertNewResident_s* self);
void IngameAlertNewResident__GameMessageHandler(IngameAlertNewResident_s* self, obj::objMsg_s* msg);
uint32_t IngameAlertNewResident__AlertViewed(IngameAlertNewResident_s* self, uint32_t cancelled);

}  // namespace detip::native::ui
