// The loctext loader: a language's texts, installed as content/texts/<language>.csv by the installer's text converter
// (install/converters/text.cpp, docs/native_install.md 2.4 and 10.4), given to the game as one native record
// loc::locText_s (game/loc/loc_types.h) for each asset of the csv: its lines sorted by id, each its id, key and text,
// and its collision table. The game reads the record through meGetStringFromTagInOpenAsset (game/loc/loc_main.cpp),
// locTextGetText (game/marker/marker_avatar.cpp), locTextGetTagId and locStringGetString (game/loc/loc_string.cpp).
//
// The csv's columns, found by name (the file is refused naming every one it lacks):
//
//   asset   the asset's aid name, "aid_loctext_..."; the assets come in the order the csv first names them, each row
//           one line of its asset (a row with no id is an asset with no lines)
//   id      the line's string id, four hex digits
//   key     the key the game asks for the line by
//   text    the line's text, UTF-8 (the record keeps it UTF-16, as the game's strings are)
//
// The collision table is not installed: it is the keys whose id is not their hash (locTextKeyHash), in id order, which
// the converter checks is exactly the console's table. An asset naming an id twice is refused, since the lookup by id
// would find only one of them.
//
// The texts load as a bundle (loadTexts): the package manager's init opens the player's language (TextsOpen) and the
// game takes each asset from it by the aid of its name. The text assets made or changed for mods (assets/asset_made.h) are
// put in as they load, so the game finds them there too. A loctext asset is never opened alone through the index (the
// debug database leaves the type out), so the loader has no single asset load.

#include <algorithm>
#include <cctype>
#include <format>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "assets/asset_csv.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/loc/loc_types.h"
#include "platform/platform_log.h"

namespace detip::native::assets {

namespace {

using loc::locText_s;
using loc::locTextLine_s;
using loc::locTextTag_s;

using records::Utf16Of;

// An id cell: one to four hex digits.
bool IdOf(std::string_view field, uint16_t& id) {
  if (field.empty() || field.size() > 4 || !std::all_of(field.begin(), field.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; })) {
    return false;
  }
  id = static_cast<uint16_t>(CsvUnsigned(field, 16));
  return true;
}

// One asset of the csv while it is read: its name and its record.
struct AssetText {
  std::string_view name;
  locText_s text;
};

// UTF-16 to UTF-8, for text that came through Utf16Of.
std::string Utf8Of(std::u16string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    uint32_t c = text[i];
    if (c >= 0xD800 && c < 0xDC00 && i + 1 < text.size()) {
      c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00u);
    }
    if (c < 0x80) {
      out += static_cast<char>(c);
    } else if (c < 0x800) {
      out += {static_cast<char>(0xC0 | c >> 6), static_cast<char>(0x80 | (c & 0x3F))};
    } else if (c < 0x10000) {
      out += {static_cast<char>(0xE0 | c >> 12), static_cast<char>(0x80 | (c >> 6 & 0x3F)), static_cast<char>(0x80 | (c & 0x3F))};
    } else {
      out += {static_cast<char>(0xF0 | c >> 18), static_cast<char>(0x80 | (c >> 12 & 0x3F)), static_cast<char>(0x80 | (c >> 6 & 0x3F)), static_cast<char>(0x80 | (c & 0x3F))};
    }
  }
  return out;
}

// The id of a new key: its hash, or the next one after it no line has (the collision table then gives it).
uint16_t FreeId(const std::vector<locTextLine_s>& lines, std::string_view key) {
  uint16_t id = loc::locTextKeyHash(key);
  while (std::ranges::any_of(lines, [id](const locTextLine_s& line) { return line.id == id; })) {
    ++id;
  }
  return id;
}

// A mod's last word on an asset's lines. A line keeps the id its key had.
void Fill(const MadeText& made, std::string_view language, std::vector<locTextLine_s>& lines) {
  std::vector<TextLine> texts;
  for (const locTextLine_s& line : lines) {
    texts.push_back({line.key, Utf8Of(line.text)});
  }
  made.fill(language, texts);
  std::vector<locTextLine_s> filled;
  std::vector<const TextLine*> added;
  const auto has = [&filled](const std::string& key) { return std::ranges::any_of(filled, [&key](const locTextLine_s& line) { return line.key == key; }); };
  for (const TextLine& text : texts) {
    const auto old = std::ranges::find(lines, text.key, &locTextLine_s::key);
    locTextLine_s line{.id = old != lines.end() ? old->id : uint16_t{0}, .key = text.key, .text = {}};
    if (text.key.empty() || !Utf16Of(text.text, line.text)) {
      platform::LogWarn("assets: {} in {}: the line \"{}\" is left out: it has no key or is not UTF-8", made.name, language, text.key);
    } else if (old == lines.end()) {
      added.push_back(&text);
    } else if (!has(text.key)) {
      filled.push_back(std::move(line));
    }
  }
  // The new keys last, so none takes the id of a line that was there.
  for (const TextLine* const text : added) {
    if (!has(text->key)) {
      locTextLine_s line{.id = FreeId(filled, text->key), .key = text->key, .text = {}};
      Utf16Of(text->text, line.text);
      filled.push_back(std::move(line));
    }
  }
  lines = std::move(filled);
}

