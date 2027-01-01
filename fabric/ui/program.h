#pragma once

// What the mods' windows need of the program they are in (docs/native_fabric_ui.md): pictures decoded and shown, a folder
// opened, and the game's own files to look at. The windows know nothing else of the game or the renderer. What isn't said
// to be called on another thread is called on the one that draws ImGui.

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <imgui.h>

#include "fabric/ui/document.h"

namespace detip::native::fabric::ui {

// A picture's texels: RGBA8, row after row, the top one first.
struct Image {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> rgba;
};

// A picture ImGui can draw, with its size in texels.
struct Shown {
  ImTextureID texture = ImTextureID_Invalid;
  ImVec2 size;
};

// One of the game's own files, as the content browser's Game files has it. Read only.
struct LibraryItem {
  std::string path;  // where it is listed: "texture/pinata/ui/icon/ui_icon_actor_animal_133"
  std::string name;  // the game's own name for it, which fields of its files and of mods' assets may hold
  std::string kind;  // "texture"
  std::filesystem::path file;
  bool made = false;  // for a mod as the game started, rather than installed
};

// One of the things the game is made of, whatever files it takes: an animal, a fruit, a shopkeeper.
struct Thing {
  std::string path;  // where it is listed: "Animals/Whirlm"
  std::string name;  // as the player reads it
  std::string key;   // as mods name it: "tip:Animal_whirlm"
  std::string icon;  // the name of the library item that is its picture, empty for none
  // The library items it is made of, each with what it is to it ("Stats"), in the order they're shown. A name that ends
  // in * stands for every item whose name begins so.
  struct Part {
    std::string label;
    std::string item;
  };
  std::vector<Part> parts;
  std::string asset;  // the mod's asset it was made of as the game started, by its path; empty for one of the game's own
};

// A way a thing looks: its usual one, one the game has for it besides, or one a mod gives it.
struct ThingLook {
  std::string name;   // "Variant 1", "Sand coat"
  std::string help;   // when one looks so
  std::string item;   // the library item that says how one comes to, empty for none
  std::string asset;  // the mod's asset that says how, by its path; empty for the game's own
  int colour = -1;    // its colour's place among its model's (StageModel::colours), -1 for the usual one
  bool wild = false;  // drained toward grey, as one that isn't a resident of the garden is
  std::vector<std::pair<std::string, std::string>> textures;  // the library items put in its model's slots, by the slot

  friend bool operator==(const ThingLook&, const ThingLook&) = default;
};

// Something a thing can wear, as the model made for its body.
struct Wearable {
  std::string name;   // "Top hat"
  std::string place;  // where it is worn: "Head"
  std::string thing;  // what it is, by its path
  std::string model;
};

// What there is to see of a thing.
struct ThingBody {
  std::vector<std::string> models;  // the library items, the usual one first; more for what comes in several pieces, none for what has no body
  float scale = 1.0f;               // how large the game draws them
  std::vector<std::string> clips;   // the animations it has
  std::vector<ThingLook> looks;     // the usual one first
  std::vector<Wearable> wearables;  // by where they are worn
};

// What a mod's asset is seen as in a live view of it.
struct AssetBody {
  bool seen = false;  // whether there is anything to see of its kind
  std::string thing;  // the thing whose body it has, by its path; empty for none
  std::string model;  // the library item it is when that is no thing's, empty for none
  std::string look;   // the asset of the look it has on (ThingLook::asset), empty for the usual one
  std::string note;   // what the view can't show of it, a sentence

