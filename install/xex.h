#pragma once

// The game's executable, default.xex (docs/native_install.md): an XEX2 file, its image (the PE the console loaded)
// encrypted with AES-128 and stored in blocks. The installer reads its resources from it: the title's SPA (its stats
// and achievements schema, an XDBF named after the title id).
//
// The image is decrypted with the file's own key, which the retail key decrypts (every retail XEX has it; a devkit
// build's is all zeros), and rebuilt from its blocks. Basic compression (blocks of data then zeros) and none are read;
// LZX ("normal") compression is not, which a retail TiP disc does not use.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::install {

// A resource of an XEX2 file, by its name ("4D53085F"): its bytes, or none with *why.
std::optional<std::vector<uint8_t>> XexResource(std::span<const uint8_t> xex, std::string_view name, std::string* why);

}  // namespace detip::install
