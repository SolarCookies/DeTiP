// replay screen, native only: the screen a run offers when the playthrough's last run crashed (replay_internal.h,
// docs/native_replay.md, Crash recovery), and the one the program's own Checkpoints leaf on the front end's Garden
// Select ring opens (replay.h, replayCheckpointsOpen). In the look of the PC settings screen
// (game/settings/settings_screen.h): the game dimmed, the pip menu's pins round the gold board, its blue header, and on
// the pip's monitor the checkpoints as cards (the crashed run's, or every run's of the playthrough), each with its
// thumbnail, its frame and the playthrough's time, newest first.
//
// It is drawn with the PC settings screen's pieces (game/settings/settings_canvas.h and its font): the dimmed game, the
// pins, the board, the header and tab, the scan lined monitor, the olive cells with the sun ring cursor, the green LCDs,
// the paper help strip and the prompts with the game's button pictures. And it reads the controls as that screen does:
// left and right (the d-pad, the stick, the arrow keys) and LB and RB (Q and E, Page Up and Page Down) pick a
// checkpoint, held directions repeating, A (Enter) goes on from it and B (Escape) plays on without one; the pad is left
// alone while a key or mouse button is held and a moment after, as the keyboard also plays the pad. The mouse works
// too: a card under the pointer takes the focus and a click on it goes on from it. While it is open it holds the
// game's pads, as the PC settings do.
//
// Going on puts the checkpoint's saves back over the game's own (every save as it was kept in the checkpoint's folder
// first), starts the program again with the same command line and --replay-continue naming the checkpoint, and ends this
// run, whose segment is dropped: the new run opens the checkpoint's garden by itself and records the segment that goes on
// from it.

#include <algorithm>
#include <array>
#include <cstdlib>
#include <format>
#include <string>
#include <vector>

#include <imgui.h>
#include <miniz.h>

#include "game/replay/replay_internal.h"
#include "game/replay/replay_stream.h"
#include "game/settings/settings_canvas.h"
#include "game/settings/settings_screen.h"
#include "platform/platform.h"
#include "render/overlay/overlay.h"

