#include "install/audio/xact_project.h"

#include <cstring>
#include <format>
#include <map>
#include <unordered_map>

namespace detip::install::audio {

namespace {

using json = nlohmann::json;

// A bounded big endian reader over one XGS or XSB. A read past the end gives 0 and marks the reader failed, so a
// parse runs to its end and is judged once.
class Reader {
 public:
  explicit Reader(std::span<const uint8_t> bytes) : bytes_(bytes) {}

  bool ok() const { return ok_; }
  size_t size() const { return bytes_.size(); }
  bool Has(uint64_t at, uint64_t count) const { return at <= bytes_.size() && count <= bytes_.size() - at; }

  uint8_t U8(uint64_t at) { return Has(at, 1) ? bytes_[at] : Fail<uint8_t>(); }
  uint16_t U16(uint64_t at) { return Has(at, 2) ? LoadBigU16(bytes_.data() + at) : Fail<uint16_t>(); }
  int16_t I16(uint64_t at) { return int16_t(U16(at)); }
  uint32_t U32(uint64_t at) { return Has(at, 4) ? LoadBigU32(bytes_.data() + at) : Fail<uint32_t>(); }
  float F32(uint64_t at) { return Has(at, 4) ? LoadBigF32(bytes_.data() + at) : Fail<float>(); }
  std::string Text(uint64_t at, size_t most) {
    if (!Has(at, 1)) return Fail<std::string>();
    const char* start = reinterpret_cast<const char*>(bytes_.data() + at);
    return std::string(start, strnlen(start, std::min<size_t>(most, bytes_.size() - at)));
  }

 private:
  template <typename T>
  T Fail() {
    ok_ = false;
    return T{};
  }

