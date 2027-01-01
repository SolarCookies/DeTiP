// pinatascript_main, native: the pinata script's labels.

#include "game/pinatascript/pinatascript_main.h"

#include "core/native.h"
#include "game/serialise/serialise.h"

namespace detip::native::pinatascript {

// pinatascriptLabel_Serialise(stream, label): the label's 32 characters as one string (its result is not kept).
// Returns 1.
int32_t pinatascriptLabel_Serialise(serialise::serialiseStream_s* stream, pinatascriptLabel_s* label) {
  serialise::serialiseStreamSetStructureSizeIfUnset(stream, static_cast<uint32_t>(sizeof(pinatascriptLabel_s)));
  serialise::serialiseStreamRW_StringX(stream, reinterpret_cast<char*>(label->bytes), "text", static_cast<uint32_t>(sizeof(label->bytes)));
  return 1;
}
DETIP_NATIVE(sub_825291C0, pinatascriptLabel_Serialise);

}  // namespace detip::native::pinatascript
