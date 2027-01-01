#pragma once

// The installed game's files as the content browser lists them (docs/native_fabric_ui.md, Game files): every row of the
// content index, never by looking through folders on the disk. Its names become folders where many begin alike
// ("texture/pinata/ui/icon/actor_animal_133"). Everything is read, never written.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "assets/asset_content.h"
#include "fabric/ui/program.h"
#include "game/modding/ui/ui_bodies.h"
#include "game/modding/ui/ui_clips.h"
#include "game/modding/ui/ui_things.h"

namespace detip::native::modding::ui {

// A file of the content: from the disk, or from memory for what was made for a mod. Unlike the game's own reads it leaves
// the asset cache as it is. Empty with *why.
assets::ContentBytes ReadLibraryFile(const std::filesystem::path& file, std::string* why);

class GameLibrary final : public fabric::ui::Library {
 public:
  // The thread that runs the game, whose language the things are named in.
  GameLibrary();

  std::vector<fabric::ui::LibraryItem> Items() override;
  std::vector<fabric::ui::Thing> Things(const std::atomic<bool>& stopping) override;
  std::optional<std::string> Text(const std::filesystem::path& file, std::string* why) override;
  std::optional<fabric::ui::TextureShape> ShapeOf(const std::filesystem::path& file, std::string* why) override;
  std::optional<fabric::ui::Image> TextureLevel(const std::filesystem::path& file, uint32_t level, uint32_t face, std::string* why) override;
  std::vector<std::pair<std::string, std::filesystem::path>> Languages(const fabric::ui::LibraryItem& item) const override;
  std::vector<std::string> ClipsOf(std::string_view model) const override { return clips_.ClipsOf(model); }
  std::string ModelOf(std::string_view clip) const override { return clips_.ModelOf(clip); }
  std::string ThingOf(std::string_view field, int64_t number) const override;
  std::vector<std::string> MadeOf(std::string_view asset) const override;
  std::string ThingMadeOf(std::string_view asset) const override;
  fabric::ui::AssetBody BodyOfAsset(std::string_view path, std::string_view type, const fabric::ui::Json& values) const override;
  fabric::ui::StagePiece PieceOf(std::string_view component, const fabric::ui::Json& values) const override;
  bool IsPatched(std::string_view target, std::string_view key, std::string_view thing, std::string_view look) const override;
  fabric::ui::ThingBody BodyOf(std::string_view thing) const override { return bodies_.BodyOf(thing, clips_); }
  uint64_t StampOf(const fabric::ui::LibraryItem& item) const override;

 private:
  // The thing of a tag, by its path; empty for none.
  std::string ThingOfTag(int32_t tag) const;

  std::string language_;
  MadeNames made_names_;
  MadeThings made_things_;
  std::vector<std::pair<std::string, std::filesystem::path>> languages_;
  ClipIndex clips_;
  BodyIndex bodies_;
  std::unordered_map<int64_t, std::string> things_;  // each thing's path, by its tag
};

}  // namespace detip::native::modding::ui
