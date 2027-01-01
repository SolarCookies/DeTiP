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

#ifdef SDL_FILESYSTEM_SWITCH

// DeTiP local change (local_changes.patch): SDL on Switch homebrew, through libnx.
//
// The program's folder is the one its .nro is in on the SD card, where its data and the installed game are. What a program
// keeps goes under /switch/<app>/. The paths are given without the card's name (sdmc:), the device a path without one is on,
// so that they start with the / an absolute path is known by.

#include <errno.h>
#include <sys/stat.h>
#include <switch.h>
#include <unistd.h>

#include "../SDL_sysfilesystem.h"

#define SWITCH_CARD "sdmc:"
#define SWITCH_HOME "/switch/"

char *SDL_SYS_GetExeName(void)
{
    return NULL;
}

char *SDL_SYS_GetBasePath(void)
{
    extern char **__system_argv;
    extern int __system_argc;
    const char *program;
    char *path, *slash;
    // The loader gives the .nro's own path first ("sdmc:/switch/detip/detip_native.nro").
    if (__system_argc < 1 || !__system_argv || !__system_argv[0] || !SDL_strchr(__system_argv[0], '/')) {
        return SDL_strdup(SWITCH_HOME);
    }
    program = __system_argv[0];
    if (SDL_strncmp(program, SWITCH_CARD, SDL_strlen(SWITCH_CARD)) == 0) {
        program += SDL_strlen(SWITCH_CARD);
    }
    path = SDL_strdup(program);
    if (path) {
        slash = SDL_strrchr(path, '/');
        slash[1] = '\0';
    }
    return path;
}

char *SDL_SYS_GetPrefPath(const char *org, const char *app)
{
    char *path = NULL;
    if (SDL_asprintf(&path, SWITCH_HOME "%s/", app) < 0) {
        return NULL;
    }
    if (mkdir(path, 0777) != 0 && errno != EEXIST) {
        SDL_SetError("Couldn't create %s: %s", path, strerror(errno));
        SDL_free(path);
        return NULL;
    }
    return path;
}

char *SDL_SYS_GetUserFolder(SDL_Folder folder)
{
    SDL_Unsupported();
    return NULL;
}
#endif // SDL_FILESYSTEM_SWITCH
