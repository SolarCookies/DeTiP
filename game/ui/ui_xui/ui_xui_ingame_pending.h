#pragma once

// ui_xui_ingame, native: what ui_xui_ingame.cpp calls that has no native version yet, or whose native version sits in a
// header that can not be included beside the others (the other ui groups' scene headers bring stand ins of each
// other's classes). Declared only, with the guest symbol each stands for.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_pending.h"
#include "render/render_types.h"

namespace detip::native::support {

struct supportPinataLabelRect_s;
struct visionWorkspace_s;

// The vision global is native (game/vision/vision.h).

// visionCamDrawFeed(width, height) (sub_826508C0): the vision camera's feed drawn at the size given.
void visionCamDrawFeed(int32_t width, int32_t height);

}  // namespace detip::native::support

namespace detip::native::render {

// The renderer (docs/native_renderer.md 3.3): a texture released (the guest's D3DResource_Release). (As in
// garden_pending.h.)
void Release(TextureId texture);

// The render target cleared in the rectangles given (the guest's D3DDevice_Clear(device, count, rects, flags, colour,
// depth, stencil)), and whether the front buffer uses a floating point depth buffer (the word at 0x83A56184, read inline).
void ClearRects(uint32_t count, const support::supportPinataLabelRect_s* rects, uint32_t flags, uint32_t colour, float depth, uint32_t stencil);
int32_t UsesFloatDepthBuffer();

}  // namespace detip::native::render

namespace detip::native::ui {

// The offscreen drawing: uiOffscreenBegin(rect) (sub_82204E50) and uiOffscreenResolve(header) (sub_82205068). (As in
// support_pinata_label_pending.h.)
void uiOffscreenBegin(const support::supportPinataLabelRect_s* rect);
void uiOffscreenResolve(render::TextureRef header);

// XuiHandleManager_c::GetObj(manager, id) (sub_82297CC8): the handle of a scene's id. (As in
// ui_xui_ingame_avatar_xui_pending.h.)
struct uiXuiHandleManager_s;
uint32_t uiXuiHandleManagerGetObj(uiXuiHandleManager_s* manager, uint32_t handle);

// The other in game groups' classes and registrations, native in their own files (named beside each), with the
// signatures they are defined with.
int32_t IngameAlertsBar__CreateInstance(uiXuiHandle object, void** out);         // ui_xui_ingame_alertsbar.cpp
int32_t AvatarFinder__CreateInstance(uiXuiHandle object, void** out);            // ..._competition_judgeselection.cpp
int32_t JudgeSelection__CreateInstance(uiXuiHandle object, void** out);          // ..._competition_judgeselection.cpp
int32_t JudgeTalk__CreateInstance(uiXuiHandle object, void** out);               // ..._competition_leaderboard.cpp
int32_t CameraReticule__CreateInstance(uiXuiHandle object, void** out);          // ..._competition_options.cpp
int32_t CompetitionBorder__CreateInstance(uiXuiHandle object, void** out);       // ..._competition_border.cpp
int32_t CompetitionOptions__CreateInstance(uiXuiHandle object, void** out);      // ..._competition_options.cpp
int32_t CompetitionSearchQuick__CreateInstance(uiXuiHandle object, void** out);  // ..._competition_options.cpp
int32_t GuideText__CreateInstance(uiXuiHandle object, void** out);               // ui_xui_ingame_experiencebar.cpp
int32_t HarvestMenu__CreateInstance(uiXuiHandle object, void** out);             // ui_xui_ingame_experiencebar.cpp
int32_t SplashScreen__CreateInstance(uiXuiHandle object, void** out);            // ui_xui_ingame_speechbubble.cpp
void uiXuiIngameAlertRegisterClasses();                  // ui_xui_ingame_alert.cpp
void uiXuiIngameAlertSubjectLineRegisterClasses();       // ui_xui_ingame_alert/ui_xui_ingame_alert_subjectline.cpp
void uiXuiIngameAvatarDisplayRegisterClasses();          // ui_xui_ingame_avatar/ui_xui_ingame_avatar_display.cpp
void uiXuiIngameAvatarInfoRegisterClasses();             // ui_xui_ingame_avatar/ui_xui_ingame_avatar_info.cpp
void uiXuiIngameAvatarInfoDisplayUnRegisterClasses();    // ..._avatar_info/ui_xui_ingame_avatar_info_display.cpp
void uiXuiIngameCompetitionHudRegisterClasses();         // ..._competition_hud.cpp
void uiXuiIngameCompetitionLeaderboardRegisterClasses(); // ..._competition_leaderboard.cpp
void uiXuiIngameCompetitionLobbyRegisterClasses();       // ..._competition_lobby.cpp
void uiXuiIngameExperienceBarRegisterClasses();          // ui_xui_ingame_experiencebar.cpp
void uiXuiIngameHistoryAnimalRegisterClasses();          // ui_xui_ingame_history/ui_xui_ingame_history_animal.cpp
void uiXuiIngamePartyMapRegisterClasses();               // ui_xui_ingame_partymap.cpp
void uiXuiIngameSpeechBubbleRegisterClasses();           // ui_xui_ingame_speechbubble.cpp
void uiXuiIngameJournalRegisterClasses();                // ui_xui_ingame_journal.cpp
void uiXuiIngameJournalUnRegisterClasses();              // ui_xui_ingame_journal.cpp

}  // namespace detip::native::ui
