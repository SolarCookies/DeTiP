/*
 * DeTiP's XMA decoder: the C interface of the shared library (README.md here).
 *
 * This library is a port of FFmpeg's XMA decoding (libavcodec/wmaprodec.c and what it uses) and stays under FFmpeg's
 * licence, the GNU Lesser General Public License version 2.1 or later (COPYING.LGPLv2.1 here). It is built as a shared
 * library of its own and only the installer loads it.
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32)
#if defined(DETIP_XMA_BUILD)
#define DETIP_XMA_API __declspec(dllexport)
#else
#define DETIP_XMA_API __declspec(dllimport)
#endif
#else
#define DETIP_XMA_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// Decodes one wave of an Xbox 360 wave bank: XMA packets of 2048 bytes as XACT stores them (one stream per one or two
// channels, streams interleaved by packet as the packet skip field says), to interleaved 16 bit PCM.
// Returns 0 on success, else a negative error; *frames is the number of sample frames written to *pcm (malloc'd,
// free it with detip_xma_free). channels is 1 to 8, sample_rate the entry's rate.
//
// What comes out is the decoder's whole output, as FFmpeg 4.4 gives it: 512 frames for every XMA frame, from the
// first, and for one and two channel waves the 512 the last frame still owes (multistream waves don't get those). For
// the game's banks that is the entry's sample count, plus 512 for one and two channel waves; cut it to the count. The
// first 450 to 600 or so frames are the codec's start up and near silent (FFmpeg's current decoder drops 576).
DETIP_XMA_API int detip_xma_decode(const uint8_t* data, size_t size, int channels, int sample_rate, int16_t** pcm, size_t* frames);
DETIP_XMA_API void detip_xma_free(int16_t* pcm);

// The errors detip_xma_decode returns.
#define DETIP_XMA_ERROR_ARGUMENTS (-1)       // a null pointer, no data, or channels or rate out of range
#define DETIP_XMA_ERROR_NO_AUDIO (-2)        // the packets gave no samples at all
#define DETIP_XMA_ERROR_OUT_OF_MEMORY (-3)

#ifdef __cplusplus
}
#endif
