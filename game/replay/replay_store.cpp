// replay store, native only (replay_store.h).

#include "game/replay/replay_store.h"

#include <algorithm>
#include <cstring>
#include <format>

#include <nlohmann/json.hpp>

#include "core/byte_text.h"
#include "game/replay/replay_stream.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_save_file.h"

namespace detip::native::replay {

namespace {

using nlohmann::json;

constexpr std::string_view kReplaysFolder = "replays";
constexpr std::string_view kCurrentFile = "current.txt";
constexpr std::string_view kSegmentFile = "segment.json";
constexpr char kPackMagic[8] = {'D', 'T', 'S', 'A', 'V', 'E', 'S', '1'};

std::filesystem::path& SaveRoot() {
  static std::filesystem::path root;
  return root;
}

std::string Text(const std::vector<uint8_t>& bytes) {
  return std::string(bytes.begin(), bytes.end());
}

bool WriteText(const std::filesystem::path& path, std::string_view text) {
  return platform::WriteWholeFile(path, std::span<const uint8_t>(reinterpret_cast<const uint8_t*>(text.data()), text.size()));
}

json CheckpointJson(const replayCheckpointInfo_s& checkpoint) {
  return json{{"name", checkpoint.name}, {"frame", checkpoint.frame}, {"seconds", checkpoint.seconds}, {"playthroughSeconds", checkpoint.playthroughSeconds}, {"reason", checkpoint.reason}, {"thumbnail", checkpoint.thumbnail}};
}

replayCheckpointInfo_s CheckpointOf(const json& value) {
  replayCheckpointInfo_s checkpoint;
  checkpoint.name = value.value("name", "");
  checkpoint.frame = value.value("frame", uint64_t{0});
  checkpoint.seconds = value.value("seconds", 0.0);
  checkpoint.playthroughSeconds = value.value("playthroughSeconds", 0.0);
  checkpoint.reason = value.value("reason", "");
  checkpoint.thumbnail = value.value("thumbnail", false);
  return checkpoint;
}

// "1:02:03" for a play time.
std::string Duration(double seconds) {
  const uint64_t whole = static_cast<uint64_t>(std::max(seconds, 0.0));
  return std::format("{}:{:02}:{:02}", whole / 3600, (whole / 60) % 60, whole % 60);
}

std::string Escape(std::string_view text) {
  std::string out;
  for (const char c : text) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out += c; break;
    }
  }
  return out;
}

