#pragma once

// ui_xui_class_controls, native: the structs of the game's own XUI controls (stage 1
// game/ui/ui_xui/ui_xui_class/ui_xui_class_button.cpp, ui_xui_class_dynamictexture.cpp and ui_xui_class_speechbubble.cpp):
// the button (XuiClass_Button_c), the dynamic texture (XuiClass_DynamicTexture_c) and the speech bubble
// (XuiClass_SpeechBubble, an html control), with the message blocks their XDK helpers build. Same names, fields and order
// as stage 1; offsets in the comments are the guest's.
//
// Each class's vtable is uiXuiElementFuncs_s (ui_xui_types.h): the object procedure, the message map and the deleting
// destructor, an arena object built on first use by the class's GetFuncs function.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_pinata/ui_xui_class_pinata_lists_types.h"
#include "game/ui/ui_xui/ui_xui_types.h"
#include "render/render_types.h"

namespace detip::native::model {

struct modelInst_s;  // a drawn model (glModel_s, stage 1 game/gl)

}  // namespace detip::native::model

namespace detip::native::ui {

// ---------------------------------------------------------------------------------------------------------------------
// XuiClass_Button_c (644 bytes)

// The pad key codes (VK_PAD_*) the button maps onto its key states: the 8 face keys, then the dpad, the left thumb and
// the right thumb directions in groups of 16 codes, 8 of them used.
inline constexpr uint32_t kXuiButtonKeyA = 22528;      // VK_PAD_A, the first key code
inline constexpr uint32_t kXuiButtonKeyB = 22529;      // VK_PAD_B
inline constexpr uint32_t kXuiButtonKeyAltA = 22592;   // the alternate A code, pressing as A
inline constexpr uint32_t kXuiButtonKeyAltB = 22593;   // the alternate B code, pressing as B
inline constexpr uint32_t kXuiButtonStateCount = 32;
inline constexpr uint32_t kXuiButtonKeyframeCount = 10;
inline constexpr uint32_t kXuiButtonImagePathCount = 3;

// A key state's mode.
inline constexpr int32_t kXuiButtonPressed = 1;
inline constexpr int32_t kXuiButtonHeld = 2;
inline constexpr int32_t kXuiButtonIdle = 3;

// One key state (16 bytes).
struct uiXuiButtonState_s {
  int32_t mode;      // +0x00 kXuiButton*: idle, pressed or held
  uint32_t released; // +0x04 the key went up while it was pressed or held
  uint32_t refused;  // +0x08 the press is not the scene's (another control took it, or the scene refused it): the
                     //       scene is told nothing more of it (stage 1 kStateHandled)
  float time;        // +0x0C the seconds the press has lasted
};

struct uiXuiButton_s {
  uiXuiElementImpl_s impl;                               // +0x000
  uiXuiButtonState_s states[kXuiButtonStateCount];       // +0x008
  uint32_t pressKey;                                     // +0x208 the key code that presses the button
  uint32_t unknown_20C;                                  // +0x20C
  uint32_t holdable;                                     // +0x210 a press lasting holdTime becomes a hold
  uint32_t playsAnims;                                   // +0x214 the last press plays the keyframed animations
  uint32_t hasHold;                                      // +0x218 the release animation is not played
  float holdTime;                                        // +0x21C the seconds a press lasts before it holds or ends
  uint32_t keepPress;                                    // +0x220 the button never takes or lets go its user's press
  uint32_t keyframesFound;                               // +0x224 the ten named frames were found
  int32_t keyframes[kXuiButtonKeyframeCount];            // +0x228 the frames of the names in kXuiButtonKeyframeNames
  union {
    uint32_t unknown_250;                                // +0x250 a word the scene gives it (a tool, a level, a tag)
    Ptr<void> data;                                      // or an object: the button menu's action, a leaf's description
  };
  uint32_t pressUser;                                    // +0x254 the user of the last press
  uint32_t user;                                         // +0x258 the user it answers, 255 for any
  uint32_t userKnown;                                    // +0x25C the user is set (else taken from the scene)
  uiXuiHandle flash;                                     // +0x260 the visual's help_flash child, found once
  uiXuiHandle effect;                                    // +0x264 the press effect's element
  float effectTime;                                      // +0x268 the press effect's seconds left, NaN while none runs
  uint32_t hasKeyframes;                                 // +0x26C
  Ptr<const char16_t> imagePaths[kXuiButtonImagePathCount];  // +0x270 ImagePath_1 to 3, the UI's strings
  uint32_t acceptAllInput;                               // +0x27C every key presses it (a state each)
  uint32_t unfocusedInput;                               // +0x280 it is pressed without the focus
  uiXuiHandle visualWithoutKeyframes;                    // native: the visual that lacked one of the named frames, not searched again
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClass_DynamicTexture_c (104 bytes): an image element showing a texture the game draws a model into.

// The draw a dynamic texture makes instead of its model (+96): the position, the orientation and the scale its model
// would be drawn with.
using uiXuiDynamicTextureDrawFunc = void (*)(const float* position, const float* orientation, float scale);

struct uiXuiDynamicTexture_s {
  uiXuiElementImpl_s impl;                        // +0x00
  Ptr<uiXuiSystem_s> system;                      // +0x08
  float centreX;                                  // +0x0C
  float centreY;                                  // +0x10
  float widthRatio;                               // +0x14 the element's width over the screen's
  float heightRatio;                              // +0x18
  uiXuiHandle brush;                              // +0x1C the texture's brush, handed out as its source image
  render::TextureId texture;                      // +0x20
  render::TextureId colourSurface;                // +0x24 the render target it draws into
  render::TextureId depthSurface;                 // +0x28
  uint32_t viewport[4];                           // +0x2C x, y, width and height
  uint32_t width;                                 // +0x3C the element's width rounded up to 32
  uint32_t height;                                // +0x40
  Ptr<model::modelInst_s> model;                  // +0x44 the model it draws, null for none
  float position[2];                              // +0x48
  float orientation[3];                           // +0x50
  float scale;                                    // +0x5C 1
  Fn<uiXuiDynamicTextureDrawFunc> draw;           // +0x60 drawn instead of the model when set
  uint32_t unknown_64;                            // +0x64
};

// ---------------------------------------------------------------------------------------------------------------------
// XuiClass_SpeechBubble (4228 bytes): an html control that shows a character's speech, scrolling a page at a time.

// The callbacks a bubble is given: told it finished (with the state it tells, 3 once told), asked whether it may finish,
// told all its text shows.
using uiXuiSpeechBubbleTellFunc = void (*)(void* context, uint32_t state);
using uiXuiSpeechBubbleAskFunc = int32_t (*)(void* context);

// The bubble's states.
inline constexpr uint32_t kXuiSpeechBubbleWaiting = 1;    // waiting startShowTime before it scrolls
inline constexpr uint32_t kXuiSpeechBubbleScrolling = 2;
inline constexpr uint32_t kXuiSpeechBubbleHolding = 3;    // showing its text for endShowTime
inline constexpr uint32_t kXuiSpeechBubbleFinished = 4;

// The speech bubble params (16 bytes, uiXuiClassSpeechBubbleParams_Serialise): the times and scroll speeds.
struct uiXuiSpeechBubbleParams_s {
  float startShowTimeSecs;  // +0x00 the wait before it scrolls
  float endShowTimeSecs;    // +0x04 the hold once its text shows
  float slowScrollSpeed;    // +0x08
  float fastScrollSpeed;    // +0x0C
};

// The block a bubble is set up with (OnInit's init, 32 bytes).
struct uiXuiSpeechBubbleInit_s {
  Fn<uiXuiSpeechBubbleTellFunc> allShown;    // +0x00
  Ptr<void> allShownContext;                 // +0x04
  Fn<uiXuiSpeechBubbleTellFunc> finished;    // +0x08
  Ptr<void> finishedContext;                 // +0x0C
  Fn<uiXuiSpeechBubbleAskFunc> mayFinish;    // +0x10
  Ptr<void> mayFinishContext;                // +0x14
  Ptr<const char16_t> text;                  // +0x18 the speech, null for none yet
  int32_t linesShown;                        // +0x1C the lines the bubble shows at once
};

struct uiXuiSpeechBubble_s {
  uiXuiElementImpl_s impl;                   // +0x0000
  uiXuiHtmlText_s html;                      // +0x0008 its element (+0x101C) is the bubble's handle once initialised
  uint32_t state;                            // +0x1024 kXuiSpeechBubble*, 0 before a text
  int32_t contentWidth;                      // +0x1028
  int32_t contentHeight;                     // +0x102C
  int32_t lineHeight;                        // +0x1030 35
  uint32_t unknown_1034;                     // +0x1034
  int32_t linesShown;                        // +0x1038
  int32_t linesHidden;                       // +0x103C the lines past what shows
  uint32_t initialised;                      // +0x1040
  uint32_t measured;                         // +0x1044 its content was measured on its first tick
  uint32_t scrollPending;                    // +0x1048 cleared by a key press: the text is not scrolled
  uint32_t scrollTime;                       // +0x104C
  float startShowTime;                       // +0x1050 the wait before it scrolls, copied to its timer on a new text
  float endShowTime;                         // +0x1054 the hold once its text shows, copied likewise
  float startShowTimer;                      // +0x1058 the wait left
  float endShowTimer;                        // +0x105C the hold left
  float slowScrollSpeed;                     // +0x1060
  float fastScrollSpeed;                     // +0x1064
  Fn<uiXuiSpeechBubbleTellFunc> finished;    // +0x1068
  Ptr<void> finishedContext;                 // +0x106C
  Fn<uiXuiSpeechBubbleAskFunc> mayFinish;    // +0x1070
  Ptr<void> mayFinishContext;                // +0x1074
  Fn<uiXuiSpeechBubbleTellFunc> allShown;    // +0x1078
  Ptr<void> allShownContext;                 // +0x107C
  uint32_t callbackState;                    // +0x1080 the state the callbacks are told, 3 once one was
};

// ---------------------------------------------------------------------------------------------------------------------
// The XDK helpers' message blocks.

// XUIMessageGetContentDims (XM_GET_CONTENT_DIMS's data, 16 bytes): an html control's content size.
struct uiXuiContentDims_s {
  int32_t unknown_00;
  int32_t height;      // +0x04
  int32_t unknown_08;
  int32_t width;       // +0x0C
};

// XUIMessageSetSmoothScroll (XM_SET_SMOOTH_SCROLL's data, 24 bytes).
struct uiXuiSmoothScroll_s {
  uint32_t orientation;  // +0x00 0 vertical
  uint32_t enable;       // +0x04
  float speed;           // +0x08
  float start;           // +0x0C
  float end;             // +0x10
  uint32_t unknown_14;
};

// An html control's vertical scroll info (XuiHtmlControlGetVScrollInfo's block, 20 bytes; CXuiHtmlControl fills it from
// its +16 to +32).
struct uiXuiHtmlScrollInfo_s {
  uint32_t busy;         // +0x00 the control's +16 was set: the info is not settled
  int32_t position;      // +0x04 the top line shown
  int32_t unknown_08;
  int32_t unknown_0C;
  int32_t lastPosition;  // +0x10 the top line of the last page
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiXuiButtonState_s) == 16 && sizeof(uiXuiButton_s) == 644 + sizeof(uiXuiHandle));
static_assert(offsetof(uiXuiButton_s, pressKey) == 520 && offsetof(uiXuiButton_s, keyframes) == 552 && offsetof(uiXuiButton_s, user) == 600 && offsetof(uiXuiButton_s, imagePaths) == 624);
static_assert(sizeof(uiXuiDynamicTexture_s) == 104 && offsetof(uiXuiDynamicTexture_s, brush) == 28 && offsetof(uiXuiDynamicTexture_s, model) == 68 && offsetof(uiXuiDynamicTexture_s, scale) == 92);
static_assert(sizeof(uiXuiSpeechBubbleParams_s) == 16 && sizeof(uiXuiSpeechBubbleInit_s) == 32 && sizeof(uiXuiSpeechBubble_s) == 4228);
static_assert(offsetof(uiXuiSpeechBubble_s, state) == 4132 && offsetof(uiXuiSpeechBubble_s, measured) == 4164 && offsetof(uiXuiSpeechBubble_s, startShowTime) == 4176 && offsetof(uiXuiSpeechBubble_s, finished) == 4200);
static_assert(sizeof(uiXuiContentDims_s) == 16 && sizeof(uiXuiSmoothScroll_s) == 24 && sizeof(uiXuiHtmlScrollInfo_s) == 20);
#endif

}  // namespace detip::native::ui
