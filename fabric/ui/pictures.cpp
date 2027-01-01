#include "fabric/ui/pictures.h"

#include <algorithm>

#include "fabric/content/assets.h"
#include "fabric/names.h"
#include "fabric/ui/document.h"

namespace detip::native::fabric::ui {
namespace {

// Frames a picture is kept after it was last shown.
constexpr int kKeepFrames = 900;

std::string KeyOf(const std::filesystem::path& file, uint32_t side) { return std::to_string(side) + ":" + Utf8(file); }

}  // namespace

Image Fitted(Image image, uint32_t side) {
  const uint32_t largest = std::max(image.width, image.height);
  if (largest <= side) return image;
  Image small;
  small.width = std::max<uint32_t>(1, static_cast<uint32_t>(uint64_t{image.width} * side / largest));
  small.height = std::max<uint32_t>(1, static_cast<uint32_t>(uint64_t{image.height} * side / largest));
  small.rgba.resize(size_t{small.width} * small.height * 4);
  for (uint32_t y = 0; y < small.height; ++y) {
    const uint32_t top = static_cast<uint32_t>(uint64_t{y} * image.height / small.height);
    const uint32_t bottom = std::max(top + 1, static_cast<uint32_t>(uint64_t{y + 1} * image.height / small.height));
    for (uint32_t x = 0; x < small.width; ++x) {
      const uint32_t left = static_cast<uint32_t>(uint64_t{x} * image.width / small.width);
      const uint32_t right = std::max(left + 1, static_cast<uint32_t>(uint64_t{x + 1} * image.width / small.width));
      uint64_t sum[4] = {};
      for (uint32_t row = top; row < bottom; ++row) {
        const uint8_t* texel = image.rgba.data() + (size_t{row} * image.width + left) * 4;
        for (uint32_t column = left; column < right; ++column, texel += 4) {
          for (int channel = 0; channel < 4; ++channel) sum[channel] += texel[channel];
        }
      }
      const uint64_t count = uint64_t{bottom - top} * (right - left);
      uint8_t* out = small.rgba.data() + (size_t{y} * small.width + x) * 4;
      for (int channel = 0; channel < 4; ++channel) out[channel] = static_cast<uint8_t>(sum[channel] / count);
    }
  }
  return small;
}

Pictures::Pictures(const Program& program) : program_(program) {}

Pictures::~Pictures() {
  if (thread_.joinable()) {
    {
      std::lock_guard lock(mutex_);
      stopping_ = true;
    }
    changed_.notify_all();
    thread_.join();
  }
  for (auto& [key, entry] : entries_) Drop(entry);
}

std::optional<Shown> Pictures::Get(const std::filesystem::path& file, uint32_t side) {
  if (file.empty() || !program_.decode || !program_.make_texture) return std::nullopt;
  const std::string key = KeyOf(file, side);
  const auto [found, added] = entries_.try_emplace(key);
  Entry& entry = found->second;
  if (added) {
    entry.file = file;
    entry.side = side;
    Ask(key, entry);
  }
  entry.last_frame = ImGui::GetFrameCount();
  return entry.shown;
}

std::optional<Shown> Pictures::OfTexture(const std::filesystem::path& asset_file, uint32_t side) {
  const auto [found, added] = beside_.try_emplace(Utf8(asset_file));
  if (added) found->second = content::TextureImageFile(asset_file);
  return Get(found->second, side);
}

std::string Pictures::ProblemOf(const std::filesystem::path& file, uint32_t side) const {
  const auto found = entries_.find(KeyOf(file, side));
  return found != entries_.end() ? found->second.problem : std::string();
}

ImVec2 Pictures::SizeOf(const std::filesystem::path& file) const {
  for (const uint32_t side : {kLargeSide, kTileSide}) {
    if (const auto found = entries_.find(KeyOf(file, side)); found != entries_.end() && found->second.size.x > 0.0f) return found->second.size;
  }
  return {};
}

void Pictures::Frame() {
  std::vector<Work> read;
  {
    std::lock_guard lock(mutex_);
    read.swap(read_);
  }
  for (Work& work : read) {
    const auto found = entries_.find(work.key);
    if (found == entries_.end()) continue;
    Entry& entry = found->second;
    entry.waiting = false;
    if (work.unchanged) continue;
    entry.stamp = work.stamp;
    entry.size = work.size;
    entry.problem = std::move(work.problem);
    Drop(entry);
    if (work.image) entry.shown = Shown{program_.make_texture(*work.image), ImVec2(static_cast<float>(work.image->width), static_cast<float>(work.image->height))};
  }
  const int frame = ImGui::GetFrameCount();
  std::erase_if(entries_, [&](auto& kept) {
    if (kept.second.waiting || frame - kept.second.last_frame < kKeepFrames) return false;
    Drop(kept.second);
    return true;
  });
}

void Pictures::Refresh() {
  beside_.clear();
  for (auto& [key, entry] : entries_) {
    if (!entry.waiting) Ask(key, entry);
  }
}

void Pictures::Ask(const std::string& key, Entry& entry) {
  entry.waiting = true;
  {
    std::lock_guard lock(mutex_);
    asked_.push_back({.key = key, .file = entry.file, .side = entry.side, .stamp = entry.stamp});
  }
  if (!thread_.joinable()) thread_ = std::thread([this] { Read(); });
  changed_.notify_one();
}

void Pictures::Drop(Entry& entry) {
  if (entry.shown && program_.drop_texture) program_.drop_texture(entry.shown->texture);
  entry.shown.reset();
}

void Pictures::Read() {
  std::unique_lock lock(mutex_);
  while (true) {
    changed_.wait(lock, [this] { return stopping_ || !asked_.empty(); });
    if (stopping_) return;
    // The last asked for is what is looked at now.
    Work work = std::move(asked_.back());
    asked_.pop_back();
    lock.unlock();
    // Even a file's time can take long to come from a busy disk, so it's asked for here and not as the picture is drawn.
    const uint64_t stamp = StampOf(work.file);
    work.unchanged = work.stamp != 0 && stamp == work.stamp;
    work.stamp = stamp;
    if (work.unchanged) {
      lock.lock();
      read_.push_back(std::move(work));
      continue;
    }
    if (std::optional<Image> image = program_.decode(work.file, &work.problem)) {
      work.size = ImVec2(static_cast<float>(image->width), static_cast<float>(image->height));
      work.image = Fitted(std::move(*image), work.side);
    }
    lock.lock();
    read_.push_back(std::move(work));
  }
}

}  // namespace detip::native::fabric::ui
