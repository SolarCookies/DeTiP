// settings preview, native only: the PC settings' comparison of a graphics option (settings_preview.h).

#include "game/settings/settings_preview.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <stb_image.h>

#include "game/render/render_device.h"
#include "game/settings/settings.h"
#include "game/settings/settings_canvas.h"
#include "platform/platform_files.h"
#include "platform/platform_input.h"
#include "render/overlay/overlay.h"
#include "render/renderer.h"

namespace detip::native::settings {

namespace {

namespace input = platform::input;
namespace rhi = render::rhi;

// How an option is compared (settings_preview.h): frames taking turns, or two pictures taken once.
enum class Way : uint8_t { kLive, kStill };

// A graphics option with a comparison: how, the value it is compared with while it is at its default (with any other
// value it is compared with its default), how far its pictures are enlarged about their middle, so the steps along an
// edge show, and whether it opens on its reference pictures (the options a player's own scene often shows little of).
struct Option {
  std::string_view name;
  Way way;
  std::string_view against;
  float zoom;
  bool reference;
};

constexpr Option kOptions[] = {
    {kGrassLayers, Way::kLive, "0", 1.0f, false},
    {kFurLayers, Way::kLive, "0", 1.0f, true},
    {kLodDistance, Way::kLive, "off", 1.0f, true},
    {kFurLodDistance, Way::kLive, "off", 1.0f, true},
    {kFurStyle, Way::kLive, "masked", 1.0f, true},
    {kBloom, Way::kLive, "false", 1.0f, false},
    {kDepthOfField, Way::kLive, "false", 1.0f, false},
    {kFurPhysics, Way::kLive, "false", 1.0f, true},
    {kMembraneMotion, Way::kLive, "false", 1.0f, false},
    {kScreenEffects, Way::kLive, "false", 1.0f, false},
    {kShadowResolution, Way::kStill, "off", 1.0f, true},
    {kAntiAliasing, Way::kStill, "smaa", 3.0f, false},
    {kRenderer, Way::kStill, "deferred", 1.0f, false},
    {kImprovedLighting, Way::kStill, "true", 1.0f, true},
    {kGardenLights, Way::kStill, "off", 1.0f, true},
    {kEmissiveLights, Way::kStill, "off", 1.0f, true},
    {kMoonlitNights, Way::kStill, "off", 1.0f, true},
    {kCursorLight, Way::kStill, "false", 1.0f, true},
    {kCursorColourGlow, Way::kStill, "false", 1.0f, true},
    {kSoftShadows, Way::kStill, "normal", 1.0f, false},
    {kSoftOcclusion, Way::kStill, "normal", 1.0f, false},
    {kPaperLight, Way::kStill, "normal", 1.0f, false},
    {kSkyAndFog, Way::kStill, "normal", 1.0f, false},
    {kSoftBloom, Way::kStill, "normal", 1.0f, false},
    {kRayShadows, Way::kStill, "soft", 1.0f, true},
    {kRayOcclusion, Way::kStill, "normal", 1.0f, true},
    {kRayBounce, Way::kStill, "normal", 1.0f, true},
    {kRayReflections, Way::kStill, "water", 1.0f, true},
    {kRayLights, Way::kStill, "normal", 1.0f, true},
};

// Where the reference pictures are, beside the program (data/settings_refs, copied there by the build).
constexpr std::string_view kRefFolder = "data/settings_refs";

// The pictures are kept at most this wide (a frame read back is shrunk by a whole number of its pixels to fit).
constexpr uint32_t kShownWidth = 1280;
// A value is drawn some frames after it is handed over: the game makes part of a frame's draw a frame ahead of the
// thread that draws the PC settings. Frames taking turns hold each value this many frames and read the last, which is
// drawn wholly with it.
constexpr int kHoldFrames = 3;
// A still comparison holds each value this many frames before its picture is read, so the renderer has also recorded a
// frame with it and made what it needs (the shadow maps, the G-buffer).
constexpr int kSettleFrames = 6;
// How fast the right stick moves the divider: the comparison's width a second, pushed all the way.
constexpr float kStickSpeed = 0.6f;
constexpr int16_t kStickDeadZone = 8000;

// A frame read back and shrunk to show, for the comparison (generation) it was asked for.
struct Shot {
  std::vector<uint8_t> rgba;
  uint32_t width = 0;
  uint32_t height = 0;
  uint64_t generation = 0;
  bool fresh = false;
};

// The shots the renderer's thread hands over: [0] the frame as set, [1] at the other value.
struct Shots {
  std::mutex mutex;
  std::array<Shot, 2> shots;
};

// A picture of the comparison the overlay shows.
struct PreviewPicture {
  ImTextureID id = ImTextureID_Invalid;
  uint32_t width = 0;
  uint32_t height = 0;
};

// The comparison open, on the thread that draws the PC settings.
struct State {
  std::array<PreviewPicture, 2> refs;  // the reference pictures: [0] the value as set, [1] the value it is compared with
  bool reference = false;              // the reference pictures are shown, not the player's own scene
  bool stickPressed = false;           // the right stick's press, held last frame
  std::shared_ptr<Shots> shots = std::make_shared<Shots>();
  const Option* option = nullptr;
  std::string key;      // the option, its value as set and the value it is compared with
  std::string set;      // its value as set
  std::string against;  // the value it is compared with
  uint64_t generation = 0;
  int drawing = -1;  // how frames are drawn now (Live): 0 as set, 1 at the other value, -1 not begun
  int held = 0;      // frames handed over since it began
  int step = 0;    // a still comparison's step (Still)
  int wait = 0;
  bool overriding = false;              // the other value is handed to the renderer
  std::array<bool, 2> taken{};          // each picture arrived for this comparison
  std::array<PreviewPicture, 2> pictures;
  float divider = 0.5f;  // the share of the width left of the divider
  bool dragging = false;
};

State& TheState() {
  static State state;
  return state;
}

const Option* FindOption(std::string_view name) {
  for (const Option& option : kOptions) {
    if (option.name == name) {
      return &option;
    }
  }
  return nullptr;
}

// A frame read back as opaque RGBA at most kShownWidth wide, each pixel the mean of a square of the frame's.
void Shrink(const rhi::ReadImage& image, Shot& shot) {
  const uint32_t step = std::max(1u, (image.width + kShownWidth - 1) / kShownWidth);
  shot.width = image.width / step;
  shot.height = image.height / step;
  shot.rgba.resize(size_t(shot.width) * shot.height * 4);
  const uint32_t area = step * step;
  for (uint32_t y = 0; y < shot.height; ++y) {
    uint8_t* out = shot.rgba.data() + size_t(y) * shot.width * 4;
    for (uint32_t x = 0; x < shot.width; ++x, out += 4) {
      uint32_t sum[3] = {};
      for (uint32_t dy = 0; dy < step; ++dy) {
        const uint8_t* in = image.pixels.data() + size_t(y * step + dy) * image.row_bytes + size_t(x) * step * 4;
        for (uint32_t dx = 0; dx < step; ++dx, in += 4) {
          sum[0] += in[0];
          sum[1] += in[1];
          sum[2] += in[2];
        }
      }
      out[0] = uint8_t(sum[0] / area);
      out[1] = uint8_t(sum[1] / area);
      out[2] = uint8_t(sum[2] / area);
      out[3] = 255;
    }
  }
}

// The frame being handed over now read back as picture `which` of this comparison.
void ReadBack(State& state, int which) {
  render::Renderer* renderer = render::renderDeviceRenderer();
  if (renderer == nullptr) {
    return;
  }
  renderer->ReadScene([shots = state.shots, generation = state.generation, which](std::optional<rhi::ReadImage> image) {
    if (!image || image->format != rhi::Format::kRGBA8 || image->width == 0 || image->height == 0) {
      return;
    }
    Shot shot;
    Shrink(*image, shot);
    shot.generation = generation;
    shot.fresh = true;
    std::lock_guard lock(shots->mutex);
    shots->shots[size_t(which)] = std::move(shot);
  });
}

// The frames from the next drawn as set (0) or at the other value (1).
void DrawAs(State& state, int which) {
  if (which == 1) {
    settingsApplyGraphicsPreview(state.option->name, state.against);
    state.overriding = true;
  } else if (state.overriding) {
    settingsApplyGraphicsPreview({}, {});
    state.overriding = false;
  }
}

void ReleasePicture(PreviewPicture& picture) {
  if (picture.id != ImTextureID_Invalid) {
    render::overlay::DestroyImage(picture.id);
  }
  picture = {};
}

// The reference picture of an option at a value, read from the program's data/settings_refs; none when there is no
// such picture (an option or a value the capture has not taken).
PreviewPicture LoadRef(std::string_view name, std::string_view value) {
  const std::filesystem::path path = platform::ShippedFolder() / kRefFolder / settingsPreviewRefFile(name, value);
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return {};
  }
  const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  int width = 0, height = 0, channels = 0;
  stbi_uc* pixels = stbi_load_from_memory(reinterpret_cast<const stbi_uc*>(bytes.data()), int(bytes.size()), &width, &height, &channels, 4);
  if (pixels == nullptr) {
    return {};
  }
  PreviewPicture picture;
  picture.id = render::overlay::CreateImage(uint32_t(width), uint32_t(height), pixels);
  picture.width = uint32_t(width);
  picture.height = uint32_t(height);
  stbi_image_free(pixels);
  return picture;
}

// The comparison's reference pictures read for its two values; whether both are there.
bool LoadRefs(State& state) {
  for (PreviewPicture& picture : state.refs) {
    ReleasePicture(picture);
  }
  state.refs[0] = LoadRef(state.option->name, state.set);
  state.refs[1] = LoadRef(state.option->name, state.against);
  return state.refs[0].id != ImTextureID_Invalid && state.refs[1].id != ImTextureID_Invalid;
}

bool HasRefs(const State& state) {
  return state.refs[0].id != ImTextureID_Invalid && state.refs[1].id != ImTextureID_Invalid;
}

// The shots read back for this comparison made the pictures shown.
void TakeShots(State& state) {
  std::array<Shot, 2> taken;
  {
    std::lock_guard lock(state.shots->mutex);
    for (size_t which = 0; which < 2; ++which) {
      Shot& shot = state.shots->shots[which];
      if (shot.fresh && shot.generation == state.generation) {
        taken[which] = std::move(shot);
      }
      shot.fresh = false;
    }
  }
  for (size_t which = 0; which < 2; ++which) {
    const Shot& shot = taken[which];
    if (shot.rgba.empty()) {
      continue;
    }
    PreviewPicture& picture = state.pictures[which];
    if (picture.id != ImTextureID_Invalid && picture.width == shot.width && picture.height == shot.height) {
      render::overlay::UpdateImage(picture.id, shot.width, shot.height, shot.rgba.data());
    } else {
      if (picture.id != ImTextureID_Invalid) {
        render::overlay::DestroyImage(picture.id);
      }
      picture.id = render::overlay::CreateImage(shot.width, shot.height, shot.rgba.data());
      picture.width = shot.width;
      picture.height = shot.height;
    }
    state.taken[which] = true;
  }
}

void Stop(State& state) {
  if (state.option == nullptr) {
    return;
  }
  DrawAs(state, 0);
  ++state.generation;
  state.option = nullptr;
  state.key.clear();
  state.drawing = -1;
  state.dragging = false;
  for (PreviewPicture& picture : state.pictures) {
    ReleasePicture(picture);
  }
  for (PreviewPicture& picture : state.refs) {
    ReleasePicture(picture);
  }
  state.reference = false;
}

// Frames take turns, kHoldFrames each: the last frame of a turn is read back as what it was drawn as, and the next turn
// is drawn the other way. The turns wait for the first picture as set, which hides them behind the screen
// (settingsPreviewDrawBehind).
void LiveFrame(State& state) {
  if (state.drawing >= 0 && ++state.held < kHoldFrames) {
    return;
  }
  if (state.drawing >= 0) {
    ReadBack(state, state.drawing);
  }
  const int next = state.drawing == 0 && state.taken[0] ? 1 : 0;
  DrawAs(state, next);
  state.drawing = next;
  state.held = 0;
}

// Each value held a few frames and one frame of it read back: as set, then the other value, then as set again.
void StillFrame(State& state) {
  switch (state.step) {
    case 0:
      DrawAs(state, 0);
      state.wait = kSettleFrames;
      state.step = 1;
      break;
    case 1:
      if (--state.wait <= 0) {
        ReadBack(state, 0);
        state.step = 2;
      }
      break;
    case 2:
      if (state.taken[0]) {
        DrawAs(state, 1);
        state.wait = kSettleFrames;
        state.step = 3;
      }
      break;
    case 3:
      if (--state.wait <= 0) {
        ReadBack(state, 1);
        DrawAs(state, 0);
        state.wait = kSettleFrames;
        state.step = 4;
      }
      break;
    case 4:
      if (--state.wait <= 0 && state.taken[1]) {
        state.step = 5;
      }
      break;
    default:
      break;
  }
}

constexpr int kStillDone = 5;

// A value as the PC settings show it.
std::string ValueName(const Setting& setting, std::string_view text) {
  if (setting.kind == SettingKind::kBool) {
    return text == "true" ? "On" : "Off";
  }
  for (const SettingChoice& choice : setting.choices) {
    if (choice.value == text) {
      return choice.label;
    }
  }
  return std::string(text);
}

}  // namespace

