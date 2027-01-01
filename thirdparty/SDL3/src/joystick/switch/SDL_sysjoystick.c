/*
  Simple DirectMedia Layer
  Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.
*/
#include "SDL_internal.h"

#ifdef SDL_JOYSTICK_SWITCH

// DeTiP local change (local_changes.patch): SDL on Switch homebrew, through libnx.
//
// Up to eight players. The console's own controls (handheld mode) are the first player's, as the system treats them. A pad is
// added when a controller takes its place and removed when it leaves. A, B, X and Y are the buttons so labelled, not the ones
// in an Xbox pad's places, so what the screen names is what is pressed.

#include <switch.h>

#include "../SDL_sysjoystick.h"
#include "../SDL_joystick_c.h"

#define SWITCH_PLAYERS 8

// The buttons in SDL's order here (the mapping below names them by this index).
static const u64 switch_buttons[] = {
    HidNpadButton_A, HidNpadButton_B, HidNpadButton_X, HidNpadButton_Y,
    HidNpadButton_StickL, HidNpadButton_StickR, HidNpadButton_L, HidNpadButton_R,
    HidNpadButton_ZL, HidNpadButton_ZR, HidNpadButton_Plus, HidNpadButton_Minus,
    HidNpadButton_Left, HidNpadButton_Up, HidNpadButton_Right, HidNpadButton_Down
};

typedef struct
{
    PadState pad;
    bool connected;
    SDL_JoystickID instance;
} SWITCH_Player;

static SWITCH_Player switch_players[SWITCH_PLAYERS];

// The player behind the device_index of the connected ones, or -1.
static int SWITCH_PlayerOf(int device_index)
{
    int i;
    for (i = 0; i < SWITCH_PLAYERS; ++i) {
        if (switch_players[i].connected && device_index-- == 0) {
            return i;
        }
    }
    return -1;
}

static void SWITCH_JoystickDetect(void)
{
    int i;
    for (i = 0; i < SWITCH_PLAYERS; ++i) {
        SWITCH_Player *player = &switch_players[i];
        bool connected;
        padUpdate(&player->pad);
        connected = padIsConnected(&player->pad);
        if (connected == player->connected) {
            continue;
        }
        player->connected = connected;
        if (connected) {
            player->instance = SDL_GetNextObjectID();
            SDL_PrivateJoystickAdded(player->instance);
        } else {
            SDL_PrivateJoystickRemoved(player->instance);
        }
    }
}

static bool SWITCH_JoystickInit(void)
{
    int i;
    padConfigureInput(SWITCH_PLAYERS, HidNpadStyleSet_NpadStandard);
    for (i = 0; i < SWITCH_PLAYERS; ++i) {
        SDL_zero(switch_players[i]);
        padInitializeWithMask(&switch_players[i].pad, BITL(HidNpadIdType_No1 + i) | (i == 0 ? BITL(HidNpadIdType_Handheld) : 0));
    }
    SWITCH_JoystickDetect();
    return true;
}

static int SWITCH_JoystickGetCount(void)
{
    int i, count = 0;
    for (i = 0; i < SWITCH_PLAYERS; ++i) {
        count += switch_players[i].connected ? 1 : 0;
    }
    return count;
}

static const char *SWITCH_JoystickGetDeviceName(int device_index)
{
    return "Switch Controller";
}

static SDL_GUID SWITCH_JoystickGetDeviceGUID(int device_index)
{
    return SDL_CreateJoystickGUIDForName("Switch Controller");
}

static SDL_JoystickID SWITCH_JoystickGetDeviceInstanceID(int device_index)
{
    const int player = SWITCH_PlayerOf(device_index);
    return player < 0 ? 0 : switch_players[player].instance;
}

static bool SWITCH_JoystickOpen(SDL_Joystick *joystick, int device_index)
{
    const int player = SWITCH_PlayerOf(device_index);
    if (player < 0) {
        return SDL_SetError("No such controller");
    }
    joystick->hwdata = (struct joystick_hwdata *)&switch_players[player];
    joystick->nbuttons = SDL_arraysize(switch_buttons);
    joystick->naxes = 4;
    joystick->nhats = 0;
    SDL_SetBooleanProperty(SDL_GetJoystickProperties(joystick), SDL_PROP_JOYSTICK_CAP_RUMBLE_BOOLEAN, true);
    return true;
}

static Sint16 SWITCH_Axis(s32 value)
{
    return (Sint16)SDL_clamp(value, SDL_JOYSTICK_AXIS_MIN, SDL_JOYSTICK_AXIS_MAX);
}

static void SWITCH_JoystickUpdate(SDL_Joystick *joystick)
{
    const Uint64 now = SDL_GetTicksNS();
    SWITCH_Player *player = (SWITCH_Player *)joystick->hwdata;
    u64 held;
    int i;
    if (!player) {
        return;
    }
    padUpdate(&player->pad);
    held = padGetButtons(&player->pad);
    for (i = 0; i < SDL_arraysize(switch_buttons); ++i) {
        SDL_SendJoystickButton(now, joystick, (Uint8)i, (held & switch_buttons[i]) != 0);
    }
    for (i = 0; i < 2; ++i) {
        const HidAnalogStickState stick = padGetStickPos(&player->pad, i);
        SDL_SendJoystickAxis(now, joystick, (Uint8)(i * 2), SWITCH_Axis(stick.x));
        SDL_SendJoystickAxis(now, joystick, (Uint8)(i * 2 + 1), SWITCH_Axis(-stick.y));
    }
}

static void SWITCH_JoystickClose(SDL_Joystick *joystick)
{
    joystick->hwdata = NULL;
}

static void SWITCH_JoystickQuit(void)
{
    SDL_zeroa(switch_players);
}