  std::span<const uint8_t> bytes_;
  bool ok_ = true;
};

void SetWhy(std::string* why, std::string text) {
  if (why) *why = std::move(text);
}

// The XGS (content version 43, tool version 42): after the magic, versions, checksum, time and platform, seven counts
// at +0x13 and eleven offsets at +0x21. Categories are 10 bytes, variables 13, RPC curves 5 bytes and 9 per point.
constexpr uint32_t kXgsCounts = 0x13;
constexpr uint32_t kXgsOffsets = 0x21;
constexpr uint32_t kCategoryBytes = 10;
constexpr uint32_t kVariableBytes = 13;
constexpr uint32_t kCurvePointBytes = 9;
constexpr uint16_t kNoParent = 0xFFFF;

struct XgsLayout {
  uint16_t categories = 0, variables = 0, curves = 0, dsp_presets = 0, dsp_parameters = 0;
  uint32_t category_at = 0, variable_at = 0, curve_at = 0, category_names_at = 0, variable_names_at = 0;
};

std::optional<XgsLayout> ReadXgsLayout(Reader& r, std::string* why) {
  if (r.Text(0, 4) != "FSGX" || r.U16(4) != 43) {
    SetWhy(why, "the global settings are not an XGS of content version 43");
    return std::nullopt;
  }
  XgsLayout layout;
  layout.categories = r.U16(kXgsCounts);
  layout.variables = r.U16(kXgsCounts + 2);
  layout.curves = r.U16(kXgsCounts + 8);
  layout.dsp_presets = r.U16(kXgsCounts + 10);
  layout.dsp_parameters = r.U16(kXgsCounts + 12);
  layout.category_at = r.U32(kXgsOffsets);
  layout.variable_at = r.U32(kXgsOffsets + 4);
  layout.category_names_at = r.U32(kXgsOffsets + 24);
  layout.variable_names_at = r.U32(kXgsOffsets + 28);
  layout.curve_at = r.U32(kXgsOffsets + 32);
  return layout;
}

// The names after each other, nul terminated.
std::vector<std::string> ReadNames(Reader& r, uint32_t at, uint32_t count) {
  std::vector<std::string> names;
  for (uint32_t i = 0; i < count; ++i) {
    names.push_back(r.Text(at, 256));
    at += uint32_t(names.back().size()) + 1;
  }
  return names;
}

// The RPC curves by their offset in the XGS, which is how sounds name them.
std::unordered_map<uint32_t, uint32_t> CurveIndexByOffset(std::span<const uint8_t> xgs) {
  Reader r(xgs);
  std::unordered_map<uint32_t, uint32_t> curves;
  const std::optional<XgsLayout> layout = ReadXgsLayout(r, nullptr);
  if (!layout) return curves;
  uint32_t at = layout->curve_at;
  for (uint32_t i = 0; i < layout->curves; ++i) {
    curves[at] = i;
    at += 5 + r.U8(at + 2) * kCurvePointBytes;
  }
  return curves;
}

// The XSB (content and tool version 43): counts at +0x13, the number of wave banks at +0x1B and of sounds at +0x1C,
// ten offsets at +0x22, the bank's name at +0x4A. Simple cues are 5 bytes, complex cues 15, a cue name record 6.
constexpr uint32_t kXsbCounts = 0x13;
constexpr uint32_t kXsbWaveBankCount = 0x1B;
constexpr uint32_t kXsbSoundCount = 0x1C;
constexpr uint32_t kXsbOffsets = 0x22;
constexpr uint32_t kXsbName = 0x4A;
constexpr uint32_t kSimpleCueBytes = 5;
constexpr uint32_t kComplexCueBytes = 15;
constexpr uint32_t kCueNameRecordBytes = 6;
constexpr uint32_t kWaveBankNameBytes = 64;
constexpr uint32_t kSoundHeaderBytes = 9;
constexpr uint32_t kTrackBytes = 5;
constexpr uint32_t kEventHeaderBytes = 7;
constexpr uint8_t kSoundComplex = 0x01;
constexpr uint8_t kSoundRpcs = 0x02;
constexpr uint8_t kTrackRpcs = 0x04;
constexpr uint8_t kSoundRpcBlock = 0x0E;
constexpr uint8_t kSoundDsp = 0x10;
constexpr uint8_t kCueSingleSound = 0x04;
constexpr uint32_t kNoOffset = 0xFFFFFFFF;

// Event types (the low five bits of an event's info word).
enum EventType : uint32_t {
  kEventPlayWave = 1,
  kEventPlayWaveTrackVariation = 3,
  kEventPlayWaveEffectVariation = 4,
  kEventPlayWaveTrackEffectVariation = 6,
};

struct SoundBankParse {
  json sounds = json::array();
  json cues = json::array();  // by XACT cue index: simple cues, then complex
  std::vector<std::string> cue_names;
  std::vector<std::string> wave_banks;
  std::string name;
};

class SoundBankParser {
 public:
  SoundBankParser(std::span<const uint8_t> xsb, const std::unordered_map<uint32_t, uint32_t>& curves, ProjectCounts& counts) : r_(xsb), curves_(curves), counts_(counts) {}

