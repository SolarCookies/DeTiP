// The xcuelist loader: a sound project of the game (aid_xcuelist_pinata_default, aid_xcuelist_pinata_loc_speech),
// installed in content/audio/project.json by the installer's audio converter (install/audio, docs/native_install.md
// 2.6, docs/native_audio.md 5.1), built back into the records fwaudio reads it as. audioMainInit and
// meAudioMainLoadSpeechCueList (game/audio/audio_main.cpp) open the asset and hand it to audioLoad as an
// audioDatabaseProject_s (lib/fwaudio/bank_types.h), which reads, once, while it makes its banks:
//
//   audioDatabaseProject_s    the XGS (its size and bytes), the wave banks, the sound banks
//   audioDatabaseWavebank_s   per wave bank: name, file name (the hex of its aid), id, streaming, compressed
//   audioDatabaseSoundbank_s  per sound bank: the XSB (its size and bytes), name, id, its cue records
//   audioDatabaseCue_s        per cue, fwaudio's own record (the json's "fw" part with the cue's name, id string and
//                             token): required wave banks by id, distances, category, priority, loop count, channels,
//                             interactive settings, loudness, radius, speaker bleed, channel volumes, slider names, the
//                             distance curve, ducks (audioDatabaseDuck_s, cueinfo_types.h), special effect and flags
//
// all in one block, host order, laid out as the guest's relocated .data held them: every string a pointer to its text
// (an empty string too, never null, as in the pack), every empty list a null pointer with a count of 0, as in the pack.
// The records come in the pack's order: the projects' wave banks and sound banks as listed, and each sound bank's cue
// records in fwaudio's own order ("fwCueOrder", the indices of the json's cues, which are in XACT's order).
//
// The XGS and the XSBs are not installed: the cue engine (cue) reads the same settings, sounds and cues from the
// json itself. fwaudio only copies the two blocks (AudioSystem_c::InitXACT, the AudioSoundbank_c constructor) and never
// reads the copies, but it refuses a project with no XGS; so the loader gives each block at its original size
// ("xgsBytes", "xsbBytes"), cleared, and fwaudio's allocations are the guest's.
//
// Two fields keep a raw word the json writes in another form: "interactive" is the record's word at +0x28, whose first
// byte (big endian) is the interactive flag and the rest padding; "loudness" is written as the float of the word at
// +0x34, which the record reads as an int32, so the loader takes the float's bits.

#include <bit>
#include <cstring>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "lib/fwaudio/bank_types.h"
#include "lib/fwaudio/cueinfo_types.h"

namespace detip::native::assets {

namespace {

using json = nlohmann::json;
using fwaudio::audioDatabaseCue_s;
using fwaudio::audioDatabaseDuck_s;
using fwaudio::audioDatabaseProject_s;
using fwaudio::audioDatabaseSoundbank_s;
using fwaudio::audioDatabaseWavebank_s;

constexpr uint32_t kSpeakerBleedWords = sizeof(audioDatabaseCue_s::speakerBleed) / sizeof(uint32_t);
constexpr uint32_t kChannelVolumes = sizeof(audioDatabaseCue_s::channelVolumes) / sizeof(uint32_t);
constexpr uint32_t kSpecialEffectWords = sizeof(audioDatabaseCue_s::specialEffect) / sizeof(uint32_t);

// The block the records are laid out in, bump allocated. It is used twice over the same json: first with no memory, to
// measure (every allocation gives null and nothing is written), then on a block of the measured size, to fill. The
// builder makes each record as a local value and stores it with Put, so the measuring pass never writes.
class Block {
 public:
  explicit Block(uint8_t* base = nullptr) : base_(base) {}

  size_t size() const { return used_; }

  // Room for count T, aligned for T; null when measuring.
  template <typename T>
  T* Take(size_t count) {
    used_ = (used_ + alignof(T) - 1) & ~(alignof(T) - 1);
    T* at = base_ != nullptr ? reinterpret_cast<T*>(base_ + used_) : nullptr;
    used_ += sizeof(T) * count;
    return at;
  }

  template <typename T>
  void Put(T* array, size_t index, const T& value) {
    if (array != nullptr) {
      array[index] = value;
    }
  }

  // A NUL ended copy of the text (an empty text too: the pack points every string at its text).
  const char* Text(std::string_view text) {
    char* at = Take<char>(text.size() + 1);
    if (at != nullptr) {
      std::memcpy(at, text.data(), text.size());
      at[text.size()] = 0;
    }
    return at;
  }

