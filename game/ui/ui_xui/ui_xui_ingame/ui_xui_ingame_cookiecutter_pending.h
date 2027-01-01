#pragma once

// ui_xui_ingame_cookiecutter, native: what the cookie cutter and show judge scenes call that has no native version yet,
// or that is native in a header that can not be included here. Declared only, with the guest symbol each stands for.

#include <cstdint>

namespace detip::native::app {
struct appScene_s;
}  // namespace detip::native::app

namespace detip::native::libcmt {

// wcscoll(a, b) (sub_82AE0770): the guest CRT's. (As in ui_xui_class_pinata_lists_pending.h.)
int32_t wcscoll(const char16_t* a, const char16_t* b);

}  // namespace detip::native::libcmt

namespace detip::native::ui {

struct uiCompetitionLobby_s;  // the competition lobby (ui_xui_ingame_competition_lobby_types.h)
struct uiXuiScene_s;

// Cheque::ClearFocusHold(this) (sub_825E8868, stage 1 ui_xui_ingame_cheque.cpp): the scene kept from the focus (its +340
// cleared). Returns 1. The size bar's (and the camera reticule's) OnInit; the cheque's conversion defines it.
uint32_t Cheque__ClearFocusHold(uiXuiScene_s* self);

// ShowJudgeQueue::OnDestroy(this) (sub_825FD8E8): native in ui_xui_ingame_competition_options.cpp, declared in
// ui_xui_ingame_competition.h.
void ShowJudgeQueue__OnDestroy(void* self);

// CompetitionLobby::GetJudgeNameText(lobby, judge) (sub_825FB830): native in ui_xui_ingame_competition_lobby.cpp,
// declared in ui_xui_ingame_competition_lobby.h.
const char16_t* CompetitionLobby__GetJudgeNameText(uiCompetitionLobby_s* self, uint32_t judge);

// The ui system's scene (MeUiSystemInst +0x38, 0x83DBD4F8), the owner the judges' camera shakes go to. (As in
// app_scene_pending.h.)
app::appScene_s* uiSystemInstGetScene();

}  // namespace detip::native::ui

namespace detip::native::support {

// The competition workspace's lobby (g_supportPinataCompetitionWorkspace +44, null for none). Read inline. (As in
// ui_xui_ingame_competition_pending.h.)
ui::uiCompetitionLobby_s* supportPinataCompetitionGetLobby();

}  // namespace detip::native::support
