// A model's draws recorded on the frame (model_work.h), after the old game's model_work_frame.cpp: one pipeline per
// Variant and target formats, the mesh's buffers by BufferId, the textures in their slots and the constants
// (model_constants.h) pushed before each draw, a skinned draw's with its bones behind them.

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "render/deferred/deferred_lighting.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_states.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/models/model_coats.h"
#include "render/models/model_constants.h"
#include "render/models/model_fur_physics.h"
#include "render/models/model_vertex.h"
#include "render/models/model_work.h"
#include "render/raytracing/ray_bounce.h"
#include "render/raytracing/ray_lighting.h"
#include "render/raytracing/ray_reflections.h"
#include "render/render_log.h"
#include "render/render_quality.h"

namespace detip::native::render::models {

namespace {

// A skinned draw's palette (shaders/render_model.hlsl, ModelBones): the three rows a position multiplies, a bone each.
struct BoneConstants {
  float rows[kMaxBones * 3][4];
};

// The fragment slots past the draw's eight textures (shaders/render_model.hlsl): the two shadow maps (the sun's
// cascades, or a room's spot lights), the environment cube, a room's two projected light textures, its cube shadow and
// mode 5's second light's gobo when that is a cube.
constexpr uint32_t kInnerShadowSlot = kModelTextures;
constexpr uint32_t kOuterShadowSlot = kModelTextures + 1;
constexpr uint32_t kEnvironmentSlot = kModelTextures + 2;
static_assert(kModelRoleSlots[uint32_t(ModelRole::kEnvCube)] == kEnvironmentSlot);
constexpr uint32_t kProjectorSlot0 = kModelTextures + 3;
constexpr uint32_t kProjectorSlot1 = kModelTextures + 4;
constexpr uint32_t kCubeShadowSlot = kModelTextures + 5;
constexpr uint32_t kGoboCubeSlot = kModelTextures + 6;
constexpr uint32_t kTextureSlots = kModelTextures + 7;
// ModelReflectPS and ModelGBufferReflectPS: the ray scene's texture array after the others (render_model.hlsl).
constexpr uint32_t kReflectAtlasSlot = kTextureSlots;

// Whose colours a lit draw is drawn in, and with them which pixel shaders draw it.
enum class PixelLook : uint8_t {
  kOwn,      // the model's own (Model*PS)
  kPattern,  // a mod's custom variant's (ModelPattern*PS)
  kCoat,     // a mod's coat's (ModelCoat*PS)
};
constexpr size_t kPixelLooks = 3;

// What a draw's pipeline differs by.
struct Variant {
  ModelCull cull = ModelCull::kNone;
  bool skinned = false;
  bool blend_shapes = false;
  bool blended = false;
  bool depth_only = false;
  bool alpha_test = false;  // a shadow caster with an alpha tested texture
  bool fur_tips = false;    // a fur shell drawn to its simulated tips (vertex buffer 1)
  bool gbuffer = false;     // the deferred renderer's G-buffer fill (ModelGBufferPS)
  bool masked = false;      // a masked fur shell: opaque colour, its alpha added as the translucent shells' is
  bool rays = false;        // a draw after the deferred lighting with the frame's ray traced lighting (ModelRayPS)
  bool reflect = false;     // a shiny draw with Ray Traced Reflections at All (ModelGBufferReflectPS, ModelReflectPS)
  bool plain = false;       // a forward draw no pixel of which is dropped, lit by the sun alone (ModelPlainPS)
  PixelLook look = PixelLook::kOwn;
  const ModelDeviceState* device = nullptr;  // the instance's own device state, or none

  uint64_t key() const { return uint64_t(cull) | uint64_t(skinned) << 4 | uint64_t(blend_shapes) << 5 | uint64_t(blended) << 6 | uint64_t(depth_only) << 7 | uint64_t(alpha_test) << 8 | uint64_t(fur_tips) << 9 | DeviceKey() << 10 | uint64_t(gbuffer) << 40 | uint64_t(masked) << 41 | uint64_t(rays) << 42 | uint64_t(reflect) << 43 | uint64_t(look) << 44 | uint64_t(plain) << 48; }

 private:
  // The device state as the bits a pipeline differs by (the stencil reference is set for each draw).
  uint64_t DeviceKey() const {
    if (device == nullptr || !device->on) {
      return 0;
    }
    const StencilState& st = device->stencil;
    const DepthState& z = device->depth;
    return 1 | uint64_t(st.enable) << 1 | uint64_t(st.func) << 2 | uint64_t(st.fail) << 5 | uint64_t(st.depth_fail) << 8 | uint64_t(st.pass) << 11 | uint64_t(device->write_mask) << 14 | uint64_t(z.test) << 18 | uint64_t(z.write) << 19 | uint64_t(z.func) << 20;
  }
};

// The pass' target formats as one key.
uint64_t FormatsKey(const rhi::GraphicsPipelineDesc& desc) {
  uint64_t key = uint64_t(desc.depth_format) | uint64_t(desc.colour_count) << 8;
  for (uint32_t i = 0; i < desc.colour_count; ++i) {
    key |= uint64_t(desc.colour_formats[i]) << (16 + i * 8);
  }
  return key;
}

// The models' shaders and pipelines on the frame's device, kept in the frame's cache. Render thread only.
class FrameModelResources {
 public:
  bool Init(const frame::FrameContext& context) {
    if (device_ == context.device) {
      return !failed_;
    }
    *this = {};
    device_ = context.device;
    vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelVS");
    fur_vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelFurVS");
    depth_vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelDepthVS");
    FormsOf(PixelLook::kOwn).forward = device_->GetShader(rhi::Stage::kFragment, "ModelPS");
    depth_ps_ = device_->GetShader(rhi::Stage::kFragment, "ModelDepthPS");
    depth_only_ps_ = device_->GetShader(rhi::Stage::kFragment, "ModelDepthOnlyPS");
    // Blend shapes read their deltas from vertex stage storage buffers; a device without them (the OpenGL 3.3 tier,
    // docs/native_rhi.md 7) draws every model in its base shape.
    blend_shapes_ = device_->features().vertex_storage;
    if (blend_shapes_) {
      blend_vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelBlendVS");
      blend_fur_vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelBlendFurVS");
      blend_depth_vs_ = device_->GetShader(rhi::Stage::kVertex, "ModelBlendDepthVS");
    } else {
      LogWarn("models: blend shapes are off, as the device has no storage buffers in the vertex stage; models draw in their base shape");
    }
    if (!vs_ || !fur_vs_ || !depth_vs_ || !FormsOf(PixelLook::kOwn).forward || !depth_ps_ || !depth_only_ps_ || (blend_shapes_ && (!blend_vs_ || !blend_fur_vs_ || !blend_depth_vs_))) {
      LogError("models: the model shaders could not be created");
      failed_ = true;
      return false;
    }
    FormsOf(PixelLook::kOwn).gbuffer = device_->GetShader(rhi::Stage::kFragment, "ModelGBufferPS");  // none: every draw goes forward
    plain_ps_ = device_->GetShader(rhi::Stage::kFragment, "ModelPlainPS");                           // none: every draw takes ModelPS
    return true;
  }

