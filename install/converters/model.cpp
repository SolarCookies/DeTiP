// The model converter (docs/native_install.md 2.3): a model, accessory or model extras caff's first asset to one glb with the
// DETIP_scenegraph extension, with its row of models.csv. The work is models.cpp's.

#include <format>

#include "install/converters/converter.h"

namespace detip::install {

namespace {

constexpr std::string_view kTypes[] = {"model", "accessorymodel", kModelExtrasType};

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (IsModelOwner(owner)) files.push_back({ModelFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedModel model = ConvertModel(work.caff, work.owner, work.textures, work.texture_pngs);
  files.push_back({model.facts.file.empty() ? ModelFile(work.owner) : model.facts.file, work.owner.name, std::move(model.glb), ModelFactsToJson(model.facts), std::move(model.problem)});
}

std::vector<std::string> Row(const nlohmann::json& facts) {
  return ModelCsvRow(ModelFactsFromJson(facts));
}

// The warnings the models converted with (the first few of each model), and their viewers' materials.
void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) {
  uint32_t warnings = 0, warned = 0, materials = 0, without_material = 0, geometry = 0;
  summary.notes_title = "model warnings (the first of each model)";
  for (const OutputRecord* record : outputs) {
    const ModelFacts facts = ModelFactsFromJson(record->facts);
    warnings += facts.warnings;
    if (facts.warnings) ++warned;
    materials += facts.materials;
    without_material += facts.primitives_without_material;
    geometry += facts.geometry_nodes;
    for (const std::string& text : facts.warning_text) summary.notes.push_back(facts.name + ": " + text);
  }
  if (outputs.empty()) return;
  summary.lines.push_back(std::format("Models: {} warnings in {} models", warnings, warned));
  summary.lines.push_back(std::format("glTF materials: {} in all, over {} geometry nodes; {} primitives without one", materials, geometry, without_material));
}

}  // namespace

extern const Converter kModelConverter;
const Converter kModelConverter{
    .name = "model",
    .option = "models",
    .version = kModelConverterVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"models.csv", ModelCsvColumns, Row},
    .summarise = Summarise,
};

}  // namespace detip::install
