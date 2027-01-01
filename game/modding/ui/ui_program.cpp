#include "game/modding/ui/ui_program.h"

#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "fabric/names.h"
#include "game/modding/modding_pictures.h"
#include "game/modding/ui/stage/stage_game.h"
#include "game/modding/ui/ui_library.h"
#include "game/modding/ui/ui_textures.h"
#include "game/settings/settings.h"
#include "install/png.h"
#include "platform/platform_files.h"
#include "platform/platform_log.h"
#include "platform/platform_sound_file.h"
#include "render/overlay/overlay.h"

namespace detip::native::modding::ui {

namespace {

namespace overlay = render::overlay;

constexpr std::string_view kThumbnails = "thumbnails";  // the folder of them, beside the settings

std::optional<fabric::ui::Image> Decode(const std::filesystem::path& file, std::string* why) {
  // What was made for a mod is a DDS as well, with no ending to its name.
  if (!file.has_extension() || fabric::Same(fabric::Utf8(file.extension()), ".dds")) {
    return TextureSmall(file, why);
  }
  std::string reason;
  std::optional<Picture> picture = ReadPicture(file, &reason);
  if (!picture) {
    if (why != nullptr) {
      *why = std::move(reason);
    }
    return std::nullopt;
  }
  return fabric::ui::Image{.width = picture->width, .height = picture->height, .rgba = std::move(picture->rgba)};
}

// Under a name of its own first, so a file that is there is whole.
bool WritePicture(const std::filesystem::path& file, const fabric::ui::Image& image) {
  const std::vector<uint8_t> png = install::EncodePng({.width = image.width, .height = image.height, .channels = 4, .pixels = image.rgba});
  std::filesystem::path partial = file;
  partial += ".part";
  std::ofstream out(partial, std::ios::binary);
  out.write(reinterpret_cast<const char*>(png.data()), static_cast<std::streamsize>(png.size()));
  out.close();
  if (std::error_code error; !out || (std::filesystem::rename(partial, file, error), error)) {
    platform::LogWarn("mods: {} can't be written", fabric::Utf8(file));
    return false;
  }
  return true;
}

class Sounds final : public fabric::ui::SoundPlayer {
 public:
  void Play(const std::filesystem::path& file) override { player_.Play(file); }
  void Stop() override { player_.Stop(); }
  void SetVolume(float volume) override { player_.SetVolume(volume); }
  std::filesystem::path Playing() override { return player_.Playing(); }
  float Position() override { return player_.Position(); }
  std::string why() override { return player_.Problem(); }

 private:
  platform::SoundFilePlayer player_;
};

}  // namespace

fabric::ui::Program MakeProgram() {
  fabric::ui::Program program;
  program.decode = Decode;
  program.make_texture = [](const fabric::ui::Image& image) { return overlay::CreateImage(image.width, image.height, image.rgba.data()); };
  program.drop_texture = overlay::DestroyImage;
  program.write_picture = WritePicture;
  if (const std::filesystem::path folder = settings::settingsFolder(); !folder.empty()) {
    program.thumbnails = folder / kThumbnails;
  }
  program.show_folder = [](const std::filesystem::path& folder) { platform::ShowFolder(folder); };
  program.make_stage = MakeStage;
  program.sounds = std::make_shared<Sounds>();
  program.library = std::make_shared<GameLibrary>();
  return program;
}

}  // namespace detip::native::modding::ui
