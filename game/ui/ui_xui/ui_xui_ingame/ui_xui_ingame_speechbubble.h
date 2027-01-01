#pragma once

// ui_xui_ingame_speechbubble, native: the speech bubble scenes over a talking character (SpeechBubble, scene 70, and
// SpeechBubbleSmall, scene 71, one class), and the splash screen scene that shows a picture with a speech bubble under
// it (SplashScreen, scene 120). Offsets in the comments are the guest's, and in the 32 bit check mode the sizes are the
// guest's (asserted below).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_experiencebar_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::db {
struct dbLocatorUnit_s;
}  // namespace detip::native::db

namespace detip::native::pinataactor {
struct pinataactorSpeechPhrase_s;
}  // namespace detip::native::pinataactor

namespace detip::native::ui {

// What a speech bubble's owner is told when the bubble is done: its context and the result (1 the A button, 2 the B
// button, 3 back or destroyed).
using SpeechBubbleFinishedFunc = void (*)(void* context, uint32_t result);

// A speech bubble scene's init data (116 bytes): its control's block, then the bubble's settings.
inline constexpr uint32_t kSpeechBubbleParamsSize = 16;
struct SpeechBubbleInit_s {
  XuiClass_SpeechBubbleInit_s control;                       // +0x00
  int32_t hasParams;                                         // +0x20 else the default settings
  uint8_t params[kSpeechBubbleParamsSize];                   // +0x24
  Ptr<avatar::avatarInst_s> talker;                          // +0x34
  uint32_t canGetFocus;                                      // +0x38
  Fn<SpeechBubbleFinishedFunc> finished;                     // +0x3C
  Ptr<void> finishedContext;                                 // +0x40
  uint32_t unknown_44;
  uint32_t unknown_48;
  uint32_t unknown_4C;
  int32_t handleStopTalking;                                 // +0x50
  uint32_t unknown_54;
  Ptr<pinataactor::pinataactorSpeechPhrase_s> phrase;        // +0x58
  uint32_t allowBackButton;                                  // +0x5C
  int32_t alignRight;                                        // +0x60
  uint32_t unknown_64;
  int32_t followTalker;                                      // +0x68
  int32_t pointAtTalker;                                     // +0x6C
  int32_t timelineFrame;                                     // +0x70 -1 to point at the talker
};

// SpeechBubble (548 bytes). XuiClass_Scene's words at +400 (set, the bubble points from a fixed screen position at +420
// instead of its talker's head), +412 and +416 (2 when made) are the bubble's own; ui_xui_types.h names them
// rendersToTexture, unknown_19C, unknown_1A0 and unknown_1A4 to unknown_1AC.
struct SpeechBubble_s {
  uiXuiScenePinata_s base;                                   // +0x000
  Ptr<XuiClass_SpeechBubble_s> control;                      // +0x1D8 the "text" child's
  uiXuiHandle bitsNBobs;                                     // +0x1DC the "bitsnbobs" element, the pointer's timeline
  Ptr<avatar::avatarInst_s> talker;                          // +0x1E0
  Ptr<const db::dbLocatorUnit_s> locator;                    // +0x1E4 the talker's head
  Fn<SpeechBubbleFinishedFunc> finished;                     // +0x1E8
  Ptr<void> finishedContext;                                 // +0x1EC
  Ptr<pinataactor::pinataactorSpeechPhrase_s> phrase;        // +0x1F0
  Ptr<pinataactor::pinataactorSpeechPhrase_s> oldPhrase;     // +0x1F4 the one still finishing
  int32_t canPlayAudio;                                      // +0x1F8
  int32_t waitingToSpeak;                                    // +0x1FC
  int32_t speechDone;                                        // +0x200
  Ptr<app::appScene_s> ownerScene;                           // +0x204
  int32_t handleStopTalking;                                 // +0x208
  uint32_t allowBackButton;                                  // +0x20C
  int32_t playerActivityReset;                               // +0x210 the speech activity is off
  int32_t alignRight;                                        // +0x214 moved to the right edge of the screen
  int32_t followTalker;                                      // +0x218 follows the talker every tick
  int32_t pointAtTalker;                                     // +0x21C
  int32_t timelineFrame;                                     // +0x220 the timeline frame to show, -1 to point at the talker
};

// uiSplashScreenParams_s: the splash screen's ui params ("aid_misc_pinata_ui_params_cached_" of its scene,
// aid_misc_pinata_ui_params_cached_ingamesplashscreen), the data assetManOpen gives for it (docs/native_install.md 10.4,
// Misc as native records): the picture of each splash index, eight bytes an aid, which SplashScreen::OnInit opens at
// +8 times its init's index (0x82635208). Index 0 has no picture; 1 to 6 are the arctic, desert, just for fun, Live,
// Vision and competitions splashes.
struct uiSplashScreenParams_s {
  uint8_t pictures[7][8];  // +0
};

// SplashScreen (480 bytes): its init data is the picture's index. The scene's localPlayer word (+468) is set when the
// splash screen is for the other player.
struct SplashScreen_s {
  uiXuiScenePinata_s base;                                   // +0x000
  Ptr<const void> texture;                                   // +0x1D8 the picture's open texture
  Ptr<XuiClass_SpeechBubble_s> control;                      // +0x1DC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(XuiClass_SpeechBubbleInit_s) == 32 && sizeof(SpeechBubbleInit_s) == 116);
static_assert(offsetof(SpeechBubbleInit_s, talker) == 52 && offsetof(SpeechBubbleInit_s, handleStopTalking) == 80 && offsetof(SpeechBubbleInit_s, timelineFrame) == 112);
static_assert(sizeof(SpeechBubble_s) == 548 && offsetof(SpeechBubble_s, ownerScene) == 516 && offsetof(SpeechBubble_s, timelineFrame) == 544);
static_assert(sizeof(SplashScreen_s) == 480);
#endif

// SpeechBubble and SpeechBubbleSmall.
const uiXuiSceneFuncs_s* SpeechBubbleGetFuncs();  // native only
int32_t SpeechBubble__CreateInstance(uiXuiHandle object, void** out);
int32_t SpeechBubbleSmall__CreateInstance(uiXuiHandle object, void** out);
uint32_t SpeechBubble__OnInit(SpeechBubble_s* self, SpeechBubbleInit_s* init);
void SpeechBubble__OnDestroy(SpeechBubble_s* self);
void SpeechBubble__SetLeftStickVisual(SpeechBubble_s* self, uint32_t on);
void SpeechBubble__OnOpenShow(SpeechBubble_s* self);
void SpeechBubble__OnClosing(SpeechBubble_s* self, uint32_t back);
int32_t SpeechBubble___MeUpdatePosToSuitTalker(SpeechBubble_s* self);
void SpeechBubble__SetupTransitions(SpeechBubble_s* self, uint32_t quadrant);
void SpeechBubble___MeStopActiveSpeech(SpeechBubble_s* self);
void SpeechBubble___MeStopAllSpeech(SpeechBubble_s* self);
void SpeechBubble__GameMessageHandler(SpeechBubble_s* self, obj::objMsg_s* msg);
void SpeechBubble__OnTick(SpeechBubble_s* self, float seconds);
void SpeechBubble__OnTransToFinished(SpeechBubble_s* self);
uint32_t SpeechBubble__CanBeDrawn(SpeechBubble_s* self);
void uiXuiIngameSpeechBubbleRegisterClasses();

// Native only: a passing word (docs/native_fabric_strategies.md 4.2). The game has the small bubble and never opens it, so
// it is what a pinata of a mod says something in while the player goes on playing: it keeps over the pinata's head, takes no
// button and is no talk with the player. The text is html as the game's speech is, and scrolls when it is long. Returns the
// scene's id, 0 when there is no ui.
uint32_t uiSpeechBubbleSmallOpen(avatar::avatarInst_s* talker, const char16_t* text);
// The bubble closes, and forgets its talker, which may be about to go. Nothing happens when it is closed already.
void uiSpeechBubbleSmallClose(uint32_t scene);

// SplashScreen.
const uiXuiSceneFuncs_s* SplashScreenGetFuncs();  // native only
int32_t SplashScreen__CreateInstance(uiXuiHandle object, void** out);
uint32_t SplashScreen__OnInit(SplashScreen_s* self, const uint32_t* init);
void SplashScreen__OnDestroy(SplashScreen_s* self);
void SplashScreen__OnTick(SplashScreen_s* self, float seconds);
void SplashScreen__GameMessageHandler(SplashScreen_s* self, obj::objMsg_s* msg);

}  // namespace detip::native::ui
