#ifndef RENDER_LIGHT_CONE_HLSLI
#define RENDER_LIGHT_CONE_HLSLI

// A point light's cone (render/deferred/light_cone.h, which packs it in the last word of a light): how much of the light
// goes the way of `away`, from the light, of length 1. All of it for a light with none.
float LightCone(uint cone, float3 away) {
  if ((cone & 1u) == 0u) {
    return 1.0;
  }
  const float2 folded = float2((cone >> 1) & 1023u, (cone >> 11) & 1023u) / 1023.0 * 2.0 - 1.0;
  float3 direction = float3(folded, 1.0 - abs(folded.x) - abs(folded.y));
  if (direction.z < 0.0) {
    direction.xy = (1.0 - abs(direction.yx)) * float2(direction.x >= 0.0 ? 1.0 : -1.0, direction.y >= 0.0 ? 1.0 : -1.0);
  }
  const float half_angle = float((cone >> 21) & 127u) / 127.0 * 1.5707963;
  const float softness = float(cone >> 28) / 15.0;
  const float edge = cos(half_angle);
  const float full = max(cos(half_angle * (1.0 - softness)), edge + 1e-3);
  return smoothstep(edge, full, dot(normalize(direction), away));
}

#endif
