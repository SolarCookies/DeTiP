// Alpha to mask (RB_COLORCONTROL bit 4, docs/re/models.md 5.1) on a single sample target, as the native frame's
// targets are. Included by render_terrain.hlsl (the long grass fins and patches); the models and the fxNextGen sprites
// follow.
//
// The Xbox 360 turns alpha into coverage: the control byte (RB_COLORCONTROL's top byte) holds four 2 bit offsets, one
// per pixel of a 2x2 quad (offset k for the pixel (x & 1) << 1 | (y & 1)), and the pixel is covered while alpha is at
// least 1 - offset / 4. On a multisampled target the host's alpha to coverage stands in and these are not called.
//
// 0xAA gives every pixel of the quad the threshold 0.5: a plain alpha test, the same here. Other bytes (0x87, which the
// game sets for dithered fades and some materials) give each pixel of the quad its own threshold, an ordered dither:
//
// * Where alpha is flat across the screen (a fading model, its alpha a constant) that dither is the partial coverage
//   the game asks for, and a pass that cannot blend keeps it, as the console's screen door.
// * Where alpha changes across the screen (the soft outline of a cut out, an icon on a panel, hair) the dither only
//   frays the outline into a checker. There every pixel takes the mean of the four thresholds, which cuts the outline
//   cleanly (0.625 for 0x87, where the pattern covers half the quad); between the two, by how steep the change is.
// * A pass that blends by source alpha has no use for the pattern: the share of the four thresholds alpha clears, each
//   eased in over the pixel's own change of alpha, scales alpha instead, the average a multisampled resolve gives.

#ifndef RENDER_ALPHA_TO_MASK_HLSLI
#define RENDER_ALPHA_TO_MASK_HLSLI

static const uint kAlphaToMaskOff = 0;
static const uint kAlphaToMaskCut = 1;    // the pass writes the pixel whole or drops it
static const uint kAlphaToMaskBlend = 2;  // the pass blends by source alpha

// An alpha that changes this much from one pixel to the next or more is an outline: its pixels all take the mean threshold.
static const float kAlphaToMaskOutlineSlope = 1.0 / 16.0;

// The four pixels' thresholds, in the order of their offsets in the control byte.
float4 AlphaToMaskThresholds(uint control) {
  const uint4 offsets = (control.xxxx >> uint4(0u, 2u, 4u, 6u)) & 3u;
  return 1.0 - float4(offsets) * 0.25;
}

// The alpha to write for a pixel at `pixel` (SV_Position.xy) under alpha to mask in `mode` with the control byte
// `control`; a pixel that is not covered is discarded. Called from uniform control flow: it takes alpha's derivatives.
float AlphaToMask(uint mode, uint control, float alpha, float2 pixel) {
  if (mode == kAlphaToMaskOff) return alpha;
  const float4 thresholds = AlphaToMaskThresholds(control);
  const float slope = fwidth(alpha);
  if (mode == kAlphaToMaskBlend) {
    // Each threshold covers the pixel from where alpha reaches it, eased in over the last pixel's worth of alpha below.
    const float4 covered = saturate((alpha - thresholds) / max(slope, 1.0 / 1024.0) + 1.0);
    const float coverage = dot(covered, 0.25);
    if (coverage <= 0.0) discard;
    return alpha * coverage;
  }
  const uint2 quad = uint2(pixel) & 1u;
  const float own = thresholds[(quad.x << 1) | quad.y];
  const float mean = dot(thresholds, 0.25);
  if (alpha < lerp(own, mean, saturate(slope / kAlphaToMaskOutlineSlope))) discard;
  return alpha;
}

#endif