namespace detip::native::replay {

namespace {

namespace input = platform::input;
using settings::Align;
using settings::Canvas;
namespace colours = settings::colours;

// The layout, in the game's 1280 by 720 units: the settings screen's board, header, tab and monitor, three cards across
// the monitor, the help strip and the prompts.
constexpr ImVec2 kBoardMin{196.0f, 58.0f};
constexpr ImVec2 kBoardMax{1084.0f, 598.0f};
constexpr ImVec2 kHeaderMin{258.0f, 104.0f};
constexpr ImVec2 kHeaderMax{1022.0f, 150.0f};
constexpr ImVec2 kTabMin{258.0f, 160.0f};
constexpr ImVec2 kTabMax{518.0f, 192.0f};
constexpr ImVec2 kMonitorMin{258.0f, 192.0f};
constexpr ImVec2 kMonitorMax{1022.0f, 556.0f};
constexpr float kMonitorRounding = 12.0f;
constexpr float kCardsLeft = 270.0f;
constexpr float kCardsTop = 212.0f;
constexpr float kCardWidth = 236.0f;
constexpr float kCardHeight = 212.0f;
constexpr float kCardGap = 16.0f;
constexpr int kCardsShown = 3;
constexpr ImVec2 kThumbSize{216.0f, 121.5f};
constexpr float kThumbInset = 10.0f;
constexpr float kCaptionInset = 6.0f;
constexpr float kLcdHeight = 28.0f;
constexpr ImVec2 kHelpMin{270.0f, 432.0f};
constexpr ImVec2 kHelpMax{1010.0f, 544.0f};
constexpr float kHelpInset = 14.0f;
constexpr float kPromptsTop = 654.0f;
constexpr int16_t kStickPushed = 16000;
constexpr double kRepeatDelay = 0.4;
constexpr double kRepeatInterval = 0.1;
constexpr double kKeyboardQuiet = 1.0 / 3.0;

// A PNG the program wrote itself (8 bit RGBA, render_screenshots.cpp) read back into pixels. False for anything else.
bool ReadPng(const std::vector<uint8_t>& file, uint32_t& width, uint32_t& height, std::vector<uint8_t>& rgba) {
  constexpr uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (file.size() < 8 || !std::equal(kSignature, kSignature + 8, file.begin())) {
    return false;
  }
  const auto big = [&](size_t at) { return (uint32_t{file[at]} << 24) | (uint32_t{file[at + 1]} << 16) | (uint32_t{file[at + 2]} << 8) | file[at + 3]; };
  std::vector<uint8_t> compressed;
  width = height = 0;
  for (size_t at = 8; at + 12 <= file.size();) {
    const uint32_t length = big(at);
    const std::string_view type(reinterpret_cast<const char*>(file.data() + at + 4), 4);
    if (at + 12 + length > file.size()) {
      return false;
    }
    const uint8_t* data = file.data() + at + 8;
    if (type == "IHDR") {
      width = big(at + 8);
      height = big(at + 12);
      if (length < 13 || data[8] != 8 || data[9] != 6 || data[12] != 0) {
        return false;
      }
    } else if (type == "IDAT") {
      compressed.insert(compressed.end(), data, data + length);
    }
    at += 12 + length;
  }
  const size_t stride = static_cast<size_t>(width) * 4;
  std::vector<uint8_t> raw;
  if (width == 0 || height == 0 || !Inflate(compressed, (stride + 1) * height, raw)) {
    return false;
  }
  rgba.assign(stride * height, 0);
  for (uint32_t y = 0; y < height; ++y) {
    const uint8_t filter = raw[y * (stride + 1)];
    const uint8_t* in = raw.data() + y * (stride + 1) + 1;
    uint8_t* out = rgba.data() + y * stride;
    const uint8_t* up = y == 0 ? nullptr : out - stride;
    for (size_t x = 0; x < stride; ++x) {
      const int a = x >= 4 ? out[x - 4] : 0;
      const int b = up != nullptr ? up[x] : 0;
      const int c = x >= 4 && up != nullptr ? up[x - 4] : 0;
      int value = in[x];
      switch (filter) {
        case 1: value += a; break;
        case 2: value += b; break;
        case 3: value += (a + b) / 2; break;
        case 4: {
          const int p = a + b - c;
          const int pa = std::abs(p - a);
          const int pb = std::abs(p - b);
          const int pc = std::abs(p - c);
          value += pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
          break;
        }
        default: break;
      }
      out[x] = static_cast<uint8_t>(value);
    }
  }
  return true;
}

// "1:02:03" for a play time.
std::string Duration(double seconds) {
  const uint64_t whole = static_cast<uint64_t>(std::max(seconds, 0.0));
  return std::format("{}:{:02}:{:02}", whole / 3600, (whole / 60) % 60, whole % 60);
}

// The buttons the screen reads, as the settings screen reads them: every pad's buttons, the left stick as the d-pad.
uint16_t PadButtons() {
  uint16_t buttons = 0;
  for (uint32_t user = 0; user < input::kPadCount; ++user) {
    input::PadState pad;
    if (!input::GetMenuPadState(user, pad)) {
      continue;
    }
    buttons |= pad.buttons;
    if (pad.thumbLX < -kStickPushed) buttons |= input::pad_button::kDpadLeft;
    if (pad.thumbLX > kStickPushed) buttons |= input::pad_button::kDpadRight;
  }
  return buttons;
}

bool AnyKeyOrButtonDown() {
  for (uint32_t key = 1; key < input::kKeyCount; ++key) {
    if (input::KeyDown(static_cast<input::Key>(key))) {
      return true;
    }
  }
  for (uint32_t button = 0; button < input::kMouseButtonCount; ++button) {
    if (input::MouseButtonDown(static_cast<input::MouseButton>(button))) {
      return true;
    }
  }
  return false;
}

// The frame's navigation, as the PC settings screen reads it.
struct Nav {
  bool left = false, right = false, accept = false, back = false;
};

// A checkpoint chosen on the screen: its playthrough, the segment it was taken in, and its name.
struct Choice {
  std::string playthrough;
  std::string segment;
  std::string checkpoint;
};

class Screen {
 public:
  // The crashed segment's checkpoints, newest first.
  void Offer(const replaySegmentInfo_s& crashed) {
    crashed_ = crashed;
    fromCrash_ = true;
    playthrough_ = crashed.playthrough;
    cards_.clear();
    AddCards(crashed);
    Open(crashed.name);
  }

  // Every checkpoint of the playthrough's segments, newest first (the Checkpoints leaf).
  void OfferPlaythrough(const std::string& playthrough) {
    crashed_ = {};
    fromCrash_ = false;
    playthrough_ = playthrough;
    cards_.clear();
    const std::vector<replaySegmentInfo_s> segments = replayStoreSegments(playthrough);
    for (auto it = segments.rbegin(); it != segments.rend(); ++it) {
      AddCards(*it);
    }
    Open(playthrough);
  }

  bool IsOpen() const { return open_; }

