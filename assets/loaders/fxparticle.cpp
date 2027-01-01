// The fxparticle loader: an fx particle asset (aid_fxparticle_<name>), a particle program, installed as
// content/fxparticle/<name>.json by the installer's fxparticle converter (install/converters/fxparticle.cpp,
// docs/native_install.md 10.4). Its stream is read as an fx emitter's is, by the load the fxemitter loader shares
// (fxopcodes::LoadOpCodes, fxemitter.cpp): one block of fx::fxNextGenOpCode_s records, General_End last, which every
// particle of an emitter points into.

#include "assets/loaders/fx_opcodes.h"
#include "assets/loaders/loader.h"

namespace detip::native::assets {

extern const Loader kLoaderFxparticle;
const Loader kLoaderFxparticle{
    .type = "fxparticle",
    .load = fxopcodes::LoadOpCodes,
    .reusable = true,  // docs/native_assets.md, Implementation: the audit
};

}  // namespace detip::native::assets