bool settingsPreviewHas(std::string_view name) {
  if (FindOption(name) == nullptr || render::renderDeviceRenderer() == nullptr) {
    return false;
  }
  const Setting* setting = settingsFind(name);
  return setting != nullptr && (setting->available == nullptr || setting->available(nullptr));
}

void settingsPreviewFrame(std::string_view name) {
  State& state = TheState();
  const Option* option = name.empty() || !settingsPreviewHas(name) ? nullptr : FindOption(name);
  const Setting* setting = option != nullptr ? settingsFind(name) : nullptr;
  if (setting == nullptr) {
    Stop(state);
    return;
  }
  const std::string& set = setting->Value();
  const std::string against = set != setting->defaultText ? setting->defaultText : std::string(option->against);
  std::string key = std::format("{}|{}|{}", name, set, against);
  if (key != state.key) {
    // The frames already made may have been drawn with the comparison before, so the turns begin again.
    DrawAs(state, 0);
    ++state.generation;
    state.option = option;
    state.key = std::move(key);
    state.set = set;
    state.against = against;
    state.drawing = -1;
    state.step = 0;
    state.taken = {};
    state.reference = LoadRefs(state) && option->reference;
  }
  if (state.reference) {
    // The reference pictures need no frames of the player's scene drawn another way.
    DrawAs(state, 0);
    return;
  }
  TakeShots(state);
  if (option->way == Way::kLive) {
    LiveFrame(state);
  } else {
    StillFrame(state);
  }
}

