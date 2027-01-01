#pragma once

// Reading the install's csv files (docs/native_install.md 2.4): UTF-8, a byte order mark first (skipped), a header row,
// fields quoted only when they hold a comma, a quote or a line break (a quote inside doubled), lines ended by "\r\n" or
// "\n". The index and every csv a loader reads go through this one reader.
//
//   CsvTable table;
//   if (!table.Load(path, &why)) ...
//   const int32_t name = table.Column("name");
//   for (size_t row = 0; row < table.RowCount(); ++row) use(table.Field(row, name));

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::assets {

class CsvTable {
 public:
  // Reads the whole file (through the content layer, asset_content.h). False (with *why) when it cannot be read or has
  // no header row.
  bool Load(const std::filesystem::path& file, std::string* why);
  // Parses csv text already in memory.
  bool Parse(std::string_view text, std::string* why);

  const std::vector<std::string>& Columns() const { return columns_; }
  // The position of a column by its header name, -1 when the header has none.
  int32_t Column(std::string_view name) const;

  size_t RowCount() const { return rows_.size(); }
  // A field of a row; empty for a column past the row's end or a column of -1.
  std::string_view Field(size_t row, int32_t column) const;
  const std::vector<std::string>& Row(size_t row) const { return rows_[row]; }

 private:
  std::vector<std::string> columns_;
  std::vector<std::vector<std::string>> rows_;
};

// A field as a number: 0 when it is empty or not a number.
uint64_t CsvUnsigned(std::string_view field, int base = 10);
int64_t CsvSigned(std::string_view field);
double CsvDouble(std::string_view field);

}  // namespace detip::native::assets
