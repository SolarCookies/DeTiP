#pragma once

// bsdiffwrapper, native: applying a diff (the section library's patches of asset files), and operator new, which the
// source map files beside it (stage 1 lib/bsdiffwrapper).

#include <cstdint>

namespace detip::native::bsdiff {

void bsdiffApplyDiff(const uint8_t* old, uint32_t oldSize, uint8_t* out, uint32_t outSize, const uint8_t* diff);
int32_t offtin(const uint8_t* buf);

}  // namespace detip::native::bsdiff

namespace detip::native::libcmt {

void* operator_new(uint32_t size);

}  // namespace detip::native::libcmt
