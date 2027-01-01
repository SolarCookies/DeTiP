#include "assets/asset_made.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <format>
#include <optional>
#include <utility>

#include "assets/asset_made_store.h"
#include "assets/loaders/loader.h"
#include "assets/loaders/loader_records.h"
#include "game/asset/asset.h"
#include "platform/platform_log.h"

namespace detip::native::assets {

namespace {

constexpr std::string_view kPrefix = "aid_";
constexpr size_t kLongestName = 86;  // the game's lists of assets keep 87 bytes a name (asset::kAidStringSize)
constexpr std::string_view kTexture = "texture";
constexpr std::string_view kTexts = "loctext";
constexpr std::string_view kFolder = "made/";  // where the files would be under the content root; they are only in memory
constexpr uint32_t kMadeTimestamp = 1;         // any but 0, which says an asset is not there
constexpr uint32_t kLargestSide = 4096;

struct Store {
  std::vector<MadePicture> pictures;
  std::vector<MadeText> texts;
  bool closed = false;
};

Store& Made() {
  static Store store;
  return store;
}

// The type an asset's name gives: the word after "aid_", empty when the name is not one.
std::string_view TypeOf(std::string_view name) {
  const auto allowed = [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'; };
  if (!name.starts_with(kPrefix) || name.size() > kLongestName || !std::ranges::all_of(name, allowed)) {
    return {};
  }
  const size_t end = name.find('_', kPrefix.size());
  return end == std::string_view::npos || end + 1 == name.size() ? std::string_view() : name.substr(kPrefix.size(), end - kPrefix.size());
}

// The aid the game makes of a name (asset_id.cpp).
uint64_t AidOf(const std::string& name) {
  uint8_t bytes[records::kAidBytes];
  asset::statsCommonGetStatsAidFromTag(name.c_str(), bytes);
  uint64_t aid = 0;
  for (const uint8_t byte : bytes) {
    aid = aid << 8 | byte;
  }
  return aid;
}

// A new asset's row with its name, type and aid; none, with why, when the name will not do.
std::optional<IndexRow> NewRow(std::string_view name, std::string* why) {
  const Index& index = ServiceIndex();
  const std::string_view type = TypeOf(name);
  if (Made().closed) {
    *why = "the game has started";
  } else if (type.empty()) {
    *why = std::format("it is not a name for an asset: \"aid_\", a type and a name in lower case letters, digits and _, at most {} of them", kLongestName);
  } else if (asset::meGetTypeFromName(std::string(type).c_str()) < 0) {
    *why = std::format("the game has no assets of the type {}", type);
  } else if (index.FindName(name) >= 0) {
    *why = "there is an asset of that name";
  } else {
    IndexRow row{.name = std::string(name), .type = std::string(type), .timestamp = kMadeTimestamp};
    row.aid = AidOf(row.name);
    if (const int32_t other = index.FindAid(row.aid); other >= 0) {
      *why = std::format("the game cannot tell it from {}, whose name gives the same id", index.Row(static_cast<uint32_t>(other)).name);
      return std::nullopt;
    }
    return row;
  }
  return std::nullopt;
}

bool Fail(std::string_view name, std::string* why) {
  *why = std::format("{} cannot be made: {}", name, *why);
  return false;
}

// Adds a row whose file is only in memory.
void AddWithFile(IndexRow row, ContentBytes file) {
  row.file = std::string(kFolder) + row.name;
  row.size = file.Size();
  row.made = true;
  ContentProvide(ServiceContent() / row.file, std::move(file));
  ServiceIndex().Add(std::move(row));
}

// One level of a picture, its texels in blue, green, red and alpha order.
struct Level {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> bgra;
};

// The next smaller level: each texel the average of the four below it, their colours weighed by how opaque they are, so
// what is hidden behind a clear texel does not show at the edges.
Level Smaller(const Level& from) {
  Level to{.width = std::max(from.width / 2, 1u), .height = std::max(from.height / 2, 1u)};
  to.bgra.resize(size_t{to.width} * to.height * 4);
  for (uint32_t y = 0; y < to.height; ++y) {
    for (uint32_t x = 0; x < to.width; ++x) {
      std::array<uint32_t, 4> sum{};
      std::array<uint32_t, 3> plain{};
      for (uint32_t corner = 0; corner < 4; ++corner) {
        const uint32_t fromX = std::min(x * 2 + (corner & 1), from.width - 1);
        const uint32_t fromY = std::min(y * 2 + (corner >> 1), from.height - 1);
        const uint8_t* const texel = &from.bgra[(size_t{fromY} * from.width + fromX) * 4];
        for (size_t c = 0; c < 3; ++c) {
          sum[c] += uint32_t{texel[c]} * texel[3];
          plain[c] += texel[c];
        }
        sum[3] += texel[3];
      }
      uint8_t* const out = &to.bgra[(size_t{y} * to.width + x) * 4];
      for (size_t c = 0; c < 3; ++c) {
        out[c] = static_cast<uint8_t>(sum[3] != 0 ? (sum[c] + sum[3] / 2) / sum[3] : (plain[c] + 2) / 4);
      }
      out[3] = static_cast<uint8_t>((sum[3] + 2) / 4);
    }
  }
  return to;
}

// The DDS of a picture as the installer writes the game's B8G8R8A8 textures: a header of 32 bit words, then each level.
std::vector<uint8_t> DdsOf(Level level, uint32_t levels) {
  constexpr size_t kHeaderWords = 32;
  std::array<uint32_t, kHeaderWords> header{};
  header[0] = 0x20534444;                    // "DDS "
  header[1] = 124;                           // the header's size
  header[2] = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000 | 0x20000;  // caps, height, width, pitch, pixel format and level count are given
  header[3] = level.height;
  header[4] = level.width;
  header[5] = level.width * 4;
  header[7] = levels;
  header[19] = 32;                           // the pixel format's size
  header[20] = 0x40 | 0x1;                   // colours by masks, with an alpha
  header[22] = 32;                           // bits a texel
  header[23] = 0x00FF0000;
  header[24] = 0x0000FF00;
  header[25] = 0x000000FF;
  header[26] = 0xFF000000;
  header[27] = 0x1000 | 0x8 | 0x400000;      // a texture with smaller levels
  std::vector<uint8_t> file(sizeof(header));
  std::memcpy(file.data(), header.data(), sizeof(header));
  for (uint32_t i = 0; i < levels; ++i) {
    if (i != 0) {
      level = Smaller(level);
    }
    file.insert(file.end(), level.bgra.begin(), level.bgra.end());
  }
  return file;
}

}  // namespace

std::span<const MadePicture> MadePictures() {
  return Made().pictures;
}

std::span<const MadeText> MadeTexts() {
  return Made().texts;
}

bool HasAsset(std::string_view name) {
  return ServiceIndex().FindName(name) >= 0;
}

ContentBytes ReadAsset(std::string_view name, std::string* why) {
  const Index& index = ServiceIndex();
  const int32_t position = index.FindName(name);
  if (position < 0) {
    *why = std::format("there is no asset {}", name);
    return {};
  }
  const IndexRow& row = index.Row(static_cast<uint32_t>(position));
  if (row.file.empty()) {
    *why = std::format("the install has no file for {}", name);
    return {};
  }
  return ContentRead(ServiceContent() / row.file, why);
}

bool MakeAsset(std::string_view name, std::vector<uint8_t> file, std::string* why) {
  std::optional<IndexRow> row = NewRow(name, why);
  if (!row) {
    return Fail(name, why);
  }
  if (const Loader* const loader = FindLoader(row->type); loader == nullptr || loader->load == nullptr) {
    *why = std::format("nothing loads an asset of the type {} by itself", row->type);
    return Fail(name, why);
  }
  AddWithFile(std::move(*row), ContentBytes(std::move(file)));
  return true;
}

bool MakeAlias(std::string_view name, std::string_view installed, std::string* why) {
  std::optional<IndexRow> row = NewRow(name, why);
  if (!row) {
    return Fail(name, why);
  }
  Index& index = ServiceIndex();
  const int32_t position = index.FindName(installed);
  if (position < 0) {
    *why = std::format("there is no asset {}", installed);
    return Fail(name, why);
  }
  const IndexRow& of = index.Row(static_cast<uint32_t>(position));
  if (of.type != row->type) {
    *why = std::format("{} is of another type", installed);
    return Fail(name, why);
  }
  row->file = of.file;
  row->size = of.size;
  row->version = of.version;
  row->made = of.made;
  row->source = of.SourceName();
  index.Add(std::move(*row));
  return true;
}

bool MakeTexture(std::string_view name, uint32_t width, uint32_t height, std::span<const uint8_t> rgba, std::string* why) {
  std::optional<IndexRow> row = NewRow(name, why);
  if (!row) {
    return Fail(name, why);
  }
  if (row->type != kTexture) {
    *why = "a texture's name starts with aid_texture_";
    return Fail(name, why);
  }
  if (width == 0 || height == 0 || width > kLargestSide || height > kLargestSide || rgba.size() != size_t{width} * height * 4) {
    *why = std::format("a picture of {} by {} with {} bytes: a side is 1 to {} texels of four bytes each", width, height, rgba.size(), kLargestSide);
    return Fail(name, why);
  }
  Level level{.width = width, .height = height, .bgra = {rgba.begin(), rgba.end()}};
  for (size_t at = 0; at < level.bgra.size(); at += 4) {
    std::swap(level.bgra[at], level.bgra[at + 2]);
  }
  const uint32_t levels = static_cast<uint32_t>(std::bit_width(std::max(width, height)));
  const ContentBytes dds(DdsOf(std::move(level), levels));
  Made().pictures.push_back({.name = row->name, .aid = row->aid, .width = width, .height = height, .levels = levels, .dds = dds});
  AddWithFile(std::move(*row), dds);
  return true;
}

bool MakeTexts(std::string_view name, std::string_view like, TextsFill fill, std::string* why) {
  std::optional<IndexRow> row = NewRow(name, why);
  if (row && row->type != kTexts) {
    *why = "a text asset's name starts with aid_loctext_";
    row.reset();
  } else if (row && !like.empty() && !HasAsset(like)) {
    *why = std::format("there is no asset {}", like);
    row.reset();
  }
  if (!row) {
    return Fail(name, why);
  }
  ServiceIndex().Add(std::move(*row));  // with no file: its lines come with a language
  Made().texts.push_back({.name = std::string(name), .like = std::string(like), .fill = std::move(fill), .added = true});
  return true;
}

void ChangeTexts(std::string_view name, TextsFill fill) {
  if (Made().closed) {
    platform::LogWarn("assets: the texts of {} stay as they are: the game has started", name);
    return;
  }
  Made().texts.push_back({.name = std::string(name), .like = {}, .fill = std::move(fill)});
}

void CloseMade() {
  Made().closed = true;
  const Index& index = ServiceIndex();
  if (const uint32_t made = index.Count() - index.InstalledCount(); made != 0 || !Made().texts.empty()) {
    const auto changed = std::ranges::count(Made().texts, false, &MadeText::added);
    platform::LogInfo("assets: {} assets made for mods, {} changes of installed texts", made, changed);
  }
}

}  // namespace detip::native::assets
