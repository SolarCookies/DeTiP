// fabric_ui_check: the mods' windows (fabric/ui, docs/native_fabric_ui.md), drawn by Dear ImGui without a screen and
// used with a mouse and a keyboard of the test's own.
//
//   fabric_ui_check                       mods made here: every kind of asset, edits, undo, dragging, files moved
//   fabric_ui_check --old-mods <folder>   every asset of a copy of real mods opened and saved as it is, which must change
//                                         nothing (exit 77, skipped, when there is no such folder)
//
// Its own files go into fabric_ui_check_work beside where it runs.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <imgui.h>
#include <imgui_internal.h>

#include "fabric/content/content.h"
#include "fabric/content/game_assets.h"
#include "fabric/fabric.h"
#include "fabric/names.h"
#include "fabric/report.h"
#include "fabric/ui/asset_editor.h"
#include "fabric/ui/library.h"
#include "fabric/ui/mods_ui.h"
#include "fabric/ui/shapes.h"
#include "fabric/ui/stage.h"
#include "game/modding/names/names.h"
#include "game/modding/packets/packets.h"
#include "game/modding/variants/variant_assets.h"
#include "game/modding/worlds/level_kinds.h"

using namespace detip::native;
using fabric::ui::AssetEditor;
using fabric::ui::Json;
using fabric::ui::ModsUi;

namespace {

constexpr int kSkipped = 77;
constexpr ImVec2 kDisplay{1920.0f, 1080.0f};
constexpr float kTextSize = 15.0f;

int failures = 0;

void Check(bool passed, std::string_view what) {
  if (passed) return;
  ++failures;
  std::printf("FAILED: %.*s\n", static_cast<int>(what.size()), what.data());
}

std::filesystem::path WorkFolder() { return std::filesystem::current_path() / "fabric_ui_check_work"; }

std::string FileText(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  return std::string(std::istreambuf_iterator<char>(in), {});
}

Json FileJson(const std::filesystem::path& file) { return Json::parse(FileText(file), nullptr, false); }

using Files = std::map<std::string, std::string>;

std::filesystem::path MakeMods(const Files& files) {
  const std::filesystem::path root = WorkFolder() / "made";
  std::filesystem::remove_all(root);
  for (const auto& [path, text] : files) {
    std::filesystem::create_directories((root / path).parent_path());
    std::ofstream(root / path, std::ios::binary) << text;
  }
  return root;
}

// ImGui with nothing behind it: its textures are answered and its lists dropped.
class Screen {
 public:
  Screen() {
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = kDisplay;
    io.DeltaTime = 1.0f / 60.0f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    // A press on a tile drags the tile, whatever the window would do with it.
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    font_ = io.Fonts->AddFontDefaultVector();
    ImGui::GetPlatformIO().Platform_GetClipboardTextFn = [](ImGuiContext*) { return ""; };
    ImGui::GetPlatformIO().Platform_SetClipboardTextFn = [](ImGuiContext*, const char*) {};
  }
  ~Screen() {
    for (ImTextureData* texture : ImGui::GetPlatformIO().Textures) texture->SetStatus(ImTextureStatus_Destroyed);
    ImGui::DestroyContext();
  }

  void Frame(ModsUi& ui) {
    ImGui::NewFrame();
    ui.Draw(font_, kTextSize);
    ImGui::Render();
    for (ImTextureData* texture : *ImGui::GetDrawData()->Textures) {
      if (texture->Status == ImTextureStatus_WantDestroy) {
        texture->SetStatus(ImTextureStatus_Destroyed);
      } else if (texture->Status != ImTextureStatus_OK) {
        texture->SetTexID(1);
        texture->SetStatus(ImTextureStatus_OK);
      }
    }
  }
  void Frames(ModsUi& ui, int count) {
    for (int i = 0; i < count; ++i) Frame(ui);
  }

  void Key(ModsUi& ui, ImGuiKey key, bool ctrl = false) {
    ImGuiIO& io = ImGui::GetIO();
    if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl, true);
    io.AddKeyEvent(key, true);
    Frames(ui, 2);
    io.AddKeyEvent(key, false);
    if (ctrl) io.AddKeyEvent(ImGuiMod_Ctrl, false);
    Frames(ui, 2);
  }
  void Type(ModsUi& ui, const char* text) {
    ImGui::GetIO().AddInputCharactersUTF8(text);
    Frames(ui, 3);
  }
  void Mouse(ModsUi& ui, const ImVec2& at) {
    ImGui::GetIO().AddMousePosEvent(at.x, at.y);
    Frame(ui);
  }
  void Button(ModsUi& ui, bool down) {
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, down);
    Frame(ui);
  }

 private:
  ImFont* font_ = nullptr;
};

int textures_alive = 0;

