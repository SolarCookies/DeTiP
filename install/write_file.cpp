#include "install/write_file.h"

#include <cerrno>
#include <fstream>
#include <system_error>

namespace detip::install {

namespace fs = std::filesystem;

bool WriteFileInPlace(const fs::path& target, std::span<const uint8_t> bytes, std::string* why) {
  std::error_code error;
  fs::path part = target;
  part += ".part";
  errno = 0;
  std::ofstream stream(part, std::ios::binary | std::ios::trunc);
  if (!stream) {  // mostly the folder is there, and asking for it each time costs as much as the file on a memory card
    fs::create_directories(target.parent_path(), error);
    errno = 0;
    stream.clear();
    stream.open(part, std::ios::binary | std::ios::trunc);
  }
  stream.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  stream.close();  // the last of it goes to the disk here, and may not fit
  if (!stream) {
    const int reason = errno;
    *why = "could not write " + part.string() + (reason != 0 ? ": " + std::generic_category().message(reason) : std::string());
    return false;
  }
  fs::rename(part, target, error);
  if (error) {
    *why = "could not put " + target.string() + " in place: " + error.message();
    return false;
  }
  return true;
}

}  // namespace detip::install