  // A checkpoint chosen this frame (its name empty for none).
  Choice Frame() {
    if (releasing_) {
      if (PadButtons() == 0) {
        releasing_ = false;
        input::SetPadsHeld(false);
      }
      return {};
    }
    if (!open_) {
      return {};
    }
    LoadThumbnails();
    const Nav nav = ReadNav();
    const int count = static_cast<int>(cards_.size());
    if (nav.left) {
      focus_ = std::max(0, focus_ - 1);
    }
    if (nav.right) {
      focus_ = std::min(count - 1, focus_ + 1);
    }
    first_ = std::clamp(first_, std::max(0, focus_ - kCardsShown + 1), focus_);
    int chosen = nav.accept ? focus_ : -1;
    if (nav.back) {
      Close("played on without a checkpoint");
      return {};
    }
    chosen = Draw(chosen);
    if (chosen < 0) {
      return {};
    }
    const Card& card = cards_[static_cast<size_t>(chosen)];
    Close(std::format("going on from {} of {}", card.checkpoint.name, card.segment));
    return {playthrough_, card.segment, card.checkpoint.name};
  }

 private:
  struct Card {
    std::string segment;
    replayCheckpointInfo_s checkpoint;
    ImTextureID thumbnail;
  };

  void AddCards(const replaySegmentInfo_s& segment) {
    for (auto it = segment.checkpoints.rbegin(); it != segment.checkpoints.rend(); ++it) {
      cards_.push_back({segment.name, *it, ImTextureID_Invalid});
    }
  }

  void Open(std::string_view of) {
    open_ = !cards_.empty();
    focus_ = 0;
    first_ = 0;
    held_ = 0xFFFF;  // what is held as it opens counts only once let go
    thumbnailsLoaded_ = false;
    if (open_) {
      input::SetPadsHeld(true);
      platform::LogInfo("replay: the continuation screen offers {} checkpoints of {}", cards_.size(), of);
    }
  }

  // The pad's presses this frame, held directions repeating; and the keyboard's through ImGui, which repeats its own.
  Nav ReadNav() {
    Nav nav;
    const double now = ImGui::GetTime();
    if (AnyKeyOrButtonDown()) {
      quietUntil_ = now + kKeyboardQuiet;
    }
    const uint16_t buttons = PadButtons();
    const uint16_t pressed = buttons & ~held_;
    held_ = buttons;
    if (now >= quietUntil_) {
      const auto repeat = [&](uint16_t bits, size_t slot) {
        if ((pressed & bits) != 0) {
          repeatAt_[slot] = now + kRepeatDelay;
          return true;
        }
        if ((buttons & bits) != 0 && now >= repeatAt_[slot]) {
          repeatAt_[slot] = now + kRepeatInterval;
          return true;
        }
        return false;
      };
      nav.left = repeat(input::pad_button::kDpadLeft | input::pad_button::kLeftShoulder, 0);
      nav.right = repeat(input::pad_button::kDpadRight | input::pad_button::kRightShoulder, 1);
      nav.accept = (pressed & input::pad_button::kA) != 0;
      nav.back = (pressed & input::pad_button::kB) != 0;
    }
    nav.left = nav.left || ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_Q) || ImGui::IsKeyPressed(ImGuiKey_PageUp);
    nav.right = nav.right || ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_E) || ImGui::IsKeyPressed(ImGuiKey_PageDown);
    nav.accept = nav.accept || ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
    nav.back = nav.back || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    return nav;
  }

  void Close(std::string_view why) {
    open_ = false;
    releasing_ = true;
    platform::LogInfo("replay: the continuation screen closed, {}", why);
    for (Card& card : cards_) {
      if (card.thumbnail != ImTextureID_Invalid) {
        render::overlay::DestroyImage(card.thumbnail);
        card.thumbnail = ImTextureID_Invalid;
      }
    }
  }

  void LoadThumbnails() {
    if (thumbnailsLoaded_) {
      return;
    }
    thumbnailsLoaded_ = true;
    for (Card& card : cards_) {
      const std::filesystem::path folder = replayStoreSegmentFolder(playthrough_, card.segment);
      std::vector<uint8_t> file;
      std::vector<uint8_t> rgba;
      uint32_t width = 0;
      uint32_t height = 0;
      if (platform::ReadWholeFile(folder / card.checkpoint.name / "thumb.png", file) && ReadPng(file, width, height, rgba)) {
        card.thumbnail = render::overlay::CreateImage(width, height, rgba.data());
      }
    }
  }

  ImVec2 CardMin(int shown) const { return ImVec2(kCardsLeft + float(shown) * (kCardWidth + kCardGap), kCardsTop); }

