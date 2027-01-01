#include "fabric/ui/thumbnails.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <utility>

#include "fabric/hash.h"
#include "fabric/names.h"

namespace detip::native::fabric::ui {
namespace {

using Clock = std::chrono::steady_clock;

// Of how they are drawn: another number has every kept one made again.
constexpr std::string_view kVersion = "3";

constexpr size_t kMakers = 4;         // models on stages at once
constexpr double kLongestMs = 4.0;    // of a frame, after which the rest of the makers wait for the next
constexpr int kDrawsToSettle = 8;     // before a picture is taken: its fur and its cloth come to rest
constexpr float kDrawnSeconds = 0.1f;  // each of those counts for
constexpr int kMostTries = 60;        // at a picture that lacks something, which is still being made ready
constexpr int kIdleFrames = 120;      // before the stages are let go
constexpr uint32_t kSide = Pictures::kTileSide;
constexpr float kRoomAround = 1.06f;
constexpr int kMostAims = 8;
constexpr float kBackOff = 1.2f;      // from what does not fit
constexpr float kLookedPast = 1.8f;   // and when nothing of it is seen any more
constexpr float kNearestStep = 0.35f;  // no nearer at once: a small thing far from the middle of its box would be missed
constexpr float kFillsEnough = 0.8f;  // of the picture, across or up
constexpr int kBackgroundVaries = 6;  // a texel that differs from the corner's by more is of the thing

constexpr std::string_view kEnding = ".png";
constexpr size_t kStampDigits = 16;

// As near as a look can come with the whole box still in a square picture.
void ComeNear(StageLook& look, const Vec3& low, const Vec3& high) {
  LookAt(look, low, high, 1.0f);
  for (int pass = 0; pass < 4; ++pass) {
    const StageCamera camera(look);
    float widest = 0.0f;
    for (int corner = 0; corner < 8; ++corner) {
      ImVec2 at;
      if (!camera.Project({corner & 1 ? high.x : low.x, corner & 2 ? high.y : low.y, corner & 4 ? high.z : low.z}, ImVec2(2.0f, 2.0f), &at)) return;
      widest = std::max({widest, std::abs(at.x - 1.0f), std::abs(at.y - 1.0f)});
    }
    look.distance *= widest * kRoomAround;
  }
}

// The part of a picture that is not its background, in shares of it from the top left.
struct Extent {
  ImVec2 from{1.0f, 1.0f};
  ImVec2 to{0.0f, 0.0f};

