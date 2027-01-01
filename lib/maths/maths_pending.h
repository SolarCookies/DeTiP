#pragma once

// maths, native: what the maths library calls that has no native version yet.

#include <cstdint>

namespace detip::native::platform::online {

// The title server enumerator XTitleServerCreateEnumerator makes (XamCreateEnumeratorHandle with its private state):
// servers whose name matches name (empty for all), at most maxItems of them. Returns 0 and the enumerator's handle, or
// a Win32 error code.
uint32_t CreateTitleServerEnumerator(const char* name, uint32_t maxItems, uint32_t* handle);

}  // namespace detip::native::platform::online