  // The screen drawn; a card clicked is the checkpoint chosen (else `chosen` as it came, -1 for none).
  int Draw(int chosen) {
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImFont* font = settings::settingsScreenFont() != nullptr ? settings::settingsScreenFont() : ImGui::GetFont();
    Canvas canvas(*ImGui::GetBackgroundDrawList(), font, viewport->Pos, viewport->Size);
    canvas.Dim();
    canvas.Pins(kBoardMin, kBoardMax);
    canvas.Board(kBoardMin, kBoardMax);
    canvas.Header(kHeaderMin, kHeaderMax, "Continue the Playthrough");
    canvas.Tab(kTabMin, kTabMax, "Checkpoints", true, false);
    canvas.Monitor(kMonitorMin, kMonitorMax, kMonitorRounding);
    const ImVec2 pointer = canvas.Pointer();
    const bool moved = pointer.x != lastPointer_.x || pointer.y != lastPointer_.y;
    lastPointer_ = pointer;
    for (int shown = 0; shown < kCardsShown; ++shown) {
      const int index = first_ + shown;
      if (index >= static_cast<int>(cards_.size())) {
        break;
      }
      const Card& card = cards_[static_cast<size_t>(index)];
      const ImVec2 min = CardMin(shown);
      const ImVec2 max(min.x + kCardWidth, min.y + kCardHeight);
      if (canvas.Hovered(min, max)) {
        if (moved) {
          focus_ = index;
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
          focus_ = index;
          chosen = index;
        }
      }
      const bool focused = index == focus_;
      // The card a list cell; the focused one's caption a focused cell of its own, so the sun ring cursor stands at its
      // left at the size the game's lists have it.
      canvas.Cell(min, max, false, false);
      const ImVec2 thumbMin(min.x + kThumbInset, min.y + kThumbInset);
      const ImVec2 thumbMax(thumbMin.x + kThumbSize.x, thumbMin.y + kThumbSize.y);
      if (card.thumbnail != ImTextureID_Invalid) {
        canvas.Image(thumbMin, thumbMax, card.thumbnail, 0.0f, ImVec2((thumbMin.x + thumbMax.x) * 0.5f, (thumbMin.y + thumbMax.y) * 0.5f));
      } else {
        canvas.Lcd(thumbMin, thumbMax, "No picture", false);
      }
      // Its playthrough time in a value LCD, as a setting's value shows, and its name and frame in the caption cell.
      const ImVec2 lcdMin(thumbMin.x, thumbMax.y + 6.0f);
      const ImVec2 lcdMax(thumbMax.x, lcdMin.y + kLcdHeight);
      canvas.Lcd(lcdMin, lcdMax, Duration(card.checkpoint.playthroughSeconds), false);
      const ImVec2 captionMin(min.x + kCaptionInset, lcdMax.y + 4.0f);
      const ImVec2 captionMax(max.x - kCaptionInset, max.y - 6.0f);
      if (focused) {
        canvas.Cell(captionMin, captionMax, true, false);
      }
      const std::string caption = fromCrash_ ? std::format("{}, frame {}", card.checkpoint.name, card.checkpoint.frame) : std::format("{} {}, frame {}", card.segment, card.checkpoint.name, card.checkpoint.frame);
      canvas.TextIn(captionMin, captionMax, settings::kSmallSize, focused ? colours::kTextWhite : colours::kInk, caption, Align::kCentre, focused, 0.0f);
    }
    if (first_ > 0) {
      canvas.Text(ImVec2(kCardsLeft - 4.0f, kCardsTop + kCardHeight * 0.5f - 14.0f), settings::kHeaderSize, colours::kHeaderBlue, "<", Align::kRight);
    }
    if (first_ + kCardsShown < static_cast<int>(cards_.size())) {
      canvas.Text(ImVec2(kCardsLeft + kCardsShown * (kCardWidth + kCardGap), kCardsTop + kCardHeight * 0.5f - 14.0f), settings::kHeaderSize, colours::kHeaderBlue, ">", Align::kLeft);
    }
    canvas.Paper(kHelpMin, kHelpMax);
    const replayCheckpointInfo_s& focused = cards_[static_cast<size_t>(focus_)].checkpoint;
    const std::string help = fromCrash_ ? std::format("The last run ({}) crashed at frame {}, {} into the playthrough. Going on from {} puts its saves back, made {} into the playthrough, and starts the game again in its garden; what came after it is kept in the crashed recording, to replay the crash, and the saves as they are now beside the checkpoint. Not now plays on from the saves as they are.", crashed_.name, crashed_.crashFrame, Duration(crashed_.playthroughSecondsAtStart + crashed_.seconds), focused.name, Duration(focused.playthroughSeconds))
                                        : std::format("Going on from {} starts the game again in its garden, with the garden and your profile as they were {} into the playthrough. Your saves as they are now are kept beside the checkpoint. Not now goes back to the garden select ring.", focused.name, Duration(focused.playthroughSeconds));
    canvas.WrappedIn(ImVec2(kHelpMin.x + kHelpInset, kHelpMin.y + kHelpInset * 0.5f), ImVec2(kHelpMax.x - kHelpInset, kHelpMax.y - kHelpInset * 0.5f), settings::kSmallSize, colours::kInk, help, Align::kLeft);
    const std::array<std::pair<std::string_view, std::string_view>, 3> prompts = {{{"A", "Continue"}, {"LB RB", "Checkpoint"}, {"B", "Not Now"}}};
    float width = 0.0f;
    for (const auto& [buttons, label] : prompts) {
      width += canvas.PromptWidth(buttons, label);
    }
    float x = (Canvas::kScreen.x - (width - Canvas::kPromptGap)) * 0.5f;
    for (const auto& [buttons, label] : prompts) {
      x += canvas.Prompt(ImVec2(x, kPromptsTop), buttons, label);
    }
    return chosen;
  }

