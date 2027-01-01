#pragma once

// ui_xui_ingame_cookiecutter, native: the structures of the cookie cutter tool's scene and of the show judge's card and
// queue the link placed beside it (stage 1 ui_xui_ingame_cookiecutter.cpp). Fields keep the guest's order; the sizes are
// asserted in 32 bit mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::cursor {
struct cursorCookieCutter_s;
}  // namespace detip::native::cursor

namespace detip::native::ui {

struct uiXuiScrollyList_s;  // the scrolly list the shape menu is (ui_xui_class_pinata_views_types.h)
struct uiShowJudge_s;
struct uiShowJudgeQueue_s;

// The callbacks the show hands its judge scenes: told (the scene's owner, the judge, a value) of the show's events and
// of the card's state changes. (As in entity_scenecontrol_pinata_show_pending.h.)
using uiJudgeEventFunc = void (*)(void* context, uint32_t value, uint32_t event);
using uiJudgeStateFunc = void (*)(void* context, uint32_t judge, uint32_t state);

// ---------------------------------------------------------------------------------------------------------------------
// ShowJudge (scene 100) and ShowJudgeQueue (scene 99)
// ---------------------------------------------------------------------------------------------------------------------

// The judge card's textures, by the names their aids end in.
inline constexpr uint32_t kShowJudgeTextureIntro = 0;
inline constexpr uint32_t kShowJudgeTextureNay = 1;
inline constexpr uint32_t kShowJudgeTextureShrug = 2;
inline constexpr uint32_t kShowJudgeTextureThink = 3;
inline constexpr uint32_t kShowJudgeTextureWait = 4;
inline constexpr uint32_t kShowJudgeTextureYay = 5;
inline constexpr uint32_t kShowJudgeTextureBlack = 6;
inline constexpr uint32_t kShowJudgeTextures = 7;

// ShowJudge (536 bytes on the guest): the card of the judge on show, its state 0 (hidden) to 11 the steps of the show.
struct uiShowJudge_s {
  uiXuiScenePinata_s scene;
  Ptr<uiXuiTimeline_s> timeline;              // +0x1D8 its visual's
  Ptr<uiShowJudgeQueue_s> queue;              // +0x1DC set by the show
  int32_t state;                              // +0x1E0
  uiXuiHandle judgeImage;                     // +0x1E4 "judge_image"
  uiXuiHandle judgeName;                      // +0x1E8 "judge_name"
  Ptr<void> textures[kShowJudgeTextures];     // +0x1EC the judge's open textures
  uint32_t judge;                             // +0x208 the judge's tag
  Fn<uiJudgeStateFunc> stateCallback;         // +0x20C told of every state change
  Fn<uiJudgeEventFunc> eventCallback;         // +0x210 told of the show's events
  int32_t lastFrame;                          // +0x214 the timeline frame the tick last looked at
};

inline constexpr uint32_t kShowJudgeQueueSize = 5;

// ShowJudgeQueue (560 bytes on the guest): the five judges queueing up and coming on one by one; its state 0 hidden, 1 a
// judge coming, 2 waiting, 3 a judge going, 4 gone.
struct uiShowJudgeQueue_s {
  uiXuiScenePinata_s scene;
  Ptr<uiXuiTimeline_s> timeline;                    // +0x1D8 its visual's
  Ptr<uiShowJudge_s> card;                          // +0x1DC the card of the judge on show
  int32_t state;                                    // +0x1E0
  uiXuiHandle images[kShowJudgeQueueSize];          // +0x1E4 "0" to "4" of "judge_group"
  Ptr<void> portraits[kShowJudgeQueueSize];         // +0x1F8 their open textures
  uint32_t judges[kShowJudgeQueueSize];             // +0x20C the judges' tags
  uint32_t nextJudge;                               // +0x220 the judge the next "_cs" frame announces
  int32_t currentJudge;                             // +0x224 the judge on show, -1 for none
  int32_t lastFrame;                                // +0x228 the timeline frame the tick last looked at
  Fn<uiJudgeEventFunc> callback;                    // +0x22C told of each judge announced
};

// ---------------------------------------------------------------------------------------------------------------------
// CookieCutterUI (scene 9) with its shape menu (scene 10) and size bar (scene 11)
// ---------------------------------------------------------------------------------------------------------------------

inline constexpr uint32_t kCookieCutterShapes = 3;

// CookieCutterUI (504 bytes on the guest): the shape menu and the size bar nested in their holders, and the shapes'
// textures the menu shows.
struct uiCookieCutterUI_s {
  uiXuiScenePinata_s scene;
  Ptr<cursor::cursorCookieCutter_s> cursor;         // +0x1D8 the init data's first word
  uiXuiHandle shapeHolder;                          // +0x1DC "shapeMenuContainer"
  Ptr<uiXuiScrollyList_s> shapeMenu;                // +0x1E0 CookieCutterShapeMenu nested in it
  uiXuiHandle sizeHolder;                           // +0x1E4 "sizebarContainer"
  Ptr<uiXuiScenePinata_s> sizebar;                  // +0x1E8 CookieCutterSizebar nested in it
  Ptr<void> shapeTextures[kCookieCutterShapes];     // +0x1EC circle, square and triangle
};

// The block CookieCutterUI is opened with: the cookie cutter.
struct uiCookieCutterUIInit_s {
  Ptr<cursor::cursorCookieCutter_s> cursor;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(uiShowJudge_s) == 536 && offsetof(uiShowJudge_s, textures) == 492 && offsetof(uiShowJudge_s, lastFrame) == 532);
static_assert(sizeof(uiShowJudgeQueue_s) == 560 && offsetof(uiShowJudgeQueue_s, judges) == 524 && offsetof(uiShowJudgeQueue_s, callback) == 556);
static_assert(sizeof(uiCookieCutterUI_s) == 504 && offsetof(uiCookieCutterUI_s, shapeTextures) == 492);
#endif

}  // namespace detip::native::ui
