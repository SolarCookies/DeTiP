#pragma once

// Reading the install's csv files (docs/native_install.md 2.4 and 8): UTF-8 with a byte order mark, a header row, and
// fields quoted only when they hold a comma, a quote or a line break, as the installer writes them.
//
// The renderer reads textures.csv and index.csv itself for now. Once assets exists (the installed content found
// by asset id), the index moves there and the texture cache asks it instead.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::render {

class CsvTable {
 public:
  // The whole file; false when it cannot be read or has no header row.
  bool Read(const std::filesystem::path& file);

  // The index of a header column, or none.
  std::optional<size_t> Column(std::string_view name) const;
  size_t rows() const { return rows_.size(); }
  // A row's field, empty when the row is short.
  std::string_view Field(size_t row, size_t column) const;

 private:
  std::vector<std::string> header_;
  std::vector<std::vector<std::string>> rows_;
};

// Fields as numbers; nothing when the text is empty or not a whole number.
std::optional<uint64_t> ParseUnsigned(std::string_view text, int base = 10);

}  // namespace detip::native::render
