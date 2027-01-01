// replay runs, native only: replays that run copies of the program (replay_internal.h): a whole playthrough played
// segment by segment, and the layout comparison (docs/native_replay.md, Layout comparison).
//
// Each copy is the program itself started with the same command line, less the options this part sets for it, plus
// --replay naming its segment and a log of its own; the copies run one at a time, hidden or not as the command line
// says.

#include <algorithm>
#include <format>
#include <fstream>

#include "game/replay/replay_fingerprint.h"
#include "game/replay/replay_internal.h"
#include "game/replay/replay_stream.h"
#include "platform/platform.h"

namespace detip::native::replay::detail {

namespace {

// The options a copy is given by this part rather than taken from the command line, each with its value.
constexpr std::string_view kOwnOptions[] = {"--replay", "--replay-compare", "--replay-layout", "--replay-trace", "--replay-dump", "--replay-stop", "--log", "--pointer-debug", "--replay-continue"};

// The command line for a copy: this program, the options given less this part's own, then `extra`.
std::vector<std::string> CopyArguments(const replayOptions_s& options, const std::vector<std::string>& extra) {
  std::vector<std::string> arguments = {platform::RestartPath().string()};
  for (size_t i = 1; i < options.arguments.size(); ++i) {
    const std::string& argument = options.arguments[i];
    if (std::find(std::begin(kOwnOptions), std::end(kOwnOptions), argument) != std::end(kOwnOptions)) {
      ++i;
      continue;
    }
    arguments.push_back(argument);
  }
  arguments.insert(arguments.end(), extra.begin(), extra.end());
  return arguments;
}

// Where a part's files go: beside this run's log.
std::filesystem::path OutputFolder(std::string_view name) {
  std::filesystem::path log = platform::LogFilePath();
  const std::filesystem::path folder = (log.empty() ? platform::PlayerFolder() : log.parent_path()) / name;
  platform::CreateDirectories(folder);
  return folder;
}

std::string ExitText(int32_t code) {
  switch (code) {
    case 0: return "matched the recording on every frame";
    case 5: return "crashed";
    case 6: return "differed from the recording";
    case kExitOtherMods: return "needs the mods it was recorded with";
    default: return std::format("ended with exit code {}", code);
  }
}

std::vector<std::string> ReadLines(const std::filesystem::path& file) {
  std::vector<std::string> lines;
  std::ifstream in(file);
  for (std::string line; std::getline(in, line);) {
    lines.push_back(line);
  }
  return lines;
}

// The first frame two traces' fingerprints differ on, of the frames both have, and which systems; -1 when they agree.
struct TraceDifference {
  int64_t frame = -1;
  std::string what;
};

TraceDifference FirstDifference(const std::vector<TraceFrame>& a, const std::vector<TraceFrame>& b) {
  const size_t common = std::min(a.size(), b.size());
  for (size_t i = 0; i < common; ++i) {
    std::string systems;
    for (size_t s = 0; s < std::min(a[i].systems.size(), b[i].systems.size()); ++s) {
      if (a[i].systems[s] != b[i].systems[s]) {
        systems += systems.empty() ? "" : ", ";
        systems += FingerprintSystemName(static_cast<FingerprintSystem>(s));
      }
    }
    if (!systems.empty()) {
      return {static_cast<int64_t>(a[i].frame), std::format("the systems {} differ ({} objects plainly, {} laid out)", systems, a[i].objects, b[i].objects)};
    }
  }
  return {};
}

}  // namespace

bool ReadTrace(const std::filesystem::path& file, std::vector<TraceFrame>& frames) {
  frames.clear();
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(file, bytes)) {
    return false;
  }
  ByteReader in(bytes);
  while (!in.AtEnd()) {
    TraceFrame frame;
    frame.frame = in.U64();
    frame.objects = in.U32();
    frame.systems.resize(in.U32());
    for (uint32_t& system : frame.systems) system = in.U32();
    if (in.Failed()) {
      break;  // a crash cut the last frame short
    }
    frames.push_back(std::move(frame));
  }
  return true;
}

