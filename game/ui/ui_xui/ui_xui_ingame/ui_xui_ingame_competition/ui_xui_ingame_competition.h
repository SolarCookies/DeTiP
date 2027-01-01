#pragma once

// ui_xui_ingame_competition (border, hud, judge selection, leaderboard, options), native: the functions of these
// scenes (each marked with its guest symbol where it is defined).

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_avatar/ui_xui_ingame_avatar_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_competition/ui_xui_ingame_competition_types.h"
#include "ml/ml_types.h"

namespace detip::native::live {
struct liveNetworkAddress_s;
struct liveSessionUser_s;
}  // namespace detip::native::live

namespace detip::native::ui {

struct uiXuiHyperListUnit_s;  // a hyper list unit (ui_xui_class_pinata_lists_types.h)

// ui_xui_ingame_competition_border.cpp
int32_t CompetitionBorder__CreateInstance(uiXuiHandle object, void** out);
uint32_t CompetitionBorder__OnInit(uiCompetitionBorder_s* self, void* initData);
void CompetitionBorder__OnDestroy(uiCompetitionBorder_s* self);
void CompetitionBorder__ReturnToGarden(uiCompetitionBorder_s* self);
void j_Border__OnTick(uiCompetitionBorder_s* self);
void CompetitionBorder__OnDraw(uiCompetitionBorder_s* self);
void CompetitionBorder___MeSetSubState(uiCompetitionBorder_s* self, uint32_t state);
int32_t CompetitionBorderGetSubState(const uiCompetitionBorder_s* self);
int32_t CompetitionBorderGetShowing(const uiCompetitionBorder_s* self);
void CompetitionBorder___MeAppearSweptIn(uiCompetitionBorder_s* self);
void CompetitionBorder___MeAppearSweptOut(uiCompetitionBorder_s* self);
void CompetitionBorder___MeLoadingFinished(uiCompetitionBorder_s* self);
void CompetitionBorder___MeDisappearSweptIn(uiCompetitionBorder_s* self);
void CompetitionBorder__GameMessageHandler(uiCompetitionBorder_s* self, obj::objMsg_s* msg);
void CompetitionBorder___MeFinished(uiCompetitionBorder_s* self);

// ui_xui_ingame_competition_hud.cpp
int32_t CompetitionHud__CreateInstance(uiXuiHandle object, void** out);
int32_t CompetitionHudMessage__CreateInstance(uiXuiHandle object, void** out);
uiXuiButton_s* CompetitionHudSlotButton(uiCompetitionHud_s* hud, uint32_t slot);
uiXuiHandle* CompetitionHudSlotVisual(uiCompetitionHud_s* hud, uint32_t slot);
uiXuiHandle* CompetitionHudSlotMeter(uiCompetitionHud_s* hud, uint32_t slot);
uiXuiHandle* CompetitionHudLapLight(uiCompetitionHud_s* hud, uint32_t slot, uint32_t light);
int32_t CompetitionHudGetMode(const uiCompetitionHud_s* hud);
int32_t* CompetitionHudStartLight(uiCompetitionHud_s* hud);
uiXuiHandle* CompetitionHudLapsElement(uiCompetitionHud_s* hud);
uiXuiHandle* CompetitionHudLapText(uiCompetitionHud_s* hud);
uiXuiHandle* CompetitionHudLapsText(uiCompetitionHud_s* hud);
void CompetitionHud_Close(uiCompetitionHud_s* hud, uint32_t fromHandle);
uint32_t CompetitionHud__OnInit(uiCompetitionHud_s* self, uiCompetitionHudInit_s* init);
void CompetitionHud__OnTick(uiCompetitionHud_s* self, float seconds);
void CompetitionHud__FadeSlotsNearPosition(uiCompetitionHud_s* self, const ml::mlVec* pos, float radius);
void CompetitionHud__GameMessageHandler(uiCompetitionHud_s* self, obj::objMsg_s* msg);
void CompetitionHud__SetStartMessage(uiCompetitionHud_s* self, uint32_t label, char16_t* buffer, uint32_t size);
void CompetitionHud___MeSetVisual(uiCompetitionHud_s* self, uiXuiHandle* element, const char16_t* visual);
void CompetitionHud__SetButtonPrompt(uiCompetitionHud_s* self, uiXuiButton_s* button, uiXuiHandle* element, uint32_t show, uint32_t key, uint32_t label);
void CompetitionHud_SetSlotPrompt(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t show, uint32_t label);
void CompetitionHud_SetSlotPrompts(uiCompetitionHud_s* self, uint32_t slot, uint32_t key, uint32_t showSecond, uint32_t showReview, uint32_t label);
void CompetitionHud__ResetButtonPrompts(uiCompetitionHud_s* self);
uint32_t CompetitionHud__OnPress(uiCompetitionHud_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
uint32_t CompetitionHud_ShowMessage(uiCompetitionHud_s* self, uint32_t label);
void uiXuiIngameCompetitionHudRegisterClasses();
uiXuiGamerTag_s* XuiClassPinataGamerTag___MeEnsureXuiClassPinataGamerTag(uiXuiHandle handle);

// ui_xui_ingame_competition_judgeselection.cpp (with AvatarFinder's scene functions; ScrollyListGetObjectFromHandle
// is declared in ui_xui_ingame_avatar_xui_pending.h)
int32_t AvatarFinder__CreateInstance(uiXuiHandle object, void** out);
int32_t JudgeSelection__CreateInstance(uiXuiHandle object, void** out);
int32_t JudgeSelection__DispatchMessageMap(uiJudgeSelection_s* self, uiXuiMessage_s* msg);
uiJudgeSelection_s* JudgeSelection__JudgeSelection(uiJudgeSelection_s* self);
void JudgeSelection__OnDestroy(uiJudgeSelection_s* self);
void JudgeSelection__OnClosing(uiJudgeSelection_s* self);
uint32_t JudgeSelection__OnPress(uiJudgeSelection_s* self, uiXuiHandle control, uint32_t key, uint32_t user);
void JudgeSelection__MeSetSlotPrompt(int32_t slot, uint32_t show);
void JudgeSelection__MeSpinSlotWheel(uiJudgeSelection_s* self, uint32_t slot, float turn);
uint32_t JudgeSelection__OnInit(uiJudgeSelection_s* self, const uiJudgeSelectionInit_s* init);
void JudgeSelection__OnTick(uiJudgeSelection_s* self, float seconds);
void JudgeSelection___MeOnSelectJudgeMessage(uiJudgeSelection_s* self, uint32_t msgOffset, live::liveMsg_s* message, uint32_t key);
void JudgeSelection___MeSendSelections(uiJudgeSelection_s* self);
void JudgeSelection___MeSelectJudge(uiJudgeSelection_s* self, uint32_t judge, uiJudgeSelectionPlayer_s* player);
void JudgeSelection___MeCreateScrollyList(uiJudgeSelection_s* self, uiJudgeSelectionPlayer_s* player, uint32_t slot, uint32_t show);
void JudgeSelection___MeInitPlayers(uiJudgeSelection_s* self);
void JudgeSelection___MeInitJudgeData(uiJudgeSelection_s* self);
void JudgeSelection___MeTickAiPlayers(uiJudgeSelection_s* self, float seconds);
void JudgeSelection___MeFinishSelection(uiJudgeSelection_s* self);
void JudgeSelection___MeSelectJudgeForSlot(uiJudgeSelection_s* self, uint32_t slot);
uint32_t AvatarFinder__OnInit(uiAvatarFinder_s* self, const uiAvatarFinderInit_s* init);
void AvatarFinder__OnDestroy(uiAvatarFinder_s* self);
void AvatarFinder__OnTick(uiAvatarFinder_s* self, float seconds);

// ui_xui_ingame_competition_leaderboard.cpp
void CompetitionLeaderboard__FillLobbyItem(uiXuiScrollyList_s* self, uint32_t index, uint32_t a, uint32_t b, uiJudgeSelectionPlayer_s* item);
int32_t JudgeTalk__CreateInstance(uiXuiHandle object, void** out);
uint32_t JudgeTalk__OnInit(uiJudgeTalk_s* self);
uiCompetitionLeaderboardItems_s* CompetitionLeaderboardItems__GetObjectFromHandle(uiXuiHandle handle);
int32_t CompetitionLeaderboardItems__CreateInstance(uiXuiHandle object, void** out);
int32_t CompetitionLeaderboard__CreateInstance(uiXuiHandle object, void** out);
void CompetitionLeaderboard__OnDestroy(uiCompetitionLeaderboard_s* self);
void CompetitionLeaderboard__OnTick(uiCompetitionLeaderboard_s* self, float seconds);
void CompetitionLeaderboard__SetCursorStuff(uiCompetitionLeaderboard_s* self, uint32_t a, void* data, const ml::mlVec2* position, double x, double y, double z);
uiCompetitionLeaderboardItems_s* CompetitionLeaderboardItems__scalar_deleting_dtor(uiCompetitionLeaderboardItems_s* self, uint32_t flags);
uint32_t CompetitionLeaderboardItems___MeInitHyperListUnit(uiCompetitionLeaderboardItems_s* self, uiXuiHyperListUnit_s* unit, uiXuiListItem_s* item, uint32_t index);
void uiXuiIngameCompetitionLeaderboardRegisterClasses();
void CompetitionLeaderboard_meSelectionChangeCallback(uiXuiHandle list, uint32_t a, void* data, const ml::mlVec2* position, double x, double y, double z);
uint32_t JudgeSelection__ScrollyListFinished(uiXuiScrollyList_s* list, uint32_t judge, uiJudgeSelectionPlayer_s* player);
uint32_t JudgeSelection_meLiveMessageHandler(live::liveSessionUser_s* peer, const uint8_t* data, uint32_t offset, const live::liveNetworkAddress_s* address, void* context);
int32_t JudgeSelectionGetFinalJudge(const uiJudgeSelection_s* self, uint32_t player);
uiXuiScrollyList_s* JudgeSelectionGetList(uiJudgeSelection_s* self, uint32_t player);
void JudgeTalk__SetText(uiJudgeTalk_s* self, uint32_t tag, uint32_t kind);
uint32_t CompetitionLeaderboard__OnInit(uiCompetitionLeaderboard_s* self, const uiCompetitionLeaderboardInit_s* init);
void CompetitionLeaderboard__GameMessageHandler(uiCompetitionLeaderboard_s* self, obj::objMsg_s* msg);

// ui_xui_ingame_competition_options.cpp
const char16_t* ButtonMenu__MeGetButtonText(uiButtonMenu_s* self);
uint32_t XuiElementIsShown_825E8740(uiXuiHandle element);
void XuiMessageGetShowstate_825E8780(uiXuiMessage_s* msg, uint32_t* data);
void XuiMessageGetEnablestate_825E87B8(uiXuiMessage_s* msg, uint32_t* data);
int32_t CameraReticule__CreateInstance(uiXuiHandle object, void** out);
int32_t CompetitionOptions__CreateInstance(uiXuiHandle object, void** out);
int32_t CompetitionOptions__DispatchMessageMap(uiCompetitionOptions_s* self, uiXuiMessage_s* msg);
uint32_t CompetitionOptions__OnInit(uiCompetitionOptions_s* self, const uiCompetitionOptionsInit_s* init);
void CompetitionOptions__OnOpenShow(uiCompetitionOptions_s* self);
void CompetitionOptions__OnClosing(uiCompetitionOptions_s* self);
void CompetitionOptions__GameMessageHandler(uiCompetitionOptions_s* self, obj::objMsg_s* msg);
uint32_t CompetitionOptions__MeSelect(uiCompetitionOptions_s* self);
void CompetitionOptions__OnObjectRemoved(uiCompetitionOptions_s* self);
uiXuiHandle CompetitionOptions__OnControlNavigate(uiCompetitionOptions_s* self, uiXuiHandle from, uiXuiHandle to);
uint32_t CompetitionOptions__MeOnFocusChanged(uiCompetitionOptions_s* self, uiXuiHandle gaining, const uiXuiHandle* losing, uint32_t* handled);
int32_t CompetitionOptions___MeSetLiveEnabled(uiCompetitionOptions_s* self, const uiXuiHandle* control, uint32_t play, uint32_t selected);
uint32_t XuiControlIsEnabled_825FD080(uiXuiHandle control);
void XuiMessageGetEnablestate_825FD0C0(uiXuiMessage_s* msg, uint32_t* data);
void XuiApi__XuiMessageInit2002(uiXuiMessage_s* msg);
int32_t CompetitionSearchQuick__CreateInstance(uiXuiHandle object, void** out);
uint32_t CompetitionSearchQuick__OnInit(uiCompetitionSearchQuick_s* self, const uiCompetitionSearchQuickInit_s* init);
void CompetitionSearchQuick__OnClosing(uiCompetitionSearchQuick_s* self);
void CompetitionSearchQuick__OnTick(uiCompetitionSearchQuick_s* self);
void CompetitionSearchQuick__GameMessageHandler(uiCompetitionSearchQuick_s* self, obj::objMsg_s* msg);
void CompetitionSearchQuick___MeSetStatus(uiCompetitionSearchQuick_s* self, uint32_t status);
void Pip__CloseForOwner(const void* owner);
uint32_t XuiControlIsEnabled_8262EAD0(uiXuiHandle control);
void CompetitionOptions__OnDestroy(uiCompetitionOptions_s* self);
void ShowJudgeQueue__OnDestroy(void* self);

}  // namespace detip::native::ui