  std::optional<SoundBankParse> Parse(std::string* why) {
    if (r_.Text(0, 4) != "KBDS" || r_.U16(4) != 43 || r_.U16(6) != 43) {
      SetWhy(why, "not an XSB of content and tool version 43");
      return std::nullopt;
    }
    const uint16_t simple = r_.U16(kXsbCounts);
    const uint16_t complex = r_.U16(kXsbCounts + 2);
    const uint8_t wave_banks = r_.U8(kXsbWaveBankCount);
    const uint16_t sounds = r_.U16(kXsbSoundCount);
    const uint32_t simple_at = r_.U32(kXsbOffsets);
    const uint32_t complex_at = r_.U32(kXsbOffsets + 4);
    const uint32_t wave_bank_names_at = r_.U32(kXsbOffsets + 24);
    const uint32_t cue_names_at = r_.U32(kXsbOffsets + 32);
    const uint32_t sounds_at = r_.U32(kXsbOffsets + 36);
    out_.name = r_.Text(kXsbName, 64);
    for (uint32_t b = 0; b < wave_banks; ++b) out_.wave_banks.push_back(r_.Text(wave_bank_names_at + b * kWaveBankNameBytes, kWaveBankNameBytes));

    // Sounds first, so cues can name them by index.
    uint32_t at = sounds_at;
    for (uint32_t s = 0; s < sounds && r_.ok(); ++s) {
      sound_index_[at] = s;
      const uint16_t length = r_.U16(at + 7);
      if (!ParseSound(at, why)) return std::nullopt;
      at += length;
    }
    const uint32_t cue_count = uint32_t(simple) + complex;
    for (uint32_t c = 0; c < cue_count; ++c) {
      out_.cue_names.push_back(cue_names_at != kNoOffset ? r_.Text(r_.U32(cue_names_at + c * kCueNameRecordBytes), 256) : std::string());
    }
    for (uint32_t c = 0; c < simple; ++c) {
      const uint32_t record = simple_at + c * kSimpleCueBytes;
      json cue = {{"name", out_.cue_names[c]}, {"sound", SoundIndex(r_.U32(record + 1), why)}, {"variation", nullptr}, {"instanceLimit", 255}, {"limitBehaviour", 0}, {"fadeInMs", 0}, {"fadeOutMs", 0}};
      out_.cues.push_back(std::move(cue));
      ++counts_.simple_cues;
    }
    for (uint32_t c = 0; c < complex; ++c) {
      const uint32_t record = complex_at + c * kComplexCueBytes;
      const uint8_t flags = r_.U8(record);
      json cue = {{"name", out_.cue_names[simple + c]}};
      if (flags & kCueSingleSound) {
        cue["sound"] = SoundIndex(r_.U32(record + 1), why);
        cue["variation"] = nullptr;
      } else {
        cue["sound"] = nullptr;
        cue["variation"] = ParseCueVariation(r_.U32(record + 1), why);
        ++counts_.variation_cues;
      }
      const uint32_t transition = r_.U32(record + 5);
      if (transition != 0 && transition != kNoOffset) cue["transition"] = transition;
      cue["instanceLimit"] = r_.U8(record + 9);
      cue["fadeInMs"] = r_.U16(record + 10);
      cue["fadeOutMs"] = r_.U16(record + 12);
      cue["limitBehaviour"] = r_.U8(record + 14) >> 3;
      out_.cues.push_back(std::move(cue));
      ++counts_.complex_cues;
    }
    counts_.cues += cue_count;
    counts_.sounds += sounds;
    if (!r_.ok()) {
      SetWhy(why, "the XSB of " + out_.name + " ends inside its records");
      return std::nullopt;
    }
    if (!why_.empty()) {
      SetWhy(why, out_.name + ": " + why_);
      return std::nullopt;
    }
    return std::move(out_);
  }

 private:
  json SoundIndex(uint32_t offset, std::string* why) {
    const auto found = sound_index_.find(offset);
    if (found == sound_index_.end()) {
      why_ = std::format("a cue names a sound at {:#x}, where no sound starts", offset);
      return nullptr;
    }
    return found->second;
  }

  json CurveList(uint32_t& at) {
    json list = json::array();
    const uint8_t count = r_.U8(at++);
    for (uint8_t i = 0; i < count; ++i, at += 4) {
      const uint32_t offset = r_.U32(at);
      const auto found = curves_.find(offset);
      if (found == curves_.end()) why_ = std::format("a sound names an RPC curve at {:#x}, where the XGS has none", offset);
      else list.push_back(found->second);
      ++counts_.rpc_uses;
    }
    return list;
  }

  json Wave(uint16_t entry, uint8_t bank) {
    if (bank >= out_.wave_banks.size()) why_ = std::format("a wave names wave bank {} of {}", bank, out_.wave_banks.size());
    return {{"bank", bank}, {"entry", entry}};
  }