static bool SWITCH_JoystickRumble(SDL_Joystick *joystick, Uint16 low_frequency_rumble, Uint16 high_frequency_rumble)
{
    const SWITCH_Player *player = (const SWITCH_Player *)joystick->hwdata;
    HidVibrationDeviceHandle handles[2];
    HidVibrationValue values[2];
    HidNpadIdType id;
    HidNpadStyleTag style;
    u32 styles;
    int i;
    if (!player) {
        return SDL_SetError("The controller is gone");
    }
    id = padIsHandheld(&player->pad) ? HidNpadIdType_Handheld : (HidNpadIdType)(HidNpadIdType_No1 + (player - switch_players));
    styles = padGetStyleSet(&player->pad);
    if (styles & HidNpadStyleTag_NpadHandheld) {
        style = HidNpadStyleTag_NpadHandheld;
    } else if (styles & HidNpadStyleTag_NpadFullKey) {
        style = HidNpadStyleTag_NpadFullKey;
    } else if (styles & HidNpadStyleTag_NpadJoyDual) {
        style = HidNpadStyleTag_NpadJoyDual;
    } else {
        return SDL_Unsupported();
    }
    if (R_FAILED(hidInitializeVibrationDevices(handles, 2, id, style))) {
        return SDL_SetError("The controller does not rumble");
    }
    for (i = 0; i < 2; ++i) {
        values[i].amp_low = low_frequency_rumble / 65535.0f;
        values[i].freq_low = 160.0f;
        values[i].amp_high = high_frequency_rumble / 65535.0f;
        values[i].freq_high = 320.0f;
    }
    if (R_FAILED(hidSendVibrationValues(handles, values, 2))) {
        return SDL_SetError("The rumble could not be sent");
    }
    return true;
}

static int SWITCH_JoystickGetDevicePlayerIndex(int device_index)
{
    return SWITCH_PlayerOf(device_index);
}

static bool SWITCH_JoystickGetGamepadMapping(int device_index, SDL_GamepadMapping *out)
{
    SDL_zerop(out);
#define SWITCH_BUTTON(field, index) out->field.kind = EMappingKind_Button, out->field.target = (index)
#define SWITCH_AXIS(field, index)   out->field.kind = EMappingKind_Axis, out->field.target = (index)
    SWITCH_BUTTON(a, 0);
    SWITCH_BUTTON(b, 1);
    SWITCH_BUTTON(x, 2);
    SWITCH_BUTTON(y, 3);
    SWITCH_BUTTON(leftstick, 4);
    SWITCH_BUTTON(rightstick, 5);
    SWITCH_BUTTON(leftshoulder, 6);
    SWITCH_BUTTON(rightshoulder, 7);
    SWITCH_BUTTON(lefttrigger, 8);
    SWITCH_BUTTON(righttrigger, 9);
    SWITCH_BUTTON(start, 10);
    SWITCH_BUTTON(back, 11);
    SWITCH_BUTTON(dpleft, 12);
    SWITCH_BUTTON(dpup, 13);
    SWITCH_BUTTON(dpright, 14);
    SWITCH_BUTTON(dpdown, 15);
    SWITCH_AXIS(leftx, 0);
    SWITCH_AXIS(lefty, 1);
    SWITCH_AXIS(rightx, 2);
    SWITCH_AXIS(righty, 3);
#undef SWITCH_BUTTON
#undef SWITCH_AXIS
    return true;
}

static bool SWITCH_JoystickIsDevicePresent(Uint16 vendor_id, Uint16 product_id, Uint16 version, const char *name)
{
    return false; // no other driver runs here
}

static const char *SWITCH_JoystickGetDevicePath(int device_index)
{
    return NULL;
}

static int SWITCH_JoystickGetDeviceSteamVirtualGamepadSlot(int device_index)
{
    return -1;
}

static void SWITCH_JoystickSetDevicePlayerIndex(int device_index, int player_index)
{
}

static bool SWITCH_JoystickRumbleTriggers(SDL_Joystick *joystick, Uint16 left_rumble, Uint16 right_rumble)
{
    return SDL_Unsupported();
}

static bool SWITCH_JoystickSetLED(SDL_Joystick *joystick, Uint8 red, Uint8 green, Uint8 blue)
{
    return SDL_Unsupported();
}

static bool SWITCH_JoystickSendEffect(SDL_Joystick *joystick, const void *data, int size)
{
    return SDL_Unsupported();
}

static bool SWITCH_JoystickSetSensorsEnabled(SDL_Joystick *joystick, bool enabled)
{
    return SDL_Unsupported();
}

SDL_JoystickDriver SDL_SWITCH_JoystickDriver = {
    SWITCH_JoystickInit,
    SWITCH_JoystickGetCount,
    SWITCH_JoystickDetect,
    SWITCH_JoystickIsDevicePresent,
    SWITCH_JoystickGetDeviceName,
    SWITCH_JoystickGetDevicePath,
    SWITCH_JoystickGetDeviceSteamVirtualGamepadSlot,
    SWITCH_JoystickGetDevicePlayerIndex,
    SWITCH_JoystickSetDevicePlayerIndex,
    SWITCH_JoystickGetDeviceGUID,
    SWITCH_JoystickGetDeviceInstanceID,
    SWITCH_JoystickOpen,
    SWITCH_JoystickRumble,
    SWITCH_JoystickRumbleTriggers,
    SWITCH_JoystickSetLED,
    SWITCH_JoystickSendEffect,
    SWITCH_JoystickSetSensorsEnabled,
    SWITCH_JoystickUpdate,
    SWITCH_JoystickClose,
    SWITCH_JoystickQuit,
    SWITCH_JoystickGetGamepadMapping
};

#endif // SDL_JOYSTICK_SWITCH
