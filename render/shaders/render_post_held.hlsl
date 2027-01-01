// The night over a scene with a mod's coat in it that keeps its colour (docs/native_fabric_variants.md 16.3): the depth of
// field composite (render_post_dof.hlsl) with the part that reads how far a pixel holds compiled in. A frame without such a coat
// draws the composite as it is.

#define DETIP_HELD_COLOURS
#include "render_post_dof.hlsl"

float4 NativeDofCompositeHeldPS(DofInterpolators i) : SV_Target0 { return NativeDofCompositePS(i); }
