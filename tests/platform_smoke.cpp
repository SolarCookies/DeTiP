// The platform layer's smoke test (platform): opens a window, reads input, plays a generated tone through the
// mixer at a low volume and closes after a few seconds or on Escape. It needs a desktop and is not run by ctest.
//
//   platform_smoke [seconds]     (4 by default)
//
// Along the way it checks the parts that need no person: the window's native handle, the save layout's paths, a file
// written, read back whole and read again on the worker thread, an event, the bindings' text and the offline stubs.
// Its saves and log go to a folder of its own under the system's temporary folder, never to the real save folder.
// Exits 1 when a check failed.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <vector>

#include "platform/platform.h"

namespace platform = detip::native::platform;
namespace input = detip::native::platform::input;
namespace audio = detip::native::platform::audio;
namespace online = detip::native::platform::online;

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  if (ok) return;
  ++gFailures;
  platform::LogError("smoke: FAILED {}", what);
}

// A sine of `frequency` Hz lasting `seconds`, mono at `rate`.
audio::SoundRef MakeTone(float frequency, double seconds, uint32_t rate) {
  std::vector<float> samples(static_cast<size_t>(seconds * rate));
  for (size_t i = 0; i < samples.size(); ++i) samples[i] = std::sin(2.0f * std::numbers::pi_v<float> * frequency * static_cast<float>(i) / static_cast<float>(rate));
  return audio::Sound::FromSamples(std::move(samples), 1, rate);
}

void CheckFiles() {
  const std::filesystem::path saves = platform::SaveRoot();
  const std::filesystem::path content = platform::ContentFolder(online::kLocalXuid, platform::kContentTypeSaveGame, "pinpro");
  Check(content == saves / "B13EBABEBABEBABE" / "4D53085F" / "00000001" / "pinpro", "the save layout's content folder");
  Check(platform::ContentHeaderPath(online::kLocalXuid, platform::kContentTypeSaveGame, "pinpro") == saves / "B13EBABEBABEBABE" / "4D53085F" / "Headers" / "00000001" / "pinpro.header", "the save layout's header path");

  const std::filesystem::path file = content / "smoke.bin";
  std::vector<uint8_t> bytes(100'000);
  for (size_t i = 0; i < bytes.size(); ++i) bytes[i] = static_cast<uint8_t>(i * 7);
  Check(platform::WriteWholeFile(file, bytes), "writing a whole file");
  std::vector<uint8_t> back;
  Check(platform::ReadWholeFile(file, back) && back == bytes, "reading it back whole");
  auto read = platform::ReadAsync(file, 1000, 5000);
  read->Wait();
  Check(read->Ok() && read->Data().size() == 5000 && std::equal(read->Data().begin(), read->Data().end(), bytes.begin() + 1000), "reading part of it on the worker thread");
  const std::vector<std::string> items = platform::EnumerateContent(online::kLocalXuid, platform::kContentTypeSaveGame);
  Check(items.size() == 1 && items[0] == "pinpro", "listing the profile's save games");
  Check(!platform::File::Open(saves / "missing.bin", platform::FileMode::kRead), "a missing file not opening");
}

// A 16 bit stereo wav written by hand and read back through the mixer's loader, which hands it over as float.
void CheckWav() {
  constexpr uint32_t kFrames = 1000;
  constexpr uint32_t kRate = 22050;
  std::vector<uint8_t> wav;
  // Little endian numbers of `bytes` bytes, and four character tags.
  auto put = [&](uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) wav.push_back(static_cast<uint8_t>(value >> (i * 8)));
  };
  auto put32 = [&](uint32_t value) { put(value, 4); };
  auto put16 = [&](uint16_t value) { put(value, 2); };
  auto tag = [&](const char* text) { wav.insert(wav.end(), text, text + 4); };
  tag("RIFF");
  put32(36 + kFrames * 4);
  tag("WAVE");
  tag("fmt ");
  put32(16);
  put16(1);
  put16(2);
  put32(kRate);
  put32(kRate * 4);
  put16(4);
  put16(16);
  tag("data");
  put32(kFrames * 4);
  for (uint32_t i = 0; i < kFrames; ++i) {
    put16(16384);
    put16(static_cast<uint16_t>(-16384));
  }
  const std::filesystem::path path = platform::SaveRoot() / "smoke.wav";
  Check(platform::WriteWholeFile(path, wav), "writing a wav");
  const audio::SoundRef sound = audio::Sound::FromWav(path);
  Check(sound && sound->Channels() == 2 && sound->SampleRate() == kRate && sound->FrameCount() == kFrames, "the wav's format read");
  Check(sound && std::abs(sound->Samples()[0] - 0.5f) < 0.001f && std::abs(sound->Samples()[1] + 0.5f) < 0.001f, "the wav's samples as float");
}

void CheckThreads() {
  platform::Event ready(platform::Event::Mode::kAuto);
  uint32_t slotSeen = 0;
  {
    platform::Thread worker("smoke worker", platform::ThreadPriority::kNormal, [&] {
      platform::SetCurrentThreadSlot(3);
      slotSeen = platform::CurrentThreadSlot();
      ready.Set();
    });
    Check(ready.WaitFor(5 * platform::kTicksPerSecond), "an event set on another thread");
  }
  Check(slotSeen == 3 && platform::CurrentThreadSlot() == platform::kNoSlot, "thread slots kept per thread, none for a thread never given one");
  Check(!ready.IsSet(), "an auto reset event taken by its wait");
}

