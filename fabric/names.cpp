#include "fabric/names.h"

#include <algorithm>
#include <cctype>

namespace detip::native::fabric {
namespace {

constexpr size_t kMaxName = 64;

bool Refuse(std::string* why, std::string reason) {
  if (why) *why = std::move(reason);
  return false;
}

}  // namespace

std::string Lower(std::string_view text) {
  std::string lower(text);
  std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return c < 0x80 ? static_cast<char>(std::tolower(c)) : static_cast<char>(c); });
  return lower;
}

bool Same(std::string_view a, std::string_view b) { return a.size() == b.size() && Lower(a) == Lower(b); }

bool Within(std::string_view path, std::string_view base) {
  if (path.size() < base.size() || !Same(path.substr(0, base.size()), base)) return false;
  return path.size() == base.size() || path[base.size()] == '/';
}

bool ValidName(std::string_view name, std::string* why) {
  if (name.empty()) return Refuse(why, "a name can't be empty");
  if (name.size() > kMaxName) return Refuse(why, "a name is at most 64 characters");
  const auto plain = [](unsigned char c) { return c < 0x80 && (std::isalnum(c) || c == '_'); };
  if (const auto bad = std::find_if_not(name.begin(), name.end(), plain); bad != name.end()) return Refuse(why, static_cast<unsigned char>(*bad) < 0x80 ? "a name has only letters, digits and _, not '" + std::string(1, *bad) + "'" : std::string("a name has only the letters a to z, digits and _"));
  if (!std::isalpha(static_cast<unsigned char>(name.front()))) return Refuse(why, "a name starts with a letter");
  return true;
}

bool ValidPath(std::string_view path, std::string* why) {
  size_t start = 0;
  for (size_t slash = 0; slash != std::string_view::npos; start = slash + 1) {
    slash = path.find('/', start);
    if (!ValidName(path.substr(start, slash == std::string_view::npos ? std::string_view::npos : slash - start), why)) return false;
  }
  return true;
}

std::string_view ModOf(std::string_view path) { return path.substr(0, path.find('/')); }

std::string_view FolderOf(std::string_view path) { return path.substr(0, path.rfind('/')); }

std::string_view NameOf(std::string_view path) {
  const size_t slash = path.rfind('/');
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

std::string_view InsideMod(std::string_view path) {
  const size_t slash = path.find('/');
  return slash == std::string_view::npos ? std::string_view() : path.substr(slash + 1);
}

std::string Utf8(const std::filesystem::path& path) {
  const std::u8string text = path.generic_u8string();
  return std::string(reinterpret_cast<const char*>(text.data()), text.size());
}

std::filesystem::path PathOf(std::string_view utf8) { return std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(utf8.data()), utf8.size())); }

}  // namespace detip::native::fabric
