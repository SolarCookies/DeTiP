#pragma once

// ui_xui_ingame_experiencebar, native: the player's experience bar (ExperienceBar, scene 126: twelve wedges filling as
// points come in, a bead per level gained) and its link neighbours, the guide text (GuideText, scene 7) and the harvest
// menu (HarvestMenu, scene 84, whose parts are in ui_xui_ingame_history_animal.h). Offsets in the comments are the
// guest's, and in the 32 bit check mode the sizes are the guest's (asserted below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_history/ui_xui_ingame_history_animal.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "ml/ml_types.h"

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// The structures
// ---------------------------------------------------------------------------------------------------------------------

// ExperienceBar (692 bytes). Its substate: 0 resting, 1 filling the current wedge, 2 emptying from the first, 3
// flashing the wedges just filled, 4 flashing them all, 5 levelling up, 6 bringing beads in.
inline constexpr uint32_t kExperienceBarSegments = 12;
struct ExperienceBar_s {
  uiXuiScenePinata_s base;                                  // +0x000
  int32_t substate;                                         // +0x1D8
  float innerRadius;                                        // +0x1DC
  float outerRadius;                                        // +0x1E0
  float barWidth;                                           // +0x1E4
  ml::mlVec centre;                                         // +0x1E8
  Ptr<ExperienceBarWedge_s> wedges[kExperienceBarSegments]; // +0x1F4
  uint32_t currentWedge;                                    // +0x224
  uint32_t pendingWedgeFill;                                // +0x228
  uint32_t pendingWedgeEmpty;                               // +0x22C
  uint32_t wedgeFlashCount;                                 // +0x230
  int32_t flashingBeforeEmpty;                              // +0x234
  uint32_t filledWedgeCount;                                // +0x238
  Ptr<ExperienceBarBead_s> beads[kExperienceBarSegments];   // +0x23C
  uint32_t beadCount;                                       // +0x26C
  uint32_t currentBead;                                     // +0x270
  float thetas[kExperienceBarSegments];                     // +0x274 the beads' angles
  float beadRot;                                            // +0x2A4
  uint32_t pendingBeadCount;                                // +0x2A8
  uint32_t expectedNextLevel;                               // +0x2AC
  uint32_t levelChangeHandle;                               // +0x2B0 -1 for none
};

// The 24 byte data block of message 2035 (name proposed): 0, 1, then 5, 2 and 10 as floats.
struct ExperienceBarMessage2035_s {
  uint32_t a;
  uint32_t b;
  float c;
  float d;
  float e;
  uint32_t unknown_14;
};

// GuideText (1004 bytes): the guide's line of text, changed after a delay.
inline constexpr uint32_t kGuideTextSize = 128;
struct GuideText_s {
  uiXuiScenePinata_s base;               // +0x000
  uiXuiHandle text;                      // +0x1D8 the "text" html control
  Ptr<uiXuiHtmlText_s> html;             // +0x1DC
  char16_t current[kGuideTextSize];      // +0x1E0 the text to show
  char16_t fallback[kGuideTextSize];     // +0x2E0 the text kept for when none is given
  uint32_t delay;                        // +0x3E0 frames before the change shows
  uint32_t changed;                      // +0x3E4 a new text waits to show
  int32_t opened;                        // +0x3E8 the scene has been opened once
};

// The guide text's cached ui params (its scene's "aid_misc_pinata_ui_params_cached_" resource,
// aid_misc_pinata_ui_params_cached_ingameguidetext), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records): the frames a changed text waits before it shows, the json's delayFrames.
struct GuideTextParams_s {
  uint32_t delayFrames;
};

