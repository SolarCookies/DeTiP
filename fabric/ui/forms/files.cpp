// The forms of the assets that stand for a file beside them or for texts: a texture, a mesh, a material and the game's
// texts in a mod's words.

#include <algorithm>
#include <cfloat>
#include <format>
#include <span>
#include <string>
#include <vector>

#include "fabric/content/assets.h"
#include "fabric/content/game_texts.h"
#include "fabric/content/localisation.h"
#include "fabric/names.h"
#include "fabric/ui/forms/forms.h"
#include "fabric/ui/forms/parts.h"
#include "fabric/ui/look.h"

namespace detip::native::fabric::ui {
namespace {

constexpr float kPictureLines = 20.0f;  // how high a picture is shown at most, in lines of text

// Brings a file from anywhere on the PC beside an asset, under the asset's name, in place of the one there.
class Import {
 public:
  Import(std::string noun, std::span<const std::string_view> extensions) : noun_(std::move(noun)), extensions_(extensions) {}

  void Draw(FieldContext& context, const AssetEntry& asset, const std::filesystem::path& now) {
    FieldRow("Take another", "The path of a file on this PC, which is copied beside the asset");
    const float button = ImGui::CalcTextSize("Use it").x + ImGui::GetStyle().FramePadding.x * 2.0f + ImGui::GetStyle().ItemSpacing.x;
    ImGui::SetNextItemWidth(-button);
    InputString("##import", from_, ("Path of a " + noun_).c_str());
    ImGui::SameLine();
    ImGui::BeginDisabled(from_.empty());
    if (ImGui::Button("Use it")) Take(context, asset, now);
    ImGui::EndDisabled();
    if (!why_.empty()) ColourText(look::kError, why_);
  }

 private:
  void Take(FieldContext& context, const AssetEntry& asset, const std::filesystem::path& now) {
    // Explorer's Copy as path puts the path in quotes.
    std::string path = from_;
    std::erase(path, '"');
    const std::filesystem::path file = PathOf(path);
    const std::string extension = Lower(Utf8(file.extension()));
    std::error_code error;
    if (std::find(extensions_.begin(), extensions_.end(), extension) == extensions_.end()) {
      why_ = "It has to be one of:";
      for (const std::string_view known : extensions_) why_ += " " + std::string(known);
      return;
    }
    std::filesystem::path target = asset.file;
    target.replace_extension(PathOf(extension));
    std::filesystem::copy_file(file, target, std::filesystem::copy_options::overwrite_existing, error);
    if (error) {
      why_ = "Couldn't copy it: " + error.message();
      return;
    }
    if (!now.empty() && !std::filesystem::equivalent(now, target, error)) std::filesystem::remove(now, error);
    why_.clear();
    from_.clear();
    context.pictures.Refresh();
  }

  std::string noun_;
  std::span<const std::string_view> extensions_;
  std::string from_;
  std::string why_;
};

std::string SizeText(const std::filesystem::path& file) {
  std::error_code error;
  const uintmax_t size = std::filesystem::file_size(file, error);
  return error ? std::string() : std::format("{:.1f} KB", static_cast<double>(size) / 1024.0);
}

class TextureForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) override {
    const std::filesystem::path file = content::TextureImageFile(asset.file);
    bool changed = false;
    if (BeginFields("texture")) {
      changed = HelpRow(json);
      const ImVec2 size = context.pictures.SizeOf(file);
      FieldRow("Picture");
      if (file.empty()) ColourText(look::kError, "There is no picture beside it");
      else ImGui::TextWrapped("%s, %s%s", Utf8(file.filename()).c_str(), size.x > 0.0f ? std::format("{:.0f} x {:.0f}, ", size.x, size.y).c_str() : "", SizeText(file).c_str());
      import_.Draw(context, asset, file);
      EndFields();
    }
    if (file.empty()) return changed;
    if (const std::string problem = context.pictures.ProblemOf(file, Pictures::kLargeSide); !problem.empty()) ColourText(look::kError, problem);
    if (const std::optional<Shown> picture = context.pictures.Get(file, Pictures::kLargeSide)) {
      const float side = std::min(ImGui::GetContentRegionAvail().x, ImGui::GetTextLineHeight() * kPictureLines);
      DrawPicture(*ImGui::GetWindowDrawList(), *picture, ImGui::GetCursorScreenPos(), side);
      ImGui::Dummy(ImVec2(side, side));
    }
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadTextureAsset, problems);
    return problems;
  }

 private:
  Import import_{"picture", content::kImageExtensions};
};

class MeshForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry& asset, Json& json) override {
    if (!BeginFields("mesh")) return false;
    const bool changed = HelpRow(json);
    const std::filesystem::path file = content::MeshModelFile(asset.file);
    FieldRow("Model");
    if (file.empty()) ColourText(look::kError, "There is no model beside it");
    else ImGui::TextWrapped("%s, %s", Utf8(file.filename()).c_str(), SizeText(file).c_str());
    import_.Draw(context, asset, file);
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadMeshAsset, problems);
    return problems;
  }

 private:
  Import import_{"model", content::kMeshExtensions};
};

class MaterialForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("material")) return false;
    bool changed = TextRow(json, "type", "Type", "Which of the game's materials it is");
    changed |= HelpRow(json);
    changed |= EditUnder(json, "values", Json::object(), [&](Json& values) {
      ImGui::PushID("values");
      const RowEdit edit = EditJsonRow(context, {.label = "Values"}, values);
      ImGui::PopID();
      return edit.changed;
    });
    if (const Json* graph = FindMember(json, "graph"); graph && graph->is_object()) {
      FieldRow("Graph");
      const Json nodes = graph->value("nodes", Json::array());
      DimText(std::to_string(nodes.size()) + " nodes. It is kept as it is: there is no editor for it yet");
    }
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadMaterialAsset, problems);
    return problems;
  }
};

class LanguageForm : public Form {
 public:
  bool Draw(FieldContext& context, const AssetEntry&, Json& json) override {
    if (!BeginFields("language")) return false;
    const std::string language = TextMember(json, "language");
    bool changed = PickRow(json, "language", "Language", "The language of the game these texts are for", [] {
      std::vector<content::StringChoice> choices;
      for (const content::Language& known : content::Languages()) choices.push_back({.value = known.code, .label = known.name});
      return choices;
    });
    changed |= HelpRow(json);
    changed |= EditUnder(json, "texts", Json::object(), [&](Json& texts) { return DrawTexts(context, texts); });
    EndFields();
    return changed;
  }

  std::vector<std::string> Problems(FieldContext&, const AssetEntry&, const Json& json) override {
    std::vector<std::string> problems;
    CheckReads(json, content::ReadLanguageAsset, problems);
    if (TextMember(json, "language").empty()) problems.push_back("Pick the language its texts are for");
    return problems;
  }

 private:
  // Every text of the game's to pick one to change, by its words, its name or its id.
  static std::vector<content::StringChoice> GameTextChoices(const Json& texts) {
    std::vector<content::StringChoice> choices;
    for (const content::GameTextGroup& group : content::ReadGameTexts()->groups) {
      for (const content::GameText& text : group.texts) {
        if (!texts.contains(text.id)) choices.push_back({.value = text.id, .label = Summary(Json(text.text))});
      }
    }
    return choices;
  }

  static std::string SourceOf(const std::string& id) {
    for (const content::GameTextGroup& group : content::ReadGameTexts()->groups) {
      for (const content::GameText& text : group.texts) {
        if (text.id == id) return text.text;
      }
    }
    return {};
  }

  static bool DrawTexts(FieldContext&, Json& texts) {
    bool changed = false;
    std::string removed;
    for (auto& [id, entry] : texts.items()) {
      ImGui::PushID(id.c_str());
      const std::string source = TextMember(entry, "source");
      FieldRow(source.empty() ? id : Summary(Json(source)), id);
      std::string text = TextMember(entry, "text");
      if (InputText("##text", text)) {
        entry["text"] = text;
        changed = true;
      }
      if (ImGui::SmallButton("Back to the game's")) removed = id;
      ImGui::PopID();
    }
    if (!removed.empty()) {
      texts.erase(removed);
      changed = true;
    }
    FieldRow("");
    std::string picked;
    if (Picker("##add", "Change another text", picked, [&texts] { return GameTextChoices(texts); }) && !picked.empty()) {
      const std::string source = SourceOf(picked);
      texts[picked] = Json{{"source", source}, {"text", source}};
      changed = true;
    }
    return changed;
  }
};

}  // namespace

std::unique_ptr<Form> MakeTextureForm() { return std::make_unique<TextureForm>(); }
std::unique_ptr<Form> MakeMeshForm() { return std::make_unique<MeshForm>(); }
std::unique_ptr<Form> MakeMaterialForm() { return std::make_unique<MaterialForm>(); }
std::unique_ptr<Form> MakeLanguageForm() { return std::make_unique<LanguageForm>(); }

}  // namespace detip::native::fabric::ui
