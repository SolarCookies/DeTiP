#pragma once

// draw, native: the state the draw module owns (stage 1 game/draw): the display's gamma and its ramp, the screen fade,
// the camera the last frame was drawn with, the post process settings with their darkness tint, and the post
// parameters a scene script sets. Each is one object made cleared (or at the guest's start values) on first use,
// reached through the accessors draw.h declares. The structs other modules already lay out in their pending headers
// (drawGamma_s, drawFade_s, drawDesaturation_s, postSettings_s) are defined here with the same names and fields, so
// their accessors link.

#include <cstdint>

#include "ml/ml_types.h"
#include "render/render_types.h"
#include "core/native_ptr.h"

namespace detip::native::draw {

// drawGamma_s (0x82C3A6B0): the red, green, blue and overall gamma, a changed flag (the TV type to the options
// screen), the contrast (the ramp's offset) and the brightness (the ramp's scale). As player_pending.h lays it out.
struct drawGamma_s {
  float red;
  float green;
  float blue;
  float overall;
  uint32_t changed;
  float contrast;
  float brightness;
};

// The gamma settings and the D3DGAMMARAMP after them (+28: 256 red, green and blue entries).
inline constexpr uint32_t kGammaRampEntries = 256;
struct drawGammaWorkspace_s {
  drawGamma_s settings;
  uint16_t red[kGammaRampEntries];
  uint16_t green[kGammaRampEntries];
  uint16_t blue[kGammaRampEntries];
};

// The brightness of each of the five TV types (MeTVBrightness, 0x82BF2D44); the first is the default contrast.
inline constexpr uint32_t kTvTypes = 5;

// The screen fade (Me.fade at 0x82C3A620) and the ramp after it.
struct drawFade_s {
  uint32_t colourTo;        // the colour at the end (and the start of the second half)
  uint32_t colourFrom;
  uint32_t colourMid;       // the colour of the first half
  ml::mlVec4 colour;        // the colour to draw this frame
  float duration;
  float time;               // counts down to 0
  uint32_t active;
  uint32_t drawn;           // set once the colour of a running fade is ready
  float rampDuration;
  float rampTime;           // counts down to 0
  float rampFromA;
  float rampToA;
  float rampValueA;
  float rampFromB;
  float rampToB;
  float rampValueB;
  uint32_t rampHold;        // nonzero: the ramp keeps its end values once it ran out
  uint32_t rampActive;
  uint32_t rampUpdated;
  uint32_t unknown_58;      // reset to 0xFFFFFFFF (the word at 0x820E8FF8)
  float unknown_5C;         // reset to 1
  uint32_t unknown_60;
};

// The screen's desaturation, the darkness tint (g_dofParam0 +0x10, 0x82BF2D08): the amount, the colour as bytes, its
// scale, and whether the last setter forced it. As cutscene_pending.h lays it out.
struct drawDesaturation_s {
  float desaturate;  // +0x00 the amount
  uint8_t rgb[3];    // +0x04
  uint8_t pad_07;
  float gain;        // +0x08 the scale
  uint32_t enabled;  // +0x0C set: the next unforced setter may only darken it further
};

// The post parameters a scene script gives (84 bytes): words at +0, +24, +28 and +40, floats in the rest.
struct postParams_s {
  uint32_t mode;
  float a[5];
  uint32_t b;
  uint32_t c;
  float d[2];
  uint32_t e;
  float f[10];
};

// The same fields in the order the caller's copy keeps them: the four words first, then the floats.
struct postParamsCopy_s {
  uint32_t mode;
  uint32_t b;
  uint32_t e;
  float a[5];
  uint32_t c;
  float d[2];
  float f[10];
};

static_assert(sizeof(drawGamma_s) == 28 && sizeof(drawGammaWorkspace_s) == 1564 && sizeof(drawFade_s) == 100);
static_assert(sizeof(drawDesaturation_s) == 16 && sizeof(postParams_s) == 84 && sizeof(postParamsCopy_s) == 84);

}  // namespace detip::native::draw

namespace detip::native::drawcommon {

// The camera the last frame was drawn with (g_camMainWorkspace + 22584, 0x82C3A580): its projection and view, the
// position and view direction, and whether it is kept.
struct drawCommonPrevCam_s {
  ml::mlMtx44 projection;
  ml::mlMtx44 view;
  ml::mlVec pos;      // +0x80
  ml::mlVec viewVec;  // +0x8C
  uint32_t valid;     // +0x98
};

static_assert(sizeof(drawCommonPrevCam_s) == 0x9C);

}  // namespace detip::native::drawcommon

namespace detip::native::post {

// The post process settings (g_dofParam0 at 0x82BF2CF8; depth of field, the darkness tint at +0x10, the heat haze at
// +0x20).
struct postSettings_s {
  float dof[4];                  // the far field's start, the near field's end, the far field's end, the near field's start
  float unknown_10;
  uint8_t unknown_14;
  uint8_t unknown_15;
  uint8_t unknown_16;
  uint8_t unknown_17;
  float unknown_18;              // reset to 1
  uint32_t unknown_1C;
  float unknown_20;
  float unknown_24;              // reset to 1
  float unknown_28;              // reset to 1
  float unknown_2C;
  float unknown_30;
  render::TextureId texture;     // +0x34 the haze's noise: the renderer's own natively, never set
  int32_t textureUsers;          // +0x38 the scenes that use the fog's textures
  Ptr<void> unitDataA;           // +0x3C the fog's turbulence, a dbTexture_s
  Ptr<void> unitDataB;           // +0x40 the fog's cube map
  float unknown_44;
  float unknown_48;
};

}  // namespace detip::native::post
