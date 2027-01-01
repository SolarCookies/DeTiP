// The device's graphics pipelines and their workers (rhi_pipelines.h).

#include "render/rhi/rhi_pipelines.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <SDL3/SDL_thread.h>
#include "core/profile.h"
#include "render/render_log.h"

namespace detip::native::render::rhi {

namespace {

// The list file: "DTPL", its version, the array sizes it was written with (a build with other sizes reads none of it),
// the count, then each entry's shader names and its description's fields in a fixed order.
constexpr uint32_t kListMagic = 0x4C505444;  // "DTPL"
constexpr uint32_t kListVersion = 1;
constexpr size_t kListMost = 4096;  // the most a list keeps; past it the oldest are dropped

// The workers: a few, at low priority, so they never take the game's or the render thread's time from them.
uint32_t WorkerCount() {
  return std::clamp(std::thread::hardware_concurrency() / 4, 1u, 3u);
}

// DETIP_PIPELINE_WORKERS=0 makes every pipeline on the thread that asks, as before the workers, for a comparison.
bool WorkersAllowed() {
  const char* value = std::getenv("DETIP_PIPELINE_WORKERS");
  return value == nullptr || value[0] != '0';
}

// The time from its making to its end, added to `total`.
class WaitTimer {
 public:
  explicit WaitTimer(std::atomic<uint64_t>& total) : total_(total), start_(std::chrono::steady_clock::now()) {}
  ~WaitTimer() { total_.fetch_add(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start_).count()), std::memory_order_relaxed); }

 private:
  std::atomic<uint64_t>& total_;
  std::chrono::steady_clock::time_point start_;
};

class Writer {
 public:
  template <typename T>
  void Put(T value) {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&value);
    data_.insert(data_.end(), bytes, bytes + sizeof(T));
  }
  void PutName(const std::string& name) {
    Put(uint16_t(name.size()));
    data_.insert(data_.end(), name.begin(), name.end());
  }
  const std::vector<uint8_t>& data() const { return data_; }

 private:
  std::vector<uint8_t> data_;
};

class Reader {
 public:
  explicit Reader(std::vector<uint8_t> data) : data_(std::move(data)) {}
  template <typename T>
  bool Get(T& value) {
    if (at_ + sizeof(T) > data_.size()) {
      return false;
    }
    std::memcpy(&value, data_.data() + at_, sizeof(T));
    at_ += sizeof(T);
    return true;
  }
  // An enum read as its byte, refused past `last`.
  template <typename E>
  bool GetEnum(E& value, E last) {
    uint8_t byte = 0;
    if (!Get(byte) || byte > uint8_t(last)) {
      return false;
    }
    value = E(byte);
    return true;
  }
  bool GetName(std::string& name) {
    uint16_t size = 0;
    if (!Get(size) || at_ + size > data_.size()) {
      return false;
    }
    name.assign(reinterpret_cast<const char*>(data_.data() + at_), size);
    at_ += size;
    return true;
  }

 private:
  std::vector<uint8_t> data_;
  size_t at_ = 0;
};

void PutDesc(Writer& w, const GraphicsPipelineDesc& d) {
  for (const VertexAttribute& a : d.attributes) {
    w.Put(a.buffer);
    w.Put(uint8_t(a.format));
    w.Put(a.offset);
  }
  w.Put(d.attribute_count);
  for (const VertexBufferLayout& b : d.buffers) {
    w.Put(b.stride);
    w.Put(uint8_t(b.per_instance));
  }
  w.Put(d.buffer_count);
  w.Put(uint8_t(d.primitive));
  w.Put(uint8_t(d.raster.cull));
  w.Put(uint8_t(d.raster.front));
  w.Put(d.raster.depth_bias);
  w.Put(d.raster.slope_bias);
  const DepthStencilState& s = d.depth_stencil;
  w.Put(uint8_t(s.depth_test));
  w.Put(uint8_t(s.depth_write));
  w.Put(uint8_t(s.depth_compare));
  w.Put(uint8_t(s.stencil));
  for (const StencilFace& face : {s.front, s.back}) {
    w.Put(uint8_t(face.fail));
    w.Put(uint8_t(face.depth_fail));
    w.Put(uint8_t(face.pass));
    w.Put(uint8_t(face.compare));
  }
  w.Put(s.read_mask);
  w.Put(s.write_mask);
  for (const Format format : d.colour_formats) {
    w.Put(uint8_t(format));
  }
  for (const BlendTarget& b : d.blend) {
    w.Put(uint8_t(b.enable));
    w.Put(uint8_t(b.src));
    w.Put(uint8_t(b.dst));
    w.Put(uint8_t(b.op));
    w.Put(uint8_t(b.src_alpha));
    w.Put(uint8_t(b.dst_alpha));
    w.Put(uint8_t(b.op_alpha));
    w.Put(b.write_mask);
  }
  w.Put(d.colour_count);
  w.Put(uint8_t(d.depth_format));
}

bool GetBool(Reader& r, bool& value) {
  uint8_t byte = 0;
  if (!r.Get(byte) || byte > 1) {
    return false;
  }
  value = byte != 0;
  return true;
}

