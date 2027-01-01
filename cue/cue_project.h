#pragma once

// The installed sound project (docs/native_audio.md 5): content/audio/project.json and the wave bank json beside it,
// read into plain structs the cue engine plays from. Everything is by index: a sound bank's wave banks are indices into
// the project's wave banks (both xcuelists' together), a cue names its sounds by their index in its bank, a sound its
// RPC curves by their index in the globals.
//
// Units are XACT's own, as the runtime reads them (docs/native_audio.md 4.3): volumes are XACT volume bytes (cue_xact.h
// turns them into gains), pitches cents, times milliseconds.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace detip::native::cue {

inline constexpr uint16_t kNone16 = 0xFFFF;
inline constexpr uint8_t kLoopForever = 255;
inline constexpr uint8_t kNoInstanceLimit = 255;

// RPC parameters (an RPC curve's "parameter").
inline constexpr uint16_t kParameterVolume = 0;
inline constexpr uint16_t kParameterPitch = 1;
inline constexpr uint16_t kParameterReverbSend = 2;

// The variables XACT keeps itself, by their index in the XGS.
inline constexpr uint16_t kVariableNumCueInstances = 0;
inline constexpr uint16_t kVariableAttackTime = 1;
inline constexpr uint16_t kVariableReleaseTime = 2;

// The flags of a play wave event.
inline constexpr uint8_t kWaveBreakLoopOnRelease = 0x01;
inline constexpr uint8_t kWaveUseSpeakerPosition = 0x02;
inline constexpr uint8_t kWaveUseCentreSpeaker = 0x04;
inline constexpr uint8_t kWaveNewSpeakerPositionOnLoop = 0x08;

// Variation selection modes, of cue variation tables and of track variations.
enum class VariationMode : uint8_t { kOrdered = 0, kOrderedFromRandom = 1, kRandom = 2, kRandomNoImmediateRepeat = 3, kShuffle = 4 };

struct CurvePoint {
  float x = 0.0f;
  float y = 0.0f;
  uint8_t shape = 0;  // of the segment from this point on: 0 linear, 1 and 2 eased, 3 sine
};

struct RpcCurve {
  uint16_t variable = 0;
  uint16_t parameter = 0;
  std::vector<CurvePoint> points;
};

struct Category {
  std::string name;
  int32_t parent = -1;
  uint8_t volume = 0;  // XACT volume byte
  uint8_t instanceLimit = kNoInstanceLimit;
  uint8_t limitBehaviour = 0;
  uint16_t fadeInMs = 0;
  uint16_t fadeOutMs = 0;
  uint8_t visibility = 0;
};

struct Variable {
  std::string name;
  uint8_t flags = 0;
  bool perCue = false;
  float initial = 0.0f;
  float min = 0.0f;
  float max = 0.0f;
};

// A wave a play event may play: the sound bank's wave bank (an index into SoundBank::waveBanks) and the entry.
struct WaveChoice {
  uint16_t bank = 0;
  uint16_t entry = 0;
  uint8_t weightMin = 0;
  uint8_t weightMax = 255;
};

// The random pitch and volume of a play event (docs/native_audio.md 4.3): ranges in cents and volume bytes, and the
// flags: 0x40 pitch on, 0x10 a new pitch each loop, bits 2 and 3 the pitch operation; 0x80 volume on, 0x20 a new
// volume each loop, bits 0 and 1 the volume operation (0 replace, 1 add, 2 subtract, 3 scale).
struct EffectVariation {
  int16_t pitchMin = 0;
  int16_t pitchMax = 0;
  uint8_t volumeMin = 0;
  uint8_t volumeMax = 0;
  uint8_t flags = 0;

  bool PitchOn() const { return (flags & 0x40) != 0; }
  bool PitchEachLoop() const { return (flags & 0x10) != 0; }
  uint8_t PitchOperation() const { return (flags >> 2) & 3; }
  bool VolumeOn() const { return (flags & 0x80) != 0; }
  bool VolumeEachLoop() const { return (flags & 0x20) != 0; }
  uint8_t VolumeOperation() const { return flags & 3; }
};

// A play wave event: one wave or a choice of them, when it starts, how it loops, and its random pitch and volume.
struct PlayEvent {
  uint8_t type = 1;  // 1 a wave, 3 a choice, 4 a wave with an effect variation, 6 a choice with one
  uint32_t timeMs = 0;
  uint8_t timeFlags = 0;
  uint16_t randomMs = 0;
  uint8_t flags = 0;  // kWave*
  uint8_t loopCount = 0;  // 0 none, n the region repeats n times, kLoopForever
  uint16_t angle = 0;     // hundredths of a degree
  uint16_t arc = 0;
  std::vector<WaveChoice> waves;
  bool hasVariation = false;
  VariationMode mode = VariationMode::kOrdered;
  bool newWaveOnLoop = false;
  std::optional<EffectVariation> effect;
};