// The text assets made or changed for mods, put among the installed ones: a new one at the end, starting with the lines of
// the one it is like.
void AddMade(const TextsRequest& request, std::vector<AssetText>& assets) {
  for (const MadeText& made : request.made) {
    auto asset = std::ranges::find(assets, std::string_view(made.name), &AssetText::name);
    if (asset == assets.end() && !made.added) {
      platform::LogWarn("assets: there is no text asset {} in {} to change", made.name, request.language);
      continue;
    }
    if (asset == assets.end()) {
      const auto like = std::ranges::find(assets, std::string_view(made.like), &AssetText::name);
      if (like == assets.end() && !made.like.empty()) {
        platform::LogWarn("assets: {} starts empty: there is no text asset {} in {}", made.name, made.like, request.language);
      }
      AssetText added{.name = made.name, .text = {}};
      if (like != assets.end()) {
        added.text.lines = like->text.lines;
      }
      assets.push_back(std::move(added));
      asset = std::prev(assets.end());
    }
    Fill(made, request.language, asset->text.lines);
  }
}

// The asset's lines put in id order (the lookup by id is a binary search) and its collision table made from their
// keys. An id there twice is refused through the sheet.
void Finish(AssetText& asset, records::Sheet& sheet) {
  std::vector<locTextLine_s>& lines = asset.text.lines;
  std::stable_sort(lines.begin(), lines.end(), [](const locTextLine_s& a, const locTextLine_s& b) { return a.id < b.id; });
  for (size_t i = 0; i < lines.size(); ++i) {
    if (i > 0 && lines[i].id == lines[i - 1].id) {
      sheet.Refuse(std::format("{} has the id {:04x} twice", asset.name, lines[i].id));
      return;
    }
    const uint16_t hash = loc::locTextKeyHash(lines[i].key);
    if (hash != lines[i].id) {
      asset.text.tags.push_back(locTextTag_s{lines[i].key, hash, lines[i].id});
    }
  }
}

// The bytes the asset system counts for a record: the record, its lines and their strings, its collision table.
uint32_t BytesOf(const locText_s& text) {
  size_t bytes = sizeof(text) + records::BytesOf(text.lines) + records::BytesOf(text.tags);
  for (const locTextLine_s& line : text.lines) {
    bytes += line.key.size() + 1 + 2 * (line.text.size() + 1);
  }
  return static_cast<uint32_t>(bytes);
}

bool LoadTexts(const TextsRequest& request, std::vector<LoadedText>& out, std::string* problem) {
  CsvTable csv;
  if (!csv.Load(request.file, problem)) {
    return false;
  }
  records::Sheet sheet(csv, request.file, "a language's texts");
  const int32_t assetColumn = sheet.Need("asset");
  const int32_t idColumn = sheet.Need("id");
  const int32_t keyColumn = sheet.Need("key");
  const int32_t textColumn = sheet.Need("text");
  if (!sheet.Complete(problem)) {
    return false;
  }

  // The assets in the csv's order, each with its lines.
  std::vector<AssetText> assets;
  std::unordered_map<std::string_view, size_t> byName;
  for (size_t row = 0; row < sheet.Rows(); ++row) {
    const std::string_view name = sheet.Text(row, assetColumn);
    if (name.empty()) {
      sheet.Refuse(std::format("row {} names no asset", row + 1));
      break;
    }
    const auto [found, added] = byName.try_emplace(name, assets.size());
    if (added) {
      assets.push_back({name, {}});
    }
    const std::string_view id = sheet.Text(row, idColumn);
    if (id.empty()) {
      continue;
    }
    locTextLine_s line;
    line.key = sheet.Text(row, keyColumn);
    if (!IdOf(id, line.id) || line.key.empty() || !Utf16Of(sheet.Text(row, textColumn), line.text)) {
      sheet.Refuse(std::format("row {} ({}): its id is not four hex digits, its key is empty or its text is not UTF-8", row + 1, name));
      break;
    }
    assets[found->second].text.lines.push_back(std::move(line));
  }
  AddMade(request, assets);
  for (AssetText& asset : assets) {
    Finish(asset, sheet);
  }
  if (!sheet.Clean(problem)) {
    return false;
  }

  out.reserve(assets.size());
  for (AssetText& asset : assets) {
    LoadedText& loaded = out.emplace_back();
    loaded.name = std::string(asset.name);
    const uint32_t bytes = BytesOf(asset.text);
    if (!records::Give(std::move(asset.text), bytes, loaded.loaded, problem)) {
      return false;
    }
    loaded.loaded.kind = kKindTexts;
  }
  return true;
}

}  // namespace

extern const Loader kLoaderLoctext;
const Loader kLoaderLoctext{
    .type = "loctext",
    .loadTexts = LoadTexts,
};

}  // namespace detip::native::assets
