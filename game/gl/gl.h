#pragma once

// gl, native: the frame clock and the text iterator (stage 1 game/gl/gl_ticker.cpp and gl_txt_it.cpp). The memory
// system, strings and models have headers of their own (gl_mem/gl_mem.h, gl_string/gl_string.h, gl_model.h).

#include <cstdint>

#include "game/gl/gl_types.h"

namespace detip::native::gl {

// The frame clock (made cleared on first use), and its step in seconds (secs, DeltaTick at 0x83D30254) as other modules
// read it in place. The accessor is native only.
glTickerWorkspace_s* glTickerGetWorkspace();
float glTickerGetSecs();

// gl_ticker.cpp
void glTickerTick();
float glTickerGetRetraceSecs();

// gl_txt_it.cpp
char* glTxtItNext(glTxtIt_s* it);

}  // namespace detip::native::gl
