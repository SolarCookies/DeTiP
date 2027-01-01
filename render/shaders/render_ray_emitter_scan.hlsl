// The frame's emitters' powers summed (raytracing/ray_emitters.h, docs/native_sdl_raytracing.md 18), after
// render_ray_emitters.hlsl wrote them.
//
//   RayEmitterScanCS  one thread group: each thread sums a run of the powers, one thread the runs' totals, then each
//                     thread writes its run's running total in place, with the count and the total in the header
//                     (render_ray_emit.hlsli), so a triangle is picked in proportion to its power by a binary search.
//
// Resources (render_slots.hlsli, the compute layout): the constants at uniform slot 0; the powers at read write slot 0.

#include "render_slots.hlsli"

static const uint kPowersHeader = 16;  // render_ray_emit.hlsli kEmitterPowersHeader
static const uint kScanThreads = 1024;

DETIP_UNIFORMS(RayEmitterScanConstants, 0) {
  uint4 g_Count;  // x the triangles
};

DETIP_STORAGE_RW(g_Powers, 0);

groupshared float gs_Sums[kScanThreads];

[numthreads(1024, 1, 1)]
void RayEmitterScanCS(uint3 thread : SV_GroupThreadID) {
  const uint count = g_Count.x;
  const uint each = (count + kScanThreads - 1) / kScanThreads;
  const uint first = thread.x * each;
  const uint last = min(first + each, count);
  float sum = 0.0;
  for (uint i = first; i < last; ++i) {
    sum += asfloat(g_Powers.Load(kPowersHeader + i * 4));
  }
  gs_Sums[thread.x] = sum;
  GroupMemoryBarrierWithGroupSync();
  if (thread.x == 0) {
    float running = 0.0;
    for (uint k = 0; k < kScanThreads; ++k) {
      const float part = gs_Sums[k];
      gs_Sums[k] = running;
      running += part;
    }
    g_Powers.Store2(0, uint2(count, asuint(running)));
  }
  GroupMemoryBarrierWithGroupSync();
  float running = gs_Sums[thread.x];
  for (uint j = first; j < last; ++j) {
    running += asfloat(g_Powers.Load(kPowersHeader + j * 4));
    g_Powers.Store(kPowersHeader + j * 4, asuint(running));
  }
}
