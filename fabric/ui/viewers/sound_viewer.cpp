// A bank of the game's sounds: every recording in it, each with a button that plays it.

#include <algorithm>
#include <format>
#include <string>
#include <vector>

#include "fabric/names.h"
#include "fabric/ui/document.h"
#include "fabric/ui/look.h"
#include "fabric/ui/viewers/viewer.h"
#include "fabric/ui/widgets.h"

namespace detip::native::fabric::ui {
namespace {

struct Recording {
  std::string name;  // "ant/rest3_2"
  std::filesystem::path file;
  float seconds = 0.0f;
  uint32_t rate = 0;
  uint32_t channels = 0;
  bool missing = false;
};

struct ReadBank {
  std::vector<Recording> recordings;
  std::string why;
};

// The files a bank names are beside its folder: "wave/ant/rest3_2.wav" for "audio/banks/ant.json".
ReadBank Read(Library& library, const std::filesystem::path& file) {
  ReadBank bank;
  const std::optional<std::string> text = library.Text(file, &bank.why);
  if (!text) return bank;
  const Json json = Json::parse(*text, nullptr, false);
  if (!json.is_object() || !json.contains("entries") || !json["entries"].is_array()) {
    bank.why = "The file isn't a bank of sounds";
    return bank;
  }
  const std::filesystem::path root = file.parent_path().parent_path();
  for (const Json& entry : json["entries"]) {
    const std::filesystem::path wave = PathOf(entry.value("file", std::string()));
    const uint32_t rate = entry.value("rate", 0u);
    bank.recordings.push_back({.name = Utf8(wave.parent_path().filename() / wave.stem()), .file = root / wave, .seconds = rate > 0 ? static_cast<float>(entry.value("frames", 0u)) / static_cast<float>(rate) : 0.0f, .rate = rate, .channels = entry.value("channels", 0u), .missing = entry.value("missing", false)});
  }
  return bank;
}

class SoundViewer : public Viewer {
 public:
  ~SoundViewer() override {
    if (sounds_ && Mine(sounds_->Playing())) sounds_->Stop();
  }

  void Draw(ViewContext& context, const LibraryItem& item) override {
    if (!started_) {
      started_ = true;
      sounds_ = context.program.sounds;
      job_.Start([library = context.program.library, file = item.file] { return Read(*library, file); });
    }
    if (std::optional<ReadBank> read = job_.Take()) bank_ = *std::move(read);
    if (job_.Running()) return DimText("Reading it...");
    if (!bank_.why.empty()) return ColourText(look::kError, bank_.why);
    if (!sounds_) DimText("There is nothing to play them with.");
    DrawTools();
    DrawRecordings();
  }

 private:
  bool Mine(const std::filesystem::path& file) const {
    return !file.empty() && std::ranges::any_of(bank_.recordings, [&](const Recording& recording) { return recording.file == file; });
  }

  void DrawTools() {
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 16.0f);
    InputString("##find", find_, std::format("Search {} recordings", bank_.recordings.size()).c_str());
    if (!sounds_) return;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(ImGui::GetFontSize() * 8.0f);
    if (ImGui::SliderFloat("Volume", &volume_, 0.0f, 1.0f, "%.2f")) sounds_->SetVolume(volume_);
    ImGui::SameLine();
    if (ImGui::Button("Stop")) sounds_->Stop();
    if (const std::string why = sounds_->why(); !why.empty()) ColourText(look::kError, why);
  }

  void DrawRecordings() {
    if (!ImGui::BeginTable("##recordings", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersInnerV)) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed);
    ImGui::TableSetupColumn("Recording", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Length", ImGuiTableColumnFlags_WidthStretch, 2.0f);
    ImGui::TableSetupColumn("Kept as", ImGuiTableColumnFlags_WidthStretch, 1.0f);
    ImGui::TableHeadersRow();
    const std::filesystem::path playing = sounds_ ? sounds_->Playing() : std::filesystem::path();
    for (size_t i = 0; i < bank_.recordings.size(); ++i) {
      const Recording& recording = bank_.recordings[i];
      if (!Matches(recording.name, find_)) continue;
      ImGui::PushID(static_cast<int>(i));
      ImGui::TableNextRow();
      ImGui::TableNextColumn();
      const bool plays = playing == recording.file;
      ImGui::BeginDisabled(!sounds_ || recording.missing);
      if (ImGui::Button(plays ? "Stop" : "Play", ImVec2(ImGui::GetFontSize() * 3.5f, 0.0f))) plays ? sounds_->Stop() : Play(recording);
      ImGui::EndDisabled();
      ImGui::TableNextColumn();
      ImGui::TextUnformatted(recording.name.c_str());
      ImGui::TableNextColumn();
      const std::string length = recording.missing ? "Not in the game's files" : std::format("{:.2f} s", recording.seconds);
      ImGui::ProgressBar(plays ? sounds_->Position() : 0.0f, ImVec2(-1.0f, 0.0f), length.c_str());
      ImGui::TableNextColumn();
      ImGui::TextDisabled("%u Hz, %s", recording.rate, recording.channels == 1 ? "mono" : recording.channels == 2 ? "stereo" : std::format("{} channels", recording.channels).c_str());
      ImGui::PopID();
    }
    ImGui::EndTable();
  }

  void Play(const Recording& recording) {
    sounds_->SetVolume(volume_);
    sounds_->Play(recording.file);
  }

  bool started_ = false;
  ReadBank bank_;
  std::string find_;
  float volume_ = 0.7f;
  std::shared_ptr<SoundPlayer> sounds_;
  Job<ReadBank> job_;
};

}  // namespace

std::unique_ptr<Viewer> MakeSoundViewer() { return std::make_unique<SoundViewer>(); }

}  // namespace detip::native::fabric::ui
