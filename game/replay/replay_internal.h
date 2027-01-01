#pragma once

// replay internal, native only: what the replay's parts share (replay.h): the recording's checkpoints
// (replay_checkpoint.cpp), the screen that offers to go on after a crash (replay_screen.cpp), and the runs of copies of
// the program for a whole playthrough and for the layout comparison (replay_runs.cpp).

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "game/replay/replay.h"
#include "game/replay/replay_store.h"

namespace detip::native::replay::detail {

// What a pack of the saves leaves out of the save root: the recordings, which live under it.
inline constexpr std::string_view kPackSkip[] = {"replays"};

// ---------------------------------------------------------------------------------------------------------------------
// The run's own (replay_main.cpp)
// ---------------------------------------------------------------------------------------------------------------------

const replayOptions_s& Options();
// The real save root, which the recordings live under, also while a replay plays on a copy.
const std::filesystem::path& RealSaveRoot();
// The segment this run records, null when it does not.
const replaySegmentInfo_s* RecordingSegment();
// This run's segment dropped at once and its recording stopped: a continuation starts in its place.
void Abandon();

// ---------------------------------------------------------------------------------------------------------------------
// Checkpoints (replay_checkpoint.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// What a checkpoint keeps of the game: the garden's and the profile's save files as the game writes them (its file
// header, then its save data), and where they belong in the save root, by the path from it.
struct CheckpointSaves {
  std::vector<uint8_t> garden;
  std::vector<uint8_t> profile;
  std::string gardenFile;   // "<xuid>/<title>/00000001/pinsav1_<a>_<b>/save.txt", empty when the garden has no content
  std::string profileFile;  // "<xuid>/<title>/00000001/pinpro/profile.txt", empty without one
};

// Whether a garden of the player's own is being played (the title's garden has no save content of its own).
bool CheckpointGardenPlayed();
// Whether a checkpoint can be taken now: no save or load runs and the game itself could save the garden to memory
// (meCanSaveGardenToMemory). Dialogs, alerts and the story intro hold it back for a while.
bool CheckpointCanSave();
// The game's saves taken now (the game's save serialiser, to memory; replay_checkpoint.cpp). A replay takes them at the
// same frames as its recording did, as taking them is part of what the game did. False when they could not be.
bool CheckpointTake(CheckpointSaves& saves);
// A checkpoint's files written into its folder: the saves, deflated, then checkpoint.json, so a folder with that file is
// a whole checkpoint. False (logged) when one could not be written. It takes a while: the recording's writer runs it.
bool CheckpointWrite(const std::filesystem::path& folder, const CheckpointSaves& saves, const replayCheckpointInfo_s& info);
// A checkpoint's saves read back, and put in the save root over the game's own. First every save there is now is kept in
// the checkpoint's folder (replaced_saves.pack, then replaced_saves_2.pack and so on, never written over): going back to
// an earlier profile also forgets the gardens made since, not only the garden the checkpoint is of. False when the
// checkpoint has nothing to restore or the present saves could not be kept; then nothing was changed.
bool CheckpointRead(const std::filesystem::path& folder, CheckpointSaves& saves);
bool CheckpointRestore(const std::filesystem::path& folder, const std::filesystem::path& saveRoot);
// The garden a checkpoint is of, by the name of its save's content folder ("pinsav1_<a>_<b>"), read from checkpoint.json
// alone; empty when it names none.
std::string CheckpointGardenContent(const std::filesystem::path& folder);

// ---------------------------------------------------------------------------------------------------------------------
// The continuation screen (replay_screen.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// A crashed segment of the playthrough this run records into, offered on the screen as the run starts (replayScreenFrame
// runs it).
void ScreenOffer(const replaySegmentInfo_s& crashed);
bool ScreenIsOpen();

// ---------------------------------------------------------------------------------------------------------------------
// Runs of copies of the program (replay_runs.cpp)
// ---------------------------------------------------------------------------------------------------------------------

// The segments a --replay of a playthrough plays, each in a copy of the program, one after another. The exit code.
int32_t RunChain(const replayOptions_s& options, const std::string& playthrough, const std::vector<std::string>& segments);
// The --replay-compare: a segment replayed plainly and with the pointer debug's layout, their fingerprints compared,
// and the objects of the first frame that differs dumped and compared. The exit code.
int32_t RunCompare(const replayOptions_s& options);

// A trace file's frames (--replay-trace): each frame's number, its systems' fingerprints and its objects.
struct TraceFrame {
  uint64_t frame = 0;
  std::vector<uint32_t> systems;
  uint32_t objects = 0;
};
bool ReadTrace(const std::filesystem::path& file, std::vector<TraceFrame>& frames);

}  // namespace detip::native::replay::detail
