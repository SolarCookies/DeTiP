#pragma once

// section, native: what the native section library calls that has no native version yet. Declared only, with the
// guest symbol each stands for; they get their definitions when their modules go native.
//
// The C runtime's strncmp, memcpy and memset (sub_82ADED60, sub_82AE1C70, sub_82AE22A0) are not declared here: the
// library only calls them on valid, separate ranges, where the host's do exactly the same.
// AudioSoundSourceMulti_c_Nothing (sub_82A68D18), which DiffFileInit and DiffRelease call, is an empty function and is
// left out.

#include <cstdint>

namespace detip::native::libcmt {

// strncpy(dst, src, count) (sub_82ADFEC8): at most count characters of src into dst, the rest of the count filled with
// zeros; not terminated when src is count characters or longer.
char* strncpy(char* dst, const char* src, uint32_t count);

}  // namespace detip::native::libcmt

namespace detip::native::bsdiff {

// bsdiffApplyDiff(old, oldSize, out, outSize, diff) (sub_82ADDF90): the new data written to out from old and the
// diff's commands. The section library also passes the diff's size, which it does not read.
void bsdiffApplyDiff(const uint8_t* old, uint32_t oldSize, uint8_t* out, uint32_t outSize, const uint8_t* diff);

}  // namespace detip::native::bsdiff
