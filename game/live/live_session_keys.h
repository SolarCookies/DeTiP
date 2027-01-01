#pragma once

// live, native: the session keys that pick a session instance, kept apart from live_types.h so headers that only need a
// key (asset_pending.h and the like) do not pull in the whole live structure set. 0 and 1 index
// liveSessionWorkspace_s.instances, 101 is the current session and 100 none.

#include <cstdint>

namespace detip::native::live {

inline constexpr uint32_t kSessionKeyNone = 100;
inline constexpr uint32_t kSessionKeyCurrent = 101;
inline constexpr uint32_t kSessionKeys = 2;

}  // namespace detip::native::live
