#pragma once

// ui_xui_ingame alerts, native: the functions of the alerts bar (stage 1 ui_xui_ingame_alertsbar.cpp), the alerts
// (ui_xui_ingame_alert.cpp and ui_xui_ingame_alert/) and their subject line that have native versions, by the source
// file they mirror. Each is marked with its guest symbol where it is defined.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert_types.h"

namespace detip::native::support {
struct supportPinataGameEvent_s;
}  // namespace detip::native::support

namespace detip::native::ui {

// ui_xui_ingame_alert.cpp: IngameAlert.
const IngameAlertFuncs_s* IngameAlertGetFuncs();  // native only
int32_t IngameAlert__CreateInstance(uiXuiHandle object, void** out);
IngameAlert_s* IngameAlert__IngameAlert(IngameAlert_s* self, uint32_t scene);
void IngameAlert__OnDestroy(IngameAlert_s* self);
uint32_t IngameAlert__OnInit(IngameAlert_s* self, IngameAlertInit_s* init);
void IngameAlert__OnTick(IngameAlert_s* self, float dt);
int32_t IngameAlert___MeAutoAppear(IngameAlert_s* self);
void IngameAlert___MeShowRemoteCamera(IngameAlert_s* self, uint32_t scene, void* data);
uint32_t IngameAlert___MeMoveLeft(IngameAlert_s* self, float dt);
uint32_t IngameAlert___MeDropDown(IngameAlert_s* self, float dt);
void IngameAlert__GameMessageHandler(IngameAlert_s* self, obj::objMsg_s* msg);
void IngameAlert___MeLoadBundle(IngameAlert_s* self, const uint8_t* id);
void IngameAlert___MeConfirmReturnToMainGarden(IngameAlert_s* self, IngameAlertReturnFunc callback);
void IngameAlert__OnTransToFinished(IngameAlert_s* self);
void IngameAlert___MeAlertViewedInitial(IngameAlert_s* self, uint32_t cancelled);
void IngameAlert___MeAlertViewedFinal(IngameAlert_s* self);
uint32_t IngameAlert__EnableCommands(IngameAlert_s* self, uint32_t enable);
uint32_t IngameAlert__OnTimelineEnd(IngameAlert_s* self, const char16_t* name);
void IngameAlert___MeSetSubState(IngameAlert_s* self, int32_t state);
void IngameAlert__ShowGuide(IngameAlert_s* self, uint32_t show, uint32_t flag);
uint32_t IngameAlert__OnPressing(IngameAlert_s* self, uiXuiHandle object, uint32_t key);
void IngameAlert__CloseAction(IngameAlert_s* self, uint32_t closeOpen);
uint32_t IngameAlert___MeRemoveFromAlertsBar(IngameAlert_s* self);
uint32_t IngameAlert__OnSetFocus(IngameAlert_s* self);
uint32_t IngameAlert__OnKillFocus(IngameAlert_s* self);
void IngameAlert__OnOpenShow(IngameAlert_s* self);
uint32_t IngameAlert__CanBeRemoved(IngameAlert_s* self);
void mePipFinished(uint32_t id, uint32_t reason);
void meRemoteCameraFinished(IngameAlert_s* alert, uint32_t reason);
void uiXuiIngameAlertRegisterClasses();
uiAlertParams_s* uiGetAlertParams();  // native only: g_ingameAlertParams (0x83D1F954)
void IngameAlert___MeShowPip(IngameAlert_s* self, uint32_t character, uint32_t cancelOpen, uint32_t keepOpen, const uint8_t* pipAid, uiLocTextArgList_s* args, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t user, uint32_t g, const char* cue);
void IngameAlert___MeSetCursorHijacked(IngameAlert_s* self, uint32_t hijack);

// ui_xui_ingame_alert/: the alert classes' CreateInstance (each file's own functions follow below).
int32_t IngameAlertAward__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertCharacter__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertFight__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertFirstSighting__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertMail__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertMate__CreateInstance(uiXuiHandle object, void** out);
int32_t IngameAlertNewResident__CreateInstance(uiXuiHandle object, void** out);

// ui_xui_ingame_alert/ui_xui_ingame_alert_subjectline.cpp: IngameAlertSubjectLine (scene 128).
const uiXuiSceneFuncs_s* IngameAlertSubjectLineGetFuncs();  // native only
int32_t IngameAlertSubjectLine__CreateInstance(uiXuiHandle object, void** out);
uint32_t IngameAlertSubjectLine__OnInit(IngameAlertSubjectLine_s* self);
void IngameAlertSubjectLine__OnDestroy(IngameAlertSubjectLine_s* self);
void IngameAlertSubjectLine__OnTick(IngameAlertSubjectLine_s* self, float step);
void IngameAlertSubjectLine__OnCloseHide(IngameAlertSubjectLine_s* self);
void IngameAlertSubjectLine__OnTransToFinished(IngameAlertSubjectLine_s* self);
void IngameAlertSubjectLine__ClearQueue(IngameAlertSubjectLine_s* self);
void IngameAlertSubjectLine__AddSubject(IngameAlertSubjectLine_s* self, const char* key, uiLocTextArgList_s* args, const char* label, const char* tag, const award::awardId_s* award, uint32_t first);
void IngameAlertSubjectLine___MeSetSubState(IngameAlertSubjectLine_s* self, uint32_t state);
void IngameAlertSubjectLine___MeShowNextSubject(IngameAlertSubjectLine_s* self);
void uiXuiIngameAlertSubjectLineRegisterClasses();

// ui_xui_ingame_alertsbar.cpp: IngameAlertsBar (scene 127).
const uiXuiSceneFuncs_s* IngameAlertsBarGetFuncs();  // native only
void IngameAlertsBar__GameMessageHandler(IngameAlertsBar_s* self, obj::objMsg_s* msg);
int32_t IngameAlertsBar__CreateInstance(uiXuiHandle object, void** out);
void IngameAlertsBar__OnDestroy(IngameAlertsBar_s* self);
uint32_t IngameAlertsBar__OnSetEnabled(IngameAlertsBar_s* self, uint32_t enable);
void IngameAlertsBar___MeWakeUpAlerts(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list, uint32_t wake);
void IngameAlertsBar___MeCheckAlertsForBundleLoading(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list, uint32_t wake);
void IngameAlertsBar__OnTick(IngameAlertsBar_s* self, float dt);
void IngameAlertsBar___MeMove(IngameAlertsBar_s* self, float dt);
void IngameAlertsBar___MeTestAutomaticAlerts(IngameAlertsBar_s* self);
void IngameAlertsBar__AddSubjectLineWarning(IngameAlertsBar_s* self);
uint32_t IngameAlertsBar__OnPressing(IngameAlertsBar_s* self, uiXuiHandle object, uint32_t key, uint32_t user);
uint32_t IngameAlertsBar__OnHoldStart(IngameAlertsBar_s* self, uiXuiHandle object);
uint32_t IngameAlertsBar__OnHoldEnd(IngameAlertsBar_s* self, uiXuiHandle object);
uint32_t IngameAlertsBar__OnPress(IngameAlertsBar_s* self, uiXuiHandle object);
void IngameAlertsBar___MeSwitchToAlertsBar(IngameAlertsBar_s* self, uint32_t propose);
void IngameAlertsBar__NotifySelectedAlertMoved(IngameAlertsBar_s* self, IngameAlert_s* alert);
void IngameAlertsBar___MeSetAlertsOpacity(IngameAlertsBar_s* self, uint32_t on);
uint32_t IngameAlertsBar___MeRearrangeAlerts(IngameAlertsBar_s* self, uint32_t forward);
IngameAlert_s* IngameAlertsBar___MeGetAlert(IngameAlertsBar_s* self, uint32_t id);
void IngameAlertsBar__AddAlert(IngameAlertsBar_s* self, uint32_t sceneId, IngameAlertInit_s* params);
uint32_t IngameAlertsBar___MeMakeRoomForAlert(IngameAlertsBar_s* self);
uint32_t IngameAlertsBar___MeAreAnyDisplayedAlertsLoadingBundles(IngameAlertsBar_s* self);
void IngameAlertsBar___MeOpenAlert(IngameAlertsBar_s* self, IngameAlert_s* alert);
void IngameAlertsBar___MeAddSubjectLineText(IngameAlertsBar_s* self, IngameAlert_s* alert, const award::awardId_s* extra);
void IngameAlertsBar__RemoveAlert(IngameAlertsBar_s* self, uint32_t id);
uint32_t IngameAlertsBar___MeRemoveAlert(IngameAlertsBar_s* self, IngameAlertsBarNode_s* node, uint32_t force);
void IngameAlertsBar__SwitchToAutomaticAlert(IngameAlertsBar_s* self, uint32_t id);
void IngameAlertsBar___MeAddAlertMate(IngameAlertsBar_s* self, const support::supportPinataGameEvent_s* mate);
void IngameAlertsBar___MeAddAlertMail(IngameAlertsBar_s* self, const support::supportPinataGameEvent_s* mail);
void IngameAlertsBar___MePlayAlertSelectedSfx(IngameAlertsBar_s* self);
void IngameAlertsBar__NotifyAlertViewing(IngameAlertsBar_s* self, uint32_t viewing);
uint32_t IngameAlertsBar__AreAnyAutomaticAlerts(IngameAlertsBar_s* self, ds::dsLinkedListNode_s* list);
uint32_t uiXuiIngameAlertsBarAreAnyAutomaticAlerts();
uint32_t IngameAlertsBar__OnInit(IngameAlertsBar_s* self);
void IngameAlertsBar___MeLayoutAlerts(IngameAlertsBar_s* self);
void IngameAlertsBar___MeSwitchFromAlertsBar(IngameAlertsBar_s* self);

}  // namespace detip::native::ui
