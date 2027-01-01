#pragma once

// What the loaders share that fill a native record type from an installed csv or json (docs/native_install.md 10.3,
// "The game reads the converted data, not the original format"): the record handed to the asset service, an aid read
// from the name or the hex digits the installer wrote for it, the numbers a cell holds, and a csv read by column name.
//
// A loader of records reads the installed file into the module's own record struct (vectors, strings, named fields)
// and gives that struct as the asset's data; the game's readers cast assetManOpen's pointer to it. Everything here is
// inline, so a check can link one loader's file alone.
//
//   records::Sheet sheet(csv, request.file, "the character line table");
//   const int32_t pip = sheet.Need("pip");
//   if (!sheet.Complete(problem)) return false;              // names every column the file lacks
//   for (size_t row = 0; row < sheet.Rows(); ++row) line.pip = sheet.Unsigned(row, pip);
//   return sheet.Give(std::move(table), out, problem);      // fails with the first cell that is not a number

#include <bit>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <utility>
#include <vector>

#include "assets/asset_csv.h"
#include "assets/asset_index.h"
#include "assets/loaders/loader.h"
#include "core/native_alloc.h"
#include "core/number_text.h"

namespace detip::native::assets::records {

// The bytes of an aid as every native module keeps it: eight bytes, the top byte first (the guest's byte order,
// asset::LoadAid reads it).
inline constexpr uint32_t kAidBytes = 8;

inline void StoreAid(uint8_t* bytes, uint64_t aid) {
  for (uint32_t i = 0; i < kAidBytes; ++i) {
    bytes[i] = static_cast<uint8_t>(aid >> (8 * (kAidBytes - 1 - i)));
  }
}

// An aid as the installer writes one: an asset's name (its aid from the install's index) or 16 hex digits for an aid
// no asset of the index has. False when the text is neither, or names an asset the index gives no aid.
inline bool ParseAid(std::string_view text, const Index& index, uint64_t* aid) {
  *aid = 0;
  if (text.starts_with("aid_")) {
    const int32_t row = index.FindName(text);
    if (row < 0) {
      return false;
    }
    *aid = index.Row(static_cast<uint32_t>(row)).aid;
    return *aid != 0;
  }
  const auto result = std::from_chars(text.data(), text.data() + text.size(), *aid, 16);
  return text.size() == 16 && result.ec == std::errc() && result.ptr == text.data() + text.size();
}

// A 32 bit word as the installer writes one: a signed decimal (a word read as unsigned may also be written above
// INT32_MAX). Its bits, for a signed or an unsigned field alike.
inline bool ParseWord(std::string_view text, uint32_t* word) {
  int64_t value = 0;
  const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
  if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size() || value < INT32_MIN || value > int64_t{UINT32_MAX}) {
    return false;
  }
  *word = static_cast<uint32_t>(value);
  return true;
}

// A float as the installer writes one: the shortest decimal that reads back to it, or the bits of a value that is not
// a finite number ("0x7fc00000").
inline bool ParseFloat(std::string_view text, float* value) {
  if (text.starts_with("0x")) {
    uint32_t bits = 0;
    const auto result = std::from_chars(text.data() + 2, text.data() + text.size(), bits, 16);
    *value = std::bit_cast<float>(bits);
    return text.size() > 2 && result.ec == std::errc() && result.ptr == text.data() + text.size();
  }
  const auto result = NumberFromChars(text.data(), text.data() + text.size(), *value);
  return !text.empty() && result.ec == std::errc() && result.ptr == text.data() + text.size();
}

// UTF-8 to UTF-16 (the game's wide strings); false for bytes that are not UTF-8.
inline bool Utf16Of(std::string_view text, std::u16string& out) {
  out.clear();
  for (size_t i = 0; i < text.size();) {
    const uint8_t lead = static_cast<uint8_t>(text[i]);
    // The bytes after the lead: 4 for a byte that cannot lead.
    const uint32_t extra = lead < 0x80 ? 0 : lead >= 0xF8 ? 4 : lead >= 0xF0 ? 3 : lead >= 0xE0 ? 2 : lead >= 0xC0 ? 1 : 4;
    if (extra == 4 || i + extra >= text.size()) {
      return false;
    }
    uint32_t c = extra == 0 ? lead : lead & (0x3F >> extra);
    for (uint32_t k = 1; k <= extra; ++k) {
      const uint8_t next = static_cast<uint8_t>(text[i + k]);
      if ((next & 0xC0) != 0x80) {
        return false;
      }
      c = (c << 6) | (next & 0x3F);
    }
    i += extra + 1;
    if ((c >= 0xD800 && c < 0xE000) || c > 0x10FFFF) {
      return false;
    }
    if (c >= 0x10000) {
      c -= 0x10000;
      out += static_cast<char16_t>(0xD800 + (c >> 10));
      out += static_cast<char16_t>(0xDC00 + (c & 0x3FF));
    } else {
      out += static_cast<char16_t>(c);
    }
  }
  return true;
}

