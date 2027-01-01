// Frame statistics, native only: a frame's times, and the --frame-stats CSV (frame_stats.h).

#include "core/frame_stats.h"

#include <format>
#include <fstream>
#include <string>

namespace detip::native::profile {

namespace {

// The columns of the sections and counts, in the enums' order.
constexpr std::string_view kStatColumns[] = {"pump_ms", "imap_turn_ms", "predraw_ms", "file_turn_ms", "tick_ms", "draw_ms", "job_wait_ms", "begin_frame_wait_ms", "pace_ms", "frame_end_ms", "render_jobs_ms", "render_record_ms", "render_present_ms", "vision_turn_ms", "files_ms", "render_files_ms", "system_events_ms", "controllers_ms", "main_work_ms"};
constexpr std::string_view kCountColumns[] = {"astar_searches", "astar_nodes", "file_calls", "page_faults", "page_reads", "draws", "triangles", "shadow_triangles", "reflection_triangles", "opaque_triangles"};
constexpr std::string_view kGpuColumns[] = {"gpu_frame_ms", "gpu_uploads_ms", "gpu_compute_ms", "gpu_offscreen_ms", "gpu_sun_shadow_0_ms", "gpu_sun_shadow_1_ms", "gpu_cube_shadow_ms", "gpu_screen_mask_ms", "gpu_reflection_ms", "gpu_opaque_ms", "gpu_scene_effects_0_ms", "gpu_sky_ms", "gpu_particles_before_copy_ms", "gpu_transparent_ms", "gpu_particles_after_copy_ms", "gpu_draw_25d_ms", "gpu_dof_fog_ms", "gpu_scene_effects_3_ms", "gpu_exposure_bloom_ms", "gpu_scene_effects_4_ms", "gpu_ui_ms", "gpu_in_frame_ms", "gpu_present_ms"};
static_assert(std::size(kStatColumns) == static_cast<size_t>(FrameStat::kCount), "every section has its column");
static_assert(std::size(kCountColumns) == static_cast<size_t>(FrameCount::kCount), "every count has its column");
static_assert(std::size(kGpuColumns) == kFrameGpuColumns, "every GPU time has its column");

struct Writer {
  std::ofstream file;
  std::chrono::steady_clock::time_point lastFrameEnd;  // none before the first frame's
  std::string row;
};

Writer& TheWriter() {
  static Writer writer;
  return writer;
}

double Milliseconds(uint64_t nanoseconds) {
  return static_cast<double>(nanoseconds) / 1'000'000.0;
}

}  // namespace

bool FrameStatsOpen(const std::filesystem::path& file) {
  Writer& writer = TheWriter();
  FrameStatsClose();
  std::error_code error;
  if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), error);
  writer.file.open(file, std::ios::binary | std::ios::trunc);
  if (!writer.file) {
    return false;
  }
  std::string header = "frame,frame_ms";
  for (std::string_view column : kStatColumns) header += std::format(",{}", column);
  for (std::string_view column : kCountColumns) header += std::format(",{}", column);
  for (std::string_view column : kGpuColumns) header += std::format(",{}", column);
  header += '\n';
  writer.file << header;
  for (std::atomic<uint64_t>& sum : frame_stats_detail::gNanoseconds) sum.store(0, std::memory_order_relaxed);
  for (std::atomic<uint64_t>& count : frame_stats_detail::gCounts) count.store(0, std::memory_order_relaxed);
  for (std::atomic<uint64_t>& sum : frame_stats_detail::gGpuNanoseconds) sum.store(0, std::memory_order_relaxed);
  frame_stats_detail::gGpuRead.store(false, std::memory_order_relaxed);
  writer.lastFrameEnd = std::chrono::steady_clock::now();
  frame_stats_detail::gOn.store(true, std::memory_order_relaxed);
  return true;
}

FrameTimes FrameStatsFrameEnd(uint64_t frame) {
  Writer& writer = TheWriter();
  FrameTimes times;
  const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
  if (writer.lastFrameEnd != std::chrono::steady_clock::time_point{}) {
    times.frame = std::chrono::duration<double, std::milli>(now - writer.lastFrameEnd).count();
  }
  writer.lastFrameEnd = now;
  for (size_t i = 0; i < times.sections.size(); ++i) times.sections[i] = Milliseconds(frame_stats_detail::gNanoseconds[i].exchange(0, std::memory_order_relaxed));
  for (size_t i = 0; i < times.counts.size(); ++i) times.counts[i] = frame_stats_detail::gCounts[i].exchange(0, std::memory_order_relaxed);
  if (!writer.file.is_open()) {
    return times;
  }
  writer.row = std::format("{},{:.4f}", frame, times.frame);
  for (const double section : times.sections) writer.row += std::format(",{:.4f}", section);
  for (const uint64_t count : times.counts) writer.row += std::format(",{}", count);
  const bool gpu = frame_stats_detail::gGpuRead.exchange(false, std::memory_order_relaxed);
  for (std::atomic<uint64_t>& sum : frame_stats_detail::gGpuNanoseconds) {
    const uint64_t nanoseconds = sum.exchange(0, std::memory_order_relaxed);
    writer.row += gpu ? std::format(",{:.4f}", Milliseconds(nanoseconds)) : std::string(",");
  }
  writer.row += '\n';
  writer.file << writer.row;
  return times;
}

std::string FrameTimesText(const FrameTimes& times) {
  const auto of = [&times](FrameStat stat) { return times.Of(stat); };
  const double turns = of(FrameStat::kImapTurn) + of(FrameStat::kFileTurn) + of(FrameStat::kVisionTurn);
  // The parts a frame is made of one after another; what is left was spent between them.
  const double other = times.frame - of(FrameStat::kPump) - of(FrameStat::kPreDraw) - of(FrameStat::kDraw) - of(FrameStat::kFrameEnd);
  return std::format("{:.0f} ms: files {:.0f} ms in {} calls; events {:.0f} (the window's {:.0f}, the controllers' {:.0f}), before the draw {:.0f} (tick {:.0f}), draw {:.0f}, recording {:.0f}, other {:.0f}; of it waiting for the renderer {:.0f} (which was {:.0f} in files), render jobs {:.0f}, the other game threads {:.0f}, the frame rate {:.0f}; the thread worked {:.0f}, {} page faults, {} page reads on the PC", times.frame, of(FrameStat::kFiles), times.Of(FrameCount::kFileCalls), of(FrameStat::kPump), of(FrameStat::kSystemEvents), of(FrameStat::kControllers), of(FrameStat::kPreDraw), of(FrameStat::kTick), of(FrameStat::kDraw), of(FrameStat::kFrameEnd), other, of(FrameStat::kBeginFrameWait), of(FrameStat::kRenderFiles), of(FrameStat::kJobWait), turns, of(FrameStat::kPace), of(FrameStat::kMainWork), times.Of(FrameCount::kPageFaults), times.Of(FrameCount::kPageReads));
}

void FrameStatsClose() {
  Writer& writer = TheWriter();
  frame_stats_detail::gOn.store(false, std::memory_order_relaxed);
  if (writer.file.is_open()) {
    writer.file.close();
  }
}

}  // namespace detip::native::profile
