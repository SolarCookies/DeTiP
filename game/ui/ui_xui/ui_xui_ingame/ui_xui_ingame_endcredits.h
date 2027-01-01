#pragma once

// ui_xui_ingame_endcredits, native: the end credits scene's functions (stage 1 ui_xui_ingame_endcredits.cpp), each
// marked with its guest symbol where it is defined. EndCredits__MeInitMessage2035 and EndCredits__MeAttachMessageData
// are also declared, with these signatures, in ui_xui_ingame_experiencebar_pending.h, whose message they build.

#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_endcredits_types.h"

namespace detip::native::ui {

int32_t EndCredits__CreateInstance(uiXuiHandle object, void** out);
uint32_t EndCredits__OnInit(uiEndCredits_s* self, const uiEndCreditsInit_s* initData);
void EndCredits__OnDestroy(uiEndCredits_s* self);
void EndCredits__OnTick(uiEndCredits_s* self, float seconds);
void EndCredits__GameMessageHandler(uiEndCredits_s* self, obj::objMsg_s* msg);
void EndCredits___MeUpdatePosition(uiEndCredits_s* self);
void EndCredits__MeInitMessage2035(uiXuiMessage_s* msg);
void EndCredits__MeAttachMessageData(uiXuiMessage_s* msg, void* data);
void EndCredits___MeSetScreenBlurred(uiEndCredits_s* self, uint32_t blurred);

}  // namespace detip::native::ui