  replaySegmentInfo_s crashed_;
  bool fromCrash_ = false;
  std::string playthrough_;
  std::vector<Card> cards_;
  bool open_ = false;
  bool releasing_ = false;
  bool thumbnailsLoaded_ = false;
  int focus_ = 0;
  int first_ = 0;
  uint16_t held_ = 0;
  std::array<double, 2> repeatAt_{};
  double quietUntil_ = 0.0;
  ImVec2 lastPointer_{-1.0f, -1.0f};
};

Screen& TheScreen() {
  static Screen screen;
  return screen;
}

// Going on from a checkpoint: its saves put back, the program started again on them, this run ended.
void Continue(const Choice& choice) {
  const std::filesystem::path folder = replayStoreSegmentFolder(choice.playthrough, choice.segment) / choice.checkpoint;
  if (!detail::CheckpointRestore(folder, detail::RealSaveRoot())) {
    platform::LogError("replay: {} could not be put back; this run plays on", choice.checkpoint);
    return;
  }
  // The same command line, less an earlier continuation's, and a log of its own beside this run's when one was named.
  std::vector<std::string> arguments = {platform::RestartPath().string()};
  const std::vector<std::string>& given = detail::Options().arguments;
  for (size_t i = 1; i < given.size(); ++i) {
    if (given[i] == "--replay-continue") {
      ++i;
      continue;
    }
    arguments.push_back(given[i]);
    if (given[i] == "--log" && i + 1 < given.size()) {
      std::filesystem::path log = given[++i];
      log.replace_filename(log.stem().string() + "_continued" + log.extension().string());
      arguments.push_back(log.string());
    }
  }
  arguments.push_back("--replay-continue");
  arguments.push_back(std::format("{}/{}/{}", choice.playthrough, choice.segment, choice.checkpoint));
  detail::Abandon();
  if (!platform::StartProcess(arguments)) {
    platform::LogError("replay: the program could not be started again for {}; this run plays on unrecorded", choice.checkpoint);
    return;
  }
  platform::LogInfo("replay: the program starts again on {}'s saves", choice.checkpoint);
  platform::RequestQuit();
}

}  // namespace

void replayScreenFrame() {
  const Choice chosen = TheScreen().Frame();
  if (!chosen.checkpoint.empty()) {
    Continue(chosen);
  }
}

bool replayCheckpointsAvailable() {
  const std::string playthrough = replayStoreCurrentPlaythrough();
  if (playthrough.empty() || replayPlaying()) {
    return false;
  }
  for (const replaySegmentInfo_s& segment : replayStoreSegments(playthrough)) {
    if (!segment.checkpoints.empty()) {
      return true;
    }
  }
  return false;
}

bool replayCheckpointsOpen() {
  if (!replayCheckpointsAvailable() || TheScreen().IsOpen()) {
    return false;
  }
  TheScreen().OfferPlaythrough(replayStoreCurrentPlaythrough());
  return TheScreen().IsOpen();
}

bool replayCheckpointsScreenOpen() {
  return TheScreen().IsOpen();
}

namespace detail {

void ScreenOffer(const replaySegmentInfo_s& crashed) {
  TheScreen().Offer(crashed);
}

bool ScreenIsOpen() {
  return TheScreen().IsOpen();
}

}  // namespace detail

}  // namespace detip::native::replay