  bool ParseSound(uint32_t at, std::string* why) {
    const uint8_t flags = r_.U8(at);
    json sound = {{"category", r_.U16(at + 1)}, {"volume", r_.U8(at + 3)}, {"pitch", r_.I16(at + 4)}, {"priority", r_.U8(at + 6)}};
    uint32_t p = at + kSoundHeaderBytes;
    const bool complex = (flags & kSoundComplex) != 0;
    uint8_t tracks = 1;
    if (complex) tracks = r_.U8(p++);
    else {
      sound["wave"] = Wave(r_.U16(p), r_.U8(p + 2));
      p += 3;
    }
    json sound_curves = json::array();
    std::vector<json> track_curves(tracks, json::array());
    if (flags & kSoundRpcBlock) {
      const uint16_t length = r_.U16(p);
      uint32_t q = p + 2;
      if (flags & kSoundRpcs) sound_curves = CurveList(q);
      if (flags & kTrackRpcs) {
        for (uint8_t t = 0; t < tracks; ++t) track_curves[t] = CurveList(q);
      }
      p += length;
    }
    if (flags & kSoundDsp) {
      why_ = "a sound has DSP presets, which this game's data never has";
      p += r_.U16(p);
    }
    sound["rpcs"] = std::move(sound_curves);
    if (complex) {
      json list = json::array();
      for (uint8_t t = 0; t < tracks; ++t, p += kTrackBytes) {
        json track = {{"volume", r_.U8(p)}, {"rpcs", track_curves[t]}};
        track["events"] = ParseEvents(r_.U32(p + 1));
        list.push_back(std::move(track));
      }
      sound["tracks"] = std::move(list);
      counts_.tracks += tracks;
    }
    out_.sounds.push_back(std::move(sound));
    return r_.ok();
  }

  // The wave choices of a track variation: a header word (mode << 16 | count, the entry type in bits 19 to 21, a new
  // wave each loop in bit 22), the last index chosen, then 5 byte entries of track, wave bank and weights.
  json ParseTrackVariation(uint32_t& at, json& event) {
    const uint32_t header = r_.U32(at);
    const uint32_t count = header & 0xFFFF;
    const uint32_t entry_type = (header >> 19) & 7;
    if (entry_type != 0) why_ = std::format("a track variation of entry type {}, where only waves (0) are known", entry_type);
    event["variation"] = {{"mode", (header >> 16) & 7}, {"newWaveOnLoop", ((header >> 22) & 1) != 0}};
    at += 8;
    json waves = json::array();
    for (uint32_t i = 0; i < count; ++i, at += 5) {
      json wave = Wave(r_.U16(at), r_.U8(at + 2));
      wave["weightMin"] = r_.U8(at + 3);
      wave["weightMax"] = r_.U8(at + 4);
      waves.push_back(std::move(wave));
    }
    return waves;
  }

  void ParseEffectVariation(uint32_t& at, json& event) {
    event["effect"] = {{"pitchMin", r_.I16(at)}, {"pitchMax", r_.I16(at + 2)}, {"volumeMin", r_.U8(at + 4)}, {"volumeMax", r_.U8(at + 5)}, {"flags", r_.U8(at + 6)}};
    at += 7;
  }

  json ParseEvents(uint32_t at) {
    json events = json::array();
    const uint8_t count = r_.U8(at++);
    for (uint8_t e = 0; e < count; ++e) {
      const uint32_t info = r_.U32(at);
      const uint32_t type = info & 0x1F;
      json event = {{"type", type}, {"timeMs", (info >> 5) & 0xFFFFFF}, {"timeFlags", info >> 29}, {"randomMs", r_.U16(at + 4)}};
      at += kEventHeaderBytes;
      if (type == kEventPlayWave || type == kEventPlayWaveEffectVariation) {
        event["flags"] = r_.U8(at);
        json wave = Wave(r_.U16(at + 1), r_.U8(at + 3));
        wave["weightMin"] = 0;
        wave["weightMax"] = 255;
        event["waves"] = json::array({std::move(wave)});
        event["variation"] = nullptr;
        event["loopCount"] = r_.U8(at + 4);
        event["angle"] = r_.U16(at + 5);
        event["arc"] = r_.U16(at + 7);
        at += 9;
        if (type == kEventPlayWaveEffectVariation) ParseEffectVariation(at, event);
        else event["effect"] = nullptr;
      } else if (type == kEventPlayWaveTrackVariation || type == kEventPlayWaveTrackEffectVariation) {
        event["flags"] = r_.U8(at);
        event["loopCount"] = r_.U8(at + 1);
        event["angle"] = r_.U16(at + 2);
        event["arc"] = r_.U16(at + 4);
        at += 6;
        if (type == kEventPlayWaveTrackEffectVariation) ParseEffectVariation(at, event);
        else event["effect"] = nullptr;
        event["waves"] = ParseTrackVariation(at, event);
      } else {
        why_ = std::format("an event of type {}, which this game's data never has", type);
        break;
      }
      events.push_back(std::move(event));
      ++counts_.events;
    }
    return events;
  }

