// The fxemitter converter (docs/native_install.md 10.4): the 478 fx emitter assets, aid_fxemitter_<name>, each to one
// json file, content/fxemitter/<name>.json. An fx emitter asset is an effect's emitter: the opcode stream
// fxNextGenEmitterOpcodeReExecEmitter builds an emitter from when the effect is played (its create, its draw, its spawn
// shape, rate, life and velocity; docs/re/fx_assets.md 4). The stream, its records and their json are fx_opcode_fields.h's,
// shared with the fxparticle converter.
//
// Two retail emitters (pinata_misc_snowfall and pinata_misc_snowfalllite) begin with a particle record, an
// OnHit_Die, at which the game's parser stops; they are kept as they are.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/converters/converter.h"
#include "install/converters/fx_opcode_fields.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"fxemitter"};
constexpr std::string_view kFolder = "fxemitter/";

std::string EmitterFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({EmitterFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = EmitterFile(work.owner);
  file.asset = work.owner.name;
  fxopcodes::ConvertStream(work, file);
  files.push_back(std::move(file));
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) { fxopcodes::Summarise("Fx emitters", outputs, summary); }

}  // namespace

extern const Converter kFxEmitterConverter;
const Converter kFxEmitterConverter{
    .name = "fxemitter",
    .option = "fxemitters",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"fxemitter.csv", fxopcodes::Columns, fxopcodes::Row},
    .summarise = Summarise,
};

}  // namespace detip::install
