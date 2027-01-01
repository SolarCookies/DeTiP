#pragma once

// The installed content's index: content/index.csv, one row per asset the game ships (docs/native_install.md 3.1), and
// from content/manifest.json which installer converter makes each asset type. Read once at start; the made assets
// (asset_made.h) are added after its rows before the game starts, and nothing changes it afterwards, so any thread may read
// it.

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace detip::native::assets {

// One row of index.csv.
struct IndexRow {
  std::string name;       // the asset's full name, "aid_model_..." ("<owner>#<index>" inside another asset's caff)
  uint64_t aid = 0;       // 0 when the index gives none (the inner assets, and the types the installer has no number for yet)
  std::string type;       // the type folder's name: "texture", "misc", "loctext"
  uint32_t timestamp = 0; // from db_index.bin
  std::string version;
  std::string file;       // the installed file from the content root, '/' separated; empty when nothing is installed
  uint64_t size = 0;      // the installed file's size
  bool made = false;      // its file is not the install's but only in memory (asset_made.h)
  std::string source;     // a second name (MakeAlias): the name the install knows the file by

  // The name the install's own tables and files have for it.
  const std::string& SourceName() const { return source.empty() ? name : source; }
};

class Index {
 public:
  // Reads index.csv (and the converter table of manifest.json, when there is one) from the content root. False (with
  // *why) when index.csv cannot be read.
  bool Load(const std::filesystem::path& content, std::string* why);
  bool Loaded() const { return loaded_; }
  // A row after all there are. Its name and aid are not there yet.
  void Add(IndexRow row);

  uint32_t Count() const { return static_cast<uint32_t>(rows_.size()); }
  // How many of them, the first ones, are the install's.
  uint32_t InstalledCount() const { return installed_; }
  const IndexRow& Row(uint32_t index) const { return rows_[index]; }

  // The position of an aid's or a name's row (the name with case ignored, as the aid hash ignores it); -1 for none.
  int32_t FindAid(uint64_t aid) const;
  int32_t FindName(std::string_view name) const;

  // How many rows have the type.
  uint32_t CountOfType(std::string_view type) const;
  // The type name of an aid's type number (its top 7 bits), worked out from the aids the index holds; empty when no row
  // of that number has an aid.
  std::string_view TypeOfNumber(uint32_t number) const;

  // The installer converter that makes assets of the type, from manifest.json's "types"; empty when the installer has
  // none (or the install predates that table).
  std::string_view ConverterOf(std::string_view type) const;

 private:
  void LoadManifest(const std::filesystem::path& content);

  bool loaded_ = false;
  std::vector<IndexRow> rows_;
  uint32_t installed_ = 0;
  std::unordered_map<uint64_t, uint32_t> byAid_;
  std::unordered_map<std::string, uint32_t> byName_;  // lower case names
  std::unordered_map<std::string, uint32_t> typeCounts_;
  std::array<std::string, 128> typeNames_;
  std::unordered_map<std::string, std::string> converters_;  // asset type to converter
};

// Where a row's file is installed.
std::filesystem::path InstalledFile(const std::filesystem::path& content, const IndexRow& row);

// The aid's type number: its top 7 bits.
constexpr uint32_t AidTypeNumber(uint64_t aid) {
  return static_cast<uint32_t>(aid >> 57);
}

// An aid as 16 hex digits, as index.csv writes it.
std::string AidText(uint64_t aid);

}  // namespace detip::native::assets
