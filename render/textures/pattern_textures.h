#pragma once

// Pattern textures: the pictures of the mods' pinata patterns (docs/native_fabric_variants.md 4), on the graphics card. A
// part picture is one 8 bit channel whose value is a part's number; a map (what shows of the pinata's own face, what glows
// and what is metal) is RGBA8. They have TextureIds of their own (render_types.h, PatternTexture), so a draw names one as any
// other texture.
//
// A picture is read, held to the largest size and given its smaller levels on a worker thread, then uploaded with the next
// frame; until then a bind answers `found` false and the pinata is drawn in its own colours. The worker takes the pictures
// in the order they were asked for, so one may be made of what the reading of those before it kept. The shader reads a part
// picture's texels, never filtered (shaders/render_model_pattern.hlsli).
//
// Threads: Create, Refresh, Release and SetLargest from any thread. Attach, Run, Bind, Average and Detach on the render thread.

#include <array>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <variant>
#include <vector>

#include "render/render_quality.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"
#include "render/textures/pattern_pictures.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render {

namespace frame {
class FrameBindings;
}

class PatternTextures {
 public:
  static constexpr uint32_t kCapacity = 1u << kPatternSlotBits;

  using Picture = std::variant<PartPicture, MapPicture>;
  // Reads a picture, on the worker thread; none when it cannot be read (the reader has said why). Kept with the texture and
  // called again when the largest size changes.
  using Reader = std::function<std::optional<Picture>()>;

  ~PatternTextures();

  // A texture whose picture `read` gives, `name` for the log; none when every slot is taken.
  TextureId Create(std::string name, Reader read);
  // Its picture asked of its reader again, for one that changed; drawn as it was until then.
  void Refresh(TextureId texture);
  // Let go once the frames that could read it are done.
  void Release(TextureId texture);
  // The largest a part picture is drawn at from now on (quality::kUsualPatternSize before the first call); a map is held to
  // half of it. A larger picture starts at its first level this size. The pictures already there are read again and drawn as
  // they are until then.
  void SetLargest(uint32_t largest);

  void Attach(rhi::Device* device, frame::FrameBindings* bindings);
  void Detach();
  // The pictures read since the last frame, recorded into `commands` ahead of the frame.
  void Run(rhi::CommandList* commands);
  TextureBinding Bind(const TextureRef& ref);
  // The colour a map sheds as light (ShedColour); false for a part picture and for one not uploaded yet.
  bool Average(TextureId texture, float out[3]);

 private:
  // A picture's levels as they are uploaded.
  struct Levels {
    uint32_t width = 0, height = 0;
    rhi::Format format = rhi::Format::kR8;
    std::vector<std::vector<uint8_t>> texels{};
    std::optional<std::array<float, 3>> average{};
  };
  // A slot as the game's threads and the worker see it (under the lock) and as the render thread does (the texture).
  struct Slot {
    bool live = false;        // made and not released
    bool released = false;    // released; the render thread lets the texture go
    uint32_t generation = 0;  // counts the textures the slot has held, so a read that comes late finds its own gone
    std::string name{};
    Reader read{};
    std::optional<Levels> levels{};  // read and not uploaded yet
    bool said = false;               // its size is in the log
    // The render thread's.
    uint32_t width = 0, height = 0;
    uint32_t uploads = 0;
    std::optional<std::array<float, 3>> average{};
    rhi::TexturePtr texture{};
  };

  static Levels LevelsFor(PartPicture picture, uint32_t largest);
  static Levels LevelsFor(MapPicture picture, uint32_t largest);

  void WorkerMain();
  void Upload(rhi::CommandList* commands, Slot& at);
  Slot* Find(TextureId texture);  // its slot, null when the slot holds another; under the lock

  std::mutex mutex_;
  std::condition_variable changed_;
  std::array<Slot, kCapacity> slots_;
  std::deque<uint32_t> queue_;  // the slots whose picture is not read yet
  uint32_t largest_ = quality::kUsualPatternSize;
  bool stopping_ = false;
  std::thread worker_;  // started with the first picture
  rhi::Device* device_ = nullptr;
  frame::FrameBindings* bindings_ = nullptr;
};

}  // namespace detip::native::render