void settingsPreviewDrawBehind(Canvas& canvas) {
  const State& state = TheState();
  if (state.option == nullptr || state.reference || state.pictures[0].id == ImTextureID_Invalid) {
    return;
  }
  if (state.option->way == Way::kLive || state.step < kStillDone) {
    canvas.Fill(state.pictures[0].id);
  }
}

void settingsPreviewDraw(Canvas& canvas, const ImVec2& min, const ImVec2& max) {
  State& state = TheState();
  // The pictures' box: 16 by 9, as large as fits, in the middle.
  const float boxWidth = std::min(max.x - min.x, (max.y - min.y) * 16.0f / 9.0f);
  const float boxHeight = boxWidth * 9.0f / 16.0f;
  const ImVec2 a(min.x + (max.x - min.x - boxWidth) * 0.5f, min.y + (max.y - min.y - boxHeight) * 0.5f);
  const ImVec2 b(a.x + boxWidth, a.y + boxHeight);
  canvas.Rect(a, b, IM_COL32(0, 0, 0, 255));
  const Setting* setting = state.option != nullptr ? settingsFind(state.option->name) : nullptr;
  if (setting == nullptr) {
    canvas.TextIn(a, b, kSmallSize, colours::kTextWhite, "No comparison for this option.", Align::kCentre);
    return;
  }
  // The source: the reference pictures or the player's own scene, switched by the right stick's press, R or a click on the
  // switch over the pictures. A comparison with no reference pictures has no switch.
  const bool hasRefs = HasRefs(state);
  bool toggle = ImGui::IsKeyPressed(ImGuiKey_R, false);
  bool stick = false;
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    input::PadState pad;
    if (input::GetMenuPadState(user, pad) && (pad.buttons & input::pad_button::kRightThumb) != 0) {
      stick = true;
    }
  }
  toggle = toggle || (stick && !state.stickPressed);
  state.stickPressed = stick;
  const std::string sourceText = state.reference ? "Reference  (R3 / R: Your scene)" : "Your scene  (R3 / R: Reference)";
  constexpr float kNotePad = 20.0f;  // a note's width past its text
  const float sourceWidth = canvas.TextWidth(kSmallSize, sourceText) + kNotePad;
  const ImVec2 sourceMin((a.x + b.x - sourceWidth) * 0.5f, b.y - 40.0f);
  const ImVec2 sourceMax(sourceMin.x + sourceWidth, sourceMin.y + 30.0f);
  if (hasRefs && canvas.Hovered(sourceMin, sourceMax) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    toggle = true;
  }
  if (hasRefs && toggle) {
    state.reference = !state.reference;
  }

  const bool reference = state.reference && hasRefs;
  const PreviewPicture& set = reference ? state.refs[0] : state.pictures[0];
  const PreviewPicture& other = reference ? state.refs[1] : state.pictures[1];
  const bool ready = reference || (set.id != ImTextureID_Invalid && other.id != ImTextureID_Invalid && (state.option->way == Way::kLive || state.step >= kStillDone));
  if (set.id == ImTextureID_Invalid || other.id == ImTextureID_Invalid) {
    canvas.TextIn(a, b, kSmallSize, colours::kTextWhite, "Taking the pictures...", Align::kCentre);
    if (hasRefs) {
      canvas.Note(sourceMin, sourceText);
    }
    return;
  }

  // The divider: dragged with the pointer from anywhere on the pictures, or moved with the right stick.
  if (canvas.Hovered(a, b) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
    state.dragging = true;
  }
  if (!ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
    state.dragging = false;
  }
  if (state.dragging) {
    state.divider = (canvas.Pointer().x - a.x) / boxWidth;
  }
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    input::PadState pad;
    if (input::GetMenuPadState(user, pad) && (pad.thumbRX > kStickDeadZone || pad.thumbRX < -kStickDeadZone)) {
      state.divider += float(pad.thumbRX) / 32767.0f * kStickSpeed * ImGui::GetIO().DeltaTime;
      break;
    }
  }
  state.divider = std::clamp(state.divider, 0.0f, 1.0f);

  // Both pictures show the middle 16 by 9 of the frame (all of a wider window's height), enlarged about the middle by
  // the option's zoom; the other value left of the divider, the value as set right of it. A reference picture is 16 by 9
  // and taken already enlarged.
  const float aspect = float(set.width) / float(std::max(1u, set.height));
  float uSpan = std::min(1.0f, (16.0f / 9.0f) / aspect);
  float vSpan = std::min(1.0f, aspect / (16.0f / 9.0f));
  const float zoom = reference ? 1.0f : state.option->zoom;
  uSpan /= zoom;
  vSpan /= zoom;
  const float u0 = 0.5f - uSpan * 0.5f, v0 = 0.5f - vSpan * 0.5f;
  const float split = a.x + boxWidth * state.divider;
  const float uSplit = u0 + uSpan * state.divider;
  canvas.ImageUv(a, ImVec2(split, b.y), other.id, ImVec2(u0, v0), ImVec2(uSplit, v0 + vSpan));
  canvas.ImageUv(ImVec2(split, a.y), b, set.id, ImVec2(uSplit, v0), ImVec2(u0 + uSpan, v0 + vSpan));
  canvas.Line(ImVec2(split, a.y), ImVec2(split, b.y), IM_COL32(255, 255, 255, 230), 2.0f);
  canvas.Rect(ImVec2(split - 5.0f, (a.y + b.y) * 0.5f - 18.0f), ImVec2(split + 5.0f, (a.y + b.y) * 0.5f + 18.0f), IM_COL32(255, 255, 255, 230), 4.0f);

  constexpr float kNoteInset = 8.0f;
  canvas.Note(ImVec2(a.x + kNoteInset, a.y + kNoteInset), ValueName(*setting, state.against));
  const std::string now = "Now: " + ValueName(*setting, state.set);
  canvas.Note(ImVec2(b.x - kNoteInset - canvas.TextWidth(kSmallSize, now) - kNotePad, a.y + kNoteInset), now);
  if (hasRefs) {
    canvas.Note(sourceMin, sourceText);
  }
  if (!ready) {
    canvas.Note(ImVec2((a.x + b.x) * 0.5f - 90.0f, b.y - 76.0f), "Taking the pictures...");
  } else if (state.option->zoom > 1.0f) {
    const std::string enlarged = std::format("Enlarged {} times", int(state.option->zoom));
    canvas.Note(ImVec2((a.x + b.x - canvas.TextWidth(kSmallSize, enlarged) - kNotePad) * 0.5f, b.y - 76.0f), enlarged);
  }
}

std::string settingsPreviewRefFile(std::string_view name, std::string_view value) {
  constexpr std::string_view kPrefix = "graphics.";
  if (name.starts_with(kPrefix)) {
    name.remove_prefix(kPrefix.size());
  }
  std::string file = std::format("{}__{}", name, value);
  for (char& c : file) {
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    if (!plain) {
      c = '_';
    }
  }
  return file + ".jpg";
}

float settingsPreviewZoom(std::string_view name) {
  const Option* option = FindOption(name);
  return option != nullptr ? option->zoom : 1.0f;
}

}  // namespace detip::native::settings