int32_t RunChain(const replayOptions_s& options, const std::string& playthrough, const std::vector<std::string>& segments) {
  const std::filesystem::path folder = OutputFolder("replay_" + playthrough);
  platform::LogInfo("replay: the playthrough {} is {} segments, each replayed in a copy of the program; their logs in {}", playthrough, segments.size(), folder.string());
  int32_t worst = 0;
  for (const std::string& segment : segments) {
    const std::vector<std::string> arguments = CopyArguments(options, {"--replay", std::format("{}/{}", playthrough, segment), "--log", (folder / (segment + ".log")).string()});
    const int32_t code = platform::RunProcess(arguments);
    platform::LogInfo("replay: {} {}", segment, ExitText(code));
    worst = std::max(worst, code);
  }
  return worst;
}

int32_t RunCompare(const replayOptions_s& options) {
  const std::string& target = options.compare;
  std::string name = target;
  std::replace(name.begin(), name.end(), '/', '_');
  const std::filesystem::path folder = OutputFolder("compare_" + name);
  const std::vector<std::string> layout = {"--pointer-debug", options.compareLayout};
  platform::LogInfo("replay: comparing {} replayed plainly and with --pointer-debug {}; their logs, traces and dumps in {}", target, options.compareLayout, folder.string());

  const auto run = [&](std::string_view part, bool laidOut, std::vector<std::string> extra) {
    std::vector<std::string> own = {"--replay", target, "--log", (folder / std::format("{}.log", part)).string(), "--replay-trace", (folder / std::format("{}.trace", part)).string()};
    own.insert(own.end(), extra.begin(), extra.end());
    if (laidOut) {
      own.insert(own.end(), layout.begin(), layout.end());
    }
    const int32_t code = platform::RunProcess(CopyArguments(options, own));
    platform::LogInfo("replay: the {} replay {}", laidOut ? "laid out" : "plain", ExitText(code));
    return code;
  };
  const int32_t plainCode = run("plain", false, {});
  const int32_t laidOutCode = run("laidout", true, {});
  std::vector<TraceFrame> plain;
  std::vector<TraceFrame> laidOut;
  ReadTrace(folder / "plain.trace", plain);
  ReadTrace(folder / "laidout.trace", laidOut);
  // A crash ends a trace: the crash's frame is the one after its last fingerprint (none at all: during the boot).
  const auto ending = [](const std::vector<TraceFrame>& trace, int32_t code) {
    const std::string at = trace.empty() ? std::string("during the boot, before its first frame") : std::format("in frame {}, after its last fingerprint (frame {})", trace.back().frame + 1, trace.back().frame);
    return code == platform::kCrashExitCode ? "crashed " + at : std::format("ended after {} frames ({})", trace.size(), ExitText(code));
  };
  const TraceDifference difference = FirstDifference(plain, laidOut);
  if (difference.frame < 0) {
    const size_t common = std::min(plain.size(), laidOut.size());
    if (plain.size() == laidOut.size() && plainCode == laidOutCode) {
      platform::LogInfo("replay: the two layouts agree on all {} frames and end alike", common);
      return 0;
    }
    platform::LogWarn("replay: the two layouts agree on all {} frames both played; the plain replay {}, the laid out one {} (their logs and crash reports in {})", common, ending(plain, plainCode), ending(laidOut, laidOutCode), folder.string());
    return 7;
  }
  platform::LogWarn("replay: the layouts differ first at frame {}: {}", difference.frame, difference.what);

  // Each replayed again up to that frame, its objects dumped there, and the dumps compared line by line.
  const std::string frame = std::to_string(difference.frame);
  run("plain_dump", false, {"--replay-dump", frame, "--replay-stop", frame});
  run("laidout_dump", true, {"--replay-dump", frame, "--replay-stop", frame});
  const std::vector<std::string> a = ReadLines(folder / std::format("plain_dump.frame{}.txt", frame));
  const std::vector<std::string> b = ReadLines(folder / std::format("laidout_dump.frame{}.txt", frame));
  uint32_t shown = 0;
  for (size_t i = 0; i < std::max(a.size(), b.size()) && shown < 12; ++i) {
    const std::string& left = i < a.size() ? a[i] : std::string("(none)");
    const std::string& right = i < b.size() ? b[i] : std::string("(none)");
    if (left != right) {
      platform::LogWarn("replay: frame {} plainly:   {}", frame, left);
      platform::LogWarn("replay: frame {} laid out:  {}", frame, right);
      ++shown;
    }
  }
  if (shown == 0) {
    platform::LogWarn("replay: the dumps of frame {} agree line by line; what differs is not in them (the frame's fingerprints hash the same values)", frame);
  }
  return 7;
}

}  // namespace detip::native::replay::detail
