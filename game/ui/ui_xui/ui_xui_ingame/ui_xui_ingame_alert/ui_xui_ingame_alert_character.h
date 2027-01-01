#pragma once

// ui_xui_ingame_alert_character, native: IngameAlertCharacter (scene 134), the alert of a character (a visitor or a
// garden character, Leafos among them) with its pip and its remote camera on the character's target. Offsets in the
// comments are the guest's; in the 32 bit check mode the class's own fields are asserted relative to the end of the
// IngameAlert (the guest's starts at +1088), whose bundle load unit is the asset module's native one.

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

// IngameAlertCharacter (1272 bytes on the guest).
inline constexpr uint32_t kAlertCueSize = 128;
struct IngameAlertCharacter_s {
  IngameAlert_s alert;                         // +0x000
  uint8_t pip[8];                              // +0x440 the pip asset's aid
  Ptr<avatar::avatarInst_s> target;            // +0x448 the character's target (shown, warped to)
  Ptr<avatar::avatarInst_s> speakerObject;     // +0x44C the character's own avatar, null for Leafos
  Ptr<uiLocTextArgList_s> textArgs;            // +0x450 the pip's text arguments, a copy
  int32_t speaker;                             // +0x454 the tag the pip speaks as (383 Leafos, 173 Langston, 400 Jardiniero, ...)
  int32_t targetKind;                          // +0x458 the target's tag, 1 without one
  int32_t character;                           // +0x45C the character's base tag, 1 for Leafos
  int32_t hasTarget;                           // +0x460 its automatic action shows the target
  Ptr<void> unit;                              // +0x464 the icon texture's unit data
  int32_t bundleBusy;                          // +0x468 a produce ready pip: the bundle is held
  int32_t bundleDone;                          // +0x46C
  uint32_t pipLine;                            // +0x470 the pip's line, -1 once shown
  char cue[kAlertCueSize];                     // +0x474 the speech cue's name
  uint32_t unknown_4F4;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(offsetof(IngameAlertCharacter_s, pip) == sizeof(IngameAlert_s) && offsetof(IngameAlertCharacter_s, unit) - sizeof(IngameAlert_s) == 1124 - 1088);
static_assert(offsetof(IngameAlertCharacter_s, cue) - sizeof(IngameAlert_s) == 1140 - 1088 && sizeof(IngameAlertCharacter_s) - sizeof(IngameAlert_s) == 1272 - 1088);
#endif

const IngameAlertFuncs_s* IngameAlertCharacterGetFuncs();  // native only
uint32_t IngameAlertCharacter__Null();
IngameRemoteCamera_s* IngameRemoteCamera__GetObjectFromHandle(uiXuiHandle handle);
uint32_t IngameAlertCharacter__OnInit(IngameAlertCharacter_s* self, IngameAlertParams_s* params);
void IngameAlertCharacter__OnDestroy(IngameAlertCharacter_s* self);
uint32_t IngameAlertCharacter___MeCanUnloadBundle(IngameAlertCharacter_s* self);
void IngameAlertCharacter___MeBundleLoaded(IngameAlertCharacter_s* self);
void IngameAlertCharacter___MeAddLeafosLogEntry(IngameAlertCharacter_s* self);
uint32_t IngameAlertCharacter__HandleCommand(IngameAlertCharacter_s* self, uint32_t command);
void IngameAlertCharacter__GameMessageHandler(IngameAlertCharacter_s* self, obj::objMsg_s* msg);
void IngameAlertCharacter__ShowTarget(IngameAlertCharacter_s* self);
void IngameAlertCharacter___MeShowCharacter(IngameAlertCharacter_s* self);
void IngameAlertCharacter___MeWarpCursorToTargetRequest(IngameAlertCharacter_s* self);
uint32_t IngameAlertCharacter__WarpCursorToTarget(IngameAlertCharacter_s* self);
void IngameAlertCharacter__AutomaticAction(IngameAlertCharacter_s* self);
void IngameAlertCharacter__CustomEnableCommands(IngameAlertCharacter_s* self);
uint32_t IngameAlertCharacter__GetSubjectLineText(IngameAlertCharacter_s* self, char* key, uiLocTextArgList_s* args, const char** outTag, const char** outName);

// The return confirmations the character alert asks for (IngameAlertReturnFunc), defined in
// ui_xui_ingame_alert_fight.cpp where the link put them.
void IngameAlertCharacter___MeShowTargetCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);
void IngameAlertCharacter___MeShowCharacterCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);
void IngameAlertCharacter___MeWarpCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

}  // namespace detip::native::ui