// A record handed to the asset service as an asset's data: built in the native allocator (so a Ptr can point at it in
// 32 bit pointer mode) and destroyed when the asset is closed. `bytes` is what the asset system counts as its CPU data.
// A record that is trivially copyable is all in its one block, which the check of a reusable type reads
// (Loaded::blocks); one holding containers is not, so the cache never keeps it.
template <typename T>
bool Give(T&& record, uint32_t bytes, Loaded& out, std::string* problem) {
  using Record = std::remove_cvref_t<T>;
  Record* const made = New<Record>(std::forward<T>(record));
  if (made == nullptr) {
    *problem = "out of memory";
    return false;
  }
  out.kind = kKindRecords;
  out.data = made;
  out.dataSize = bytes;
  out.release = [](void* data) { Delete(static_cast<Record*>(data)); };
  if constexpr (std::is_trivially_copyable_v<Record>) {
    out.blocks = OneBlock;
  }
  return true;
}

// The bytes a vector's elements take, for the asset system's count.
template <typename T>
uint32_t BytesOf(const std::vector<T>& values) {
  return static_cast<uint32_t>(values.size() * sizeof(T));
}

// An installed csv read into a record: its columns found by name, its cells read as the numbers and aids they hold.
// Need notes a column the file lacks and Complete names them all; a cell that is not what it should be is remembered
// (the first one) and Give refuses the record with it, so a fill loop reads cells without checking each.
class Sheet {
 public:
  Sheet(const CsvTable& csv, const std::filesystem::path& file, std::string_view table) : csv_(csv), file_(file), table_(table) {}

  size_t Rows() const { return csv_.RowCount(); }
  const std::vector<std::string>& Columns() const { return csv_.Columns(); }
  std::string_view Text(size_t row, int32_t column) const { return csv_.Field(row, column); }

  // The position of a column the record needs; -1, noted, when the file has none of that name.
  int32_t Need(std::string_view name) {
    const int32_t column = csv_.Column(name);
    if (column < 0) {
      missing_.emplace_back(name);
    }
    return column;
  }
  // The position of a column the record can do without; -1 when the file has none.
  int32_t Find(std::string_view name) const { return csv_.Column(name); }

  // False, with every column Need did not find named, when the file lacks any.
  bool Complete(std::string* problem) const {
    if (missing_.empty()) {
      return true;
    }
    std::string names;
    for (const std::string& name : missing_) {
      names += std::format("{}\"{}\"", names.empty() ? "" : ", ", name);
    }
    *problem = std::format("{} lacks the column{} {} {} needs", file_.string(), missing_.size() == 1 ? "" : "s", names, table_);
    return false;
  }

  // The cell as a word, a float, a byte or an aid (empty for none, when allowed). A bad cell gives 0 and is remembered.
  int32_t Int(size_t row, int32_t column) { return static_cast<int32_t>(Unsigned(row, column)); }
  uint32_t Unsigned(size_t row, int32_t column) {
    uint32_t word = 0;
    if (!ParseWord(Text(row, column), &word)) {
      Bad(row, column, "a whole number");
    }
    return word;
  }
  float Float(size_t row, int32_t column) {
    float value = 0.0f;
    if (!ParseFloat(Text(row, column), &value)) {
      Bad(row, column, "a number");
    }
    return value;
  }
  uint16_t Half(size_t row, int32_t column) {
    uint32_t value = 0;
    if (!ParseWord(Text(row, column), &value) || value > 0xFFFF) {
      Bad(row, column, "a number from 0 to 65535");
    }
    return static_cast<uint16_t>(value);
  }
  uint8_t Byte(size_t row, int32_t column) {
    uint32_t value = 0;
    if (!ParseWord(Text(row, column), &value) || value > 0xFF) {
      Bad(row, column, "a number from 0 to 255");
    }
    return static_cast<uint8_t>(value);
  }
  void Aid(size_t row, int32_t column, const Index& index, uint8_t* bytes, bool emptyIsNone = true) {
    const std::string_view text = Text(row, column);
    uint64_t aid = 0;
    if (!(emptyIsNone && text.empty()) && !ParseAid(text, index, &aid)) {
      Bad(row, column, "an asset of the install or 16 hex digits");
    }
    StoreAid(bytes, aid);
  }

  // Remembers a problem of the file's own (the first one), outside any one cell.
  void Refuse(std::string why) {
    if (error_.empty()) {
      error_ = std::move(why);
    }
  }

  // False, with the problem a cell or Refuse found (its file named), when there is one. For a file that fills several
  // records (a language's texts) or a table read once and kept (textures.csv); Give checks it itself.
  bool Clean(std::string* problem) const {
    if (!error_.empty()) {
      *problem = std::format("{}: {}", file_.string(), error_);
      return false;
    }
    return true;
  }

  // The record given as the asset's data, unless a cell or Refuse found a problem.
  template <typename T>
  bool Give(T&& record, uint32_t bytes, Loaded& out, std::string* problem) const {
    return Clean(problem) && records::Give(std::forward<T>(record), bytes, out, problem);
  }

 private:
  void Bad(size_t row, int32_t column, std::string_view what) {
    const std::string_view name = column >= 0 && static_cast<size_t>(column) < csv_.Columns().size() ? std::string_view(csv_.Columns()[static_cast<size_t>(column)]) : std::string_view("?");
    Refuse(std::format("row {} column \"{}\": \"{}\" is not {}", row + 1, name, Text(row, column), what));
  }

  const CsvTable& csv_;
  const std::filesystem::path& file_;
  std::string_view table_;
  std::vector<std::string> missing_;
  std::string error_;
};

}  // namespace detip::native::assets::records