  // Whether the forward step's draws can take the frame's ray traced lighting (ModelRayPS, made at its first ask: a
  // device without ray queries never asks).
  bool rays(PixelLook look = PixelLook::kOwn) {
    PixelForms& forms = FormsOf(look);
    if (!forms.rays_tried) {
      forms.rays_tried = true;
      forms.rays = device_->GetShader(rhi::Stage::kFragment, NamesOf(look).rays);
    }
    return forms.rays != nullptr;
  }

  // Whether shiny draws can trace their reflections (ModelReflectPS and ModelGBufferReflectPS, made at their first ask:
  // only a frame with ray traced reflections asks, on a device with ray queries).
  bool reflect(PixelLook look = PixelLook::kOwn) {
    PixelForms& forms = FormsOf(look);
    if (!forms.reflect_tried) {
      forms.reflect_tried = true;
      forms.reflect = device_->GetShader(rhi::Stage::kFragment, NamesOf(look).reflect);
      forms.gbuffer_reflect = device_->GetShader(rhi::Stage::kFragment, NamesOf(look).gbuffer_reflect);
    }
    return forms.reflect != nullptr && forms.gbuffer_reflect != nullptr;
  }

  // Whether a model can be drawn in a mod's colours, a pattern's or a coat's (its forward and G-buffer shaders, made at their
  // first ask: only a model that wears one asks).
  bool drawn(PixelLook look) {
    PixelForms& forms = FormsOf(look);
    if (!forms.tried) {
      forms.tried = true;
      forms.forward = device_->GetShader(rhi::Stage::kFragment, NamesOf(look).forward);
      forms.gbuffer = device_->GetShader(rhi::Stage::kFragment, NamesOf(look).gbuffer);
      if (forms.forward == nullptr || forms.gbuffer == nullptr) {
        LogWarn("models: {} could not be created; every model keeps its own colours", NamesOf(look).forward);
      }
    }
    return forms.forward != nullptr && forms.gbuffer != nullptr;
  }

  // Whether a plain draw (models/model_constants.h DrawsPlain) has a shader of its own.
  bool plain() const { return plain_ps_ != nullptr; }

  // Whether the deferred renderer's G-buffer fill can be drawn.
  bool gbuffer() const { return forms_[size_t(PixelLook::kOwn)].gbuffer != nullptr; }

  // Whether draws move by their blend shapes.
  bool blend_shapes() const { return blend_shapes_; }

  // The variant's pipeline into the targets of `context`; null while a pipeline worker makes it (*pending set), the draw
  // left out of the frame (rhi.h, RequestPipeline). `always` hands it to a worker even where draws wait for theirs.
  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, const Variant& variant, bool always = false, bool* pending = nullptr) {
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    Made& made = pipelines_[{FormatsKey(desc), variant.key()}];
    const rhi::GraphicsPipeline*& pipeline = made.pipeline;
    if (pipeline) {
      return pipeline;
    }
    made.variant = variant;
    made.variant.device = nullptr;  // a record's own state: not kept past the frame
    made.own_device = variant.device != nullptr && variant.device->on;
    // NativeVertex (model_vertex.h) as shaders/render_model.hlsl's ModelVertex reads it.
    constexpr auto at = [](rhi::VertexFormat format, size_t offset) { return rhi::VertexAttribute{0, format, uint16_t(offset)}; };
    using F = rhi::VertexFormat;
    desc.SetVertices(sizeof(NativeVertex), {
        at(F::kFloat3, offsetof(NativeVertex, position)),
        at(F::kFloat3, offsetof(NativeVertex, normal)),
        at(F::kFloat3, offsetof(NativeVertex, tangent)),
        at(F::kFloat3, offsetof(NativeVertex, binormal)),
        at(F::kFloat4, offsetof(NativeVertex, uv[0])),
        at(F::kFloat4, offsetof(NativeVertex, uv[2])),
        at(F::kUInt3, offsetof(NativeVertex, bone_indices)),
        at(F::kFloat4, offsetof(NativeVertex, bone_weights[0])),
        at(F::kFloat4, offsetof(NativeVertex, bone_weights[4])),
        at(F::kFloat4, offsetof(NativeVertex, bone_weights[8])),
        at(F::kFloat2, offsetof(NativeVertex, specular_exponent)),
        at(F::kUByte4Norm, offsetof(NativeVertex, colour[0])),
        at(F::kUByte4Norm, offsetof(NativeVertex, colour[1])),
    });
    if (variant.fur_tips) {
      // The simulated tips (model_fur_physics.h): a float4 a vertex, at location 13 (render_model.hlsl FurTip).
      desc.buffers[1] = {sizeof(float) * 4, false};
      desc.buffer_count = 2;
      desc.attributes[desc.attribute_count++] = {1, F::kFloat4, 0};
    }
    desc.depth_stencil.depth_test = true;
    desc.depth_stencil.depth_write = true;
    if (variant.depth_only) {
      // The shadow buffers: the light's own depth, the nearest kept, a pixel shader that cuts only for what is alpha
      // tested.
      desc.vertex = variant.blend_shapes ? blend_depth_vs_ : depth_vs_;
      desc.fragment = variant.alpha_test ? depth_ps_ : depth_only_ps_;
      desc.depth_stencil.depth_compare = rhi::Compare::kLessEqual;
    } else {
      // The scene's depth is reversed (cleared to 0, nearer is greater); the vertex shader turns the game's depth
      // around, so the test keeps what is greater or equal.
      desc.vertex = variant.fur_tips ? (variant.blend_shapes ? blend_fur_vs_ : fur_vs_) : variant.blend_shapes ? blend_vs_ : vs_;
      const PixelForms& forms = FormsOf(variant.look);
      desc.fragment = variant.gbuffer ? (variant.reflect ? forms.gbuffer_reflect : forms.gbuffer) : variant.rays ? forms.rays : variant.reflect ? forms.reflect : variant.plain ? plain_ps_ : forms.forward;
      desc.depth_stencil.depth_compare = rhi::Compare::kGreaterEqual;
    }
    if (variant.blended) {
      for (uint32_t i = 0; i < desc.colour_count; ++i) {
        desc.blend[i] = frame::AlphaBlendTarget();
      }
    }
    if (variant.blended && variant.look == PixelLook::kCoat) {
      // A coat's shells leave the alpha its body wrote, which may tell the night to spare its colour (model_coats.h).
      for (uint32_t i = 0; i < desc.colour_count; ++i) {
        desc.blend[i].src_alpha = rhi::BlendFactor::kZero;
      }
    }
    if (variant.masked) {
      // A masked fur shell (render_quality.h FurStyle): the colour written whole, no see through layers; the alpha
      // channel still added to what is there, as a translucent shell's is, so the body under it keeps its full alpha
      // (the card views and the post passes read the target's alpha, and a shell's own would make it see through).
      for (uint32_t i = 0; i < desc.colour_count; ++i) {
        desc.blend[i].enable = true;
        desc.blend[i].src = rhi::BlendFactor::kOne;
        desc.blend[i].dst = rhi::BlendFactor::kZero;
        desc.blend[i].src_alpha = variant.look == PixelLook::kCoat ? rhi::BlendFactor::kZero : rhi::BlendFactor::kOne;
        desc.blend[i].dst_alpha = rhi::BlendFactor::kOne;
      }
    }
    if (variant.device != nullptr && variant.device->on && !variant.depth_only) {
      const ModelDeviceState& state = *variant.device;
      desc.depth_stencil = frame::DepthStencilOf(state.depth, state.stencil);
      for (uint32_t i = 0; i < desc.colour_count; ++i) {
        desc.blend[i].write_mask = state.write_mask;
      }
    }
    switch (variant.cull) {
      case ModelCull::kNone: desc.raster.cull = rhi::CullMode::kNone; break;
      case ModelCull::kBackCounterClockwiseFront: desc.raster.cull = rhi::CullMode::kBack; desc.raster.front = rhi::FrontFace::kCounterClockwise; break;
      case ModelCull::kBackClockwiseFront: desc.raster.cull = rhi::CullMode::kBack; desc.raster.front = rhi::FrontFace::kClockwise; break;
    }
    bool waiting = false;
    pipeline = device_->RequestPipeline(desc, &waiting, always);
    if (pending) {
      *pending = waiting;
    }
    if (!pipeline && !waiting) {
      LogError("models: a model pipeline could not be created (variant {})", variant.key());
    }
    return pipeline;
  }

