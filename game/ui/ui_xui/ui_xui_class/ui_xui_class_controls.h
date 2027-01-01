#pragma once

// ui_xui_class_controls, native: the game's own XUI controls (stage 1 game/ui/ui_xui/ui_xui_class/
// ui_xui_class_button.cpp, ui_xui_class_dynamictexture.cpp and ui_xui_class_speechbubble.cpp) and the XDK message
// helpers the link placed beside them: the functions other modules call, by the file each is defined in. The structs are
// in ui_xui_class_controls_types.h.
//
// Each class's vtable is an arena object built on first use (the <Class>GetFuncs functions, native only): the class
// registration (ui_xui_class.cpp) makes an instance and sets its vtable to the class's table, as the guest's
// CreateInstance functions do. XuiClass_Button_c___MeEnsureXuiClass_Button_c and XuiClass_Button_cClass are declared
// in ui_xui.h.

#include <cstdint>

#include "game/ui/ui_xui/ui_xui_class/ui_xui_class_controls_types.h"

namespace detip::native::serialise {

struct serialiseStream_s;

}  // namespace detip::native::serialise

namespace detip::native::ui {

// ui_xui_class_button.cpp: XuiClass_Button_c.
const uiXuiElementFuncs_s* XuiClass_Button_cGetFuncs();
int32_t XuiClass_Button_c___MeOnGhouliesTick(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled);
int32_t XuiClass_Button_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClass_Button_c__vector_deleting_dtor(void* self, uint32_t flags);
void XuiClass_Button_c__dtor(uiXuiButton_s* self);
void XuiClass_Button_c__SetPressKey(uiXuiButton_s* button, uint32_t key);
int32_t XuiClass_Button_c__MeOnInit(uiXuiButton_s* self, const uiXuiInit_s* init, uint32_t* handled);
// The image path property's getter and setter (the button's property table, XuiClass_Button_c___GetPropDef, points its
// three ImagePath entries at them): the property id (0 to 2), the element and the value.
int32_t XuiClass_Button_c__GetImagePath(uint32_t id, uiXuiHandle object, uiXuiPropValue_s* value);
int32_t XuiClass_Button_c___MeSetImagePath(uint32_t id, uiXuiHandle object, const uiXuiPropValue_s* value);
uint32_t XuiClass_Button_c___MeDoPress(uiXuiButton_s* self, uint32_t key, uint32_t user, uint32_t refused);
void XuiClass_Button_c___MePlayPressEffect(uiXuiButton_s* self);
int32_t XuiClass_Button_c___MeOnGhouliesKeyDown(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled);
int32_t XuiClass_Button_c___MeOnGhouliesKeyUp(uiXuiButton_s* self, uiXuiGameMessage_s* msg, uint32_t* handled);
void XuiClass_Button_c___MeDoHeldReleaseStuff(uiXuiButton_s* self, uiXuiButtonState_s* state, uint32_t index, uint32_t force);
void XuiClass_Button_c__Flash(uiXuiButton_s* self, uint32_t show);
int32_t XuiClass_Button_c___MeMapKeyCodeToStateIndex(uint32_t code);
uint32_t XuiClass_Button_c___MeMapStateIndexToKeyCode(uint32_t index);
uint32_t XuiClass_Button_c___MeFindKeyframes(uiXuiButton_s* self);
uint32_t XuiClass_Button_c___MePlayKeyframedAnim(uiXuiButton_s* self, uint32_t from, uint32_t to, uint32_t loop);
void XuiClass_Button_c___MeTickPressEffect(uiXuiButton_s* self);
void XuiClass_Button_c__Press(uiXuiButton_s* self, uint32_t user);
int32_t XuiClass_Button_c___MeGetParentScene(const uiXuiHandle* handle, const char16_t** id);
// Native only: the fields the scrolly list sets on its arrows, written inline by the original: the user the button
// answers (+600), whether that user is set (+604) and whether a press becomes a hold (+528).
void uiXuiButtonSetUser(uiXuiButton_s* button, uint32_t user);
void uiXuiButtonSetUsesUser(uiXuiButton_s* button, uint32_t usesUser);
void uiXuiButtonSetRepeats(uiXuiButton_s* button, uint32_t repeats);

// ui_xui_class_dynamictexture.cpp: XuiClass_DynamicTexture_c and the XDK message helpers the link placed there.
const uiXuiElementFuncs_s* XuiClass_DynamicTexture_cGetFuncs();
int32_t XuiClass_DynamicTexture_c__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClass_DynamicTexture_c__vector_deleting_dtor(void* self, uint32_t flags);
void XuiClass_DynamicTexture_c__dtor(uiXuiDynamicTexture_s* self);
int32_t XuiControlSetImageBrush(uiXuiHandle object, uiXuiHandle brush);
void XuiMessageSetSourceImage(uiXuiMessage_s* msg, uiXuiSourceImage_s* data, int32_t item, int32_t index, uint32_t isItemData, const char16_t* path, uiXuiHandle brush);
uiXuiMessage_s* XuiMessageExtra8(uiXuiMessage_s* msg, void* data);
uiXuiMessage_s* XuiMessageExtra4(uiXuiMessage_s* msg, void* data);
uint32_t meSessionUsersReady();
// The copy of XuiMessageSetShowstate at 0x825FC180 (the one at 0x825C4058 is ui_xui_ingame_competition_lobby.cpp's).
void* XuiMessageSetShowstate_825FC180(uiXuiMessage_s* msg, uint32_t* data, uint32_t show);
void* XuiMessageExtra(uiXuiMessage_s* msg, void* data, uint32_t size);

// ui_xui_class_speechbubble.cpp: XuiClass_SpeechBubble and the XDK html control helpers the link placed there.
const uiXuiElementFuncs_s* XuiClass_SpeechBubbleGetFuncs();
// The html control's vtable (vtbl_CXuiHtmlControlImpl 0x82127EF8), the speech bubble's base: the object procedure and
// a message map that handles nothing. Native only.
const uiXuiImplFuncs_s* CXuiHtmlControlImplGetFuncs();
void XuiClass_SpeechBubble__OnTick(uiXuiSpeechBubble_s* self, float step);
int32_t XuiClass_SpeechBubble__DispatchMessageMap(void* self, uiXuiMessage_s* msg);
void* XuiClass_SpeechBubble__scalar_deleting_dtor(void* self, uint32_t flags);
uint32_t XuiClass_SpeechBubble___MeShownAllText(uiXuiSpeechBubble_s* self);
void XuiClass_SpeechBubble__SetSpeechText(uiXuiSpeechBubble_s* self, const char16_t* text);
int32_t XuiHtmlGetContentDims(uiXuiHandle object, uiXuiContentDims_s* dims);
void* XuiMessageGetContentDims(uiXuiMessage_s* msg, uiXuiContentDims_s* data);
int32_t uiSetText(uiXuiHandle object, const char16_t* text);
int32_t XuiHtmlSetVScrollPos(uiXuiHandle object, int32_t position);
void* XuiMessageVScroll(uiXuiMessage_s* msg, int32_t* data, int32_t position);
int32_t XuiHtmlControlSetSmoothScroll(uiXuiHandle object, float speed, float unused, float end);
void XuiMessageSetSmoothScroll(uiXuiMessage_s* msg, uiXuiSmoothScroll_s* data, uint32_t orientation, uint32_t enable, float speed, float start, float end);
int32_t XuiHtmlControlSetSmoothScroll2(uiXuiHandle object);
void XuiMessageSetSmoothScroll2(uiXuiMessage_s* msg, uiXuiSmoothScroll_s* data);
void XuiClass_SpeechBubble__OnInit(uiXuiSpeechBubble_s* self, const uiXuiSpeechBubbleInit_s* init, const uiXuiSpeechBubbleParams_s* params);
int32_t uiXuiClassSpeechBubbleParams_Serialise(serialise::serialiseStream_s* stream, uiXuiSpeechBubbleParams_s* params);

}  // namespace detip::native::ui
