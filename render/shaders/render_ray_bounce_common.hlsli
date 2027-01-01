// What the ray traced bounce's shaders share (raytracing/ray_bounce.h): a probe's words, where a cell's probe is kept, and
// the probes read at a point (the apply at each pixel of the fill, and the forward step's grass, fur and transparent
// models at their own points).
//
// A probe is kProbeWords words: the bounce's ambient cube (six directions, x+ x- y+ y- z+ z-, RGB each: 18 floats), the
// glow's, how many frames it has gathered, and its cell packed (BouncePackCell). Cell c is kept in slot c modulo the
// grid's size on each axis, so as the grid moves with the camera the cells it keeps stay where they are and the ones it
// takes on fill the slots the ones it left had.

#ifndef RENDER_RAY_BOUNCE_COMMON_HLSLI
#define RENDER_RAY_BOUNCE_COMMON_HLSLI

static const uint kProbeWords = 40;
static const uint kCubeFloats = 18;
static const uint kProbeCountWord = 36;
static const uint kProbeCellWord = 37;

// A cell as one word, never 0 (so an empty slot never reads as a cell).
int BouncePackCell(int3 c) {
  const uint3 u = uint3(c + 512) & 1023u;
  return int(u.x | (u.y << 10) | (u.z << 20) | (1u << 30));
}

int3 BounceWrap(int3 v, uint3 size) {
  const int3 n = int3(size);
  return ((v % n) + n) % n;
}

uint BounceSlotOfCell(int3 c, uint3 size) {
  const int3 s = BounceWrap(c, size);
  return uint(s.x) + uint(s.y) * size.x + uint(s.z) * size.x * size.y;
}

// The cell of the grid (its first cell `first`) a slot keeps.
int3 BounceCellOfSlot(uint slot, int3 first, uint3 size) {
  const int3 s = int3(slot % size.x, (slot / size.x) % size.y, slot / (size.x * size.y));
  return first + BounceWrap(s - first, size);
}

// A probe's cube (`first` 0 the bounce's, kCubeFloats the glow's) read in the normal's direction: each axis's side the
// normal faces, by the square of how much it does.
float3 BounceCubeAt(ByteAddressBuffer probes, uint at, uint first, float3 n) {
  const float3 w = n * n;
  const uint x = first + (n.x >= 0.0 ? 0u : 3u);
  const uint y = first + (n.y >= 0.0 ? 6u : 9u);
  const uint z = first + (n.z >= 0.0 ? 12u : 15u);
  return asfloat(probes.Load3(at + x * 4)) * w.x + asfloat(probes.Load3(at + y * 4)) * w.y + asfloat(probes.Load3(at + z * 4)) * w.z;
}

// The grid as a shader that reads the probes is handed it (raytracing/ray_bounce.h BounceGrid): its first cell, its size,
// and x the spacing, y how far off the surface the point is read in cells, z the bounce's strength, w the glow's; for
// the forward step, the camera the fill's result measured its distances from and the result's size.
struct BounceGrid {
  int3 cell;
  uint3 size;
  float4 params;
  float3 camera;
  uint2 result;
};

// The probes round a point of a surface with normal n, each weighted by where the point lies between them and by which
// side of the surface it is on (a probe behind the surface counts little, so light does not come through a wall), read
// in the normal's direction from their ambient cubes and faded out over the grid's outer cell; times their strengths.
// `fade` is how far inside the grid the point is (0 outside it, 1 a cell or more in). The glow is read only when
// `with_glow` (a literal false leaves its loads out).
void BounceProbesAt(ByteAddressBuffer probes, BounceGrid g, float3 world, float3 n, bool with_glow, out float3 bounce, out float3 glow, out float fade) {
  const float spacing = g.params.x;
  // Read a little off the surface, so the probes behind it count less and the surface does not shade itself.
  const float3 grid = (world + n * (g.params.y * spacing)) / spacing - float3(g.cell);
  const int3 base = int3(floor(grid));
  const float3 f = grid - float3(base);
  const int3 last = int3(g.size) - 1;
  bounce = 0.0;
  glow = 0.0;
  float total = 0.0;
  [unroll] for (uint k = 0; k < 8; ++k) {
    const int3 o = int3(k & 1u, (k >> 1) & 1u, (k >> 2) & 1u);
    const int3 c = base + o;
    if (any(c < 0) || any(c > last)) {
      continue;
    }
    const int3 cell = c + g.cell;
    const uint at = BounceSlotOfCell(cell, g.size) * kProbeWords * 4;
    if (asint(probes.Load(at + kProbeCellWord * 4)) != BouncePackCell(cell) || probes.Load(at + kProbeCountWord * 4) == 0) {
      continue;
    }
    const float3 t = lerp(1.0 - f, f, float3(o));
    float weight = t.x * t.y * t.z;
    // A probe on the far side of the surface counts little (the light it sees is the other side's).
    const float3 to_probe = normalize(float3(cell) * spacing - world + 1e-4);
    const float side = (dot(to_probe, n) + 1.0) * 0.5;
    weight *= side * side + 0.05;
    bounce += BounceCubeAt(probes, at, 0u, n) * weight;
    if (with_glow) {
      glow += BounceCubeAt(probes, at, kCubeFloats, n) * weight;
    }
    total += weight;
  }
  if (total > 1e-5) {
    bounce /= total;
    glow /= total;
  }
  // Faded out over the grid's outer cell, so its edge does not show.
  const float3 edge = min(grid, float3(last) - grid);
  fade = saturate(min(min(edge.x, edge.y), edge.z));
  bounce *= fade * g.params.z;
  glow *= fade * g.params.w;
}

// The bounce at a point the forward step draws (docs/native_sdl_raytracing.md 14.2), at the pixel it draws: the fill's
// result there (render_ray_bounce_apply.hlsl, the bounce the surface under it took, one read) where the point lies on that
// surface or just over it (grass and fur shells over the ground and the body they grow on), else the probes at the
// point itself (a fur's edge against what is far behind it, a transparent model).
static const float kBounceSameSurface = 6.0;      // how far off the fill's surface a point still takes its result
static const float kBounceSameSurfaceFar = 0.03;  // and more with distance, as the view grazes the ground

// The fill's result at a full resolution pixel (`size` the result's): the bounce the surface there took, and in w its
// distance from the camera (0 where the fill drew nothing).
float4 BounceResultAt(ByteAddressBuffer result, uint2 size, float2 pixel) {
  const uint2 p = min(uint2(pixel) / 2u, size - 1u);
  const uint4 v = result.Load4((p.y * size.x + p.x) * 16);
  return float4(f16tof32(v.x), f16tof32(v.x >> 16), f16tof32(v.y), asfloat(v.w));
}

float3 BounceForwardAt(ByteAddressBuffer result, ByteAddressBuffer probes, BounceGrid g, float2 pixel, float3 world, float3 n) {
  const float4 filled = BounceResultAt(result, g.result, pixel);
  const float distance = length(world - g.camera);
  if (filled.w > 0.0 && abs(filled.w - distance) < kBounceSameSurface + distance * kBounceSameSurfaceFar) {
    return filled.rgb;
  }
  float3 bounce, glow;
  float fade;
  BounceProbesAt(probes, g, world, n, false, bounce, glow, fade);
  return bounce;
}

#endif