// HarvestMenu (868 bytes): the garden effects of the harvest, five portraits to a page and a cursor over them.
struct HarvestMenu_s {
  uiXuiScenePinata_s base;               // +0x000
  HarvestMenuEffects_s effects;          // +0x1D8
  HistoryCursor_s pages;                 // +0x21C
  uiXuiHandle textClass;                 // +0x270 the "text_class" text, the cell's effect's name
  HarvestMenuPortraits_s portraits;      // +0x274
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(ExperienceBarWedge_s) == 64 && sizeof(ExperienceBarBead_s) == 64);
static_assert(sizeof(ExperienceBar_s) == 692 && offsetof(ExperienceBar_s, wedges) == 500 && offsetof(ExperienceBar_s, beads) == 572);
static_assert(offsetof(ExperienceBar_s, thetas) == 628 && offsetof(ExperienceBar_s, levelChangeHandle) == 688);
static_assert(sizeof(ExperienceBarMessage2035_s) == 24);
static_assert(sizeof(GuideText_s) == 1004 && offsetof(GuideText_s, fallback) == 736 && offsetof(GuideText_s, opened) == 1000);
static_assert(sizeof(HarvestMenu_s) == 868 && offsetof(HarvestMenu_s, pages) == 540 && offsetof(HarvestMenu_s, textClass) == 624 && offsetof(HarvestMenu_s, portraits) == 628);
#endif

// ---------------------------------------------------------------------------------------------------------------------
// The functions
// ---------------------------------------------------------------------------------------------------------------------

// ExperienceBar.
const uiXuiSceneFuncs_s* ExperienceBarGetFuncs();  // native only
int32_t ExperienceBar__SendMessage2035(uiXuiHandle control);
void ExperienceBar__BuildMessage2035(uiXuiMessage_s* msg, ExperienceBarMessage2035_s* data);
int32_t ExperienceBar__CreateInstance(uiXuiHandle object, void** out);
uint32_t ExperienceBar__OnInit(ExperienceBar_s* self);
void ExperienceBar___MeReset(ExperienceBar_s* self);
void ExperienceBar___MeSetSubstate(ExperienceBar_s* self, int32_t substate);
void ExperienceBar__NotifyBeadAppeared(ExperienceBar_s* self);
void ExperienceBar__GameMessageHandler(ExperienceBar_s* self, obj::objMsg_s* msg);
void ExperienceBar__OnTick(ExperienceBar_s* self, float seconds);
void ExperienceBar___MeUpdatePoints(ExperienceBar_s* self, uint32_t points, uint32_t reset);
// The callbacks the bar gives its wedges and beads, told the bar as their user.
void meWedgeFilledCallback(void* bar, uint32_t filled);
void meWedgeFlashedCallback(void* bar);
void meBeadPoppedCallback(void* bar);
void meBeadAppearedCallback(void* bar);
void uiXuiIngameExperienceBarRegisterClasses();

// GuideText.
const uiXuiSceneFuncs_s* GuideTextGetFuncs();  // native only
int32_t GuideText__CreateInstance(uiXuiHandle object, void** out);
uint32_t GuideText__OnInit(GuideText_s* self);
void GuideText__OnDestroy(GuideText_s* self);
void GuideText__OnOpenShow(GuideText_s* self);
void GuideText__OnCloseHide(GuideText_s* self);
void GuideText__OnTick(GuideText_s* self);
void GuideText__SetGuideText(GuideText_s* self, const char* name, uint32_t keep);
void GuideText__SetText(GuideText_s* self, const char16_t* text);

// HarvestMenu (its parts in ui_xui_ingame_history_animal.h).
const uiXuiSceneFuncs_s* HarvestMenuGetFuncs();  // native only
int32_t HarvestMenu__CreateInstance(uiXuiHandle object, void** out);
void HarvestMenu__MeUpdateAcceptAbility();
uint32_t HarvestMenu__OnInit(HarvestMenu_s* self);
void HarvestMenu__OnDestroy(HarvestMenu_s* self);
void HarvestMenu__OnTick(HarvestMenu_s* self, float seconds);
uint32_t HarvestMenu__OnPressing(HarvestMenu_s* self, uiXuiHandle control);
void HarvestMenu__GameMessageHandler(HarvestMenu_s* self, obj::objMsg_s* msg);
// The open harvest menu (g_gardenGlobalEffects_indicators, 0x83DC35F0), null while none is open: its OnInit sets it,
// its OnDestroy clears it, and the garden's global effects show an effect's portrait on it.
HarvestMenu_s** uiHarvestMenuGetOpen();

}  // namespace detip::native::ui
