#pragma once

// What the mod system has to say: every problem a mod has, with the mod and the asset it's about, kept for whoever
// shows them (a menu, a test) and handed on as it's said to the sink the program sets (its log). A mod's problem is
// never the program's: what's wrong is said here and the rest loads.
//
//   Warn("MyMod", "MyMod/Rock", "default for {}: {}", name, why);
//   for (const Problem& problem : ProblemsOf("MyMod")) ...
//
// Everything here may be called from any thread.

#include <cstdint>
#include <format>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace detip::native::fabric {

enum class Severity : uint8_t { kDebug, kInfo, kWarning, kError };

struct Problem {
  Severity severity = Severity::kInfo;
  std::string mod;    // the mod's folder, empty for the game's own declarations and the system itself
  std::string asset;  // the asset's path, empty for the mod as a whole
  std::string text;
  uint32_t times = 1;  // how many times it was said
};

// "[MyMod] MyMod/Rock: the text", as a log shows one.
std::string Describe(const Problem& problem);

using ReportSink = std::function<void(const Problem& problem)>;
// Where everything said goes as well; none until one is set.
void SetReportSink(ReportSink sink);

// Says something. A warning or an error is kept; one said before word for word is only counted, so a script failing
// every frame fills neither the list nor the log.
void Report(Severity severity, std::string_view mod, std::string_view asset, std::string text);

// The warnings and errors since the last ClearProblems, in the order they were first said.
std::vector<Problem> Problems();
std::vector<Problem> ProblemsOf(std::string_view mod);
void ClearProblems();

// A mod's, about one of its assets (or the mod itself, with no asset).
template <typename... A>
void Warn(std::string_view mod, std::string_view asset, std::format_string<A...> format, A&&... args) {
  Report(Severity::kWarning, mod, asset, std::format(format, std::forward<A>(args)...));
}
template <typename... A>
void Error(std::string_view mod, std::string_view asset, std::format_string<A...> format, A&&... args) {
  Report(Severity::kError, mod, asset, std::format(format, std::forward<A>(args)...));
}

// The game's or the system's own: a declaration that doesn't work is an error of the program's code.
template <typename... A>
void GameError(std::format_string<A...> format, A&&... args) {
  Report(Severity::kError, {}, {}, std::format(format, std::forward<A>(args)...));
}
template <typename... A>
void GameWarn(std::format_string<A...> format, A&&... args) {
  Report(Severity::kWarning, {}, {}, std::format(format, std::forward<A>(args)...));
}
template <typename... A>
void Info(std::format_string<A...> format, A&&... args) {
  Report(Severity::kInfo, {}, {}, std::format(format, std::forward<A>(args)...));
}

}  // namespace detip::native::fabric
