// settings game options, native only: the game's own options for the PC settings screen (settings_game_options.h).

#include "game/settings/settings_game_options.h"

#include <cstdint>

#include "game/audio/audio.h"
#include "game/player/player.h"
#include "game/ui/ui_system.h"
#include "game/ui/ui_xui/ui_xui_frontend/ui_xui_frontend_starmenu.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_audio_pending.h"
#include "game/ui/ui_xui/ui_xui_ingame/ui_xui_ingame_options/ui_xui_ingame_options_video_pending.h"
#include "game/ui/ui_xui/ui_xui_types.h"

namespace detip::native::settings {

namespace {

// The display's gamma (VideoOptions, scene 88): five TV types, the last Custom, and the brightness and contrast the
// game's sliders show from 80 to 120.
constexpr uint32_t kTvTypeCustom = 4;
constexpr double kGammaMin = 0.8;
constexpr double kGammaMax = 1.2;
constexpr double kGammaStep = 0.01;
constexpr double kGammaShown = 100.0;
constexpr double kGammaDefault = 1.0;

// The saved volumes' slots and their audio categories (AudioOptions, scene 89).
struct Volume {
  const char* label;
  const char* help;
  uint32_t slot;
  const char* category;
};
constexpr Volume kVolumes[] = {
    {"Sound Effects", "The game's own sound effects volume.", 0, "Sfx"},
    {"Music", "The game's own music volume.", 2, "Music"},
    {"Speech", "The game's own speech volume.", 1, "Speech"},
};
constexpr double kVolumeStep = 0.05;

// The pause ring's control options (StarMenu::_MeHandleFrontendAction).
constexpr uint32_t kItemLookUpDown = 150;
constexpr uint32_t kItemLookAcross = 151;
constexpr uint32_t kItemControlStyle = 152;

void MarkChanged() {
  *ui::uiGameGetOptionsChanged() = 1;
}

bool HasPlayer() {
  return player::playerInstGetCurrentPlayer() != nullptr;
}

// A control option set to 0 or 1 by running its item when it holds the other, as the ring's leaf toggles it.
void SetControlOption(uint32_t item, double value) {
  if (!HasPlayer() || ui::StarMenuControlOption(item) == static_cast<uint32_t>(value)) {
    return;
  }
  ui::uiXuiSystem_s* system = ui::uiSystemInstGetXuiSystem();
  ui::StarMenuToggleControlOption(system != nullptr ? system->scene.get() : nullptr, item);
}

GameOption ControlOption(const char* label, const char* help, uint32_t item, std::vector<std::string> choices, bool advancedOnly) {
  GameOption option;
  option.label = label;
  option.help = help;
  option.choices = std::move(choices);
  option.max = 1.0;
  option.get = [item] { return static_cast<double>(ui::StarMenuControlOption(item)); };
  option.set = [item](double value) { SetControlOption(item, value); };
  // The camera look matters only with the Advanced controls, as the game's own leaves are greyed out with Simple.
  option.available = [advancedOnly] { return HasPlayer() && (!advancedOnly || ui::StarMenuControlOption(kItemControlStyle) == 0); };
  return option;
}

}  // namespace

std::vector<GameOption> settingsGameVideoOptions() {
  std::vector<GameOption> options;
  GameOption tv;
  tv.label = "TV Type";
  tv.help = "The game's own picture setting: each TV type has its brightness. Changing the brightness makes it Custom.";
  tv.choices = {"CRT", "LCD", "Plasma", "DLP", "Custom"};
  tv.max = static_cast<double>(tv.choices.size() - 1);
  tv.get = [] { return static_cast<double>(*draw::drawGammaTvType()); };
  tv.set = [](double value) {
    const auto type = static_cast<uint32_t>(value);
    *draw::drawGammaTvType() = type;
    *draw::drawGammaBrightness() = draw::drawGammaTvBrightness()[type];
    draw::meUpdate();
    MarkChanged();
  };
  options.push_back(std::move(tv));

  GameOption brightness;
  brightness.label = "Brightness";
  brightness.help = "The game's own brightness, from 80 to 120.";
  brightness.min = kGammaMin;
  brightness.max = kGammaMax;
  brightness.step = kGammaStep;
  brightness.shown = kGammaShown;
  brightness.defaultValue = kGammaDefault;
  brightness.get = [] { return static_cast<double>(*draw::drawGammaBrightness()); };
  brightness.set = [](double value) {
    *draw::drawGammaBrightness() = static_cast<float>(value);
    *draw::drawGammaTvType() = kTvTypeCustom;
    draw::meUpdate();
    MarkChanged();
  };
  options.push_back(std::move(brightness));

  GameOption contrast = options.back();
  contrast.label = "Contrast";
  contrast.help = "The game's own contrast, from 80 to 120.";
  contrast.get = [] { return static_cast<double>(*draw::drawGammaContrast()); };
  contrast.set = [](double value) {
    *draw::drawGammaContrast() = static_cast<float>(value);
    draw::meUpdate();
    MarkChanged();
  };
  options.push_back(std::move(contrast));
  return options;
}

std::vector<GameOption> settingsGameAudioOptions() {
  std::vector<GameOption> options;
  for (const Volume& volume : kVolumes) {
    GameOption option;
    option.label = volume.label;
    option.help = volume.help;
    option.max = 1.0;
    option.step = kVolumeStep;
    option.percent = true;
    option.defaultValue = 1.0;
    option.get = [slot = volume.slot] { return static_cast<double>(desc::descAudioVolumesGet()[slot]); };
    option.set = [volume](double value) {
      desc::descAudioVolumesGet()[volume.slot] = static_cast<float>(value);
      audio::audioCategorySetVolume(volume.category, static_cast<float>(value), 0.0f);
      MarkChanged();
    };
    options.push_back(std::move(option));
  }
  return options;
}

std::vector<GameOption> settingsGameControlOptions() {
  std::vector<GameOption> options;
  options.push_back(ControlOption("Control Style", "The game's own controls: Advanced turns the camera with the right stick or the mouse; Simple moves it with the cursor.", kItemControlStyle, {"Advanced", "Simple"}, false));
  options.push_back(ControlOption("Camera Look Across", "The game's own camera turning across, with Advanced controls.", kItemLookAcross, {"Normal", "Reversed"}, true));
  options.push_back(ControlOption("Camera Look Up and Down", "The game's own camera tilting up and down, with Advanced controls.", kItemLookUpDown, {"Normal", "Reversed"}, true));
  return options;
}

}  // namespace detip::native::settings
