// The installed content's index (asset_index.h).

#include "assets/asset_index.h"

#include <algorithm>
#include <cctype>
#include <format>

#include <nlohmann/json.hpp>

#include "assets/asset_csv.h"
#include "core/byte_text.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::assets {

namespace {

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return lower;
}

}  // namespace

std::filesystem::path InstalledFile(const std::filesystem::path& content, const IndexRow& row) {
  return content / std::filesystem::path(std::u8string(row.file.begin(), row.file.end()));
}

std::string AidText(uint64_t aid) {
  return std::format("{:016x}", aid);
}

bool Index::Load(const std::filesystem::path& content, std::string* why) {
  CsvTable table;
  if (!table.Load(content / "index.csv", why)) {
    return false;
  }
  const int32_t name = table.Column("name");
  const int32_t aid = table.Column("aid");
  const int32_t type = table.Column("type");
  const int32_t timestamp = table.Column("timestamp");
  const int32_t version = table.Column("version");
  const int32_t file = table.Column("file");
  const int32_t size = table.Column("size");
  if (name < 0 || aid < 0 || type < 0 || file < 0) {
    *why = "index.csv lacks one of its columns name, aid, type and file";
    return false;
  }
  rows_.reserve(table.RowCount());
  for (size_t i = 0; i < table.RowCount(); ++i) {
    IndexRow row;
    row.name = table.Field(i, name);
    row.aid = CsvUnsigned(table.Field(i, aid), 16);
    row.type = table.Field(i, type);
    row.timestamp = static_cast<uint32_t>(CsvUnsigned(table.Field(i, timestamp)));
    row.version = table.Field(i, version);
    row.file = table.Field(i, file);
    row.size = CsvUnsigned(table.Field(i, size));
    Add(std::move(row));
  }
  installed_ = Count();
  LoadManifest(content);
  loaded_ = true;
  return true;
}

void Index::Add(IndexRow row) {
  const uint32_t position = Count();
  if (row.aid != 0) {
    byAid_.emplace(row.aid, position);
    std::string& typeName = typeNames_[AidTypeNumber(row.aid)];
    if (typeName.empty()) {
      typeName = row.type;
    }
  }
  byName_.emplace(Lower(row.name), position);
  ++typeCounts_[row.type];
  rows_.push_back(std::move(row));
}

// The manifest's "types" table: which converter makes each asset type. Its outputs list (every installed file, tens of
// megabytes) is skipped as it is parsed, never kept.
void Index::LoadManifest(const std::filesystem::path& content) {
  std::vector<uint8_t> bytes;
  if (!platform::ReadWholeFile(content / "manifest.json", bytes)) {
    platform::LogWarn("assets: the install has no manifest.json; which types it converts is not known");
    return;
  }
  const nlohmann::json::parser_callback_t skipOutputs = [](int depth, nlohmann::json::parse_event_t event, nlohmann::json& parsed) {
    return !(depth == 1 && event == nlohmann::json::parse_event_t::key && parsed == "outputs");
  };
  const nlohmann::json manifest = nlohmann::json::parse(TextOf(bytes), skipOutputs, false);
  if (!manifest.is_object()) {
    platform::LogWarn("assets: manifest.json does not parse; which types the install converts is not known");
    return;
  }
  const auto types = manifest.find("types");
  if (types == manifest.end() || !types->is_object()) {
    platform::LogWarn("assets: manifest.json has no types table (an install made before it); run the installer again to tell missing converters from missing files");
    return;
  }
  for (const auto& [type, converter] : types->items()) {
    if (converter.is_string()) {
      converters_[type] = converter.get<std::string>();
    }
  }
}

int32_t Index::FindAid(uint64_t aid) const {
  const auto found = byAid_.find(aid);
  return found == byAid_.end() ? -1 : static_cast<int32_t>(found->second);
}

int32_t Index::FindName(std::string_view name) const {
  const auto found = byName_.find(Lower(name));
  return found == byName_.end() ? -1 : static_cast<int32_t>(found->second);
}

uint32_t Index::CountOfType(std::string_view type) const {
  const auto found = typeCounts_.find(std::string(type));
  return found == typeCounts_.end() ? 0 : found->second;
}

std::string_view Index::TypeOfNumber(uint32_t number) const {
  return number < typeNames_.size() ? std::string_view(typeNames_[number]) : std::string_view();
}

std::string_view Index::ConverterOf(std::string_view type) const {
  const auto found = converters_.find(std::string(type));
  return found == converters_.end() ? std::string_view() : std::string_view(found->second);
}

}  // namespace detip::native::assets