// The browser page of a playthrough: its segments in order, each with how it started and ended and its checkpoints'
// thumbnails, and the command lines that replay them.
std::string IndexPage(std::string_view playthrough, const std::vector<replaySegmentInfo_s>& segments) {
  std::string page;
  page += "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n<meta charset=\"utf-8\">\n";
  page += std::format("<title>DeTiP recordings: {}</title>\n", Escape(playthrough));
  page += "<style>\n"
          "body { font-family: Segoe UI, sans-serif; background: #f4f1e6; color: #222; margin: 24px; }\n"
          "h1 { color: #0f7bbf; margin-bottom: 4px; }\n"
          ".segment { background: #fff; border: 2px solid #ccd24d; border-radius: 10px; padding: 14px 18px; margin: 18px 0; }\n"
          ".segment.crashed { border-color: #eb340f; }\n"
          ".segment.running { border-color: #ebab0f; }\n"
          ".head { display: flex; gap: 18px; align-items: baseline; flex-wrap: wrap; }\n"
          ".name { font-size: 20px; font-weight: 600; }\n"
          ".status { font-weight: 600; padding: 2px 8px; border-radius: 6px; background: #ddeba2; }\n"
          ".crashed .status { background: #eb340f; color: #fff; }\n"
          ".running .status { background: #ebab0f; }\n"
          ".facts { color: #555; }\n"
          ".checkpoints { display: flex; flex-wrap: wrap; gap: 12px; margin-top: 12px; }\n"
          ".checkpoint { width: 320px; font-size: 13px; }\n"
          ".checkpoint img { width: 320px; height: 180px; border-radius: 6px; background: #143c3c; display: block; }\n"
          "code { background: #eef; padding: 1px 4px; border-radius: 4px; font-size: 12px; }\n"
          "</style>\n</head>\n<body>\n";
  page += std::format("<h1>Playthrough {}</h1>\n", Escape(playthrough));
  double total = 0.0;
  for (const replaySegmentInfo_s& segment : segments) {
    total = std::max(total, segment.playthroughSecondsAtStart + segment.seconds);
  }
  page += std::format("<p class=\"facts\">{} segments, {} played. Replay a segment with <code>detip_native --replay {}/&lt;segment&gt;</code>, from a checkpoint with <code>@cp_0001</code> or a frame with <code>@1234</code>.</p>\n", segments.size(), Duration(total), Escape(playthrough));
  for (const replaySegmentInfo_s& segment : segments) {
    page += std::format("<div class=\"segment {}\" id=\"{}\">\n<div class=\"head\"><span class=\"name\">{}</span><span class=\"status\">{}</span>", Escape(segment.status), Escape(segment.name), Escape(segment.name), Escape(segment.status));
    page += std::format("<span class=\"facts\">started {}, {} frames, {} played (playthrough {} to {})</span></div>\n", Escape(segment.started), segment.frames, Duration(segment.seconds), Duration(segment.playthroughSecondsAtStart), Duration(segment.playthroughSecondsAtStart + segment.seconds));
    page += "<p class=\"facts\">";
    if (segment.parent.empty()) {
      page += "The playthrough's first segment.";
    } else if (!segment.continuedCheckpoint.empty()) {
      page += std::format("Continued from <a href=\"#{}\">{}</a> at its checkpoint {} after a crash.", Escape(segment.parent), Escape(segment.parent), Escape(segment.continuedCheckpoint));
    } else {
      page += std::format("Follows <a href=\"#{}\">{}</a>.", Escape(segment.parent), Escape(segment.parent));
    }
    if (segment.crashFrame >= 0) {
      page += std::format(" Crashed at frame {}", segment.crashFrame);
      page += segment.crashReport.empty() ? "." : std::format(" (<a href=\"{}/{}\">crash report</a>).", Escape(segment.name), Escape(segment.crashReport));
    }
    page += std::format(" <code>--replay {}/{}</code></p>\n", Escape(playthrough), Escape(segment.name));
    if (!segment.checkpoints.empty()) {
      page += "<div class=\"checkpoints\">\n";
      for (const replayCheckpointInfo_s& checkpoint : segment.checkpoints) {
        page += "<div class=\"checkpoint\">";
        if (checkpoint.thumbnail) {
          page += std::format("<img src=\"{}/{}/thumb.png\" alt=\"{}\">", Escape(segment.name), Escape(checkpoint.name), Escape(checkpoint.name));
        } else {
          page += "<img alt=\"\">";
        }
        page += std::format("<div><b>{}</b> frame {}, {} into the segment, playthrough {} ({})</div><div><code>--replay {}/{}@{}</code></div></div>\n", Escape(checkpoint.name), checkpoint.frame, Duration(checkpoint.seconds), Duration(checkpoint.playthroughSeconds), Escape(checkpoint.reason), Escape(playthrough), Escape(segment.name), Escape(checkpoint.name));
      }
      page += "</div>\n";
    }
    page += "</div>\n";
  }
  page += "</body>\n</html>\n";
  return page;
}

}  // namespace

void replayStoreSetSaveRoot(const std::filesystem::path& saveRoot) {
  SaveRoot() = saveRoot;
}

std::filesystem::path replayStoreRoot() {
  return SaveRoot() / kReplaysFolder;
}

std::filesystem::path replayStorePlaythroughFolder(std::string_view playthrough) {
  return replayStoreRoot() / playthrough;
}

std::filesystem::path replayStoreSegmentFolder(std::string_view playthrough, std::string_view segment) {
  return replayStorePlaythroughFolder(playthrough) / segment;
}

bool replayStoreReadSegment(const std::filesystem::path& folder, replaySegmentInfo_s& info) {
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(folder / kSegmentFile, bytes)) {
    return false;
  }
  const json value = json::parse(TextOf(bytes), nullptr, false);
  if (!value.is_object()) {
    return false;
  }
  info = {};
  info.playthrough = value.value("playthrough", "");
  info.name = value.value("segment", "");
  info.number = value.value("number", 0u);
  info.parent = value.value("parent", "");
  info.continuedCheckpoint = value.value("continuedCheckpoint", "");
  info.status = value.value("status", "");
  info.started = value.value("started", "");
  info.wall.utcNanoseconds = value.value("wallUtcNanoseconds", int64_t{0});
  info.wall.utcOffsetSeconds = value.value("wallUtcOffsetSeconds", 0);
  info.randomSeed = value.value("randomSeed", uint64_t{0});
  if (const auto it = value.find("settings"); it != value.end() && it->is_object()) {
    for (const auto& [name, setting] : it->items()) {
      info.settings[name] = setting.is_string() ? setting.get<std::string>() : setting.dump();
    }
  }
  if (const auto it = value.find("options"); it != value.end() && it->is_object()) {
    for (const auto& [name, option] : it->items()) {
      info.options[name] = option.is_string() ? option.get<std::string>() : option.dump();
    }
  }
  info.optionsComplete = value.value("optionsComplete", false);
  info.settingsScreenNoted = value.value("settingsScreenNoted", false);
  info.photosNoted = value.value("photosNoted", false);
  info.modSet = value.value("modSet", "");
  if (const auto it = value.find("mods"); it != value.end() && it->is_array()) {
    for (const json& mod : *it) {
      info.mods.push_back({mod.value("folder", ""), mod.value("version", ""), mod.value("hash", "")});
    }
  }
  info.frames = value.value("frames", uint64_t{0});
  info.seconds = value.value("seconds", 0.0);
  info.playthroughSecondsAtStart = value.value("playthroughSecondsAtStart", 0.0);
  info.crashFrame = value.value("crashFrame", int64_t{-1});
  info.crashReport = value.value("crashReport", "");
  info.log = value.value("log", "");
  if (const auto it = value.find("checkpoints"); it != value.end() && it->is_array()) {
    for (const json& checkpoint : *it) {
      info.checkpoints.push_back(CheckpointOf(checkpoint));
    }
  }
  return !info.name.empty();
}