  // The G-buffer fill's pipelines into the targets of `context` for the variants drawn so far that the fill draws too
  // (opaque, the pass's own state, no simulated fur tips), handed to the pipeline workers. The number not made yet.
  uint32_t Warm(const frame::FrameContext& context) {
    if (!gbuffer()) {
      return 0;
    }
    std::vector<Variant> wanted;
    for (const auto& [key, made] : pipelines_) {
      const Variant& v = made.variant;
      if (made.pipeline == nullptr || made.own_device || v.gbuffer || v.depth_only || v.blended || v.masked || v.fur_tips || v.rays) {
        continue;
      }
      Variant fill = v;
      fill.gbuffer = true;
      fill.plain = false;
      wanted.push_back(fill);
    }
    uint32_t left = 0;
    for (const Variant& fill : wanted) {
      bool pending = false;
      if (!Pipeline(context, fill, true, &pending) && pending) {
        ++left;
      }
    }
    return left;
  }

 private:
  rhi::Device* device_ = nullptr;
  bool failed_ = false;
  bool blend_shapes_ = false;
  const rhi::Shader* vs_ = nullptr;
  const rhi::Shader* fur_vs_ = nullptr;
  const rhi::Shader* blend_vs_ = nullptr;
  const rhi::Shader* blend_fur_vs_ = nullptr;
  const rhi::Shader* depth_vs_ = nullptr;
  const rhi::Shader* blend_depth_vs_ = nullptr;
  const rhi::Shader* depth_ps_ = nullptr;
  const rhi::Shader* depth_only_ps_ = nullptr;
  const rhi::Shader* plain_ps_ = nullptr;
  // The pixel shader a lit draw is drawn with, in each of its forms: the ray traced ones are made at their first ask.
  struct PixelForms {
    const rhi::Shader* forward = nullptr;
    const rhi::Shader* gbuffer = nullptr;
    const rhi::Shader* rays = nullptr;
    const rhi::Shader* reflect = nullptr;
    const rhi::Shader* gbuffer_reflect = nullptr;
    bool tried = false;  // forward and gbuffer, for a mod's colours
    bool rays_tried = false;
    bool reflect_tried = false;
  };
  struct PixelNames {
    const char* forward;
    const char* gbuffer;
    const char* rays;
    const char* reflect;
    const char* gbuffer_reflect;
  };
  static const PixelNames& NamesOf(PixelLook look) {
    static constexpr std::array<PixelNames, kPixelLooks> kNames = {{
        {"ModelPS", "ModelGBufferPS", "ModelRayPS", "ModelReflectPS", "ModelGBufferReflectPS"},
        {"ModelPatternPS", "ModelPatternGBufferPS", "ModelPatternRayPS", "ModelPatternReflectPS", "ModelPatternGBufferReflectPS"},
        {"ModelCoatPS", "ModelCoatGBufferPS", "ModelCoatRayPS", "ModelCoatReflectPS", "ModelCoatGBufferReflectPS"},
    }};
    return kNames[size_t(look)];
  }
  PixelForms& FormsOf(PixelLook look) { return forms_[size_t(look)]; }
  std::array<PixelForms, kPixelLooks> forms_;
  // A pipeline made, by the pass's formats and its variant's key, with the variant it was made for (whether it had a
  // device state of its own kept in place of the record's state).
  struct Made {
    const rhi::GraphicsPipeline* pipeline = nullptr;
    Variant variant;
    bool own_device = false;
  };
  std::map<std::array<uint64_t, 2>, Made> pipelines_;
};

// The draw's blend shape targets' deltas, storage buffers 0 to 7 (an unused one repeats the first, its weight 0). False
// when one is not there.
bool BindDeltas(const frame::FrameContext& context, const ModelDraw& draw) {
  std::array<const rhi::Buffer*, kMaxBlendTargets> deltas{};
  for (uint32_t k = 0; k < kMaxBlendTargets; ++k) {
    deltas[k] = context.buffers->Get(draw.blend.targets[k < draw.blend.count ? k : 0]);
    if (!deltas[k]) {
      return false;
    }
  }
  context.commands->SetStorageBuffers(rhi::Stage::kVertex, 0, deltas);
  return true;
}

// Which of a record's draws a pass records: all of them (the forward path), those with a G-buffer form (the deferred
// fill), or those without (the forward step after the deferred lighting).
enum class DrawSet : uint8_t { kAll, kGBuffer, kRemainder };

// Whether the instance is lit through the frame's light table: opaque, drawn into the scene with the pass's own state.
bool TableLit(const ModelWork& work) {
  return !work.depth_only && !work.blended && !work.device_state.on;
}

// Whether a draw has a G-buffer form (render_model.hlsl, ModelGBufferPS): an opaque draw of an instance lit through the
// table, with no alpha to mask, and of a fur only its base draw (opaque whatever its length map says; its shells are
// alpha tested in layers and draw forward over it).
// The draw group a draw is in, for the Deferred Pass option's views (render_frame.h kDrawGroup*): a fur's shells (its
// base is the opaque scene's, lit through the G-buffer), and a blended model's other draws.
uint32_t DrawGroupOf(const ModelWork& work, const ModelDraw& draw) {
  if (draw.fur.layer != 0.0f) {
    return draw.fur.layer > 0.0f ? kDrawGroupFur : 0;
  }
  return work.blended ? kDrawGroupTransparent : 0;
}

bool GBufferForm(const ModelWork& work, const ModelDraw& draw) {
  if (!TableLit(work) || draw.material == nullptr || draw.alpha_to_mask != 0) {
    return false;
  }
  return (draw.material->features & kFeatureFurShell) == 0 || draw.fur.layer < 0.0f;
}

// The instance's sun lighting as a row of the frame's light table (deferred/deferred_lighting.h).
deferred::LightRow LightRowOf(const ModelWork& work) {
  deferred::LightRow row;
  std::copy_n(work.sun_direction, 3, row.sun_direction);
  std::copy_n(work.sun_colour, 3, row.sun_colour);
  std::copy_n(work.extra_colour, 3, row.extra_colour);
  std::copy_n(work.ambient, 3, row.ambient);
  std::copy_n(work.camera_position, 3, row.camera_position);
  if (work.shadow.on) {
    std::memcpy(row.inner_shadow, work.shadow.inner, sizeof(row.inner_shadow));
    std::memcpy(row.inner_depth, work.shadow.inner_depth, sizeof(row.inner_depth));
    row.shadow[0] = uint32_t(work.shadow.single ? deferred::SunShadow::kSingle : deferred::SunShadow::kDual);
    if (!work.shadow.single) {
      std::memcpy(row.outer_shadow, work.shadow.outer, sizeof(row.outer_shadow));
      std::memcpy(row.outer_depth, work.shadow.outer_depth, sizeof(row.outer_depth));
      row.shadow[1] = work.shadow.fade ? 1 : 0;
    }
  }
  return row;
}

// The instance's room lighting as a row (the lights' projections and the spots' depth rows, the ambient and the camera)
// and the room's lights (render_model.hlsl RoomLight: the same values FillRoomLights gives the forward shader).
deferred::LightRow RoomRowOf(const ModelWork& work, deferred::RoomRow& lights) {
  const ModelRoomLights& room = work.room;
  deferred::LightRow row;
  std::copy_n(work.ambient, 3, row.ambient);
  std::copy_n(work.camera_position, 3, row.camera_position);
  std::memcpy(row.inner_shadow, room.projection[0], sizeof(row.inner_shadow));
  std::memcpy(row.outer_shadow, room.projection[1], sizeof(row.outer_shadow));
  std::memcpy(row.inner_depth, room.depth[0], sizeof(row.inner_depth));
  std::memcpy(row.outer_depth, room.depth[1], sizeof(row.outer_depth));
  for (uint32_t i = 0; i < 2; ++i) {
    std::memcpy(lights.colour[i], room.lights[i].colour, sizeof(lights.colour[i]));
    std::memcpy(lights.position[i], room.lights[i].position, sizeof(lights.position[i]));
    std::memcpy(lights.depth_w[i], room.depth_w[i], sizeof(lights.depth_w[i]));
  }
  std::memcpy(lights.orientation, room.orientation, sizeof(lights.orientation));
  std::copy_n(room.unit_light_position, 3, lights.unit_position);
  lights.flags[0] = RoomLightFlags(room);
  return row;
}

// How bright and how far a glowing model's light is: the colour of its glowing textures (their glowing parts', the
// average weighted by brightness, InstalledTextures::Average) brought to a full brightness, so a small glow lights as
// clearly as a large one, reaching past the model, between kEmissiveLeastReach and kEmissiveMostReach. Only models up to
// kGlowingLargest across glow this way: the scenery's large emissive pieces (the backdrop's signs and skies) would light
// the whole garden in their colour.
constexpr float kEmissiveGain = 0.4f;
constexpr float kEmissiveReach = 2.0f;
constexpr float kEmissiveLeastReach = 24.0f;
constexpr float kEmissiveMostReach = 240.0f;
constexpr float kGlowingLargest = 450.0f;
constexpr float kEmissiveLeast = 0.02f;  // a fainter light is left out
// A still glow's light follows how bright its emissive texture is (a lava flow's or a bulb's near 1 lights fully; a flower
// bed's faint glow lights a little), so a bed of faintly glowing flowers no longer casts a warm pool over the paving.
constexpr float kEmissiveFull = 0.6f;
// A skinned model's palette holds skinning matrices (their moves from the bind pose, near 0), not where its bones are,
// so a pinata's glow is sized from a pinata's usual size through its world scale and sits that high above its feet.
constexpr float kPinataGlowSize = 24.0f;
// A pinata's glow is its own colour (its glowing pattern's, the Sherbat's blue), never a flame's, and reaches this many
// times its size, a pool round its feet rather than over the lawn (docs/native_deferred.md 11.16 and 11.24). Its colour
// is made this much richer (each channel's distance below the brightest), as an average of a pattern's texels comes out
// paler than the pattern looks, and it shines at this share of a prop's glow.
constexpr float kPinataGlowReach = 2.5f;
constexpr float kPinataGlowRicher = 1.6f;
constexpr float kPinataGlowShare = 0.6f;

// A pinata's glow colour made richer: its brightest channel kept, the others pushed away from it.
void Richer(float (&colour)[3]) {
  const float peak = std::max({colour[0], colour[1], colour[2]});
  for (float& channel : colour) {
    channel = std::max(0.0f, peak - (peak - channel) * kPinataGlowRicher);
  }
}

// A white glow is a flame's (a jack o lantern's carved face, a candle): it lights a candle's warm orange at the same
// brightness; a coloured glow keeps its colour (shaders/render_post_dof.hlsl Candle, docs/native_deferred.md 11.13).
void Candle(float (&colour)[3]) {
  const float peak = std::max({colour[0], colour[1], colour[2]});
  const float least = std::min({colour[0], colour[1], colour[2]});
  const float keep = std::clamp(((peak - least) / std::max(peak, 1e-4f) - 0.45f) * 6.0f, 0.0f, 1.0f);
  constexpr float kCandle[3] = {1.0f, 0.55f, 0.2f};
  for (int c = 0; c < 3; ++c) {
    colour[c] = kCandle[c] * peak + (colour[c] - kCandle[c] * peak) * keep;
  }
}

// The colour a draw glows in: a mod's coat's (Coat::glow) or pattern's (PatternDraw::glow), else its emissive texture's, grey as the shader draws it
// on a wild pinata; false for one that does not glow (ModelDraw::glows) or whose texture is not uploaded yet.
bool GlowOf(const ModelDraw& draw, const frame::FrameContext& context, float (&colour)[3]) {
  if (draw.coat != nullptr && draw.coat->glows()) {
    for (size_t c = 0; c < 3; ++c) {
      colour[c] = std::min(draw.coat->glow[c], 1.0f);
    }
    return true;
  }
  if (draw.pattern.glows() && context.textures->Average({draw.pattern.picture->light}, colour)) {
    for (float& c : colour) {
      c = std::min(c * draw.pattern.glow, 1.0f);
    }
    return true;
  }
  if (!draw.glows) {
    return false;
  }
  const MaterialTexture* emissive = draw.material->Find(TextureRole::kEmissive);
  if (!context.textures->Average(draw.textures[emissive->slot], colour)) {
    return false;
  }
  if (draw.grayscale && (draw.material->features & kFeatureGrayscale) != 0) {
    const float grey = (colour[0] + colour[1] + colour[2]) / 3.0f;
    for (float& c : colour) {
      c = grey + (c - grey) * draw.grayscale_kept;
    }
  }
  return true;
}

// A glowing part's light (docs/native_deferred.md 11.11): how far it reaches for its size, between the least and the most,
// at this share of its colour; a part whose brightest sample is under kGlowPartOff is off (an unlit bulb).
constexpr float kGlowPartReach = 7.0f;
constexpr float kGlowPartLeastReach = 8.0f;
constexpr float kGlowPartMostReach = 60.0f;
constexpr float kGlowPartGain = 0.6f;
constexpr float kGlowPartOff = 0.35f;

// The lights of the instance's glowing parts (a sign's bulbs, ModelDraw::glow_points), each in the colour the part shows
// in its emissive texture's current frame: its samples' colours weighted by their brightness and by how much they face
// the camera, so a bulb lights in the colour the player sees it in, and an animated texture's frames switch the lights
// with it. True when the instance has glowing parts (it then brings no light for the whole model).
bool AddGlowPartLights(const ModelWork& work, frame::FrameContext& context, float strength) {
  bool parts = false;
  const float (&w)[4][4] = work.world;
  const float scale = std::sqrt(w[0][0] * w[0][0] + w[0][1] * w[0][1] + w[0][2] * w[0][2]);
  const uint32_t key = InstanceKey(work);
  uint32_t part = 0;
  for (const ModelDraw& draw : work.draws) {
    if (!draw.glow_points || !draw.glows) {
      continue;
    }
    const TextureRef& texture = draw.textures[draw.material->Find(TextureRole::kEmissive)->slot];
    // Only an animated glow (a flipbook: the sign's bulbs switching) is lit part by part; a still one glows as a whole.
    if (context.textures->Frames(texture) < 2) {
      continue;
    }
    parts = true;
    for (const GlowPoint& point : *draw.glow_points) {
      ++part;
      float world[3];
      for (int axis = 0; axis < 3; ++axis) {
        world[axis] = point.centre[0] * w[0][axis] + point.centre[1] * w[1][axis] + point.centre[2] * w[2][axis] + w[3][axis];
      }
      float to_camera[3] = {work.camera_position[0] - world[0], work.camera_position[1] - world[1], work.camera_position[2] - world[2]};
      const float distance = std::sqrt(to_camera[0] * to_camera[0] + to_camera[1] * to_camera[1] + to_camera[2] * to_camera[2]);
      for (float& c : to_camera) {
        c = distance > 0.0f ? c / distance : 0.0f;
      }
      float sum[3] = {};
      float weight = 0.0f;
      float brightest = 0.0f;
      for (const GlowSample& sample : point.samples) {
        float colour[3];
        if (!context.textures->Sample(texture, sample.uv[0], sample.uv[1], colour)) {
          continue;
        }
        float n[3];
        for (int axis = 0; axis < 3; ++axis) {
          n[axis] = sample.normal[0] * w[0][axis] + sample.normal[1] * w[1][axis] + sample.normal[2] * w[2][axis];
        }
        const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        const float facing = length > 0.0f ? std::max(0.0f, (n[0] * to_camera[0] + n[1] * to_camera[1] + n[2] * to_camera[2]) / length) : 1.0f;
        const float brightness = 0.299f * colour[0] + 0.587f * colour[1] + 0.114f * colour[2];
        if (facing > 0.0f) {
          brightest = std::max(brightest, brightness);
        }
        const float k = brightness * facing;
        for (int c = 0; c < 3; ++c) {
          sum[c] += colour[c] * k;
        }
        weight += k;
      }
      if (weight <= 0.0f || brightest < kGlowPartOff) {
        continue;
      }
      const float peak = std::max({sum[0], sum[1], sum[2]}) / weight;
      if (peak <= 0.0f) {
        continue;
      }
      deferred::PointLight light;
      for (int c = 0; c < 3; ++c) {
        light.colour[c] = sum[c] / weight / peak * kGlowPartGain * strength;
      }
      std::copy_n(world, 3, light.position);
      light.reach = std::clamp(point.radius * scale * kGlowPartReach, kGlowPartLeastReach, kGlowPartMostReach);
      light.night_only = true;
      // The colour the part shows on screen (the night glow reads the G-buffer's emissive round it, so a bulb lights in the
      // colour the animation shows it in this frame); the samples' colour where it is not on screen.
      light.emissive = true;
      light.source = key ^ (part * 0x9E3779B9u);
      light.moves = work.pinata;
      context.lights->AddPoint(light);
    }
  }
  return parts;
}

// The improved lighting's lights the instance brings to the frame (docs/native_deferred.md 11.8 and 11.9): the scene's
// point lights it was drawn with (Garden Lights), and for a glowing model one light at the middle of its bounds (Emissive
// Lights) in its emissive textures' colour. A texture not uploaded yet counts from the next frame.
//
// With Ray Traced Lights none of them is added but the lights mods' authors placed (docs/native_sdl_raytracing.md 18): the light of the glowing things comes
// from their own glowing texels (raytracing/ray_emitters.h), and the props' lamps, the glowing parts and the cursor's
// wedges, which stood in for glowing surfaces with a point and a reach, are off.
void AddLights(const ModelWork& work, frame::FrameContext& context) {
  const bool ray_lights = quality::RayLights() > 0.0f;
  context.lights->AddScene(work.scene_lights, ray_lights);
  if (ray_lights) {
    return;
  }
  for (const deferred::PointLight& own : work.own_lights) {
    context.lights->AddPoint(own);
  }
  const float emissive = quality::EmissiveLights();
  if (emissive <= 0.0f || AddGlowPartLights(work, context, emissive)) {
    return;  // no Emissive Lights, or lit part by part (a sign's bulbs)
  }
  // Where the model is and how big: a skinned model (its bones place its vertices, and its cull tree has no boxes) by its
  // bones' mean place and spread, else by its bounds; through the world matrix (row vectors), which scales them.
  float centre[3] = {work.bounds_centre[0], work.bounds_centre[1], work.bounds_centre[2]};
  float size = work.bounds_radius;
  const size_t bones = work.bones.size() / 12;
  if (bones != 0 && size <= 0.0f) {
    size = kPinataGlowSize;
    centre[0] = 0.0f;
    centre[1] = kPinataGlowSize * 0.5f;
    centre[2] = 0.0f;
  }
  if (size <= 0.0f) {
    return;
  }
  const float (&w)[4][4] = work.world;
  const float scale = std::sqrt(w[0][0] * w[0][0] + w[0][1] * w[0][1] + w[0][2] * w[0][2]);
  const float radius = size * scale;
  if (radius > kGlowingLargest) {
    return;
  }
  float sum[3] = {};
  uint32_t count = 0;
  for (const ModelDraw& draw : work.draws) {
    float colour[3];
    if (!GlowOf(draw, context, colour)) {
      continue;
    }
    for (int c = 0; c < 3; ++c) {
      sum[c] += colour[c];
    }
    ++count;
  }
  const float peak = count != 0 ? std::max({sum[0], sum[1], sum[2]}) / float(count) : 0.0f;
  if (peak < kEmissiveLeast) {
    return;
  }
  deferred::PointLight light;
  const float brightness = std::min(1.0f, peak / kEmissiveFull);
  const float gain = kEmissiveGain * emissive * brightness * brightness * (work.pinata ? kPinataGlowShare : 1.0f);
  for (int c = 0; c < 3; ++c) {
    light.colour[c] = sum[c] / float(count) / peak * gain;
  }
  // A pinata glows in its own colour: the flame rule (a pale glow is a candle's) is for props, and the screen's emissive
  // round a pinata is other things' (the flower bed's, the cursor's), which turned the Sherbat's blue a candle's orange.
  if (work.pinata) {
    Richer(light.colour);
  } else {
    Candle(light.colour);
  }
  // A glowing thing lights its surroundings in the night's glow only (docs/native_deferred.md 11.10): by day the sun
  // outshines it, and lit in the scene a small glowing flower flooded the garden.
  light.night_only = true;
  for (int axis = 0; axis < 3; ++axis) {
    light.position[axis] = centre[0] * w[0][axis] + centre[1] * w[1][axis] + centre[2] * w[2][axis] + w[3][axis];
  }
  light.reach = std::clamp(radius * (work.pinata ? kPinataGlowReach : kEmissiveReach), kEmissiveLeastReach, kEmissiveMostReach);
  light.emissive = !work.pinata;
  light.tints = work.pinata;
  // The ray traced bounce lights a model the ray scene holds (not the cursor's ring, cut by clip planes, nor a blended or
  // device state draw) from its own glowing texels (docs/native_sdl_raytracing.md 13 and 18), so its pool is left out
  // while the bounce runs; one the scene does not hold keeps its pool.
  const bool traced = !work.blended && !work.device_state.on && work.clip_planes_enabled == 0;
  light.bounce_source = quality::RayBounce() > 0.0f && traced;
  // Remembered while the model is off the view (LightMemory).
  light.source = InstanceKey(work);
  light.moves = work.pinata;
  context.lights->AddPoint(light);
}

// The instance's row of the frame's light table: -1 when it is not lit through the table or the frame's rows (or rooms)
// are all taken. The fill and the forward step after the lighting ask alike, so both split the draws the same way.
int32_t FillRow(const ModelWork& work, deferred::LightTable& lights) {
  if (!TableLit(work)) {
    return -1;
  }
  if (work.room.lighting == ModelLighting::kSun) {
    return lights.Find(LightRowOf(work));
  }
  deferred::RoomRow room;
  const deferred::LightRow row = RoomRowOf(work, room);
  return lights.FindRoom(row, room, {work.room.projector[0], work.room.projector[1]});
}

// Whether a draw mirrors what is round it: a metal coat, or a material that reflects the environment cube with one bound, on an
// instance that reflects it (render_model.hlsl ModelBase).
bool Shiny(const ModelWork& work, const ModelDraw& draw) {
  if (draw.coat != nullptr && draw.coat->metal > 0.0f) {
    return true;
  }
  if (!work.environment || draw.material == nullptr || (draw.material->features & kFeatureEnvCube) == 0) {
    return false;
  }
  const MaterialTexture* cube = draw.material->Find(TextureRole::kEnvCube);
  return cube != nullptr && cube->slot < kModelTextures && draw.textures[cube->slot].texture;
}

// Whether a record draws into the main scene after the deferred lighting: the opaque step's remainder, or a pass over the
// lit scene after it (the fur's shells and the transparent models are the transparent pass's), where the frame's ray
// traced lighting, measured at the scene's pixels, can be read.
bool DrawnAfterLighting(const frame::FrameContext& context, DrawSet set) {
  if (set == DrawSet::kRemainder) {
    return true;
  }
  if (context.colour_count == 0 || context.colours[0] != Target::kMain) {
    return false;
  }
  switch (context.pass) {
    case PassId::kSceneEffects0:
    case PassId::kParticlesBeforeCopy:
    case PassId::kTransparent:
    case PassId::kParticlesAfterCopy:
      return true;
    default:
      return false;
  }
}

// Whether a ray traced result at half the scene's size (`width` by `height`), measured from `camera`, is the record's
// own: drawn with the same camera into a target of that size (a view of another camera reads none).
bool SameView(const frame::FrameContext& context, const ModelWork& work, const float camera[3], uint32_t width, uint32_t height) {
  constexpr float kSamePlace = 0.05f;  // world units
  for (int axis = 0; axis < 3; ++axis) {
    if (std::fabs(work.camera_position[axis] - camera[axis]) > kSamePlace) {
      return false;
    }
  }
  return std::max(1u, (context.width + 1) / 2) == width && std::max(1u, (context.height + 1) / 2) == height;
}

// The frame's ray traced lighting for a record drawn after the deferred lighting (docs/native_sdl_raytracing.md 14 and
// 15): the bounce, and the traced shadows and occlusion the surfaces under its draws took, into the constants; the
// buffers ModelRayPS reads (the probes, the bounce's result, the history), none when the frame has neither for its view.
// A buffer the frame does not have is stood in for by one it does: the shader reads only what the constants name.
std::array<const rhi::Buffer*, 3> RayInputsOf(const frame::FrameContext& context, const ModelWork& work, ModelConstants& constants) {
  const raytracing::FrameBounce& frame_bounce = raytracing::FrameBounceOf(context);
  const raytracing::FrameRayLight& frame_lighting = raytracing::FrameRayLightOf(context);
  const bool bounce = frame_bounce.probes != nullptr && SameView(context, work, frame_bounce.grid.camera, frame_bounce.width, frame_bounce.height);
  const bool lighting = frame_lighting.history != nullptr && SameView(context, work, frame_lighting.camera, frame_lighting.width, frame_lighting.height);
  if (!bounce && !lighting) {
    return {};
  }
  if (bounce) {
    std::copy_n(frame_bounce.grid.cell, 4, constants.bounce_cell);
    std::copy_n(frame_bounce.grid.size, 4, constants.bounce_size);
    std::copy_n(frame_bounce.grid.params, 4, constants.bounce_grid);
    std::copy_n(frame_bounce.grid.camera, 4, constants.bounce_camera);
    std::copy_n(frame_bounce.grid.result, 4, constants.bounce_result);
    constants.ray[2] |= kModelRayBounce;
  }
  if (lighting) {
    constants.ray[0] = frame_lighting.width;
    constants.ray[1] = frame_lighting.height;
    constants.ray[2] |= (frame_lighting.shadows ? kModelRayShadows : 0) | (frame_lighting.occlusion > 0.0f ? kModelRayOcclusion : 0) | (work.blended ? kModelRayBlended : 0);
    constants.ray[3] = uint32_t(std::clamp(frame_lighting.occlusion * 100.0f + 0.5f, 0.0f, 255.0f));
    std::copy_n(frame_lighting.camera, 3, constants.ray_camera);
    // Soft Shadows' strength for its sky fill, as the lighting pass's Look has it: a byte, 100 the house style's.
    constants.ray_camera[3] = float(uint32_t(std::clamp(quality::SoftShadows() * 100.0f + 0.5f, 0.0f, 255.0f))) * 0.01f;
  }
  const rhi::Buffer* any = bounce ? frame_bounce.probes : frame_lighting.history;
  return {bounce ? frame_bounce.probes : any, bounce ? frame_bounce.result : any, lighting ? frame_lighting.history : any};
}

// A draw's textures in the slots of the roles its constants name them for, the null texture in the others.
void BindRoles(const frame::FrameBindings& bindings, const ModelConstants& constants, const DrawTextures& textures, std::array<rhi::TextureBinding, kTextureSlots>& slots) {
  std::fill_n(slots.begin(), kModelTextures, bindings.Empty());
  slots[kEnvironmentSlot] = bindings.Empty(TextureKind::kCube);
  for (uint32_t role = 0; role < kModelRoles; ++role) {
    const uint32_t* const row = constants.roles[role];
    if (row[3] != 0) {
      slots[kModelRoleSlots[role]] = bindings.Slot(textures[row[0]], ModelRole(role) == ModelRole::kEnvCube ? TextureKind::kCube : TextureKind::k2D);
    }
  }
}

// The record's draws of `set`; `row` is the instance's light row for the G-buffer fill.
bool RecordDraws(const ModelWork& work, frame::FrameContext& context, DrawSet set, int32_t row) {
  FrameModelResources& r = context.cache->Get<FrameModelResources>();
  if (!r.Init(context)) {
    return false;
  }
  if (work.draws.empty() || !context.has_targets() || !context.view || !context.buffers) {
    return true;
  }
  rhi::CommandList* commands = context.commands;
  ModelConstants constants{};
  FillWorkConstants(context, work, constants);
  constants.deferred[0] = row < 0 ? 0u : uint32_t(row);
  // The frame's ray traced lighting, for a record drawn after the deferred lighting.
  std::array<const rhi::Buffer*, 3> ray_buffers{};
  if (DrawnAfterLighting(context, set) && !work.depth_only) {
    ray_buffers = RayInputsOf(context, work, constants);
    if (ray_buffers[0] != nullptr && !r.rays()) {
      ray_buffers = {};  // the device cannot make ModelRayPS
    }
  }
  // Ray traced reflections for the shiny draws (docs/native_sdl_raytracing.md 16): the fill's and the forward step's,
  // when the frame traces them for every shiny surface.
  const raytracing::FrameReflections& frame_reflections = raytracing::FrameReflectionsOf(context);
  const raytracing::FrameReflections* reflections = nullptr;
  if ((set == DrawSet::kGBuffer || set == DrawSet::kRemainder) && !work.depth_only && (work.environment || work.coats != nullptr) && frame_reflections.surfaces() && r.reflect()) {
    reflections = &frame_reflections;
  }
  BoneConstants palette{};
  // The part of the work's bones the vertex stage holds: a fur's shells share their base's. Before the first push it
  // holds none, and a draw that does not skin pushes a few rows.
  struct HeldBones {
    uint32_t first = 0;
    uint32_t count = 0;
    bool operator==(const HeldBones&) const = default;
  };
  std::optional<HeldBones> bones_held;
  std::optional<PatternConstants> pattern_pushed;  // a fur's shells share their base's
  std::optional<CoatConstants> coat_pushed;        // likewise, and most of a coated model's draws

  // The shadow maps, when the work receives the sun's or a room's spot lights' (they are drawn into the same two), and a
  // room's projected light textures.
  const frame::FrameBindings& bindings = *context.bindings;
  std::array<rhi::TextureBinding, kTextureSlots> slots{};
  const bool lit_by_room = work.room.lighting != ModelLighting::kSun && !work.depth_only;
  const bool shadowed = (work.shadow.on && !work.depth_only) || (lit_by_room && work.room.shadowed);
  slots[kInnerShadowSlot] = shadowed ? bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kSunShadow0))) : bindings.Empty();
  slots[kOuterShadowSlot] = shadowed ? bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kSunShadow1))) : bindings.Empty();
  slots[kProjectorSlot0] = lit_by_room && work.room.projector[0].texture ? bindings.Slot(context.textures->Bind(commands, work.room.projector[0])) : bindings.Empty();
  // Mode 5's second light's gobo is a cube texture in every house prop that has one; a 2D slot would take the null texture.
  const bool second_gobo = lit_by_room && work.room.projector[1].texture;
  slots[kProjectorSlot1] = second_gobo && !work.room.gobo_cube ? bindings.Slot(context.textures->Bind(commands, work.room.projector[1])) : bindings.Empty();
  slots[kGoboCubeSlot] = second_gobo && work.room.gobo_cube ? bindings.Slot(context.textures->Bind(commands, work.room.projector[1]), TextureKind::kCube) : bindings.Empty(TextureKind::kCube);
  slots[kCubeShadowSlot] = lit_by_room && work.room.cube_shadowed ? bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kCubeShadow))) : bindings.Empty();

  context.Resume();
  commands->SetViewport(context.ViewViewport());
  commands->SetScissor(context.FullScissor());
  for (const ModelDraw& draw : work.draws) {
    // In the deferred path a draw with a G-buffer form is the fill's, when its instance found a light row.
    const bool filled = row >= 0 && GBufferForm(work, draw);
    if ((set == DrawSet::kGBuffer && !filled) || (set == DrawSet::kRemainder && filled)) {
      continue;
    }
    if (context.draw_groups != 0 && (DrawGroupOf(work, draw) & context.draw_groups) == 0) {
      continue;
    }
    const uint32_t bone_count = std::min(draw.bone_count, kMaxBones);
    Variant variant;
    variant.cull = draw.cull;
    variant.skinned = draw.skinning != ModelSkinning::kNone && bone_count != 0 && size_t(draw.first_bone + bone_count) * 12 <= work.bones.size();
    variant.blend_shapes = r.blend_shapes() && draw.blend.count != 0 && draw.blend.weights[0] != 0.0f;  // the heaviest is 0: none moves it
    variant.masked = work.blended && draw.fur.masked;
    variant.blended = work.blended && !variant.masked;  // a masked fur shell draws opaque (render_quality.h FurStyle)
    variant.depth_only = work.depth_only;
    variant.gbuffer = set == DrawSet::kGBuffer;
    variant.alpha_test = work.depth_only && draw.material != nullptr && !draw.material->textures.empty();
    variant.device = work.device_state.on ? &work.device_state : nullptr;
    // A shell's tips the prepass did not write this frame (none ran, it failed, or the device has no compute) leave it
    // along the normals, as the game's shaders draw without valid tips.
    rhi::Buffer* tips = draw.fur_tips && !work.depth_only && FurTipsWritten(context, draw.fur_tips) ? context.buffers->Get(draw.fur_tips) : nullptr;
    variant.fur_tips = tips != nullptr;

    rhi::Buffer* vertices = context.buffers->Get(draw.vertices);
    rhi::Buffer* indices = context.buffers->Get(draw.indices);
    if (!vertices || !indices || draw.index_count == 0) {
      continue;
    }
    // The draw's textures, each for the slot of the role it plays.
    DrawTextures textures{};
    for (uint32_t k = 0; k < kModelTextures; ++k) {
      textures[k] = draw.textures[k].texture ? context.textures->Bind(commands, draw.textures[k]) : TextureBinding{};
    }
    FillDrawConstants(context, work, draw, textures, constants);
    const bool plain = r.plain() && !variant.gbuffer && DrawsPlain(work, draw, textures, constants);
    // With the ray traced lighting or the reflections: while a worker makes its pipeline, the draw goes without it, never
    // left out. A shiny draw takes its reflections, unless the frame has the bounce: then, as before the traced lighting
    // reached the forward step, it keeps the bounce (now with the traced shadows and occlusion) and the game's cube.
    const rhi::GraphicsPipeline* pipeline = nullptr;
    const bool reflecting = reflections != nullptr && Shiny(work, draw);
    const auto choose = [&] {
      if (ray_buffers[0] != nullptr && (!reflecting || (constants.ray[2] & kModelRayBounce) != 0) && r.rays(variant.look)) {
        variant.rays = true;
        bool pending = false;
        pipeline = r.Pipeline(context, variant, false, &pending);
        variant.rays = pipeline != nullptr;
      } else if (reflecting && r.reflect(variant.look)) {
        variant.reflect = true;
        bool pending = false;
        pipeline = r.Pipeline(context, variant, false, &pending);
        variant.reflect = pipeline != nullptr;
      }
      if (!pipeline && plain && variant.look == PixelLook::kOwn) {
        // Likewise: the same colour by the shader for any draw until then.
        variant.plain = true;
        bool pending = false;
        pipeline = r.Pipeline(context, variant, false, &pending);
        variant.plain = pipeline != nullptr;
      }
      if (!pipeline) {
        pipeline = r.Pipeline(context, variant);
      }
    };
    // A pinata in a pattern's colours wears its own while a worker makes the pattern's pipeline, which is asked for as soon
    // as the pattern's pictures are being read, so both come together.
    bool reading = false;
    const std::optional<PatternBinding> pattern = variant.depth_only || !work.worn || draw.coat != nullptr || !r.drawn(PixelLook::kPattern) ? std::nullopt : BindPattern(context, draw, *work.worn.look, &reading);
    if (pattern || reading) {
      variant.look = PixelLook::kPattern;
      choose();
      if (!pattern) {
        pipeline = nullptr;
        variant.rays = variant.reflect = false;
      }
      variant.look = pipeline != nullptr ? PixelLook::kPattern : PixelLook::kOwn;
    }
    // A coat likewise, over a pattern, which it covers.
    if (draw.coat != nullptr && !variant.depth_only && r.drawn(PixelLook::kCoat)) {
      variant.look = PixelLook::kCoat;
      choose();
      variant.look = pipeline != nullptr ? PixelLook::kCoat : PixelLook::kOwn;
    }
    if (!pipeline) {
      choose();
    }
    if (!pipeline) {
      continue;
    }
    commands->SetPipeline(pipeline);
    if (variant.rays) {
      commands->SetStorageBuffers(rhi::Stage::kFragment, 0, ray_buffers);
    }
    if (variant.device != nullptr && work.device_state.stencil.enable) {
      commands->SetStencilReference(work.device_state.stencil.ref);
    }
    if (variant.blend_shapes && !BindDeltas(context, draw)) {
      continue;
    }

    BindRoles(bindings, constants, textures, slots);
    if (variant.look == PixelLook::kPattern) {
      slots[pattern->parts.slot] = bindings.Slot(pattern->parts.texture);
      for (const std::optional<PatternSlot>& picture : {pattern->features, pattern->maps}) {
        if (picture) {
          slots[picture->slot] = bindings.Slot(picture->texture);
        }
      }
      if (pattern->chrome && constants.roles[uint32_t(ModelRole::kEnvCube)][3] == 0) {
        slots[kEnvironmentSlot] = bindings.Slot(*pattern->chrome, TextureKind::kCube);
      }
      PatternConstants pattern_constants;
      FillPatternConstants(work.worn, draw.pattern, *pattern, pattern_constants);
      if (pattern_pushed != pattern_constants) {
        commands->PushUniforms(rhi::Stage::kFragment, 1, pattern_constants);
        pattern_pushed = pattern_constants;
        coat_pushed.reset();
      }
    }
    if (variant.look == PixelLook::kCoat) {
      const std::optional<TextureBinding> chrome = BindCoatChrome(context, draw, *work.coats);
      if (chrome) {
        slots[kEnvironmentSlot] = bindings.Slot(*chrome, TextureKind::kCube);
      }
      FillCoatedMaterial(chrome.has_value(), constants);
      const CoatConstants coat = CoatConstantsOf(context, draw, chrome.has_value());
      if (coat_pushed != coat) {
        commands->PushUniforms(rhi::Stage::kFragment, 1, coat);
        coat_pushed = coat;
        pattern_pushed.reset();
      }
    }
    if (variant.reflect) {
      std::array<rhi::TextureBinding, kTextureSlots + 1> reflect_slots{};
      std::copy(slots.begin(), slots.end(), reflect_slots.begin());
      reflect_slots[kReflectAtlasSlot] = reflections->atlas;
      commands->SetTextures(rhi::Stage::kFragment, 0, reflect_slots);
      raytracing::BindReflections(commands, *reflections, 0);
    } else {
      commands->SetTextures(rhi::Stage::kFragment, 0, slots);
    }

    if (variant.skinned) {
      if (const HeldBones wanted{draw.first_bone, bone_count}; bones_held != wanted) {
        // The rows past the palette are zero: some vertices carry influences of weight 0 on bones beyond it.
        std::memset(palette.rows, 0, sizeof(palette.rows));
        std::memcpy(palette.rows, work.bones.data() + size_t(draw.first_bone) * 12, size_t(bone_count) * 12 * sizeof(float));
        commands->PushUniforms(rhi::Stage::kVertex, 1, palette);
        bones_held = wanted;
      }
    } else {
      constants.flags[0] = uint32_t(ModelSkinning::kNone);
      if (!bones_held) {
        // The vertex shaders declare the palette whether they skin or not: a block is bound, though nothing reads it.
        commands->PushUniforms(rhi::Stage::kVertex, 1, palette.rows, 256);
        bones_held = HeldBones{};
      }
    }
    if (!variant.fur_tips) {
      constants.fur[3] = 0.0f;
    }
    commands->PushUniformsBoth(0, constants);

    const rhi::BufferBinding vertex_buffers[2] = {{vertices, 0}, {tips, 0}};
    commands->SetVertexBuffers(0, std::span(vertex_buffers, variant.fur_tips ? 2 : 1));
    commands->SetIndexBuffer({indices, 0}, rhi::IndexFormat::k16);
    commands->DrawIndexed(draw.index_count);
  }
  return true;
}

}  // namespace

