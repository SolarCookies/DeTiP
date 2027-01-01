// The fxparticle converter (docs/native_install.md 10.4): the 484 fx particle assets, aid_fxparticle_<name>, each to
// one json file, content/fxparticle/<name>.json. An fx particle asset is a particle program: the opcode stream every
// particle of an emitter runs, from its initial colour, size, gravity and spin through its timed fades to its end, and
// what it does when it hits the ground (fxNextGenParticleOpcodeExec and meOnHit; docs/re/fx_assets.md 5). The stream,
// its records and their json are fx_opcode_fields.h's, shared with the fxemitter converter.

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/converters/converter.h"
#include "install/converters/fx_opcode_fields.h"

namespace detip::install {

namespace {

constexpr uint32_t kVersion = 1;
constexpr std::string_view kTypes[] = {"fxparticle"};
constexpr std::string_view kFolder = "fxparticle/";

std::string ParticleFile(const CaffOwner& owner) { return std::string(kFolder) + owner.name + ".json"; }

void Plan(const CaffContents& contents, const CaffOwner& owner, std::vector<PlannedFile>& files) {
  if (owner.type == kTypes[0]) files.push_back({ParticleFile(owner), owner.name});
}

void Convert(const CaffWork& work, std::vector<ConvertedFile>& files) {
  ConvertedFile file;
  file.file = ParticleFile(work.owner);
  file.asset = work.owner.name;
  fxopcodes::ConvertStream(work, file);
  files.push_back(std::move(file));
}

void Summarise(std::span<const OutputRecord* const> outputs, ConverterSummary& summary) { fxopcodes::Summarise("Fx particles", outputs, summary); }

}  // namespace

extern const Converter kFxParticleConverter;
const Converter kFxParticleConverter{
    .name = "fxparticle",
    .option = "fxparticles",
    .version = kVersion,
    .types = kTypes,
    .plan = Plan,
    .convert = Convert,
    .facts_table = {"fxparticle.csv", fxopcodes::Columns, fxopcodes::Row},
    .summarise = Summarise,
};

}  // namespace detip::install
