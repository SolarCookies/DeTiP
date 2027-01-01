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

#ifdef SDL_AUDIO_DRIVER_SWITCH

// DeTiP local change (local_changes.patch): SDL on Switch homebrew, through libnx.
//
// The console's output (audout) takes 16 bit stereo at 48000 Hz in buffers whose place and size are multiples of 4096 bytes,
// which 1024 sample frames are. SDL converts whatever the program plays.

#include <malloc.h>
#include <switch.h>

#include "../SDL_sysaudio.h"

#define SWITCH_BUFFERS       3
#define SWITCH_FRAMES        1024
#define SWITCH_ALIGNMENT     0x1000
#define SWITCH_WAIT_NS       100000000ull

struct SDL_PrivateAudioData
{
    AudioOutBuffer buffers[SWITCH_BUFFERS];
    bool queued[SWITCH_BUFFERS];
    int next;
    bool started;
};

static bool SWITCHAUDIO_OpenDevice(SDL_AudioDevice *device)
{
    int i;
    device->hidden = (struct SDL_PrivateAudioData *)SDL_calloc(1, sizeof(*device->hidden));
    if (!device->hidden) {
        return false;
    }
    if (R_FAILED(audoutInitialize())) {
        return SDL_SetError("audoutInitialize failed");
    }
    device->hidden->started = true;
    device->spec.format = SDL_AUDIO_S16;
    device->spec.channels = 2;
    device->spec.freq = 48000;
    device->sample_frames = SWITCH_FRAMES;
    SDL_UpdatedAudioDeviceFormat(device);
    for (i = 0; i < SWITCH_BUFFERS; ++i) {
        AudioOutBuffer *buffer = &device->hidden->buffers[i];
        buffer->buffer = memalign(SWITCH_ALIGNMENT, device->buffer_size);
        if (!buffer->buffer) {
            return SDL_OutOfMemory();
        }
        SDL_memset(buffer->buffer, 0, device->buffer_size);
        buffer->buffer_size = device->buffer_size;
        buffer->data_size = device->buffer_size;
    }
    if (R_FAILED(audoutStartAudioOut())) {
        return SDL_SetError("audoutStartAudioOut failed");
    }
    return true;
}

static void SWITCHAUDIO_TakeReleased(SDL_AudioDevice *device, AudioOutBuffer *released)
{
    int i;
    for (i = 0; i < SWITCH_BUFFERS; ++i) {
        if (released == &device->hidden->buffers[i]) {
            device->hidden->queued[i] = false;
        }
    }
}

static bool SWITCHAUDIO_WaitDevice(SDL_AudioDevice *device)
{
    while (device->hidden->queued[device->hidden->next] && !SDL_GetAtomicInt(&device->shutdown)) {
        AudioOutBuffer *released = NULL;
        u32 count = 0;
        // The buffers come back in the order they were given, one a call here.
        if (R_SUCCEEDED(audoutGetReleasedAudioOutBuffer(&released, &count)) && count) {
            SWITCHAUDIO_TakeReleased(device, released);
        } else if (R_SUCCEEDED(audoutWaitPlayFinish(&released, &count, SWITCH_WAIT_NS)) && count) {
            SWITCHAUDIO_TakeReleased(device, released);
        }
    }
    return true;
}

static Uint8 *SWITCHAUDIO_GetDeviceBuf(SDL_AudioDevice *device, int *buffer_size)
{
    return (Uint8 *)device->hidden->buffers[device->hidden->next].buffer;
}

static bool SWITCHAUDIO_PlayDevice(SDL_AudioDevice *device, const Uint8 *data, int size)
{
    const int at = device->hidden->next;
    AudioOutBuffer *buffer = &device->hidden->buffers[at];
    buffer->data_size = size;
    armDCacheFlush(buffer->buffer, size);
    if (R_FAILED(audoutAppendAudioOutBuffer(buffer))) {
        return SDL_SetError("audoutAppendAudioOutBuffer failed");
    }
    device->hidden->queued[at] = true;
    device->hidden->next = (at + 1) % SWITCH_BUFFERS;
    return true;
}

static void SWITCHAUDIO_CloseDevice(SDL_AudioDevice *device)
{
    int i;
    if (!device->hidden) {
        return;
    }
    if (device->hidden->started) {
        audoutStopAudioOut();
        audoutExit();
    }
    for (i = 0; i < SWITCH_BUFFERS; ++i) {
        free(device->hidden->buffers[i].buffer);
    }
    SDL_free(device->hidden);
    device->hidden = NULL;
}

static void SWITCHAUDIO_ThreadInit(SDL_AudioDevice *device)
{
    // Ahead of the program's main thread (0x2C), so a long frame never starves the sound.
    svcSetThreadPriority(CUR_THREAD_HANDLE, 0x2B);
}

static bool SWITCHAUDIO_Init(SDL_AudioDriverImpl *impl)
{
    impl->OpenDevice = SWITCHAUDIO_OpenDevice;
    impl->WaitDevice = SWITCHAUDIO_WaitDevice;
    impl->GetDeviceBuf = SWITCHAUDIO_GetDeviceBuf;
    impl->PlayDevice = SWITCHAUDIO_PlayDevice;
    impl->CloseDevice = SWITCHAUDIO_CloseDevice;
    impl->ThreadInit = SWITCHAUDIO_ThreadInit;
    impl->OnlyHasDefaultPlaybackDevice = true;
    return true;
}

AudioBootStrap SWITCHAUDIO_bootstrap = {
    "switch", "SDL Switch audio driver", SWITCHAUDIO_Init, false, false
};

#endif // SDL_AUDIO_DRIVER_SWITCH