uint32_t WarmGBufferPipelines(const frame::FrameContext& context) {
  FrameModelResources& r = context.cache->Get<FrameModelResources>();
  return r.Init(context) ? r.Warm(context) : 0;
}

bool ModelWork::Record(frame::FrameContext& context) const {
  if (!context.deferred_remainder || context.lights == nullptr) {
    return RecordDraws(*this, context, DrawSet::kAll, -1);
  }
  return RecordDraws(*this, context, DrawSet::kRemainder, FillRow(*this, *context.lights));
}

bool ModelWork::RecordGBuffer(frame::FrameContext& context) const {
  if (context.lights == nullptr || !context.cache->Get<FrameModelResources>().Init(context) || !context.cache->Get<FrameModelResources>().gbuffer()) {
    return true;
  }
  AddLights(*this, context);
  const int32_t row = FillRow(*this, *context.lights);
  if (row < 0) {
    return true;
  }
  RecordDraws(*this, context, DrawSet::kGBuffer, row);
  return std::any_of(draws.begin(), draws.end(), [&](const ModelDraw& draw) { return !GBufferForm(*this, draw); });
}

uint32_t ModelWork::DrawGroups() const {
  uint32_t groups = 0;
  for (const ModelDraw& draw : draws) {
    groups |= DrawGroupOf(*this, draw);
  }
  return depth_only ? 0 : groups;
}

bool ModelWork::MayFillGBuffer() const {
  return std::any_of(draws.begin(), draws.end(), [&](const ModelDraw& draw) { return GBufferForm(*this, draw); });
}

}  // namespace detip::native::render::models
