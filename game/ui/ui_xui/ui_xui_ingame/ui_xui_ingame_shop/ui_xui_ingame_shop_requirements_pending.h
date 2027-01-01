#pragma once

// ui_xui_ingame_shop_requirements, native: what the requirements screen calls that has no native version yet, or whose
// native version sits in a header that can not be included beside these (copied word for word, as noted).

#include <cstdint>

#include "core/native_ptr.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_shop/ui_xui_ingame_shop_requirements_types.h"
#include "game/ui/ui_xui/ui_xui_pending.h"
#include "ml/ml_types.h"

namespace detip::native::requirements {

struct reqAnimal_Structure_s;

}  // namespace detip::native::requirements

namespace detip::native::ui {

struct uiXuiHyperListUnit_s;

// JournalCursor (ui_xui_ingame_journal.h): a new one and its delete, its constructor (sub_8260B998), Tick (sub_8260BB18)
// and SetWanted (sub_8260BD18), and its lit word (+16) and wanted opacity (+64), written inline. (As in
// ui_xui_ingame_competition_pending.h.)
JournalCursor_s* JournalCursor_New();
void JournalCursor_Delete(JournalCursor_s* self);
JournalCursor_s* JournalCursor__JournalCursor(JournalCursor_s* self, uiXuiHandle control, void* data);
void JournalCursor__Tick(JournalCursor_s* self, float seconds);
void JournalCursor__SetWanted(JournalCursor_s* self, uint32_t target, uint32_t shown, const ml::mlVec2* position, double width, double height, double rotation, double scale, uint32_t lit, uint32_t now, uint32_t inParent);
void JournalCursorSetLitAndOpacity(JournalCursor_s* self, uint32_t lit, float opacity);

// XuiClassPinataReqsList_c::GetObjectFromHandle(handle) (sub_825DAAE8): native in
// ui_xui_ingame_avatar_info_tab_contents.cpp. (As in ui_xui_ingame_avatar_info.h.)
uiXuiReqsList_s* XuiClassPinataReqsList_c__GetObjectFromHandle(uiXuiHandle handle);

}  // namespace detip::native::ui
