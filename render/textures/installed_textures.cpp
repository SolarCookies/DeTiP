#include "render/textures/installed_textures.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <cstring>
#include <format>
#include <iterator>
#include <optional>

#include "core/frame_stats.h"
#include "core/profile.h"
#include "render/frame/frame_bindings.h"
#include "render/render_log.h"
#include "render/textures/install_csv.h"
#include "render/textures/texture_alpha.h"

namespace detip::native::render {

namespace {

// Names are matched as the game's hash matches them: ignoring case.
std::string Lowered(std::string_view name) {
  std::string lowered(name);
  std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return lowered;
}

// textures.csv's swizzle, four of r, g, b, a, 0 and 1 in the DDS format's own channels; identity when malformed.
Swizzle SwizzleOf(std::string_view text) {
  Swizzle swizzle;
  if (text.size() != 4) {
    return swizzle;
  }
  for (size_t i = 0; i < 4; ++i) {
    if (std::string_view("rgba01").find(text[i]) == std::string_view::npos) {
      return Swizzle();
    }
    swizzle.channels[i] = text[i];
  }
  return swizzle;
}

// One texel of an uncompressed format as its own red, green, blue and alpha (a channel the format lacks reads as 0,
// alpha as 255, as a sampler reads it).
std::array<uint8_t, 4> TexelOf(rhi::Format format, const uint8_t* at) {
  switch (format) {
    case rhi::Format::kRGBA8: return {at[0], at[1], at[2], at[3]};
    case rhi::Format::kBGRA8: return {at[2], at[1], at[0], at[3]};
    case rhi::Format::kR8: return {at[0], 0, 0, 255};
    case rhi::Format::kRG8: return {at[0], at[1], 0, 255};
    default: return {0, 0, 0, 255};
  }
}

// Whether the swizzle can be applied to texels of this format on the CPU.
// A 565 colour as 0 to 1.
void Colour565(uint16_t packed, float out[3]) {
  out[0] = float((packed >> 11) & 31) / 31.0f;
  out[1] = float((packed >> 5) & 63) / 63.0f;
  out[2] = float(packed & 31) / 31.0f;
}

// The mean colour of a BC1 style colour block (BC1's, and BC2's and BC3's after their alpha): its two end colours, the
// two between them (or one and black, BC1's three colour mode) and each texel's pick of the four.
void BlockAverage(const uint8_t* block, bool three_colour_mode, float out[3]) {
  const uint16_t c0 = uint16_t(block[0] | block[1] << 8);
  const uint16_t c1 = uint16_t(block[2] | block[3] << 8);
  float palette[4][3];
  Colour565(c0, palette[0]);
  Colour565(c1, palette[1]);
  const bool four = !three_colour_mode || c0 > c1;
  for (int c = 0; c < 3; ++c) {
    palette[2][c] = four ? (2.0f * palette[0][c] + palette[1][c]) / 3.0f : (palette[0][c] + palette[1][c]) * 0.5f;
    palette[3][c] = four ? (palette[0][c] + 2.0f * palette[1][c]) / 3.0f : 0.0f;
  }
  const uint32_t picks = uint32_t(block[4]) | uint32_t(block[5]) << 8 | uint32_t(block[6]) << 16 | uint32_t(block[7]) << 24;
  out[0] = out[1] = out[2] = 0.0f;
  for (uint32_t texel = 0; texel < 16; ++texel) {
    const uint32_t pick = (picks >> (texel * 2)) & 3;
    for (int c = 0; c < 3; ++c) {
      out[c] += palette[pick][c] / 16.0f;
    }
  }
}

// A BC1 style colour block's (BC1's, and BC2's and BC3's after their alpha) 16 texels as RGB8, row by row.
void BlockTexels(const uint8_t* block, bool three_colour_mode, uint8_t (&out)[16][3]) {
  const uint16_t c0 = uint16_t(block[0] | block[1] << 8);
  const uint16_t c1 = uint16_t(block[2] | block[3] << 8);
  float palette[4][3];
  Colour565(c0, palette[0]);
  Colour565(c1, palette[1]);
  const bool four = !three_colour_mode || c0 > c1;
  for (int c = 0; c < 3; ++c) {
    palette[2][c] = four ? (2.0f * palette[0][c] + palette[1][c]) / 3.0f : (palette[0][c] + palette[1][c]) * 0.5f;
    palette[3][c] = four ? (palette[0][c] + 2.0f * palette[1][c]) / 3.0f : 0.0f;
  }
  const uint32_t picks = uint32_t(block[4]) | uint32_t(block[5]) << 8 | uint32_t(block[6]) << 16 | uint32_t(block[7]) << 24;
  for (uint32_t texel = 0; texel < 16; ++texel) {
    const uint32_t pick = (picks >> (texel * 2)) & 3;
    for (int c = 0; c < 3; ++c) {
      out[texel][c] = uint8_t(palette[pick][c] * 255.0f + 0.5f);
    }
  }
}

// The level a texture's average is taken from: its first no wider than this, so the average sees the texture's parts.
constexpr uint32_t kAverageSide = 64;

// The colour a texture sheds as light (an emissive texture's, docs/native_deferred.md 11.8): the mean of its colours
// weighted by their brightness, over its first element and face at its first level no wider than kAverageSide, so its
// glowing parts give the colour and the dark texels around them do not dilute it to grey (block compressed textures by
// each 4 x 4 block's mean). Black for a texture with no light in it. The formats the install's colour textures come in
// (RGBA8, BGRA8, BC1, BC2, BC3); false for the rest.
bool AverageOf(const DdsImage& dds, float out[3]) {
  uint32_t level = 0;
  while (level + 1 < dds.levels() && std::max(1u, dds.width() >> level) > kAverageSide) {
    ++level;
  }
  const std::span<const uint8_t> data = dds.Level(0, 0, level);
  const rhi::Format format = dds.format();
  double sum[3] = {};
  double weight = 0.0;
  const auto add = [&](const float colour[3]) {
    const double brightness = 0.299 * colour[0] + 0.587 * colour[1] + 0.114 * colour[2];
    for (int c = 0; c < 3; ++c) {
      sum[c] += colour[c] * brightness;
    }
    weight += brightness;
  };
  if (format == rhi::Format::kBC1 || format == rhi::Format::kBC2 || format == rhi::Format::kBC3) {
    const size_t block_bytes = format == rhi::Format::kBC1 ? 8 : 16;
    const size_t colour_at = format == rhi::Format::kBC1 ? 0 : 8;
    if (data.size() < block_bytes) {
      return false;
    }
    for (size_t at = 0; at + block_bytes <= data.size(); at += block_bytes) {
      float block[3];
      BlockAverage(data.data() + at + colour_at, format == rhi::Format::kBC1, block);
      add(block);
    }
  } else if (format == rhi::Format::kRGBA8 || format == rhi::Format::kBGRA8) {
    if (data.size() < 4) {
      return false;
    }
    for (size_t at = 0; at + 4 <= data.size(); at += 4) {
      const std::array<uint8_t, 4> texel = TexelOf(format, data.data() + at);
      const float colour[3] = {texel[0] / 255.0f, texel[1] / 255.0f, texel[2] / 255.0f};
      add(colour);
    }
  } else {
    return false;
  }
  for (int c = 0; c < 3; ++c) {
    out[c] = weight > 0.0 ? float(sum[c] / weight) : 0.0f;
  }
  return true;
}

bool Swizzlable(rhi::Format format) {
  return format == rhi::Format::kRGBA8 || format == rhi::Format::kBGRA8 || format == rhi::Format::kR8 || format == rhi::Format::kRG8;
}

// A level's texels through the swizzle, as RGBA8.
std::vector<uint8_t> Swizzled(std::span<const uint8_t> data, rhi::Format format, const Swizzle& swizzle) {
  const uint32_t bytes = rhi::InfoOf(format).block_bytes;
  const size_t texels = data.size() / bytes;
  std::vector<uint8_t> out(texels * 4);
  for (size_t t = 0; t < texels; ++t) {
    const std::array<uint8_t, 4> in = TexelOf(format, data.data() + t * bytes);
    for (size_t c = 0; c < 4; ++c) {
      switch (swizzle.channels[c]) {
        case 'r': out[t * 4 + c] = in[0]; break;
        case 'g': out[t * 4 + c] = in[1]; break;
        case 'b': out[t * 4 + c] = in[2]; break;
        case 'a': out[t * 4 + c] = in[3]; break;
        case '0': out[t * 4 + c] = 0; break;
        default: out[t * 4 + c] = 255; break;
      }
    }
  }
  return out;
}

uint32_t RoundUp(uint32_t value, uint32_t multiple) {
  return (value + multiple - 1) / multiple * multiple;
}

// The reader threads reading ahead: a few, as the reads mostly wait on the disk and more would only crowd it.
constexpr size_t kReaders = 4;

}  // namespace

InstalledTextures::~InstalledTextures() {
  {
    std::lock_guard lock(read_mutex_);
    stopping_ = true;
  }
  read_changed_.notify_all();
  for (std::thread& reader : readers_) {
    reader.join();
  }
}

bool InstalledTextures::Open(const std::filesystem::path& install, std::vector<TextureInfo> made) {
  content_ = install / "content";
  infos_.clear();
  by_aid_.clear();
  by_name_.clear();
  if (!ReadTextures(content_ / "textures.csv")) {
    return false;
  }
  ReadFileSizes(content_ / "index.csv");
  for (TextureInfo& info : made) {
    Add(std::move(info));
  }
  LogInfo("textures: {} installed textures in {} ({} with an aid)", infos_.size(), content_.string(), by_aid_.size());
  return true;
}

bool InstalledTextures::ReadTextures(const std::filesystem::path& file) {
  CsvTable table;
  if (!table.Read(file)) {
    LogError("textures: cannot read {}", file.string());
    return false;
  }
  const char* const kColumns[] = {"name", "aid", "owner", "file", "format", "width", "height", "levels", "type", "frames", "fps", "swizzle"};
  size_t columns[std::size(kColumns)] = {};
  for (size_t i = 0; i < std::size(kColumns); ++i) {
    const std::optional<size_t> column = table.Column(kColumns[i]);
    if (!column) {
      LogError("textures: {} has no {} column", file.string(), kColumns[i]);
      return false;
    }
    columns[i] = *column;
  }
  enum { kName, kAid, kOwner, kFile, kFormat, kWidth, kHeight, kLevels, kType, kFrames, kFps, kSwizzle };

  infos_.reserve(table.rows());
  for (size_t row = 0; row < table.rows(); ++row) {
    auto field = [&](int column) { return table.Field(row, columns[column]); };
    TextureInfo info;
    info.name = std::string(field(kName));
    info.aid = ParseUnsigned(field(kAid), 16).value_or(0);
    info.owner = std::string(field(kOwner));
    info.file = std::filesystem::path(std::string(field(kFile)));
    info.format = FormatFromDxgiName(field(kFormat));
    info.width = uint32_t(ParseUnsigned(field(kWidth)).value_or(0));
    info.height = uint32_t(ParseUnsigned(field(kHeight)).value_or(0));
    info.levels = std::max(uint32_t(ParseUnsigned(field(kLevels)).value_or(1)), 1u);
    info.kind = field(kType) == "cube" ? TextureKind::kCube : TextureKind::k2D;
    info.frames = std::max(uint32_t(ParseUnsigned(field(kFrames)).value_or(1)), 1u);
    info.frames_per_second = float(ParseUnsigned(field(kFps)).value_or(0));
    info.swizzle = SwizzleOf(field(kSwizzle));
    if (info.name.empty() || info.file.empty()) {
      continue;
    }
    Add(std::move(info));
  }
  return true;
}

void InstalledTextures::Add(TextureInfo info) {
  const uint32_t index = uint32_t(infos_.size());
  if (info.aid) {
    by_aid_.emplace(info.aid, index);
  }
  by_name_.emplace(Lowered(info.name), index);
  infos_.push_back(std::move(info));
}

void InstalledTextures::ReadFileSizes(const std::filesystem::path& file) {
  CsvTable table;
  const std::optional<size_t> name = table.Read(file) ? table.Column("name") : std::nullopt;
  const std::optional<size_t> size = table.Column("size");
  if (!name || !size) {
    LogWarn("textures: no file sizes from {}; the DDS files are not checked before upload", file.string());
    return;
  }
  for (size_t row = 0; row < table.rows(); ++row) {
    if (const auto it = by_name_.find(Lowered(table.Field(row, *name))); it != by_name_.end()) {
      infos_[it->second].file_bytes = ParseUnsigned(table.Field(row, *size)).value_or(0);
    }
  }
}

TextureId InstalledTextures::Find(Aid aid) const {
  const auto it = by_aid_.find(aid);
  return it != by_aid_.end() ? TextureId{it->second + 1} : TextureId{};
}

TextureId InstalledTextures::FindByName(std::string_view name) const {
  const auto it = by_name_.find(Lowered(name));
  return it != by_name_.end() ? TextureId{it->second + 1} : TextureId{};
}

const TextureInfo* InstalledTextures::Info(TextureId texture) const {
  return texture && texture.value <= infos_.size() ? &infos_[texture.value - 1] : nullptr;
}

void InstalledTextures::Attach(rhi::Device* device, frame::FrameBindings* bindings) {
  device_ = device;
  bindings_ = bindings;
  resident_.assign(infos_.size(), {});
  stats_ = {};
}

void InstalledTextures::Detach() {
  for (uint32_t row = 0; row < resident_.size(); ++row) {
    Release(TextureId{row + 1});
  }
  {
    std::lock_guard lock(read_mutex_);
    for (auto it = read_ahead_.begin(); it != read_ahead_.end();) {
      it = it->second->state == ReadAhead::State::kReading ? std::next(it) : read_ahead_.erase(it);
    }
  }
  resident_.clear();
  bindings_ = nullptr;
  device_ = nullptr;
}

TextureBinding InstalledTextures::Bind(rhi::CommandList* commands, const TextureRef& ref) {
  const TextureInfo* info = Info(ref.texture);
  TextureBinding binding;
  if (!bindings_) {
    return binding;  // not attached to a frame
  }
  binding.kind = info ? info->kind : TextureKind::k2D;
  binding.texture = bindings_->null_texture(binding.kind);
  binding.sampler = bindings_->Sampler(ref.sampling);
  if (!info || !Load(commands, ref.texture)) {
    return binding;
  }
  const Resident& resident = resident_[ref.texture.value - 1];
  binding.texture = resident.frames[ref.frame % resident.frames.size()].get();
  binding.width = info->width;
  binding.height = info->height;
  binding.lowest_alpha = resident.lowest_alpha;
  binding.found = true;
  return binding;
}

bool InstalledTextures::Load(rhi::CommandList* commands, TextureId texture) {
  if (!Info(texture)) {
    return false;
  }
  if (!device_) {
    DropReadAhead(texture.value - 1);
    return false;
  }
  Resident& resident = resident_[texture.value - 1];
  if (!resident.frames.empty() || resident.tried) {
    DropReadAhead(texture.value - 1);
    return !resident.frames.empty();
  }
  if (!Upload(commands, texture.value - 1)) {
    resident_[texture.value - 1].tried = true;  // after Upload, whose failure releases what it made
    ++stats_.failed;
    return false;
  }
  ++stats_.loaded;
  return true;
}

void InstalledTextures::Release(TextureId texture) {
  if (!texture || texture.value > resident_.size()) {
    return;
  }
  resident_[texture.value - 1] = {};  // the backend keeps each texture while the frames in flight read it
}

void InstalledTextures::Prefetch(TextureId texture) {
  if (!Info(texture)) {
    return;
  }
  const uint32_t row = texture.value - 1;
  {
    std::lock_guard lock(read_mutex_);
    if (stopping_ || !read_ahead_.emplace(row, std::make_shared<ReadAhead>()).second) {
      return;
    }
    read_queue_.push_back(row);
    if (readers_.empty()) {
      for (size_t i = 0; i < kReaders; ++i) {
        readers_.emplace_back([this] { ReaderMain(); });
      }
    }
  }
  read_changed_.notify_one();
}

void InstalledTextures::ReaderMain() {
  DETIP_THREAD_NAME("texture reader");
  std::unique_lock lock(read_mutex_);
  while (true) {
    read_changed_.wait(lock, [this] { return stopping_ || !read_queue_.empty(); });
    if (stopping_) {
      return;
    }
    const uint32_t row = read_queue_.front();
    read_queue_.pop_front();
    const auto it = read_ahead_.find(row);
    if (it == read_ahead_.end() || it->second->state != ReadAhead::State::kQueued) {
      continue;  // dropped, or taken by an upload that read it itself
    }
    const std::shared_ptr<ReadAhead> read = it->second;
    read->state = ReadAhead::State::kReading;
    lock.unlock();
    std::string error;
    std::optional<DdsImage> image = ReadImage(row, &error);
    lock.lock();
    read->image = std::move(image);
    read->error = std::move(error);
    read->state = ReadAhead::State::kRead;
    read_changed_.notify_all();
  }
}

std::optional<DdsImage> InstalledTextures::ReadImage(uint32_t row, std::string* error) const {
  DETIP_ZONE("texture read");
  const profile::FileTimeScope time;
  const TextureInfo& info = infos_[row];
  DETIP_ZONE_TEXT(info.name);
  if (info.made) {
    return DdsImage::Parse(*info.made, error);
  }
  const std::filesystem::path path = content_ / info.file;
  if (info.file_bytes) {
    std::error_code size_error;
    const uint64_t size = std::filesystem::file_size(path, size_error);
    if (size_error || size != info.file_bytes) {
      *error = std::format("{} is {} bytes, the install says {}", path.string(), size_error ? 0 : size, info.file_bytes);
      return std::nullopt;
    }
  }
  return DdsImage::Read(path, error);
}

std::optional<DdsImage> InstalledTextures::TakeImage(uint32_t row, std::string* error) {
  std::shared_ptr<ReadAhead> read;
  {
    std::unique_lock lock(read_mutex_);
    const auto it = read_ahead_.find(row);
    if (it != read_ahead_.end()) {
      read = it->second;
      read_ahead_.erase(it);
      if (read->state == ReadAhead::State::kReading) {
        DETIP_ZONE("wait for texture read");
        const profile::FileTimeScope time;  // the reader is at the disk for it
        read_changed_.wait(lock, [&] { return read->state == ReadAhead::State::kRead; });
      }
    }
  }
  if (!read || read->state != ReadAhead::State::kRead) {
    return ReadImage(row, error);  // never read ahead, or still queued (the reader skips it now)
  }
  *error = std::move(read->error);
  return std::move(read->image);
}

bool InstalledTextures::Average(TextureId texture, float out[3]) const {
  if (!Info(texture)) {
    return false;
  }
  const Resident& resident = resident_[texture.value - 1];
  if (resident.frames.empty() || !resident.averaged) {
    return false;
  }
  std::copy(std::begin(resident.average), std::end(resident.average), out);
  return true;
}

bool InstalledTextures::Sample(TextureId texture, uint16_t frame, const Sampling& sampling, float u, float v, float out[3]) {
  if (!Info(texture)) {
    return false;
  }
  const uint32_t row = texture.value - 1;
  std::lock_guard lock(texels_mutex_);
  auto found = texels_.find(row);
  if (found == texels_.end()) {
    Texels texels;
    std::string error;
    if (const std::optional<DdsImage> dds = ReadImage(row, &error); dds) {
      uint32_t level = 0;
      while (level + 1 < dds->levels() && std::max(1u, dds->width() >> level) > kAverageSide) {
        ++level;
      }
      const uint32_t width = std::max(1u, dds->width() >> level);
      const uint32_t height = std::max(1u, dds->height() >> level);
      const rhi::Format format = dds->format();
      const bool blocks = format == rhi::Format::kBC1 || format == rhi::Format::kBC2 || format == rhi::Format::kBC3;
      if (blocks || format == rhi::Format::kRGBA8 || format == rhi::Format::kBGRA8) {
        texels.width = width;
        texels.height = height;
        for (uint32_t element = 0; element < dds->elements(); ++element) {
          const std::span<const uint8_t> data = dds->Level(element, 0, level);
          std::vector<uint8_t> rgb(size_t(width) * height * 3);
          if (blocks) {
            const size_t block_bytes = format == rhi::Format::kBC1 ? 8 : 16;
            const size_t colour_at = format == rhi::Format::kBC1 ? 0 : 8;
            const uint32_t across = (width + 3) / 4;
            const uint32_t down = (height + 3) / 4;
            for (uint32_t by = 0; by < down; ++by) {
              for (uint32_t bx = 0; bx < across; ++bx) {
                const size_t at = (size_t(by) * across + bx) * block_bytes;
                if (at + block_bytes > data.size()) {
                  continue;
                }
                uint8_t block[16][3];
                BlockTexels(data.data() + at + colour_at, format == rhi::Format::kBC1, block);
                for (uint32_t t = 0; t < 16; ++t) {
                  const uint32_t x = bx * 4 + t % 4;
                  const uint32_t y = by * 4 + t / 4;
                  if (x < width && y < height) {
                    std::copy_n(block[t], 3, &rgb[(size_t(y) * width + x) * 3]);
                  }
                }
              }
            }
          } else {
            for (size_t t = 0; t < size_t(width) * height && (t + 1) * 4 <= data.size(); ++t) {
              const std::array<uint8_t, 4> texel = TexelOf(format, data.data() + t * 4);
              std::copy_n(texel.begin(), 3, &rgb[t * 3]);
            }
          }
          texels.frames.push_back(std::move(rgb));
        }
      }
    }
    found = texels_.emplace(row, std::move(texels)).first;
  }
  const Texels& texels = found->second;
  if (texels.frames.empty()) {
    return false;
  }
  const auto place = [](float coordinate, Address address, uint32_t size) {
    float f = coordinate;
    if (address == Address::kWrap) {
      f -= std::floor(f);
    } else {
      f = std::clamp(f, 0.0f, 1.0f);
    }
    return std::min(size - 1, static_cast<uint32_t>(f * float(size)));
  };
  const uint32_t x = place(u, sampling.u, texels.width);
  const uint32_t y = place(v, sampling.v, texels.height);
  const std::vector<uint8_t>& rgb = texels.frames[frame % texels.frames.size()];
  for (int c = 0; c < 3; ++c) {
    out[c] = rgb[(size_t(y) * texels.width + x) * 3 + c] / 255.0f;
  }
  return true;
}

void InstalledTextures::DropReadAhead(uint32_t row) {
  std::lock_guard lock(read_mutex_);
  read_ahead_.erase(row);
}

bool InstalledTextures::Upload(rhi::CommandList* commands, uint32_t row) {
  DETIP_ZONE("texture upload");
  const TextureInfo& info = infos_[row];
  DETIP_ZONE_TEXT(info.name);
  std::string error;
  const std::optional<DdsImage> dds = TakeImage(row, &error);
  if (!dds) {
    LogError("textures: {}: {}", info.name, error);
    return false;
  }
  if (dds->format() != info.format || dds->width() != info.width || dds->height() != info.height || dds->levels() != info.levels) {
    LogWarn("textures: {}: its DDS header differs from textures.csv; the header wins", info.name);
  }

  // The swizzle (and an unused alpha byte made opaque) applied on the CPU, the texels going up as RGBA8.
  const bool opaque = dds->opaque_alpha();
  const bool convert = (!info.swizzle.identity() || opaque) && Swizzlable(dds->format());
  if (!info.swizzle.identity() && !Swizzlable(dds->format())) {
    LogWarn("textures: {}: its swizzle cannot be applied to {}; it is drawn unswizzled", info.name, rhi::InfoOf(dds->format()).name);
  }
  Swizzle swizzle = info.swizzle;
  if (opaque) {
    swizzle.channels[3] = '1';
  }
  const rhi::Format format = convert ? rhi::Format::kRGBA8 : dds->format();
  const uint32_t edge = dds->block_edge();
  const uint32_t bytes_per_block = rhi::InfoOf(dds->format()).block_bytes;
  rhi::TextureDesc desc;
  desc.type = dds->cube() ? rhi::TextureType::kCube : rhi::TextureType::k2D;
  desc.width = RoundUp(dds->width(), edge);
  desc.height = RoundUp(dds->height(), edge);
  desc.levels = dds->levels();
  desc.format = format;
  desc.name = info.name;
  if (!device_->Supports(format, desc.type, rhi::kUsageSampled)) {
    LogError("textures: {}: the device cannot sample {} textures", info.name, rhi::InfoOf(format).name);
    return false;
  }

  Resident& resident = resident_[row];
  resident.averaged = AverageOf(*dds, resident.average);
  uint8_t lowest_alpha = 255;
  std::vector<uint8_t> padded;
  for (uint32_t element = 0; element < dds->elements(); ++element) {
    rhi::TexturePtr texture = device_->CreateTexture(desc);
    if (!texture) {
      LogError("textures: {}: the device refused a {}x{} texture", info.name, desc.width, desc.height);
      Release(TextureId{row + 1});
      return false;
    }
    for (uint32_t face = 0; face < dds->faces(); ++face) {
      for (uint32_t level = 0; level < dds->levels(); ++level) {
        const std::span<const uint8_t> data = dds->Level(element, face, level);
        const rhi::TextureRegion region{texture.get(), face, level};
        stats_.uploaded_bytes += data.size();
        if (convert) {
          const std::vector<uint8_t> texels = Swizzled(data, dds->format(), swizzle);
          lowest_alpha = std::min(lowest_alpha, LowestAlpha(texels, format));
          commands->UploadTexture(region, texels);
          continue;
        }
        // The level of the block rounded texture: the same blocks unless rounding changed its count (never for the
        // install's textures, whose sides that are not multiples of 4 have no mips), then padded with zero blocks.
        const uint32_t rows = (std::max(desc.height >> level, 1u) + edge - 1) / edge;
        const uint32_t row_bytes = (std::max(desc.width >> level, 1u) + edge - 1) / edge * bytes_per_block;
        lowest_alpha = lowest_alpha == 0 ? 0 : std::min(lowest_alpha, LowestAlpha(data, format));
        if (rows == dds->Rows(level) && row_bytes == dds->RowBytes(level)) {
          commands->UploadTexture(region, data);
        } else {
          padded.assign(size_t(rows) * row_bytes, 0);
          for (uint32_t y = 0; y < std::min(rows, dds->Rows(level)); ++y) {
            std::memcpy(padded.data() + size_t(y) * row_bytes, data.data() + size_t(y) * dds->RowBytes(level), std::min(row_bytes, dds->RowBytes(level)));
          }
          lowest_alpha = 0;  // the padding is clear
          commands->UploadTexture(region, padded);
        }
      }
    }
    resident.frames.push_back(std::move(texture));
  }
  resident.lowest_alpha = lowest_alpha;
  return true;
}

}  // namespace detip::native::render
