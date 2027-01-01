// loc detip, native only (loc_detip.h).

#include "game/loc/loc_detip.h"

#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <set>
#include <string>

#include <nlohmann/json.hpp>

#include "game/loc/loc.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"

namespace detip::native::loc {

namespace {

using nlohmann::json;

// Where the tables are, beside the program, and the language every other falls back to.
constexpr std::string_view kFolder = "data/loc";
constexpr std::string_view kFallbackLanguage = "englishus";

using Texts = std::map<std::string, std::string, std::less<>>;

// One language's table read from its file ({"format": 1, "language": ..., "texts": {key: text}}); empty when there is
// none or it does not read.
Texts ReadTable(std::string_view language) {
  Texts texts;
  const std::filesystem::path path = platform::ShippedFolder() / kFolder / ("detip_" + std::string(language) + ".json");
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return texts;
  }
  const json document = json::parse(file, nullptr, false);
  if (document.is_discarded() || !document.contains("texts") || !document["texts"].is_object()) {
    platform::LogWarn("loc: {} does not read as a text table; its texts fall back to English", path.string());
    return texts;
  }
  for (const auto& [key, text] : document["texts"].items()) {
    if (text.is_string()) {
      texts.emplace(key, text.get<std::string>());
    }
  }
  return texts;
}

struct Tables {
  std::mutex lock;
  std::string language;  // the language the own table was read for
  Texts own;
  Texts fallback;
  bool fallbackRead = false;
  std::set<std::string, std::less<>> missing;
};

Tables& State() {
  static Tables tables;
  return tables;
}

}  // namespace

std::string_view locDetipText(std::string_view key) {
  Tables& tables = State();
  const std::lock_guard guard(tables.lock);
  if (!tables.fallbackRead) {
    tables.fallback = ReadTable(kFallbackLanguage);
    tables.fallbackRead = true;
  }
  const std::string_view language = locMainGetWorkspace().languagePrefix;
  if (language != tables.language) {
    tables.language = std::string(language);
    tables.own = language != kFallbackLanguage ? ReadTable(language) : Texts{};
  }
  if (const auto own = tables.own.find(key); own != tables.own.end()) {
    return own->second;
  }
  if (const auto fallback = tables.fallback.find(key); fallback != tables.fallback.end()) {
    return fallback->second;
  }
  const auto [missing, added] = tables.missing.emplace(key);
  if (added) {
    platform::LogWarn("loc: no text for {}", key);
  }
  return *missing;
}

std::string locDetipFormat(std::string_view key, std::initializer_list<std::string_view> values) {
  const std::string_view text = locDetipText(key);
  std::string out;
  out.reserve(text.size());
  for (size_t index = 0; index < text.size(); ++index) {
    if (text[index] == '{' && index + 2 < text.size() && text[index + 1] >= '0' && text[index + 1] <= '9' && text[index + 2] == '}') {
      const size_t place = static_cast<size_t>(text[index + 1] - '0');
      if (place < values.size()) {
        out += *(values.begin() + place);
      }
      index += 2;
      continue;
    }
    out.push_back(text[index]);
  }
  return out;
}

std::u16string locDetipUtf16(std::string_view text) {
  std::u16string out;
  for (size_t index = 0; index < text.size();) {
    const auto byte = static_cast<unsigned char>(text[index]);
    uint32_t code = byte;
    size_t length = 1;
    if (byte >= 0xF0 && index + 3 < text.size()) {
      code = ((byte & 0x07u) << 18) | ((static_cast<unsigned char>(text[index + 1]) & 0x3Fu) << 12) | ((static_cast<unsigned char>(text[index + 2]) & 0x3Fu) << 6) | (static_cast<unsigned char>(text[index + 3]) & 0x3Fu);
      length = 4;
    } else if (byte >= 0xE0 && index + 2 < text.size()) {
      code = ((byte & 0x0Fu) << 12) | ((static_cast<unsigned char>(text[index + 1]) & 0x3Fu) << 6) | (static_cast<unsigned char>(text[index + 2]) & 0x3Fu);
      length = 3;
    } else if (byte >= 0xC0 && index + 1 < text.size()) {
      code = ((byte & 0x1Fu) << 6) | (static_cast<unsigned char>(text[index + 1]) & 0x3Fu);
      length = 2;
    }
    if (code >= 0x10000) {
      code -= 0x10000;
      out.push_back(static_cast<char16_t>(0xD800 + (code >> 10)));
      out.push_back(static_cast<char16_t>(0xDC00 + (code & 0x3FF)));
    } else {
      out.push_back(static_cast<char16_t>(code));
    }
    index += length;
  }
  return out;
}

}  // namespace detip::native::loc
