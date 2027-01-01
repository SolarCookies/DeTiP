#pragma once

// Profiling, native only: the only macros native code marks its work with for a profiler (docs/native_profiling.md,
// docs/native_threading.md 8). They stand for Tracy (thirdparty/tracy) in a build made with the CMake option
// DETIP_PROFILE (the preset win-amd64-profile) and are empty otherwise, so a release build holds no Tracy code, starts
// no Tracy thread and opens no socket.
//
//   DETIP_ZONE("name")           a zone from here to the end of the enclosing scope, one per scope
//   DETIP_ZONE_TEXT(text)        text shown with the scope's zone (a string view or a C string, null read as empty), copied
//   DETIP_FRAME_MARK()           the end of a frame of the main loop
//   DETIP_THREAD_NAME("name")    the calling thread's name in the profiler (platform::SetCurrentThreadName calls it)
//   DETIP_PLOT("name", value)    a value plotted over time, a number
//
// Names are string literals: the profiler keeps their addresses. Nothing here may change what the game does; a zone
// only reads the clock.

#if defined(DETIP_PROFILE)

#include <string_view>

#include <tracy/Tracy.hpp>

namespace detip::native::profile {

// A zone's text as a view; a null C string reads as empty.
inline std::string_view ZoneTextView(std::string_view text) {
  return text;
}
inline std::string_view ZoneTextView(const char* text) {
  return text != nullptr ? std::string_view(text) : std::string_view();
}

}  // namespace detip::native::profile

#define DETIP_ZONE(name) ZoneScopedN(name)
#define DETIP_ZONE_TEXT(text) do { const std::string_view detipZoneText_ = ::detip::native::profile::ZoneTextView(text); ZoneText(detipZoneText_.data(), detipZoneText_.size()); } while (false)
#define DETIP_FRAME_MARK() FrameMark
#define DETIP_THREAD_NAME(name) ::tracy::SetThreadName(name)
#define DETIP_PLOT(name, value) TracyPlot(name, static_cast<int64_t>(value))

#else

#define DETIP_ZONE(name) static_cast<void>(0)
#define DETIP_ZONE_TEXT(text) static_cast<void>(0)
#define DETIP_FRAME_MARK() static_cast<void>(0)
#define DETIP_THREAD_NAME(name) static_cast<void>(0)
#define DETIP_PLOT(name, value) static_cast<void>(0)

#endif
