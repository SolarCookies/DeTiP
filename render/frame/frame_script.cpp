#include "render/frame/frame_script.h"

namespace detip::native::render::frame {

namespace {

constexpr Target kNone = Target::kCount;

constexpr ScriptClear ClearDepth(Target target, float depth) { return ScriptClear{target, false, {}, depth, 0}; }
constexpr ScriptClear ClearColour(Target target, float r, float g, float b, float a) { return ScriptClear{target, false, {r, g, b, a}, 0.0f, 0}; }
constexpr ScriptClear ClearSceneColour(Target target) { return ScriptClear{target, true, {}, 0.0f, 0}; }

constexpr ScriptCopy Copy(Target from, Target to) { return ScriptCopy{from, to}; }
constexpr ScriptCopy HandOver(Target from, Target to) { return ScriptCopy{from, to, CopyKind::kHandOver}; }
constexpr ScriptCopy HandOverToRedraw(Target from, Target to, PassId redraw) { return ScriptCopy{from, to, CopyKind::kHandOverToRedraw, redraw}; }
constexpr ScriptCopy WhereRead(Target from, Target to) { return ScriptCopy{from, to, CopyKind::kWhereRead}; }
constexpr ScriptCopy UnderRedraw(Target from, Target to, PassId redraw) { return ScriptCopy{from, to, CopyKind::kUnderRedraw, redraw}; }

// Each row is a row of docs/native_renderer.md 3.4 (its steps of docs/re/frame.md 1.1 in brackets).
constexpr ScriptStep kScript[] = {
    // (1, 2) The sun shadow cascades: depth only, normal depth cleared to 1.0.
    {PassId::kSunShadow0, {kNone, kNone}, 0, Target::kSunShadow0, {ClearDepth(Target::kSunShadow0, 1.0f)}, {}, {}},
    {PassId::kSunShadow1, {kNone, kNone}, 0, Target::kSunShadow1, {ClearDepth(Target::kSunShadow1, 1.0f)}, {}, {}},
    // (2, native) A point light's cube shadow (a room's second light, job 1): depth only, its six faces in one map,
    // normal depth cleared to 1.0, so a frame without one reads as lit.
    {PassId::kCubeShadow, {kNone, kNone}, 0, Target::kCubeShadow, {ClearDepth(Target::kCubeShadow, 1.0f)}, {}, {}},
    // (3) The screen mask: colour 0. frame.md names the depth clear without its value; 0 as the main scene's reversed
    // depth, the screen mask's depth being the same float format.
    {PassId::kScreenMask, {Target::kScreenMask, kNone}, 1, Target::kScreenMaskDepth, {ClearColour(Target::kScreenMask, 0.0f, 0.0f, 0.0f, 0.0f), ClearDepth(Target::kScreenMaskDepth, 0.0f)}, {}, {}},
    // (4) The water reflection: ARGB 0x007C4923, depth 1.0 (not reversed, docs/re/reflection.md 3.2), stencil 0.
    {PassId::kReflection, {Target::kReflection, kNone}, 1, Target::kReflectionDepth, {ClearColour(Target::kReflection, 124.0f / 255.0f, 73.0f / 255.0f, 35.0f / 255.0f, 0.0f), ClearDepth(Target::kReflectionDepth, 1.0f)}, {}, {}},
    // (5, 6) The opaque scene: the scene's clear colour, reversed depth cleared to 0.
    {PassId::kOpaque, {Target::kMain, kNone}, 1, Target::kMainDepth, {ClearSceneColour(Target::kMain), ClearDepth(Target::kMainDepth, 0.0f)}, {}, {}},
    // (7, 8) Scene effects stage 0. The console also keeps the depth after the opaque pass here, its second MSAA sample for
    // the light volumes and the fog; with one sample both read the finished scene's (post/dof_work_frame.cpp).
    {PassId::kSceneEffects0, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {}},
    // (9) The sky.
    {PassId::kSky, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {}},
    // (10) Particles before the scene copy, then the copies the models, the water and the fog read.
    {PassId::kParticlesBeforeCopy, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {WhereRead(Target::kMain, Target::kSceneColourCopy), Copy(Target::kMainDepth, Target::kSceneDepth)}},
    // (11) Transparent models and the water.
    {PassId::kTransparent, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {}},
    // (12, 13) Particles after the copy, scene effects 1 and 2, fx groups 3 to 5.
    {PassId::kParticlesAfterCopy, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {}},
    // (14) The 2.5D sorted list, then the scene's colour as the post passes read it.
    {PassId::kDraw25d, {Target::kMain, kNone}, 1, Target::kMainDepth, {}, {}, {HandOver(Target::kMain, Target::kSceneColour)}},
    // (16, 17) Light volumes, depth of field and fog into the post surface. The plain scene copy goes first, so the
    // post surface holds the scene when no depth of field work draws over it. The post depth is cleared as the main
    // one.
    {PassId::kDofFog, {Target::kPost, kNone}, 1, Target::kPostDepth, {ClearDepth(Target::kPostDepth, 0.0f)}, {UnderRedraw(Target::kSceneColour, Target::kPost, PassId::kDofFog)}, {}},
    // (18) Scene effects stage 3, then the post surface as it is now taken as the scene's colour (the console's resolve
    // to g_sceneColorTex after stage 3, docs/re/post.md 2 pass 5): stage 4's flat effects, the rain on the camera,
    // refract the image after the depth of field and fog, before the exposure.
    {PassId::kSceneEffects3, {Target::kPost, kNone}, 1, Target::kPostDepth, {}, {}, {HandOverToRedraw(Target::kPost, Target::kSceneColour, PassId::kExposureBloom)}},
    // (19) Exposure, bloom and the colour curve.
    {PassId::kExposureBloom, {Target::kPost, kNone}, 1, kNone, {}, {}, {}},
    // (20) Scene effects stage 4.
    {PassId::kSceneEffects4, {Target::kPost, kNone}, 1, Target::kPostDepth, {}, {}, {}},
    // (21) The UI, Z off; then what is presented.
    {PassId::kUi, {Target::kPost, kNone}, 1, kNone, {}, {}, {HandOver(Target::kPost, Target::kFront)}},
};
static_assert(std::size(kScript) == size_t(PassId::kCount), "a step per pass");

constexpr bool InPassOrder() {
  for (size_t i = 0; i < std::size(kScript); ++i) {
    if (kScript[i].pass != PassId(i)) {
      return false;
    }
  }
  return true;
}
static_assert(InPassOrder(), "the script's steps are in PassId order");

}  // namespace

std::span<const ScriptStep> FrameScript() {
  return kScript;
}

const ScriptStep& StepOf(PassId pass) {
  return kScript[size_t(pass)];
}

}  // namespace detip::native::render::frame
