#pragma once

// Writing the install's csv files (docs/native_install.md 2.4): UTF-8 with a byte order mark, so spreadsheet programs
// read it as UTF-8, a header row, and fields quoted only when they hold a comma, a quote or a line break.

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace detip::install {

class CsvWriter {
 public:
  // Opens `file` for writing (made again) and writes the header row; false when it can't be opened.
  bool Open(const std::filesystem::path& file, const std::vector<std::string>& columns);
  void Row(const std::vector<std::string>& fields);
  // Closes the file; false when anything failed to write.
  bool Close();

 private:
  void Line(const std::vector<std::string>& fields);

  std::ofstream stream_;
};

// One field as csv writes it.
std::string CsvField(std::string_view text);

}  // namespace detip::install
