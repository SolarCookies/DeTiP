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

#if !defined(SDL_POWER_DISABLED) && defined(SDL_POWER_SWITCH)

// DeTiP local change (local_changes.patch): SDL on Switch homebrew, through libnx.

#include <switch.h>

#include "../SDL_syspower.h"

bool SDL_GetPowerInfo_Switch(SDL_PowerState *state, int *seconds, int *percent)
{
    PsmChargerType charger = PsmChargerType_Unconnected;
    u32 charge = 0;
    *state = SDL_POWERSTATE_UNKNOWN;
    *seconds = -1;
    *percent = -1;
    if (R_FAILED(psmInitialize())) {
        return true;
    }
    if (R_SUCCEEDED(psmGetBatteryChargePercentage(&charge))) {
        *percent = (int)charge;
        *state = SDL_POWERSTATE_ON_BATTERY;
        if (R_SUCCEEDED(psmGetChargerType(&charger)) && charger != PsmChargerType_Unconnected) {
            *state = charge >= 100 ? SDL_POWERSTATE_CHARGED : SDL_POWERSTATE_CHARGING;
        }
    }
    psmExit();
    return true;
}

#endif // !SDL_POWER_DISABLED && SDL_POWER_SWITCH