struct Track {
  uint8_t volume = 0;
  bool unitVolume = false;  // a simple sound's one track, whose volume is exactly 1
  std::vector<uint16_t> rpcs;
  std::vector<PlayEvent> events;
};

struct SoundDef {
  uint16_t category = 0;
  uint8_t volume = 0;
  int16_t pitch = 0;
  uint8_t priority = 0;
  std::vector<uint16_t> rpcs;
  std::vector<Track> tracks;  // a simple sound gets one track with one play event
};

struct CueVariationEntry {
  uint32_t sound = 0;
  uint8_t weightMin = 0;
  uint8_t weightMax = 0;
};

struct Duck {
  std::string category;
  float volume = 1.0f;
  float fadeIn = 0.0f;
  float fadeOut = 0.0f;
};

// fwaudio's record of a cue (audioDatabaseCue), for the converted fwaudio.
struct FwCue {
  std::vector<uint32_t> requiredWaveBanks;
  float minDistance = 0.0f;
  float maxDistance = 0.0f;
  std::string category;
  uint32_t priority = 0;
  uint16_t loopCount = 0;
  uint16_t channels = 1;
  uint32_t interactive = 0;
  float interactiveValue = 0.0f;
  std::string interactiveVariable;
  float loudness = 0.0f;
  float radius = 0.0f;
  std::vector<uint32_t> speakerBleed;
  std::vector<uint32_t> channelVolumes;
  std::vector<std::string> sliders;
  std::vector<std::pair<float, float>> distanceCurve;
  std::vector<Duck> ducks;
  std::vector<uint32_t> specialEffect;
  uint32_t flags = 0;
};

struct CueDef {
  std::string name;
  std::string idString;
  uint32_t token = 0;
  int32_t sound = -1;  // the one sound, or -1 for a variation table
  VariationMode mode = VariationMode::kOrdered;
  std::vector<CueVariationEntry> variation;
  uint8_t instanceLimit = kNoInstanceLimit;
  uint8_t limitBehaviour = 0;
  uint16_t fadeInMs = 0;
  uint16_t fadeOutMs = 0;
  FwCue fw;
};

struct SoundBank {
  std::string name;
  std::string project;  // the xcuelist's aid name
  uint32_t id = 0;
  std::vector<uint32_t> waveBanks;  // into Project::waveBanks
  std::vector<SoundDef> sounds;
  std::vector<CueDef> cues;
  std::unordered_map<std::string, uint16_t> cueByName;
};

struct WaveBankDef {
  std::string name;
  std::string file;
  std::string project;
  uint32_t id = 0;
  bool streaming = false;
  bool compressed = false;
  bool localized = false;
};

// One wave of an installed bank (its bank json's entry).
struct WaveEntry {
  std::filesystem::path file;  // absolute
  uint32_t rate = 0;
  uint32_t channels = 0;
  uint32_t frames = 0;
  uint32_t loopStart = 0;
  uint32_t loopLength = 0;
  bool missing = false;
};

struct InstalledWaveBank {
  bool missing = false;
  std::vector<WaveEntry> entries;
};

// A cue by its sound bank and its index there.
struct CueRef {
  uint16_t soundBank = 0;
  uint16_t cue = 0;
};

struct Project {
  std::filesystem::path folder;  // content/audio
  std::vector<std::string> languages;
  std::vector<Category> categories;
  std::vector<Variable> variables;
  std::vector<RpcCurve> curves;
  std::vector<WaveBankDef> waveBanks;
  std::vector<SoundBank> soundBanks;
  std::unordered_map<uint32_t, CueRef> cueByToken;
  std::unordered_map<std::string, uint32_t> waveBankByName;
  std::unordered_map<std::string, uint16_t> soundBankByName;
  std::unordered_map<std::string, uint16_t> categoryByName;
};

// Gives an installed file's text, or none with `why`. The program has one that knows the files already in memory
// (EngineOptions::readFile); ReadFileFromDisk is for the checks and tools.
using FileReader = std::function<std::optional<std::string>(const std::filesystem::path& file, std::string* why)>;
std::optional<std::string> ReadFileFromDisk(const std::filesystem::path& file, std::string* why);

// Reads content/audio/project.json. None, with `why`, when it is missing or not a project of this format.
std::optional<Project> LoadProject(const std::filesystem::path& audioFolder, std::string* why, const FileReader& readFile = ReadFileFromDisk);

// Reads a wave bank's json: audio/banks/<name>.json, or audio/banks/<name>/<language>.json for the localised bank.
std::optional<InstalledWaveBank> LoadWaveBank(const Project& project, const WaveBankDef& bank, const std::string& language, std::string* why, const FileReader& readFile = ReadFileFromDisk);

// The token of a cue name, as the game makes it (docs/re/audio.md 3): the CRC32 register over the upper case name
// without an XACT_CUE_ or XACT_SOUNDBANK_ prefix, started at 0xFFFFFFFF and not inverted at the end.
uint32_t CueToken(std::string_view name);

}  // namespace detip::native::cue
