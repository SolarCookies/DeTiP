#include "install/manifest.h"

#include <format>
#include <iterator>

#include <xxhash.h>

#include "install/converters/converter.h"
#include "install/write_file.h"

namespace detip::install {

namespace {

namespace fs = std::filesystem;

constexpr std::string_view kJournal = "journal.jsonl";
constexpr std::string_view kManifest = "manifest.json";
constexpr std::chrono::seconds kFlushInterval{1};

}  // namespace

fs::path ContentPath(const fs::path& content, std::string_view relative) { return content / fs::path(std::u8string(relative.begin(), relative.end())); }

std::string HashText(const void* data, size_t size) {
  const XXH128_hash_t hash = XXH3_128bits(data, size);
  return std::format("{:016x}{:016x}", hash.high64, hash.low64);
}

nlohmann::json OutputRecord::ToJson() const {
  nlohmann::json json = {
      {"path", path},
      {"asset", asset},
      {"converter", converter},
      {"version", version},
      {"input", {{"file", input_file}, {"offset", input_offset}, {"size", input_size}, {"hash", input_hash}}},
      {"size", size},
      {"hash", hash},
      {"facts", facts},
  };
  for (const CompanionRecord& companion : companions) json["companions"].push_back({{"path", companion.path}, {"size", companion.size}, {"hash", companion.hash}});
  return json;
}

std::optional<OutputRecord> OutputRecord::FromJson(const nlohmann::json& json) {
  try {
    OutputRecord record;
    record.path = json.at("path").get<std::string>();
    record.asset = json.at("asset").get<std::string>();
    record.converter = json.at("converter").get<std::string>();
    record.version = json.at("version").get<uint32_t>();
    const nlohmann::json& input = json.at("input");
    record.input_file = input.at("file").get<std::string>();
    record.input_offset = input.at("offset").get<uint64_t>();
    record.input_size = input.at("size").get<uint64_t>();
    record.input_hash = input.at("hash").get<std::string>();
    record.size = json.at("size").get<uint64_t>();
    record.hash = json.at("hash").get<std::string>();
    record.facts = json.value("facts", nlohmann::json::object());
    for (const nlohmann::json& companion : json.value("companions", nlohmann::json::array())) record.companions.push_back({companion.at("path").get<std::string>(), companion.at("size").get<uint64_t>(), companion.at("hash").get<std::string>()});
    return record;
  } catch (const nlohmann::json::exception&) {
    return std::nullopt;
  }
}

bool Journal::Open(const fs::path& content) {
  stream_ = std::ofstream(content / kJournal, std::ios::binary | std::ios::app);
  stream_ << "\n";  // the last line there may have been cut short, and the next record is not to continue it
  return bool(stream_);
}

void Journal::Append(const OutputRecord& record) {
  const std::string line = record.ToJson().dump() + "\n";
  std::lock_guard lock(mutex_);
  stream_ << line;
  if (const auto now = std::chrono::steady_clock::now(); now - flushed_ >= kFlushInterval) {
    flushed_ = now;
    stream_.flush();
  }
}

void Journal::Close() {
  std::lock_guard lock(mutex_);
  stream_.close();
}

PreviousInstall LoadPreviousInstall(const fs::path& content) {
  PreviousInstall previous;
  // Each output is taken as it is parsed and dropped from the document, which would hold hundreds of megabytes with all of them.
  bool in_outputs = false;
  const nlohmann::json::parser_callback_t take_outputs = [&](int depth, nlohmann::json::parse_event_t event, nlohmann::json& parsed) {
    if (depth == 1 && event == nlohmann::json::parse_event_t::key) in_outputs = parsed == "outputs";
    if (!in_outputs || depth != 2 || event != nlohmann::json::parse_event_t::object_end) return true;
    if (std::optional<OutputRecord> record = OutputRecord::FromJson(parsed)) previous.outputs[record->path] = std::move(*record);
    return false;
  };
  if (std::ifstream manifest(content / kManifest, std::ios::binary); manifest) {
    const std::string text((std::istreambuf_iterator<char>(manifest)), {});
    const nlohmann::json json = nlohmann::json::parse(text, take_outputs, false);
    if (json.is_object() && json.contains("source")) {
      const nlohmann::json& source = json["source"];
      previous.source = SourceRecord{source.value("kind", ""), source.value("path", ""), source.value("fingerprint", ""), source.value("build_version", "")};
    }
  }
  std::ifstream journal(content / kJournal, std::ios::binary);
  std::string line;
  while (std::getline(journal, line)) {
    const nlohmann::json json = nlohmann::json::parse(line, nullptr, false);
    if (json.is_discarded()) continue;
    if (std::optional<OutputRecord> record = OutputRecord::FromJson(json)) previous.outputs[record->path] = std::move(*record);
  }
  return previous;
}

bool WriteManifest(const fs::path& content, const SourceRecord& source, const std::map<std::string, OutputRecord>& outputs, std::string* why) {
  nlohmann::json json;
  json["layout"] = kLayoutVersion;
  json["converters"] = ConverterVersionsJson();
  json["types"] = ConverterTypesJson();  // which converter makes each asset type, for the native asset service
  json["languages"] = ConverterLanguagesJson(outputs);  // the languages installed, by kind (texts)
  json["source"] = {{"kind", source.kind}, {"path", source.path}, {"fingerprint", source.fingerprint}, {"build_version", source.build_version}};
  // The outputs one a line and each written as it comes, since all of them as one document would take hundreds of megabytes.
  std::string text = json.dump(1);
  text.resize(text.rfind('\n'));  // the closing brace comes after them
  text += ",\n \"outputs\": [";
  const char* before = "\n  ";
  for (const auto& [path, record] : outputs) {
    text += before + record.ToJson().dump();
    before = ",\n  ";
  }
  text += "\n ]\n}\n";
  if (!WriteFileInPlace(content / kManifest, {reinterpret_cast<const uint8_t*>(text.data()), text.size()}, why)) return false;
  std::error_code error;
  fs::remove(content / kJournal, error);
  return true;
}

}  // namespace detip::install