bool GetFace(Reader& r, StencilFace& face) {
  return r.GetEnum(face.fail, StencilOp::kDecrementWrap) && r.GetEnum(face.depth_fail, StencilOp::kDecrementWrap) && r.GetEnum(face.pass, StencilOp::kDecrementWrap) && r.GetEnum(face.compare, Compare::kAlways);
}

bool GetDesc(Reader& r, GraphicsPipelineDesc& d) {
  constexpr Format kLastFormat = Format(uint8_t(Format::kCount) - 1);
  for (VertexAttribute& a : d.attributes) {
    if (!r.Get(a.buffer) || !r.GetEnum(a.format, VertexFormat::kUInt4) || !r.Get(a.offset)) {
      return false;
    }
  }
  if (!r.Get(d.attribute_count) || d.attribute_count > kMaxVertexAttributes) {
    return false;
  }
  for (VertexBufferLayout& b : d.buffers) {
    if (!r.Get(b.stride) || !GetBool(r, b.per_instance)) {
      return false;
    }
  }
  if (!r.Get(d.buffer_count) || d.buffer_count > kMaxVertexBuffers) {
    return false;
  }
  DepthStencilState& s = d.depth_stencil;
  if (!r.GetEnum(d.primitive, Primitive::kPointList) || !r.GetEnum(d.raster.cull, CullMode::kBack) || !r.GetEnum(d.raster.front, FrontFace::kClockwise) || !r.Get(d.raster.depth_bias) || !r.Get(d.raster.slope_bias)) {
    return false;
  }
  if (!GetBool(r, s.depth_test) || !GetBool(r, s.depth_write) || !r.GetEnum(s.depth_compare, Compare::kAlways) || !GetBool(r, s.stencil) || !GetFace(r, s.front) || !GetFace(r, s.back) || !r.Get(s.read_mask) || !r.Get(s.write_mask)) {
    return false;
  }
  for (Format& format : d.colour_formats) {
    if (!r.GetEnum(format, kLastFormat)) {
      return false;
    }
  }
  for (BlendTarget& b : d.blend) {
    if (!GetBool(r, b.enable) || !r.GetEnum(b.src, BlendFactor::kSrcAlphaSaturate) || !r.GetEnum(b.dst, BlendFactor::kSrcAlphaSaturate) || !r.GetEnum(b.op, BlendOp::kMax) || !r.GetEnum(b.src_alpha, BlendFactor::kSrcAlphaSaturate) || !r.GetEnum(b.dst_alpha, BlendFactor::kSrcAlphaSaturate) || !r.GetEnum(b.op_alpha, BlendOp::kMax) || !r.Get(b.write_mask)) {
      return false;
    }
  }
  return r.Get(d.colour_count) && d.colour_count <= kMaxColourTargets && r.GetEnum(d.depth_format, kLastFormat);
}

}  // namespace

bool ReadPipelineList(const std::filesystem::path& file, std::vector<PipelineListEntry>& entries) {
  entries.clear();
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    return false;
  }
  Reader r(std::vector<uint8_t>{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()});
  uint32_t magic = 0, version = 0, attributes = 0, buffers = 0, colours = 0, count = 0;
  if (!r.Get(magic) || !r.Get(version) || !r.Get(attributes) || !r.Get(buffers) || !r.Get(colours) || !r.Get(count)) {
    return false;
  }
  if (magic != kListMagic || version != kListVersion || attributes != kMaxVertexAttributes || buffers != kMaxVertexBuffers || colours != kMaxColourTargets || count > kListMost) {
    LogInfo("rhi: the pipeline list {} is of another build's layout; it is made again", file.string());
    return false;
  }
  entries.reserve(count);
  for (uint32_t i = 0; i < count; ++i) {
    PipelineListEntry entry;
    if (!r.GetName(entry.vertex) || !r.GetName(entry.fragment) || !GetDesc(r, entry.desc)) {
      LogWarn("rhi: the pipeline list {} ends early at entry {}; the entries before it are used", file.string(), i);
      break;
    }
    entries.push_back(std::move(entry));
  }
  return true;
}

bool WritePipelineList(const std::filesystem::path& file, const std::vector<PipelineListEntry>& entries) {
  Writer w;
  w.Put(kListMagic);
  w.Put(kListVersion);
  w.Put(uint32_t(kMaxVertexAttributes));
  w.Put(uint32_t(kMaxVertexBuffers));
  w.Put(uint32_t(kMaxColourTargets));
  const size_t first = entries.size() > kListMost ? entries.size() - kListMost : 0;
  w.Put(uint32_t(entries.size() - first));
  for (size_t i = first; i < entries.size(); ++i) {
    w.PutName(entries[i].vertex);
    w.PutName(entries[i].fragment);
    PutDesc(w, entries[i].desc);
  }
  // Written beside the file and moved over it, so a run ending part way through, or two runs ending together, never
  // leave half a list.
  std::filesystem::path partial = file;
  partial += ".partial";
  {
    std::ofstream stream(partial, std::ios::binary | std::ios::trunc);
    if (!stream.write(reinterpret_cast<const char*>(w.data().data()), std::streamsize(w.data().size()))) {
      return false;
    }
  }
  std::error_code error;
  std::filesystem::rename(partial, file, error);
  return !error;
}

