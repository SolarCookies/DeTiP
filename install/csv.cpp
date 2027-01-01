#include "install/csv.h"

namespace detip::install {

std::string CsvField(std::string_view text) {
  if (text.find_first_of(",\"\r\n") == std::string_view::npos) {
    return std::string(text);
  }
  std::string quoted = "\"";
  for (const char c : text) {
    if (c == '"') quoted += '"';
    quoted += c;
  }
  quoted += '"';
  return quoted;
}

bool CsvWriter::Open(const std::filesystem::path& file, const std::vector<std::string>& columns) {
  stream_ = std::ofstream(file, std::ios::binary | std::ios::trunc);
  if (!stream_) return false;
  stream_ << "\xEF\xBB\xBF";
  Line(columns);
  return bool(stream_);
}

void CsvWriter::Row(const std::vector<std::string>& fields) { Line(fields); }

bool CsvWriter::Close() {
  stream_.close();
  return !stream_.fail();
}

void CsvWriter::Line(const std::vector<std::string>& fields) {
  std::string line;
  for (size_t i = 0; i < fields.size(); ++i) {
    if (i) line += ',';
    line += CsvField(fields[i]);
  }
  line += "\r\n";
  stream_ << line;
}

}  // namespace detip::install