// A library of a few files that name each other, and thousands that are only listed.
class TestLibrary : public fabric::ui::Library {
 public:
  explicit TestLibrary(std::filesystem::path folder) : folder_(std::move(folder)) {}
  std::vector<fabric::ui::LibraryItem> Items() override {
    std::vector<fabric::ui::LibraryItem> items = {{"stats/worm", "aid_stats_worm", "stats", folder_ / "worm.json"}, {"texts/worm", "aid_text_worm", "loctext", folder_ / "english.csv"}, {"pictures/worm", "aid_texture_worm", "texture", folder_ / "worm.dds"}, {"models/worm", "aid_model_worm", "model", folder_ / "worm.glb"}, {"anims/worm", "aid_anim_worm_run", "anim", folder_ / "run.glb"}, {"effects/worm", "aid_fxemitter_worm", "fxemitter", folder_ / "worm_fx.json"}, {"sounds/worm", "aid_xwavebank_worm", "xwavebank", folder_ / "banks" / "worm.json"}};
    for (int i = 0; i < 20000; ++i) items.push_back({"many/" + std::to_string(i % 7) + "/" + std::to_string(i), "aid_many_" + std::to_string(i), "many", {}});
    return items;
  }
  std::vector<fabric::ui::Thing> Things(const std::atomic<bool>&) override { return {{.path = "Animals/Worm", .name = "Worm", .key = "tip:Animal_worm", .icon = "aid_texture_worm", .parts = {{"Stats", "aid_stats_worm"}, {"Model", "aid_model_gone"}}}}; }
  std::optional<std::string> Text(const std::filesystem::path& file, std::string* why) override {
    if (std::filesystem::exists(file)) return FileText(file);
    if (why) *why = "It isn't there";
    return std::nullopt;
  }
  std::optional<fabric::ui::TextureShape> ShapeOf(const std::filesystem::path&, std::string*) override { return fabric::ui::TextureShape{.format = "BC3", .width = 8, .height = 8, .levels = 3, .faces = 6}; }
  std::optional<fabric::ui::Image> TextureLevel(const std::filesystem::path&, uint32_t level, uint32_t, std::string*) override { return fabric::ui::Image{.width = 8u >> level, .height = 8u >> level, .rgba = std::vector<uint8_t>((8u >> level) * (8u >> level) * 4, 200)}; }
  std::vector<std::string> ClipsOf(std::string_view model) const override { return model == "aid_model_worm" ? std::vector<std::string>{"aid_anim_worm_run", "aid_anim_worm_sleep"} : std::vector<std::string>(); }
  std::string ModelOf(std::string_view clip) const override { return clip.starts_with("aid_anim_worm") ? "aid_model_worm" : ""; }
  std::vector<std::pair<std::string, std::filesystem::path>> Languages(const fabric::ui::LibraryItem& item) const override {
    if (item.kind != "loctext") return {};
    return {{"English", folder_ / "english.csv"}, {"French", folder_ / "french.csv"}};
  }
  std::string ThingOf(std::string_view field, int64_t number) const override { return field == "ownTag" && number == 5 ? "Animals/Worm" : ""; }
  std::vector<std::string> MadeOf(std::string_view asset) const override { return asset == "Mine/Garden/RedSand" ? std::vector<std::string>{"aid_model_pinata_actor_animal_worm_default"} : std::vector<std::string>(); }
  std::string ThingMadeOf(std::string_view) const override { return ""; }
  fabric::ui::ThingBody BodyOf(std::string_view thing) const override {
    if (thing != "Animals/Worm") return {};
    return {.models = {"aid_model_worm"},
            .scale = 2.0f,
            .clips = {"aid_anim_worm_run", "aid_anim_worm_stand"},
            .looks = {{.name = "Usual"}, {.name = "Red", .asset = "Mine/Looks/Red", .colour = 1}},
            .wearables = {{.name = "Top hat", .place = "Head", .thing = "Accessories/Hat", .model = "aid_model_worm_hat"}}};
  }
  fabric::ui::AssetBody BodyOfAsset(std::string_view, std::string_view type, const fabric::ui::Json& values) const override {
    if (type == "AvatarPatch") return {.seen = true, .thing = "Animals/Worm"};
    return {.seen = type == "TiP/Avatar", .model = fabric::ui::TextMember(values, "model")};
  }
  fabric::ui::StagePiece PieceOf(std::string_view component, const fabric::ui::Json& values) const override { return {.kind = component == "TiP/Light" ? fabric::ui::StagePiece::Kind::kLight : fabric::ui::StagePiece::Kind::kEffect, .item = fabric::ui::TextMember(values, "colour")}; }
  bool IsPatched(std::string_view target, std::string_view key, std::string_view thing, std::string_view) const override { return target == "tag" && key == "Fruit_apple" && thing == "Animals/Worm"; }
  uint64_t StampOf(const fabric::ui::LibraryItem&) const override { return version; }

  std::atomic<uint64_t> version = 1;

 private:
  std::filesystem::path folder_;
};

// A stage that draws nothing: it takes a few frames to read what it shows, and remembers what it was asked.
struct StageSeen {
  std::string look_name;
  float scale = 1.0f;
  std::vector<fabric::ui::StagePiece> pieces;
  std::string model, effect, clip;
  int draws = 0;
  int copies = 0;
  float far = 0.0f;
  fabric::ui::StageLook look;
  ImVec2 size;
};