PipelineCache::PipelineCache(Device& device, bool any_thread) : device_(device), any_thread_(any_thread && WorkersAllowed()) {}

void PipelineCache::TakeWaits(double& ms, uint32_t& made_here) {
  ms = double(wait_ns_.exchange(0, std::memory_order_relaxed)) / 1e6;
  made_here = made_here_.exchange(0, std::memory_order_relaxed);
}

PipelineCache::~PipelineCache() {
  Stop();
}

const GraphicsPipeline* PipelineCache::Get(const GraphicsPipelineDesc& desc) {
  if (!desc.vertex || !desc.fragment) {
    return nullptr;
  }
  std::unique_lock lock(mutex_);
  auto [it, inserted] = slots_.try_emplace(desc);
  if (inserted) {
    it->second = std::make_unique<Slot>();
    it->second->desc = desc;
  }
  Slot& slot = *it->second;
  if (slot.state == State::kMade || slot.state == State::kFailed) {
    return slot.pipeline;
  }
  WaitTimer timer(wait_ns_);
  if (slot.state == State::kQueued) {
    // Not yet taken by a worker: made here rather than waiting behind the queue.
    slot.state = State::kMaking;
    lock.unlock();
    made_here_.fetch_add(1, std::memory_order_relaxed);
    return MakeInto(slot);
  }
  settled_.wait(lock, [&slot] { return slot.state == State::kMade || slot.state == State::kFailed; });
  return slot.pipeline;
}

const GraphicsPipeline* PipelineCache::Request(const GraphicsPipelineDesc& desc, bool* pending, bool defer) {
  *pending = false;
  if (!any_thread_ || !defer) {
    return Get(desc);
  }
  if (!desc.vertex || !desc.fragment) {
    return nullptr;
  }
  std::lock_guard lock(mutex_);
  auto [it, inserted] = slots_.try_emplace(desc);
  if (inserted) {
    it->second = std::make_unique<Slot>();
    it->second->desc = desc;
    QueueLocked(*it->second);
  }
  const Slot& slot = *it->second;
  if (slot.state == State::kMade) {
    return slot.pipeline;
  }
  *pending = slot.state != State::kFailed;
  return nullptr;
}

void PipelineCache::Prewarm(const GraphicsPipelineDesc& desc) {
  if (!any_thread_ || !desc.vertex || !desc.fragment) {
    return;
  }
  std::lock_guard lock(mutex_);
  auto [it, inserted] = slots_.try_emplace(desc);
  if (inserted) {
    it->second = std::make_unique<Slot>();
    it->second->desc = desc;
    QueueLocked(*it->second);
  }
}

std::vector<GraphicsPipelineDesc> PipelineCache::Made() {
  std::lock_guard lock(mutex_);
  std::vector<GraphicsPipelineDesc> made;
  made.reserve(slots_.size());
  for (const auto& [desc, slot] : slots_) {
    if (slot->state == State::kMade) {
      made.push_back(desc);
    }
  }
  return made;
}

GraphicsPipeline* PipelineCache::MakeInto(Slot& slot) {
  GraphicsPipeline* pipeline = nullptr;
  {
    DETIP_ZONE("rhi make pipeline");
    pipeline = device_.MakePipeline(slot.desc);
  }
  if (!pipeline) {
    LogError("rhi: a pipeline could not be made");
  }
  {
    std::lock_guard lock(mutex_);
    slot.pipeline = pipeline;
    slot.state = pipeline ? State::kMade : State::kFailed;
  }
  settled_.notify_all();
  return pipeline;
}

void PipelineCache::QueueLocked(Slot& slot) {
  queue_.push_back(&slot);
  if (workers_.empty() && !stopping_) {
    const uint32_t count = WorkerCount();
    for (uint32_t i = 0; i < count; ++i) {
      workers_.emplace_back([this] { WorkerLoop(); });
    }
  }
  work_.notify_one();
}

void PipelineCache::WorkerLoop() {
  DETIP_THREAD_NAME("pipeline worker");
  SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
  std::unique_lock lock(mutex_);
  for (;;) {
    work_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
    if (stopping_) {
      return;
    }
    Slot* slot = queue_.front();
    queue_.pop_front();
    if (slot->state != State::kQueued) {
      continue;  // made meanwhile by a thread that could not wait
    }
    slot->state = State::kMaking;
    lock.unlock();
    MakeInto(*slot);
    made_by_workers_.fetch_add(1, std::memory_order_relaxed);
    lock.lock();
  }
}

void PipelineCache::Stop() {
  {
    std::lock_guard lock(mutex_);
    stopping_ = true;
  }
  work_.notify_all();
  for (std::thread& worker : workers_) {
    worker.join();
  }
  workers_.clear();
  // Slots still queued are dropped: the device is going.
  std::lock_guard lock(mutex_);
  for (auto& [desc, slot] : slots_) {
    if (slot->state == State::kQueued) {
      slot->state = State::kFailed;
    }
  }
}

}  // namespace detip::native::render::rhi
