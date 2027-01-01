#pragma once

// ui_game's alert, avatar and helper files, native: what they call that has no native version yet, beyond what
// ui_game_pending.h already declares for the whole module. Declared only, each with the guest symbol it stands for, or
// read through accessors with the offset the original uses.

#include <cstdint>

#include "game/support/support_core_types.h"
#include "game/ui/ui_game_pending.h"

namespace detip::native::ui {

struct uiLocTextArgList_s;
struct uiXuiPip_s;  // the pip scene (Pip, stage 1 ui_xui_ingame_pip.cpp)

// uiXuiIngameAlertAwardGetAwardText(reqsAid, args, group, key) (sub_825CE5D0) and uiXuiIngameAlertMailFormArgList(args,
// sent, sender, text) (sub_825D1240): native in ui_xui_ingame_alert_award.cpp and ui_xui_ingame_alert_mail.cpp, whose
// headers cannot be included beside ui_xui_system.h (ui_xui_ingame_alert_classes_pending.h defines the saved alert
// kinds again); their signatures are copied here.
uint32_t uiXuiIngameAlertAwardGetAwardText(const char* reqsAid, uiLocTextArgList_s* args, const char** group, const char** key);
void uiXuiIngameAlertMailFormArgList(uiLocTextArgList_s* args, const platform::SystemTime_s* sent, const char16_t* sender, const char16_t* text);

// Whether a pip was viewed (its +552). Read inline.
uint32_t uiXuiPipGetViewed(const uiXuiPip_s* pip);

}  // namespace detip::native::ui
