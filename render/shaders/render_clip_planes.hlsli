#ifndef DETIP_RENDER_CLIP_PLANES_HLSLI
#define DETIP_RENDER_CLIP_PLANES_HLSLI

// The game's user clip planes: a vertex shader gives its distance to each of up to four, and what lies below 0 of any is
// not drawn. A GPU with clip distances cuts the triangles there. For the ones without (the build's
// DETIP_CLIP_IN_PIXEL_SHADER, docs/native_android.md) the distances go to the pixel shader, which drops the pixels.

#ifdef DETIP_CLIP_IN_PIXEL_SHADER
#define DETIP_CLIP_DISTANCES TEXCOORD15
#define DETIP_CLIP_TO_PLANES(distances) clip(distances)
#else
#define DETIP_CLIP_DISTANCES SV_ClipDistance0
#define DETIP_CLIP_TO_PLANES(distances)
#endif

#endif  // DETIP_RENDER_CLIP_PLANES_HLSLI