  // A cue's variation table: a header word (the entry type in bits 3 to 5, the mode in bits 0 to 2), the count, the
  // last index chosen and the variable, then the entries.
  json ParseCueVariation(uint32_t at, std::string* why) {
    const uint16_t header = r_.U16(at);
    const uint16_t count = r_.U16(at + 2);
    const uint32_t entry_type = (header >> 3) & 7;
    json table = {{"mode", header & 7}, {"variable", r_.U16(at + 6)}};
    json entries = json::array();
    uint32_t p = at + 8;
    for (uint16_t i = 0; i < count; ++i) {
      if (entry_type == 1) {
        entries.push_back({{"sound", SoundIndex(r_.U32(p), why)}, {"weightMin", r_.U8(p + 4)}, {"weightMax", r_.U8(p + 5)}});
        p += 6;
      } else {
        why_ = std::format("a cue variation of entry type {}, where only sounds (1) are known", entry_type);
        break;
      }
    }
    table["entries"] = std::move(entries);
    return table;
  }

  Reader r_;
  const std::unordered_map<uint32_t, uint32_t>& curves_;
  ProjectCounts& counts_;
  std::unordered_map<uint32_t, uint32_t> sound_index_;
  SoundBankParse out_;
  std::string why_;
};

// fwaudio's records (docs/re/audio.md 2.3): the project (24 bytes), a wave bank (16), a sound bank (24), a cue (0xA0)
// and a duck (16).
constexpr uint32_t kWaveBankRecordBytes = 16;
constexpr uint32_t kSoundBankRecordBytes = 24;
constexpr uint32_t kCueRecordBytes = 0xA0;
constexpr uint32_t kDuckRecordBytes = 16;

json WordList(const AssetReader& a, uint32_t at, uint32_t count) {
  json list = json::array();
  for (uint32_t i = 0; i < count; ++i) list.push_back(a.U32(at + i * 4));
  return list;
}

json CueRecord(const AssetReader& a, uint32_t at) {
  json fw;
  const uint16_t banks = a.U16(at + 0xC);
  const std::optional<uint32_t> banks_at = a.DataPointer(at + 0x10);
  json required = json::array();
  for (uint32_t i = 0; banks_at && i < banks; ++i) required.push_back(a.U32(*banks_at + i * 4));
  fw["requiredWaveBanks"] = std::move(required);
  fw["minDistance"] = a.F32(at + 0x14);
  fw["maxDistance"] = a.F32(at + 0x18);
  fw["category"] = a.StringAt(at + 0x1C);
  fw["priority"] = a.U32(at + 0x20);
  fw["loopCount"] = a.U16(at + 0x24);
  fw["channels"] = a.U16(at + 0x26);
  fw["interactive"] = a.U32(at + 0x28);
  fw["interactiveValue"] = a.F32(at + 0x2C);
  fw["interactiveVariable"] = a.StringAt(at + 0x30);
  fw["loudness"] = a.F32(at + 0x34);
  fw["radius"] = a.F32(at + 0x38);
  fw["speakerBleed"] = WordList(a, at + 0x3C, 8);
  fw["channelVolumes"] = WordList(a, at + 0x5C, 5);
  json sliders = json::array();
  const std::optional<uint32_t> sliders_at = a.DataPointer(at + 0x74);
  for (uint32_t i = 0; sliders_at && i < a.U32(at + 0x70); ++i) sliders.push_back(a.StringAt(*sliders_at + i * 4));
  fw["sliders"] = std::move(sliders);
  json curve = json::array();
  const std::optional<uint32_t> curve_at = a.DataPointer(at + 0x7C);
  for (uint32_t i = 0; curve_at && i < a.U32(at + 0x78); ++i) curve.push_back(json::array({a.F32(*curve_at + i * 8), a.F32(*curve_at + i * 8 + 4)}));
  fw["distanceCurve"] = std::move(curve);
  json ducks = json::array();
  const std::optional<uint32_t> ducks_at = a.DataPointer(at + 0x84);
  for (uint32_t i = 0; ducks_at && i < a.U32(at + 0x80); ++i) {
    const uint32_t duck = *ducks_at + i * kDuckRecordBytes;
    ducks.push_back({{"category", a.StringAt(duck)}, {"volume", a.F32(duck + 4)}, {"fadeIn", a.F32(duck + 8)}, {"fadeOut", a.F32(duck + 12)}});
  }
  fw["ducks"] = std::move(ducks);
  fw["specialEffect"] = WordList(a, at + 0x88, 5);
  fw["flags"] = a.U32(at + 0x9C);
  return fw;
}

}  // namespace

void ProjectCounts::Add(const ProjectCounts& o) {
  sound_banks += o.sound_banks;
  cues += o.cues;
  simple_cues += o.simple_cues;
  complex_cues += o.complex_cues;
  variation_cues += o.variation_cues;
  sounds += o.sounds;
  tracks += o.tracks;
  events += o.events;
  rpc_uses += o.rpc_uses;
  wave_banks += o.wave_banks;
  cue_records_matched += o.cue_records_matched;
}

std::optional<json> ParseGlobalSettings(std::span<const uint8_t> xgs, std::string* why) {
  Reader r(xgs);
  const std::optional<XgsLayout> layout = ReadXgsLayout(r, why);
  if (!layout) return std::nullopt;
  const std::vector<std::string> category_names = ReadNames(r, layout->category_names_at, layout->categories);
  const std::vector<std::string> variable_names = ReadNames(r, layout->variable_names_at, layout->variables);

  json categories = json::array();
  for (uint32_t i = 0; i < layout->categories; ++i) {
    const uint32_t at = layout->category_at + i * kCategoryBytes;
    const uint16_t parent = r.U16(at + 6);
    categories.push_back({{"name", category_names[i]}, {"parent", parent == kNoParent ? -1 : int(parent)}, {"volume", r.U8(at + 8)}, {"instanceLimit", r.U8(at)}, {"limitBehaviour", r.U8(at + 5) >> 3}, {"fadeInMs", r.U16(at + 1)}, {"fadeOutMs", r.U16(at + 3)}, {"visibility", r.U8(at + 9)}});
  }
  json variables = json::array();
  for (uint32_t i = 0; i < layout->variables; ++i) {
    const uint32_t at = layout->variable_at + i * kVariableBytes;
    const uint8_t flags = r.U8(at);
    variables.push_back({{"name", variable_names[i]}, {"flags", flags}, {"perCue", (flags & 0x04) != 0}, {"initial", r.F32(at + 1)}, {"min", r.F32(at + 5)}, {"max", r.F32(at + 9)}});
  }
  json curves = json::array();
  uint32_t at = layout->curve_at;
  for (uint32_t i = 0; i < layout->curves; ++i) {
    const uint16_t variable = r.U16(at);
    const uint8_t count = r.U8(at + 2);
    json points = json::array();
    for (uint8_t p = 0; p < count; ++p) {
      const uint32_t point = at + 5 + p * kCurvePointBytes;
      points.push_back(json::array({r.F32(point), r.F32(point + 4), r.U8(point + 8)}));
    }
    curves.push_back({{"variable", variable}, {"parameter", r.U16(at + 3)}, {"points", std::move(points)}});
    at += 5 + count * kCurvePointBytes;
  }
  if (!r.ok()) {
    SetWhy(why, "the XGS ends inside its records");
    return std::nullopt;
  }
  if (layout->dsp_presets != 0) {
    SetWhy(why, "the XGS has DSP presets, which this game's data never has");
    return std::nullopt;
  }
  return json{{"categories", std::move(categories)}, {"variables", std::move(variables)}, {"rpcCurves", std::move(curves)}, {"dspPresets", json::array()}};
}

std::span<const uint8_t> ProjectGlobalSettings(const AssetReader& asset) {
  const std::optional<uint32_t> at = asset.DataPointer(4);
  const uint32_t size = asset.U32(0);
  if (!at || !asset.Has(*at, size)) return {};
  return asset.data().subspan(*at, size);
}

std::optional<json> ReadProject(const AssetReader& a, const std::string& aid_name, std::span<const uint8_t> xgs, ProjectCounts& counts, std::string* why) {
  const std::unordered_map<uint32_t, uint32_t> curves = CurveIndexByOffset(xgs);
  json project = {{"aid", aid_name}, {"xgsBytes", xgs.size()}};

  json wave_banks = json::array();
  const std::optional<uint32_t> wave_banks_at = a.DataPointer(0xC);
  for (uint32_t i = 0; wave_banks_at && i < a.U32(8); ++i) {
    const uint32_t at = *wave_banks_at + i * kWaveBankRecordBytes;
    wave_banks.push_back({{"name", a.StringAt(at)}, {"file", a.StringAt(at + 4)}, {"id", a.U32(at + 8)}, {"streaming", a.U8(at + 0xC) != 0}, {"compressed", a.U8(at + 0xD) != 0}});
    ++counts.wave_banks;
  }
  project["waveBanks"] = std::move(wave_banks);

  json sound_banks = json::array();
  const std::optional<uint32_t> sound_banks_at = a.DataPointer(0x14);
  for (uint32_t i = 0; sound_banks_at && i < a.U32(0x10); ++i) {
    const uint32_t at = *sound_banks_at + i * kSoundBankRecordBytes;
    const std::string name = a.StringAt(at + 8);
    const std::optional<uint32_t> xsb_at = a.DataPointer(at + 4);
    const uint32_t xsb_size = a.U32(at);
    if (!xsb_at || !a.Has(*xsb_at, xsb_size)) {
      SetWhy(why, "sound bank " + name + " has no XSB data");
      return std::nullopt;
    }
    SoundBankParser parser(a.data().subspan(*xsb_at, xsb_size), curves, counts);
    std::optional<SoundBankParse> parse = parser.Parse(why);
    if (!parse) return std::nullopt;

    // fwaudio's record of each cue, joined to the XSB cue of the same name.
    // fwaudio registers its records in their own order, which "fwCueOrder" keeps as the cues' indices.
    std::unordered_map<std::string, uint32_t> by_name;
    for (uint32_t c = 0; c < parse->cue_names.size(); ++c) by_name[parse->cue_names[c]] = c;
    json fw_order = json::array();
    const std::optional<uint32_t> cues_at = a.DataPointer(at + 0x14);
    for (uint32_t c = 0; cues_at && c < a.U32(at + 0x10); ++c) {
      const uint32_t record = *cues_at + c * kCueRecordBytes;
      const std::string cue_name = a.StringAt(record);
      const auto found = by_name.find(cue_name);
      if (found == by_name.end()) {
        SetWhy(why, "sound bank " + name + ": fwaudio's cue " + cue_name + " is not in the XSB");
        return std::nullopt;
      }
      json& cue = parse->cues[found->second];
      cue["idString"] = a.StringAt(record + 4);
      cue["token"] = a.U32(record + 8);
      cue["fw"] = CueRecord(a, record);
      fw_order.push_back(found->second);
      ++counts.cue_records_matched;
    }
    if (parse->name != name) {
      SetWhy(why, "sound bank " + name + " holds an XSB named " + parse->name);
      return std::nullopt;
    }
    sound_banks.push_back({{"name", name}, {"id", a.U32(at + 0xC)}, {"xsbBytes", xsb_size}, {"waveBanks", parse->wave_banks}, {"sounds", std::move(parse->sounds)}, {"cues", std::move(parse->cues)}, {"fwCueOrder", std::move(fw_order)}});
    ++counts.sound_banks;
  }
  project["soundBanks"] = std::move(sound_banks);
  return project;
}

}  // namespace detip::install::audio
