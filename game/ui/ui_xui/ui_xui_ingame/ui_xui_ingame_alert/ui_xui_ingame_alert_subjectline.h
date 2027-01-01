#pragma once

// ui_xui_ingame_alert_subjectline, native: the new resident alert's view callback, which the link placed in the subject
// line's file. The subject line's own functions (IngameAlertSubjectLine, scene 128) are declared with the alerts' in
// ui_xui_ingame_alert.h, which the alerts bar calls them through, and its structures are in ui_xui_ingame_alert_types.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_alert.h"

namespace detip::native::ui {

void IngameAlertNewResident___MeViewAnimalCallback(IngameAlert_s* alert, uint32_t result, uint32_t cancelled);

}  // namespace detip::native::ui
