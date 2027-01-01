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

#ifdef SDL_VIDEO_DRIVER_SWITCH

// DeTiP local change (local_changes.patch): SDL on Switch homebrew, through libnx.
//
// One display and one window, the applet's own layer (nwindowGetDefault), whose size is the console's: 1280 x 720 in the
// hand, 1920 x 1080 in the dock. Docking or undocking resizes the window. The touch screen is a touch device, which SDL also
// turns into a mouse. There is no window framebuffer: the program draws with deko3d on SDL_PROP_WINDOW_SWITCH_NWINDOW_POINTER.

#include <switch.h>

#include "../SDL_sysvideo.h"
#include "../../events/SDL_events_c.h"
#include "../../events/SDL_keyboard_c.h"
#include "../../events/SDL_touch_c.h"

#define SWITCHVID_DRIVER_NAME "switch"
#define SWITCH_TOUCH_ID       ((SDL_TouchID)1)
#define SWITCH_MAX_FINGERS    16
// The touch screen's coordinates, whatever the window's size.
#define SWITCH_TOUCH_WIDTH    1280.0f
#define SWITCH_TOUCH_HEIGHT   720.0f

static SDL_Window *switch_window;
static AppletOperationMode switch_operation_mode;
static HidTouchState switch_fingers[SWITCH_MAX_FINGERS];
static int switch_finger_count;

static void SWITCH_ScreenSize(int *w, int *h)
{
    const bool docked = appletGetOperationMode() == AppletOperationMode_Console;
    *w = docked ? 1920 : 1280;
    *h = docked ? 1080 : 720;
}

static bool SWITCH_AddDisplay(void)
{
    SDL_DisplayMode mode;
    SDL_zero(mode);
    SWITCH_ScreenSize(&mode.w, &mode.h);
    mode.refresh_rate = 60.0f;
    mode.format = SDL_PIXELFORMAT_ABGR8888;
    return SDL_AddBasicVideoDisplay(&mode) != 0;
}

static bool SWITCH_VideoInit(SDL_VideoDevice *_this)
{
    switch_operation_mode = appletGetOperationMode();
    if (!SWITCH_AddDisplay()) {
        return false;
    }
    hidInitializeTouchScreen();
    SDL_AddTouch(SWITCH_TOUCH_ID, SDL_TOUCH_DEVICE_DIRECT, "Switch touch screen");
    switch_finger_count = 0;
    return true;
}

static void SWITCH_VideoQuit(SDL_VideoDevice *_this)
{
    SDL_DelTouch(SWITCH_TOUCH_ID);
}

static bool SWITCH_CreateWindow(SDL_VideoDevice *_this, SDL_Window *window, SDL_PropertiesID create_props)
{
    if (switch_window) {
        return SDL_SetError("The Switch has one window");
    }
    SWITCH_ScreenSize(&window->w, &window->h);
    window->x = window->y = 0;
    window->floating.w = window->windowed.w = window->w;
    window->floating.h = window->windowed.h = window->h;
    window->flags &= ~(SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    window->flags |= SDL_WINDOW_FULLSCREEN;
    switch_window = window;
    SDL_SetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_SWITCH_NWINDOW_POINTER, nwindowGetDefault());
    SDL_SetMouseFocus(window);
    SDL_SetKeyboardFocus(window);
    return true;
}

static void SWITCH_DestroyWindow(SDL_VideoDevice *_this, SDL_Window *window)
{
    if (window == switch_window) {
        switch_window = NULL;
    }
}

static void SWITCH_ApplyOperationMode(void)
{
    const AppletOperationMode mode = appletGetOperationMode();
    SDL_VideoDisplay *display;
    SDL_DisplayMode screen;
    if (mode == switch_operation_mode) {
        return;
    }
    switch_operation_mode = mode;
    display = SDL_GetVideoDisplay(SDL_GetPrimaryDisplay());
    if (display) {
        screen = display->desktop_mode;
        SWITCH_ScreenSize(&screen.w, &screen.h);
        SDL_SetDesktopDisplayMode(display, &screen);
    }
    if (switch_window) {
        int w, h;
        SWITCH_ScreenSize(&w, &h);
        SDL_SendWindowEvent(switch_window, SDL_EVENT_WINDOW_RESIZED, w, h);
    }
}

static const HidTouchState *SWITCH_FindFinger(const HidTouchState *fingers, int count, u32 id)
{
    int i;
    for (i = 0; i < count; ++i) {
        if (fingers[i].finger_id == id) {
            return &fingers[i];
        }
    }
    return NULL;
}

