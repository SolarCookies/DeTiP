#pragma once

// ui_xui_ingame_alert_firstsighting, native: IngameAlertFirstSighting (scene 129), the alert of an animal species seen
// for the first time, with its remote camera on the animal, its intro cutscene and its pip. Offsets in the comments are
// the guest's; in the 32 bit check mode the class's own fields are asserted relative to the end of the IngameAlert (the
// guest's starts at +1088), whose bundle load unit is the asset module's native one.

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

// IngameAlertFirstSighting (1128 bytes on the guest).
struct IngameAlertFirstSighting_s {
  IngameAlert_s alert;                 // +0x000
  Ptr<avatar::avatarInst_s> animal;    // +0x440 the animal seen, null once gone
  uint32_t unknown_444;
  uint8_t bundle[8];                   // +0x448 the intro cutscene's bundle
  int32_t introSeen;                   // +0x450
  int32_t cutscene;                    // +0x454 the species has an intro cutscene
  int32_t viewed;                      // +0x458
  int32_t pipShown;                    // +0x45C
  int32_t species;                     // +0x460 the animal's base tag
  uint32_t unknown_464;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertFirstSighting_s, animal) == sizeof(IngameAlert_s) && offsetof(IngameAlertFirstSighting_s, bundle) - sizeof(IngameAlert_s) == 1096 - 1088);
static_assert(offsetof(IngameAlertFirstSighting_s, species) - sizeof(IngameAlert_s) == 1120 - 1088 && sizeof(IngameAlertFirstSighting_s) - sizeof(IngameAlert_s) == 1128 - 1088);
#endif

const IngameAlertFuncs_s* IngameAlertFirstSightingGetFuncs();  // native only
uint32_t IngameAlertFirstSighting__OnInit(IngameAlertFirstSighting_s* self, IngameAlertParams_s* params);
void IngameAlertFirstSighting__GameMessageHandler(IngameAlertFirstSighting_s* self, obj::objMsg_s* msg);
void IngameAlertFirstSighting__CustomEnableCommands(IngameAlertFirstSighting_s* self);
void IngameAlertFirstSighting__AutomaticAction(IngameAlertFirstSighting_s* self);
void IngameAlertFirstSighting__ViewAnimal(IngameAlertFirstSighting_s* self);
uint32_t IngameAlertFirstSighting___MeAnimalInActiveScene(IngameAlertFirstSighting_s* self);
uiGameAlertSaved_s* IngameAlertFirstSighting__CreateSaveableAlert(IngameAlertFirstSighting_s* self);
uint32_t IngameAlertFirstSighting__GetSubjectLineText(IngameAlertFirstSighting_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName);
uint32_t IngameAlertFirstSighting__HandleCommand(IngameAlertFirstSighting_s* self, uint32_t command);
void IngameAlertFirstSighting__ShowIntro(IngameAlertFirstSighting_s* self);
uint32_t IngameAlertFirstSighting__AlertViewed(IngameAlertFirstSighting_s* self, uint32_t exit);

// The return confirmations the first sighting alert asks for (IngameAlertReturnFunc), defined in
// ui_xui_ingame_alert_mail.cpp where the link put them.
void IngameAlertFirstSighting___MeShowIntroCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);
void IngameAlertFirstSighting___MeViewAnimalCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

}  // namespace detip::native::ui