void CheckBindings() {
  const input::Bindings& bindings = input::CurrentBindings();
  Check(bindings.Text(input::PadControl::kRightTrigger) == "NumpadMinus", "the right trigger on NumpadMinus");
  Check(bindings.Text(input::PadControl::kLeftStickUp) == "W,Shift+W", "walking up on W and Shift+W");
  Check(bindings.Text(input::PadControl::kBack) == "Mouse4,Tab", "back on Mouse4 and Tab");
  input::Bindings custom;
  Check(custom.Set(input::PadControl::kA, "Ctrl+Space, LMB") && custom.Text(input::PadControl::kA) == "Ctrl+Space,LMB", "binding text read and written");
  Check(!custom.Set(input::PadControl::kB, "NoSuchKey"), "an unknown key name refused");
}

void CheckOnline() {
  Check(!online::IsOnline() && online::GetSignInState(0) == online::SignInState::kSignedInLocally, "signed in locally, offline");
  Check(online::GetXuid(0) == online::kLocalXuid && online::GetXuid(1) == 0, "only the first slot has a profile");
  Check(online::FindSessions(0, nullptr, 0) == 0, "no sessions");
}

// Whether a pad changed enough to log: a button or trigger, or a stick by more than its noise at rest.
bool Moved(const input::PadState& now, const input::PadState& before) {
  constexpr int kStickStep = 4096;
  auto far = [](int16_t a, int16_t b) { return std::abs(static_cast<int>(a) - static_cast<int>(b)) > kStickStep; };
  return now.buttons != before.buttons || now.leftTrigger != before.leftTrigger || now.rightTrigger != before.rightTrigger || far(now.thumbLX, before.thumbLX) || far(now.thumbLY, before.thumbLY) || far(now.thumbRX, before.thumbRX) || far(now.thumbRY, before.thumbRY);
}

}  // namespace

int main(int argc, char** argv) {
  const double seconds = argc > 1 ? std::atof(argv[1]) : 4.0;
  const std::filesystem::path scratch = std::filesystem::temp_directory_path() / "detip_platform_smoke";
  std::error_code error;
  std::filesystem::remove_all(scratch, error);

  platform::PlatformOptions options;
  options.files.saveRoot = scratch / "saves";
  options.logFile = scratch / "platform_smoke.log";
  if (!platform::Init(options)) return 1;

  CheckFiles();
  CheckWav();
  CheckThreads();
  CheckBindings();
  CheckOnline();

  platform::Window window;
  Check(window.Create({.title = "DeTiP platform smoke test (Escape closes)", .width = 960, .height = 540}), "making the window");
  const platform::WindowHandle handle = window.NativeHandle();
  Check(handle.type != platform::WindowHandle::Type::kNone && handle.window != nullptr, "the window's native handle");
  platform::LogInfo("smoke: window handle type {}, {} Hz display", static_cast<int>(handle.type), window.DisplayRefreshRate());

  // A 440 Hz tone, looped over a whole number of its cycles (220 in half a second), so the loop never clicks. Quiet.
  constexpr uint8_t kToneCategory = 1;
  audio::SetCategoryVolume(kToneCategory, 0.5f);
  const audio::SoundRef tone = MakeTone(440.0f, 0.5, 48000);
  const audio::VoiceId voice = audio::Play(tone, {.volume = 0.1f, .loop = true, .loopStart = 0, .loopEnd = tone->FrameCount(), .category = kToneCategory});
  Check(!audio::IsOpen() || static_cast<bool>(voice), "the tone playing");

  platform::FrameTimer timer;
  double elapsed = 0.0;
  input::PadState logged[input::kPadCount] = {};
  while (platform::PumpEvents()) {
    elapsed += timer.Tick();
    if (elapsed >= seconds || input::KeyPressed(input::Key::kEscape)) platform::RequestQuit();

    // The tone sweeps from left to right and rises a fifth over the run.
    const float progress = static_cast<float>(std::min(elapsed / seconds, 1.0));
    audio::SetPan(voice, progress * 2.0f - 1.0f);
    audio::SetPitch(voice, 1.0f + progress * 0.5f);
    audio::Update();

    for (uint32_t user = 0; user < input::kPadCount; ++user) {
      input::PadState pad;
      if (!input::GetPadState(user, pad) || !Moved(pad, logged[user])) continue;
      logged[user] = pad;
      platform::LogInfo("smoke: pad {} buttons {:04X} triggers {} {} left ({}, {}) right ({}, {})", user, pad.buttons, pad.leftTrigger, pad.rightTrigger, pad.thumbLX, pad.thumbLY, pad.thumbRX, pad.thumbRY);
    }
    const input::MouseState& mouse = input::Mouse();
    if (input::MouseButtonPressed(input::MouseButton::kLeft)) platform::LogInfo("smoke: left click at ({}, {})", mouse.x, mouse.y);
    uint32_t width = 0;
    uint32_t height = 0;
    if (window.TakeResize(width, height)) platform::LogInfo("smoke: resized to {}x{} pixels", width, height);
    platform::SleepPrecise(platform::kTicksPerSecond / 120);
  }
  platform::LogInfo("smoke: ran {:.2f} s over {} frames", elapsed, timer.FrameCount());

  Check(!audio::IsOpen() || (audio::IsPlaying(voice) && audio::PlaybackFrame(voice) != 0), "the mixer moving the looped tone along");
  audio::Stop(voice);
  audio::Update();
  window.Destroy();
  platform::LogInfo("smoke: {} failed", gFailures);
  platform::Shutdown();
  std::filesystem::remove_all(scratch / "saves", error);
  std::printf("platform_smoke: %d failed\n", gFailures);
  return gFailures ? 1 : 0;
}