class TestStage : public fabric::ui::Stage {
 public:
  explicit TestStage(StageSeen& seen) : seen_(seen) {}
  void ShowModel(std::string_view name) override { seen_.model = name; }
  void ShowEffect(std::string_view name) override { seen_.effect = name; }
  State state() const override { return seen_.draws < 5 ? State::kReading : State::kReady; }
  const std::string& why() const override { return why_; }
  const fabric::ui::StageModel& model() const override {
    static const fabric::ui::StageModel model{.low = {-1.0f, 0.0f, -2.0f}, .high = {1.0f, 3.0f, 2.0f}, .joints = 2, .parts = {{.name = "body", .triangles = 10}}, .switches = {{.id = 31}}, .textures = {{.slot = "body", .item = "aid_texture_worm", .shown = {}}}, .colours = {"default", "sand"}, .shapes = {{.name = "smile"}}};
    static const fabric::ui::StageModel none;
    return state() == State::kReady && !seen_.model.empty() ? model : none;
  }
  void ShowPart(size_t, bool) override {}
  void SetSwitch(size_t, int) override {}
  void SetTexture(size_t, std::string_view) override {}
  void SetScale(float scale) override { seen_.scale = scale; }
  void Dress(const fabric::ui::ThingLook& look) override { seen_.look_name = look.name; }
  void ShowPieces() override { seen_.model.clear(); }
  void Wear(std::string_view accessory) override { worn_.push_back({.model = std::string(accessory), .colours = {"red", "blue"}, .colour = "red"}); }
  void TakeOff(std::string_view accessory) override { std::erase_if(worn_, [accessory](const fabric::ui::StageWorn& one) { return one.model == accessory; }); }
  void SetWornColour(std::string_view, std::string_view) override {}
  const std::vector<fabric::ui::StageWorn>& worn() const override { return worn_; }
  void SetPieces(std::vector<fabric::ui::StagePiece> pieces) override { seen_.pieces = std::move(pieces); }
  const std::vector<fabric::ui::StagePiece>& pieces() const override { return seen_.pieces; }
  std::vector<fabric::ui::StagePlace> Places() const override { return std::vector<fabric::ui::StagePlace>(seen_.pieces.size()); }
  void SetColour(std::string_view) override {}
  std::string_view colour() const override { return "default"; }
  void SetShape(size_t, float) override {}
  void Play(std::string_view clip) override { clip_.name = seen_.clip = clip; }
  const fabric::ui::StageClip& clip() const override { return clip_; }
  void SetPlaying(bool playing) override { clip_.playing = playing; }
  void SetSpeed(float speed) override { clip_.speed = speed; }
  void Seek(float position) override { clip_.position = position; }
  std::vector<fabric::ui::StageBone> Bones() const override { return {{.name = "root"}, {.name = "head", .parent = 0, .place = {0.0f, 1.0f, 0.0f}}}; }
  std::vector<fabric::ui::StageLocator> Locators() const override { return {{.name = "1", .place = {}, .axes = {}}}; }
  std::vector<fabric::ui::StageVolume> Volumes() const override { return {{.name = "ball", .radius = 1.0f}, {.name = "post", .to = {0.0f, 2.0f, 0.0f}, .radius = 0.5f}}; }
  uint32_t Particles() const override { return 3; }
  void Restart() override {}
  fabric::ui::StagePicture Draw(float, ImVec2 size, const fabric::ui::StageLook& look) override {
    ++seen_.draws;
    seen_.look = look;
    seen_.size = size;
    return {.texture = 1};
  }
  // The first picture lacks something, as one does whose pipelines are still being made, and in the second the model is far away.
  void Copy(std::function<void(std::optional<fabric::ui::Image>)> done) override {
    if (++seen_.copies == 1) return done(std::nullopt);
    constexpr uint32_t kSide = 16;
    const uint32_t around = seen_.copies == 2 ? 6 : 1;
    fabric::ui::Image image{.width = kSide, .height = kSide, .rgba = std::vector<uint8_t>(kSide * kSide * 4, 40)};
    for (uint32_t y = around; y < kSide - around; ++y) std::fill_n(image.rgba.begin() + (y * kSide + around) * 4, (kSide - around * 2) * 4, uint8_t{200});
    if (seen_.copies == 2) seen_.far = seen_.look.distance;
    done(std::move(image));
  }

 private:
  StageSeen& seen_;
  std::string why_;
  fabric::ui::StageClip clip_;
  std::vector<fabric::ui::StageWorn> worn_;
};

fabric::ui::Program TestProgram() {
  fabric::ui::Program program;
  program.decode = [](const std::filesystem::path&, std::string*) { return std::optional(fabric::ui::Image{.width = 600, .height = 300, .rgba = std::vector<uint8_t>(600 * 300 * 4, 128)}); };
  program.make_texture = [](const fabric::ui::Image&) { return static_cast<ImTextureID>(1000 + ++textures_alive); };
  program.drop_texture = [](ImTextureID) { --textures_alive; };
  return program;
}

// A type whose values are JSON, with the shapes they are edited by: one that has itself inside, and every other kind.
void DeclareShaped() {
  using namespace fabric::ui;
  using fabric::content::PropertyType;
  fabric::content::DeclareAssetType({.path = "Test/Shaped", .kind = "shaped", .label = "Shaped", .fields = {{.name = "plan", .type = {.type = PropertyType::kJson}}, {.name = "named", .type = {.type = PropertyType::kJson}}, {.name = "one", .type = {.type = PropertyType::kJson}}, {.name = "unset", .type = {.type = PropertyType::kJson}}}});
  const ShapeRef number = ValueShape({.type = PropertyType::kFloat});
  const ShapeRef text = TextShape([] { return AsChoices({"go", "stop"}); });
  const std::shared_ptr<Shape> condition = FormsShape();
  const ShapeRef all = ObjectShape({{.name = "all", .shape = ListShape(condition, "condition", Json::object()), .start = Json::array()}});
  const ShapeRef read = ObjectShape({{.name = "read", .shape = text, .start = ""}});
  condition->forms = {{"All", [](const Json& value) { return value.is_object() && value.contains("all"); }, all, Json::object()}, {"Read", [](const Json& value) { return value.is_object() && value.contains("read"); }, read, Json::object()}};
  const ShapeRef step = ObjectShape({{.name = "do", .shape = text, .start = ""}, {.name = "far", .shape = number, .start = 0, .when = {"go"}}, {.name = "if", .shape = condition}}, "do");
  SetShape("shaped", "plan", ListShape(step, "step", Json{{"do", "go"}}));
  SetShape("shaped", "named", MapShape({}, number, "number", 0));
  SetShape("shaped", "one", FormsShape({{"Text", [](const Json& value) { return value.is_string(); }, text, ""}}));
  SetShape("shaped", "unset", ObjectShape({{.name = "far", .shape = number, .start = 1}, {.name = "names", .shape = ListShape(text, "name", ""), .start = Json::array()}}));
}