  friend bool operator==(const AssetBody&, const AssetBody&) = default;
};

struct StagePiece;  // stage.h

// A picture's file as it's kept: its format and the smaller copies it has.
struct TextureShape {
  std::string format;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t levels = 1;
  uint32_t faces = 1;  // 6 for a cube, or how many pictures an array has
};

// The game's own files and what they make. Reading is done on threads of the windows' own, several at once.
class Library {
 public:
  virtual ~Library() = default;
  virtual std::vector<LibraryItem> Items() = 0;
  // It may take a while on a disk that is busy: it gives up, with whatever it has, once `stopping` is set.
  virtual std::vector<Thing> Things(const std::atomic<bool>& stopping) = 0;
  // A file's text, or none with why.
  virtual std::optional<std::string> Text(const std::filesystem::path& file, std::string* why) = 0;
  virtual std::optional<TextureShape> ShapeOf(const std::filesystem::path& file, std::string* why) = 0;
  virtual std::optional<Image> TextureLevel(const std::filesystem::path& file, uint32_t level, uint32_t face, std::string* why) = 0;
  // The rest only looks up what Items (Languages, ClipsOf, ModelOf) and Things (ThingOf, ThingMadeOf, BodyOf) have read, so the thread that
  // draws asks it once they are done.
  // The same item in the game's other languages, each by the language's name; empty for one that has none.
  virtual std::vector<std::pair<std::string, std::filesystem::path>> Languages(const LibraryItem& item) const = 0;
  // The animations that play on a model, by name and in order, and the model one plays on; empty for none.
  virtual std::vector<std::string> ClipsOf(std::string_view model) const = 0;
  virtual std::string ModelOf(std::string_view clip) const = 0;
  // The thing a number in a file stands for, by its path, when the field's name says it is one ("ownTag": 135); empty
  // for a number that is only a number.
  virtual std::string ThingOf(std::string_view field, int64_t number) const = 0;
  // The items made of a mod's asset as the game started, by the asset's path: a model of the author's own as the game has it.
  virtual std::vector<std::string> MadeOf(std::string_view asset) const = 0;
  // The thing made of one, by its path; empty for none.
  virtual std::string ThingMadeOf(std::string_view asset) const = 0;
  // What a thing looks like. Empty for a path that is no thing's.
  virtual ThingBody BodyOf(std::string_view thing) const = 0;
  // What an asset of the class `type` is seen as, or for a class of a mod's one of it, `type` then being the nearest of the
  // game's above it. `values` are its fields, a class's with all it inherits.
  virtual AssetBody BodyOfAsset(std::string_view path, std::string_view type, const Json& values) const = 0;
  // What a component of one of the game's types is on a stage, its name, its place and what it hangs on left out. `values`
  // has every property of its.
  virtual StagePiece PieceOf(std::string_view component, const Json& values) const = 0;
  // Whether a patch's key of a kind (content.h, PatchTargetDecl) stands for a thing in a look, by the look's asset.
  virtual bool IsPatched(std::string_view target, std::string_view key, std::string_view thing, std::string_view look) const = 0;
  // A number that is another once an item's file is another. Any thread.
  virtual uint64_t StampOf(const LibraryItem& item) const = 0;
};

class Stage;  // stage.h

// Plays sound files one at a time, apart from the game's own sounds.
class SoundPlayer {
 public:
  virtual ~SoundPlayer() = default;
  // Starts a file in place of what plays. It is read on another thread, so it may take a moment to be heard.
  virtual void Play(const std::filesystem::path& file) = 0;
  virtual void Stop() = 0;
  virtual void SetVolume(float volume) = 0;
  // The file that plays, empty for none, and how far it has come, 0 to 1.
  virtual std::filesystem::path Playing() = 0;
  virtual float Position() = 0;
  // Why the last one asked for could not be played, empty when it could.
  virtual std::string why() = 0;
};

struct Program {
  // A picture's file decoded, a mod's or the game's, or none with why. Any thread.
  std::function<std::optional<Image>(const std::filesystem::path& file, std::string* why)> decode;
  std::function<ImTextureID(const Image& image)> make_texture;
  std::function<void(ImTextureID texture)> drop_texture;
  // Writes a picture as a PNG file, whole or not at all. Any thread.
  std::function<bool(const std::filesystem::path& file, const Image& image)> write_picture;
  // The folder the pictures taken of the game's models are kept in, for none to be taken when it is empty.
  std::filesystem::path thumbnails;
  // Shows a folder in the system's file manager.
  std::function<void(const std::filesystem::path& folder)> show_folder;
  // The rest is unset for none.
  std::function<std::unique_ptr<Stage>()> make_stage;
  std::shared_ptr<SoundPlayer> sounds;
  std::shared_ptr<Library> library;
};

}  // namespace detip::native::fabric::ui
