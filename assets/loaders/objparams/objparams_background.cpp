// The objparams records' member tables, background family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/background/background.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_backgroundParams_s {
using P = ::detip::native::background::backgroundParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(clearDisablersAid, kAid, 1, 0),
};
}  // namespace part_backgroundParams_s
extern const Part kPart_backgroundParams_s{"backgroundParams_s", sizeof(part_backgroundParams_s::P), alignof(part_backgroundParams_s::P), 8, 1, part_backgroundParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