void DeclareGame() {
  DeclareShaped();
  modding::packets::Declare();
  modding::names::Declare();
  modding::worlds::DeclareLevelKinds();
  modding::variants::VariantAssetsDeclare();
}

void Load(const std::filesystem::path& root) {
  fabric::Stop();
  fabric::ClearProblems();
  fabric::Start({.mods_dir = root, .game_version = {}});
}

std::vector<std::string> Said() {
  std::vector<std::string> lines;
  for (const fabric::Problem& problem : fabric::Problems()) lines.push_back(fabric::Describe(problem));
  std::sort(lines.begin(), lines.end());
  return lines;
}

AssetEditor* EditorOf(ModsUi& ui, std::string_view path) {
  for (const auto& window : ui.editors().windows()) {
    if (fabric::Same(window->key(), path)) return dynamic_cast<AssetEditor*>(window.get());
  }
  return nullptr;
}

// Opens every asset with every row of its form open, draws it a while, and saves it. The file must say what it said, in
// the same order.
void RoundTrip(Screen& screen, const std::filesystem::path& root) {
  ModsUi ui(TestProgram(), root);
  std::vector<std::string> paths;
  for (const auto& asset : ui.workspace().assets()) paths.push_back(asset->path);
  std::map<std::string, int> kinds;
  size_t bytes_same = 0;
  size_t unreadable = 0;
  for (const std::string& path : paths) {
    const auto asset = ui.workspace().Find(path);
    const std::string before = FileText(asset->file);
    Check(ui.Edit(path), path + " opens");
    screen.Frame(ui);
    AssetEditor* editor = EditorOf(ui, path);
    if (!editor || !editor->json()) {
      Check(editor && asset->json == nullptr, path + " has an editor");
      Check(FileText(asset->file) == before, path + " can't be read and is left alone");
      ++unreadable;
      ui.editors().Close(path);
      continue;
    }
    editor->OpenAll(true);
    screen.Frames(ui, 4);
    Check(!editor->Changed(), path + " isn't changed by being looked at");
    Check(editor->Save(), path + " saves");
    const std::string after = FileText(asset->file);
    // The text of both is compared, as two objects are equal whatever order their keys are in.
    Check(Json::parse(after, nullptr, false).dump() == Json::parse(before, nullptr, false).dump(), path + " says what it said once it's saved");
    bytes_same += before == after || before + "\n" == after;
    ++kinds[asset->label];
    ui.editors().Close(path);
  }
  std::printf("%zu assets opened: %zu can't be read and were left alone, the rest saved as they were, %zu of them to the byte:\n", paths.size(), unreadable, bytes_same);
  for (const auto& [kind, count] : kinds) std::printf("  %3d %s\n", count, kind.c_str());
}

