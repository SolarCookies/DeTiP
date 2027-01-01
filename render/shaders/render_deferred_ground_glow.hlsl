// The deferred renderer's lighting pass for a frame with a mods' packet that glows (docs/native_fabric_packets.md 4.7): the
// same pass, whose ground adds what it gives out of its own. A frame without one is lit by DeferredLightPS, which knows
// nothing of it.

#define DETIP_GROUND_GLOW
#include "render_deferred.hlsl"

float4 DeferredLightGroundGlowPS(float4 position : SV_Position) : SV_Target0 { return DeferredLightPS(position); }