  bool nothing() const { return to.x <= from.x || to.y <= from.y; }
  bool cut() const { return from.x <= 0.0f || from.y <= 0.0f || to.x >= 1.0f || to.y >= 1.0f; }
  float widest() const { return std::max(to.x - from.x, to.y - from.y); }
};

Extent ExtentOf(const Image& image) {
  Extent extent;
  const auto differs = [&image](size_t texel) {
    int most = 0;
    for (size_t channel = 0; channel < 3; ++channel) most = std::max(most, std::abs(image.rgba[texel * 4 + channel] - image.rgba[channel]));
    return most > kBackgroundVaries;
  };
  const float width = static_cast<float>(image.width), height = static_cast<float>(image.height);
  for (uint32_t y = 0; y < image.height; ++y) {
    for (uint32_t x = 0; x < image.width; ++x) {
      if (!differs(size_t{y} * image.width + x)) continue;
      extent.from = ImVec2(std::min(extent.from.x, static_cast<float>(x) / width), std::min(extent.from.y, static_cast<float>(y) / height));
      extent.to = ImVec2(std::max(extent.to.x, static_cast<float>(x + 1) / width), std::max(extent.to.y, static_cast<float>(y + 1) / height));
    }
  }
  return extent;
}

// Looks at what a picture showed: a model's box often has room for all it does, and is far larger than what stands there.
void Aim(StageLook& look, const Extent& at) {
  if (at.nothing()) {
    look.distance *= kLookedPast;
    return;
  }
  const StageCamera camera(look);
  const float across = camera.StepAtTarget(1.0f);  // the whole picture's height, at the target
  look.target = look.target + camera.right * (((at.from.x + at.to.x) * 0.5f - 0.5f) * across) - camera.up * (((at.from.y + at.to.y) * 0.5f - 0.5f) * across);
  look.distance *= at.cut() ? kBackOff : std::max(at.widest() * kRoomAround, kNearestStep);
}

}  // namespace

Thumbnails::Thumbnails(const Program& program, Pictures& pictures) : program_(program), pictures_(pictures) {}

Thumbnails::~Thumbnails() {
  if (!thread_.joinable()) return;
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  changed_.notify_all();
  thread_.join();
}

bool Thumbnails::Has(std::string_view kind) { return Same(kind, "model") || Same(kind, "accessorymodel"); }

std::optional<Shown> Thumbnails::Get(const LibraryItem& item) {
  if (!Has(item.kind) || !program_.make_stage || !program_.write_picture || !program_.library || program_.thumbnails.empty()) return std::nullopt;
  const auto [found, added] = entries_.try_emplace(item.name);
  Entry& entry = found->second;
  if (added) {
    entry.item = item;
    Ask(Task::kLook, item);
  }
  entry.last_frame = ImGui::GetFrameCount();
  entry.order = asked_++;
  return entry.state == State::kKept ? pictures_.Get(entry.file, kSide) : std::nullopt;
}

void Thumbnails::MakeAgain(const LibraryItem& item) {
  Entry* entry = Find(item.name);
  if (entry && (entry->state == State::kKept || entry->state == State::kFailed)) entry->state = State::kMissing;
}

Thumbnails::Entry* Thumbnails::Find(const std::string& name) {
  const auto found = entries_.find(name);
  return found != entries_.end() ? &found->second : nullptr;
}

void Thumbnails::Frame() {
  TakeAnswers();
  StartMakers();
  asked_ = 0;
  const Clock::time_point start = Clock::now();
  const size_t count = makers_.size();
  // Another goes first each frame, so none is left out while one takes the time there is.
  for (size_t i = 0; i < count; ++i) {
    Maker& maker = makers_[(turn_ + i) % count];
    Entry* entry = maker.name.empty() ? nullptr : Find(maker.name);
    if (entry && !Make(maker, *entry)) maker.name.clear();
    if (std::chrono::duration<double, std::milli>(Clock::now() - start).count() >= kLongestMs) break;
  }
  ++turn_;
  const bool idle = std::ranges::all_of(makers_, [](const Maker& maker) { return maker.name.empty(); });
  idle_ = idle ? idle_ + 1 : 0;
  if (idle_ > kIdleFrames) makers_.clear();
}

void Thumbnails::TakeAnswers() {
  std::vector<Work> done;
  {
    std::lock_guard lock(mutex_);
    done.swap(done_);
  }
  for (Work& work : done) {
    Entry* entry = Find(work.item.name);
    if (!entry) continue;
    const bool kept = !work.file.empty();
    entry->state = kept ? State::kKept : work.task == Task::kLook ? State::kMissing : State::kFailed;
    entry->file = std::move(work.file);
    // One made again has the name it had.
    if (kept && work.task == Task::kWrite) pictures_.Refresh();
  }
}

void Thumbnails::StartMakers() {
  const auto free = [](const Maker& maker) { return maker.name.empty(); };
  if (makers_.size() == kMakers && std::ranges::none_of(makers_, free)) return;
  const int frame = ImGui::GetFrameCount();
  std::vector<Entry*> wanted;
  for (auto& [name, entry] : entries_) {
    if (entry.state == State::kMissing && entry.last_frame == frame) wanted.push_back(&entry);
  }
  if (wanted.empty()) return;
  std::ranges::sort(wanted, {}, &Entry::order);
  makers_.resize(kMakers);
  auto next = wanted.begin();
  for (Maker& maker : makers_) {
    if (!free(maker) || next == wanted.end()) continue;
    if (!maker.stage) maker.stage = program_.make_stage();
    if (!maker.stage) return;
    Entry& entry = **next++;
    maker = {.name = entry.item.name, .stage = std::move(maker.stage)};
    entry.state = State::kMaking;
    maker.stage->ShowModel(maker.name);
  }
}

bool Thumbnails::Make(Maker& maker, Entry& entry) {
  if (maker.taken) {
    if (std::lock_guard lock(maker.taken->mutex); !maker.taken->here) return true;
    if (!TakePicture(maker, entry)) return false;
  }
  const bool ready = maker.stage->state() == Stage::State::kReady;
  if (ready && !maker.look) ComeNear(maker.look.emplace(StageLook{.floor = false}), maker.stage->model().low, maker.stage->model().high);
  maker.stage->Draw(ready ? kDrawnSeconds : ImGui::GetIO().DeltaTime, ImVec2(static_cast<float>(kSide), static_cast<float>(kSide)), maker.look.value_or(StageLook()));
  if (maker.stage->state() == Stage::State::kFailed) {
    entry.state = State::kFailed;
    return false;
  }
  if (!ready || ++maker.drawn < kDrawsToSettle) return true;
  maker.taken = std::make_shared<Taken>();
  maker.stage->Copy([taken = maker.taken](std::optional<Image> image) {
    std::lock_guard lock(taken->mutex);
    taken->image = std::move(image);
    taken->here = true;
  });
  return true;
}

bool Thumbnails::TakePicture(Maker& maker, Entry& entry) {
  std::optional<Image> image = std::move(std::exchange(maker.taken, nullptr)->image);
  if (!image) {
    if (++maker.tries < kMostTries) return true;
    entry.state = State::kFailed;
    return false;
  }
  const Extent extent = ExtentOf(*image);
  // Nothing at all is there to be seen of some, which are only shown for a moment by the game.
  const bool empty = extent.nothing() && maker.aims == 0;
  const bool fits = !extent.nothing() && !extent.cut() && (extent.widest() >= kFillsEnough || maker.far);
  if (!empty && !fits && maker.aims++ < kMostAims) {
    maker.far |= extent.cut();
    Aim(*maker.look, extent);
    return true;
  }
  if (extent.nothing()) {
    entry.state = State::kFailed;
    return false;
  }
  Ask(Task::kWrite, entry.item, std::move(image));
  return false;
}

// The thread.

void Thumbnails::Ask(Task task, const LibraryItem& item, std::optional<Image> image) {
  Work work{.task = task, .item = item, .image = std::move(image), .file = {}};
  {
    std::lock_guard lock(mutex_);
    work_.push_back(std::move(work));
  }
  if (!thread_.joinable()) thread_ = std::thread([this] { Run(); });
  changed_.notify_one();
}

void Thumbnails::Run() {
  ListKept();
  std::unique_lock lock(mutex_);
  while (true) {
    changed_.wait(lock, [this] { return stopping_ || !work_.empty(); });
    if (stopping_) return;
    Work work = std::move(work_.front());
    work_.pop_front();
    lock.unlock();
    switch (work.task) {
      case Task::kLook: work.file = Look(work.item); break;
      case Task::kWrite: work.file = Write(work.item, Fitted(std::move(*work.image), kSide)); break;
    }
    work.image.reset();
    lock.lock();
    done_.push_back(std::move(work));
  }
}

// A kept one's file is its item's name, a '-' and a stamp that says of which version of the item it is.
void Thumbnails::ListKept() {
  std::error_code error;
  for (std::filesystem::directory_iterator at(program_.thumbnails, error), end; !error && at != end; at.increment(error)) {
    const std::string file = Utf8(at->path().filename());
    if (file.ends_with(kEnding) && file.size() > kStampDigits + 1 + kEnding.size()) kept_[file.substr(0, file.size() - kStampDigits - 1 - kEnding.size())] = file;
  }
}

std::string Thumbnails::FileName(const LibraryItem& item) const {
  const uint64_t stamp = Hash64().Part(kVersion).Part(std::to_string(program_.library->StampOf(item))).value();
  return std::format("{}-{:0{}x}{}", item.name, stamp, kStampDigits, kEnding);
}

std::filesystem::path Thumbnails::Look(const LibraryItem& item) {
  const auto kept = kept_.find(item.name);
  return kept != kept_.end() && kept->second == FileName(item) ? program_.thumbnails / kept->second : std::filesystem::path();
}

std::filesystem::path Thumbnails::Write(const LibraryItem& item, const Image& image) {
  const std::string name = FileName(item);
  const std::filesystem::path file = program_.thumbnails / name;
  std::error_code error;
  std::filesystem::create_directories(program_.thumbnails, error);
  if (!program_.write_picture(file, image)) return {};
  std::string& kept = kept_[item.name];
  if (!kept.empty() && kept != name) std::filesystem::remove(program_.thumbnails / kept, error);  // of the version it was
  kept = name;
  return file;
}

}  // namespace detip::native::fabric::ui
