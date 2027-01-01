// ui_xui_class_speechbubble_access, native: the speech bubble control under the name the speech bubble and experience bar
// scenes declare it by (XuiClass_SpeechBubble_s and its init block, the same layouts as uiXuiSpeechBubble_s and
// uiXuiSpeechBubbleInit_s), and as the party map's untyped calls.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls.h"
#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_pip.h"

namespace detip::native::ui {

struct XuiClass_SpeechBubble_s;
struct XuiClass_SpeechBubbleInit_s;

namespace {

uiXuiSpeechBubble_s* Bubble(XuiClass_SpeechBubble_s* self) {
  return reinterpret_cast<uiXuiSpeechBubble_s*>(self);
}

}  // namespace

uint32_t XuiClass_SpeechBubble__OnInit(XuiClass_SpeechBubble_s* self, const XuiClass_SpeechBubbleInit_s* init, const void* params) {
  XuiClass_SpeechBubble__OnInit(Bubble(self), reinterpret_cast<const uiXuiSpeechBubbleInit_s*>(init), static_cast<const uiXuiSpeechBubbleParams_s*>(params));
  return 1;
}

uint32_t XuiClass_SpeechBubble__OnTick(XuiClass_SpeechBubble_s* self, float seconds) {
  XuiClass_SpeechBubble__OnTick(Bubble(self), seconds);
  return 1;
}

void XuiClass_SpeechBubble__OnInit(void* self, const void* init, const void* params) {
  XuiClass_SpeechBubble__OnInit(static_cast<uiXuiSpeechBubble_s*>(self), static_cast<const uiXuiSpeechBubbleInit_s*>(init), static_cast<const uiXuiSpeechBubbleParams_s*>(params));
}

void XuiClass_SpeechBubble__OnTick(void* self, float seconds) {
  XuiClass_SpeechBubble__OnTick(static_cast<uiXuiSpeechBubble_s*>(self), seconds);
}

// Its state (+4132), its text's scroll (+4188) and the result its callback is told (+4224).
int32_t* XuiClass_SpeechBubbleGetState(XuiClass_SpeechBubble_s* self) {
  return reinterpret_cast<int32_t*>(&Bubble(self)->state);
}

float* XuiClass_SpeechBubbleGetScrollPos(XuiClass_SpeechBubble_s* self) {
  return &Bubble(self)->endShowTimer;
}

uint32_t* XuiClass_SpeechBubbleGetResult(XuiClass_SpeechBubble_s* self) {
  return &Bubble(self)->callbackState;
}

// XuiClass_SpeechBubble::GetObjectFromHandle(handle), untyped, for ui_xui_class_speechbubble_access_handle.cpp.
void* SpeechBubbleObjectFromHandle(uiXuiHandle handle) {
  return XuiClass_SpeechBubble__GetObjectFromHandle(handle);
}

}  // namespace detip::native::ui