  // The values of a json array of T; null for an empty array, as the pack has it.
  template <typename T>
  const T* Values(const json& list) {
    if (list.empty()) {
      return nullptr;
    }
    T* at = Take<T>(list.size());
    for (size_t i = 0; i < list.size(); ++i) {
      Put(at, i, list.at(i).get<T>());
    }
    return at;
  }

  // A cleared block of bytes (the block is cleared when allocated).
  const void* Cleared(size_t bytes) { return Take<uint8_t>(bytes); }

 private:
  uint8_t* base_ = nullptr;
  size_t used_ = 0;
};

const char* Text(Block& block, const json& value) {
  return block.Text(value.get_ref<const std::string&>());
}

// Words of a json array into a fixed array of the record, host order.
void Words(const json& list, uint32_t count, void* out) {
  if (list.size() != count) {
    throw std::out_of_range("a word list of the wrong length");
  }
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t word = list.at(i).get<uint32_t>();
    std::memcpy(static_cast<uint8_t*>(out) + i * sizeof(uint32_t), &word, sizeof(word));
  }
}

// fwaudio's record of one cue, from the json's cue and its "fw" part.
audioDatabaseCue_s Cue(Block& block, const json& cue) {
  const json& fw = cue.at("fw");
  audioDatabaseCue_s record{};
  record.name = Text(block, cue.at("name"));
  record.idString = Text(block, cue.at("idString"));
  record.id = cue.at("token").get<uint32_t>();

  const json& required = fw.at("requiredWaveBanks");
  record.numRequiredWavebanks = static_cast<uint16_t>(required.size());
  record.requiredWavebanks = block.Values<uint32_t>(required);
  record.minDist = fw.at("minDistance").get<float>();
  record.maxDist = fw.at("maxDistance").get<float>();
  record.category = Text(block, fw.at("category"));
  record.priority = fw.at("priority").get<uint32_t>();
  record.loopCount = fw.at("loopCount").get<uint16_t>();
  record.channelNum = fw.at("channels").get<uint16_t>();

  const uint32_t interactive = fw.at("interactive").get<uint32_t>();
  record.interactive = static_cast<uint8_t>(interactive >> 24);
  record.pad_29[0] = static_cast<uint8_t>(interactive >> 16);
  record.pad_29[1] = static_cast<uint8_t>(interactive >> 8);
  record.pad_29[2] = static_cast<uint8_t>(interactive);
  record.interactiveValue = fw.at("interactiveValue").get<float>();
  record.interactiveVar = Text(block, fw.at("interactiveVariable"));
  record.loudness = std::bit_cast<int32_t>(fw.at("loudness").get<float>());
  record.radius = fw.at("radius").get<float>();
  Words(fw.at("speakerBleed"), kSpeakerBleedWords, record.speakerBleed);
  Words(fw.at("channelVolumes"), kChannelVolumes, record.channelVolumes);

  const json& sliders = fw.at("sliders");
  record.slidersNum = static_cast<uint32_t>(sliders.size());
  if (!sliders.empty()) {
    Ptr<const char>* names = block.Take<Ptr<const char>>(sliders.size());
    for (size_t i = 0; i < sliders.size(); ++i) {
      block.Put(names, i, Ptr<const char>(Text(block, sliders.at(i))));
    }
    record.sliders = names;
  }

  const json& curve = fw.at("distanceCurve");
  record.distCurvePointsNum = static_cast<uint32_t>(curve.size());
  if (!curve.empty()) {
    float* points = block.Take<float>(curve.size() * 2);
    for (size_t i = 0; i < curve.size(); ++i) {
      block.Put(points, i * 2, curve.at(i).at(0).get<float>());
      block.Put(points, i * 2 + 1, curve.at(i).at(1).get<float>());
    }
    record.distCurvePoints = points;
  }

  const json& ducks = fw.at("ducks");
  record.numDucks = static_cast<uint32_t>(ducks.size());
  if (!ducks.empty()) {
    audioDatabaseDuck_s* list = block.Take<audioDatabaseDuck_s>(ducks.size());
    for (size_t i = 0; i < ducks.size(); ++i) {
      const json& duck = ducks.at(i);
      audioDatabaseDuck_s entry{};
      entry.category = Text(block, duck.at("category"));
      entry.volume = duck.at("volume").get<float>();
      entry.fadeIn = duck.at("fadeIn").get<float>();
      entry.fadeOut = duck.at("fadeOut").get<float>();
      block.Put(list, i, entry);
    }
    record.ducks = list;
  }

  Words(fw.at("specialEffect"), kSpecialEffectWords, record.specialEffect);
  record.flags = fw.at("flags").get<uint32_t>();
  return record;
}

// The cues of a sound bank fwaudio has records of, in its order: "fwCueOrder", or (a project written by hand) every
// cue with an "fw" part in the json's order.
std::vector<const json*> RecordCues(const json& bank) {
  const json& cues = bank.at("cues");
  std::vector<const json*> order;
  if (bank.contains("fwCueOrder")) {
    for (const json& index : bank.at("fwCueOrder")) {
      order.push_back(&cues.at(index.get<size_t>()));
    }
    return order;
  }
  for (const json& cue : cues) {
    if (cue.contains("fw")) {
      order.push_back(&cue);
    }
  }
  return order;
}

audioDatabaseSoundbank_s Soundbank(Block& block, const json& bank) {
  audioDatabaseSoundbank_s record{};
  record.xsbSize = bank.at("xsbBytes").get<uint32_t>();
  record.xsbData = block.Cleared(record.xsbSize);
  record.name = Text(block, bank.at("name"));
  record.id = bank.at("id").get<uint32_t>();
  const std::vector<const json*> cues = RecordCues(bank);
  record.numCues = static_cast<uint32_t>(cues.size());
  if (!cues.empty()) {
    audioDatabaseCue_s* list = block.Take<audioDatabaseCue_s>(cues.size());
    for (size_t i = 0; i < cues.size(); ++i) {
      block.Put(list, i, Cue(block, *cues[i]));
    }
    record.cues = list;
  }
  return record;
}

// The whole project, the project record first (at the block's start).
void Build(Block& block, const json& project) {
  audioDatabaseProject_s* out = block.Take<audioDatabaseProject_s>(1);
  audioDatabaseProject_s record{};
  record.xgsSize = project.at("xgsBytes").get<uint32_t>();
  record.xgsData = block.Cleared(record.xgsSize);

  const json& waveBanks = project.at("waveBanks");
  record.numWavebanks = static_cast<uint32_t>(waveBanks.size());
  if (!waveBanks.empty()) {
    audioDatabaseWavebank_s* list = block.Take<audioDatabaseWavebank_s>(waveBanks.size());
    for (size_t i = 0; i < waveBanks.size(); ++i) {
      const json& bank = waveBanks.at(i);
      audioDatabaseWavebank_s entry{};
      entry.name = Text(block, bank.at("name"));
      entry.filename = Text(block, bank.at("file"));
      entry.id = bank.at("id").get<uint32_t>();
      entry.isStreaming = bank.at("streaming").get<bool>() ? 1 : 0;
      entry.isCompressed = bank.at("compressed").get<bool>() ? 1 : 0;
      block.Put(list, i, entry);
    }
    record.wavebanks = list;
  }

  const json& soundBanks = project.at("soundBanks");
  record.numSoundbanks = static_cast<uint32_t>(soundBanks.size());
  if (!soundBanks.empty()) {
    audioDatabaseSoundbank_s* list = block.Take<audioDatabaseSoundbank_s>(soundBanks.size());
    for (size_t i = 0; i < soundBanks.size(); ++i) {
      block.Put(list, i, Soundbank(block, soundBanks.at(i)));
    }
    record.soundbanks = list;
  }
  block.Put(out, 0, record);
}

bool Load(const LoadRequest& request, Loaded& out, std::string* problem) {
  const ContentBytes content = request.Read(problem);
  if (!content) {
    return false;
  }
  const json document = json::parse(content.Text(), nullptr, false);
  if (document.is_discarded() || !document.is_object() || !document.contains("projects") || !document["projects"].is_array()) {
    *problem = request.file.string() + " is not the audio project (no projects)";
    return false;
  }
  const json* project = nullptr;
  for (const json& candidate : document["projects"]) {
    if (candidate.is_object() && candidate.value("aid", std::string()) == request.row.SourceName()) {
      project = &candidate;
    }
  }
  if (project == nullptr) {
    *problem = request.file.string() + " has no project " + request.row.name;
    return false;
  }

  // Measured first, so a json missing a field is refused before anything is allocated; the fill then walks the same
  // json the same way.
  size_t size = 0;
  try {
    Block measure;
    Build(measure, *project);
    size = measure.size();
  } catch (const std::exception& error) {
    *problem = request.row.name + " in " + request.file.string() + ": " + error.what();
    return false;
  }
  uint8_t* const base = static_cast<uint8_t*>(AllocateCleared(size));
  if (base == nullptr) {
    *problem = "out of memory";
    return false;
  }
  Block fill(base);
  Build(fill, *project);
  out.kind = kKindRecords;
  out.data = base;
  out.dataSize = static_cast<uint32_t>(size);
  return true;
}

}  // namespace

extern const Loader kLoaderXcuelist;
const Loader kLoaderXcuelist{
    .type = "xcuelist",
    .load = Load,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
