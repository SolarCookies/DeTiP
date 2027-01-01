#include "platform/platform_input_script.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_set>
#include <vector>

#include "core/number_text.h"
#include "platform/platform.h"
#include "platform/platform_input_bindings.h"
#include "platform/platform_log.h"
#include "platform/platform_time.h"

namespace detip::native::platform::input {
namespace {

constexpr double kDefaultHoldSeconds = 0.1;
constexpr double kDefaultWaitSeconds = 180.0;
constexpr size_t kSignKinds = 4;

// One press: the controls, the mouse's motion and wheel spread over it, when it goes down and for how long, the moment
// the game first saw it and the share of its mouse given so far.
struct Press {
  std::string text;  // as written, for the log
  std::vector<PadControl> controls;
  std::vector<Key> keys;
  ScriptedMouse mouse;
  Ticks at = 0;
  Ticks hold = 0;
  std::optional<Ticks> started;
  double given = 0.0;
};

// A route's step (platform_input_script.h): a press, a wait on a sign or a screenshot.
enum class StepKind : uint8_t { kPress, kWait, kShot, kList, kOption, kQuit, kAlways, kIf, kLabel };

struct Step {
  StepKind kind = StepKind::kPress;
  std::string text;  // as written, for the log
  Press press;
  bool relative = false;  // the press's time counts from the step before it, not from the run's start
  bool inFrames = false;  // a relative press's time is in frames
  uint64_t frames = 0;
  std::string sign;  // a wait's sign ("scene", "text", "focus", "garden", "frames", "seconds") and what it looks for
  std::string what;
  Ticks limit = 0;
  bool negate = false;          // "wait not": until the sign no longer shows
  Ticks span = 0;               // a seconds wait's
  std::optional<Press> nudge;   // the press a wait gives again and again until its sign shows, and how often
  Ticks every = 0;
  std::string name;  // a shot's, or an option's with its value
  std::string value;
};

// A standing press an "always" step set up: given whenever its sign shows, at most every so often, whatever step the
// route is on, such as A for any pip that pops up while the route waits on something else.
struct Guard {
  Step step;
  std::optional<Ticks> nudgedAt;
};

struct Script {
  std::vector<Press> presses;  // still to come or held, in order of time (a route's: those that went down, held)
  std::vector<Step> steps;     // a route's, in the order written
  size_t next = 0;             // the route's step to come
  bool route = false;          // the script has waits, relative presses or shots: its steps run one after another
  Ticks start = 0;
  bool loaded = false;  // a script was read, even one whose presses are all done
  uint64_t frame = 0;   // frames ticked
  Ticks doneAt = 0;     // when the route's step before the next was done, and in which frame
  uint64_t doneFrame = 0;
  std::optional<Ticks> waitBegun;  // when the wait to come started looking, and in which frame
  uint64_t waitFrame = 0;
  std::optional<Ticks> nudgedAt;   // when that wait last gave its press
  std::vector<Guard> guards;       // the standing presses set up so far
  int exitCode = 0;
  ShotHook shot = nullptr;
  OptionHook option = nullptr;
};

// The signs the UI and the game note (any thread): those of the frame being made, and those of the last whole frame.
struct Signs {
  std::mutex mutex;
  std::array<std::unordered_set<std::string>, kSignKinds> noting;
  std::array<std::unordered_set<std::string>, kSignKinds> shown;
  bool watching = false;
};

Script& Current() {
  static Script script;
  return script;
}

Signs& TheSigns() {
  static Signs signs;
  return signs;
}

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lower;
}

std::string_view Trim(std::string_view text) {
  constexpr std::string_view kBlank = " \t\r\n";
  const size_t first = text.find_first_not_of(kBlank);
  return first == std::string_view::npos ? std::string_view() : text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

std::optional<double> ReadSeconds(std::string_view text) {
  text = Trim(text);
  double seconds = 0.0;
  const auto [stop, error] = NumberFromChars(text.data(), text.data() + text.size(), seconds);
  if (error != std::errc() || stop != text.data() + text.size() || seconds < 0.0) return std::nullopt;
  return seconds;
}

// A number, negative or not.
std::optional<float> ReadAmount(std::string_view text) {
  text = Trim(text);
  float amount = 0.0f;
  const auto [stop, error] = NumberFromChars(text.data(), text.data() + text.size(), amount);
  if (error != std::errc() || stop != text.data() + text.size()) return std::nullopt;
  return amount;
}

// A mouse control, mouse_left, mouse_right, mouse_x=<counts>, mouse_y=<counts> or wheel=<notches>, added to the press's
// mouse. False when the name is not a mouse control's or its amount does not read.
bool ReadMouseControl(std::string_view text, ScriptedMouse& mouse) {
  const size_t equals = text.find('=');
  const std::string_view name = Trim(text.substr(0, equals));
  if (name == "mouse_left" || name == "mouse_right") {
    mouse.buttons[static_cast<size_t>(name == "mouse_left" ? MouseButton::kLeft : MouseButton::kRight)] = true;
    return equals == std::string_view::npos;
  }
  if (equals == std::string_view::npos) return false;
  const std::optional<float> amount = ReadAmount(text.substr(equals + 1));
  if (!amount) return false;
  if (name == "mouse_x") {
    mouse.deltaX += *amount;
  } else if (name == "mouse_y") {
    mouse.deltaY += *amount;
  } else if (name == "wheel") {
    mouse.wheelY += *amount;
  } else {
    return false;
  }
  return true;
}

// Gives the share of a held press's mouse due by `now`: all of it once its time is over.
void GiveMouse(Press& press, Ticks now, ScriptedMouse& mouse) {
  const double held = static_cast<double>(now - *press.started);
  const double share = press.hold > 0 ? std::min(held / static_cast<double>(press.hold), 1.0) : 1.0;
  const float step = static_cast<float>(share - press.given);
  press.given = share;
  mouse.deltaX += press.mouse.deltaX * step;
  mouse.deltaY += press.mouse.deltaY * step;
  mouse.wheelY += press.mouse.wheelY * step;
}

std::optional<Press> ReadPress(std::string_view text) {
  const size_t colon = text.find(':');
  if (colon == std::string_view::npos) return std::nullopt;
  const size_t slash = text.find('/', colon);
  const std::optional<double> at = ReadSeconds(text.substr(0, colon));
  const std::optional<double> hold = slash == std::string_view::npos ? kDefaultHoldSeconds : ReadSeconds(text.substr(slash + 1));
  if (!at || !hold) return std::nullopt;
  Press press{.text = std::string(text), .at = SecondsToTicks(*at), .hold = SecondsToTicks(*hold)};
  std::string_view controls = text.substr(colon + 1, slash == std::string_view::npos ? slash : slash - colon - 1);
  while (true) {
    const size_t plus = controls.find('+');
    const std::string_view name = Trim(controls.substr(0, plus));
    if (name.starts_with("key_")) {
      const std::optional<Key> key = KeyFromName(name.substr(4));
      if (!key) return std::nullopt;
      press.keys.push_back(*key);
    } else if (!ReadMouseControl(name, press.mouse)) {
      const std::optional<PadControl> control = PadControlFromName(name);
      if (!control) return std::nullopt;
      press.controls.push_back(*control);
    }
    if (plus == std::string_view::npos) return press;
    controls.remove_prefix(plus + 1);
  }
}

// The text without its comments: a # and the rest of its line.
std::string WithoutComments(std::string_view text) {
  std::string plain;
  bool comment = false;
  for (const char c : text) {
    comment = c != '\n' && (comment || c == '#');
    if (!comment) plain += c;
  }
  return plain;
}

// A route's press: "+<seconds>:..." or "+<frames>f:..." after the step before it, or "<second>:..." of the run.
std::optional<Step> ReadRoutePress(std::string_view text) {
  Step step{.kind = StepKind::kPress, .text = std::string(text)};
  if (!text.starts_with('+')) {
    std::optional<Press> press = ReadPress(text);
    if (!press) return std::nullopt;
    step.press = std::move(*press);
    return step;
  }
  const size_t colon = text.find(':');
  if (colon == std::string_view::npos) return std::nullopt;
  std::string_view after = Trim(text.substr(1, colon - 1));
  step.relative = true;
  if (after.ends_with('f')) {
    after.remove_suffix(1);
    const auto [stop, error] = std::from_chars(after.data(), after.data() + after.size(), step.frames);
    if (error != std::errc() || stop != after.data() + after.size()) return std::nullopt;
    step.inFrames = true;
  } else {
    const std::optional<double> seconds = ReadSeconds(after);
    if (!seconds) return std::nullopt;
    step.press.at = SecondsToTicks(*seconds);
  }
  std::optional<Press> press = ReadPress("0" + std::string(text.substr(colon)));
  if (!press) return std::nullopt;
  press->text = step.text;
  press->at = step.press.at;
  step.press = std::move(*press);
  return step;
}

// "wait <sign>[:<what>][/<seconds at most>]": the time after the last slash when it reads as one.
std::optional<Step> ReadWait(std::string_view text) {
  Step step{.kind = StepKind::kWait, .text = std::string(text), .limit = SecondsToTicks(kDefaultWaitSeconds)};
  std::string_view rest = Trim(text.substr(4));
  if (rest.starts_with("not ")) {
    step.negate = true;
    rest = Trim(rest.substr(4));
  }
  // "... pressing <controls>[/<seconds held>] every <seconds>": the press given until the sign shows.
  if (const size_t pressing = rest.find(" pressing "); pressing != std::string_view::npos) {
    const std::string_view tail = rest.substr(pressing + 10);
    const size_t every = tail.find(" every ");
    if (every == std::string_view::npos) return std::nullopt;
    const std::optional<double> often = ReadSeconds(tail.substr(every + 7));
    step.nudge = ReadPress("0:" + std::string(Trim(tail.substr(0, every))));
    if (!often || *often <= 0.0 || !step.nudge) return std::nullopt;
    step.nudge->text = std::string(text);
    step.every = SecondsToTicks(*often);
    rest = Trim(rest.substr(0, pressing));
  }
  if (const size_t slash = rest.rfind('/'); slash != std::string_view::npos) {
    if (const std::optional<double> limit = ReadSeconds(rest.substr(slash + 1))) {
      step.limit = SecondsToTicks(*limit);
      rest = Trim(rest.substr(0, slash));
    }
  }
  const size_t colon = rest.find(':');
  step.sign = Lower(Trim(rest.substr(0, colon)));
  step.what = colon == std::string_view::npos ? std::string() : Lower(Trim(rest.substr(colon + 1)));
  const bool needsWhat = step.sign == "scene" || step.sign == "text" || step.sign == "focus" || step.sign == "frames" || step.sign == "seconds";
  if (!needsWhat && step.sign != "garden" && step.sign != "keyboard") return std::nullopt;
  if (needsWhat && step.what.empty()) return std::nullopt;
  if (step.negate && (step.sign == "frames" || step.sign == "seconds")) return std::nullopt;
  if (step.sign == "frames") {
    const auto [stop, error] = std::from_chars(step.what.data(), step.what.data() + step.what.size(), step.frames);
    if (error != std::errc() || stop != step.what.data() + step.what.size()) return std::nullopt;
  }
  if (step.sign == "seconds") {
    const std::optional<double> seconds = ReadSeconds(step.what);
    if (!seconds) return std::nullopt;
    step.span = SecondsToTicks(*seconds);
    step.limit = std::max(step.limit, step.span + SecondsToTicks(1.0));
  }
  return step;
}

// "always <sign>[:<what>] pressing <control>... every <seconds>": a standing press from here on, read as the wait of the
// same sign (no time limit, no frames or seconds); "always off" lets every standing press go.
std::optional<Step> ReadAlways(std::string_view text) {
  if (Trim(text.substr(6)) == "off") return Step{.kind = StepKind::kAlways, .text = std::string(text)};
  std::optional<Step> step = ReadWait("wait" + std::string(text.substr(6)));
  if (!step || !step->nudge || step->sign == "frames" || step->sign == "seconds") return std::nullopt;
  step->kind = StepKind::kAlways;
  step->text = std::string(text);
  step->nudge->text = step->text;
  return step;
}

// "if <sign>[:<what>] goto <label>": on to the label's step when the sign shows this frame, else on to the next step;
// "label <name>" marks a place to go to (a step that does nothing).
std::optional<Step> ReadIf(std::string_view text) {
  const size_t go = text.find(" goto ");
  if (go == std::string_view::npos) return std::nullopt;
  std::optional<Step> step = ReadWait("wait" + std::string(text.substr(2, go - 2)));
  if (!step || step->nudge || step->sign == "frames" || step->sign == "seconds") return std::nullopt;
  step->kind = StepKind::kIf;
  step->text = std::string(text);
  step->name = std::string(Trim(text.substr(go + 6)));
  return step->name.empty() ? std::nullopt : step;
}

std::optional<Step> ReadStep(std::string_view text) {
  if (text.starts_with("wait ") || text == "wait") return ReadWait(text);
  if (text.starts_with("if ")) return ReadIf(text);
  if (text.starts_with("label ")) return Step{.kind = StepKind::kLabel, .text = std::string(text), .name = std::string(Trim(text.substr(6)))};
  if (text.starts_with("always ")) return ReadAlways(text);
  if (text == "list") return Step{.kind = StepKind::kList, .text = std::string(text)};
  if (text == "quit") return Step{.kind = StepKind::kQuit, .text = std::string(text)};
  if (text.starts_with("option ")) {
    const std::string_view rest = Trim(text.substr(7));
    const size_t space = rest.find(' ');
    if (!rest.starts_with("--") || space == std::string_view::npos) return std::nullopt;
    return Step{.kind = StepKind::kOption, .text = std::string(text), .name = std::string(rest.substr(0, space)), .value = std::string(Trim(rest.substr(space + 1)))};
  }
  if (text.starts_with("shot ")) {
    const std::string_view name = Trim(text.substr(5));
    if (name.empty()) return std::nullopt;
    return Step{.kind = StepKind::kShot, .text = std::string(text), .name = std::string(name)};
  }
  return ReadRoutePress(text);
}

bool IsRouteEntry(std::string_view text) {
  return text.starts_with('+') || text.starts_with("wait") || text.starts_with("always ") || text.starts_with("if ") || text.starts_with("label ") || text.starts_with("shot ") || text.starts_with("option ") || text == "list" || text == "quit";
}

std::optional<RouteSign> SignOf(const std::string& sign) {
  if (sign == "scene") return RouteSign::kScene;
  if (sign == "text") return RouteSign::kText;
  if (sign == "focus") return RouteSign::kFocus;
  if (sign == "garden" || sign == "keyboard") return RouteSign::kState;
  return std::nullopt;
}

// Whether a note has `what` (lower case) in it, ignoring case. A character the UI's text has beyond ASCII is noted as a
// question mark (ui::runtime::ToNarrow), which matches any character of `what`, so "pinata" finds "Pi?ata".
bool Contains(const std::string& note, const std::string& what) {
  const std::string lower = Lower(note);
  for (size_t at = 0; at + what.size() <= lower.size(); ++at) {
    size_t matched = 0;
    while (matched < what.size() && (lower[at + matched] == what[matched] || lower[at + matched] == '?')) ++matched;
    if (matched == what.size()) return true;
  }
  return false;
}

// Whether the last whole frame showed the sign: one of its notes has `what` in it.
bool Shown(RouteSign sign, const std::string& what) {
  Signs& signs = TheSigns();
  const std::lock_guard lock(signs.mutex);
  const std::unordered_set<std::string>& notes = signs.shown[static_cast<size_t>(sign)];
  return std::any_of(notes.begin(), notes.end(), [&what](const std::string& note) { return Contains(note, what); });
}

// What the last whole frame showed, for the log of a wait not met.
std::string ShownList(RouteSign sign, size_t most) {
  Signs& signs = TheSigns();
  const std::lock_guard lock(signs.mutex);
  std::vector<std::string> notes(signs.shown[static_cast<size_t>(sign)].begin(), signs.shown[static_cast<size_t>(sign)].end());
  std::sort(notes.begin(), notes.end());
  std::string list;
  for (size_t at = 0; at < notes.size() && at < most; ++at) {
    list += (at == 0 ? "\"" : ", \"") + notes[at] + "\"";
  }
  if (notes.size() > most) list += std::format(" and {} more", notes.size() - most);
  return list.empty() ? "nothing" : list;
}

// Whether a wait's sign shows this frame.
bool WaitMet(const Step& step, const Script& script) {
  if (step.sign == "frames") return script.frame - script.waitFrame >= step.frames;
  if (step.sign == "seconds") return Now() - *script.waitBegun >= step.span;
  const std::optional<RouteSign> sign = SignOf(step.sign);
  return sign && Shown(*sign, *sign == RouteSign::kState ? step.sign : step.what) != step.negate;
}

// The standing presses whose signs show this frame, each given again once its time between presses has passed.
void RunGuards(Script& script, Ticks now) {
  for (Guard& guard : script.guards) {
    if (!WaitMet(guard.step, script) || (guard.nudgedAt && now - *guard.nudgedAt < guard.step.every)) continue;
    script.presses.push_back(*guard.step.nudge);
    guard.nudgedAt = now;
  }
}

// The route's steps that are due this frame, one after another: a wait until its sign shows (or its time runs out,
// which stops the run), a press once its time has come (it then joins the held presses), a shot at once.
void RunRoute(Script& script, Ticks now) {
  RunGuards(script, now);
  while (script.next < script.steps.size() && script.exitCode == 0) {
    Step& step = script.steps[script.next];
    if (step.kind == StepKind::kWait) {
      if (!script.waitBegun) {
        script.waitBegun = now;
        script.waitFrame = script.frame;
      }
      if (!WaitMet(step, script)) {
        if (step.nudge && (!script.nudgedAt || now - *script.nudgedAt >= step.every)) {
          Press press = *step.nudge;
          script.presses.push_back(std::move(press));
          script.nudgedAt = now;
        }
        if (now - *script.waitBegun < step.limit) return;
        LogError("input: the route's \"{}\" was not met in {:.0f} seconds; the run stops (exit code {})", step.text, TicksToSeconds(step.limit), kRouteFailedExitCode);
        LogError("input: the last frame drew the scenes {}, the focus {} and the texts {}", ShownList(RouteSign::kScene, 12), ShownList(RouteSign::kFocus, 4), ShownList(RouteSign::kText, 24));
        script.exitCode = kRouteFailedExitCode;
        RequestQuit();
        return;
      }
      LogInfo("input: route: \"{}\" met after {:.1f} seconds", step.text, TicksToSeconds(now - *script.waitBegun));
      script.waitBegun.reset();
      script.nudgedAt.reset();
    } else if (step.kind == StepKind::kPress) {
      const bool due = !step.relative ? now - script.start >= step.press.at : step.inFrames ? script.frame - script.doneFrame >= step.frames : now - script.doneAt >= step.press.at;
      if (!due) return;
      Press press = step.press;
      press.at = 0;
      script.presses.push_back(std::move(press));
    } else if (step.kind == StepKind::kOption) {
      if (script.option == nullptr || !script.option(step.name, step.value)) {
        LogError("input: the route's \"{}\" is not a test option this program takes, or its value does not read; the run stops (exit code {})", step.text, kRouteFailedExitCode);
        script.exitCode = kRouteFailedExitCode;
        RequestQuit();
        return;
      }
      LogInfo("input: route: \"{}\"", step.text);
    } else if (step.kind == StepKind::kIf) {
      if (WaitMet(step, script)) {
        const auto label = std::find_if(script.steps.begin() + static_cast<std::ptrdiff_t>(script.next), script.steps.end(), [&step](const Step& other) { return other.kind == StepKind::kLabel && other.name == step.name; });
        LogInfo("input: route: \"{}\": the sign shows, on to the label", step.text);
        script.next = static_cast<size_t>(label - script.steps.begin());
        script.doneAt = now;
        script.doneFrame = script.frame;
        continue;
      }
      LogInfo("input: route: \"{}\": the sign does not show, on to the next step", step.text);
    } else if (step.kind == StepKind::kLabel) {
    } else if (step.kind == StepKind::kAlways) {
      if (step.nudge) {
        script.guards.push_back(Guard{step});
      } else {
        script.guards.clear();
      }
      LogInfo("input: route: \"{}\"", step.text);
    } else if (step.kind == StepKind::kQuit) {
      LogInfo("input: route: \"quit\": the route is done and the program quits");
      RequestQuit();
    } else if (step.kind == StepKind::kList) {
      LogInfo("input: route: the last frame drew the scenes {}, the focus {} and the texts {}", ShownList(RouteSign::kScene, 64), ShownList(RouteSign::kFocus, 8), ShownList(RouteSign::kText, 96));
    } else if (script.shot != nullptr) {
      LogInfo("input: route: \"{}\"", step.text);
      script.shot(step.name);
    } else {
      LogWarn("input: the route's \"{}\" takes no picture: the run takes no screenshots (--screenshots <folder>:)", step.text);
    }
    script.doneAt = now;
    script.doneFrame = script.frame;
    ++script.next;
  }
}

// How deep includes may nest: a guard against a file that includes itself. The story routes include one file per
// stage (tests/routes/story_*.txt), so the chain grows with the story.
constexpr int kMaxIncludeDepth = 32;

// A script file's text with each "include <file>" line replaced by that file's (its path relative to the including
// file's folder), so routes can share their beginnings. Empty and logged when a file cannot be read.
std::optional<std::string> ReadScriptFile(const std::filesystem::path& path, int depth) {
  std::ifstream file{path, std::ios::binary};
  if (!file || depth > kMaxIncludeDepth) {
    LogWarn("input: the script {} could not be read{}", path.string(), depth > kMaxIncludeDepth ? " (includes nested too deep)" : "");
    return std::nullopt;
  }
  const std::string text{std::istreambuf_iterator<char>(file), {}};
  std::string out;
  for (size_t at = 0; at < text.size();) {
    const size_t end = std::min(text.find('\n', at), text.size());
    const std::string_view line = Trim(std::string_view(text).substr(at, end - at));
    at = end + 1;
    if (line.starts_with("include ")) {
      const std::string name = WithoutComments(line.substr(8));
      std::optional<std::string> included = ReadScriptFile(path.parent_path() / std::filesystem::path(Trim(name)), depth + 1);
      if (!included) return std::nullopt;
      out += *included;
      out += '\n';
    } else {
      out += line;
      out += '\n';
    }
  }
  return out;
}

}  // namespace

bool InputScriptLoad(std::string_view fileOrText) {
  Script& script = Current();
  const ShotHook shot = script.shot;
  const OptionHook option = script.option;
  script = {.start = Now(), .shot = shot, .option = option};
  std::string source(fileOrText);
  std::error_code error;
  if (std::filesystem::is_regular_file(std::filesystem::path(fileOrText), error)) {
    std::optional<std::string> text = ReadScriptFile(std::filesystem::path(fileOrText), 0);
    if (!text) return false;
    source = std::move(*text);
  }
  const std::string plain = WithoutComments(source);
  std::vector<std::string_view> entries;
  for (size_t at = 0; at < plain.size();) {
    // An option step's value is a list with commas of its own, so it runs to the end of its line (or a semicolon).
    const bool option = Trim(std::string_view(plain).substr(at)).starts_with("option ");
    const size_t end = std::min(plain.find_first_of(option ? ";\n" : ",;\n", at), plain.size());
    const std::string_view entry = Trim(std::string_view(plain).substr(at, end - at));
    at = end + 1;
    if (!entry.empty()) entries.push_back(entry);
  }
  script.route = std::any_of(entries.begin(), entries.end(), IsRouteEntry);
  if (script.route) {
    for (const std::string_view entry : entries) {
      std::optional<Step> step = ReadStep(entry);
      if (!step) {
        LogWarn("input: the route's \"{}\" does not read as a press, a wait (wait scene:, text:, focus:, frames: and what, or wait garden, with an optional /<seconds>) or a shot; nothing is pressed", entry);
        script.steps.clear();
        return false;
      }
      script.steps.push_back(std::move(*step));
    }
    // Each if goes forward to a label written after it.
    for (size_t at = 0; at < script.steps.size(); ++at) {
      const Step& step = script.steps[at];
      if (step.kind == StepKind::kIf && std::none_of(script.steps.begin() + static_cast<std::ptrdiff_t>(at), script.steps.end(), [&step](const Step& other) { return other.kind == StepKind::kLabel && other.name == step.name; })) {
        LogWarn("input: the route's \"{}\" has no \"label {}\" after it; nothing is pressed", step.text, step.name);
        script.steps.clear();
        return false;
      }
    }
    script.loaded = true;
    script.doneAt = script.start;
    TheSigns().watching = std::any_of(script.steps.begin(), script.steps.end(), [](const Step& step) { return step.kind == StepKind::kWait || step.kind == StepKind::kList; });
    LogInfo("input: a route of {} steps; the PC's gamepads are not read for this run", script.steps.size());
    return true;
  }
  for (const std::string_view entry : entries) {
    std::optional<Press> press = ReadPress(entry);
    if (!press) {
      LogWarn("input: the script's \"{}\" does not read as <second>:<control>[+<control>][/<seconds held>] (a control a pad's, key_ and a key's name, or mouse_x=, mouse_y= or wheel= and an amount); nothing is pressed", entry);
      script.presses.clear();
      return false;
    }
    script.presses.push_back(std::move(*press));
  }
  std::stable_sort(script.presses.begin(), script.presses.end(), [](const Press& a, const Press& b) { return a.at < b.at; });
  script.loaded = true;
  LogInfo("input: {} scripted presses; the PC's gamepads are not read for this run", script.presses.size());
  return true;
}

bool InputScriptLoaded() {
  return Current().loaded;
}

bool InputScriptWatching() {
  return TheSigns().watching;
}

void InputScriptNote(RouteSign sign, std::string_view what) {
  Signs& signs = TheSigns();
  if (!signs.watching || what.empty()) return;
  const std::lock_guard lock(signs.mutex);
  signs.noting[static_cast<size_t>(sign)].emplace(what);
}

void InputScriptSetShotHook(ShotHook hook) {
  Current().shot = hook;
}

void InputScriptSetOptionHook(OptionHook hook) {
  Current().option = hook;
}

int InputScriptExitCode() {
  return Current().exitCode;
}

PadState InputScriptTick(ScriptedMouse& mouse, std::vector<Key>& keys) {
  PadState pad;
  mouse = {};
  keys.clear();
  Script& script = Current();
  const Ticks now = Now();
  if (script.route) {
    ++script.frame;
    Signs& signs = TheSigns();
    if (signs.watching) {
      const std::lock_guard lock(signs.mutex);
      signs.shown = std::move(signs.noting);
      for (std::unordered_set<std::string>& notes : signs.noting) notes.clear();
    }
    RunRoute(script, now);
  }
  if (script.presses.empty()) return pad;
  const Ticks run = now - script.start;
  // The held presses' mouse due by now, the last of it on the frame a press ends.
  for (Press& press : script.presses) {
    if (press.started) GiveMouse(press, now, mouse);
  }
  // A press is let go of only on a frame after the one that showed it to the game.
  std::erase_if(script.presses, [now](const Press& press) { return press.started && now - *press.started >= press.hold; });
  for (Press& press : script.presses) {
    if (press.at > run) break;
    if (!press.started) {
      press.started = now;
      LogInfo("input: scripted press {}", press.text);
    }
    for (const PadControl control : press.controls) PressControl(pad, control);
    keys.insert(keys.end(), press.keys.begin(), press.keys.end());
    for (size_t button = 0; button < kMouseButtonCount; ++button) mouse.buttons[button] |= press.mouse.buttons[button];
  }
  return pad;
}

}  // namespace detip::native::platform::input
