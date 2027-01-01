#pragma once

// serialise, native: what the native serialise code calls that has no native version yet. Declared only, with the guest
// symbol each stands for; they get their definitions when their modules go native. Declarations other pending headers
// already have are repeated here word for word.

#include <cstdint>

#include "game/asset/asset.h"
#include "game/audio/audio.h"
#include "game/ui/ui_game_state_types.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::obj {

struct objInst_s;
struct objParams_s;

// objFactoryDeleteInst(objInst) (sub_8224F3D0, native in game/obj): the instance destroyed and freed. Repeated from
// obj.h so this module does not pull in the object system's headers.
void objFactoryDeleteInst(objInst_s* objInst);

// objFactoryLoadFromStream(stream, objInstPtr, scene, name, objParameters) (sub_8224EFF8): an instance made and read
// from the stream's next object structure, stored in *objInstPtr (null when there is none).
void objFactoryLoadFromStream(serialise::serialiseStream_s* stream, objInst_s** objInstPtr, void* scene, const char* name, const objParams_s* objParameters);

// objFactorySerialiseWrite(stream, objInst, name) (sub_8224F420): the instance written as its class chain's
// structures.
void objFactorySerialiseWrite(serialise::serialiseStream_s* stream, objInst_s* objInst, const char* name);

}  // namespace detip::native::obj

namespace detip::native::pad {

// The pad hardware's rumble pause flag (Me_116.pause, the word at 0x82C4E638): set when a save or load starts from
// idle, cleared when it ends. Written inline. (As in app_pending.h.)
uint32_t& padHardwareRumblePause();

}  // namespace detip::native::pad

namespace detip::native::ui {

// The bad profile state beside the ui game's hold count (the word at 0x83DC25E4), cleared before the loading border
// opens. Written inline. (As in scene_main_pending.h.)
uint32_t* uiGameGetBadProfile();

uiPauseMenuFlags_s* uiGameGetPauseMenuFlags();

// The ui system instance's XUI system (MeUiSystemInst +0x28, the word at 0x83DBD4E8). (As in ui_system.h.)
struct uiXuiSystem_s;
uiXuiSystem_s* uiSystemInstGetXuiSystem();

// XuiSystem_c::GetInstance (sub_82297D28) on an XUI system's handle manager (its +0x54): the element a handle stands
// for, null when the XUI system does not know it. (Native in ui_xui_access.cpp.)
void* uiXuiSystemGetInstance(uiXuiSystem_s* system, uint32_t handle);

}  // namespace detip::native::ui
