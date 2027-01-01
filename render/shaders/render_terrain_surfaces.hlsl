// The ground and its grass where the mods' packets lie (render_terrain_surfaces.hlsli): their own entries compiled once
// more with the mods' grounds read. A garden without any is drawn with the entries of render_terrain.hlsl, which know
// nothing of them.
//
//   TerrainGroundSurfacesPS         TerrainGroundPS with the mods' sand, snow and short grass
//   TerrainGroundSurfacesGBufferPS  TerrainGroundGBufferPS with the same
//   TerrainShellSurfacesVS          the short grass's shells with the colour of the mods' short grass at each vertex
//   TerrainShell...Surfaces...PS    their namesakes, which show it
//   TerrainLongGrass...SurfacesPS   the long grass's fins and patches with the mods' long grass

#define DETIP_GROUND_SURFACES
#include "render_terrain.hlsl"

float4 TerrainGroundSurfacesPS(GroundInterpolators i) : SV_Target0 { return TerrainGroundPS(i); }

GBufferTargets TerrainGroundSurfacesGBufferPS(GroundInterpolators i) { return TerrainGroundGBufferPS(i); }

ShellInterpolators TerrainShellSurfacesVS(TerrainGridVertex v) { return TerrainShellVS(v); }
float4 TerrainShellBaseSurfacesPS(ShellInterpolators i) : SV_Target0 { return ShellBase(i, false); }
float4 TerrainShellBaseSurfacesLitPS(ShellInterpolators i) : SV_Target0 { return ShellBase(i, true); }
float4 TerrainShellSurfacesPS(ShellInterpolators i) : SV_Target0 { return ShellLayer(i, false); }
float4 TerrainShellSurfacesLitPS(ShellInterpolators i) : SV_Target0 { return ShellLayer(i, true); }

float4 TerrainLongGrassFinsSurfacesPS(FinInterpolators i) : SV_Target0 { return TerrainLongGrassFinsPS(i); }
float4 TerrainLongGrassPatchSurfacesPS(PatchInterpolators i) : SV_Target0 { return TerrainLongGrassPatchPS(i); }
