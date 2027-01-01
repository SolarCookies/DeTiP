#pragma once

// What an earlier run left in the content folder. Its outputs are recorded (manifest.h), but a file may have gone since or been cut
// short, and only those still in place are taken as done.

#include <filesystem>
#include <map>
#include <string>

#include "install/install.h"
#include "install/manifest.h"
#include "install/progress.h"

namespace detip::install {

// Drops from `outputs` every record whose file, or a file kept with it, is not in place at its recorded size (with
// Options::verify, its hash too), and removes the .part files of writes that were cut short (write_file.h). The folders are listed
// rather than each file asked for: there are tens of thousands, and one by one they take minutes on a memory card or a hard disk.
// Ends early by Options::stop, with some of it not looked at.
void KeepOutputsInPlace(const std::filesystem::path& content, const Options& options, std::map<std::string, OutputRecord>& outputs, Progress& progress);

}  // namespace detip::install
