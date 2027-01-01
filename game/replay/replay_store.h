#pragma once

// replay store, native only: where recordings live and what describes them (docs/native_replay.md). Under the saves
// folder:
//
//   replays/current.txt                   the playthrough a normal run records on into
//   replays/<playthrough>/                 one playthrough, a chain of segments
//     playthrough.json                    its segments in order (written again whenever one changes)
//     index.html                          the browser page: segments, checkpoints with thumbnails, crashes
//     seg_0001/                           one segment: one run of the program
//       segment.json                      how it started, how it ended, its checkpoints
//       frames.rec                        its frames (replay_stream.h)
//       saves.pack                        the saves folder as the run started (the game's own files, replays left out)
//       cp_0001/                          a checkpoint: garden.sav, profile.sav, thumb.png, checkpoint.json
//       crash.txt                         the crash report of a run that crashed
//
// A segment's replay starts the game on a copy of its saves.pack, so every segment replays on its own.

#include <cstdint>
#include <filesystem>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "platform/platform_time.h"

namespace detip::native::replay {

struct replayCheckpointInfo_s {
  std::string name;                 // cp_0001
  uint64_t frame = 0;               // the frame it was taken at the end of
  double seconds = 0.0;             // the segment's play time then
  double playthroughSeconds = 0.0;  // the playthrough's play time then
  std::string reason;               // "timer", "garden", "start"
  bool thumbnail = false;
};

// A mod a segment was played with that can change what the game does (game/modding/modding.h).
struct replayModInfo_s {
  std::string folder;
  std::string version;
  std::string hash;  // of what it has that can
};

struct replaySegmentInfo_s {
  std::string playthrough;
  std::string name;  // seg_0001
  uint32_t number = 0;
  std::string parent;               // the segment this one follows in the chain, empty for the first
  std::string continuedCheckpoint;  // the parent's checkpoint it was continued from after a crash, empty for none
  std::string status;               // "running" while recording, then "ended" or "crashed"
  std::string started;              // the local wall clock as it started, "2026-12-16 14:30:00"
  platform::WallClock wall;         // the game clock's wall clock at its start
  uint64_t randomSeed = 0;          // the seed the game's random bytes (XNetRandom) come from
  std::map<std::string, std::string> settings;  // the PC settings as it started
  // The test options that changed the game (game/debug/debug_options.h), by their names with the dashes ("--compete").
  // A recording made before 2026-12-20 kept only --spawn-pinata, as "spawnPinata", and has optionsComplete false.
  std::map<std::string, std::string> options;
  bool optionsComplete = false;  // every test option that changed the game is in options, and route steps are events
  bool settingsScreenNoted = false;  // the PC settings screen's opening and closing are events (since 2026-12-20)
  bool photosNoted = false;          // what the photo gallery finds in its folder is an event (since 2027-01-01)
  std::string modSet;                 // the identity of its mods, empty for none; segment.json only names mods when there are any
  std::vector<replayModInfo_s> mods;  // in load order
  uint64_t frames = 0;
  double seconds = 0.0;  // play time: the game clock from its first frame to its last
  double playthroughSecondsAtStart = 0.0;
  int64_t crashFrame = -1;
  std::string crashReport;  // the crash report's file in the segment's folder
  std::string log;          // the run's log file
  std::vector<replayCheckpointInfo_s> checkpoints;
};

// The save root the recordings are kept under (the real one, also while a replay plays on a copy).
void replayStoreSetSaveRoot(const std::filesystem::path& saveRoot);
std::filesystem::path replayStoreRoot();
std::filesystem::path replayStorePlaythroughFolder(std::string_view playthrough);
std::filesystem::path replayStoreSegmentFolder(std::string_view playthrough, std::string_view segment);

bool replayStoreReadSegment(const std::filesystem::path& folder, replaySegmentInfo_s& info);
bool replayStoreWriteSegment(const std::filesystem::path& folder, const replaySegmentInfo_s& info);

// The segments of a playthrough, oldest first.
std::vector<replaySegmentInfo_s> replayStoreSegments(std::string_view playthrough);
std::string replayStoreSegmentName(uint32_t number);
std::string replayStoreCheckpointName(uint32_t number);

// A new playthrough's name from the wall clock ("pt_20261216_143000"), and the one normal runs record into.
std::string replayStoreNewPlaythrough(const platform::WallClock& wall);
std::string replayStoreCurrentPlaythrough();
void replayStoreSetCurrentPlaythrough(std::string_view playthrough);

// playthrough.json and index.html written again from the segments' own files.
void replayStoreWriteIndex(std::string_view playthrough);

// A local date and time of a wall clock, "2026-12-16 14:30:00".
std::string replayStoreWallText(const platform::WallClock& wall);

// A folder's files packed into one block (deflated), every name relative to the folder with forward slashes, the
// folders named in `skip` (at the top) and the files that are only beside a save (platform_save_file.h) left out; and
// unpacked into a folder.
std::vector<uint8_t> replayPackFolder(const std::filesystem::path& folder, std::span<const std::string_view> skip);
bool replayUnpackFolder(std::span<const uint8_t> pack, const std::filesystem::path& folder);
// How many files a pack holds (0 for none or a broken one).
uint32_t replayPackCount(std::span<const uint8_t> pack);

}  // namespace detip::native::replay
