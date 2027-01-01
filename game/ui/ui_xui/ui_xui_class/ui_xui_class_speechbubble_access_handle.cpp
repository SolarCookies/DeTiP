// ui_xui_class_speechbubble_access_handle, native: XuiClass_SpeechBubble::GetObjectFromHandle under the type the speech
// bubble scene gives it, which ui_xui_class_speechbubble_access.cpp can not hold beside the function's own.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::ui {

struct XuiClass_SpeechBubble_s;

// The function's own answer, untyped (ui_xui_class_speechbubble_access.cpp).
void* SpeechBubbleObjectFromHandle(uiXuiHandle handle);

XuiClass_SpeechBubble_s* XuiClass_SpeechBubble__GetControlFromHandle(uiXuiHandle handle) {
  return static_cast<XuiClass_SpeechBubble_s*>(SpeechBubbleObjectFromHandle(handle));
}

}  // namespace detip::native::ui