bool replayStoreWriteSegment(const std::filesystem::path& folder, const replaySegmentInfo_s& info) {
  json checkpoints = json::array();
  for (const replayCheckpointInfo_s& checkpoint : info.checkpoints) {
    checkpoints.push_back(CheckpointJson(checkpoint));
  }
  json value = {
      {"format", 1},
      {"playthrough", info.playthrough},
      {"segment", info.name},
      {"number", info.number},
      {"parent", info.parent},
      {"continuedCheckpoint", info.continuedCheckpoint},
      {"status", info.status},
      {"started", info.started},
      {"wallUtcNanoseconds", info.wall.utcNanoseconds},
      {"wallUtcOffsetSeconds", info.wall.utcOffsetSeconds},
      {"randomSeed", info.randomSeed},
      {"settings", info.settings},
      {"options", info.options},
      {"optionsComplete", info.optionsComplete},
      {"settingsScreenNoted", info.settingsScreenNoted},
      {"photosNoted", info.photosNoted},
      {"frames", info.frames},
      {"seconds", info.seconds},
      {"playthroughSecondsAtStart", info.playthroughSecondsAtStart},
      {"crashFrame", info.crashFrame},
      {"crashReport", info.crashReport},
      {"log", info.log},
      {"checkpoints", checkpoints},
  };
  if (!info.modSet.empty()) {
    value["modSet"] = info.modSet;
    for (const replayModInfo_s& mod : info.mods) {
      value["mods"].push_back({{"folder", mod.folder}, {"version", mod.version}, {"hash", mod.hash}});
    }
  }
  return WriteText(folder / kSegmentFile, value.dump(2));
}

std::vector<replaySegmentInfo_s> replayStoreSegments(std::string_view playthrough) {
  std::vector<replaySegmentInfo_s> segments;
  const std::filesystem::path folder = replayStorePlaythroughFolder(playthrough);
  for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(folder)) {
    replaySegmentInfo_s info;
    if (entry.directory && entry.name.starts_with("seg_") && replayStoreReadSegment(folder / entry.name, info)) {
      segments.push_back(std::move(info));
    }
  }
  std::sort(segments.begin(), segments.end(), [](const replaySegmentInfo_s& a, const replaySegmentInfo_s& b) { return a.number < b.number; });
  return segments;
}

std::string replayStoreSegmentName(uint32_t number) {
  return std::format("seg_{:04}", number);
}

std::string replayStoreCheckpointName(uint32_t number) {
  return std::format("cp_{:04}", number);
}

std::string replayStoreWallText(const platform::WallClock& wall) {
  const platform::LocalDateTime time = platform::WallClockLocal(wall);
  return std::format("{:04}-{:02}-{:02} {:02}:{:02}:{:02}", time.year, time.month, time.day, time.hour, time.minute, time.second);
}

std::string replayStoreNewPlaythrough(const platform::WallClock& wall) {
  std::string name = replayStoreWallText(wall);
  std::erase(name, '-');
  std::erase(name, ':');
  std::replace(name.begin(), name.end(), ' ', '_');
  std::string playthrough = "pt_" + name;
  // Two in the same second get a letter.
  for (char suffix = 'b'; platform::Exists(replayStorePlaythroughFolder(playthrough)) && suffix <= 'z'; ++suffix) {
    playthrough = "pt_" + name + suffix;
  }
  return playthrough;
}

