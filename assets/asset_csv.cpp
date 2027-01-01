// The install's csv reader (asset_csv.h).

#include "assets/asset_csv.h"

#include <charconv>
#include <cstdlib>

#include "assets/asset_content.h"
#include "core/number_text.h"

namespace detip::native::assets {

namespace {

constexpr std::string_view kByteOrderMark = "\xEF\xBB\xBF";

// Splits text into records of fields. A quoted field runs to its closing quote whatever it holds; a record ends at a
// line break outside quotes. A blank line is no record.
void SplitRecords(std::string_view text, std::vector<std::vector<std::string>>& records) {
  std::vector<std::string> record;
  std::string field;
  bool quoted = false;
  bool fieldStarted = false;
  auto endField = [&] {
    record.push_back(std::move(field));
    field.clear();
    fieldStarted = false;
  };
  auto endRecord = [&] {
    if (fieldStarted || !record.empty()) {
      endField();
      records.push_back(std::move(record));
      record.clear();
    }
  };
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    if (quoted) {
      if (c != '"') {
        field += c;
      } else if (i + 1 < text.size() && text[i + 1] == '"') {
        field += '"';
        ++i;
      } else {
        quoted = false;
      }
      continue;
    }
    switch (c) {
      case '"':
        quoted = true;
        fieldStarted = true;
        break;
      case ',':
        endField();
        fieldStarted = true;  // a comma always starts the next field, even an empty last one
        break;
      case '\r':
        break;
      case '\n':
        endRecord();
        break;
      default:
        field += c;
        fieldStarted = true;
        break;
    }
  }
  endRecord();
}

}  // namespace

bool CsvTable::Load(const std::filesystem::path& file, std::string* why) {
  const ContentBytes content = ContentRead(file, why);
  return content && Parse(content.Text(), why);
}

bool CsvTable::Parse(std::string_view text, std::string* why) {
  columns_.clear();
  rows_.clear();
  if (text.starts_with(kByteOrderMark)) {
    text.remove_prefix(kByteOrderMark.size());
  }
  std::vector<std::vector<std::string>> records;
  SplitRecords(text, records);
  if (records.empty()) {
    *why = "no header row";
    return false;
  }
  columns_ = std::move(records.front());
  rows_.assign(std::make_move_iterator(records.begin() + 1), std::make_move_iterator(records.end()));
  return true;
}

int32_t CsvTable::Column(std::string_view name) const {
  for (size_t i = 0; i < columns_.size(); ++i) {
    if (columns_[i] == name) {
      return static_cast<int32_t>(i);
    }
  }
  return -1;
}

std::string_view CsvTable::Field(size_t row, int32_t column) const {
  const std::vector<std::string>& fields = rows_[row];
  if (column < 0 || static_cast<size_t>(column) >= fields.size()) {
    return {};
  }
  return fields[static_cast<size_t>(column)];
}

uint64_t CsvUnsigned(std::string_view field, int base) {
  uint64_t value = 0;
  const std::from_chars_result result = std::from_chars(field.data(), field.data() + field.size(), value, base);
  return result.ec == std::errc() ? value : 0;
}

int64_t CsvSigned(std::string_view field) {
  int64_t value = 0;
  const std::from_chars_result result = std::from_chars(field.data(), field.data() + field.size(), value);
  return result.ec == std::errc() ? value : 0;
}

double CsvDouble(std::string_view field) {
  double value = 0.0;
  const std::from_chars_result result = NumberFromChars(field.data(), field.data() + field.size(), value);
  return result.ec == std::errc() ? value : 0.0;
}

}  // namespace detip::native::assets
