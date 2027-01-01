#pragma once

// The installed texture cache (docs/native_renderer.md 3.3): every texture of the install found by its aid (or its
// name, for a model's private textures, which have no aid of their own), loaded from its DDS at its first bind and
// uploaded whole: every mip level, every cube face, every frame. It replaces the old game's texture cache, which
// converted the game's textures from guest memory (frame_textures.cpp).
//
// * The tables. content/textures.csv gives each texture's file, format, size, type, frames and swizzle; content/index.csv
//   its file's size, checked before an upload. Both are read once, by Open.
// * Frames. A flipbook, a cube flipbook and an array texture are one DDS with an element per frame or slice. Each
//   element becomes a texture of its own, and a TextureRef's frame picks one: the shaders declare Texture2D and
//   TextureCube, and not every API can view one slice of an array as either.
// * Sizes. A block compressed texture whose side is not a multiple of 4 (256 x 2, 514 x 500) is created at the block
//   rounded size, which Direct3D 12 needs; the blocks already hold the padding, so the upload stays a straight copy.
//   TextureBinding gives the true size, so a draw can scale its coordinates.
// * Swizzle. textures.csv's swizzle (rgba for all but the four 8_8 textures, rg11) is applied to the texels as they
//   are uploaded, which then go up as RGBA8: not every API can swizzle a view (SDL GPU cannot). B8G8R8X8 textures go up
//   as B8G8R8A8 with their unused byte made opaque.
//
// * Reading ahead. A texture's DDS is read from the disk when it is uploaded, which is on the render thread's frame. A
//   scene's load asks for hundreds of textures at once, and read one by one there they stalled the frame that uploads
//   them for up to half a second (more on a busy hard disk). Prefetch, called when the game asks for a texture (its
//   asset unit loads), starts the file's read on one of a few reader threads instead, so the upload finds it read; an
//   upload whose file is still being read waits for that read, and one never read ahead reads it itself. What is
//   uploaded, and when, is unchanged.
//
// Threads: Open once before anything else. Find, FindByName and Info read tables that never change after Open, so any
// thread may call them, and so may Prefetch. Attach, Bind, Load, Release and Detach belong to the render thread.

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/dds_image.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render {

namespace frame {
class FrameBindings;
}

// textures.csv's swizzle: for each of red, green, blue and alpha, one of r, g, b, a, 0 and 1 in the format's own
// channels.
struct Swizzle {
  std::array<char, 4> channels = {'r', 'g', 'b', 'a'};
  bool identity() const { return channels == std::array<char, 4>{'r', 'g', 'b', 'a'}; }
};

// A texture's row of textures.csv.
struct TextureInfo {
  std::string name;
  Aid aid = 0;                  // 0 for a model's private texture
  std::string owner;            // the model a private texture belongs to
  std::filesystem::path file;   // under the install's content folder
  rhi::Format format = rhi::Format::kUnknown;
  uint32_t width = 0, height = 0;
  uint32_t levels = 1;
  TextureKind kind = TextureKind::k2D;
  uint32_t frames = 1;          // flipbook frames or array slices
  float frames_per_second = 0.0f;
  Swizzle swizzle;
  uint64_t file_bytes = 0;      // from index.csv; 0 when it gives none
  std::shared_ptr<const std::vector<uint8_t>> made;  // a texture that is not of the install: its DDS
};

class InstalledTextures {
 public:
  InstalledTextures() = default;
  ~InstalledTextures();
  InstalledTextures(const InstalledTextures&) = delete;
  InstalledTextures& operator=(const InstalledTextures&) = delete;

  // Reads the tables of the install at `install` (the folder holding content/); false (logged) when textures.csv is
  // missing or unreadable. `made` are textures beside the install's (TextureInfo::made), found and drawn as they are.
  bool Open(const std::filesystem::path& install, std::vector<TextureInfo> made = {});
  const std::filesystem::path& content() const { return content_; }
  size_t count() const { return infos_.size(); }

  TextureId Find(Aid aid) const;
  TextureId FindByName(std::string_view name) const;
  const TextureInfo* Info(TextureId texture) const;

  // Render thread: the frame's device and bindings the textures go with, and back out (every upload let go).
  void Attach(rhi::Device* device, frame::FrameBindings* bindings);
  void Detach();

  // The ref's texture and frame (modulo the frame count) with its sampler, loaded and uploaded into `commands` at its
  // first bind. A texture that failed to load binds its kind's null texture and is not tried again.
  TextureBinding Bind(rhi::CommandList* commands, const TextureRef& ref);
  // Uploads a texture now, ahead of its first bind (when its asset unit loads); false when it cannot be.
  bool Load(rhi::CommandList* commands, TextureId texture);
  // Drops a texture's upload; the backend keeps it while the frames in flight read it. Bound again, it loads again.
  void Release(TextureId texture);
  // Any thread: the texture's file read on a reader thread ahead of its Load (see Reading ahead above). A texture
  // already being read ahead is left alone.
  void Prefetch(TextureId texture);
  // Render thread: the average colour (0 to 1) of an uploaded texture's smallest level, its first frame's, for the
  // improved lighting's lights of glowing models (docs/native_deferred.md 11.8); false when it is not uploaded or its
  // format is not one read here.
  bool Average(TextureId texture, float out[3]) const;
  // Render thread: the colour (0 to 1) of a texture's frame at a UV, wrapped or clamped as `sampling` says, for the
  // improved lighting's glowing points (docs/native_deferred.md 11.11): from a small copy of the texels of its first
  // level no wider than 64, every frame's, read from the file at the first ask and kept. False when the texture cannot
  // be read or its format is not one read here.
  bool Sample(TextureId texture, uint16_t frame, const Sampling& sampling, float u, float v, float out[3]);

  struct Stats {
    uint32_t loaded = 0;
    uint32_t failed = 0;
    uint64_t uploaded_bytes = 0;
  };
  const Stats& stats() const { return stats_; }

 private:
  // What a texture has on the GPU: a texture per frame.
  struct Resident {
    std::vector<rhi::TexturePtr> frames;
    bool tried = false;
    bool averaged = false;
    float average[3] = {};
    uint8_t lowest_alpha = 0;  // texture_alpha.h, over every frame, face and level
  };

  // A texture's small copy for Sample: RGB8 texels, width by height, a frame each; no frames when it cannot be read.
  struct Texels {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<std::vector<uint8_t>> frames;
  };

  // A file read ahead: queued, being read, or read (its image, or why it could not be).
  struct ReadAhead {
    enum class State { kQueued, kReading, kRead };
    State state = State::kQueued;
    std::optional<DdsImage> image;
    std::string error;
  };

  bool ReadTextures(const std::filesystem::path& file);
  void Add(TextureInfo info);
  void ReadFileSizes(const std::filesystem::path& file);
  bool Upload(rhi::CommandList* commands, uint32_t row);
  // The row's DDS read after its size is checked against index.csv; nothing, with *error set, when it cannot be.
  std::optional<DdsImage> ReadImage(uint32_t row, std::string* error) const;
  // The row's DDS from its read ahead (waited for when still being read), else read now.
  std::optional<DdsImage> TakeImage(uint32_t row, std::string* error);
  // A read ahead no upload will take, let go (a queued one is never read).
  void DropReadAhead(uint32_t row);
  void ReaderMain();

  std::filesystem::path content_;
  std::vector<TextureInfo> infos_;
  std::unordered_map<Aid, uint32_t> by_aid_;
  std::unordered_map<std::string, uint32_t> by_name_;

  rhi::Device* device_ = nullptr;
  frame::FrameBindings* bindings_ = nullptr;
  std::vector<Resident> resident_;
  Stats stats_;

  std::mutex read_mutex_;
  std::condition_variable read_changed_;
  std::deque<uint32_t> read_queue_;
  std::unordered_map<uint32_t, std::shared_ptr<ReadAhead>> read_ahead_;  // by row
  std::vector<std::thread> readers_;
  bool stopping_ = false;

  std::mutex texels_mutex_;
  std::unordered_map<uint32_t, Texels> texels_;  // by row
};

}  // namespace detip::native::render
