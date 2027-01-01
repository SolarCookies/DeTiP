#pragma once

// ui_xui_ingame_cookiecutter, native: the cookie cutter tool's scene with its shape menu and size bar, and the show
// judge's card and queue (stage 1 ui_xui_ingame_cookiecutter.cpp). Each is marked with its guest symbol where it is
// defined.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_cookiecutter_types.h"

namespace detip::native::ui {

// ShowJudgeQueue. MeReleaseQueue takes the queue as the competition's declaration has it (ShowJudgeQueue::OnDestroy,
// native in ui_xui_ingame_competition_options.cpp, passes it on).
int32_t ShowJudgeQueue__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShowJudgeQueue__OnInit(uiShowJudgeQueue_s* self);
void ShowJudgeQueue__OnTick(uiShowJudgeQueue_s* self);
uint32_t ShowJudgeQueue__OnTimelineEnd(uiShowJudgeQueue_s* self);
void ShowJudgeQueue__MeNextJudge(uiShowJudgeQueue_s* self);
void ShowJudgeQueue__MeReleaseQueue(void* queue);

// ShowJudge.
int32_t ShowJudge__CreateInstance(uiXuiHandle object, void** out);
uint32_t ShowJudge__OnInit(uiShowJudge_s* self);
void ShowJudge__OnTick(uiShowJudge_s* self);
uint32_t ShowJudge__OnTimelineEnd(uiShowJudge_s* self);
void ShowJudge__SetJudge(uiShowJudge_s* self, uint32_t judge);
uint32_t ShowJudge__MeIsStateEven(const uiShowJudge_s* self);
void ShowJudge__SetState(uiShowJudge_s* self, uint32_t state);
void ShowJudge__MeReleaseJudgeTextures(uiShowJudge_s* self);
void ShowJudge__OnDestroy(uiShowJudge_s* self);
void uiXuiIngameShowJudgeRegisterClasses();

// The fields of the judge queue and card the competition show reads and writes inline (native only, declared for the
// show by entity_scenecontrol_pinata_show_pending.h): the queue's state, judge on show, control, card, five judges,
// portraits and images and its event callback; the card's queue, state and its event and state callbacks.
int32_t uiShowJudgeQueueGetState(const uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetState(uiShowJudgeQueue_s* queue, int32_t state);
int32_t uiShowJudgeQueueGetJudge(const uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetJudge(uiShowJudgeQueue_s* queue, int32_t judge);
uint32_t uiShowJudgeQueueGetControl(const uiShowJudgeQueue_s* queue);
uiShowJudge_s* uiShowJudgeQueueGetPanel(uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetPanel(uiShowJudgeQueue_s* queue, uiShowJudge_s* panel);
uint32_t* uiShowJudgeQueueGetCharacters(uiShowJudgeQueue_s* queue);
Ptr<void>* uiShowJudgeQueueGetPortraits(uiShowJudgeQueue_s* queue);
uint32_t* uiShowJudgeQueueGetImages(uiShowJudgeQueue_s* queue);
void uiShowJudgeQueueSetEventCallback(uiShowJudgeQueue_s* queue, uiJudgeEventFunc callback);
void uiShowJudgeSetQueue(uiShowJudge_s* panel, uiShowJudgeQueue_s* queue);
int32_t uiShowJudgeGetState(const uiShowJudge_s* panel);
void uiShowJudgeSetEventCallback(uiShowJudge_s* panel, uiJudgeEventFunc callback);
void uiShowJudgeSetStateCallback(uiShowJudge_s* panel, uiJudgeStateFunc callback);

// The cookie cutter.
int32_t CookieCutterShapeMenu__CreateInstance(uiXuiHandle object, void** out);
int32_t CookieCutterSizebar__CreateInstance(uiXuiHandle object, void** out);
int32_t CookieCutterUI__CreateInstance(uiXuiHandle object, void** out);
uint32_t CookieCutterShapeMenu__OnInit(uiXuiScrollyList_s* self, const void* init);
uint32_t CookieCutterUI__OnInit(uiCookieCutterUI_s* self, const uiCookieCutterUIInit_s* init);
void CookieCutterUI__OnDestroy(uiCookieCutterUI_s* self);
uint32_t meShapeMenuSelectionChanged(uiXuiScrollyList_s* list, uint32_t shape, uint32_t frames, uint32_t repeat, void* data, uint32_t* answer, float framesF);
void uiXuiIngameCookieCutterRegisterClasses();

// vtbl_CookieCutterSizebar (0x82150850), which the camera reticule shares. Native only.
const uiXuiSceneFuncs_s* CookieCutterSizebar_GetVtable();

}  // namespace detip::native::ui
