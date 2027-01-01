#include "cue/cue_project.h"

#include <array>
#include <cctype>
#include <fstream>
#include <iterator>

#include <nlohmann/json.hpp>

namespace detip::native::cue {

namespace {

using json = nlohmann::json;

constexpr int kProjectFormat = 1;

std::filesystem::path Utf8Path(std::string_view text) { return std::filesystem::path(std::u8string(text.begin(), text.end())); }

std::optional<json> ReadJson(const std::filesystem::path& path, std::string* why, const FileReader& readFile) {
  const std::optional<std::string> text = readFile(path, why);
  if (!text) return std::nullopt;
  try {
    return json::parse(*text);
  } catch (const json::exception& error) {
    if (why) *why = path.string() + ": " + error.what();
    return std::nullopt;
  }
}

std::vector<uint16_t> CurveList(const json& list) {
  std::vector<uint16_t> out;
  for (const json& index : list) out.push_back(index.get<uint16_t>());
  return out;
}

WaveChoice ReadWave(const json& wave) {
  WaveChoice choice;
  choice.bank = wave.at("bank").get<uint16_t>();
  choice.entry = wave.at("entry").get<uint16_t>();
  choice.weightMin = wave.value("weightMin", uint8_t(0));
  choice.weightMax = wave.value("weightMax", uint8_t(255));
  return choice;
}

PlayEvent ReadEvent(const json& e) {
  PlayEvent event;
  event.type = e.at("type").get<uint8_t>();
  event.timeMs = e.at("timeMs").get<uint32_t>();
  event.timeFlags = e.at("timeFlags").get<uint8_t>();
  event.randomMs = e.at("randomMs").get<uint16_t>();
  event.flags = e.at("flags").get<uint8_t>();
  event.loopCount = e.at("loopCount").get<uint8_t>();
  event.angle = e.at("angle").get<uint16_t>();
  event.arc = e.at("arc").get<uint16_t>();
  for (const json& wave : e.at("waves")) event.waves.push_back(ReadWave(wave));
  if (const json& variation = e.at("variation"); !variation.is_null()) {
    event.hasVariation = true;
    event.mode = VariationMode(variation.at("mode").get<uint8_t>());
    event.newWaveOnLoop = variation.at("newWaveOnLoop").get<bool>();
  }
  if (const json& effect = e.at("effect"); !effect.is_null()) {
    EffectVariation variation;
    variation.pitchMin = effect.at("pitchMin").get<int16_t>();
    variation.pitchMax = effect.at("pitchMax").get<int16_t>();
    variation.volumeMin = effect.at("volumeMin").get<uint8_t>();
    variation.volumeMax = effect.at("volumeMax").get<uint8_t>();
    variation.flags = effect.at("flags").get<uint8_t>();
    event.effect = variation;
  }
  return event;
}

SoundDef ReadSound(const json& s) {
  SoundDef sound;
  sound.category = s.at("category").get<uint16_t>();
  sound.volume = s.at("volume").get<uint8_t>();
  sound.pitch = s.at("pitch").get<int16_t>();
  sound.priority = s.at("priority").get<uint8_t>();
  sound.rpcs = CurveList(s.at("rpcs"));
  if (s.contains("tracks")) {
    for (const json& t : s.at("tracks")) {
      Track track;
      track.volume = t.at("volume").get<uint8_t>();
      track.rpcs = CurveList(t.at("rpcs"));
      for (const json& e : t.at("events")) track.events.push_back(ReadEvent(e));
      sound.tracks.push_back(std::move(track));
    }
  } else {
    // A simple sound: one track of volume 1 playing its wave once, as XACT builds it (CSimpleSound::Prepare).
    Track track;
    track.unitVolume = true;
    PlayEvent event;
    event.waves.push_back(ReadWave(s.at("wave")));
    track.events.push_back(std::move(event));
    sound.tracks.push_back(std::move(track));
  }
  return sound;
}

FwCue ReadFwCue(const json& f) {
  FwCue fw;
  for (const json& id : f.at("requiredWaveBanks")) fw.requiredWaveBanks.push_back(id.get<uint32_t>());
  fw.minDistance = f.at("minDistance").get<float>();
  fw.maxDistance = f.at("maxDistance").get<float>();
  fw.category = f.at("category").get<std::string>();
  fw.priority = f.at("priority").get<uint32_t>();
  fw.loopCount = f.at("loopCount").get<uint16_t>();
  fw.channels = f.at("channels").get<uint16_t>();
  fw.interactive = f.at("interactive").get<uint32_t>();
  fw.interactiveValue = f.at("interactiveValue").get<float>();
  fw.interactiveVariable = f.at("interactiveVariable").get<std::string>();
  fw.loudness = f.at("loudness").get<float>();
  fw.radius = f.at("radius").get<float>();
  fw.speakerBleed = f.at("speakerBleed").get<std::vector<uint32_t>>();
  fw.channelVolumes = f.at("channelVolumes").get<std::vector<uint32_t>>();
  fw.sliders = f.at("sliders").get<std::vector<std::string>>();
  for (const json& point : f.at("distanceCurve")) fw.distanceCurve.emplace_back(point.at(0).get<float>(), point.at(1).get<float>());
  for (const json& d : f.at("ducks")) fw.ducks.push_back({d.at("category").get<std::string>(), d.at("volume").get<float>(), d.at("fadeIn").get<float>(), d.at("fadeOut").get<float>()});
  fw.specialEffect = f.at("specialEffect").get<std::vector<uint32_t>>();
  fw.flags = f.at("flags").get<uint32_t>();
  return fw;
}

CueDef ReadCue(const json& c) {
  CueDef cue;
  cue.name = c.at("name").get<std::string>();
  cue.idString = c.value("idString", std::string());
  cue.token = c.value("token", uint32_t(0));
  if (!c.at("sound").is_null()) cue.sound = c.at("sound").get<int32_t>();
  if (const json& variation = c.at("variation"); !variation.is_null()) {
    cue.mode = VariationMode(variation.at("mode").get<uint8_t>());
    for (const json& entry : variation.at("entries")) cue.variation.push_back({entry.at("sound").get<uint32_t>(), entry.at("weightMin").get<uint8_t>(), entry.at("weightMax").get<uint8_t>()});
  }
  cue.instanceLimit = c.at("instanceLimit").get<uint8_t>();
  cue.limitBehaviour = c.at("limitBehaviour").get<uint8_t>();
  cue.fadeInMs = c.at("fadeInMs").get<uint16_t>();
  cue.fadeOutMs = c.at("fadeOutMs").get<uint16_t>();
  if (c.contains("fw")) cue.fw = ReadFwCue(c.at("fw"));
  return cue;
}

std::array<uint32_t, 256> MakeCrcTable() {
  std::array<uint32_t, 256> table{};
  for (uint32_t i = 0; i < 256; ++i) {
    uint32_t c = i;
    for (int k = 0; k < 8; ++k) c = (c & 1) ? (c >> 1) ^ 0xEDB88320u : c >> 1;
    table[i] = c;
  }
  return table;
}

}  // namespace

uint32_t CueToken(std::string_view name) {
  static const std::array<uint32_t, 256> kTable = MakeCrcTable();
  for (const std::string_view prefix : {std::string_view("XACT_CUE_"), std::string_view("XACT_SOUNDBANK_")}) {
    if (name.size() >= prefix.size()) {
      bool same = true;
      for (size_t i = 0; i < prefix.size() && same; ++i) same = std::toupper(static_cast<unsigned char>(name[i])) == prefix[i];
      if (same) {
        name.remove_prefix(prefix.size());
        break;
      }
    }
  }
  uint32_t crc = 0xFFFFFFFFu;
  for (const char c : name) crc = kTable[(crc ^ static_cast<uint32_t>(std::toupper(static_cast<unsigned char>(c)))) & 0xFF] ^ (crc >> 8);
  return crc;
}

std::optional<std::string> ReadFileFromDisk(const std::filesystem::path& file, std::string* why) {
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    if (why) *why = "no " + file.string();
    return std::nullopt;
  }
  return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

std::optional<Project> LoadProject(const std::filesystem::path& audioFolder, std::string* why, const FileReader& readFile) {
  std::optional<json> document = ReadJson(audioFolder / "project.json", why, readFile);
  if (!document) return std::nullopt;
  try {
    const json& doc = *document;
    if (doc.at("format").get<int>() != kProjectFormat) {
      if (why) *why = "project.json is of another format";
      return std::nullopt;
    }
    Project project;
    project.folder = audioFolder;
    project.languages = doc.at("languages").get<std::vector<std::string>>();
    const json& globals = doc.at("globals");
    for (const json& c : globals.at("categories")) {
      Category category;
      category.name = c.at("name").get<std::string>();
      category.parent = c.at("parent").get<int32_t>();
      category.volume = c.at("volume").get<uint8_t>();
      category.instanceLimit = c.at("instanceLimit").get<uint8_t>();
      category.limitBehaviour = c.at("limitBehaviour").get<uint8_t>();
      category.fadeInMs = c.at("fadeInMs").get<uint16_t>();
      category.fadeOutMs = c.at("fadeOutMs").get<uint16_t>();
      category.visibility = c.at("visibility").get<uint8_t>();
      project.categoryByName[category.name] = static_cast<uint16_t>(project.categories.size());
      project.categories.push_back(std::move(category));
    }
    for (const json& v : globals.at("variables")) project.variables.push_back({v.at("name").get<std::string>(), v.at("flags").get<uint8_t>(), v.at("perCue").get<bool>(), v.at("initial").get<float>(), v.at("min").get<float>(), v.at("max").get<float>()});
    for (const json& r : globals.at("rpcCurves")) {
      RpcCurve curve;
      curve.variable = r.at("variable").get<uint16_t>();
      curve.parameter = r.at("parameter").get<uint16_t>();
      for (const json& p : r.at("points")) curve.points.push_back({p.at(0).get<float>(), p.at(1).get<float>(), p.at(2).get<uint8_t>()});
      project.curves.push_back(std::move(curve));
    }
    for (const json& p : doc.at("projects")) {
      const std::string aid = p.at("aid").get<std::string>();
      for (const json& w : p.at("waveBanks")) {
        WaveBankDef bank;
        bank.name = w.at("name").get<std::string>();
        bank.file = w.at("file").get<std::string>();
        bank.project = aid;
        bank.id = w.at("id").get<uint32_t>();
        bank.streaming = w.at("streaming").get<bool>();
        bank.compressed = w.at("compressed").get<bool>();
        bank.localized = w.at("localized").get<bool>();
        project.waveBankByName[bank.name] = static_cast<uint32_t>(project.waveBanks.size());
        project.waveBanks.push_back(std::move(bank));
      }
      for (const json& b : p.at("soundBanks")) {
        SoundBank bank;
        bank.name = b.at("name").get<std::string>();
        bank.project = aid;
        bank.id = b.at("id").get<uint32_t>();
        for (const json& name : b.at("waveBanks")) {
          const auto found = project.waveBankByName.find(name.get<std::string>());
          if (found == project.waveBankByName.end()) {
            if (why) *why = "sound bank " + bank.name + " names wave bank " + name.get<std::string>() + ", which the project lacks";
            return std::nullopt;
          }
          bank.waveBanks.push_back(found->second);
        }
        for (const json& s : b.at("sounds")) bank.sounds.push_back(ReadSound(s));
        const uint16_t bankIndex = static_cast<uint16_t>(project.soundBanks.size());
        for (const json& c : b.at("cues")) {
          CueDef cue = ReadCue(c);
          const uint16_t cueIndex = static_cast<uint16_t>(bank.cues.size());
          bank.cueByName[cue.name] = cueIndex;
          if (cue.token != 0) project.cueByToken[cue.token] = {bankIndex, cueIndex};
          bank.cues.push_back(std::move(cue));
        }
        project.soundBankByName[bank.name] = bankIndex;
        project.soundBanks.push_back(std::move(bank));
      }
    }
    return project;
  } catch (const json::exception& error) {
    if (why) *why = std::string("project.json: ") + error.what();
    return std::nullopt;
  }
}

std::optional<InstalledWaveBank> LoadWaveBank(const Project& project, const WaveBankDef& bank, const std::string& language, std::string* why, const FileReader& readFile) {
  const std::filesystem::path path = bank.localized ? project.folder / "banks" / Utf8Path(bank.name) / Utf8Path(language + ".json") : project.folder / "banks" / Utf8Path(bank.name + ".json");
  std::optional<json> document = ReadJson(path, why, readFile);
  if (!document) return std::nullopt;
  try {
    InstalledWaveBank installed;
    installed.missing = document->at("missing").get<bool>();
    for (const json& e : document->at("entries")) {
      WaveEntry entry;
      entry.file = project.folder / Utf8Path(e.at("file").get<std::string>());
      entry.rate = e.at("rate").get<uint32_t>();
      entry.channels = e.at("channels").get<uint32_t>();
      entry.frames = e.at("frames").get<uint32_t>();
      entry.loopStart = e.at("loopStart").get<uint32_t>();
      entry.loopLength = e.at("loopLength").get<uint32_t>();
      entry.missing = e.at("missing").get<bool>();
      installed.entries.push_back(std::move(entry));
    }
    return installed;
  } catch (const json::exception& error) {
    if (why) *why = path.string() + ": " + error.what();
    return std::nullopt;
  }
}

}  // namespace detip::native::cue