static void SWITCH_PumpTouch(void)
{
    const Uint64 now = SDL_GetTicksNS();
    HidTouchScreenState state;
    int i, count;
    SDL_zero(state);
    if (!hidGetTouchScreenStates(&state, 1)) {
        return;
    }
    count = SDL_min(state.count, SWITCH_MAX_FINGERS);
    for (i = 0; i < switch_finger_count; ++i) {
        const HidTouchState *old = &switch_fingers[i];
        if (!SWITCH_FindFinger(state.touches, count, old->finger_id)) {
            SDL_SendTouch(now, SWITCH_TOUCH_ID, (SDL_FingerID)(old->finger_id + 1), switch_window, SDL_EVENT_FINGER_UP, old->x / SWITCH_TOUCH_WIDTH, old->y / SWITCH_TOUCH_HEIGHT, 0.0f);
        }
    }
    for (i = 0; i < count; ++i) {
        const HidTouchState *finger = &state.touches[i];
        const HidTouchState *old = SWITCH_FindFinger(switch_fingers, switch_finger_count, finger->finger_id);
        const float x = finger->x / SWITCH_TOUCH_WIDTH;
        const float y = finger->y / SWITCH_TOUCH_HEIGHT;
        if (!old) {
            SDL_SendTouch(now, SWITCH_TOUCH_ID, (SDL_FingerID)(finger->finger_id + 1), switch_window, SDL_EVENT_FINGER_DOWN, x, y, 1.0f);
        } else if (old->x != finger->x || old->y != finger->y) {
            SDL_SendTouchMotion(now, SWITCH_TOUCH_ID, (SDL_FingerID)(finger->finger_id + 1), switch_window, x, y, 1.0f);
        }
    }
    SDL_memcpy(switch_fingers, state.touches, sizeof(switch_fingers[0]) * count);
    switch_finger_count = count;
}

static void SWITCH_PumpEvents(SDL_VideoDevice *_this)
{
    if (!appletMainLoop()) {
        SDL_SendQuit();
        return;
    }
    SWITCH_ApplyOperationMode();
    SWITCH_PumpTouch();
}

static bool SWITCH_HasScreenKeyboardSupport(SDL_VideoDevice *_this)
{
    return true;
}

// The system's keyboard: it takes the whole screen and comes back with the text, sent as if typed, then Return.
static void SWITCH_ShowScreenKeyboard(SDL_VideoDevice *_this, SDL_Window *window, SDL_PropertiesID props)
{
    SwkbdConfig keyboard;
    char text[512];
    if (R_FAILED(swkbdCreate(&keyboard, 0))) {
        return;
    }
    swkbdConfigMakePresetDefault(&keyboard);
    text[0] = '\0';
    if (R_SUCCEEDED(swkbdShow(&keyboard, text, sizeof(text)))) {
        if (text[0]) {
            SDL_SendKeyboardText(text);
        }
        SDL_SendKeyboardKeyAutoRelease(SDL_GetTicksNS(), SDL_SCANCODE_RETURN);
    }
    swkbdClose(&keyboard);
}

static void SWITCH_DeleteDevice(SDL_VideoDevice *device)
{
    SDL_free(device);
}

static SDL_VideoDevice *SWITCH_CreateDevice(void)
{
    SDL_VideoDevice *device = (SDL_VideoDevice *)SDL_calloc(1, sizeof(SDL_VideoDevice));
    if (!device) {
        return NULL;
    }
    device->VideoInit = SWITCH_VideoInit;
    device->VideoQuit = SWITCH_VideoQuit;
    device->CreateSDLWindow = SWITCH_CreateWindow;
    device->DestroyWindow = SWITCH_DestroyWindow;
    device->PumpEvents = SWITCH_PumpEvents;
    device->HasScreenKeyboardSupport = SWITCH_HasScreenKeyboardSupport;
    device->ShowScreenKeyboard = SWITCH_ShowScreenKeyboard;
    device->free = SWITCH_DeleteDevice;
    device->device_caps = VIDEO_DEVICE_CAPS_FULLSCREEN_ONLY;
    return device;
}

VideoBootStrap SWITCH_bootstrap = {
    SWITCHVID_DRIVER_NAME, "SDL Switch video driver",
    SWITCH_CreateDevice,
    NULL, // no ShowMessageBox implementation
    false
};

#endif // SDL_VIDEO_DRIVER_SWITCH
