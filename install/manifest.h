#pragma once

// The install's record of itself (docs/native_install.md 4.3). While installing, every output written is appended to
// content/journal.jsonl, one json object a line, once its file is in place; at the end the journal is folded into
// content/manifest.json. A run that finds either takes every output recorded there whose file is still in place, with
// its size (and with --verify its hash), as done (installed_files.h).

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace detip::install {

inline constexpr uint32_t kLayoutVersion = 1;

// A file written beside an output and kept with it (converter.h, CompanionFile): where it is, its size and hash.
struct CompanionRecord {
  std::string path;             // from the content folder
  uint64_t size = 0;
  std::string hash;             // XXH3 128 of the file
};

// One output file and what it was made from.
struct OutputRecord {
  std::string path;             // from the content folder
  std::string asset;            // the asset's name ("<owner>#<index>" inside another's caff)
  std::string converter;        // "texture"
  uint32_t version = 0;         // the converter's version
  std::string input_file;       // the source file it was read from
  uint64_t input_offset = 0;
  uint64_t input_size = 0;
  std::string input_hash;       // XXH3 128 of the input bytes
  uint64_t size = 0;
  std::string hash;             // XXH3 128 of the file
  nlohmann::json facts;         // what the converter knows of it beyond the file (a texture's row of textures.csv)
  std::vector<CompanionRecord> companions;  // the files written beside it (a texture's PNG copy)

  nlohmann::json ToJson() const;
  static std::optional<OutputRecord> FromJson(const nlohmann::json& json);
};

// Where the install came from.
struct SourceRecord {
  std::string kind;             // "image" or "folder"
  std::string path;
  std::string fingerprint;      // GameIndex::fingerprint()
  std::string build_version;    // buildVersion.ver as hex, when the source has it

  bool operator==(const SourceRecord&) const = default;
};

class Journal {
 public:
  // Opens content/journal.jsonl to append to; false when it can't.
  bool Open(const std::filesystem::path& content);
  // Appends a record. What is appended reaches the file within a second or so, by the next one after it, and what a crash keeps from
  // it is only made again. Any thread.
  void Append(const OutputRecord& record);
  void Close();

 private:
  std::ofstream stream_;
  std::chrono::steady_clock::time_point flushed_;
  std::mutex mutex_;
};

// Every output the manifest and the journal record, by path, the journal's later lines over the manifest's; and the
// source the manifest says it came from, if there is one. A journal line cut short by an interruption is skipped.
struct PreviousInstall {
  std::map<std::string, OutputRecord> outputs;
  std::optional<SourceRecord> source;
};
PreviousInstall LoadPreviousInstall(const std::filesystem::path& content);

// Writes content/manifest.json (through a temporary file, so a manifest is never half written) and removes the journal.
bool WriteManifest(const std::filesystem::path& content, const SourceRecord& source, const std::map<std::string, OutputRecord>& outputs, std::string* why);

// Where a file recorded by its path from the content folder (UTF-8, forward slashes) is.
std::filesystem::path ContentPath(const std::filesystem::path& content, std::string_view relative);

// XXH3 128 of some bytes, as 32 hex digits.
std::string HashText(const void* data, size_t size);

}  // namespace detip::install