const Files kMods = {
    {"Mine/mod.toml", "name = \"Mine\"\nversion = \"1.2.0\"\nauthor = \"Someone\"\ndependencies = [{ mod = \"Base\" }]\n"},
    {"Mine/content/Colour.json", R"({"asset": "enum", "values": [{"name": "Red"}, {"name": "Blue", "display": "Sea", "from_the_future": 3}], "later": [1, 2]})"},
    {"Mine/content/Spot.json", R"({"asset": "struct", "fields": [{"name": "x", "type": "float", "default": 1.5}, {"name": "colour", "type": "enum", "of": "Mine/Colour", "default": "Blue"}, {"name": "names", "type": "text", "container": "map", "key": "string"}, {"name": "more", "type": "json"}]})"},
    {"Mine/content/Spots.json", R"({"asset": "table", "row": "Mine/Spot", "rows": [["Home", {"x": 3, "names": [["a", "One"]], "more": {"deep": [1, {"b": null}]}}], ["Away", {"colour": "red", "gone": 1}]]})"},
    {"Mine/content/Rock.json", R"({"asset": "class", "parent": "TiP/Avatar", "properties": [{"name": "spots", "type": "struct", "of": "Mine/Spot", "container": "array"}, {"name": "picture", "type": "asset", "asset_class": "Texture", "default": "Mine/Logo"}, {"name": "broken", "type": "int", "default": "no"}], "components": [{"name": "Glow", "type": "TiP/Light", "transform": {"position": [0, 1, 0.123456789012]}, "properties": {"colour": "#FF8000", "nothing": 1}, "children": [{"name": "Far", "type": "Nobody/Has"}]}]})"},
    {"Mine/content/Pebble.json", R"({"asset": "class", "parent": "Mine/Rock", "defaults": {"picture": null, "thumbnail": "Mine/Logo"}})"},
    {"Mine/content/Logo.json", R"({"asset": "texture"})"},
    {"Mine/content/Logo.png", "not a real picture"},
    {"Mine/content/Town.json", R"({"asset": "mesh", "help": "Without its model"})"},
    {"Mine/content/Paint.json", R"({"asset": "material", "type": "TiP/Material", "values": {"two_sided": false}, "graph": {"nodes": [{"id": 1}], "links": []}, "preview": {"mesh": "cube"}})"},
    {"Mine/content/Place.json", R"({"asset": "map_edit", "world": "TiP/Garden", "edits": [{"name": "One", "class": "Mine/Rock", "values": {"spots": [{"x": 2}]}}, {"name": "Two", "kind": "Nobody/Knows", "values": {"a": 1}}]})"},
    {"Mine/content/Land.json", R"({"asset": "world", "template": "TiP/Garden", "objects": [], "owns": ["TiP/Marker/PinataSpawn"]})"},
    {"Mine/content/Fire.json", R"({"asset": "avatar_patch", "target": "tag", "keys": ["Fruit_apple"], "components": [{"name": "L", "type": "TiP/Light", "exposed": ["colour"]}]})"},
    {"Mine/content/Words.json", R"({"asset": "language", "language": "englishus", "texts": {"some#1": {"source": "Start", "text": "Go"}}})"},
    {"Mine/content/Garden/RedSand.json", R"({"asset": "packet", "base": "Sand", "name": "Red sand", "icon": "Mine/Logo", "look": {"colour": "#A03020"}, "from_a_later_version": {"kept": true}})"},
    {"Mine/content/Shaped.json", R"({"asset": "shaped", "plan": [{"do": "go", "far": 3, "mine": {"x": 1}}, {"do": "stop", "far": 1, "if": {"all": [{"read": "hour"}, 7]}}, "odd"], "named": {"a": 1, "b": "text"}, "one": "Mine/Logo"})"},
    {"Mine/content/Odd.json", R"({"asset": "somebody_elses", "values": {"a": [1, 2.5, "x", null, true], "b": {}}, "n": 12345678901234})"},
    {"Mine/content/Broken.json", R"({"asset": "class",)"},
    {"Mine/content/List.json", "[1, 2]"},
    {"Mine/localisation/french.json", R"({"language": "french", "texts": {"Mine/Colour:Blue": {"source": "Sea", "text": "Mer"}, "Mine/Spots:Home.names[a]": {"source": "Old", "text": "Un"}}})"},
    {"Base/content/Thing.json", R"({"asset": "class", "properties": [{"name": "of_mine", "type": "asset", "default": "Mine/Rock"}]})"},
};

// The keyboard alone: into the first text of an editor, typed, undone, done again and saved.
void EditWithKeys(Screen& screen, const std::filesystem::path& root) {
  ModsUi ui(TestProgram(), root);
  const std::string path = "Mine/Colour";
  ui.Edit(path);
  screen.Frames(ui, 3);
  AssetEditor* editor = EditorOf(ui, path);
  // Tab goes from one text field to the next. The help is the first of the form.
  screen.Key(ui, ImGuiKey_Tab);
  screen.Type(ui, "Two colours");
  screen.Key(ui, ImGuiKey_Enter);
  screen.Frames(ui, 2);
  const std::string typed = editor->json()->dump();
  Check(typed.find("Two colours") != std::string::npos, "what was typed is in the asset: " + typed);
  Check(editor->Changed(), "typing changes the asset");
  screen.Key(ui, ImGuiKey_Z, true);
  Check(!editor->Changed(), "Ctrl+Z takes it back");
  screen.Key(ui, ImGuiKey_Y, true);
  Check(editor->json()->dump() == typed, "Ctrl+Y does it again");
  screen.Key(ui, ImGuiKey_S, true);
  Check(!editor->Changed(), "Ctrl+S saves");
  const Json saved = FileJson(root / "Mine/content/Colour.json");
  Check(saved.dump() == typed, "the file has what was typed");
  Check(saved["later"] == Json::array({1, 2}) && saved["values"][1]["from_the_future"] == 3, "what this version doesn't know is kept");
  // Something else writes the file: the first Save says so, the second replaces it.
  std::ofstream(root / "Mine/content/Colour.json", std::ios::binary) << R"({"asset": "enum", "values": [{"name": "Other"}]})";
  Check(!editor->Save(), "a file changed by something else isn't replaced without a word");
  Check(editor->Save(), "saving once more replaces it");
}

// Where a window whose name has a part in it is, as it was last drawn.
ImRect RectOf(std::string_view part) {
  for (const ImGuiWindow* window : ImGui::GetCurrentContext()->Windows) {
    if (window->Active && std::string_view(window->Name).contains(part)) return window->InnerRect;
  }
  return {};
}

// A texture dragged with the mouse from the browser onto the packet's icon. The field is looked for with the pointer.
void DragOntoField(Screen& screen, const std::filesystem::path& root) {
  ModsUi ui(TestProgram(), root);
  std::string why;
  Check(ui.workspace().Create("Mine/Pictures/Other", Json{{"asset", "texture"}}, &why), "an asset is made: " + why);
  ui.ShowContent("Mine/Pictures");
  ui.Edit("Mine/Garden/RedSand");
  screen.Frames(ui, 3);
  ImGui::SetWindowPos("###edit mine/garden/redsand", ImVec2(1250.0f, 30.0f));
  screen.Frames(ui, 3);
  AssetEditor* editor = EditorOf(ui, "Mine/Garden/RedSand");
  const auto dragged = [] {
    const ImGuiPayload* payload = ImGui::GetDragDropPayload();
    return payload && payload->IsDataType(fabric::ui::kAssetPayload);
  };
  bool held = false;
  const ImRect tiles = RectOf("##tiles");
  for (float y = tiles.Min.y + 20.0f; y < tiles.Max.y && !held; y += 40.0f) {
    for (float x = tiles.Min.x + 20.0f; x < tiles.Max.x && !held; x += 60.0f) {
      screen.Mouse(ui, ImVec2(x, y));
      screen.Button(ui, true);
      screen.Mouse(ui, ImVec2(x + 9.0f, y + 9.0f));
      screen.Mouse(ui, ImVec2(x + 18.0f, y + 9.0f));
      held = dragged();
      if (!held) screen.Button(ui, false);
    }
  }
  Check(held, "a tile can be dragged");
  if (!held) return;
  bool over = false;
  for (float y = 40.0f; y < kDisplay.y && !over; y += 10.0f) {
    for (float x = 1260.0f; x < kDisplay.x && !over; x += 24.0f) {
      screen.Mouse(ui, ImVec2(x, y));
      over = ImGui::GetCurrentContext()->DragDropAcceptIdPrev != 0;
    }
  }
  Check(over, "a field takes it");
  screen.Button(ui, false);
  screen.Frames(ui, 3);
  const std::string icon = editor->json()->value("icon", "");
  Check(icon == "Mine/Pictures/Other", "the packet's icon is the texture dropped on it, not " + icon);
  Check(editor->Changed(), "and that isn't saved yet");
}

// Files moved, copied and deleted, and what names them.
void Manage(const std::filesystem::path& root) {
  fabric::ui::Workspace workspace(root);
  std::string why;
  const std::filesystem::path content = root / "Mine/content";
  Check(!workspace.AssetsOfClass("Mine", "Texture").empty(), "the mod's textures are offered");
  Check(!workspace.MayUse("Base", "Mine/Rock") && workspace.MayUse("Mine", "Base/Thing"), "a mod may use what it depends on and no more");
  Check(workspace.IsA("Mine/Pebble", "TiP/Avatar"), "a class is followed up through the mods' files");
  Check(workspace.NamedBy("Mine/Rock").size() == 3, "what names an asset is known");
  Check(workspace.Rename("Mine/Logo", "Mine/Pictures/Badge", &why), "a texture is moved: " + why);
  Check(std::filesystem::exists(content / "Pictures/Badge.png") && !std::filesystem::exists(content / "Logo.png"), "its picture goes with it");
  Check(FileJson(content / "Garden/RedSand.json")["icon"] == "Mine/Pictures/Badge", "what named it names it by its new path");
  Check(FileJson(content / "Pebble.json")["defaults"]["thumbnail"] == "Mine/Pictures/Badge", "in a class's values too");
  Check(workspace.Rename("Mine/Colour", "Mine/Hue", &why), "an enum is renamed: " + why);
  Check(FileJson(root / "Mine/localisation/french.json")["texts"].contains("Mine/Hue:Blue"), "its translations are keyed by its new path");
  Check(FileJson(content / "Spot.json")["fields"][1]["of"] == "Mine/Hue", "a field's type names it anew");
  Check(!workspace.Rename("Mine/Hue", "Mine/Spot", &why), "nothing is moved over another asset");
  Check(!workspace.Rename("Mine/Hue", "Mine/9", &why), "nor to a name that isn't valid");
  Check(!workspace.Rename("Mine/Hue", "Base/Hue", &why), "nor into another mod");
  std::string copy;
  Check(workspace.Duplicate("Mine/Pictures/Badge", &copy, &why) && copy == "Mine/Pictures/Badge2" && std::filesystem::exists(content / "Pictures/Badge2.png"), "a copy has the picture too: " + why);
  Check(workspace.Delete("Mine/Pictures", &why) && !workspace.Find("Mine/Pictures/Badge"), "a folder is deleted: " + why);
  size_t trashed = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator(root / fabric::ui::Workspace::kTrashFolder)) trashed += entry.is_regular_file();
  Check(trashed == 4, "and is in the trash");
  Check(workspace.CreateMod("Fresh", &why) && workspace.mods().Find("Fresh") && !workspace.CreateMod("fresh", &why), "a mod is made, once");
}

// Both tabs in every folder, and a picture shown.
void DrawTabs(Screen& screen, const std::filesystem::path& root) {
  ModsUi ui(TestProgram(), root);
  ui.workspace().mods().SetEnabled(0, false);
  screen.Frames(ui, 3);
  for (const char* folder : {"", "Mine", "Mine/Garden", "Nothing/There"}) {
    ui.ShowContent(folder);
    screen.Frames(ui, 3);
  }
  ui.Search("logo");
  // The pictures are read on a thread of their own.
  for (int i = 0; i < 200 && textures_alive == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    screen.Frame(ui);
  }
  Check(textures_alive > 0, "a texture's picture is made");
}

// What a viewer puts on its stage, and that a thing is looked at so that all of it is in the picture.
void LookAtStages(Screen& screen, const std::filesystem::path& root, fabric::ui::Program program) {
  StageSeen seen;
  program.make_stage = [&seen] { return std::make_unique<TestStage>(seen); };
  const auto show = [&](const char* name) {
    seen = {};
    ModsUi ui(program, root);
    for (int i = 0; i < 500 && !ui.View(name); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      screen.Frame(ui);
    }
    screen.Frames(ui, 12);
  };
  show("aid_model_worm");
  Check(seen.model == "aid_model_worm" && seen.clip.empty() && seen.draws > 5, "a model is put on a stage and drawn");
  const fabric::ui::StageCamera camera(seen.look);
  bool inside = true;
  for (int corner = 0; corner < 8; ++corner) {
    ImVec2 at;
    inside &= camera.Project({corner & 1 ? 1.0f : -1.0f, corner & 2 ? 3.0f : 0.0f, corner & 4 ? 2.0f : -2.0f}, ImVec2(400.0f, 400.0f), &at) && at.x > 0.0f && at.x < 400.0f && at.y > 0.0f && at.y < 400.0f;
  }
  Check(inside, "all of a model is in its picture");
  ImVec2 middle, right, above;
  camera.Project(seen.look.target, seen.size, &middle);
  camera.Project(seen.look.target + camera.right, seen.size, &right);
  camera.Project(seen.look.target + fabric::ui::Vec3{0.0f, 1.0f, 0.0f}, seen.size, &above);
  Check(std::abs(middle.x - seen.size.x * 0.5f) < 0.01f && right.x > middle.x && std::abs(right.y - middle.y) < 0.01f && above.y < middle.y, "a place is drawn where the camera has it");
  show("aid_anim_worm_run");
  Check(seen.model == "aid_model_worm" && seen.clip == "aid_anim_worm_run", "an animation plays on its model");
  show("aid_fxemitter_worm");
  Check(seen.effect == "aid_fxemitter_worm" && seen.model.empty(), "an effect is put on a stage");
  show("aid_xwavebank_worm");
  Check(seen.draws == 0, "a bank of sounds has no stage");
}

// A thing and a mod's asset live: the body, the look it has at first, what it stands with and what hangs on it.
void LookAtBodies(Screen& screen, const std::filesystem::path& root, fabric::ui::Program program) {
  StageSeen seen;
  program.make_stage = [&seen] { return std::make_unique<TestStage>(seen); };
  ModsUi ui(program, root);
  const auto settle = [&](auto done) {
    for (int i = 0; i < 500 && !done(); ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
      screen.Frame(ui);
    }
    screen.Frames(ui, 12);
    return done();
  };
  Check(settle([&] { return ui.ViewThing("Animals/Worm"); }) && seen.model == "aid_model_worm" && seen.scale == 2.0f && seen.look_name == "Usual" && seen.clip == "aid_anim_worm_stand", "a thing is seen as large as it is, in its usual look, standing");
  Check(seen.pieces.size() == 1 && seen.pieces[0].name == "L" && seen.pieces[0].kind == fabric::ui::StagePiece::Kind::kLight, "with what a mod's patch puts on it");
  ui.editors().CloseAll();
  seen = {};
  Check(ui.Edit("Mine/Pebble") && settle([&] { return !seen.pieces.empty(); }), "a mod's class is seen beside its form");
  Check(seen.pieces.size() == 2 && seen.pieces[0].name == "Glow" && seen.pieces[0].item == "#FF8000" && seen.pieces[0].at.position[1] == 1.0 && seen.pieces[1].on == 0 && !seen.pieces[1].note.empty(), "with the components it has from the class above it, each where it is on the other, and a word on one nobody knows");
  ui.editors().CloseAll();
  seen = {};
  Check(ui.Edit("Mine/Fire") && settle([&] { return seen.pieces.size() == 1; }) && seen.model == "aid_model_worm", "a patch is seen on what it is put on");
}

// A model's tile gets a picture taken of it, which later runs find in the folder until the model is another one.
void TakeThumbnails(Screen& screen, const std::filesystem::path& root, fabric::ui::Program program, TestLibrary& library) {
  const std::filesystem::path folder = WorkFolder() / "thumbnails";
  std::filesystem::remove_all(folder);
  int stages = 0;
  int written = 0;
  StageSeen seen;
  program.thumbnails = folder;
  program.make_stage = [&] {
    ++stages;
    return std::make_unique<TestStage>(seen);
  };
  program.write_picture = [&written](const std::filesystem::path& file, const fabric::ui::Image& image) {
    ++written;
    std::ofstream(file, std::ios::binary) << image.width;
    return true;
  };
  const auto files = [&] { return std::distance(std::filesystem::directory_iterator(folder), std::filesystem::directory_iterator()); };
  const auto look = [&] {
    ModsUi ui(program, root);
    ui.ShowContent("Game files/models");
    for (int i = 0; i < 300 && textures_alive == 0; ++i) {
      std::this_thread::sleep_for(std::chrono::milliseconds(3));
      screen.Frame(ui);
    }
    return textures_alive == 1;
  };
  Check(look() && stages > 0 && written == 1 && files() == 1, "a model's picture is taken, shown and kept");
  Check(seen.model == "aid_model_worm" && seen.copies == 3 && !seen.look.floor && seen.look.distance < seen.far, "of the model, again when the first one was not whole, and from nearer when it was small in it");
  stages = 0;
  Check(look() && stages == 0 && written == 1, "the next run shows the one that is kept");
  library.version = 2;
  seen = {};
  Check(look() && stages > 0 && written == 2 && files() == 1, "another version of the model has its picture taken anew, in place of the old one");
  Check(textures_alive == 0, "the pictures are dropped with the windows");
}

// The game's files and things: listed without stalling a frame, each kind looked at, and what names what.
void LookAtLibrary(Screen& screen, const std::filesystem::path& root) {
  const Files files = {
      {"worm.json", R"({"ownTag": 5, "assetModel": "aid_model_worm", "anims": "aid_anim_worm_*", "deep": {"list": [1, 2.5, null, "aid_texture_worm"]}})"},
      {"english.csv", "\xEF\xBB\xBF" "asset,aid,key,text\r\naid_text_worm,1,name,\"Worm, the \"\"first\"\"\"\r\naid_text_other,2,name,Other\r\n"},
      {"banks/worm.json", R"({"entries": [{"channels": 1, "file": "wave/worm/rest.wav", "frames": 22050, "missing": false, "rate": 22050}]})"},
      {"french.csv", "\xEF\xBB\xBF" "asset,aid,key,text\r\naid_text_worm,1,name,Ver\r\n"},
  };
  const std::filesystem::path folder = WorkFolder() / "library";
  std::filesystem::create_directories(folder / "banks");
  for (const auto& [name, text] : files) std::ofstream(folder / name, std::ios::binary) << text;
  const auto library = std::make_shared<TestLibrary>(folder);
  fabric::ui::Program program = TestProgram();
  program.library = library;
  {
    ModsUi ui(program, root);
    const auto settle = [&](auto done) {
      for (int i = 0; i < 500 && !done(); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        screen.Frame(ui);
      }
      screen.Frames(ui, 3);
      return done();
    };
    screen.Frames(ui, 2);
    Check(!ui.View("aid_stats_worm") && settle([&] { return ui.View("aid_stats_worm"); }), "the list of the game's files is read on the side, then a file opens");
    for (const char* path : {"Game files", "Game files/many", "Game files/many/3", "Game things", "Game things/Animals"}) {
      ui.ShowContent(path);
      screen.Frames(ui, 3);
    }
    ui.Search("worm");
    screen.Frames(ui, 3);
    for (const char* name : {"aid_text_worm", "AID_TEXTURE_WORM", "aid_model_worm", "aid_many_7"}) Check(ui.View(name), std::string(name) + " opens");
    Check(!ui.View("aid_nothing"), "a name the game doesn't have opens nothing");
    Check(settle([&] { return ui.ViewThing("Animals/Worm"); }) && !ui.ViewThing("Animals/None"), "a thing opens");
    Check(settle([] { return textures_alive >= 2; }), "a texture and a thing's picture are shown");
    Check(ui.editors().windows().size() == 6 && !ui.editors().Changed(), "each has its window, and none has anything to save");
  }
  Check(textures_alive == 0, "every picture is dropped with the viewers");

  LookAtStages(screen, root, program);
  LookAtBodies(screen, root, program);
  TakeThumbnails(screen, root, program, *library);

  fabric::ui::LibraryFiles all(library);
  while (!all.Ready() || !all.ThingsReady()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
  Check(all.Find("AID_Model_worm") && !all.Find("aid_model_gone") && all.ThingsWith("aid_stats_worm").size() == 1, "files are found by name, and things by their files");
  while (!all.KnowsUses()) {
    all.FindUses();
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  const std::vector<uint32_t>* uses = all.UsesOf("aid_model_worm");
  Check(uses && uses->size() == 1 && all.items()[uses->front()].name == "aid_stats_worm" && !all.UsesOf("aid_stats_worm"), "what names a file is found");
}

void CheckMade() {
  Screen screen;
  std::filesystem::path root = MakeMods(kMods);
  DeclareGame();
  Load(root);
  RoundTrip(screen, root);
  DrawTabs(screen, MakeMods(kMods));
  Check(textures_alive == 0, "every picture is dropped with the windows");
  EditWithKeys(screen, MakeMods(kMods));
  DragOntoField(screen, MakeMods(kMods));
  Manage(MakeMods(kMods));
  LookAtLibrary(screen, MakeMods(kMods));
}

int CheckOldMods(const std::filesystem::path& from) {
  if (!std::filesystem::is_directory(from)) {
    std::printf("fabric_ui_check: there are no mods in %s\n", fabric::Utf8(from).c_str());
    return kSkipped;
  }
  const std::filesystem::path root = WorkFolder() / "old";
  std::filesystem::remove_all(root);
  std::filesystem::create_directories(root);
  // What the windows read and write; the rest of a mod can be large.
  for (const auto& mod : std::filesystem::directory_iterator(from)) {
    if (!mod.is_directory()) continue;
    for (const char* part : {"content", "localisation", "mod.toml", "manifest.json"}) {
      const std::filesystem::path source = mod.path() / part;
      if (!std::filesystem::exists(source)) continue;
      std::filesystem::create_directories(root / mod.path().filename());
      std::filesystem::copy(source, root / mod.path().filename() / part, std::filesystem::copy_options::recursive);
    }
  }
  Screen screen;
  DeclareGame();
  Load(root);
  const std::vector<std::string> before = Said();
  RoundTrip(screen, root);
  Load(root);
  Check(Said() == before, "the mods load as they did before their assets were saved");
  std::printf("%zu problems said of them before and %zu after\n", before.size(), Said().size());
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 2 && std::string_view(argv[1]) == "--old-mods") {
    if (CheckOldMods(argv[2]) == kSkipped) return kSkipped;
  } else {
    CheckMade();
  }
  fabric::Stop();
  if (failures == 0) std::printf("fabric_ui_check: every check passed\n");
  return failures == 0 ? 0 : 1;
}