std::string replayStoreCurrentPlaythrough() {
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(replayStoreRoot() / kCurrentFile, bytes)) {
    return {};
  }
  std::string name = Text(bytes);
  while (!name.empty() && (name.back() == '\n' || name.back() == '\r' || name.back() == ' ')) {
    name.pop_back();
  }
  return platform::IsDirectory(replayStorePlaythroughFolder(name)) ? name : std::string();
}

void replayStoreSetCurrentPlaythrough(std::string_view playthrough) {
  WriteText(replayStoreRoot() / kCurrentFile, std::string(playthrough) + "\n");
}

void replayStoreWriteIndex(std::string_view playthrough) {
  const std::vector<replaySegmentInfo_s> segments = replayStoreSegments(playthrough);
  json list = json::array();
  for (const replaySegmentInfo_s& segment : segments) {
    list.push_back({{"segment", segment.name}, {"parent", segment.parent}, {"continuedCheckpoint", segment.continuedCheckpoint}, {"status", segment.status}, {"started", segment.started}, {"frames", segment.frames}, {"seconds", segment.seconds}, {"playthroughSecondsAtStart", segment.playthroughSecondsAtStart}, {"crashFrame", segment.crashFrame}, {"checkpoints", segment.checkpoints.size()}});
  }
  const std::filesystem::path folder = replayStorePlaythroughFolder(playthrough);
  WriteText(folder / "playthrough.json", json{{"playthrough", playthrough}, {"segments", list}}.dump(2));
  WriteText(folder / "index.html", IndexPage(playthrough, segments));
}

std::vector<uint8_t> replayPackFolder(const std::filesystem::path& folder, std::span<const std::string_view> skip) {
  platform::SaveFilesWaitAll();
  ByteWriter raw;
  uint32_t count = 0;
  ByteWriter files;
  for (const platform::DirectoryEntry& entry : platform::EnumerateDirectory(folder, true)) {
    if (entry.directory || platform::SaveIsPrevious(entry.name) || platform::SaveIsUnfinished(entry.name)) {
      continue;
    }
    const std::string_view top = std::string_view(entry.name).substr(0, entry.name.find('/'));
    if (std::find(skip.begin(), skip.end(), top) != skip.end()) {
      continue;
    }
    std::vector<uint8_t> bytes;
    if (!platform::ReadWholeFile(folder / entry.name, bytes)) {
      platform::LogWarn("replay: {} could not be read for the saves' pack", (folder / entry.name).string());
      continue;
    }
    files.Text(entry.name);
    files.Var(bytes.size());
    files.Raw(bytes.data(), bytes.size());
    ++count;
  }
  raw.Var(count);
  raw.Raw(files.Bytes().data(), files.Size());
  const std::vector<uint8_t> deflated = Deflate(raw.Bytes());
  ByteWriter out;
  out.Raw(kPackMagic, sizeof(kPackMagic));
  out.U32(static_cast<uint32_t>(raw.Size()));
  out.Raw(deflated.data(), deflated.size());
  return std::move(out.Bytes());
}

namespace {

// A pack's files, inflated: false when it is not one.
bool InflatePack(std::span<const uint8_t> pack, std::vector<uint8_t>& raw) {
  ByteReader in(pack);
  char magic[sizeof(kPackMagic)] = {};
  in.Raw(magic, sizeof(magic));
  const uint32_t size = in.U32();
  if (in.Failed() || std::memcmp(magic, kPackMagic, sizeof(magic)) != 0) {
    return false;
  }
  return Inflate(pack.subspan(in.Position()), size, raw);
}

}  // namespace

bool replayUnpackFolder(std::span<const uint8_t> pack, const std::filesystem::path& folder) {
  std::vector<uint8_t> raw;
  if (!InflatePack(pack, raw)) {
    return false;
  }
  ByteReader in(raw);
  const uint64_t count = in.Var();
  platform::CreateDirectories(folder);
  for (uint64_t i = 0; i < count && !in.Failed(); ++i) {
    const std::string name = in.Text();
    const uint64_t size = in.Var();
    std::vector<uint8_t> bytes(static_cast<size_t>(size));
    if (!in.Raw(bytes.data(), bytes.size()) || name.empty() || name.find("..") != std::string::npos) {
      return false;
    }
    if (!platform::WriteWholeFile(folder / std::filesystem::path(name), bytes)) {
      return false;
    }
  }
  return !in.Failed();
}

uint32_t replayPackCount(std::span<const uint8_t> pack) {
  std::vector<uint8_t> raw;
  if (!InflatePack(pack, raw)) {
    return 0;
  }
  ByteReader in(raw);
  return static_cast<uint32_t>(in.Var());
}

}  // namespace detip::native::replay
