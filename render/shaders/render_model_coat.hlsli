// A mod's coat over a model's own pictures (docs/native_fabric_variants.md 16.3), for the entries of render_model.hlsl that draw
// one: a colour in the pictures' light and dark, which may be a metal, shine and glow.

#ifndef RENDER_MODEL_COAT_HLSLI
#define RENDER_MODEL_COAT_HLSLI

// What the chrome cube is brought up by, so its mean over all directions, 0.167, is a little over full light, as a pattern's
// metal has it (render_model_pattern.hlsli kPatternChromeScale).
static const float kCoatChromeScale = 7.5;
// What a traced reflection is brought up by: it is as bright as the scene's surfaces, which are far darker than the chrome.
static const float kCoatTracedScale = 2.2;
// How much of the metal is the traced scene, the rest being the chrome, whose sheen the scene alone has too little of.
static const float kCoatTracedShare = 0.65;
// How tight the light's highlight on a coat is.
static const float kCoatExponent = 24.0;

// CoatConstants (models/model_coats.h), row for row, at fragment uniform slot 1.
DETIP_UNIFORMS(CoatConstants, 1) {
  float4 g_CoatColour;  // rgb its colour, w how much of the model's own colours shows through
  float4 g_CoatLook;    // x the metal, y the shine, z one over the brightness the model's picture has on average with what raises it, w how much covers a fur's bare parts
  float4 g_CoatGlow;    // rgb what it glows where the picture is as bright as it is on average, w the alpha it writes, which tells the night to leave it its colour (0 for the draw's own)
  float4 g_CoatMore;    // x how much of the picture's light and dark shows, y what raises a dark picture, the rest unused
};

static const float3 kCoatLuma = float3(0.299, 0.587, 0.114);

// The picture's light and dark at the point being drawn, 1 where it is as bright as it is on average: set by CoatOver, for the
// shine that follows it.
static float coatDetail;
// How much of the point the coat covers: all of it but on a fur's bare parts.
static float coatCover;

// The fur's length under which it is bare skin, painted with eyes or a mouth, and the one from which the coat is whole.
static const float kCoatBareLength = 0.03;
static const float kCoatFurLength = 0.2;
// How bright a fur's strands are at their roots and at their tips, so a coat of metal still reads as fur.
static const float kCoatRoot = 0.55;
static const float kCoatTip = 1.25;

// How much of the model's own colour the coat takes the place of.
float CoatShare() { return coatCover * (1.0 - g_CoatColour.w); }

// The coat's colour over the model's own, over `cover` of it, the picture being `strand` as bright: deeper and richer where it
// is dark, as a metal's hollows are, and paler where it is light, so nothing of it is lost in one flat colour.
float3 CoatOver(float3 own, float cover, float strand) {
  coatCover = cover;
  coatDetail = min(lerp(1.0, (dot(own, kCoatLuma) + g_CoatMore.y) * g_CoatLook.z, g_CoatMore.x) * strand, 3.0);
  const float dark = saturate(coatDetail);
  const float3 deep = pow(max(g_CoatColour.rgb, 1e-4), lerp(1.9, 1.0, dark)) * dark;
  const float high = saturate((coatDetail - 1.0) * 0.5);
  const float3 pale = lerp(deep, lerp(g_CoatColour.rgb, 1.0, 0.6), high * 0.7);
  return lerp(own, pale, CoatShare());
}

// The factors the model's vertex colours give its light: their light and dark, and their hue as far as the picture's own shows.
float3 CoatFactors(float3 factors) { return lerp(factors, dot(factors, kCoatLuma).xxx, CoatShare()); }

// The alpha the point leaves in the scene, `own` the draw's: the coat's where it covers the point.
float CoatAlpha(float own) { return g_CoatGlow.w > 0.0 && CoatShare() > 0.5 ? g_CoatGlow.w : own; }

// The rim light of the model's velvet or what its own pictures glow, in the coat's colour.
float3 CoatTinted(float3 own) { return lerp(own, dot(own, kCoatLuma) * g_CoatColour.rgb, CoatShare()); }

float CoatMetal() { return g_CoatLook.x * coatCover; }

// What the coat glows by itself, in the picture's light and dark, so a glowing coat keeps its hollows.
float3 CoatGlow() { return g_CoatGlow.rgb * (min(coatDetail, 1.5) * coatCover); }

// How bright the light's highlight is in the coat's own colour, dimmer where the picture is dark.
float3 CoatShine() { return lerp(g_CoatColour.rgb, 1.0, 0.25) * (g_CoatLook.y * saturate(coatDetail) * coatCover); }

#endif
