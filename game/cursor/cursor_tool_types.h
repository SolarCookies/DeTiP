#pragma once

// cursor_tool, native (stage 2): what cursorToolInit reads and sends for every tool (stage 1
// game/cursor/cursor_tool.cpp): the start of each tool's class and instance parameter records, and the message that
// gives a tool's avatar its cursor. Each tool's own records follow on from these starts (cursor_tool/*_types.h).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/cursor/cursor_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor {

// cursorToolClassParamsRecord_s: a tool's class parameters (the asset "ToolClassParams_<type>" names,
// aid_misc_pinata_cursor_tool_<type>_common), the data assetManOpen gives for it (docs/native_install.md 10.4, Misc as
// native records): the target mode the tool sets on the cursor's target (the json's targetMode). A tool that reads more
// has a record of its own derived from this one (the watering can's).
struct cursorToolClassParamsRecord_s {
  int32_t targetMode;
};

// cursorToolInstParamsRecord_s: a tool's instance parameters (the asset "ToolInstParams_<type>_<sub type>" names,
// aid_misc_pinata_cursor_tool_<type>_<level>), the data assetManOpen gives for it: the skin the tool's avatar is told of
// (the json's skin). A tool that reads more has a record of its own derived from this one (the fertiliser's, the
// packet's, the watering can's, the camera's).
struct cursorToolInstParamsRecord_s {
  int32_t skin;
};

// The message a tool's new avatar is given its cursor with (631; the packet, the fertiliser and the bag read the cursor
// at +4).
inline constexpr uint32_t kCursorToolMsgSetCursor = 631;
struct cursorToolMsgSetCursor_s {
  obj::objMsg_s head;
  Ptr<cursorInst_s> cursor;  // +0x04
};

static_assert(sizeof(cursorToolClassParamsRecord_s) == 4 && sizeof(cursorToolInstParamsRecord_s) == 4);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(cursorToolMsgSetCursor_s) == 8 && offsetof(cursorToolMsgSetCursor_s, cursor) == 4);
#endif

}  // namespace detip::native::cursor
