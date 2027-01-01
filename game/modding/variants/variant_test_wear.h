#pragma once

// A test option that dresses the garden's pinatas in the loaded mods' variants without any having become one:
//
//   --wear-variant <requirement>[@<share>],...
//
// requirements by asset path ("BunnycombVariants/BunnycombOrange"). All the pinatas of a requirement's species wear it; with
// several for a species they take them in turn, and "none:<species>" among them leaves one its own colours. A share draws a
// look only so far in ("FireBunny/FireReq@0.5"). Looks only, so a recording still matches.

#include <cstdint>

#include "game/modding/variants/variant_looks.h"

namespace detip::native::avatar {
struct avatarInst_s;
}

namespace detip::native::modding::variants {

// What the option dresses an avatar of this tag in; no requirement without it.
ShownLook VariantTestWear(const avatar::avatarInst_s* inst, int32_t tag);

}  // namespace detip::native::modding::variants
