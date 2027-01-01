// The objparams records' member tables, pinataactor family (docs/native_install.md 10.4, Objparams): for each params
// struct below, every member an objparams asset's json gives or the asset holds, with where it is in the native struct
// and in the console's asset, for the objparams loader (objparams.cpp) and its check. Written by
// tools/detip/objparams_records/gen.py from the structs as they are; run it again when one changes.

#include <cstddef>
#include <utility>

#include "assets/loaders/objparams/objparams_members.h"
#include "game/pinataactor/pinataactor_types.h"

namespace detip::native::assets::objparams {

// clang-format off
namespace part_pinataactorParams_s {
using P = ::detip::native::pinataactor::pinataactorParams_s;
constexpr Member kMembers[] = {
    DETIP_OBJPARAMS_MEMBER(strategyAid, kChar, 128, 0),
    DETIP_OBJPARAMS_MEMBER(juice.tag, kI32, 1, 128),
    DETIP_OBJPARAMS_MEMBER(juice.creationPlayedTime, kF32, 1, 132),
    DETIP_OBJPARAMS_MEMBER(juice.age, kF32, 1, 136),
    DETIP_OBJPARAMS_MEMBER(juice.owner, kI32, 1, 140),
    DETIP_OBJPARAMS_MEMBER(juice.creator, kRuntime, 4, 144),
    DETIP_OBJPARAMS_MEMBER(juice.pickedUpBy, kRuntime, 4, 148),
    DETIP_OBJPARAMS_MEMBER(juice.pickingUp, kRuntime, 4, 152),
    DETIP_OBJPARAMS_MEMBER(juice.gameScale, kF32, 1, 156),
    DETIP_OBJPARAMS_MEMBER(unknown_488, kChar, 128, 160),
};
}  // namespace part_pinataactorParams_s
extern const Part kPart_pinataactorParams_s{"pinataactorParams_s", sizeof(part_pinataactorParams_s::P), alignof(part_pinataactorParams_s::P), 288, 4, part_pinataactorParams_s::kMembers};
// clang-format on

}  // namespace detip::native::assets::objparams
